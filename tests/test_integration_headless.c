#include "ai.h"
#include "game.h"
#include "interface.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                      \
    do {                                                      \
        if (!(condition)) {                                   \
            fprintf(stderr, "[FAIL] %s:%d: %s\n",              \
                    __FILE__, __LINE__, #condition);           \
            exit(EXIT_FAILURE);                               \
        }                                                     \
    } while (0)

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
    CHECK(a != NULL && b != NULL);
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            CHECK(a->board[r][c] == b->board[r][c]);
        }
    }
    CHECK(a->currentPlayer == b->currentPlayer);
    CHECK(a->moveCount == b->moveCount);
    CHECK(a->status == b->status);
    CHECK(a->lastRow == b->lastRow);
    CHECK(a->lastCol == b->lastCol);
}

/* =========================================================================
 * Part 1: Unmodified Production src/main.c Coordinator Integration Tests
 * ========================================================================= */

static void testMainInitFailureExitsSafely(void) {
    stubReset();
    gInjectedAIFailuresRemaining = 0;
    stubSetInitFailure(true);

    int rc = connect4_main();
    CHECK(rc == 1);
    CHECK(stubGetInitCount() == 1);
    CHECK(stubGetFrameCount() == 0);
    CHECK(stubGetCloseCount() == 0);
    CHECK(stubGetAICalls() == 0);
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
    CHECK(rc == 0);
    CHECK(stubGetInitCount() == 1);
    CHECK(stubGetCloseCount() == 1);
    CHECK(stubGetFrameCount() == 3);
    CHECK(stubGetAICalls() == 1);

    /* Frame 1 (index 0): PLAY, empty game screen */
    const StubFrameSnapshot *frame1 = stubGetFrame(0);
    CHECK(frame1->currentScreen == SCREEN_GAME);
    CHECK(!frame1->aiTurnPending);
    CHECK(!frame1->aiErrorActive);
    CHECK(frame1->hasState);
    CHECK(frame1->state.moveCount == 0);
    CHECK(frame1->state.currentPlayer == HUMAN);
    CHECK(frame1->state.status == GAME_PLAYING);
    CHECK(frame1->aiCallsObserved == 0);

    /* Frame 2 (index 1): COLUMN_CLICK(3), Human move rendered, AI pending, zero AI calls */
    const StubFrameSnapshot *frame2 = stubGetFrame(1);
    CHECK(frame2->currentScreen == SCREEN_GAME);
    CHECK(frame2->aiTurnPending);
    CHECK(!frame2->aiErrorActive);
    CHECK(frame2->hasState);
    CHECK(frame2->state.moveCount == 1);
    CHECK(frame2->state.currentPlayer == AI);
    CHECK(frame2->state.status == GAME_PLAYING);
    CHECK(frame2->state.lastRow == 5);
    CHECK(frame2->state.lastCol == 3);
    CHECK(frame2->state.board[5][3] == HUMAN);
    CHECK(frame2->aiCallsObserved == 0);

    /* Frame 3 (index 2): NONE, AI executes, Yellow move rendered, one AI call */
    const StubFrameSnapshot *frame3 = stubGetFrame(2);
    CHECK(frame3->currentScreen == SCREEN_GAME);
    CHECK(!frame3->aiTurnPending);
    CHECK(!frame3->aiErrorActive);
    CHECK(frame3->hasState);
    CHECK(frame3->state.moveCount == 2);
    CHECK(frame3->state.currentPlayer == HUMAN);
    CHECK(frame3->state.status == GAME_PLAYING);
    CHECK(isValidColumn(frame3->state.lastCol));
    CHECK(frame3->state.lastRow >= 0 && frame3->state.lastRow < ROWS);
    CHECK(frame3->state.board[frame3->state.lastRow][frame3->state.lastCol] == AI);
    CHECK(frame3->aiCallsObserved == 1);
    CHECK(frame3->hasStats);
    CHECK(frame3->stats.searchDepth == AI_DEFAULT_DEPTH);
    CHECK(frame3->stats.nodesExplored > 0);
    CHECK(frame3->stats.bestCol == frame3->state.lastCol);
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

    CHECK(connect4_main() == 0);
    CHECK(stubGetCloseCount() == 1);
    CHECK(stubGetAICalls() == 0);
    CHECK(stubGetFrameCount() == 3);

    const StubFrameSnapshot *afterRestart = stubGetFrame(2);
    CHECK(afterRestart->currentScreen == SCREEN_GAME);
    CHECK(!afterRestart->aiTurnPending);
    CHECK(!afterRestart->aiErrorActive);
    CHECK(afterRestart->state.moveCount == 0);
    CHECK(afterRestart->state.currentPlayer == HUMAN);
    CHECK(afterRestart->state.status == GAME_PLAYING);
    CHECK(afterRestart->state.lastRow == -1);
    CHECK(afterRestart->state.lastCol == -1);
    CHECK(afterRestart->stats.nodesExplored == 0);

    /* Subcase B: BACK_TO_MENU cancels pending AI, then PLAY starts a clean game */
    stubReset();
    gInjectedAIFailuresRemaining = 0;

    stubPushAction(UI_ACTION_PLAY, -1);
    stubPushAction(UI_ACTION_COLUMN_CLICK, 3); /* Sets aiTurnPending = true */
    stubPushAction(UI_ACTION_BACK_TO_MENU, -1);
    stubPushAction(UI_ACTION_PLAY, -1);
    stubPushAction(UI_ACTION_EXIT, -1);

    CHECK(connect4_main() == 0);
    CHECK(stubGetCloseCount() == 1);
    CHECK(stubGetAICalls() == 0);
    CHECK(stubGetFrameCount() == 4);

    const StubFrameSnapshot *menuFrame = stubGetFrame(2);
    CHECK(menuFrame->currentScreen == SCREEN_MENU);
    CHECK(!menuFrame->aiTurnPending);
    CHECK(!menuFrame->aiErrorActive);

    const StubFrameSnapshot *replayFrame = stubGetFrame(3);
    CHECK(replayFrame->currentScreen == SCREEN_GAME);
    CHECK(!replayFrame->aiTurnPending);
    CHECK(!replayFrame->aiErrorActive);
    CHECK(replayFrame->state.moveCount == 0);
    CHECK(replayFrame->state.currentPlayer == HUMAN);
    CHECK(replayFrame->state.status == GAME_PLAYING);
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

    CHECK(connect4_main() == 0);
    CHECK(stubGetCloseCount() == 1);
    CHECK(stubGetFrameCount() == 12);
    CHECK(stubGetAICalls() == 3);
    CHECK(gInjectedAIFailuresRemaining == 0);

    /* Frame 3: First injected AI failure leaves state untouched and sets aiErrorActive */
    const StubFrameSnapshot *fail1 = stubGetFrame(2);
    CHECK(fail1->aiErrorActive);
    CHECK(!fail1->aiTurnPending);
    CHECK(fail1->aiCallsObserved == 1);
    CHECK(fail1->state.moveCount == 1);
    CHECK(fail1->state.currentPlayer == AI);
    CHECK(fail1->state.status == GAME_PLAYING);
    CHECK(fail1->state.lastRow == 5 && fail1->state.lastCol == 3);

    /* Frame 4: Board input during AI error cannot alter GameState */
    const StubFrameSnapshot *blocked1 = stubGetFrame(3);
    CHECK(blocked1->aiErrorActive);
    CHECK(!blocked1->aiTurnPending);
    assertGameStatesEqual(&blocked1->state, &fail1->state);
    CHECK(blocked1->state.board[5][2] == EMPTY);

    /* Frame 5: RESTART recovers into a clean Human-first game */
    const StubFrameSnapshot *restartRec = stubGetFrame(4);
    CHECK(restartRec->currentScreen == SCREEN_GAME);
    CHECK(!restartRec->aiErrorActive);
    CHECK(!restartRec->aiTurnPending);
    CHECK(restartRec->state.moveCount == 0);
    CHECK(restartRec->state.currentPlayer == HUMAN);
    CHECK(restartRec->state.status == GAME_PLAYING);
    CHECK(restartRec->stats.nodesExplored == 0);

    /* Frame 7: Second injected AI failure */
    const StubFrameSnapshot *fail2 = stubGetFrame(6);
    CHECK(fail2->aiErrorActive);
    CHECK(!fail2->aiTurnPending);
    CHECK(fail2->aiCallsObserved == 2);
    CHECK(fail2->state.moveCount == 1);
    CHECK(fail2->state.currentPlayer == AI);

    /* Frame 8: Board input during second AI error cannot alter GameState */
    const StubFrameSnapshot *blocked2 = stubGetFrame(7);
    CHECK(blocked2->aiErrorActive);
    assertGameStatesEqual(&blocked2->state, &fail2->state);
    CHECK(blocked2->state.board[5][4] == EMPTY);

    /* Frame 9 & 10: BACK_TO_MENU then PLAY starts a clean new game */
    const StubFrameSnapshot *menuRec = stubGetFrame(8);
    CHECK(menuRec->currentScreen == SCREEN_MENU);
    CHECK(!menuRec->aiErrorActive);
    CHECK(!menuRec->aiTurnPending);

    const StubFrameSnapshot *playRec = stubGetFrame(9);
    CHECK(playRec->currentScreen == SCREEN_GAME);
    CHECK(!playRec->aiErrorActive);
    CHECK(!playRec->aiTurnPending);
    CHECK(playRec->state.moveCount == 0);
    CHECK(playRec->state.currentPlayer == HUMAN);
    CHECK(playRec->state.status == GAME_PLAYING);

    /* Frame 11 & 12: New game operates normally with real AI response */
    const StubFrameSnapshot *postRecHuman = stubGetFrame(10);
    CHECK(postRecHuman->state.moveCount == 1);
    CHECK(postRecHuman->aiTurnPending);

    const StubFrameSnapshot *postRecAI = stubGetFrame(11);
    CHECK(postRecAI->aiCallsObserved == 3);
    CHECK(!postRecAI->aiErrorActive);
    CHECK(!postRecAI->aiTurnPending);
    CHECK(postRecAI->state.moveCount == 2);
    CHECK(postRecAI->state.currentPlayer == HUMAN);
    CHECK(postRecAI->stats.nodesExplored > 0);
}

/* =========================================================================
 * Part 2: Controlled GameState Fixture Tests (Game Engine + AI directly)
 * ========================================================================= */

static void buildValidatedFixture(GameState *outState, const int *moves, int count) {
    CHECK(outState != NULL);
    initGame(outState);
    for (int i = 0; i < count; i++) {
        CHECK(outState->status == GAME_PLAYING);
        CHECK(makeMove(outState, moves[i], NULL));
        CHECK(outState->status == GAME_PLAYING);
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
            CHECK(makeMove(&probe, c, NULL));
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

    CHECK(state.moveCount == 5);
    CHECK(state.currentPlayer == AI);
    CHECK(state.status == GAME_PLAYING);
    CHECK(state.lastRow == 5);
    CHECK(state.lastCol == 2);

    int humanWins[COLS];
    int aiWins[COLS];
    CHECK(countImmediateWinsForPlayer(&state, HUMAN, humanWins) == 1);
    CHECK(humanWins[0] == 3);
    CHECK(countImmediateWinsForPlayer(&state, AI, aiWins) == 0);

    GameState snapshot = state;
    AIStats stats;
    int chosen = __real_getBestAIMove(&state, AI_DEFAULT_DEPTH, &stats);
    assertGameStatesEqual(&state, &snapshot);
    CHECK(chosen == 3);
    CHECK(isValidMove(&state, chosen));

    CHECK(makeMove(&state, chosen, NULL));
    CHECK(state.board[5][3] == AI);
    CHECK(state.moveCount == 6);
    CHECK(state.currentPlayer == HUMAN);
    CHECK(state.status == GAME_PLAYING);
    CHECK(state.lastRow == 5 && state.lastCol == 3);
}

/* INT-D03: Controlled immediate AI winning move fixture (AI must win on col 4) */
static void testFixtureINT_D03(void) {
    const int seq[] = {0, 4, 1, 4, 0, 4, 1};
    GameState state;
    buildValidatedFixture(&state, seq, 7);

    CHECK(state.moveCount == 7);
    CHECK(state.currentPlayer == AI);
    CHECK(state.status == GAME_PLAYING);
    CHECK(state.lastRow == 4);
    CHECK(state.lastCol == 1);

    int humanWins[COLS];
    int aiWins[COLS];
    CHECK(countImmediateWinsForPlayer(&state, HUMAN, humanWins) == 0);
    CHECK(countImmediateWinsForPlayer(&state, AI, aiWins) == 1);
    CHECK(aiWins[0] == 4);

    GameState snapshot = state;
    AIStats stats;
    int chosen = __real_getBestAIMove(&state, AI_DEFAULT_DEPTH, &stats);
    assertGameStatesEqual(&state, &snapshot);
    CHECK(chosen == 4);
    CHECK(isValidMove(&state, chosen));

    CHECK(makeMove(&state, chosen, NULL));
    CHECK(state.board[2][4] == AI);
    CHECK(state.moveCount == 8);
    CHECK(state.status == GAME_AI_WIN);
    CHECK(state.lastRow == 2 && state.lastCol == 4);
    CHECK(checkWin(&state, AI));

    int validCols[COLS];
    CHECK(getValidMoves(&state, validCols) == 0);
}

/* INT-E01: All four Human win fixtures (horizontal, vertical, /, \) */
static void testFixtureINT_E01(void) {
    /* INT-E01a: Horizontal */
    {
        const int seq[] = {0, 0, 1, 1, 2, 2};
        GameState state;
        buildValidatedFixture(&state, seq, 6);
        CHECK(state.moveCount == 6 && state.currentPlayer == HUMAN);
        CHECK(state.status == GAME_PLAYING);
        CHECK(state.lastRow == 4 && state.lastCol == 2);

        int humanWins[COLS];
        int aiWins[COLS];
        CHECK(countImmediateWinsForPlayer(&state, HUMAN, humanWins) == 1);
        CHECK(humanWins[0] == 3);
        CHECK(countImmediateWinsForPlayer(&state, AI, aiWins) == 0);

        CHECK(makeMove(&state, 3, NULL));
        CHECK(state.status == GAME_HUMAN_WIN);
        CHECK(state.moveCount == 7);
        CHECK(state.lastRow == 5 && state.lastCol == 3);
        for (int c = 0; c < COLS; c++) {
            CHECK(!isValidMove(&state, c));
        }
    }

    /* INT-E01b: Vertical */
    {
        const int seq[] = {0, 1, 0, 5, 0, 1};
        GameState state;
        buildValidatedFixture(&state, seq, 6);
        CHECK(state.moveCount == 6 && state.currentPlayer == HUMAN);
        CHECK(state.status == GAME_PLAYING);
        CHECK(state.lastRow == 4 && state.lastCol == 1);

        int humanWins[COLS];
        int aiWins[COLS];
        CHECK(countImmediateWinsForPlayer(&state, HUMAN, humanWins) == 1);
        CHECK(humanWins[0] == 0);
        CHECK(countImmediateWinsForPlayer(&state, AI, aiWins) == 0);

        CHECK(makeMove(&state, 0, NULL));
        CHECK(state.status == GAME_HUMAN_WIN);
        CHECK(state.moveCount == 7);
        CHECK(state.lastRow == 2 && state.lastCol == 0);
        for (int c = 0; c < COLS; c++) {
            CHECK(!isValidMove(&state, c));
        }
    }

    /* INT-E01c: Ascending diagonal (/) */
    {
        const int seq[] = {1, 2, 2, 3, 3, 4, 3, 4, 0, 4};
        GameState state;
        buildValidatedFixture(&state, seq, 10);
        CHECK(state.moveCount == 10 && state.currentPlayer == HUMAN);
        CHECK(state.status == GAME_PLAYING);
        CHECK(state.lastRow == 3 && state.lastCol == 4);

        int humanWins[COLS];
        CHECK(countImmediateWinsForPlayer(&state, HUMAN, humanWins) == 1);
        CHECK(humanWins[0] == 4);

        CHECK(makeMove(&state, 4, NULL));
        CHECK(state.status == GAME_HUMAN_WIN);
        CHECK(state.moveCount == 11);
        CHECK(state.lastRow == 2 && state.lastCol == 4);
        for (int c = 0; c < COLS; c++) {
            CHECK(!isValidMove(&state, c));
        }
    }

    /* INT-E01d: Descending diagonal (\) */
    {
        const int seq[] = {5, 4, 4, 3, 3, 2, 3, 2, 6, 2};
        GameState state;
        buildValidatedFixture(&state, seq, 10);
        CHECK(state.moveCount == 10 && state.currentPlayer == HUMAN);
        CHECK(state.status == GAME_PLAYING);
        CHECK(state.lastRow == 3 && state.lastCol == 2);

        int humanWins[COLS];
        CHECK(countImmediateWinsForPlayer(&state, HUMAN, humanWins) == 1);
        CHECK(humanWins[0] == 2);

        CHECK(makeMove(&state, 2, NULL));
        CHECK(state.status == GAME_HUMAN_WIN);
        CHECK(state.moveCount == 11);
        CHECK(state.lastRow == 2 && state.lastCol == 2);
        for (int c = 0; c < COLS; c++) {
            CHECK(!isValidMove(&state, c));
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

    CHECK(state.moveCount == 41);
    CHECK(state.currentPlayer == AI);
    CHECK(state.status == GAME_PLAYING);
    CHECK(state.lastRow == 1);
    CHECK(state.lastCol == 6);
    CHECK(!checkWin(&state, HUMAN));
    CHECK(!checkWin(&state, AI));
    CHECK(!isBoardFull(&state));

    int validCols[COLS];
    CHECK(getValidMoves(&state, validCols) == 1);
    CHECK(validCols[0] == 6);

    int humanWins[COLS];
    int aiWins[COLS];
    CHECK(countImmediateWinsForPlayer(&state, HUMAN, humanWins) == 0);
    CHECK(countImmediateWinsForPlayer(&state, AI, aiWins) == 0);

    GameState snapshot = state;
    AIStats stats;
    int chosen = __real_getBestAIMove(&state, AI_DEFAULT_DEPTH, &stats);
    assertGameStatesEqual(&state, &snapshot);
    CHECK(chosen == 6);
    CHECK(isValidMove(&state, chosen));

    CHECK(makeMove(&state, chosen, NULL));
    CHECK(state.moveCount == TOTAL_CELLS);
    CHECK(state.status == GAME_DRAW);
    CHECK(state.lastRow == 0 && state.lastCol == 6);
    CHECK(isBoardFull(&state));
    CHECK(!checkWin(&state, HUMAN));
    CHECK(!checkWin(&state, AI));

    for (int c = 0; c < COLS; c++) {
        CHECK(!isValidMove(&state, c));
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
