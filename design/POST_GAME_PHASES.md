> **Scope:** Details the game phases that occur after a game has concluded.
> **Status:** **LIVE DOCUMENT**

# Post-Game Phases

## 1. Overview
Post-game phases handle the display of final results and provide options to restart or return to the main menu.

## 2. General Purpose
The goal of this category is to celebrate the winner and show the final state of the game.

## 3. Phase Relationships
The game enters this category from `InGamePhase` when the win condition is met (see `WaitingPhase` for transition logic).
In V1, once entered, the game remains in `PostGamePhase_V1` until the user holds `CLEAR` for 2 seconds (`ButtonAction::MAIN_MENU`, enabled once `m_finalized` is true), which returns cleanly to `StartupPhase`.

## 4. Technical Details

### PostGamePhase_V1
*   **Why:** Implements the simplified "frozen" post-game phase for V1.
*   **Defined in:** `src/farkle/include/phases/PostGamePhase_V1.h` & `src/farkle/src/phases/PostGamePhase_V1.cpp`
*   **Winner Determination Logic:**
    1.  Identifies the winner using a **cyclical search**.
    2.  The search starts at `GameState::currentPlayerIndex` (the player who triggered the final round and eventually ended the game).
    3.  The search iterates through all players to find the highest score. If multiple players share the highest score, the one who appears first in the rotation starting from `currentPlayerIndex` is declared the winner.
*   **Implementation Details:** On its first `update()`, it archives the game via `MemoryCard::finalizeGame(state)` and plays a victory fanfare. Subsequent `update()` calls ignore normal discrete actions and rotation deltas (`return this;`). `canReturnToMainMenu()` returns `m_finalized`, ensuring archival always runs before allowing `MAIN_MENU` (Hold `CLEAR` 2s) to exit to `StartupPhase`.
