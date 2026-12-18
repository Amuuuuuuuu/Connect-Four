#include "game.h"
#include "utils.h"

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

/* Helper: apply move and assert expected landing row */
static void playColumn(GameState *state, int col, int expectedRow) {
    UndoInfo undo;
    bool ok = makeMove(state, col, &undo);
    assert(ok);
    assert(undo.placedRow == expectedRow);
    assert(undo.placedCol == col);
    assert(state->lastRow == expectedRow);
    assert(state->lastCol == col);
}

/* 1. Empty board initialization */
static void testEmptyBoardInitialization(void) {
    GameState state;
    initGame(&state);

    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            assert(state.board[r][c] == EMPTY);
        }
    }

    assert(state.currentPlayer == HUMAN);
    assert(state.moveCount == 0);
    assert(state.status == GAME_PLAYING);
    assert(state.lastRow == -1);
    assert(state.lastCol == -1);
    assert(!isBoardFull(&state));
    assert(!checkWin(&state, HUMAN));
    assert(!checkWin(&state, AI));

    int validCols[COLS];
    assert(getValidMoves(&state, validCols) == COLS);
    for (int c = 0; c < COLS; c++) {
        assert(validCols[c] == c);
    }
}

/* 2. Valid move in an empty column */
static void testValidMoveEmptyColumn(void) {
    GameState state;
    initGame(&state);

    assert(isValidMove(&state, 3));
    UndoInfo undo;
    assert(makeMove(&state, 3, &undo));
    assert(undo.placedRow == ROWS - 1);
    assert(undo.placedCol == 3);
    assert(state.board[ROWS - 1][3] == HUMAN);
    assert(state.moveCount == 1);
    assert(state.currentPlayer == AI);
    assert(state.status == GAME_PLAYING);
    assert(state.lastRow == ROWS - 1);
    assert(state.lastCol == 3);
}

/* 3. Invalid move in a full column (and out-of-bounds columns) */
static void testInvalidMoveFullColumn(void) {
    GameState state;
    initGame(&state);

    assert(!isValidColumn(-1));
    assert(!isValidColumn(COLS));
    assert(!isValidMove(&state, -1));
    assert(!isValidMove(&state, COLS));
    assert(!makeMove(&state, -1, NULL));
    assert(!makeMove(&state, COLS, NULL));
    assert(getAvailableRow(&state, -1) == -1);
    assert(getAvailableRow(&state, COLS) == -1);

    /* Fill column 2 completely (6 pieces alternating HUMAN/AI) */
    for (int i = 0; i < ROWS; i++) {
        assert(isValidMove(&state, 2));
        playColumn(&state, 2, ROWS - 1 - i);
    }

    GameState snapshotBeforeInvalid = state;
    UndoInfo sentinelUndo = {99, 99, 99, 99, GAME_DRAW, 99, 99};
    UndoInfo expectedSentinel = sentinelUndo;

    assert(!isValidMove(&state, 2));
    assert(getAvailableRow(&state, 2) == -1);
    assert(!makeMove(&state, 2, &sentinelUndo));

    /* Verify neither state nor undoInfo was partially modified */
    assertGameStatesEqual(&state, &snapshotBeforeInvalid);
    assert(sentinelUndo.placedRow == expectedSentinel.placedRow);
    assert(sentinelUndo.placedCol == expectedSentinel.placedCol);
    assert(sentinelUndo.prevPlayer == expectedSentinel.prevPlayer);
    assert(sentinelUndo.prevMoveCount == expectedSentinel.prevMoveCount);
    assert(sentinelUndo.prevStatus == expectedSentinel.prevStatus);
    assert(sentinelUndo.prevLastRow == expectedSentinel.prevLastRow);
    assert(sentinelUndo.prevLastCol == expectedSentinel.prevLastCol);

    int validCols[COLS];
    int count = getValidMoves(&state, validCols);
    assert(count == COLS - 1);
    for (int i = 0; i < count; i++) {
        assert(validCols[i] != 2);
    }
}

/* 4. Piece falling to the lowest available cell (gravity) */
static void testGravityLowestAvailableCell(void) {
    GameState state;
    initGame(&state);

    for (int i = 0; i < ROWS; i++) {
        int expectedPlayer = (i % 2 == 0) ? HUMAN : AI;
        assert(state.currentPlayer == expectedPlayer);

        UndoInfo undo;
        assert(makeMove(&state, 0, &undo));
        assert(undo.placedRow == ROWS - 1 - i);
        assert(state.board[undo.placedRow][0] == expectedPlayer);

        for (int above = 0; above < undo.placedRow; above++) {
            assert(state.board[above][0] == EMPTY);
        }
    }
}

/* 5. Horizontal win */
static void testHorizontalWin(void) {
    GameState state;
    initGame(&state);

    playColumn(&state, 1, 5); /* H */
    playColumn(&state, 1, 4); /* A */
    playColumn(&state, 2, 5); /* H */
    playColumn(&state, 2, 4); /* A */
    playColumn(&state, 3, 5); /* H */
    playColumn(&state, 3, 4); /* A */
    playColumn(&state, 4, 5); /* H wins horizontally on bottom row */

    assert(checkWin(&state, HUMAN));
    assert(!checkWin(&state, AI));
    assert(state.status == GAME_HUMAN_WIN);
}

/* 6. Vertical win */
static void testVerticalWin(void) {
    GameState state;
    initGame(&state);

    playColumn(&state, 0, 5); /* H */
    playColumn(&state, 5, 5); /* A */
    playColumn(&state, 1, 5); /* H */
    playColumn(&state, 5, 4); /* A */
    playColumn(&state, 2, 5); /* H */
    playColumn(&state, 5, 3); /* A */
    playColumn(&state, 0, 4); /* H */
    playColumn(&state, 5, 2); /* A wins vertically */

    assert(checkWin(&state, AI));
    assert(!checkWin(&state, HUMAN));
    assert(state.status == GAME_AI_WIN);
}

/* 7. Ascending diagonal (/) win */
static void testAscendingDiagonalWin(void) {
    GameState state;
    initGame(&state);

    /* HUMAN winning diagonal at (5,1), (4,2), (3,3), (2,4) */
    playColumn(&state, 1, 5); /* H -> (5,1) */
    playColumn(&state, 2, 5); /* A */
    playColumn(&state, 2, 4); /* H -> (4,2) */
    playColumn(&state, 3, 5); /* A */
    playColumn(&state, 3, 4); /* H */
    playColumn(&state, 4, 5); /* A */
    playColumn(&state, 3, 3); /* H -> (3,3) */
    playColumn(&state, 4, 4); /* A */
    playColumn(&state, 0, 5); /* H */
    playColumn(&state, 4, 3); /* A */
    playColumn(&state, 4, 2); /* H -> (2,4) completes / diagonal */

    assert(checkWin(&state, HUMAN));
    assert(!checkWin(&state, AI));
    assert(state.status == GAME_HUMAN_WIN);
}

/* 8. Descending diagonal (\) win */
static void testDescendingDiagonalWin(void) {
    GameState state;
    initGame(&state);

    /* AI winning diagonal at (5,4), (4,3), (3,2), (2,1) */
    playColumn(&state, 3, 5); /* H */
    playColumn(&state, 4, 5); /* A -> (5,4) */
    playColumn(&state, 2, 5); /* H */
    playColumn(&state, 3, 4); /* A -> (4,3) */
    playColumn(&state, 1, 5); /* H */
    playColumn(&state, 2, 4); /* A */
    playColumn(&state, 1, 4); /* H */
    playColumn(&state, 2, 3); /* A -> (3,2) */
    playColumn(&state, 1, 3); /* H */
    playColumn(&state, 1, 2); /* A -> (2,1) completes \ diagonal */

    assert(checkWin(&state, AI));
    assert(!checkWin(&state, HUMAN));
    assert(state.status == GAME_AI_WIN);
}

/* 9. Draw detection (full 42-cell board with no winner) */
static void testDrawDetection(void) {
    GameState state;
    initGame(&state);

    for (int c = 0; c < 3; c++) {
        for (int r = ROWS - 1; r >= 0; r--) {
            playColumn(&state, c, r);
            assert(state.status == GAME_PLAYING);
        }
    }

    playColumn(&state, 4, 5);
    assert(state.status == GAME_PLAYING);

    for (int r = ROWS - 1; r >= 0; r--) {
        playColumn(&state, 3, r);
        assert(state.status == GAME_PLAYING);
    }

    for (int r = ROWS - 2; r >= 0; r--) {
        playColumn(&state, 4, r);
        assert(state.status == GAME_PLAYING);
    }

    for (int r = ROWS - 1; r >= 0; r--) {
        playColumn(&state, 5, r);
        assert(state.status == GAME_PLAYING);
    }

    for (int r = ROWS - 1; r >= 1; r--) {
        playColumn(&state, 6, r);
        assert(state.status == GAME_PLAYING);
    }

    playColumn(&state, 6, 0);

    assert(state.moveCount == TOTAL_CELLS);
    assert(isBoardFull(&state));
    assert(!checkWin(&state, HUMAN));
    assert(!checkWin(&state, AI));
    assert(state.status == GAME_DRAW);
}

/* 10. Restarting the game */
static void testRestartGame(void) {
    GameState state;
    initGame(&state);

    playColumn(&state, 0, 5); /* H */
    playColumn(&state, 1, 5); /* A */
    playColumn(&state, 0, 4); /* H */
    playColumn(&state, 1, 4); /* A */
    playColumn(&state, 0, 3); /* H */
    playColumn(&state, 1, 3); /* A */
    playColumn(&state, 0, 2); /* H wins */
    assert(state.status == GAME_HUMAN_WIN);

    resetGame(&state);

    GameState fresh;
    initGame(&fresh);
    assertGameStatesEqual(&state, &fresh);
    assert(makeMove(&state, 3, NULL));
}

/* 11. Preventing moves after the game ends */
static void testPreventMovesAfterGameEnd(void) {
    GameState state;
    initGame(&state);

    playColumn(&state, 0, 5); /* H */
    playColumn(&state, 1, 5); /* A */
    playColumn(&state, 0, 4); /* H */
    playColumn(&state, 1, 4); /* A */
    playColumn(&state, 0, 3); /* H */
    playColumn(&state, 1, 3); /* A */
    playColumn(&state, 0, 2); /* H wins */

    assert(state.status == GAME_HUMAN_WIN);
    GameState snapshotAfterWin = state;

    int validCols[COLS];
    assert(getValidMoves(&state, validCols) == 0);

    for (int c = 0; c < COLS; c++) {
        assert(!isValidMove(&state, c));
        assert(!makeMove(&state, c, NULL));
    }

    assertGameStatesEqual(&state, &snapshotAfterWin);
}

/* 12. Multiple consecutive moves and reverse undo restoring complete GameState */
static void testConsecutiveMovesAndReverseUndo(void) {
    GameState state;
    initGame(&state);

    const int moves[7] = {3, 3, 2, 4, 3, 0, 6};
    GameState snapshots[7];
    UndoInfo history[7];

    for (int i = 0; i < 7; i++) {
        snapshots[i] = state;
        assert(makeMove(&state, moves[i], &history[i]));
    }

    /* Undo in strict reverse order and verify full GameState equality + lastRow/lastCol */
    for (int i = 6; i >= 0; i--) {
        assert(undoMove(&state, &history[i]));
        assertGameStatesEqual(&state, &snapshots[i]);
    }

    assert(state.lastRow == -1);
    assert(state.lastCol == -1);
    assert(state.moveCount == 0);
    assert(state.currentPlayer == HUMAN);
    assert(state.status == GAME_PLAYING);
}

/* 13. Undo after a winning move restores exact pre-win GameState */
static void testUndoAfterWinningMove(void) {
    GameState state;
    initGame(&state);

    playColumn(&state, 0, 5); /* H */
    playColumn(&state, 1, 5); /* A */
    playColumn(&state, 0, 4); /* H */
    playColumn(&state, 1, 4); /* A */
    playColumn(&state, 0, 3); /* H */
    playColumn(&state, 1, 3); /* A */

    GameState preWinState = state;
    assert(preWinState.lastRow == 3);
    assert(preWinState.lastCol == 1);
    assert(preWinState.currentPlayer == HUMAN);
    assert(preWinState.status == GAME_PLAYING);

    UndoInfo winUndo;
    assert(makeMove(&state, 0, &winUndo)); /* H wins at (2, 0) */
    assert(state.status == GAME_HUMAN_WIN);
    assert(state.lastRow == 2);
    assert(state.lastCol == 0);

    assert(undoMove(&state, &winUndo));
    assertGameStatesEqual(&state, &preWinState);
}

/* 14. Invalid undo operations and invalid currentPlayer leave GameState untouched */
static void testInvalidUndoAndInvalidPlayerValidation(void) {
    GameState state;
    initGame(&state);

    UndoInfo u1, u2;
    assert(makeMove(&state, 3, &u1)); /* H at (5,3) */
    assert(makeMove(&state, 3, &u2)); /* A at (4,3) */

    GameState frozen = state;

    /* NULL arguments */
    assert(!undoMove(NULL, &u2));
    assert(!undoMove(&state, NULL));
    assertGameStatesEqual(&state, &frozen);

    /* Removing lower piece u1 before u2 fails LIFO and gravity checks */
    assert(!undoMove(&state, &u1));
    assertGameStatesEqual(&state, &frozen);

    /* Out-of-bounds coordinates */
    UndoInfo bad = u2;
    bad.placedRow = -1;
    assert(!undoMove(&state, &bad));
    assertGameStatesEqual(&state, &frozen);

    bad = u2;
    bad.placedCol = COLS;
    assert(!undoMove(&state, &bad));
    assertGameStatesEqual(&state, &frozen);

    /* Empty cell or mismatched piece owner */
    bad = u2;
    bad.placedRow = 0;
    assert(!undoMove(&state, &bad));
    assertGameStatesEqual(&state, &frozen);

    bad = u2;
    bad.prevPlayer = HUMAN; /* cell (4,3) holds AI */
    assert(!undoMove(&state, &bad));
    assertGameStatesEqual(&state, &frozen);

    /* Invalid moveCount mismatch */
    bad = u2;
    bad.prevMoveCount = 0; /* state.moveCount is 2, not 1 */
    assert(!undoMove(&state, &bad));
    assertGameStatesEqual(&state, &frozen);

    /* Invalid prevLastRow / prevLastCol combination */
    bad = u2;
    bad.prevLastRow = -1;
    bad.prevLastCol = 3;
    assert(!undoMove(&state, &bad));
    assertGameStatesEqual(&state, &frozen);

    /* Invalid currentPlayer in makeMove / isValidMove */
    GameState badPlayerState = state;
    badPlayerState.currentPlayer = 99;
    GameState badSnapshot = badPlayerState;
    UndoInfo sentinel = {1, 2, 3, 4, GAME_DRAW, 5, 6};
    UndoInfo sentinelExpected = sentinel;

    assert(!isValidPlayer(99));
    assert(!isValidPlayer(EMPTY));
    assert(!isValidMove(&badPlayerState, 2));
    assert(!makeMove(&badPlayerState, 2, &sentinel));
    assertGameStatesEqual(&badPlayerState, &badSnapshot);
    assert(sentinel.placedRow == sentinelExpected.placedRow);
    assert(sentinel.prevPlayer == sentinelExpected.prevPlayer);
    assert(sentinel.prevStatus == sentinelExpected.prevStatus);

    badPlayerState.currentPlayer = EMPTY;
    badSnapshot = badPlayerState;
    assert(!isValidMove(&badPlayerState, 2));
    assert(!makeMove(&badPlayerState, 2, &sentinel));
    assertGameStatesEqual(&badPlayerState, &badSnapshot);

    /* Timing and integer utility checks */
    assert(clampInt(15, 0, 10) == 10);
    assert(clampInt(-5, 0, 10) == 0);
    assert(clampInt(5, 0, 10) == 5);
    assert(maxInt(3, 9) == 9);
    assert(minInt(3, 9) == 3);
    assert(getCurrentTimeMs() >= 0.0);
    assert(getElapsedTimeMs(100.0, 125.5) == 25.5);
    assert(getElapsedTimeMs(125.5, 100.0) == 0.0); /* non-monotonic jump safe clamp */
}

/* 15. Strict LIFO undo order across different columns */
static void testStrictLifoUndoOrder(void) {
    GameState state;
    initGame(&state);
    GameState initialSnapshot = state;

    UndoInfo u1, u2;
    assert(makeMove(&state, 3, &u1)); /* HUMAN plays col 3 -> (5, 3) */
    GameState afterFirstMove = state;

    assert(makeMove(&state, 4, &u2)); /* AI plays col 4 -> (5, 4) */
    GameState afterSecondMove = state;

    /* Attempting to undo first move (u1) before second move (u2) must fail */
    assert(!undoMove(&state, &u1));
    assertGameStatesEqual(&state, &afterSecondMove);

    /* Undo second move (u2) successfully */
    assert(undoMove(&state, &u2));
    assertGameStatesEqual(&state, &afterFirstMove);

    /* Undo first move (u1) successfully */
    assert(undoMove(&state, &u1));
    assertGameStatesEqual(&state, &initialSnapshot);
}

int main(void) {
    printf("=== Connect Four Game Engine Unit Tests ===\n");

    RUN_TEST(testEmptyBoardInitialization);
    RUN_TEST(testValidMoveEmptyColumn);
    RUN_TEST(testInvalidMoveFullColumn);
    RUN_TEST(testGravityLowestAvailableCell);
    RUN_TEST(testHorizontalWin);
    RUN_TEST(testVerticalWin);
    RUN_TEST(testAscendingDiagonalWin);
    RUN_TEST(testDescendingDiagonalWin);
    RUN_TEST(testDrawDetection);
    RUN_TEST(testRestartGame);
    RUN_TEST(testPreventMovesAfterGameEnd);
    RUN_TEST(testConsecutiveMovesAndReverseUndo);
    RUN_TEST(testUndoAfterWinningMove);
    RUN_TEST(testInvalidUndoAndInvalidPlayerValidation);
    RUN_TEST(testStrictLifoUndoOrder);

    printf("All %d game engine tests passed.\n", testsPassed);
    return 0;
}
