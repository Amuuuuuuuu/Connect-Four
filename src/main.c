#include "ai.h"
#include "game.h"
#include "interface.h"

#include <stdbool.h>
#include <stddef.h>

/* Dispatches a single UI action produced by interface.c without duplicating rules. */
static void handleUIAction(UIAction action,
                           UIContext *ui,
                           GameState *state,
                           AIStats *aiStats) {
    switch (action.type) {
        case UI_ACTION_PLAY:
            ui->aiTurnPending = false;
            ui->aiErrorActive = false;
            ui->hoveredCol = -1;
            resetGame(state);
            resetAIStats(aiStats);
            ui->currentScreen = SCREEN_GAME;
            break;

        case UI_ACTION_INSTRUCTIONS:
            ui->aiTurnPending = false;
            ui->aiErrorActive = false;
            ui->hoveredCol = -1;
            ui->currentScreen = SCREEN_INSTRUCTIONS;
            break;

        case UI_ACTION_BACK_TO_MENU:
            ui->aiTurnPending = false;
            ui->aiErrorActive = false;
            ui->hoveredCol = -1;
            ui->currentScreen = SCREEN_MENU;
            break;

        case UI_ACTION_RESTART:
            ui->aiTurnPending = false;
            ui->aiErrorActive = false;
            ui->hoveredCol = -1;
            resetGame(state);
            resetAIStats(aiStats);
            ui->currentScreen = SCREEN_GAME;
            break;

        case UI_ACTION_EXIT:
            ui->aiTurnPending = false;
            ui->shouldExit = true;
            break;

        case UI_ACTION_COLUMN_CLICK:
            if (ui->currentScreen == SCREEN_GAME &&
                !ui->aiTurnPending &&
                !ui->aiErrorActive &&
                state->status == GAME_PLAYING &&
                state->currentPlayer == HUMAN &&
                isValidMove(state, action.column)) {
                if (makeMove(state, action.column, NULL)) {
                    if (state->status == GAME_PLAYING &&
                        state->currentPlayer == AI) {
                        ui->aiTurnPending = true;
                    } else {
                        ui->aiTurnPending = false;
                    }
                } else {
                    ui->aiTurnPending = false;
                    ui->aiErrorActive = true;
                }
            }
            break;

        case UI_ACTION_NONE:
        default:
            break;
    }
}

int main(void) {
    GameState state;
    AIStats aiStats;
    AIConfig aiConfig;
    UIContext ui;

    /* Initialize Game Engine, AI defaults, AI telemetry, and Raylib GUI */
    initGame(&state);
    aiConfig = getDefaultAIConfig();
    resetAIStats(&aiStats);
    initInterface(&ui);

    /* Exit safely if window initialization failed */
    if (ui.shouldExit) {
        return 1;
    }

    while (!ui.shouldExit) {
        /* 1. Capture frame-start snapshot so Human move renders before AI runs */
        bool aiWasPendingAtFrameStart = ui.aiTurnPending;

        /* 2. Poll Raylib input via interface layer */
        UIAction action = updateInterfaceInput(&ui, &state);

        /* 3. Dispatch UI event */
        handleUIAction(action, &ui, &state, &aiStats);

        /* 4. Execute synchronous AI search only if all six guards hold */
        if (aiWasPendingAtFrameStart &&
            ui.aiTurnPending &&
            ui.currentScreen == SCREEN_GAME &&
            !ui.aiErrorActive &&
            state.status == GAME_PLAYING &&
            state.currentPlayer == AI) {
            int aiCol = getBestAIMove(&state, aiConfig.maxDepth, &aiStats);

            if (isValidColumn(aiCol) &&
                isValidMove(&state, aiCol) &&
                makeMove(&state, aiCol, NULL)) {
                ui.aiTurnPending = false;
            } else {
                ui.aiTurnPending = false;
                ui.aiErrorActive = true;
            }
        }

        /* 5. Render current screen/state once per frame */
        if (!ui.shouldExit) {
            renderInterface(&ui, &state, &aiStats);
        }
    }

    closeInterface();
    return 0;
}
