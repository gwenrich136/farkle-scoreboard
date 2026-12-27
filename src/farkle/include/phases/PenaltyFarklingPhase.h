#ifndef PenaltyFarklingPhase_h
#define PenaltyFarklingPhase_h

#include "GamePhase.h"

enum class PenaltyStage {
    THE_PAIN,
    THE_DRAIN,
    THE_AFTERMATH
};

class PenaltyFarklingPhase : public InGamePhase {
public:
    virtual void onEnter(Game& game, GameState& state) override;
    virtual GamePhase* onUpdate(Game& game, GameState& state, GameInput input, unsigned long deltaTime) override;
    virtual bool canReturnToMainMenu() const override { return false; }

protected:
    virtual void updateAtRiskScoreDisplay(const GameState& state, const Displays& displays) override;
    virtual void updateWarningLights(const GameState& state, const Displays& displays) override;
    virtual void updateTextDisplay(const GameState& state, const Displays& displays) override;

private:
    PenaltyStage currentStage;
    unsigned long stageTimer;
    float scoreMoveAccumulator;
};

#endif
