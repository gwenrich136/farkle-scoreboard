#ifndef FarklingPhase_h
#define FarklingPhase_h

#include "GamePhase.h"

class FarklingPhase : public InGamePhase {
public:
    virtual ~FarklingPhase() = default;
    virtual void onEnter(Game& game, GameState& state) override;
    virtual GamePhase* onUpdate(Game& game, GameState& state, GameInput input, unsigned long deltaTime) override;
    virtual bool canReturnToMainMenu() const override { return false; }

protected:
    virtual int getGridScoreForPlayer(const GameState& state, int playerIndex) const override;

private:
    float scoreMoveAccumulator;
};

#endif
