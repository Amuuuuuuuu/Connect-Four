#include "game.h"

#include <stddef.h>

void initGame(GameState *state) {
    if (state == NULL) {
        return;
    }

    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            state->board[r][c] = EMPTY;
        }
    }

    state->currentPlayer = HUMAN;
    state->moveCount = 0;
    state->status = GAME_PLAYING;
    state->lastRow = -1;
    state->lastCol = -1;
}

void resetGame(GameState *state) {
    initGame(state);
}

bool isValidColumn(int col) {
    return (col >= 0 && col < COLS);
}

bool isValidPlayer(int player) {
    return (player == HUMAN || player == AI);
}

int getAvailableRow(const GameState *state, int col) {
    if (state == NULL || !isValidColumn(col)) {
        return -1;
    }

    for (int r = ROWS - 1; r >= 0; r--) {
        if (state->board[r][col] == EMPTY) {
            return r;
        }
    }

    return -1;
}

bool isValidMove(const GameState *state, int col) {
    if (state == NULL || state->status != GAME_PLAYING) {
        return false;
    }

    if (!isValidPlayer(state->currentPlayer) || !isValidColumn(col)) {
        return false;
    }

    return state->board[0][col] == EMPTY;
}

bool makeMove(GameState *state, int col, UndoInfo *undoInfo) {
    if (!isValidMove(state, col)) {
        return false;
    }

    int row = getAvailableRow(state, col);
    if (row < 0) {
        return false;
    }

    int player = state->currentPlayer;

    /* All preconditions validated: record exact pre-move snapshot if requested */
    if (undoInfo != NULL) {
        undoInfo->placedRow = row;
        undoInfo->placedCol = col;
        undoInfo->prevPlayer = player;
        undoInfo->prevMoveCount = state->moveCount;
        undoInfo->prevStatus = state->status;
        undoInfo->prevLastRow = state->lastRow;
        undoInfo->prevLastCol = state->lastCol;
    }

    state->board[row][col] = player;
    state->moveCount++;
    state->lastRow = row;
    state->lastCol = col;

    if (checkWin(state, player)) {
        state->status = (player == HUMAN) ? GAME_HUMAN_WIN : GAME_AI_WIN;
    } else if (isBoardFull(state)) {
        state->status = GAME_DRAW;
    } else {
        state->currentPlayer = (player == HUMAN) ? AI : HUMAN;
    }

    return true;
}

bool undoMove(GameState *state, const UndoInfo *undoInfo) {
    if (state == NULL || undoInfo == NULL) {
        return false;
    }

    int row = undoInfo->placedRow;
    int col = undoInfo->placedCol;

    if (row < 0 || row >= ROWS || !isValidColumn(col)) {
        return false;
    }

    /* Enforce strict LIFO undo order: only the most recent move may be undone */
    if (state->lastRow != undoInfo->placedRow ||
        state->lastCol != undoInfo->placedCol) {
        return false;
    }

    if (state->moveCount != undoInfo->prevMoveCount + 1) {
        return false;
    }

    if (!isValidPlayer(undoInfo->prevPlayer)) {
        return false;
    }

    if (undoInfo->prevMoveCount < 0 || undoInfo->prevMoveCount >= TOTAL_CELLS) {
        return false;
    }

    if (undoInfo->prevStatus != GAME_PLAYING) {
        return false;
    }

    /* Validate prevLastRow/prevLastCol: either both -1 or valid coordinates */
    bool prevNone = (undoInfo->prevLastRow == -1 && undoInfo->prevLastCol == -1);
    bool prevValid = (undoInfo->prevLastRow >= 0 && undoInfo->prevLastRow < ROWS &&
                      isValidColumn(undoInfo->prevLastCol));
    if (!prevNone && !prevValid) {
        return false;
    }

    /* Piece on board must match the player recorded in undoInfo */
    if (state->board[row][col] != undoInfo->prevPlayer) {
        return false;
    }

    /* Enforce gravity invariant: cannot remove a piece supporting another above it */
    if (row > 0 && state->board[row - 1][col] != EMPTY) {
        return false;
    }

    /* All preconditions validated: atomically restore exact prior GameState */
    state->board[row][col] = EMPTY;
    state->currentPlayer = undoInfo->prevPlayer;
    state->moveCount = undoInfo->prevMoveCount;
    state->status = undoInfo->prevStatus;
    state->lastRow = undoInfo->prevLastRow;
    state->lastCol = undoInfo->prevLastCol;

    return true;
}

bool checkWin(const GameState *state, int player) {
    if (state == NULL || !isValidPlayer(player)) {
        return false;
    }

    /* 1. Horizontal check */
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c <= COLS - WIN_LENGTH; c++) {
            if (state->board[r][c] == player &&
                state->board[r][c + 1] == player &&
                state->board[r][c + 2] == player &&
                state->board[r][c + 3] == player) {
                return true;
            }
        }
    }

    /* 2. Vertical check */
    for (int r = 0; r <= ROWS - WIN_LENGTH; r++) {
        for (int c = 0; c < COLS; c++) {
            if (state->board[r][c] == player &&
                state->board[r + 1][c] == player &&
                state->board[r + 2][c] == player &&
                state->board[r + 3][c] == player) {
                return true;
            }
        }
    }

    /* 3. Ascending diagonal (/) check: bottom-left to top-right */
    for (int r = WIN_LENGTH - 1; r < ROWS; r++) {
        for (int c = 0; c <= COLS - WIN_LENGTH; c++) {
            if (state->board[r][c] == player &&
                state->board[r - 1][c + 1] == player &&
                state->board[r - 2][c + 2] == player &&
                state->board[r - 3][c + 3] == player) {
                return true;
            }
        }
    }

    /* 4. Descending diagonal (\) check: top-left to bottom-right */
    for (int r = 0; r <= ROWS - WIN_LENGTH; r++) {
        for (int c = 0; c <= COLS - WIN_LENGTH; c++) {
            if (state->board[r][c] == player &&
                state->board[r + 1][c + 1] == player &&
                state->board[r + 2][c + 2] == player &&
                state->board[r + 3][c + 3] == player) {
                return true;
            }
        }
    }

    return false;
}

bool isBoardFull(const GameState *state) {
    if (state == NULL) {
        return false;
    }

    for (int c = 0; c < COLS; c++) {
        if (state->board[0][c] == EMPTY) {
            return false;
        }
    }

    return true;
}

int getValidMoves(const GameState *state, int validCols[COLS]) {
    if (state == NULL || validCols == NULL || state->status != GAME_PLAYING) {
        return 0;
    }

    int count = 0;
    for (int c = 0; c < COLS; c++) {
        if (state->board[0][c] == EMPTY) {
            validCols[count++] = c;
        }
    }

    return count;
}
