#include "ai.h"
#include "game.h"

#include <assert.h>
#include <stdio.h>

static int testsPassed = 0;

#define RUN_TEST(fn)                                    \
    do {                                                \
        fn();                                           \
        testsPassed++;                                  \
        printf("[PASS] %s\n", #fn);                     \
    } while (0)

/* Complete field-by-field GameState equality assertion */
static void assertGameStatesEqual(const GameState *a, const GameState *b) {
    assert(a != NULL && b != NULL);
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            assert(a->board[r][c] == b->board[r][c]);
        }
    }
    assert(a->currentPlayer == b->currentPlayer);
    assert(a->moveCount == b->moveCount);
    assert(a->status == b->status);
    assert(a->lastRow == b->lastRow);
    assert(a->lastCol == b->lastCol);
}

/* Helper: play a column move via makeMove() */
static void playMove(GameState *state, int col) {
    assert(makeMove(state, col, NULL));
}

/* Helper: build an arbitrary deterministic position from a list of moves */
static void buildPosition(GameState *state, const int *cols, int count) {
    initGame(state);
    for (int i = 0; i < count; i++) {
        playMove(state, cols[i]);
    }
}

/* 1. AI chooses an immediate winning move (horizontal, vertical, diagonal, and win-over-block) */
static void testAIImmediateWinningMove(void) {
    /* 1a. Horizontal immediate AI win on col 3 (AI has (5,0),(5,1),(5,2)) */
    GameState state;
    initGame(&state);
    playMove(&state, 6); /* H -> (5,6) */
    playMove(&state, 0); /* A -> (5,0) */
    playMove(&state, 6); /* H -> (4,6) */
    playMove(&state, 1); /* A -> (5,1) */
    playMove(&state, 5); /* H -> (5,5) */
    playMove(&state, 2); /* A -> (5,2) */
    playMove(&state, 5); /* H -> (4,5); now AI to move with immediate win at col 3 */
    assert(state.currentPlayer == AI);

    AIStats stats;
    int col = getBestAIMove(&state, 4, &stats);
    assert(col == 3);
    assert(stats.bestScore >= AI_WIN_SCORE);

    /* 1b. Vertical immediate AI win on col 4 */
    initGame(&state);
    playMove(&state, 0); /* H */
    playMove(&state, 4); /* A -> (5,4) */
    playMove(&state, 1); /* H */
    playMove(&state, 4); /* A -> (4,4) */
    playMove(&state, 0); /* H */
    playMove(&state, 4); /* A -> (3,4) */
    playMove(&state, 1); /* H -> now AI wins immediately at col 4 */
    assert(state.currentPlayer == AI);

    col = getBestAIMove(&state, 4, &stats);
    assert(col == 4);
    assert(stats.bestScore >= AI_WIN_SCORE);

    /* 1c. Win-over-block priority: HUMAN threatens col 3, AI wins immediately at col 6 */
    initGame(&state);
    playMove(&state, 0); /* H -> (5,0) */
    playMove(&state, 6); /* A -> (5,6) */
    playMove(&state, 1); /* H -> (5,1) */
    playMove(&state, 6); /* A -> (4,6) */
    playMove(&state, 2); /* H -> (5,2) (3 in a row, threatens col 3) */
    playMove(&state, 6); /* A -> (3,6) (3 in a row, wins immediately at col 6) */
    playMove(&state, 5); /* H -> (5,5) */
    assert(state.currentPlayer == AI);

    col = getBestAIMove(&state, 4, &stats);
    assert(col == 6);
    assert(stats.bestScore == AI_WIN_SCORE + 3); /* Wins in 1 ply (depth 4 -> remaining 3) */
}

/* 2. AI blocks a single immediate Human win in all four directions */
static void testAIBlocksImmediateHumanWin(void) {
    GameState state;
    AIStats stats;

    /* 2a. Horizontal threat: HUMAN at (5,0),(5,1),(5,2); AI must block col 3 */
    initGame(&state);
    playMove(&state, 0); /* H */
    playMove(&state, 0); /* A */
    playMove(&state, 1); /* H */
    playMove(&state, 1); /* A */
    playMove(&state, 2); /* H -> threatens (5,3) */
    assert(state.currentPlayer == AI);

    /* Verify blocking at depths 2, 4, and 6 */
    assert(getBestAIMove(&state, 2, &stats) == 3);
    assert(getBestAIMove(&state, 4, &stats) == 3);
    assert(getBestAIMove(&state, 6, &stats) == 3);

    /* 2b. Vertical threat: HUMAN stacked at (5,2),(4,2),(3,2); AI must block col 2 */
    initGame(&state);
    playMove(&state, 2); /* H */
    playMove(&state, 0); /* A */
    playMove(&state, 2); /* H */
    playMove(&state, 1); /* A */
    playMove(&state, 2); /* H -> threatens (2,2) */
    assert(state.currentPlayer == AI);

    assert(getBestAIMove(&state, 4, &stats) == 2);

    /* 2c. Ascending diagonal (/) threat: HUMAN at (5,1),(4,2),(3,3); (2,4) playable */
    initGame(&state);
    playMove(&state, 1); /* H -> (5,1) */
    playMove(&state, 2); /* A -> (5,2) */
    playMove(&state, 2); /* H -> (4,2) */
    playMove(&state, 3); /* A -> (5,3) */
    playMove(&state, 3); /* H -> (4,3) */
    playMove(&state, 4); /* A -> (5,4) */
    playMove(&state, 3); /* H -> (3,3) */
    playMove(&state, 4); /* A -> (4,4) */
    playMove(&state, 0); /* H -> (5,0) */
    playMove(&state, 4); /* A -> (3,4) -> now (2,4) is playable! */
    playMove(&state, 6); /* H -> (5,6) */
    assert(state.currentPlayer == AI);
    assert(getBestAIMove(&state, 4, &stats) == 4);

    /* 2d. Descending diagonal (\) threat: HUMAN at (2,1),(3,2),(4,3); (5,4) playable */
    initGame(&state);
    playMove(&state, 1); /* H -> (5,1) */
    playMove(&state, 1); /* A -> (4,1) */
    playMove(&state, 1); /* H -> (3,1) */
    playMove(&state, 2); /* A -> (5,2) */
    playMove(&state, 2); /* H -> (4,2) */
    playMove(&state, 3); /* A -> (5,3) */
    playMove(&state, 2); /* H -> (3,2) */
    playMove(&state, 6); /* A -> (5,6) */
    playMove(&state, 3); /* H -> (4,3) */
    playMove(&state, 6); /* A -> (4,6) */
    playMove(&state, 1); /* H -> (2,1): HUMAN threatens playable (5,4) */
    assert(state.currentPlayer == AI);
    assert(getBestAIMove(&state, 4, &stats) == 4);
}

/* 3. AI avoids an obvious immediate losing move when safe alternatives exist */
static void testAIAvoidsImmediateLosingMove(void) {
    GameState state;
    initGame(&state);

    /*
     * Setup: HUMAN occupies (4,0), (4,1), (4,2).
     * Column 3 is empty at row 5.
     * Playing col 3 places AI at (5,3), immediately enabling HUMAN to win at (4,3).
     * Safe alternatives exist in cols 4, 5, 6.
     */
    playMove(&state, 0); /* H -> (5,0) */
    playMove(&state, 1); /* A -> (5,1) */
    playMove(&state, 0); /* H -> (4,0) */
    playMove(&state, 2); /* A -> (5,2) */
    playMove(&state, 1); /* H -> (4,1) */
    playMove(&state, 6); /* A -> (5,6) */
    playMove(&state, 2); /* H -> (4,2) */
    assert(state.currentPlayer == AI);
    assert(state.board[5][3] == EMPTY);

    AIStats stats;
    int col = getBestAIMove(&state, 4, &stats);
    assert(isValidMove(&state, col));
    assert(col != 3);
    assert(stats.bestScore > -AI_WIN_SCORE);
}

/* 4. AI returns a valid column on an ordinary position (including empty board) */
static void testAIValidMoveOrdinaryPosition(void) {
    GameState state;
    initGame(&state);

    /* Empty board: center-first move ordering and center bonus select col 3 */
    state.currentPlayer = AI;
    AIStats stats;
    int col = getBestAIMove(&state, 4, &stats);
    assert(isValidMove(&state, col));
    assert(col == 3);

    /* Ordinary early-game Human-started board */
    const int opening[] = {3, 3, 2, 4, 2};
    buildPosition(&state, opening, 5);
    assert(state.currentPlayer == AI);

    col = getBestAIMove(&state, AI_DEFAULT_DEPTH, &stats);
    assert(isValidMove(&state, col));
    assert(stats.nodesExplored > 0);
    assert(stats.searchDepth == AI_DEFAULT_DEPTH);
}

/* 5. AI handles a nearly full board (1 or 2 remaining valid columns) */
static void testAINearlyFullBoard(void) {
    GameState state;
    initGame(&state);

    /*
     * Play 40 moves of the verified non-winning draw sequence from Phase 2,
     * leaving only column 6 rows 1 and 0 open (1 remaining column).
     */
    for (int c = 0; c < 3; c++) {
        for (int r = ROWS - 1; r >= 0; r--) {
            playMove(&state, c);
        }
    }
    playMove(&state, 4); /* (5,4) */
    for (int r = ROWS - 1; r >= 0; r--) {
        playMove(&state, 3);
    }
    for (int r = ROWS - 2; r >= 0; r--) {
        playMove(&state, 4);
    }
    for (int r = ROWS - 1; r >= 0; r--) {
        playMove(&state, 5);
    }
    for (int r = ROWS - 1; r >= 2; r--) {
        playMove(&state, 6);
    }

    /* 40 moves played, only col 6 has empty slots (rows 1 and 0), HUMAN turn -> play 1 more */
    assert(state.moveCount == 40);
    assert(state.currentPlayer == HUMAN);
    playMove(&state, 6); /* Move 41 -> row 1 col 6; only (0,6) remains! */
    assert(state.moveCount == 41);
    assert(state.currentPlayer == AI);

    AIStats stats;
    int col = getBestAIMove(&state, AI_DEFAULT_DEPTH, &stats);
    assert(col == 6);
    assert(isValidMove(&state, col));
    assert(stats.bestScore == 0); /* Final cell leads to draw */
}

/* 6. AI handles terminal positions safely */
static void testAIHandlesTerminalPositions(void) {
    GameState state;
    initGame(&state);

    /* Reach GAME_HUMAN_WIN */
    playMove(&state, 0); /* H */
    playMove(&state, 1); /* A */
    playMove(&state, 0); /* H */
    playMove(&state, 1); /* A */
    playMove(&state, 0); /* H */
    playMove(&state, 1); /* A */
    playMove(&state, 0); /* H wins */
    assert(state.status == GAME_HUMAN_WIN);

    GameState snapshot = state;
    AIStats stats;

    /* getBestAIMove rejects terminal state and resets outStats sentinels */
    int col = getBestAIMove(&state, AI_DEFAULT_DEPTH, &stats);
    assert(col == -1);
    assert(stats.bestCol == -1);
    assert(stats.bestScore == 0);
    assert(stats.nodesExplored == 0);
    assertGameStatesEqual(&state, &snapshot);

    /* chooseBestMove evaluates terminal position and returns -1 */
    col = chooseBestMove(&state, NULL, &stats);
    assert(col == -1);
    assert(stats.bestCol == -1);
    assert(stats.bestScore <= -AI_WIN_SCORE);
    assertGameStatesEqual(&state, &snapshot);

    /* NULL state check */
    assert(chooseBestMove(NULL, NULL, &stats) == -1);
    assert(stats.bestCol == -1);
}

/* 7 & 8. MiniMax vs Alpha-Beta score equivalence + node count comparison */
static void testMiniMaxVsAlphaBetaEquivalence(void) {
    const int posA[] = {3, 3, 2, 4, 1};
    const int posB[] = {3, 2, 3, 4, 2, 3, 5};
    const int posC[] = {0, 3, 1, 3, 2, 4, 4, 2, 5};

    const int *positions[3] = {posA, posB, posC};
    const int lengths[3] = {5, 7, 9};
    const int depths[3] = {2, 3, 4};

    printf("\n--- MiniMax vs Alpha-Beta Parity & Node Counts ---\n");
    for (int p = 0; p < 3; p++) {
        GameState state;
        buildPosition(&state, positions[p], lengths[p]);
        assert(state.currentPlayer == AI);

        for (int d = 0; d < 3; d++) {
            int depth = depths[d];

            AIConfig mmCfg = {depth, AI_ALGO_MINIMAX, true};
            AIConfig abCfg = {depth, AI_ALGO_ALPHA_BETA, true};
            AIStats mmStats;
            AIStats abStats;

            int mmCol = chooseBestMove(&state, &mmCfg, &mmStats);
            int abCol = chooseBestMove(&state, &abCfg, &abStats);

            /* Exact equivalence of score and selected move under identical setup */
            assert(mmCol == abCol);
            assert(mmStats.bestScore == abStats.bestScore);

            /* Alpha-Beta must explore no more nodes than MiniMax */
            assert(abStats.nodesExplored <= mmStats.nodesExplored);

            printf("  Pos %d | Depth %d | Score=%d Col=%d | MM nodes=%lld (%.3f ms) | AB nodes=%lld pruned=%lld (%.3f ms)\n",
                   p + 1,
                   depth,
                   abStats.bestScore,
                   abCol,
                   mmStats.nodesExplored,
                   mmStats.elapsedTimeMs,
                   abStats.nodesExplored,
                   abStats.prunedBranches,
                   abStats.elapsedTimeMs);
        }
    }
}

/* 9 & 10. Search preserves original GameState & nested LIFO undo integrity */
static void testSearchPreservesGameStateAndNestedUndo(void) {
    const int midMoves[] = {3, 2, 3, 3, 4, 1, 2, 4, 5};
    GameState state;
    buildPosition(&state, midMoves, 9);
    GameState original = state;

    AIStats stats;
    AIConfig mmCfg = {4, AI_ALGO_MINIMAX, true};
    AIConfig abCfg = {6, AI_ALGO_ALPHA_BETA, true};

    int colMM = chooseBestMove(&state, &mmCfg, &stats);
    assert(isValidMove(&state, colMM));
    assertGameStatesEqual(&state, &original);

    int colAB = chooseBestMove(&state, &abCfg, &stats);
    assert(isValidMove(&state, colAB));
    assertGameStatesEqual(&state, &original);
}

/* Bonus verification: Gravity-aware heuristic & forced double-threat fork recognition */
static void testHeuristicGravityAndDoubleThreatRecognition(void) {
    /* Playable 3-in-a-row on row 5 vs floating 3-in-a-row on row 3 */
    GameState playableState;
    initGame(&playableState);
    playableState.board[5][0] = AI;
    playableState.board[5][1] = AI;
    playableState.board[5][2] = AI;
    playableState.moveCount = 3;

    GameState floatingState;
    initGame(&floatingState);
    floatingState.board[3][0] = AI;
    floatingState.board[3][1] = AI;
    floatingState.board[3][2] = AI;
    floatingState.moveCount = 3;

    int playableScore = evaluateBoard(&playableState);
    int floatingScore = evaluateBoard(&floatingState);
    assert(playableScore > floatingScore);
    assert(playableScore <= AI_HEURISTIC_MAX_BOUND);
    assert(floatingScore >= -AI_HEURISTIC_MAX_BOUND);

    /* Unavoidable double threat: HUMAN has open 3 at (5,2),(5,3),(5,4) with (5,1) & (5,5) empty */
    GameState forkState;
    initGame(&forkState);
    playMove(&forkState, 2); /* H -> (5,2) */
    playMove(&forkState, 0); /* A -> (5,0) */
    playMove(&forkState, 3); /* H -> (5,3) */
    playMove(&forkState, 0); /* A -> (4,0) */
    playMove(&forkState, 4); /* H -> (5,4): threatens both col 1 and col 5 */
    assert(forkState.currentPlayer == AI);

    AIStats stats;
    int col = getBestAIMove(&forkState, 4, &stats);
    assert(isValidMove(&forkState, col));
    assert(stats.bestScore <= -AI_WIN_SCORE); /* Recognizes unavoidable loss within horizon */
}

/* 10. getBestAIMove() AI-turn-only guard vs generic chooseBestMove() behavior */
static void testGetBestAIMoveTurnGuardAndGenericChooseBestMove(void) {
    /* Helper sentinel check values */
    AIStats dirtyStats;
    dirtyStats.nodesExplored = 1234;
    dirtyStats.prunedBranches = 56;
    dirtyStats.searchDepth = 6;
    dirtyStats.bestScore = 999;
    dirtyStats.bestCol = 3;
    dirtyStats.elapsedTimeMs = 12.5;

    /* 10a. Reject NULL state and reset outStats consistently */
    AIStats stats = dirtyStats;
    assert(getBestAIMove(NULL, 4, &stats) == -1);
    assert(stats.nodesExplored == 0);
    assert(stats.prunedBranches == 0);
    assert(stats.searchDepth == 0);
    assert(stats.bestScore == 0);
    assert(stats.bestCol == -1);
    assert(stats.elapsedTimeMs == 0.0);

    /* 10b. Reject active state when currentPlayer == HUMAN without modifying state */
    GameState humanTurnState;
    initGame(&humanTurnState); /* currentPlayer == HUMAN */
    playMove(&humanTurnState, 3); /* H -> AI */
    playMove(&humanTurnState, 3); /* A -> HUMAN */
    assert(humanTurnState.currentPlayer == HUMAN);
    GameState humanSnapshot = humanTurnState;

    stats = dirtyStats;
    assert(getBestAIMove(&humanTurnState, 4, &stats) == -1);
    assertGameStatesEqual(&humanTurnState, &humanSnapshot);
    assert(stats.nodesExplored == 0);
    assert(stats.prunedBranches == 0);
    assert(stats.searchDepth == 0);
    assert(stats.bestScore == 0);
    assert(stats.bestCol == -1);
    assert(stats.elapsedTimeMs == 0.0);

    /* 10c. Reject terminal state even if currentPlayer == AI */
    GameState terminalState;
    initGame(&terminalState);
    playMove(&terminalState, 0); /* H */
    playMove(&terminalState, 1); /* A */
    playMove(&terminalState, 0); /* H */
    playMove(&terminalState, 1); /* A */
    playMove(&terminalState, 0); /* H */
    playMove(&terminalState, 1); /* A */
    playMove(&terminalState, 0); /* H wins */
    terminalState.currentPlayer = AI; /* Force AI turn marker on terminal status */
    GameState terminalSnapshot = terminalState;

    stats = dirtyStats;
    assert(getBestAIMove(&terminalState, 4, &stats) == -1);
    assertGameStatesEqual(&terminalState, &terminalSnapshot);
    assert(stats.bestCol == -1);
    assert(stats.nodesExplored == 0);

    /* 10d. Accept active AI turn via getBestAIMove() */
    GameState aiTurnState;
    initGame(&aiTurnState);
    playMove(&aiTurnState, 3); /* H -> now AI's turn */
    assert(aiTurnState.currentPlayer == AI);
    GameState aiSnapshot = aiTurnState;

    stats = dirtyStats;
    int aiCol = getBestAIMove(&aiTurnState, 4, &stats);
    assert(isValidMove(&aiTurnState, aiCol));
    assert(stats.bestCol == aiCol);
    assert(stats.nodesExplored > 0);
    assert(stats.searchDepth == 4);
    assertGameStatesEqual(&aiTurnState, &aiSnapshot);

    /* 10e. Verify chooseBestMove() still supports both AI (MAX) and HUMAN (MIN) */
    GameState humanWinSetup;
    initGame(&humanWinSetup);
    playMove(&humanWinSetup, 0); /* H -> (5,0) */
    playMove(&humanWinSetup, 6); /* A -> (5,6) */
    playMove(&humanWinSetup, 1); /* H -> (5,1) */
    playMove(&humanWinSetup, 6); /* A -> (4,6) */
    playMove(&humanWinSetup, 2); /* H -> (5,2) */
    playMove(&humanWinSetup, 5); /* A -> (5,5): now HUMAN wins immediately at col 3 */
    assert(humanWinSetup.currentPlayer == HUMAN);

    /* getBestAIMove rejects HUMAN turn */
    assert(getBestAIMove(&humanWinSetup, 4, &stats) == -1);
    assert(stats.bestCol == -1);

    /* Generic chooseBestMove finds HUMAN's winning move as MIN player */
    AIConfig cfg = getDefaultAIConfig();
    cfg.maxDepth = 4;
    int minCol = chooseBestMove(&humanWinSetup, &cfg, &stats);
    assert(minCol == 3);
    assert(stats.bestScore == -AI_WIN_SCORE - 3);

    /* Generic chooseBestMove also finds AI's best move as MAX player */
    int maxCol = chooseBestMove(&aiTurnState, &cfg, &stats);
    assert(maxCol == aiCol);
    assert(stats.bestCol == maxCol);
}

/* Empirical benchmark comparison at depth 5 & 6 (Alpha-Beta sequential vs center-first) */
static void runDepthBenchmarks(void) {
    const int midMoves[] = {3, 3, 2, 4, 2, 3, 4};
    GameState state;
    buildPosition(&state, midMoves, 7);

    printf("\n--- Empirical Search Benchmark (Mid-Game Position, 7 Moves Played) ---\n");
    for (int depth = 4; depth <= 6; depth++) {
        AIConfig mmCfg = {depth, AI_ALGO_MINIMAX, true};
        AIConfig abSeqCfg = {depth, AI_ALGO_ALPHA_BETA, false};
        AIConfig abOrdCfg = {depth, AI_ALGO_ALPHA_BETA, true};
        AIStats sMM, sABSeq, sABOrd;

        int cMM = chooseBestMove(&state, &mmCfg, &sMM);
        int cSeq = chooseBestMove(&state, &abSeqCfg, &sABSeq);
        int cOrd = chooseBestMove(&state, &abOrdCfg, &sABOrd);

        assert(cMM == cOrd);
        assert(sMM.bestScore == sABSeq.bestScore);
        assert(sMM.bestScore == sABOrd.bestScore);
        assert(isValidMove(&state, cSeq));

        printf("  Depth %d | MM: nodes=%lld time=%.3fms | AB(0..6): nodes=%lld pruned=%lld time=%.3fms | AB(center): nodes=%lld pruned=%lld time=%.3fms\n",
               depth,
               sMM.nodesExplored, sMM.elapsedTimeMs,
               sABSeq.nodesExplored, sABSeq.prunedBranches, sABSeq.elapsedTimeMs,
               sABOrd.nodesExplored, sABOrd.prunedBranches, sABOrd.elapsedTimeMs);
    }
}

int main(void) {
    printf("=== Connect Four AI Engine Unit Tests ===\n");

    RUN_TEST(testAIImmediateWinningMove);
    RUN_TEST(testAIBlocksImmediateHumanWin);
    RUN_TEST(testAIAvoidsImmediateLosingMove);
    RUN_TEST(testAIValidMoveOrdinaryPosition);
    RUN_TEST(testAINearlyFullBoard);
    RUN_TEST(testAIHandlesTerminalPositions);
    RUN_TEST(testMiniMaxVsAlphaBetaEquivalence);
    RUN_TEST(testSearchPreservesGameStateAndNestedUndo);
    RUN_TEST(testHeuristicGravityAndDoubleThreatRecognition);
    RUN_TEST(testGetBestAIMoveTurnGuardAndGenericChooseBestMove);

    runDepthBenchmarks();

    printf("\nAll %d AI engine test suites passed.\n", testsPassed);
    return 0;
}
