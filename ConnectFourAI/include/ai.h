#ifndef AI_H
#define AI_H

#include "game.h"

#include <stdbool.h>

/* Default depth limit and scoring bounds aligned with Phase 1 design */
#define AI_DEFAULT_DEPTH        6
#define AI_MAX_CONFIGURED_DEPTH 10
#define AI_WIN_SCORE            100000
#define AI_INF_SCORE            10000000
#define AI_HEURISTIC_MAX_BOUND  50000

/* Search algorithm selection for gameplay and comparative evaluation */
typedef enum {
    AI_ALGO_MINIMAX = 0,
    AI_ALGO_ALPHA_BETA = 1
} AIAlgorithm;

/* Configurable AI search parameters */
typedef struct {
    int maxDepth;
    AIAlgorithm algorithm;
    bool useMoveOrdering;
} AIConfig;

/* Real execution statistics recorded during a single chooseBestMove() call */
typedef struct {
    long long nodesExplored;
    long long prunedBranches;
    int searchDepth;
    int bestScore;
    int bestCol;
    double elapsedTimeMs;
} AIStats;

/* Returns recommended defaults: Alpha-Beta Pruning, depth 6, center-first ordering. */
AIConfig getDefaultAIConfig(void);

/* Resets all fields of an AIStats struct to zero/initial sentinel values. */
void resetAIStats(AIStats *stats);

/*
 * Static gravity-aware heuristic evaluation for a non-terminal GameState
 * from the AI (MAX) player's perspective.
 * Evaluates all 69 valid 4-cell windows using column playability rows plus
 * center-column control bonuses, clamped to [-AI_HEURISTIC_MAX_BOUND, +AI_HEURISTIC_MAX_BOUND].
 */
int evaluateBoard(const GameState *state);

/*
 * Selects the best valid column [0, COLS - 1] for state->currentPlayer using
 * the specified AIConfig (or defaults if config == NULL).
 * Searches on an internal copy of state so the caller's GameState is never modified.
 * Populates outStats (if non-NULL) with real node counts, cutoffs, best score,
 * selected column, and measured elapsed time.
 * Returns -1 if state is NULL, terminal, or has no valid moves.
 */
int chooseBestMove(const GameState *state, const AIConfig *config, AIStats *outStats);

/*
 * AI-only gameplay entry point: runs Alpha-Beta Pruning with center-first
 * move ordering at the requested maxDepth.
 * Rejects NULL states, terminal states, and states where currentPlayer != AI,
 * resetting outStats (if non-NULL) and returning -1 without modifying state.
 */
int getBestAIMove(const GameState *state, int maxDepth, AIStats *outStats);

#endif /* AI_H */
