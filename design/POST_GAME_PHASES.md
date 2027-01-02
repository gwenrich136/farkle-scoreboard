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
*   **Implementation Details (PoC QR Export Flow):**
    1.  **Pre-Finalization Game ID Capture:** `onEnter()` resets `m_finalized` and the private QR cache state (`m_qrReady`, `m_qrMatrix`, `m_qrModules`, `m_qrPageCount`). On its first `onUpdate()`, `PostGamePhase_V1` captures `archivedGameId = game.getMemoryCard().getActiveGameId()` **strictly before** calling `MemoryCard::finalizeGame(state)` (since `finalizeGame()` zeroes `_activeGameId` as part of archiving from `/partial/[ID]/` to `/archive/[ID]/`).
    2.  **Archive & Victory Audio:** Archives the completed game via `MemoryCard::finalizeGame(state)`, triggers the victory fanfare (`SoundPlayer::playRandomVictory()`), and sets `m_finalized = true`.
    3.  **Single-Shot QR Encoding:** If `archivedGameId > 0`, calls `Game::getReportEncoder().encodeArchivedGame(archivedGameId)` and `generateQRMatrix(POST_GAME_QR_PAGE_INDEX)` (`0`) **once** during initialization on that first `onUpdate()`, caching the matrix pointer, module count, and page count (`Game` owns the static-buffer `GameReportEncoder reportEncoder` member and exposes `getReportEncoder()`).
    4.  **Rendering & Fallback:** In `display()`, calls `TextDisplayV2::drawQRCode(m_qrMatrix, m_qrModules, POST_GAME_QR_PAGE_INDEX, m_qrPageCount)` (`DisplayModeV2::QR_CODE`) when `m_qrReady` is true. If `archivedGameId` was invalid (pre-finalization edge case), encoding failed, or QR matrix generation failed, it falls back cleanly to printing `<Winner> WINS!` in the winner's hue.
    5.  **Unchanged Peripherals & Navigation Scope:** The 7-segment `ScoreDisplay`, `LedProgressGrid`, and `SoundPlayer` behaviors are left untouched by the QR PoC. Multi-page QR navigation (dial pagination across pages `> 0`) is deferred to the full Post-Game UX redesign.
    6.  **Frozen State & Exit:** Subsequent `onUpdate()` calls ignore normal discrete actions and rotation deltas (`return this;`). `canReturnToMainMenu()` returns `m_finalized`, ensuring archival always runs before allowing `MAIN_MENU` (Hold `CLEAR` 2s) to exit to `StartupPhase`.
