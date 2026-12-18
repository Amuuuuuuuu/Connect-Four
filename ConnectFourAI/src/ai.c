#include "ai.h"
#include "utils.h"

#include <assert.h>
#include <stddef.h>

/* Center-first column exploration order: {3, 2, 4, 1, 5, 0, 6} */
static const int CENTER_MOVE_ORDER[COLS] = {3, 2, 4, 1, 5, 0, 6};

/* Naive left-to-right column order used only when move ordering is disabled */
static const int SEQUENTIAL_MOVE_ORDER[COLS] = {0, 1, 2, 3, 4, 5, 6};

/*
 * Evaluates a single 4-cell window starting at (startRow, startCol) along
 * direction (dRow, dCol), taking gravity accessibility into account via
 * playableRow[col].
 */
static int evaluateWindow(const GameState *state,
                          const int playableRow[COLS],
                          int startRow,
                          int startCol,
                          int dRow,
                          int dCol) {
    int aiCount = 0;
    int humanCount = 0;
    int emptyCount = 0;
    int emptyGaps[WIN_LENGTH];

    for (int i = 0; i < WIN_LENGTH; i++) {
        int r = startRow + i * dRow;
        int c = startCol + i * dCol;
        int cell = state->board[r][c];

        if (cell == AI) {
            aiCount++;
        } else if (cell == HUMAN) {
            humanCount++;
        } else {
            int gap = (playableRow[c] >= r) ? (playableRow[c] - r) : ROWS;
            emptyGaps[emptyCount++] = gap;
        }
    }

    /* Mixed windows contain pieces from both players and can never win */
    if (aiCount > 0 && humanCount > 0) {
        return 0;
    }

    /* Terminal fallback if called directly on a won position */
    if (aiCount == WIN_LENGTH) {
        return AI_WIN_SCORE;
    }
    if (humanCount == WIN_LENGTH) {
        return -AI_WIN_SCORE;
    }

    /* Pure AI windows (potential or immediately playable AI alignments) */
    if (humanCount == 0) {
        if (aiCount == 3 && emptyCount == 1) {
            int gap = emptyGaps[0];
            if (gap == 0) {
                return 120; /* Immediately playable winning threat */
            }
            if (gap == 1) {
                return 40;  /* Requires one support piece underneath */
            }
            return 15;      /* Distant floating alignment */
        }

        if (aiCount == 2 && emptyCount == 2) {
            if (emptyGaps[0] <= 1 && emptyGaps[1] <= 1) {
                return 16;
            }
            if (emptyGaps[0] >= 2 && emptyGaps[1] >= 2) {
                return 6;
            }
            return 10;
        }

        return 0;
    }

    /* Pure Human windows (opponent threats weighted asymmetrically higher) */
    if (humanCount == 3 && emptyCount == 1) {
        int gap = emptyGaps[0];
        if (gap == 0) {
            return -160; /* Immediately playable opponent threat */
        }
        if (gap == 1) {
            return -50;  /* Near-playable opponent alignment */
        }
        return -18;      /* Distant floating opponent alignment */
    }

    if (humanCount == 2 && emptyCount == 2) {
        if (emptyGaps[0] <= 1 && emptyGaps[1] <= 1) {
            return -16;
        }
        if (emptyGaps[0] >= 2 && emptyGaps[1] >= 2) {
            return -6;
        }
        return -10;
    }

    return 0;
}

/*
 * Checks terminal state at every search node BEFORE checking depth == 0.
 * Returns true if state is terminal and writes depth-weighted utility to *outScore.
 */
static bool evaluateTerminalState(const GameState *state, int remainingDepth, int *outScore) {
    if (state->status == GAME_AI_WIN || checkWin(state, AI)) {
        /* Prefer faster AI wins (higher remainingDepth = closer to root) */
        *outScore = AI_WIN_SCORE + remainingDepth;
        return true;
    }

    if (state->status == GAME_HUMAN_WIN || checkWin(state, HUMAN)) {
        /* Delay unavoidable losses as long as possible */
        *outScore = -AI_WIN_SCORE - remainingDepth;
        return true;
    }

    if (state->status == GAME_DRAW || isBoardFull(state)) {
        *outScore = 0;
        return true;
    }

    return false;
}

/*
 * Recursive unpruned MiniMax search.
 * - isMaximizing == true  -> AI (MAX)
 * - isMaximizing == false -> HUMAN (MIN)
 * Uses strict LIFO makeMove/undoMove on workState.
 */
static int minimaxRecursive(GameState *workState,
                            int remainingDepth,
                            bool isMaximizing,
                            const int moveOrder[COLS],
                            AIStats *stats) {
    stats->nodesExplored++;

    /* 1. Terminal check first (even when remainingDepth == 0) */
    int terminalScore = 0;
    if (evaluateTerminalState(workState, remainingDepth, &terminalScore)) {
        return terminalScore;
    }

    /* 2. Depth-limit check second */
    if (remainingDepth <= 0) {
        return evaluateBoard(workState);
    }

    /* 3. Recursive expansion over valid moves */
    int bestScore = isMaximizing ? -AI_INF_SCORE : AI_INF_SCORE;

    for (int i = 0; i < COLS; i++) {
        int col = moveOrder[i];
        if (!isValidMove(workState, col)) {
            continue;
        }

        UndoInfo undo;
        if (!makeMove(workState, col, &undo)) {
            continue;
        }

        int childScore = minimaxRecursive(workState,
                                          remainingDepth - 1,
                                          !isMaximizing,
                                          moveOrder,
                                          stats);

        bool undone = undoMove(workState, &undo);
        assert(undone);
        (void)undone;

        if (isMaximizing) {
            if (childScore > bestScore) {
                bestScore = childScore;
            }
        } else {
            if (childScore < bestScore) {
                bestScore = childScore;
            }
        }
    }

    return bestScore;
}

/*
 * Recursive MiniMax with Alpha-Beta Pruning.
 * - alpha: best guaranteed score for MAX along the current path.
 * - beta:  best guaranteed score for MIN along the current path.
 * Prunes remaining sibling branches whenever alpha >= beta.
 */
static int alphaBetaRecursive(GameState *workState,
                              int remainingDepth,
                              int alpha,
                              int beta,
                              bool isMaximizing,
                              const int moveOrder[COLS],
                              AIStats *stats) {
    stats->nodesExplored++;

    /* 1. Terminal check first (even when remainingDepth == 0) */
    int terminalScore = 0;
    if (evaluateTerminalState(workState, remainingDepth, &terminalScore)) {
        return terminalScore;
    }

    /* 2. Depth-limit check second */
    if (remainingDepth <= 0) {
        return evaluateBoard(workState);
    }

    /* 3. Recursive expansion with alpha/beta bound propagation */
    int bestScore = isMaximizing ? -AI_INF_SCORE : AI_INF_SCORE;

    for (int i = 0; i < COLS; i++) {
        int col = moveOrder[i];
        if (!isValidMove(workState, col)) {
            continue;
        }

        UndoInfo undo;
        if (!makeMove(workState, col, &undo)) {
            continue;
        }

        int childScore = alphaBetaRecursive(workState,
                                            remainingDepth - 1,
                                            alpha,
                                            beta,
                                            !isMaximizing,
                                            moveOrder,
                                            stats);

        bool undone = undoMove(workState, &undo);
        assert(undone);
        (void)undone;

        if (isMaximizing) {
            if (childScore > bestScore) {
                bestScore = childScore;
            }
            if (bestScore > alpha) {
                alpha = bestScore;
            }
        } else {
            if (childScore < bestScore) {
                bestScore = childScore;
            }
            if (bestScore < beta) {
                beta = bestScore;
            }
        }

        if (alpha >= beta) {
            stats->prunedBranches++;
            break;
        }
    }

    return bestScore;
}

AIConfig getDefaultAIConfig(void) {
    AIConfig cfg;
    cfg.maxDepth = AI_DEFAULT_DEPTH;
    cfg.algorithm = AI_ALGO_ALPHA_BETA;
    cfg.useMoveOrdering = true;
    return cfg;
}

void resetAIStats(AIStats *stats) {
    if (stats == NULL) {
        return;
    }

    stats->nodesExplored = 0;
    stats->prunedBranches = 0;
    stats->searchDepth = 0;
    stats->bestScore = 0;
    stats->bestCol = -1;
    stats->elapsedTimeMs = 0.0;
}

int evaluateBoard(const GameState *state) {
    if (state == NULL) {
        return 0;
    }

    /* Precompute the lowest playable row in each column for gravity awareness */
    int playableRow[COLS];
    for (int c = 0; c < COLS; c++) {
        playableRow[c] = getAvailableRow(state, c);
    }

    int score = 0;

    /* 1. Horizontal windows (6 * 4 = 24) */
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c <= COLS - WIN_LENGTH; c++) {
            score += evaluateWindow(state, playableRow, r, c, 0, 1);
        }
    }

    /* 2. Vertical windows (3 * 7 = 21) */
    for (int r = 0; r <= ROWS - WIN_LENGTH; r++) {
        for (int c = 0; c < COLS; c++) {
            score += evaluateWindow(state, playableRow, r, c, 1, 0);
        }
    }

    /* 3. Ascending diagonal (/) windows (3 * 4 = 12) */
    for (int r = WIN_LENGTH - 1; r < ROWS; r++) {
        for (int c = 0; c <= COLS - WIN_LENGTH; c++) {
            score += evaluateWindow(state, playableRow, r, c, -1, 1);
        }
    }

    /* 4. Descending diagonal (\) windows (3 * 4 = 12) */
    for (int r = 0; r <= ROWS - WIN_LENGTH; r++) {
        for (int c = 0; c <= COLS - WIN_LENGTH; c++) {
            score += evaluateWindow(state, playableRow, r, c, 1, 1);
        }
    }

    /* 5. Center-column positional control bonus (column 3 and adjacent 2, 4) */
    for (int r = 0; r < ROWS; r++) {
        int centerCell = state->board[r][3];
        if (centerCell == AI) {
            score += 6;
        } else if (centerCell == HUMAN) {
            score -= 6;
        }

        int leftMid = state->board[r][2];
        if (leftMid == AI) {
            score += 3;
        } else if (leftMid == HUMAN) {
            score -= 3;
        }

        int rightMid = state->board[r][4];
        if (rightMid == AI) {
            score += 3;
        } else if (rightMid == HUMAN) {
            score -= 3;
        }
    }

    /* Defensive invariant clamp: guarantee |H(s)| <= 50,000 < AI_WIN_SCORE */
    return clampInt(score, -AI_HEURISTIC_MAX_BOUND, AI_HEURISTIC_MAX_BOUND);
}

int chooseBestMove(const GameState *state, const AIConfig *config, AIStats *outStats) {
    AIStats localStats;
    resetAIStats(&localStats);

    if (state == NULL) {
        if (outStats != NULL) {
            *outStats = localStats;
        }
        return -1;
    }

    AIConfig effectiveConfig = (config != NULL) ? *config : getDefaultAIConfig();
    int depthLimit = clampInt(effectiveConfig.maxDepth, 1, AI_MAX_CONFIGURED_DEPTH);
    localStats.searchDepth = depthLimit;

    double startMs = getCurrentTimeMs();

    /* Guard against terminal states or invalid active player */
    int terminalScore = 0;
    if (evaluateTerminalState(state, depthLimit, &terminalScore) ||
        !isValidPlayer(state->currentPlayer)) {
        localStats.nodesExplored = 1;
        localStats.bestScore = terminalScore;
        localStats.bestCol = -1;
        localStats.elapsedTimeMs = getElapsedTimeMs(startMs, getCurrentTimeMs());
        if (outStats != NULL) {
            *outStats = localStats;
        }
        return -1;
    }

    /* Work exclusively on a local copy so the caller's GameState is never altered */
    GameState workState = *state;
    const int *moveOrder = effectiveConfig.useMoveOrdering
                               ? CENTER_MOVE_ORDER
                               : SEQUENTIAL_MOVE_ORDER;

    bool isMaximizing = (workState.currentPlayer == AI);
    int bestScore = isMaximizing ? -AI_INF_SCORE : AI_INF_SCORE;
    int bestCol = -1;
    int alpha = -AI_INF_SCORE;
    int beta = AI_INF_SCORE;

    localStats.nodesExplored++; /* Count root node symmetrically for both algorithms */

    for (int i = 0; i < COLS; i++) {
        int col = moveOrder[i];
        if (!isValidMove(&workState, col)) {
            continue;
        }

        UndoInfo undo;
        if (!makeMove(&workState, col, &undo)) {
            continue;
        }

        int childScore;
        if (effectiveConfig.algorithm == AI_ALGO_MINIMAX) {
            childScore = minimaxRecursive(&workState,
                                          depthLimit - 1,
                                          !isMaximizing,
                                          moveOrder,
                                          &localStats);
        } else {
            childScore = alphaBetaRecursive(&workState,
                                            depthLimit - 1,
                                            alpha,
                                            beta,
                                            !isMaximizing,
                                            moveOrder,
                                            &localStats);
        }

        bool undone = undoMove(&workState, &undo);
        assert(undone);
        (void)undone;

        /* Strict > / < tie-breaking keeps bestCol identical between MiniMax and Alpha-Beta */
        if (isMaximizing) {
            if (bestCol == -1 || childScore > bestScore) {
                bestScore = childScore;
                bestCol = col;
            }
            if (effectiveConfig.algorithm == AI_ALGO_ALPHA_BETA && bestScore > alpha) {
                alpha = bestScore;
            }
        } else {
            if (bestCol == -1 || childScore < bestScore) {
                bestScore = childScore;
                bestCol = col;
            }
            if (effectiveConfig.algorithm == AI_ALGO_ALPHA_BETA && bestScore < beta) {
                beta = bestScore;
            }
        }
    }

    localStats.bestScore = bestScore;
    localStats.bestCol = bestCol;
    localStats.elapsedTimeMs = getElapsedTimeMs(startMs, getCurrentTimeMs());

    if (outStats != NULL) {
        *outStats = localStats;
    }

    return bestCol;
}

int getBestAIMove(const GameState *state, int maxDepth, AIStats *outStats) {
    if (outStats != NULL) {
        resetAIStats(outStats);
    }

    if (state == NULL || state->status != GAME_PLAYING || state->currentPlayer != AI) {
        return -1;
    }

    if (checkWin(state, AI) || checkWin(state, HUMAN) || isBoardFull(state)) {
        return -1;
    }

    AIConfig cfg = getDefaultAIConfig();
    cfg.maxDepth = maxDepth;
    return chooseBestMove(state, &cfg, outStats);
}
