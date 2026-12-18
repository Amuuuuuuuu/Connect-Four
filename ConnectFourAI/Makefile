CC       := gcc
CFLAGS   := -std=c11 -Wall -Wextra -Werror
INCLUDES := -Iinclude
BUILD_DIR := build

ifeq ($(OS),Windows_NT)
    EXE_EXT       := .exe
    RAYLIB_CFLAGS :=
    RAYLIB_LIBS   := -lraylib -lopengl32 -lgdi32 -lwinmm
else
    EXE_EXT       :=
    HAS_PKG_RAYLIB := $(shell command -v pkg-config >/dev/null 2>&1 && pkg-config --exists raylib && echo yes)
    ifeq ($(HAS_PKG_RAYLIB),yes)
        RAYLIB_CFLAGS := $(shell pkg-config --cflags raylib)
        RAYLIB_LIBS   := $(shell pkg-config --libs raylib)
    else
        RAYLIB_CFLAGS :=
        RAYLIB_LIBS   := -lraylib -lGL -lm -lpthread -ldl -lrt -lX11
    endif
endif

APP_BIN       := $(BUILD_DIR)/connect4$(EXE_EXT)
TEST_GAME_BIN := $(BUILD_DIR)/test_game$(EXE_EXT)
TEST_AI_BIN   := $(BUILD_DIR)/test_ai$(EXE_EXT)

APP_OBJS := \
	$(BUILD_DIR)/main.o \
	$(BUILD_DIR)/game.o \
	$(BUILD_DIR)/ai.o \
	$(BUILD_DIR)/utils.o \
	$(BUILD_DIR)/interface.o

TEST_GAME_OBJS := \
	$(BUILD_DIR)/game.o \
	$(BUILD_DIR)/utils.o \
	$(BUILD_DIR)/test_game.o

TEST_AI_OBJS := \
	$(BUILD_DIR)/game.o \
	$(BUILD_DIR)/ai.o \
	$(BUILD_DIR)/utils.o \
	$(BUILD_DIR)/test_ai.o

.PHONY: all app test clean

all: app

app: $(APP_BIN)

test: $(TEST_GAME_BIN) $(TEST_AI_BIN)
	./$(TEST_GAME_BIN)
	./$(TEST_AI_BIN)

clean:
	rm -rf $(BUILD_DIR)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(APP_BIN): $(APP_OBJS) | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(APP_OBJS) -o $@ $(RAYLIB_LIBS) || (echo "Error: Failed to link $(APP_BIN). Ensure Raylib and system graphics libraries are installed." >&2; exit 1)

$(TEST_GAME_BIN): $(TEST_GAME_OBJS) | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(TEST_GAME_OBJS) -o $@

$(TEST_AI_BIN): $(TEST_AI_OBJS) | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(TEST_AI_OBJS) -o $@

$(BUILD_DIR)/game.o: src/game.c include/game.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/utils.o: src/utils.c include/utils.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/ai.o: src/ai.c include/ai.h include/game.h include/utils.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/main.o: src/main.c include/ai.h include/game.h include/interface.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/interface.o: src/interface.c include/interface.h include/ai.h include/game.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) $(RAYLIB_CFLAGS) -c $< -o $@ || (echo "Error: Failed to compile src/interface.c. Raylib (raylib.h) is required for 'make app'. Run 'make test' to build/run unit tests without Raylib." >&2; exit 1)

$(BUILD_DIR)/test_game.o: tests/test_game.c include/game.h include/utils.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/test_ai.o: tests/test_ai.c include/ai.h include/game.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@
