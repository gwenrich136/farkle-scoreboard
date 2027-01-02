#include "phases/FarklingPhase.h"
#include "Game.h"

// Constants for animation
const float FARKLE_DRAIN_SPEED = 1.0f;

void FarklingPhase::onEnter(Game& game, GameState& state) {
    scoreMoveAccumulator = 0.0f;
    // Capture unbanked points before the drain animation reduces atRiskScore to 0.
    state.lostAtRiskThisTurn = (state.atRiskScore > 0) ? state.atRiskScore : 0;
    game.getSoundPlayer().play(SoundEffect::SFX_FARKLE);
    // No Harm, No Foul: only increment farkle_count if the player has points to lose.
    if (state.players[state.currentPlayerIndex].score > 0) {
        state.players[state.currentPlayerIndex].farkle_count++;
    }
}

GamePhase* FarklingPhase::onUpdate(Game& game, GameState& state, GameInput input, unsigned long deltaTime) {
    // 1. Perform Animation
    if (state.atRiskScore > 0) {
        float speed = FARKLE_DRAIN_SPEED * state.settings.getAnimationSpeedMultiplier();
        scoreMoveAccumulator += (speed * deltaTime);
        int pointsToDrain = (int)scoreMoveAccumulator;

        if (pointsToDrain > 0) {
            if (pointsToDrain > state.atRiskScore) {
                pointsToDrain = state.atRiskScore;
            }
            state.atRiskScore -= pointsToDrain;
            scoreMoveAccumulator -= (float)pointsToDrain;
        }
    }

    // 2. Check for completion
    if (state.atRiskScore <= 0) {
        state.atRiskScore = 0;
        game.getSoundPlayer().stop();
        return game.getPhase<EndOfTurnPhase>();
    }

    return this;
}

int FarklingPhase::getGridScoreForPlayer(const GameState& state, int playerIndex) const {
    if (playerIndex == state.currentPlayerIndex) {
        // Show potential score falling back to banked score
        return state.players[playerIndex].score + state.atRiskScore;
    }
    return InGamePhase::getGridScoreForPlayer(state, playerIndex);
}
