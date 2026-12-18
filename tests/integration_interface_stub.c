#include "interface.h"

#include <stddef.h>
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

#define STUB_MAX_ACTIONS 64
#define STUB_MAX_FRAMES  64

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

/* Stub control and inspection API shared with test_integration_headless.c */
void stubReset(void);
void stubSetInitFailure(bool fail);
void stubPushAction(UIActionType type, int column);
void stubIncrementAICalls(void);
int stubGetAICalls(void);
int stubGetInitCount(void);
int stubGetCloseCount(void);
int stubGetFrameCount(void);
const StubFrameSnapshot *stubGetFrame(int index);

static bool gSimulateInitFailure = false;
static UIAction gActionQueue[STUB_MAX_ACTIONS];
static int gActionCount = 0;
static int gActionCursor = 0;

static StubFrameSnapshot gFrames[STUB_MAX_FRAMES];
static int gFrameCount = 0;
static int gInitCount = 0;
static int gCloseCount = 0;
static int gAICalls = 0;

void stubReset(void) {
    gSimulateInitFailure = false;
    memset(gActionQueue, 0, sizeof(gActionQueue));
    gActionCount = 0;
    gActionCursor = 0;
    memset(gFrames, 0, sizeof(gFrames));
    gFrameCount = 0;
    gInitCount = 0;
    gCloseCount = 0;
    gAICalls = 0;
}

void stubSetInitFailure(bool fail) {
    gSimulateInitFailure = fail;
}

void stubPushAction(UIActionType type, int column) {
    CHECK(gActionCount < STUB_MAX_ACTIONS);
    gActionQueue[gActionCount].type = type;
    gActionQueue[gActionCount].column = column;
    gActionCount++;
}

void stubIncrementAICalls(void) {
    gAICalls++;
}

int stubGetAICalls(void) {
    return gAICalls;
}

int stubGetInitCount(void) {
    return gInitCount;
}

int stubGetCloseCount(void) {
    return gCloseCount;
}

int stubGetFrameCount(void) {
    return gFrameCount;
}

const StubFrameSnapshot *stubGetFrame(int index) {
    CHECK(index >= 0 && index < gFrameCount);
    return &gFrames[index];
}

void initInterface(UIContext *ui) {
    gInitCount++;

    if (ui == NULL) {
        return;
    }

    ui->currentScreen = SCREEN_MENU;
    ui->hoveredCol = -1;
    ui->aiTurnPending = false;
    ui->aiErrorActive = false;
    ui->shouldExit = gSimulateInitFailure;
}

void closeInterface(void) {
    gCloseCount++;
}

UIAction updateInterfaceInput(UIContext *ui, const GameState *state) {
    (void)state;

    UIAction action;
    action.type = UI_ACTION_NONE;
    action.column = -1;

    if (ui == NULL) {
        return action;
    }

    if (gActionCursor < gActionCount) {
        action = gActionQueue[gActionCursor++];
        if (action.type == UI_ACTION_EXIT) {
            ui->shouldExit = true;
        }
        return action;
    }

    /* Safety guard if script ends without an explicit UI_ACTION_EXIT */
    ui->shouldExit = true;
    action.type = UI_ACTION_EXIT;
    return action;
}

void renderInterface(const UIContext *ui, const GameState *state, const AIStats *stats) {
    if (ui == NULL) {
        return;
    }

    CHECK(gFrameCount < STUB_MAX_FRAMES);
    StubFrameSnapshot *snap = &gFrames[gFrameCount++];
    snap->currentScreen = ui->currentScreen;
    snap->aiTurnPending = ui->aiTurnPending;
    snap->aiErrorActive = ui->aiErrorActive;
    snap->shouldExit = ui->shouldExit;
    snap->aiCallsObserved = gAICalls;

    if (state != NULL) {
        snap->state = *state;
        snap->hasState = true;
    } else {
        snap->hasState = false;
    }

    if (stats != NULL) {
        snap->stats = *stats;
        snap->hasStats = true;
    } else {
        snap->hasStats = false;
    }
}
