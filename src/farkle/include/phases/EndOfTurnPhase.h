#ifndef EndOfTurnPhase_h
#define EndOfTurnPhase_h

#include "GamePhase.h"

class EndOfTurnPhase : public InGamePhase {
public:
    virtual ~EndOfTurnPhase() = default;
    virtual void onEnter(Game& game, GameState& state) override;
    virtual GamePhase* onUpdate(Game& game, GameState& state, GameInput input, unsigned long deltaTime) override;
    virtual bool canReturnToMainMenu() const override { return false; }

protected:
    virtual void updateAtRiskScoreDisplay(const GameState& state, const Displays& displays) override;
    virtual void updateTextDisplay(const GameState& state, const Displays& displays) override;

private:
    unsigned long m_elapsedTime = 0;
};

#endif
