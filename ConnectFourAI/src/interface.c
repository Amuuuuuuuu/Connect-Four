#include "interface.h"

#include "raylib.h"

#include <stddef.h>
#include <stdio.h>

/* Approved Dark Navy + Blue Board + Red/Yellow color palette */
static const Color COL_BG_NAVY         = { 13, 21, 38, 255 };
static const Color COL_CARD_BG         = { 22, 34, 61, 255 };
static const Color COL_CARD_BORDER     = { 48, 70, 112, 255 };
static const Color COL_BOARD_BLUE      = { 25, 84, 189, 255 };
static const Color COL_BOARD_TRIM      = { 17, 58, 135, 255 };
static const Color COL_SLOT_EMPTY      = { 15, 24, 44, 255 };
static const Color COL_SLOT_RIM        = { 12, 38, 92, 255 };

static const Color COL_HUMAN_RED       = { 220, 48, 56, 255 };
static const Color COL_HUMAN_HIGHLIGHT = { 242, 85, 92, 255 };
static const Color COL_HUMAN_PREVIEW   = { 220, 48, 56, 115 };

static const Color COL_AI_YELLOW       = { 245, 196, 36, 255 };
static const Color COL_AI_HIGHLIGHT    = { 255, 222, 89, 255 };

static const Color COL_BTN_PRIMARY     = { 37, 110, 224, 255 };
static const Color COL_BTN_PRIMARY_HOV = { 56, 132, 245, 255 };
static const Color COL_BTN_SECOND      = { 42, 61, 98, 255 };
static const Color COL_BTN_SECOND_HOV  = { 58, 82, 128, 255 };
static const Color COL_BTN_EXIT_HOV    = { 170, 48, 58, 255 };

static const Color COL_TEXT_PRIMARY    = { 240, 244, 252, 255 };
static const Color COL_TEXT_SECONDARY  = { 164, 179, 206, 255 };

static const Color COL_ACCENT_WIN      = { 46, 204, 113, 255 };
static const Color COL_ACCENT_DRAW     = { 148, 163, 184, 255 };
static const Color COL_ACCENT_ERROR    = { 239, 68, 68, 255 };
static const Color COL_COL_HOVER_TINT  = { 255, 255, 255, 22 };
static const Color COL_LAST_MOVE_RING  = { 240, 244, 252, 220 };

/* Fixed button rectangles matching the 1000x800 approved layout */
static Rectangle getMenuPlayRect(void)         { return (Rectangle){ 360.0f, 370.0f, 280.0f, 58.0f }; }
static Rectangle getMenuInstructionsRect(void) { return (Rectangle){ 360.0f, 448.0f, 280.0f, 58.0f }; }
static Rectangle getMenuExitRect(void)         { return (Rectangle){ 360.0f, 526.0f, 280.0f, 58.0f }; }
static Rectangle getInstructionsBackRect(void) { return (Rectangle){ 380.0f, 688.0f, 240.0f, 52.0f }; }
static Rectangle getGameRestartRect(void)      { return (Rectangle){ (float)UI_SIDEBAR_X, 606.0f, (float)UI_SIDEBAR_WIDTH, 54.0f }; }
static Rectangle getGameMenuRect(void)         { return (Rectangle){ (float)UI_SIDEBAR_X, 674.0f, (float)UI_SIDEBAR_WIDTH, 56.0f }; }

/* Draws a rounded card with a crisp 2 px border (version-safe across Raylib 4.x/5.x) */
static void drawBorderedCard(Rectangle rect, float roundness, Color fill, Color border) {
    DrawRectangleRounded(rect, roundness, 12, border);
    Rectangle inner = {
        rect.x + 2.0f,
        rect.y + 2.0f,
        rect.width - 4.0f,
        rect.height - 4.0f
    };
    DrawRectangleRounded(inner, roundness, 12, fill);
}

/* Draws centered text horizontally within [x, x + width] */
static void drawCenteredText(const char *text, int centerX, int y, int fontSize, Color color) {
    int textWidth = MeasureText(text, fontSize);
    DrawText(text, centerX - textWidth / 2, y, fontSize, color);
}

/* Draws an interactive rounded button with hover feedback */
static void drawButton(Rectangle rect, const char *label, int fontSize, Color baseColor, Color hoverColor, Vector2 mousePos) {
    bool hovered = CheckCollisionPointRec(mousePos, rect);
    Color fill = hovered ? hoverColor : baseColor;
    Color border = hovered ? COL_TEXT_PRIMARY : COL_CARD_BORDER;

    drawBorderedCard(rect, 0.20f, fill, border);

    int textWidth = MeasureText(label, fontSize);
    int textX = (int)(rect.x + (rect.width - (float)textWidth) * 0.5f);
    int textY = (int)(rect.y + (rect.height - (float)fontSize) * 0.5f);
    DrawText(label, textX, textY, fontSize, COL_TEXT_PRIMARY);
}

/* Draws a disc with inner highlight for visual clarity */
static void drawDisc(int cx, int cy, int radius, Color mainColor, Color highlightColor) {
    DrawCircle(cx, cy, (float)radius, mainColor);
    if (radius > 8) {
        DrawCircle(cx - radius / 7, cy - radius / 7, (float)(radius - 8), highlightColor);
    }
}

/* Returns true if the active game state permits Human board interaction */
static bool canAcceptHumanBoardInput(const UIContext *ui, const GameState *state) {
    if (ui == NULL || state == NULL) {
        return false;
    }

    return (ui->currentScreen == SCREEN_GAME &&
            state->status == GAME_PLAYING &&
            state->currentPlayer == HUMAN &&
            !ui->aiTurnPending &&
            !ui->aiErrorActive);
}

/* Maps mouse coordinates to a column [0, COLS - 1] across rail + board bounds, or -1 */
static int computeHoveredColumn(Vector2 mousePos) {
    float gridLeft = (float)(UI_BOARD_X + UI_BOARD_PADDING);
    float gridRight = gridLeft + (float)UI_GRID_WIDTH;
    float activeTop = (float)UI_RAIL_Y;
    float activeBottom = (float)(UI_BOARD_Y + UI_BOARD_HEIGHT);

    if (mousePos.x < gridLeft || mousePos.x >= gridRight ||
        mousePos.y < activeTop || mousePos.y >= activeBottom) {
        return -1;
    }

    int col = (int)((mousePos.x - gridLeft) / (float)UI_CELL_SIZE);
    return isValidColumn(col) ? col : -1;
}

static void renderMenuScreen(Vector2 mousePos) {
    int centerX = UI_WINDOW_WIDTH / 2;

    drawCenteredText("CONNECT FOUR AI", centerX, 145, 52, COL_TEXT_PRIMARY);
    drawCenteredText("Human (Red) vs. AI (Yellow) — MiniMax & Alpha-Beta Pruning",
                     centerX, 212, 20, COL_TEXT_SECONDARY);

    /* Decorative alternating preview discs */
    for (int i = 0; i < 4; i++) {
        int cx = centerX - 96 + i * 64;
        if (i % 2 == 0) {
            drawDisc(cx, 295, 20, COL_HUMAN_RED, COL_HUMAN_HIGHLIGHT);
        } else {
            drawDisc(cx, 295, 20, COL_AI_YELLOW, COL_AI_HIGHLIGHT);
        }
    }

    drawButton(getMenuPlayRect(), "PLAY", 24, COL_BTN_PRIMARY, COL_BTN_PRIMARY_HOV, mousePos);
    drawButton(getMenuInstructionsRect(), "INSTRUCTIONS", 22, COL_BTN_SECOND, COL_BTN_SECOND_HOV, mousePos);
    drawButton(getMenuExitRect(), "EXIT", 22, COL_BTN_SECOND, COL_BTN_EXIT_HOV, mousePos);

    drawCenteredText("C11 + Raylib | 6x7 Board | Depth-Limited Alpha-Beta Search",
                     centerX, 740, 18, COL_TEXT_SECONDARY);
}

static void renderInstructionsScreen(Vector2 mousePos) {
    int centerX = UI_WINDOW_WIDTH / 2;
    Rectangle card = { 120.0f, 90.0f, 760.0f, 570.0f };

    drawBorderedCard(card, 0.05f, COL_CARD_BG, COL_CARD_BORDER);
    drawCenteredText("HOW TO PLAY", centerX, 122, 36, COL_TEXT_PRIMARY);

    int textX = 165;
    int y = 195;
    int lineStep = 48;

    DrawCircle(textX - 18, y + 11, 8.0f, COL_HUMAN_RED);
    DrawText("Human plays RED and always makes the opening move.", textX, y, 21, COL_TEXT_PRIMARY);
    y += lineStep;

    DrawCircle(textX - 18, y + 11, 8.0f, COL_AI_YELLOW);
    DrawText("AI plays YELLOW using MiniMax with Alpha-Beta Pruning.", textX, y, 21, COL_TEXT_PRIMARY);
    y += lineStep;

    DrawCircle(textX - 18, y + 11, 6.0f, COL_BTN_PRIMARY_HOV);
    DrawText("Click any available column to drop a piece under gravity.", textX, y, 21, COL_TEXT_PRIMARY);
    y += lineStep;

    DrawCircle(textX - 18, y + 11, 6.0f, COL_ACCENT_WIN);
    DrawText("Connect 4 pieces horizontally, vertically, or diagonally to win.", textX, y, 21, COL_TEXT_PRIMARY);
    y += lineStep;

    DrawCircle(textX - 18, y + 11, 6.0f, COL_ACCENT_DRAW);
    DrawText("If all 42 slots fill without 4-in-a-row, the match is a draw.", textX, y, 21, COL_TEXT_PRIMARY);
    y += lineStep;

    DrawCircle(textX - 18, y + 11, 6.0f, COL_CARD_BORDER);
    DrawText("Use RESTART at any time to start a new game immediately.", textX, y, 21, COL_TEXT_PRIMARY);

    drawCenteredText("Search Depth: 6 plies | Center-First Ordering | Gravity-Aware Heuristic",
                     centerX, 585, 18, COL_TEXT_SECONDARY);

    drawButton(getInstructionsBackRect(), "BACK TO MENU", 21, COL_BTN_SECOND, COL_BTN_SECOND_HOV, mousePos);
}

/* Top Rail priority: 1. AI Error Banner -> 2. Terminal Banner -> 3. Active Gameplay */
static void renderTopRail(const UIContext *ui, const GameState *state) {
    Rectangle railRect = {
        (float)UI_RAIL_X,
        (float)UI_RAIL_Y,
        (float)UI_RAIL_WIDTH,
        (float)UI_RAIL_HEIGHT
    };
    int railCenterX = UI_RAIL_X + UI_RAIL_WIDTH / 2;
    int railCenterY = UI_RAIL_Y + UI_RAIL_HEIGHT / 2;

    /* Priority 1: AI Error Banner (even when state->status == GAME_PLAYING) */
    if (ui->aiErrorActive) {
        drawBorderedCard(railRect, 0.18f, COL_CARD_BG, COL_ACCENT_ERROR);
        drawCenteredText("AI ERROR: Unable to compute move. Click RESTART or MAIN MENU.",
                         railCenterX, UI_RAIL_Y + 18, 19, COL_ACCENT_ERROR);
        return;
    }

    /* Priority 2: Terminal Game Banner (Win / Loss / Draw) */
    if (state->status != GAME_PLAYING) {
        Color accent = COL_ACCENT_DRAW;
        const char *bannerText = "DRAW! — Board is full. Click RESTART to play again";

        if (state->status == GAME_HUMAN_WIN) {
            accent = COL_ACCENT_WIN;
            bannerText = "YOU WIN! — Click RESTART to play again";
        } else if (state->status == GAME_AI_WIN) {
            accent = COL_AI_YELLOW;
            bannerText = "AI WINS! — Click RESTART to play again";
        }

        drawBorderedCard(railRect, 0.18f, COL_CARD_BG, accent);
        drawCenteredText(bannerText, railCenterX, UI_RAIL_Y + 18, 21, accent);
        return;
    }

    /* Priority 3: Active Gameplay Display */
    drawBorderedCard(railRect, 0.18f, COL_CARD_BG, COL_CARD_BORDER);

    if (ui->aiTurnPending || state->currentPlayer == AI) {
        int textW = MeasureText("AI THINKING...", 22);
        DrawCircle(railCenterX - textW / 2 - 20, railCenterY, 9.0f, COL_AI_YELLOW);
        DrawText("AI THINKING...", railCenterX - textW / 2, UI_RAIL_Y + 18, 22, COL_AI_YELLOW);
        return;
    }

    if (isValidColumn(ui->hoveredCol)) {
        int colCenterX = UI_BOARD_X + UI_BOARD_PADDING +
                         ui->hoveredCol * UI_CELL_SIZE + UI_CELL_SIZE / 2;

        if (isValidMove(state, ui->hoveredCol)) {
            DrawCircle(colCenterX, railCenterY, 22.0f, COL_HUMAN_PREVIEW);
            DrawCircle(colCenterX, railCenterY, 15.0f, COL_HUMAN_HIGHLIGHT);
        } else {
            drawCenteredText("FULL", colCenterX, UI_RAIL_Y + 19, 18, COL_ACCENT_ERROR);
        }
    } else {
        drawCenteredText("Hover a column and click to drop your Red piece",
                         railCenterX, UI_RAIL_Y + 19, 19, COL_TEXT_SECONDARY);
    }
}

static void renderBoard(const UIContext *ui, const GameState *state) {
    Rectangle boardRect = {
        (float)UI_BOARD_X,
        (float)UI_BOARD_Y,
        (float)UI_BOARD_WIDTH,
        (float)UI_BOARD_HEIGHT
    };
    drawBorderedCard(boardRect, 0.04f, COL_BOARD_BLUE, COL_BOARD_TRIM);

    /* Subtle column hover highlight during active Human turn */
    if (canAcceptHumanBoardInput(ui, state) && isValidMove(state, ui->hoveredCol)) {
        int colX = UI_BOARD_X + UI_BOARD_PADDING + ui->hoveredCol * UI_CELL_SIZE;
        DrawRectangle(colX,
                      UI_BOARD_Y + UI_BOARD_PADDING,
                      UI_CELL_SIZE,
                      UI_GRID_HEIGHT,
                      COL_COL_HOVER_TINT);
    }

    /* Draw all 42 cells directly from GameState */
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            int cx = UI_BOARD_X + UI_BOARD_PADDING + c * UI_CELL_SIZE + UI_CELL_SIZE / 2;
            int cy = UI_BOARD_Y + UI_BOARD_PADDING + r * UI_CELL_SIZE + UI_CELL_SIZE / 2;
            int cell = state->board[r][c];

            /* Cavity rim */
            DrawCircle(cx, cy, (float)(UI_DISC_RADIUS + 2), COL_SLOT_RIM);

            if (cell == HUMAN) {
                drawDisc(cx, cy, UI_DISC_RADIUS, COL_HUMAN_RED, COL_HUMAN_HIGHLIGHT);
            } else if (cell == AI) {
                drawDisc(cx, cy, UI_DISC_RADIUS, COL_AI_YELLOW, COL_AI_HIGHLIGHT);
            } else {
                DrawCircle(cx, cy, (float)UI_DISC_RADIUS, COL_SLOT_EMPTY);
            }

            /* Last move indicator ring */
            if (cell != EMPTY && r == state->lastRow && c == state->lastCol) {
                DrawRing((Vector2){ (float)cx, (float)cy },
                         (float)(UI_DISC_RADIUS - 3),
                         (float)(UI_DISC_RADIUS + 1),
                         0.0f,
                         360.0f,
                         36,
                         COL_LAST_MOVE_RING);
            }
        }
    }
}

static void renderSidebar(const UIContext *ui,
                          const GameState *state,
                          const AIStats *stats,
                          Vector2 mousePos) {
    char buffer[64];

    /* 1. Status Card (y = 170..306) */
    Rectangle statusRect = { (float)UI_SIDEBAR_X, 170.0f, (float)UI_SIDEBAR_WIDTH, 136.0f };
    drawBorderedCard(statusRect, 0.08f, COL_CARD_BG, COL_CARD_BORDER);
    DrawText("GAME STATUS", UI_SIDEBAR_X + 18, 186, 16, COL_TEXT_SECONDARY);

    Color dotColor = COL_HUMAN_RED;
    const char *statusTitle = "YOUR TURN";
    const char *statusSub = "Click a column (Red)";

    if (ui->aiErrorActive) {
        dotColor = COL_ACCENT_ERROR;
        statusTitle = "AI ERROR";
        statusSub = "Click RESTART or MENU";
    } else if (state->status == GAME_HUMAN_WIN) {
        dotColor = COL_ACCENT_WIN;
        statusTitle = "YOU WIN!";
        statusSub = "4 Red pieces aligned";
    } else if (state->status == GAME_AI_WIN) {
        dotColor = COL_AI_YELLOW;
        statusTitle = "AI WINS!";
        statusSub = "4 Yellow pieces aligned";
    } else if (state->status == GAME_DRAW) {
        dotColor = COL_ACCENT_DRAW;
        statusTitle = "DRAW!";
        statusSub = "All 42 slots filled";
    } else if (ui->aiTurnPending || state->currentPlayer == AI) {
        dotColor = COL_AI_YELLOW;
        statusTitle = "AI THINKING...";
        statusSub = "Evaluating game tree";
    }

    DrawCircle(UI_SIDEBAR_X + 30, 232, 11.0f, dotColor);
    DrawText(statusTitle, UI_SIDEBAR_X + 52, 221, 22, COL_TEXT_PRIMARY);
    DrawText(statusSub, UI_SIDEBAR_X + 18, 266, 17, COL_TEXT_SECONDARY);

    /* 2. Players Legend Card (y = 322..426) */
    Rectangle legendRect = { (float)UI_SIDEBAR_X, 322.0f, (float)UI_SIDEBAR_WIDTH, 104.0f };
    drawBorderedCard(legendRect, 0.08f, COL_CARD_BG, COL_CARD_BORDER);
    DrawText("PLAYERS", UI_SIDEBAR_X + 18, 336, 16, COL_TEXT_SECONDARY);

    drawDisc(UI_SIDEBAR_X + 30, 372, 10, COL_HUMAN_RED, COL_HUMAN_HIGHLIGHT);
    DrawText("Human (Red)", UI_SIDEBAR_X + 50, 363, 18, COL_TEXT_PRIMARY);

    drawDisc(UI_SIDEBAR_X + 30, 402, 10, COL_AI_YELLOW, COL_AI_HIGHLIGHT);
    DrawText("AI Agent (Yellow)", UI_SIDEBAR_X + 50, 393, 18, COL_TEXT_PRIMARY);

    /* 3. AI Statistics Card (y = 442..590) */
    Rectangle statsRect = { (float)UI_SIDEBAR_X, 442.0f, (float)UI_SIDEBAR_WIDTH, 148.0f };
    drawBorderedCard(statsRect, 0.08f, COL_CARD_BG, COL_CARD_BORDER);
    DrawText("LAST AI SEARCH", UI_SIDEBAR_X + 18, 456, 16, COL_TEXT_SECONDARY);

    if (stats != NULL && stats->nodesExplored > 0) {
        snprintf(buffer, sizeof(buffer), "Depth:   %d plies", stats->searchDepth);
        DrawText(buffer, UI_SIDEBAR_X + 18, 486, 18, COL_TEXT_PRIMARY);

        snprintf(buffer, sizeof(buffer), "Nodes:   %lld", stats->nodesExplored);
        DrawText(buffer, UI_SIDEBAR_X + 18, 512, 18, COL_TEXT_PRIMARY);

        snprintf(buffer, sizeof(buffer), "Pruned:  %lld", stats->prunedBranches);
        DrawText(buffer, UI_SIDEBAR_X + 18, 538, 18, COL_TEXT_PRIMARY);

        snprintf(buffer, sizeof(buffer), "Time:    %.2f ms", stats->elapsedTimeMs);
        DrawText(buffer, UI_SIDEBAR_X + 18, 564, 18, COL_TEXT_PRIMARY);
    } else {
        snprintf(buffer, sizeof(buffer), "Depth:   %d plies", AI_DEFAULT_DEPTH);
        DrawText(buffer, UI_SIDEBAR_X + 18, 486, 18, COL_TEXT_SECONDARY);
        DrawText("Nodes:   --", UI_SIDEBAR_X + 18, 512, 18, COL_TEXT_SECONDARY);
        DrawText("Pruned:  --", UI_SIDEBAR_X + 18, 538, 18, COL_TEXT_SECONDARY);
        DrawText("Time:    --", UI_SIDEBAR_X + 18, 564, 18, COL_TEXT_SECONDARY);
    }

    /* 4. Control Buttons (always clickable for restart or navigation recovery) */
    drawButton(getGameRestartRect(), "RESTART", 21, COL_BTN_PRIMARY, COL_BTN_PRIMARY_HOV, mousePos);
    drawButton(getGameMenuRect(), "MAIN MENU", 20, COL_BTN_SECOND, COL_BTN_SECOND_HOV, mousePos);
}

static void renderGameScreen(const UIContext *ui,
                             const GameState *state,
                             const AIStats *stats,
                             Vector2 mousePos) {
    char movesBuf[32];

    /* Top Header Strip (y = 20..82) */
    DrawText("CONNECT FOUR AI", UI_BOARD_X, 24, 32, COL_TEXT_PRIMARY);
    DrawText("Human (Red) vs. AI (Yellow — Alpha-Beta Pruning)",
             UI_BOARD_X, 60, 17, COL_TEXT_SECONDARY);

    Rectangle moveBadge = { (float)UI_SIDEBAR_X, 26.0f, (float)UI_SIDEBAR_WIDTH, 48.0f };
    drawBorderedCard(moveBadge, 0.20f, COL_CARD_BG, COL_CARD_BORDER);
    snprintf(movesBuf, sizeof(movesBuf), "MOVES: %d / %d", state->moveCount, TOTAL_CELLS);
    drawCenteredText(movesBuf,
                     UI_SIDEBAR_X + UI_SIDEBAR_WIDTH / 2,
                     40,
                     20,
                     COL_TEXT_PRIMARY);

    renderTopRail(ui, state);
    renderBoard(ui, state);
    renderSidebar(ui, state, stats, mousePos);

    drawCenteredText("Connect Four AI | C11 & Raylib | Click a valid column to play",
                     UI_WINDOW_WIDTH / 2, 756, 17, COL_TEXT_SECONDARY);
}

void initInterface(UIContext *ui) {
    if (ui != NULL) {
        ui->currentScreen = SCREEN_MENU;
        ui->hoveredCol = -1;
        ui->aiTurnPending = false;
        ui->aiErrorActive = false;
        ui->shouldExit = false;
    }

    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(UI_WINDOW_WIDTH, UI_WINDOW_HEIGHT, "Connect Four AI");

    if (!IsWindowReady()) {
        if (ui != NULL) {
            ui->shouldExit = true;
        }
        return;
    }

    SetTargetFPS(UI_TARGET_FPS);
}

void closeInterface(void) {
    if (IsWindowReady()) {
        CloseWindow();
    }
}

UIAction updateInterfaceInput(UIContext *ui, const GameState *state) {
    UIAction action;
    action.type = UI_ACTION_NONE;
    action.column = -1;

    if (ui == NULL) {
        return action;
    }

    if (!IsWindowReady() || WindowShouldClose()) {
        ui->shouldExit = true;
        action.type = UI_ACTION_EXIT;
        return action;
    }

    Vector2 mousePos = GetMousePosition();
    bool leftClicked = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    ui->hoveredCol = -1;

    if (ui->currentScreen == SCREEN_MENU) {
        if (leftClicked) {
            if (CheckCollisionPointRec(mousePos, getMenuPlayRect())) {
                action.type = UI_ACTION_PLAY;
            } else if (CheckCollisionPointRec(mousePos, getMenuInstructionsRect())) {
                action.type = UI_ACTION_INSTRUCTIONS;
            } else if (CheckCollisionPointRec(mousePos, getMenuExitRect())) {
                action.type = UI_ACTION_EXIT;
            }
        }
        return action;
    }

    if (ui->currentScreen == SCREEN_INSTRUCTIONS) {
        if (leftClicked && CheckCollisionPointRec(mousePos, getInstructionsBackRect())) {
            action.type = UI_ACTION_BACK_TO_MENU;
        }
        return action;
    }

    /* SCREEN_GAME: Priority 1 — Sidebar buttons take precedence over board clicks */
    if (leftClicked) {
        if (CheckCollisionPointRec(mousePos, getGameRestartRect())) {
            action.type = UI_ACTION_RESTART;
            return action;
        }
        if (CheckCollisionPointRec(mousePos, getGameMenuRect())) {
            action.type = UI_ACTION_BACK_TO_MENU;
            return action;
        }
    }

    /* Priority 2 — Board hover & click only when active Human turn permits input */
    if (canAcceptHumanBoardInput(ui, state)) {
        ui->hoveredCol = computeHoveredColumn(mousePos);

        if (leftClicked && ui->hoveredCol >= 0 && isValidMove(state, ui->hoveredCol)) {
            action.type = UI_ACTION_COLUMN_CLICK;
            action.column = ui->hoveredCol;
        }
    }

    return action;
}

void renderInterface(const UIContext *ui, const GameState *state, const AIStats *stats) {
    if (ui == NULL || !IsWindowReady()) {
        return;
    }

    Vector2 mousePos = GetMousePosition();

    BeginDrawing();
    ClearBackground(COL_BG_NAVY);

    if (ui->currentScreen == SCREEN_MENU) {
        renderMenuScreen(mousePos);
    } else if (ui->currentScreen == SCREEN_INSTRUCTIONS) {
        renderInstructionsScreen(mousePos);
    } else if (state != NULL) {
        renderGameScreen(ui, state, stats, mousePos);
    }

    EndDrawing();
}
