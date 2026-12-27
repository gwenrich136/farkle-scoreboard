> **Scope:** Details the game phases that occur before the main gameplay loop starts (e.g., menu systems, player setup).
> **Status:** **LIVE DOCUMENT**

# Pre-Game Phases

## 1. Overview
Pre-game phases handle the initialization of the game before the first turn begins. This includes player selection and managing the transition into the main gameplay loop.

## 2. General Purpose
The goal of this category is to populate the `GameState` with the necessary information to start a match.

## 3. Phase Relationships
The pre-game state machine branches from `StartupPhase` into either the explicit settings phases (`SettingsMenuPhase` and its three dedicated setting-editor phases), game recovery (`WaitingPhase`), or a new game setup sequence:

```mermaid
stateDiagram-v2
    [*] --> StartupPhase
    StartupPhase --> WaitingPhase : "Resume Game" (SELECT, if active game)
    StartupPhase --> TargetScoreSelectionPhase : "New Game" (SELECT)
    StartupPhase --> SettingsMenuPhase : "Settings" (SELECT)
    SettingsMenuPhase --> StartupPhase : "Back" (SELECT) or CLEAR
    SettingsMenuPhase --> VolumeSettingsPhase : "Volume" (SELECT)
    SettingsMenuPhase --> BrightnessSettingsPhase : "Brightness" (SELECT)
    SettingsMenuPhase --> AnimSpeedSettingsPhase : "Anim Speed" (SELECT)
    VolumeSettingsPhase --> SettingsMenuPhase : SELECT (save + stop SFX) / CLEAR (revert + stop SFX)
    BrightnessSettingsPhase --> SettingsMenuPhase : SELECT (save) / CLEAR (revert)
    AnimSpeedSettingsPhase --> SettingsMenuPhase : SELECT (save) / CLEAR (discard)
    TargetScoreSelectionPhase --> StartupPhase : CLEAR
    TargetScoreSelectionPhase --> ColorSelectionPhase : SELECT
    ColorSelectionPhase --> TargetScoreSelectionPhase : CLEAR (Coarse stage)
    ColorSelectionPhase --> PlayerSelectionPhase : FARKLE (Coarse) or SELECT (Fine)
    PlayerSelectionPhase --> ColorSelectionPhase : CLEAR (with 0 players)
    PlayerSelectionPhase --> WaitingPhase : FARKLE (with >= 1 player)
```

*(In addition to the single-step `CLEAR` transitions above, holding `CLEAR` for 2 seconds emits `ButtonAction::MAIN_MENU` and routes back to `StartupPhase` via `Game::returnToMainMenu()` from every pre-game phase except `StartupPhase` itself.)*

## 4. Technical Details

### StartupPhase
*   **Why:** Serves as the absolute first entry point for the game upon boot. Determines whether there is a game to recover, and lets the user resume it, start a new game, or open global device settings.
*   **Inherits From:** `PreGamePhase`
*   **Defined in:** `src/farkle/include/phases/StartupPhase.h` & `src/farkle/src/phases/StartupPhase.cpp`
*   **Implementation Details:**
    1.  **Selection Logic**: Checks `MemoryCard::hasActiveGame()`. If true, provides `"Resume Game"` (default), `"New Game"`, and `"Settings"`. Otherwise, provides `"New Game"` (default) and `"Settings"`.
    2.  **Navigation**:
        *   **Encoder Rotation**: Cycles (wraps, supporting multi-tick `rotationDelta` via `PreGamePhase::wrapIndex()`) through available options.
    3.  **Confirmation (SELECT)**:
        *   If `"Resume Game"` is selected, calls `loadGameMetadata` and `replayGameJournal`. On success, calls `game.resumeGameDisplays()` to synchronize the hardware progress grid and score displays with the restored state, then transitions directly to `WaitingPhase`. On failure, clears active game state and falls back to `StartupPhase`.
        *   If `"New Game"` is selected, plays `SFX_NEW_GAME` and transitions to `TargetScoreSelectionPhase`.
        *   If `"Settings"` is selected, transitions to `SettingsMenuPhase`.
    4.  **Main Menu Exit Guard**: Overrides `canReturnToMainMenu()` to return `false` (already at the main menu, so holding `CLEAR` is a no-op).
    5.  **Display Behavior (Hooks)**:
        *   **`updateTextDisplay()`**: Calls `textDisplay.printSelectionScreen("Farkle!", currentSelection)` where `currentSelection` is `"Resume Game"`, `"New Game"`, or `"Settings"`.
        *   **`updateProgressGrid()`**: Clears the grid (`grid.clear()`).

### SettingsMenuPhase
*   **Why:** Top-level pre-game settings hub. Keeping settings exclusively in pre-game keeps in-game controls simple; if users want to adjust settings mid-game, they can hold `CLEAR` for 2 seconds to return to `StartupPhase`, change settings, and use `"Resume Game"`.
*   **Inherits From:** `PreGamePhase`
*   **Defined in:** `src/farkle/include/phases/SettingsMenuPhase.h` & `src/farkle/src/phases/SettingsMenuPhase.cpp`
*   **Implementation Details:**
    1.  **Options (wrapping):** `"Volume"`, `"Brightness"`, `"Anim Speed"`, `"Back"`.
    2.  **Cursor Persistence:** Keeps `_selectionIndex` preserved when returning from a sub-setting editor (so returning from `BrightnessSettingsPhase` stays on `"Brightness"`), and resets `_selectionIndex = 0` when exiting back to `StartupPhase` (via `exitToStartup()`, or via `resetSelection()` called by `Game::returnToMainMenu()` when jumping directly out of a sub-editor via `MAIN_MENU`).
    3.  **Navigation & Transitions:**
        *   **Encoder Rotation:** Wraps through the 4 options (supporting multi-tick `rotationDelta` via `PreGamePhase::wrapIndex()`).
        *   **`SELECT`:** Transitions to `VolumeSettingsPhase`, `BrightnessSettingsPhase`, `AnimSpeedSettingsPhase`, or returns to `StartupPhase` (if `"Back"`).
        *   **`CLEAR`:** Alternative shortcut to reset `_selectionIndex = 0` and exit directly back to `StartupPhase`.
    4.  **Display Behavior (Hooks):**
        *   **`updateTextDisplay()`:** Calls `textDisplay.printSelectionScreen("Settings", currentOption)`.
        *   **`updateProgressGrid()`:** Calls `grid.clear()` (automatically cleaning up the brightness preview upon returning from `BrightnessSettingsPhase`).

### VolumeSettingsPhase
*   **Why:** Dedicated pre-game editor for persistent audio volume (`/sys/settings.jsn`), encapsulating the `1–11` range and live `SFX_BANKING` preview lifecycle cleanly in isolation.
*   **Inherits From:** `PreGamePhase`
*   **Defined in:** `src/farkle/include/phases/VolumeSettingsPhase.h` & `src/farkle/src/phases/VolumeSettingsPhase.cpp`
*   **Implementation Details:**
    1.  **`onEnter()`:** Initializes `_pendingVolume = state.settings.volume`.
    2.  **Range & Navigation:** `1` to `11` (Spinal Tap Easter egg), **clamped** (does not wrap). Default: `7` (maps linearly to DFPlayer hardware volume `3..30` via `(level * 30 + 5) / 11`; `7 -> 19`, `11 -> 30`).
    3.  **Live Preview:** Whenever the encoder changes `_pendingVolume`, immediately calls `soundPlayer.setVolume(pendingDfVolume)` and triggers `soundPlayer.play(SFX_BANKING)` so the user hears the new volume live.
    4.  **`SELECT` (Save):** If `_pendingVolume != state.settings.volume`, commits it to `state.settings.volume` and calls `memoryCard.saveSettings(state.settings)`. Always calls `soundPlayer.stop()` to halt the preview chime and returns `game.getPhase<SettingsMenuPhase>()`.
    5.  **`CLEAR` (Cancel):** Discards `_pendingVolume`, restores saved volume via `soundPlayer.setVolume(state.settings.getDfPlayerVolume())` (without touching display brightness), calls `soundPlayer.stop()`, and returns `game.getPhase<SettingsMenuPhase>()` without writing to SD.
    6.  **`MAIN_MENU` (Hold `CLEAR`):** Handled centrally by `Game::returnToMainMenu()`, which stops `SFX_BANKING`, re-applies saved `state.settings`, resets `SettingsMenuPhase` cursor, resets game state, and returns to `StartupPhase` without saving.
    7.  **Display Behavior (Hooks):**
        *   **`updateTextDisplay()`:** Calls `textDisplay.printSelectionScreen("Volume", valueString)` (`"1"`..`"11"`).
        *   **`updateProgressGrid()`:** Calls `grid.clear()`.

### BrightnessSettingsPhase
*   **Why:** Dedicated pre-game editor for persistent LED & 7-segment brightness (`/sys/settings.jsn`), using `PreGamePhase` hooks directly for a clean, self-contained live hardware preview.
*   **Inherits From:** `PreGamePhase`
*   **Defined in:** `src/farkle/include/phases/BrightnessSettingsPhase.h` & `src/farkle/src/phases/BrightnessSettingsPhase.cpp`
*   **Implementation Details:**
    1.  **`onEnter()`:** Initializes `_pendingBrightness = state.settings.brightness` and applies its brightness scale via `game.applyBrightnessScale(...)`.
    2.  **Range & Navigation:** `1` to `11`, **clamped** (does not wrap). Default: `11` (`1.0x` current full brightness: `128/255` on NeoPixels and `8/15` normal / `2<->12` blink on MAX7219 7-segment displays; `TextDisplayV2` LCD backlight is unaffected). Scales linearly via `level / 11.0f`.
    3.  **Live Preview:**
        *   Whenever `_pendingBrightness` changes, calls `game.applyBrightnessScale(pendingScale)`.
        *   `PreGamePhase::display()` automatically keeps `COMPETITION_SCORE` displaying `state.targetScore` (e.g., `10000`) at the live preview intensity while keeping `AT_RISK_SCORE`, `CURRENT_PLAYER_SCORE`, and `FarkleWarningLights` OFF.
        *   **`updateProgressGrid()`:** Calls `grid.displayBrightnessPreview()`, filling all 8 rows × 10 columns with 8 distinct saturated colors (one per row) at the live preview brightness. *(Saturated hues are used instead of all-white to preview real gameplay appearance while staying safely below the PCB's `~2.71 A` `TPS2595` eFuse limit.)*
    4.  **`SELECT` (Save):** If `_pendingBrightness != state.settings.brightness`, commits it to `state.settings.brightness` and calls `memoryCard.saveSettings(state.settings)`. Calls `game.applyBrightnessScale(state.settings.getBrightnessScale())` (without sending redundant UART volume commands) and returns `game.getPhase<SettingsMenuPhase>()` (whose `updateProgressGrid()` automatically clears the grid).
    5.  **`CLEAR` (Cancel):** Discards `_pendingBrightness`, restores saved brightness via `game.applyBrightnessScale(state.settings.getBrightnessScale())`, and returns `game.getPhase<SettingsMenuPhase>()` without saving.
    6.  **`MAIN_MENU` (Hold `CLEAR`):** Handled centrally by `Game::returnToMainMenu()`, which re-applies saved brightness, clears the grid via `resetGame()`, resets `SettingsMenuPhase` cursor, and returns to `StartupPhase` without saving.
    7.  **Display Behavior (Hooks):**
        *   **`updateTextDisplay()`:** Calls `textDisplay.printSelectionScreen("Brightness", valueString)` (`"1"`..`"11"`).
        *   **`updateProgressGrid()`:** Calls `grid.displayBrightnessPreview()`.

### AnimSpeedSettingsPhase
*   **Why:** Dedicated pre-game editor for persistent score-animation drain speed (`/sys/settings.jsn`).
*   **Inherits From:** `PreGamePhase`
*   **Defined in:** `src/farkle/include/phases/AnimSpeedSettingsPhase.h` & `src/farkle/src/phases/AnimSpeedSettingsPhase.cpp`
*   **Implementation Details:**
    1.  **`onEnter()`:** Initializes `_pendingAnimSpeed = state.settings.animSpeed`.
    2.  **Options (clamped, no wrap):** `"Slow"` (`0.5x`), `"Normal"` (`1.0x`, default), `"Fast"` (`1.5x`).
    3.  **Live Preview:** None (grid remains cleared).
    4.  **`SELECT` (Save):** If `_pendingAnimSpeed != state.settings.animSpeed`, commits it to `state.settings.animSpeed` and calls `memoryCard.saveSettings(state.settings)`. Returns `game.getPhase<SettingsMenuPhase>()`.
    5.  **`CLEAR` (Cancel):** Discards `_pendingAnimSpeed` and returns `game.getPhase<SettingsMenuPhase>()` without saving.
    6.  **Display Behavior (Hooks):**
        *   **`updateTextDisplay()`:** Calls `textDisplay.printSelectionScreen("Anim Speed", speedLabel)`.
        *   **`updateProgressGrid()`:** Calls `grid.clear()`.

### PreGamePhase
*   **Why:** Intermediate class for all pre-game states. It provides shared display behavior and ensures the scoreboard's secondary displays are used consistently during setup.
*   **Defined in:** `src/farkle/include/GamePhase.h` & `src/farkle/src/phases/PreGamePhase.cpp`
*   **Implementation Details:**
    *   **Shared Display Logic**: Implements `GamePhase::display()` by explicitly clearing the at-risk and current score segments as well as the Farkle warning lights. 
    *   **Goal Persistence**: It updates the `COMPETITION_SCORE` display to show `state.targetScore`, ensuring the goal is visible throughout the entire pre-game setup.
    *   **Virtual Hooks**: Provides `updateProgressGrid()` and `updateTextDisplay()` hooks for concrete subclasses.

### TargetScoreSelectionPhase
*   **Why:** Allows users to define the goal of the game before adding players.
*   **Inherits From:** `PreGamePhase`
*   **Defined in:** `src/farkle/include/phases/TargetScoreSelectionPhase.h` & `src/farkle/src/phases/TargetScoreSelectionPhase.cpp`
*   **Implementation Details:**
    1.  **Selection Logic**: Starts at a default of 10,000. Clamped between 1,000 and 20,000.
    2.  **Navigation**: 
        *   **Encoder Rotation**: Increments or decrements `state.targetScore` in steps of 1,000.
    3.  **Confirmation (SELECT)**:
        *   Finalizes the selection by calling `game.setTargetScore(state.targetScore)` to sync hardware (LED Grid).
        *   Returns `game.getPhase<ColorSelectionPhase>()`.
    4.  **Back (CLEAR)**:
        *   Calls `game.resetGame()` (restoring default target score `10,000` and clean display state) and returns `game.getPhase<StartupPhase>()`.
    5.  **Display Behavior (Hooks)**:
        *   **`updateTextDisplay()`**: Calls `textDisplay.printSelectionScreen("Target Score", scoreString)`.
        *   **`updateProgressGrid()`**: Clears the grid.

### ColorSelectionPhase
*   **Why:** Allows the first player to pick their starting color (with optional fine-tuning) while automatically preserving Golden Ratio color spacing (`+40698`) for Players 2–8.
*   **Inherits From:** `PreGamePhase`
*   **Defined in:** `src/farkle/include/phases/ColorSelectionPhase.h` & `src/farkle/src/phases/ColorSelectionPhase.cpp`
*   **Implementation Details:**
    1.  **Two-Stage Selection (`Stage::COARSE` -> `Stage::FINE`):**
        *   **`onEnter()`:** Resets `_stage = Stage::COARSE`, picks a fresh full-range random 16-bit `_baseHue` (`sanitizePlayerHue(random(0, 65536))`) on every entry (including when returning via `CLEAR` from `PlayerSelectionPhase`), anchors `_coarseIndex = 0` (top-left `(0, 0)` so the initial selection is literally `_baseHue`), and resets `_fineIndex = COLOR_WHEEL_FINE_MIDPOINT` (`8`).
        *   **Stage 1 (`COARSE` — 32 steps, wrapping):**
            *   Encoder rotation wraps `_coarseIndex` across `0..31` via `PreGamePhase::wrapIndex()` (`(baseHue + idx * 2048) % 65536`, `2048` hue units / `11.25°` per step while preserving `_baseHue`'s sub-step offset).
            *   **`SELECT`:** Transitions to `Stage::FINE` and resets `_fineIndex = 8` (exact `coarseHue`, so a quick second `SELECT` confirms without changing the color).
            *   **`FARKLE`:** Fast-skips `Stage::FINE`, commits `state.prospectiveFirstHue = coarseHue`, and transitions directly to `PlayerSelectionPhase`.
            *   **`CLEAR`:** Returns `game.getPhase<TargetScoreSelectionPhase>()`.
        *   **Stage 2 (`FINE` — 16 steps, clamped):**
            *   Zooms into a `4096`-unit (`22.5°`) arc centered on `coarseHue` with `256` hue units (`~1.4°`) per step: `hue = (coarseHue + (_fineIndex - 8) * 256) % 65536`.
            *   Encoder rotation increments/decrements `_fineIndex` **clamped** to `0..15` (does not wrap).
            *   **`SELECT`:** Commits `state.prospectiveFirstHue = currentHue` and returns `game.getPhase<PlayerSelectionPhase>()`.
            *   **`CLEAR`:** Returns to `Stage::COARSE` (preserving both `_baseHue` and `_coarseIndex`).
        *   *Sentinel Safety:* Because `_baseHue` can be any 16-bit hue, `sanitizePlayerHue()` maps `TEXT_DISPLAY_WHITE_SENTINEL` (`0xFFFF`) to `0` on `onEnter()`, `getCoarseHue()`, and `getCurrentHue()` so the committed hue can never collide with `TextDisplayV2`'s `0xFFFF` white sentinel.
    2.  **Display Behavior (Hooks):**
        *   **`updateTextDisplay()`:** Calls `textDisplay.printColorSelectionScreen(title, currentHue)` where `title` is `"Starting Color"` in `COARSE` and `"Fine Tune Color"` in `FINE`. Displays Hue in degrees (`0`–`359` with a drawn degree circle) and standard `0–255` Hex RGB (e.g., `#FF7800`) tinted in the selected hue.
        *   **`updateProgressGrid()`:**
            *   In `COARSE`: calls `grid.displayColorWheelCoarse(_baseHue, _coarseIndex)` (32-LED full perimeter ring anchored at `(0, 0)` with `_baseHue` + 6×8 solid center swatch).
            *   In `FINE`: calls `grid.displayColorWheelFine(coarseHue, _fineIndex)` (16-LED top-half open arch + 6×8 solid center swatch; bottom perimeter OFF to visually reinforce clamping).

### PlayerSelectionPhase
*   **Why:** Allows users to choose players from a predefined list and populates the `GameState` before gameplay begins.
*   **Inherits From:** `PreGamePhase`
*   **Defined in:** `src/farkle/include/phases/PlayerSelectionPhase.h` & `src/farkle/src/phases/PlayerSelectionPhase.cpp`
*   **Implementation Details:**
    1.  **Name Pool**: The list of available names is managed by the `MemoryCard` component, which reads from `players.csv` and sorts by play frequency.
    2.  **Navigation**: 
        *   **Encoder Rotation**: Increments or decrements the selection by calling `MemoryCard::getNextPlayer()` and `MemoryCard::getPreviousPlayer()`.
    3.  **Adding Players (SELECT)**:
        *   Checks `game.canAddPlayer()` (which queries `grid.isMaxPlayersReached()`).
        *   If allowed, calls `MemoryCard::reservePlayer()` to pull the name from the pool, then calls `game.addPlayer(reservedName)`. This updates both the `GameState` and the hardware (color assignment).
    4.  **Removing Last Player / Back (CLEAR)**:
        *   If `!state.players.empty()`: captures the last player's name, calls `game.removeLastPlayer()` (popping from `state.players` and calling `grid.removeLastPlayer()`), calls `MemoryCard::unreservePlayer(removedName)` to restore them to `PlayerState::AVAILABLE` in the pool (leaving the pool cursor natural), and refreshes `m_currentSelection = game.getMemoryCard().getCurrentPlayer()`.
        *   If `state.players.empty()`: returns `game.getPhase<ColorSelectionPhase>()` (which re-rolls a fresh random `_baseHue` in `onEnter()`).
    5.  **Starting Game (RED/FARKLE)**: 
        *   If `state.players.size() >= 1`:
            *   Calls `MemoryCard::finalizeSelection()` to update and save the player pool.
            *   Generates a new Game ID (`getOrGenerateNextGameId`), sets it active, and creates the `/partial/[ID]/` directory.
            *   Writes the game setup (`targetScore` and player details) to `meta.jsn` via `MemoryCard::writeGameMetadata()`.
            *   Returns `game.getPhase<WaitingPhase>()`.
    6.  **Display Behavior (Hooks)**:
        *   **`updateTextDisplay()`**: Calls `textDisplay.printSelectionScreen("Add Player", currentSelection, getNextPlayerColor(state.players.size()))`. The `currentSelection` is rendered in the specific color that will be assigned to this player index, providing immediate visual feedback of their "identity" before they are added.
        *   **`updateProgressGrid()`**: Calls `grid.displayPlayersPregame(state.getNextPlayerHue(state.players.size()))`.
            *   **Color Sovereignty:** The `GameState` acts as the single source of truth for player colors. It generates unique hues using a Golden Ratio approximation (`(index * 40503) % 65536`).
            *   The phase queries the *prospective* hue for the next player from the `GameState` (using `std::optional` to safely manage the random seed for the first player) and passes it to the `LedProgressGrid` so the pending player's row can blink in their assigned color before confirmation.
