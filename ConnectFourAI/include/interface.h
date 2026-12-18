#ifndef INTERFACE_H
#define INTERFACE_H

#include "ai.h"
#include "game.h"

#include <stdbool.h>

/* Fixed desktop window dimensions and target frame rate */
#define UI_WINDOW_WIDTH   1000
#define UI_WINDOW_HEIGHT  800
#define UI_TARGET_FPS     60

/* Board and grid geometry (6 rows x 7 columns, 88 px cells, 16 px padding) */
#define UI_BOARD_X        40
#define UI_BOARD_Y        170
#define UI_BOARD_PADDING  16
#define UI_CELL_SIZE      88
#define UI_GRID_WIDTH     (COLS * UI_CELL_SIZE)
#define UI_GRID_HEIGHT    (ROWS * UI_CELL_SIZE)
#define UI_BOARD_WIDTH    (UI_GRID_WIDTH + (2 * UI_BOARD_PADDING))
#define UI_BOARD_HEIGHT   (UI_GRID_HEIGHT + (2 * UI_BOARD_PADDING))
#define UI_DISC_RADIUS    35

/* Top rail geometry above the board (AI error, end-game banner, hover preview) */
#define UI_RAIL_X         UI_BOARD_X
#define UI_RAIL_Y         96
#define UI_RAIL_WIDTH     UI_BOARD_WIDTH
#define UI_RAIL_HEIGHT    58

/* Right sidebar geometry */
#define UI_SIDEBAR_X      712
#define UI_SIDEBAR_WIDTH  248

/* Application screens */
typedef enum {
    SCREEN_MENU = 0,
    SCREEN_INSTRUCTIONS = 1,
    SCREEN_GAME = 2
} AppScreen;

/* Discrete UI actions produced by interface.c and handled by main.c */
typedef enum {
    UI_ACTION_NONE = 0,
    UI_ACTION_PLAY = 1,
    UI_ACTION_INSTRUCTIONS = 2,
    UI_ACTION_BACK_TO_MENU = 3,
    UI_ACTION_EXIT = 4,
    UI_ACTION_COLUMN_CLICK = 5,
    UI_ACTION_RESTART = 6
} UIActionType;

/* Event payload returned by updateInterfaceInput() */
typedef struct {
    UIActionType type;
    int column; /* Valid column [0, COLS - 1] for UI_ACTION_COLUMN_CLICK; -1 otherwise */
} UIAction;

/*
 * Transient GUI state owned by main.c and passed to interface.c.
 * Does not duplicate board cells, move history, or game rules.
 */
typedef struct {
    AppScreen currentScreen;
    int hoveredCol;
    bool aiTurnPending;
    bool aiErrorActive;
    bool shouldExit;
} UIContext;

/* Initializes the 1000x800 Raylib window, target FPS, and initial UIContext state. */
void initInterface(UIContext *ui);

/* Closes the Raylib window and releases graphics resources cleanly. */
void closeInterface(void);

/*
 * Reads Raylib window/mouse input, updates transient hover state (hoveredCol),
 * detects button clicks and playable column clicks using read-only GameState
 * inspection, and returns the resulting UIAction without modifying GameState.
 */
UIAction updateInterfaceInput(UIContext *ui, const GameState *state);

/*
 * Renders the active screen (Menu, Instructions, or Game) using BeginDrawing()
 * through EndDrawing() from read-only UIContext, GameState, and AIStats.
 * Enforces Top Rail priority: AI Error Banner -> Terminal Banner -> Active Display.
 */
void renderInterface(const UIContext *ui, const GameState *state, const AIStats *stats);

#endif /* INTERFACE_H */
