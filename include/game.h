#ifndef GAME_H
#define GAME_H

#include <stdbool.h>

/* Standard Connect Four dimensions and cell state encodings */
#define ROWS 6
#define COLS 7
#define TOTAL_CELLS (ROWS * COLS)
#define WIN_LENGTH 4

#define EMPTY 0
#define HUMAN 1
#define AI    2

/* High-level status of a Connect Four match */
typedef enum {
    GAME_PLAYING = 0,
    GAME_HUMAN_WIN = 1,
    GAME_AI_WIN = 2,
    GAME_DRAW = 3
} GameStatus;

/* Complete, self-contained game state (row 0 = top, row ROWS-1 = bottom) */
typedef struct {
    int board[ROWS][COLS];
    int currentPlayer;
    int moveCount;
    GameStatus status;
    int lastRow;
    int lastCol;
} GameState;

/*
 * Snapshot of move coordinates and pre-move GameState metadata.
 * Allows undoMove() to restore the exact GameState prior to makeMove().
 */
typedef struct {
    int placedRow;
    int placedCol;
    int prevPlayer;
    int prevMoveCount;
    GameStatus prevStatus;
    int prevLastRow;
    int prevLastCol;
} UndoInfo;

/* Initializes a GameState to an empty board with HUMAN moving first. */
void initGame(GameState *state);

/* Resets an existing GameState back to the initial empty state. */
void resetGame(GameState *state);

/* Returns true if col is within [0, COLS - 1]. */
bool isValidColumn(int col);

/* Returns true if player is HUMAN or AI. */
bool isValidPlayer(int player);

/*
 * Returns true if state is non-NULL, the game is active, currentPlayer is
 * valid (HUMAN or AI), col is in bounds, and the column has an empty slot.
 */
bool isValidMove(const GameState *state, int col);

/* Returns the lowest available row in col [0, ROWS-1], or -1 if invalid/full. */
int getAvailableRow(const GameState *state, int col);

/*
 * Drops a piece for state->currentPlayer into column col using gravity.
 * Updates moveCount, lastRow/lastCol, status (win/draw), and currentPlayer.
 * If undoInfo != NULL, records the exact pre-move metadata before mutating state.
 * If any precondition fails, neither state nor undoInfo is modified.
 * Returns true if the move was valid and applied, false otherwise.
 */
bool makeMove(GameState *state, int col, UndoInfo *undoInfo);

/*
 * Reverts the most recent move described by undoInfo (strict LIFO order) and
 * restores the exact prior GameState (board cell, currentPlayer, moveCount,
 * status, lastRow, lastCol).
 * Validates LIFO order, bounds, piece ownership, and gravity invariants before
 * mutating state. Returns true on success, false without modifying state.
 */
bool undoMove(GameState *state, const UndoInfo *undoInfo);

/* Returns true if player (HUMAN or AI) has WIN_LENGTH aligned pieces. */
bool checkWin(const GameState *state, int player);

/* Returns true if all top-row cells are occupied (no playable columns left). */
bool isBoardFull(const GameState *state);

/*
 * Fills validCols with all currently playable column indices [0, COLS - 1]
 * while the game is active, and returns the count of valid moves.
 */
int getValidMoves(const GameState *state, int validCols[COLS]);

#endif /* GAME_H */
