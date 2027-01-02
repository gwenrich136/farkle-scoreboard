#include "phases/EndOfTurnPhase.h"
#include "Game.h"
#include <assert.h>

#define END_OF_TURN_TIMEOUT_MS 3000

void EndOfTurnPhase::onEnter(Game& game, GameState& state) {
    // Phase starts when animation is over.
    // Assert that the animation phase cleaned up the atRiskScore
    assert(state.atRiskScore == 0 && "atRiskScore must be 0 when entering EndOfTurnPhase");

    m_elapsedTime = 0;
}

GamePhase* EndOfTurnPhase::onUpdate(Game& game, GameState& state, GameInput input, unsigned long deltaTime) {
    m_elapsedTime += deltaTime;

    // Wait for user dismissal (any button press, or scroll) or timeout
    if (input.action != ButtonAction::NONE || input.rotationDelta != 0 || m_elapsedTime >= END_OF_TURN_TIMEOUT_MS) {
        // Check for Final Round Trigger
        if (!state.finalRoundTriggered && state.players[state.currentPlayerIndex].score >= state.targetScore) {
            state.finalRoundTriggered = true;
            game.getSoundPlayer().play(SFX_FINAL_ROUND_BELL);
        }

        // Clamp lostAtRisk to the 16-bit TurnRecord field bounds.
        int clampedLostAtRisk = state.lostAtRiskThisTurn;
        if (clampedLostAtRisk < 0) {
            clampedLostAtRisk = 0;
        } else if (clampedLostAtRisk > TURN_RECORD_LOST_RISK_MAX) {
            clampedLostAtRisk = TURN_RECORD_LOST_RISK_MAX;
        }

        // Advance turn and transition
        uint64_t record = TurnRecord::pack(
            state.players[state.currentPlayerIndex].score,
            state.currentPlayerIndex,
            state.players[state.currentPlayerIndex].farkle_count,
            state.finalRoundTriggered,
            state.penaltyAppliedThisTurn,
            static_cast<uint16_t>(clampedLostAtRisk)
        );
        game.getMemoryCard().appendTurnRecord(record);
        
        // Clear transient flags for the next turn
        state.penaltyAppliedThisTurn = false;
        state.lostAtRiskThisTurn = 0;

        this->endTurn(state);
        return game.getPhase<WaitingPhase>();
    }

    return this;
}

void EndOfTurnPhase::updateAtRiskScoreDisplay(const GameState& state, const Displays& displays) {
    // Explicitly clear the at risk score display once the turn ends
    displays.scoreDisplay.clear(ScoreDisplay::DisplayType::AT_RISK_SCORE);
}

void EndOfTurnPhase::updateTextDisplay(const GameState& state, const Displays& displays) {
    // Do nothing. Maintain the text from the previous phase.
}
