#ifndef BankingPhase_h
#define BankingPhase_h

#include "GamePhase.h"

class BankingPhase : public InGamePhase {
public:
    virtual ~BankingPhase() = default;
    virtual void onEnter(Game& game, GameState& state) override;
    virtual GamePhase* onUpdate(Game& game, GameState& state, GameInput input, unsigned long deltaTime) override;
    virtual bool canReturnToMainMenu() const override { return false; }

private:
    float scoreMoveAccumulator;
};

#endif
