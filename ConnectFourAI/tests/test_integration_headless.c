#include "ai.h"
#include "game.h"
#include "interface.h"

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    AppScreen currentScreen;
    bool aiTurnPending;
    bool aiErrorActive;
    bool shouldExit;
    GameState state;
    AIStats stats;
    bool hasState;
    bool hasStats;
    int aiCallsObserved;
} StubFrameSnapshot;

/* Stub control API implemented in tests/integration_interface_stub.c */
extern void stubReset(void);
extern void stubSetInitFailure(bool fail);
extern void stubPushAction(UIActionType type, int column);
extern void stubIncrementAICalls(void);
extern int stubGetAICalls(void);
extern int stubGetInitCount(void);
extern int stubGetCloseCount(void);
extern int stubGetFrameCount(void);
extern const StubFrameSnapshot *stubGetFrame(int index);

/* Production main() renamed only during compilation of src/main.c */
extern int connect4_main(void);

/* Real AI entry point wrapped via -Wl,--wrap=getBestAIMove */
extern int __real_getBestAIMove(const GameState *state, int maxDepth, AIStats *outStats);

static int gInjectedAIFailuresRemaining = 0;
static int gTestsPassed = 0;

#define RUN_INTEGRATION_TEST(fn)                        \
    do {                                                \
        fn();                                           \
        gTestsPassed++;                                 \
        printf("[PASS] %s\n", #fn);                     \
    } while (0)

int __wrap_getBestAIMove(const GameState *state, int maxDepth, AIStats *outStats) {
    stubIncrementAICalls();

    if (gInjectedAIFailuresRemaining > 0) {
        gInjectedAIFailuresRemaining--;
        if (outStats != NULL) {
            resetAIStats(outStats);
        }
        return -1;
    }

    return __real_getBestAIMove(state, maxDepth, outStats);
}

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

/* =========================================================================
 * Part 1: Unmodified Production src/main.c Coordinator Integration Tests
 * ========================================================================= */

static void testMainInitFailureExitsSafely(void) {
    stubReset();
    gInjectedAIFailuresRemaining = 0;
    stubSetInitFailure(true);

    int rc = connect4_main();
    assert(rc == 1);
    assert(stubGetInitCount() == 1);
    assert(stubGetFrameCount() == 0);
    assert(stubGetCloseCount() == 0);
    assert(stubGetAICalls() == 0);
}

/* INT-D01 & INT-G02: Frame-barrier separation and valid Human/AI alternation */
static void testMainFrameBarrierAndAIExecution(void) {
    stubReset();
    gInjectedAIFailuresRemaining = 0;

    /* Frame 1: PLAY | Frame 2: COLUMN_CLICK(3) | Frame 3: NONE | Exit */
    stubPushAction(UI_ACTION_PLAY, -1);
    stubPushAction(UI_ACTION_COLUMN_CLICK, 3);
    stubPushAction(UI_ACTION_NONE, -1);
    stubPushAction(UI_ACTION_EXIT, -1);

    int rc = connect4_main();
    assert(rc == 0);
    assert(stubGetInitCount() == 1);
    assert(stubGetCloseCount() == 1);
    assert(stubGetFrameCount() == 3);
    assert(stubGetAICalls() == 1);

    /* Frame 1 (index 0): PLAY, empty game screen */
    const StubFrameSnapshot *frame1 = stubGetFrame(0);
    assert(frame1->currentScreen == SCREEN_GAME);
    assert(!frame1->aiTurnPending);
    assert(!frame1->aiErrorActive);
    assert(frame1->hasState);
    assert(frame1->state.moveCount == 0);
    assert(frame1->state.currentPlayer == HUMAN);
    assert(frame1->state.status == GAME_PLAYING);
    assert(frame1->aiCallsObserved == 0);

    /* Frame 2 (index 1): COLUMN_CLICK(3), Human move rendered, AI pending, zero AI calls */
    const StubFrameSnapshot *frame2 = stubGetFrame(1);
    assert(frame2->currentScreen == SCREEN_GAME);
    assert(frame2->aiTurnPending);
    assert(!frame2->aiErrorActive);
    assert(frame2->hasState);
    assert(frame2->state.moveCount == 1);
    assert(frame2->state.currentPlayer == AI);
    assert(frame2->state.status == GAME_PLAYING);
    assert(frame2->state.lastRow == 5);
    assert(frame2->state.lastCol == 3);
    assert(frame2->state.board[5][3] == HUMAN);
    assert(frame2->aiCallsObserved == 0);

    /* Frame 3 (index 2): NONE, AI executes, Yellow move rendered, one AI call */
    const StubFrameSnapshot *frame3 = stubGetFrame(2);
    assert(frame3->currentScreen == SCREEN_GAME);
    assert(!frame3->aiTurnPending);
    assert(!frame3->aiErrorActive);
    assert(frame3->hasState);
    assert(frame3->state.moveCount == 2);
    assert(frame3->state.currentPlayer == HUMAN);
    assert(frame3->state.status == GAME_PLAYING);
    assert(isValidColumn(frame3->state.lastCol));
    assert(frame3->state.lastRow >= 0 && frame3->state.lastRow < ROWS);
    assert(frame3->state.board[frame3->state.lastRow][frame3->state.lastCol] == AI);
    assert(frame3->aiCallsObserved == 1);
    assert(frame3->hasStats);
    assert(frame3->stats.searchDepth == AI_DEFAULT_DEPTH);
    assert(frame3->stats.nodesExplored > 0);
    assert(frame3->stats.bestCol == frame3->state.lastCol);
}

/* INT-F01 & INT-F02: Pending AI cancelled by RESTART and BACK_TO_MENU */
static void testMainPendingAICancelledByRestartAndMenu(void) {
    /* Subcase A: RESTART cancels pending AI at Frame N+1 */
    stubReset();
    gInjectedAIFailuresRemaining = 0;

    stubPushAction(UI_ACTION_PLAY, -1);
    stubPushAction(UI_ACTION_COLUMN_CLICK, 3); /* Sets aiTurnPending = true */
    stubPushAction(UI_ACTION_RESTART, -1);     /* Must cancel AI before step 4 runs */
    stubPushAction(UI_ACTION_EXIT, -1);

    assert(connect4_main() == 0);
    assert(stubGetCloseCount() == 1);
    assert(stubGetAICalls() == 0);
    assert(stubGetFrameCount() == 3);

    const StubFrameSnapshot *afterRestart = stubGetFrame(2);
    assert(afterRestart->currentScreen == SCREEN_GAME);
    assert(!afterRestart->aiTurnPending);
    assert(!afterRestart->aiErrorActive);
    assert(afterRestart->state.moveCount == 0);
    assert(afterRestart->state.currentPlayer == HUMAN);
    assert(afterRestart->state.status == GAME_PLAYING);
    assert(afterRestart->state.lastRow == -1);
    assert(afterRestart->state.lastCol == -1);
    assert(afterRestart->stats.nodesExplored == 0);

    /* Subcase B: BACK_TO_MENU cancels pending AI, then PLAY starts a clean game */
    stubReset();
    gInjectedAIFailuresRemaining = 0;

    stubPushAction(UI_ACTION_PLAY, -1);
    stubPushAction(UI_ACTION_COLUMN_CLICK, 3); /* Sets aiTurnPending = true */
    stubPushAction(UI_ACTION_BACK_TO_MENU, -1);
    stubPushAction(UI_ACTION_PLAY, -1);
    stubPushAction(UI_ACTION_EXIT, -1);

    assert(connect4_main() == 0);
    assert(stubGetCloseCount() == 1);
    assert(stubGetAICalls() == 0);
    assert(stubGetFrameCount() == 4);

    const StubFrameSnapshot *menuFrame = stubGetFrame(2);
    assert(menuFrame->currentScreen == SCREEN_MENU);
    assert(!menuFrame->aiTurnPending);
    assert(!menuFrame->aiErrorActive);

    const StubFrameSnapshot *replayFrame = stubGetFrame(3);
    assert(replayFrame->currentScreen == SCREEN_GAME);
    assert(!replayFrame->aiTurnPending);
    assert(!replayFrame->aiErrorActive);
    assert(replayFrame->state.moveCount == 0);
    assert(replayFrame->state.currentPlayer == HUMAN);
    assert(replayFrame->state.status == GAME_PLAYING);
}

/* INT-F03: Two injected AI failures, input lock verification, and RESTART + BACK_TO_MENU recovery */
static void testMainAIErrorActivationAndRecovery(void) {
    stubReset();
    gInjectedAIFailuresRemaining = 2;

    /* Cycle 1: Failure -> blocked board click -> RESTART recovery */
    stubPushAction(UI_ACTION_PLAY, -1);            /* Frame 1 (idx 0) */
    stubPushAction(UI_ACTION_COLUMN_CLICK, 3);     /* Frame 2 (idx 1) */
    stubPushAction(UI_ACTION_NONE, -1);            /* Frame 3 (idx 2): Fail #1 */
    stubPushAction(UI_ACTION_COLUMN_CLICK, 2);     /* Frame 4 (idx 3): Blocked click */
    stubPushAction(UI_ACTION_RESTART, -1);         /* Frame 5 (idx 4): Recover via RESTART */

    /* Cycle 2: Clean game -> Failure #2 -> blocked click -> BACK_TO_MENU -> PLAY recovery */
    stubPushAction(UI_ACTION_COLUMN_CLICK, 3);     /* Frame 6 (idx 5) */
    stubPushAction(UI_ACTION_NONE, -1);            /* Frame 7 (idx 6): Fail #2 */
    stubPushAction(UI_ACTION_COLUMN_CLICK, 4);     /* Frame 8 (idx 7): Blocked click */
    stubPushAction(UI_ACTION_BACK_TO_MENU, -1);    /* Frame 9 (idx 8): Recover to Menu */
    stubPushAction(UI_ACTION_PLAY, -1);            /* Frame 10 (idx 9): Clean new game */
    stubPushAction(UI_ACTION_COLUMN_CLICK, 3);     /* Frame 11 (idx 10): Human plays */
    stubPushAction(UI_ACTION_NONE, -1);            /* Frame 12 (idx 11): Real AI succeeds */
    stubPushAction(UI_ACTION_EXIT, -1);

    assert(connect4_main() == 0);
    assert(stubGetCloseCount() == 1);
    assert(stubGetFrameCount() == 12);
    assert(stubGetAICalls() == 3);
    assert(gInjectedAIFailuresRemaining == 0);

    /* Frame 3: First injected AI failure leaves state untouched and sets aiErrorActive */
    const StubFrameSnapshot *fail1 = stubGetFrame(2);
    assert(fail1->aiErrorActive);
    assert(!fail1->aiTurnPending);
    assert(fail1->aiCallsObserved == 1);
    assert(fail1->state.moveCount == 1);
    assert(fail1->state.currentPlayer == AI);
    assert(fail1->state.status == GAME_PLAYING);
    assert(fail1->state.lastRow == 5 && fail1->state.lastCol == 3);

    /* Frame 4: Board input during AI error cannot alter GameState */
    const StubFrameSnapshot *blocked1 = stubGetFrame(3);
    assert(blocked1->aiErrorActive);
    assert(!blocked1->aiTurnPending);
    assertGameStatesEqual(&blocked1->state, &fail1->state);
    assert(blocked1->state.board[5][2] == EMPTY);

    /* Frame 5: RESTART recovers into a clean Human-first game */
    const StubFrameSnapshot *restartRec = stubGetFrame(4);
    assert(restartRec->currentScreen == SCREEN_GAME);
    assert(!restartRec->aiErrorActive);
    assert(!restartRec->aiTurnPending);
    assert(restartRec->state.moveCount == 0);
    assert(restartRec->state.currentPlayer == HUMAN);
    assert(restartRec->state.status == GAME_PLAYING);
    assert(restartRec->stats.nodesExplored == 0);

    /* Frame 7: Second injected AI failure */
    const StubFrameSnapshot *fail2 = stubGetFrame(6);
    assert(fail2->aiErrorActive);
    assert(!fail2->aiTurnPending);
    assert(fail2->aiCallsObserved == 2);
    assert(fail2->state.moveCount == 1);
    assert(fail2->state.currentPlayer == AI);

    /* Frame 8: Board input during second AI error cannot alter GameState */
    const StubFrameSnapshot *blocked2 = stubGetFrame(7);
    assert(blocked2->aiErrorActive);
    assertGameStatesEqual(&blocked2->state, &fail2->state);
    assert(blocked2->state.board[5][4] == EMPTY);

    /* Frame 9 & 10: BACK_TO_MENU then PLAY starts a clean new game */
    const StubFrameSnapshot *menuRec = stubGetFrame(8);
    assert(menuRec->currentScreen == SCREEN_MENU);
    assert(!menuRec->aiErrorActive);
    assert(!menuRec->aiTurnPending);

    const StubFrameSnapshot *playRec = stubGetFrame(9);
    assert(playRec->currentScreen == SCREEN_GAME);
    assert(!playRec->aiErrorActive);
    assert(!playRec->aiTurnPending);
    assert(playRec->state.moveCount == 0);
    assert(playRec->state.currentPlayer == HUMAN);
    assert(playRec->state.status == GAME_PLAYING);

    /* Frame 11 & 12: New game operates normally with real AI response */
    const StubFrameSnapshot *postRecHuman = stubGetFrame(10);
    assert(postRecHuman->state.moveCount == 1);
    assert(postRecHuman->aiTurnPending);

    const StubFrameSnapshot *postRecAI = stubGetFrame(11);
    assert(postRecAI->aiCallsObserved == 3);
    assert(!postRecAI->aiErrorActive);
    assert(!postRecAI->aiTurnPending);
    assert(postRecAI->state.moveCount == 2);
    assert(postRecAI->state.currentPlayer == HUMAN);
    assert(postRecAI->stats.nodesExplored > 0);
}

/* =========================================================================
 * Part 2: Controlled GameState Fixture Tests (Game Engine + AI directly)
 * ========================================================================= */

static void buildValidatedFixture(GameState *outState, const int *moves, int count) {
    assert(outState != NULL);
    initGame(outState);
    for (int i = 0; i < count; i++) {
        assert(outState->status == GAME_PLAYING);
        assert(makeMove(outState, moves[i], NULL));
        assert(outState->status == GAME_PLAYING);
    }
}

static int countImmediateWinsForPlayer(const GameState *state,
                                       int player,
                                       int winningCols[COLS]) {
    int count = 0;
    for (int c = 0; c < COLS; c++) {
        GameState probe = *state;
        probe.currentPlayer = player;
        if (isValidMove(&probe, c)) {
            assert(makeMove(&probe, c, NULL));
            if (checkWin(&probe, player)) {
                winningCols[count++] = c;
            }
        }
    }
    return count;
}

/* INT-D02: Controlled single Human threat fixture (AI must block col 3) */
static void testFixtureINT_D02(void) {
    const int seq[] = {0, 0, 1, 1, 2};
    GameState state;
    buildValidatedFixture(&state, seq, 5);

    assert(state.moveCount == 5);
    assert(state.currentPlayer == AI);
    assert(state.status == GAME_PLAYING);
    assert(state.lastRow == 5);
    assert(state.lastCol == 2);

    int humanWins[COLS];
    int aiWins[COLS];
    assert(countImmediateWinsForPlayer(&state, HUMAN, humanWins) == 1);
    assert(humanWins[0] == 3);
    assert(countImmediateWinsForPlayer(&state, AI, aiWins) == 0);

    GameState snapshot = state;
    AIStats stats;
    int chosen = __real_getBestAIMove(&state, AI_DEFAULT_DEPTH, &stats);
    assertGameStatesEqual(&state, &snapshot);
    assert(chosen == 3);
    assert(isValidMove(&state, chosen));

    assert(makeMove(&state, chosen, NULL));
    assert(state.board[5][3] == AI);
    assert(state.moveCount == 6);
    assert(state.currentPlayer == HUMAN);
    assert(state.status == GAME_PLAYING);
    assert(state.lastRow == 5 && state.lastCol == 3);
}

/* INT-D03: Controlled immediate AI winning move fixture (AI must win on col 4) */
static void testFixtureINT_D03(void) {
    const int seq[] = {0, 4, 1, 4, 0, 4, 1};
    GameState state;
    buildValidatedFixture(&state, seq, 7);

    assert(state.moveCount == 7);
    assert(state.currentPlayer == AI);
    assert(state.status == GAME_PLAYING);
    assert(state.lastRow == 4);
    assert(state.lastCol == 1);

    int humanWins[COLS];
    int aiWins[COLS];
    assert(countImmediateWinsForPlayer(&state, HUMAN, humanWins) == 0);
    assert(countImmediateWinsForPlayer(&state, AI, aiWins) == 1);
    assert(aiWins[0] == 4);

    GameState snapshot = state;
    AIStats stats;
    int chosen = __real_getBestAIMove(&state, AI_DEFAULT_DEPTH, &stats);
    assertGameStatesEqual(&state, &snapshot);
    assert(chosen == 4);
    assert(isValidMove(&state, chosen));

    assert(makeMove(&state, chosen, NULL));
    assert(state.board[2][4] == AI);
    assert(state.moveCount == 8);
    assert(state.status == GAME_AI_WIN);
    assert(state.lastRow == 2 && state.lastCol == 4);
    assert(checkWin(&state, AI));

    int validCols[COLS];
    assert(getValidMoves(&state, validCols) == 0);
}

/* INT-E01: All four Human win fixtures (horizontal, vertical, /, \) */
static void testFixtureINT_E01(void) {
    /* INT-E01a: Horizontal */
    {
        const int seq[] = {0, 0, 1, 1, 2, 2};
        GameState state;
        buildValidatedFixture(&state, seq, 6);
        assert(state.moveCount == 6 && state.currentPlayer == HUMAN);
        assert(state.status == GAME_PLAYING);
        assert(state.lastRow == 4 && state.lastCol == 2);

        int humanWins[COLS];
        int aiWins[COLS];
        assert(countImmediateWinsForPlayer(&state, HUMAN, humanWins) == 1);
        assert(humanWins[0] == 3);
        assert(countImmediateWinsForPlayer(&state, AI, aiWins) == 0);

        assert(makeMove(&state, 3, NULL));
        assert(state.status == GAME_HUMAN_WIN);
        assert(state.moveCount == 7);
        assert(state.lastRow == 5 && state.lastCol == 3);
        for (int c = 0; c < COLS; c++) {
            assert(!isValidMove(&state, c));
        }
    }

    /* INT-E01b: Vertical */
    {
        const int seq[] = {0, 1, 0, 5, 0, 1};
        GameState state;
        buildValidatedFixture(&state, seq, 6);
        assert(state.moveCount == 6 && state.currentPlayer == HUMAN);
        assert(state.status == GAME_PLAYING);
        assert(state.lastRow == 4 && state.lastCol == 1);

        int humanWins[COLS];
        int aiWins[COLS];
        assert(countImmediateWinsForPlayer(&state, HUMAN, humanWins) == 1);
        assert(humanWins[0] == 0);
        assert(countImmediateWinsForPlayer(&state, AI, aiWins) == 0);

        assert(makeMove(&state, 0, NULL));
        assert(state.status == GAME_HUMAN_WIN);
        assert(state.moveCount == 7);
        assert(state.lastRow == 2 && state.lastCol == 0);
        for (int c = 0; c < COLS; c++) {
            assert(!isValidMove(&state, c));
        }
    }

    /* INT-E01c: Ascending diagonal (/) */
    {
        const int seq[] = {1, 2, 2, 3, 3, 4, 3, 4, 0, 4};
        GameState state;
        buildValidatedFixture(&state, seq, 10);
        assert(state.moveCount == 10 && state.currentPlayer == HUMAN);
        assert(state.status == GAME_PLAYING);
        assert(state.lastRow == 3 && state.lastCol == 4);

        int humanWins[COLS];
        assert(countImmediateWinsForPlayer(&state, HUMAN, humanWins) == 1);
        assert(humanWins[0] == 4);

        assert(makeMove(&state, 4, NULL));
        assert(state.status == GAME_HUMAN_WIN);
        assert(state.moveCount == 11);
        assert(state.lastRow == 2 && state.lastCol == 4);
        for (int c = 0; c < COLS; c++) {
            assert(!isValidMove(&state, c));
        }
    }

    /* INT-E01d: Descending diagonal (\) */
    {
        const int seq[] = {5, 4, 4, 3, 3, 2, 3, 2, 6, 2};
        GameState state;
        buildValidatedFixture(&state, seq, 10);
        assert(state.moveCount == 10 && state.currentPlayer == HUMAN);
        assert(state.status == GAME_PLAYING);
        assert(state.lastRow == 3 && state.lastCol == 2);

        int humanWins[COLS];
        assert(countImmediateWinsForPlayer(&state, HUMAN, humanWins) == 1);
        assert(humanWins[0] == 2);

        assert(makeMove(&state, 2, NULL));
        assert(state.status == GAME_HUMAN_WIN);
        assert(state.moveCount == 11);
        assert(state.lastRow == 2 && state.lastCol == 2);
        for (int c = 0; c < COLS; c++) {
            assert(!isValidMove(&state, c));
        }
    }
}

/* INT-E03: Controlled 41-move non-winning fixture ending in GAME_DRAW */
static void testFixtureINT_E03(void) {
    const int seq[41] = {
        0, 0, 0, 0, 0, 0,
        1, 1, 1, 1, 1, 1,
        2, 2, 2, 2, 2, 2,
        4,
        3, 3, 3, 3, 3, 3,
        4, 4, 4, 4, 4,
        5, 5, 5, 5, 5, 5,
        6, 6, 6, 6, 6
    };

    GameState state;
    buildValidatedFixture(&state, seq, 41);

    assert(state.moveCount == 41);
    assert(state.currentPlayer == AI);
    assert(state.status == GAME_PLAYING);
    assert(state.lastRow == 1);
    assert(state.lastCol == 6);
    assert(!checkWin(&state, HUMAN));
    assert(!checkWin(&state, AI));
    assert(!isBoardFull(&state));

    int validCols[COLS];
    assert(getValidMoves(&state, validCols) == 1);
    assert(validCols[0] == 6);

    int humanWins[COLS];
    int aiWins[COLS];
    assert(countImmediateWinsForPlayer(&state, HUMAN, humanWins) == 0);
    assert(countImmediateWinsForPlayer(&state, AI, aiWins) == 0);

    GameState snapshot = state;
    AIStats stats;
    int chosen = __real_getBestAIMove(&state, AI_DEFAULT_DEPTH, &stats);
    assertGameStatesEqual(&state, &snapshot);
    assert(chosen == 6);
    assert(isValidMove(&state, chosen));

    assert(makeMove(&state, chosen, NULL));
    assert(state.moveCount == TOTAL_CELLS);
    assert(state.status == GAME_DRAW);
    assert(state.lastRow == 0 && state.lastCol == 6);
    assert(isBoardFull(&state));
    assert(!checkWin(&state, HUMAN));
    assert(!checkWin(&state, AI));

    for (int c = 0; c < COLS; c++) {
        assert(!isValidMove(&state, c));
    }
}

int main(void) {
    printf("=== Connect Four Headless Integration Tests ===\n");
    printf("-- Part 1: Unmodified Production main.c Coordinator Tests --\n");
    RUN_INTEGRATION_TEST(testMainInitFailureExitsSafely);
    RUN_INTEGRATION_TEST(testMainFrameBarrierAndAIExecution);
    RUN_INTEGRATION_TEST(testMainPendingAICancelledByRestartAndMenu);
    RUN_INTEGRATION_TEST(testMainAIErrorActivationAndRecovery);

    printf("-- Part 2: Controlled GameState Fixture Tests (Engine + AI) --\n");
    RUN_INTEGRATION_TEST(testFixtureINT_D02);
    RUN_INTEGRATION_TEST(testFixtureINT_D03);
    RUN_INTEGRATION_TEST(testFixtureINT_E01);
    RUN_INTEGRATION_TEST(testFixtureINT_E03);

    printf("All %d headless integration test suites passed.\n", gTestsPassed);
    return 0;
}
