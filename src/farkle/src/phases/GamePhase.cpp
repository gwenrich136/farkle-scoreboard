#include "GamePhase.h"
#include "Game.h"

GamePhase* GamePhase::update(Game& game, GameState& state, GameInput input, unsigned long deltaTime) {
    if (input.action == ButtonAction::MAIN_MENU) {
        if (canReturnToMainMenu()) {
            return game.returnToMainMenu();
        }
        // Neutralize blocked MAIN_MENU so phases that dismiss on "any button" ignore it.
        input.action = ButtonAction::NONE;
    }
    return onUpdate(game, state, input, deltaTime);
}
