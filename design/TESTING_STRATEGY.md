> **Scope:** Defines the complete strategy for testing game logic, component logic, and performance using a "double mocking" approach in a native environment.
> **Status:** **LIVE DOCUMENT** - This file represents the current source of truth. If code changes, this document MUST be updated.

# Testing Strategy


## 1. Overview
Testing embedded software is challenging because the code usually depends on hardware libraries (like `Arduino.h`, `FastLED`, or `Wire.h`) that do not exist on a standard computer. This often leads developers to rely on manual "upload and verify" loops, which are slow and brittle.

This document outlines a **Native Testing Strategy** using the **Unity** framework within PlatformIO. By decoupling our Game Logic from the physical hardware, we can compile and run the entire Game State Machine on a Linux development machine. This allows for:
*   **Instant Feedback:** Tests run in milliseconds, not minutes.
*   **Logic Verification:** We can mathematically prove that scoring, banking, and state transitions work correctly.
*   **Edge Case Simulation:** We can easily simulate rare events (like 3 consecutive Farkles) that are hard to trigger manually.

## 2. Testing Architecture

We will utilize PlatformIO's multi-environment capability to create two distinct build contexts.

### 2.1 The Environments
1.  **`env:nucleo_f401re` (Target)**
    *   **Purpose:** The real firmware running on the hardware.
    *   **Includes:** Real Game Logic + Real Hardware Drivers (`lib/components`).
    *   **Libraries:** `Arduino`, `FastLED`, `U8g2`.

2.  **`env:native` (Host)**
    *   **Purpose:** Unit tests running on your Linux machine.
    *   **Includes:** Real Game Logic + **Fake** Hardware Drivers (`test/mocks`).
    *   **Libraries:** *None* (Standard C++ only).

### 2.2 The "Fake" Driver Strategy (Link-Time Substitution)
To make the Game Logic compile on Linux, we must provide implementations of the hardware classes (`ScoreDisplay`, `ControlPad`, etc.) that mimic the real interfaces but remove the hardware dependencies.

*   **The Real `ScoreDisplay`:** Includes `<FastLED.h>`, sends data to shift registers/LED strips.
*   **The Fake `ScoreDisplay`:** Includes standard `<vector>` or `<string>`, stores the value in a public variable (e.g., `int capturedValue;`).

**Mechanism:**
In `platformio.ini`, we will configure the `native` environment to:
1.  **Ignore** the real component libraries (`lib_ignore`).
2.  **Include** the mock libraries (`test/mocks`).

This effectively "tricks" the `Game` class. When `Game.cpp` calls `scoreDisplay.show(500)`, it thinks it's talking to hardware, but it's actually talking to our Fake, which simply records `lastShownScore = 500`.

## 3. Directory Structure

The test directory is structured to separate mock implementations from the actual tests, and to categorize tests by their scope.

```text
test/
├── README
├── mocks/
│   ├── include/
│   │   ├── Arduino.h
│   │   ├── FastLED.h
│   │   ├── EEPROM.h
│   │   ├── MemoryCard.h    # Mock with spy variables for all lifecycle methods
│   │   ├── ...
│   └── src/
│       ├── Arduino.cpp
│       └── ...
└── test_game_logic/
    ├── test_main.cpp
    ├── test_utils.cpp
    ├── test_utils.h
    ├── small_tests/
    │   ├── test_BankingPhase.cpp
    │   ├── test_FarklingPhase.cpp
    │   ├── test_TurnRecord.cpp
    │   └── ...
    ├── medium_tests/
    │   ├── test_turn_lifecycle.cpp
    │   ├── test_undo.cpp
    │   └── ...
    └── large_tests/
        └── test_full_game.cpp
```

## 4. Test Pyramid Strategy

We will structure our tests into three tiers based on scope and complexity. This ensures we cover individual logic, state handoffs, and full game flows.

### 4.1 SMALL Tests (Unit Tests)
**Focus:** Isolation. Verification of individual `GamePhase` classes.
**Location:** `test/test_game_logic/small_tests/`

*   **`test_WaitingPhase.cpp`**
    *   **`test_WaitingPhase_ScoreAccumulation`:** Verifies that the `atRiskScore` correctly accumulates when score buttons are pressed.
    *   **`test_WaitingPhase_LeaderboardScrolling`:** Verifies leaderboard scrolling behavior.
    *   **`test_WaitingPhase_FinalRoundBlinking`:** Verifies that the Competition Score display blinks when `finalRoundTriggered` is true.
    *   **`test_WaitingPhase_ScoreCorrection`:** Verifies that the `atRiskScore` is cleared when the `CLEAR` button is pressed.
    *   **`test_WaitingPhase_TransitionToBanking`:** Verifies that the game transitions to the `BankingPhase` when the `BANK` button is pressed.
    *   **`test_WaitingPhase_TransitionToFarkling`:** Verifies that the game transitions to the `FarklingPhase` when the `FARKLE` button is pressed.
    *   **`test_WaitingPhase_TransitionToPenaltyFarkling`:** Verifies that PenaltyFarklingPhase IS triggered if the player has 3 consecutive farkles.
    *   **`test_WaitingPhase_GridAnimationScores`:** Verifies that the LedProgressGrid receives the correct scores and YES blinking score during the WaitingPhase.
    *   **`test_WaitingPhase_ScoreClickSounds`:** Verifies score low/mid/high sounds are played when score adjustment buttons are pressed.

*   **`test_BankingPhase.cpp`**
    *   **`test_BankingPhase_AnimationMath`:** Verifies that the score animation correctly moves points from `atRiskScore` to the player's score.
    *   **`test_BankingPhase_FinalRoundBlinking`:** Verifies that the Competition Score display blinks when `finalRoundTriggered` is true.
    *   **`test_BankingPhase_ZeroFloorSafety`:** Verifies that `atRiskScore` does not go negative when the points to be moved in one loop are greater than the remaining `atRiskScore`.
    *   **`test_BankingPhase_InputSpamming`:** Verifies that button presses are ignored while the banking animation is in progress.
    *   **`test_BankingPhase_ManualAdvance`:** Verifies that a button press transitions to the `WaitingPhase` after the banking animation is complete.
    *   **`test_BankingPhase_FarkleResetOnEnter`:** Verifies that the player's consecutive farkle count is reset to 0 immediately upon entering the `BankingPhase`.
    *   **`test_BankingPhase_LightsOffDuringAnimation`:** Verifies that the `FarkleWarningLights` are off during the banking animation as a result of the farkle count reset.
    *   **`test_BankingPhase_GridAnimationScores`:** Verifies that the LedProgressGrid receives the correct scores and NO blinking score during the BankingPhase.
    *   **`test_BankingPhase_SoundEffectTriggered`:** Verifies that the banking sound plays when entering the phase and stops when the animation is completed.

*   **`test_FarklingPhase.cpp`**
    *   **`test_FarklingPhase_AnimationMath`:** Verifies that the `atRiskScore` drains to 0 but does NOT add to player score.
    *   **`test_FarklingPhase_FinalRoundBlinking`:** Verifies that the Competition Score display blinks when `finalRoundTriggered` is true.
    *   **`test_FarklingPhase_ZeroFloorSafety`:** Verifies that `atRiskScore` does not go negative.
    *   **`test_FarklingPhase_InputSpamming`:** Verifies that button presses are ignored while the farkling animation is in progress.
    *   **`test_FarklingPhase_ManualAdvance`:** Verifies that a button press transitions to the `WaitingPhase` after the animation is complete.
    *   **`test_FarklingPhase_NoHarmNoFoul_NoIncrement`:** Verifies that if a player has 0 banked points, their `farkle_count` does **not** increment upon farkling.
    *   **`test_FarklingPhase_IncrementWithPoints`:** Verifies that farkle_count DOES increment if the player has points.
    *   **`test_FarklingPhase_GridAnimationScores`:** Verifies that the LedProgressGrid receives the potential score as the base score, and NO blinking score during the FarklingPhase.
    *   **`test_FarklingPhase_SoundEffectTriggered`:** Verifies that the farkle sound plays when entering the phase and stops when the animation is completed.

*   **`test_PenaltyFarklingPhase.cpp`**
    *   **`test_PenaltyFarklingPhase_AnimationMath`:** Verifies that the score animation correctly moves points from atRiskScore (negative) to 0 and subtracts from the player's score, after the 5-second pause.
    *   **`test_PenaltyFarklingPhase_BlinkParameter`:** Verifies that the blink parameter is correctly passed to the ScoreDisplay during THE_PAIN.
    *   **`test_PenaltyFarklingPhase_ZeroCeilingSafety`:** Verifies that `atRiskScore` does not go above 0.
    *   **`test_PenaltyFarklingPhase_InputSpamming`:** Verifies that button presses are ignored during both the "Pain" and "Drain" stages.
    *   **`test_PenaltyFarklingPhase_ManualAdvance`:** Verifies that a button press transitions to the `WaitingPhase` after the animation is complete.
    *   **`test_PenaltyFarklingPhase_FinalRoundBlinking`:** Verifies that the Competition Score display blinks when `finalRoundTriggered` is true.
    *   **`test_PenaltyFarklingPhase_GridAnimationScores`:** Verifies that the LedProgressGrid receives the correct scores and NO blinking score during the PenaltyFarklingPhase.
    *   **`test_PenaltyFarklingPhase_SoundEffectTriggered`:** Verifies that the penalty farkle siren plays when entering the phase and stops when transitioning from the "pain" stage to the "drain" stage.

*   **`test_EndOfTurnPhase.cpp`**
    *   **`test_EndOfTurnPhase_ManualAdvance`:** Verifies that a button press advances the turn and transitions to `WaitingPhase`.
    *   **`test_EndOfTurnPhase_RotationAdvance`:** Verifies that a rotation advances the turn and transitions to WaitingPhase.
    *   **`test_EndOfTurnPhase_FinalRoundTrigger`:** Verifies that the phase correctly triggers final round if score condition met.
    *   **`test_EndOfTurnPhase_DisplayClearsAtRisk`:** Verifies that the At-Risk display is cleared when the turn ends.
    *   **`test_EndOfTurnPhase_WaitWithoutInput`:** Verifies that the phase properly waits and automatically advances after a 3-second timeout.
    *   **`test_EndOfTurnPhase_FinalRoundBellTriggered`:** Verifies that the final round bell plays when the final round is triggered.

*   **`test_TargetScoreSelectionPhase.cpp`**
    *   **`test_TargetScoreSelection_InitialState`**: Verifies that the phase starts with the default target score (10,000).
    *   **`test_TargetScoreSelection_Adjustment`**: Verifies that `rotationDelta` (Encoder) increments and decrements the target score correctly.
    *   **`test_TargetScoreSelection_Clamping`**: Verifies that the target score is clamped between 1,000 and 20,000.
    *   **`test_TargetScoreSelection_Transition`**: Verifies that pressing `SELECT` transitions to `ColorSelectionPhase`, and `BANK`/`FARKLE` do not.
    *   **`test_TargetScoreSelection_ClearReturnsToStartup`**: Verifies that pressing `CLEAR` resets the modified target score back to default (`10,000`) and transitions back to `StartupPhase`.

*   **`test_ColorSelectionPhase.cpp`**
    *   **`test_ColorSelection_InitialRandomAndCoarseWrapping`**: Verifies `onEnter()` starts in `Stage::COARSE` anchored at index `0` (`(0, 0)`) on a full-range random 16-bit `_baseHue` (capable of non-multiple-of-2048 values), wraps `_coarseIndex` on positive/negative/multi-tick encoder deltas while preserving `_baseHue`'s sub-step offset, and renders `"Starting Color"` + `displayColorWheelCoarse(_baseHue, _coarseIndex)`.
    *   **`test_ColorSelection_CoarseFarkleSkipsFine`**: Verifies pressing `FARKLE` in `Stage::COARSE` skips `Stage::FINE`, commits the coarse hue to `state.prospectiveFirstHue`, and transitions directly to `PlayerSelectionPhase`.
    *   **`test_ColorSelection_CoarseClearReturnsToTargetScore`**: Verifies pressing `CLEAR` in `Stage::COARSE` returns to `TargetScoreSelectionPhase` without committing `prospectiveFirstHue`.
    *   **`test_ColorSelection_FineStage_Clamping_AndConfirm`**: Verifies pressing `SELECT` in `Stage::COARSE` enters `Stage::FINE` centered at midpoint (`8`, matching the exact coarse hue), clamps encoder rotation to `0..15` (no wrap), renders `"Fine Tune Color"` + `displayColorWheelFine()`, and commits the fine-tuned hue to `state.prospectiveFirstHue` on `SELECT` when transitioning to `PlayerSelectionPhase`.
    *   **`test_ColorSelection_FineClearReturnsToCoarse`**: Verifies pressing `CLEAR` in `Stage::FINE` returns to `Stage::COARSE`, preserving both `_baseHue` and `_coarseIndex` without committing `prospectiveFirstHue`, and re-entering `Stage::FINE` resets `_fineIndex` to midpoint (`8`).
    *   **`test_ColorSelection_IgnoredButtons`**: Verifies `BANK` is ignored in both `Stage::COARSE` and `Stage::FINE`, and `FARKLE` is ignored in `Stage::FINE` (does not commit `prospectiveFirstHue` or transition).
    *   **`test_ColorSelection_HueWrapAndSentinelSafety`**: Verifies coarse/fine hue wraparound modulo `65536` and that `sanitizePlayerHue()` maps `TextDisplayV2`'s `0xFFFF` white sentinel to `0` (including exact coarse/fine offset collisions landing on `0xFFFF`).

*   **`test_PlayerSelectionPhase.cpp`**
    *   **`test_PlayerSelection_InitialState`**: Verifies that the phase starts with the first name in the pool and an empty player list (after transitioning from target selection).
    *   **`test_PlayerSelection_Cycling`**: Verifies that `rotationDelta` (Encoder) navigates the filtered name list correctly, including wrapping behavior.
    *   **`test_PlayerSelection_AddPlayer`**: Verifies that pressing **SELECT** adds the selected name to the `GameState`, assigns a color in the `LedProgressGrid`, and removes the name from the selection list.
    *   **`test_PlayerSelection_Filtering`**: Verifies that multiple added players are all removed from the selection list and index stays valid.
    *   **`test_PlayerSelection_MaxPlayers`**: Verifies that the phase respects the hardware limit by disabling player addition once the `LedProgressGrid` is full (8 players).
    *   **`test_PlayerSelection_TransitionValidation`**: Verifies that pressing **FARKLE** (Red) is ignored if the player list is empty, but successfully transitions to `WaitingPhase` if at least one player exists. Also asserts that `getOrGenerateNextGameId`, `initializeGameDirectory`, `writeGameMetadata`, and `setActiveGameId` are all called on `MemoryCard` when the game starts, verifying the full file lifecycle is triggered. Specifically, it enforces that `setActiveGameId` is called **LAST** to ensure a valid game is only "armed" after its metadata and directory are committed.
    *   **`test_PlayerSelection_AddLastPlayerFallsBack`**: Verifies that adding the last name in the filtered pool falls back to the previous available name.
    *   **`test_PlayerSelection_ClearRemovesLastPlayerAndUnreserves`**: Verifies that pressing `CLEAR` when players have been added pops the most recently added player from `GameState` and `LedProgressGrid`, unreserves them back into the `MemoryCard` pool, and allows backing out of `"ROSTER FULL"`.
    *   **`test_PlayerSelection_ClearWhenEmptyReturnsToColorSelection`**: Verifies that pressing `CLEAR` when 0 players are selected transitions back to `ColorSelectionPhase` (which enters `Stage::COARSE` with a fresh random `_baseHue`).

*   **`test_StartupPhase.cpp`**
    *   **`test_StartupPhase_NewGameSound`**: Verifies that the new game sound plays when a new game is selected.
    *   **`test_StartupPhase_ResumeGameSound`**: Verifies that the resume game sound plays when resuming an archived game.
    *   **`test_StartupPhase_SettingsOption_Navigation`**: Verifies that `"Settings"` is present in the startup menu (both with and without an active game) and pressing `SELECT` transitions to `SettingsMenuPhase`.

*   **`test_SettingsPhases.cpp`**
    *   **`test_SettingsMenuPhase_Navigation_AndExit`**: Verifies scrolling through `"Volume"`, `"Brightness"`, `"Anim Speed"`, and `"Back"` (including multi-tick deltas), transitions to each dedicated editor phase, cursor preservation on return, and confirms both `"Back"` (`SELECT`) and `CLEAR` reset cursor and return to `StartupPhase`.
    *   **`test_VolumeSettingsPhase_Clamping_Preview_AndSave`**: Verifies volume clamps to `1–11`, clears the grid, skips `saveSettings()` when unchanged, plays `SFX_BANKING` at the scaled DFPlayer volume on each step, saves to `MemoryCard::saveSettings()`, stops audio, and returns to `SettingsMenuPhase` on `SELECT`.
    *   **`test_VolumeSettingsPhase_CancelReverts`**: Verifies pressing `CLEAR` in `VolumeSettingsPhase` (both with and without prior rotation) discards pending changes, reverts `SoundPlayer` volume without touching display brightness, stops `SFX_BANKING`, skips `saveSettings()`, and returns to `SettingsMenuPhase`.
    *   **`test_BrightnessSettingsPhase_Clamping_Preview_AndSave`**: Verifies brightness clamps to `1–11`, triggers `LedProgressGrid::displayBrightnessPreview()` and scaled `ScoreDisplay` intensity live, clears secondary score displays and `FarkleWarningLights` (from a non-zero sentinel), skips `saveSettings()` when unchanged, applies saved brightness across all 3 lighting components without sending DFPlayer `setVolume()`, and clears the grid on return.
    *   **`test_BrightnessSettingsPhase_CancelReverts`**: Verifies pressing `CLEAR` in `BrightnessSettingsPhase` restores saved brightness across all 3 lighting components without sending `setVolume()`, skips `saveSettings()`, and returns to `SettingsMenuPhase`.
    *   **`test_AnimSpeedSettingsPhase_Options_SaveAndCancel`**: Verifies cycling/clamping across `"Slow"`, `"Normal"`, `"Fast"`, clears the grid (no preview), skips `saveSettings()` when unchanged, saves on `SELECT`, and discards on `CLEAR` when returning to `SettingsMenuPhase`.
    *   **`test_Settings_AnimationSpeedMultipliers`**: Verifies `BankingPhase`, `FarklingPhase`, and `PenaltyFarklingPhase` drain rates (and both `atRiskScore` and `player.score`) scale by `0.5×` (Slow), `1.0×` (Normal), and `1.5×` (Fast), while `PAIN_DURATION` (5 s) and `EndOfTurnPhase` (3 s) remain unaffected.
    *   **`test_Settings_PreservedAcrossGameReset`**: Verifies `Game::setup()` pushes loaded boot volume and brightness scale to all affected components and `GameState::reset()` preserves `state.settings`.

*   **`test_WaitingPhase.cpp`**
    *   **`test_WaitingPhase_TieBreakerSorting`**: Verifies that players with identical scores are sorted by the tiebreaker (turns away from the current player) when updating the leaderboard list.

*   **`test_multi_press.cpp`** (Test Utilities Verification)
    *   **`test_simulate_button_press_count`**: Verifies that `simulateButtonPress` correctly interprets the optional `count` parameter to trigger multiple button presses in sequence, ensuring the test utility functions as intended.

*   **`test_TurnRecord.cpp`** (64-Bit Packing & Unpacking)
    *   **`test_TurnRecord_pack_basic`**: Verifies the 64-bit layout (`TURN_RECORD_SIZE == 8`), exact bit positions, non-zero `lostAtRisk`, zeroed reserved bits (`28–31`, `48–63`), and unpack round-trip.
    *   **`test_TurnRecord_pack_penalty`**: Verifies a penalty turn with max 20-bit score (`0xFFFFF`), max 4-bit player index (`15`), max farkle count (`2`), `finalRound`/`penalty` flags, and max 16-bit `lostAtRisk` (`0xFFFF`) without cross-contamination.
    *   **`test_TurnRecord_pack_reserved_bits_zero`**: Verifies reserved flag bits `28–31` and upper reserved bits `48–63` stay strictly `0` under overflowed field inputs.
    *   **`test_TurnRecord_pack_negative_score_clamped`**: Verifies negative score input clamps to `0` without corrupting adjacent fields or reserved bits.
    *   **`test_TurnRecord_pack_default_lost_at_risk`**: Verifies 5-argument `TurnRecord::pack(...)` defaults `lostAtRisk` to `0`.

### 4.2 MEDIUM Tests (Integration Tests)
**Focus:** Handoffs. Verification of state persistence across phase transitions.
**Location:** `test/test_game_logic/medium_tests/`

*   **`test_turn_lifecycle.cpp`**
    *   **`test_TurnLifecycle_FullSetupAndTurn`**: Enhanced to start in `TargetScoreSelectionPhase`, transition through `ColorSelectionPhase` (verifying Player 1 receives the selected hue and subsequent players derive via the Golden Ratio jump) and `PlayerSelectionPhase`, add specific players, and verify that those specific players are the ones active during the `WaitingPhase`.
    *   **`test_TurnLifecycle_StandardTurn`**: Verifies that a standard turn correctly banks the score and advances to the next player, asserting that `MemoryCard::appendTurnRecord()` receives the packed 64-bit record (`score == 1500`, `playerIndex == 0`, `farkleCount == 0`, `finalRound == false`, `penalty == false`, `lostAtRisk == 0`) and resets `lostAtRiskThisTurn` to `0`.
    *   **`test_TurnLifecycle_StandardFarkle_CapturesLostAtRisk`**: Verifies that a standard Farkle with unbanked points (`750`) captures `lostAtRisk` before the drain animation, logs `lostAtRisk == 750`, and resets `lostAtRiskThisTurn` to `0`.
    *   **`test_TurnLifecycle_StandardFarkle_ZeroAtRisk`**: Verifies that a standard Farkle with `0` unbanked points logs `lostAtRisk == 0`.
    *   **`test_TurnLifecycle_PenaltyFarkle_CapturesLostAtRiskBeforeOverwrite`**: Verifies that a 3rd consecutive penalty Farkle captures `lostAtRisk` (`650`) strictly before the `-1,000` `atRiskScore` overwrite, logs `penalty == true`, the reduced score, and `lostAtRisk == 650`, and clears transient flags.
    *   **`test_TurnLifecycle_BankAfterFarkle_LogsZeroLostAtRisk`**: Verifies that a banked turn following a Farkle logs `lostAtRisk == 0` with no bleed-over from the prior turn.
    *   **`test_TurnLifecycle_RoundRobin`**: Verifies that the game correctly cycles through the dynamic list of players created during setup.
    *   **`test_TurnLifecycle_ClearButton`**: Verifies that the clear button resets the `atRiskScore` to 0.

*   **`test_undo.cpp`** (Undo Feature Integration)
    *   **`test_Undo_StepsBackAndRestoresScore`**: Verifies that a successful undo steps `currentPlayerIndex` back one and restores the previous player's score and farkle count from the `UndoResult`.
    *   **`test_Undo_NoOpWhenJournalEmpty`**: Verifies that a failed undo (e.g., journal is empty) leaves the entire `GameState` unchanged — score, player index, and farkle count are all unmodified.
    *   **`test_Undo_WrapsAroundToLastPlayer`**: Verifies that undoing when `currentPlayerIndex` is 0 correctly wraps around to the last player in the roster.
    *   **`test_Undo_ClearsPendingAtRiskScore`**: Verifies that a successful undo also clears any pending `atRiskScore` to 0, preventing phantom scores from the cancelled turn.
    *   **`test_Undo_RestoresFarkleCount`**: Verifies that the previous player's `farkle_count` (not just their score) is correctly restored from the undo record, covering the case where a player had accumulated consecutive farkles.
    *   **`test_Undo_CompetitorDisplayUpdatedForLeader`**: Verifies that when an undo lands on the leading player, `_recomputeLeaderboard` is called and `currentCompetitorRank` is set to 1 (showing 2nd place) rather than 0, preventing the leader from seeing their own score as the competitor.
    *   **`test_Undo_ClearsFinalRoundWhenTriggeringTurnUndone`**: Verifies that undoing the turn that pushed a player to or above `targetScore` clears `finalRoundTriggered` and stops the `COMPETITION_SCORE` display from blinking.
    *   **`test_Undo_KeepsFinalRoundWhenAnotherPlayerAtTarget`**: Verifies that undoing a later turn during the final round keeps `finalRoundTriggered` true and keeps `COMPETITION_SCORE` blinking while another player still has `score >= targetScore`.

*   **`test_main_menu_navigation.cpp`** (Main Menu & Back Navigation Integration)
    *   **`test_MainMenu_FromPreGameResetsStateAndSettingsPreview`**: Verifies `ButtonAction::MAIN_MENU` from `TargetScoreSelectionPhase`, `ColorSelectionPhase`, `PlayerSelectionPhase`, `SettingsMenuPhase`, `VolumeSettingsPhase`, and `BrightnessSettingsPhase` returns cleanly to `StartupPhase`, stops active SFX, reverts unsaved volume/brightness previews, resets `SettingsMenuPhase` cursor to `0`, and resets volatile `GameState` (including `targetScore` back to `10,000`) while preserving saved `state.settings`.
    *   **`test_MainMenu_FromStartupIsNoOp`**: Verifies `ButtonAction::MAIN_MENU` while already in `StartupPhase` does not re-trigger `resetGame()` or disrupt selection.
    *   **`test_MainMenu_FromWaitingPhasePreservesActiveGame`**: Verifies `ButtonAction::MAIN_MENU` during `WaitingPhase` returns to `StartupPhase` with volatile state cleared without deleting the active partial game on `MemoryCard` (so `"Resume Game"` remains available).
    *   **`test_MainMenu_BlockedDuringAnimationsAndEndOfTurn`**: Verifies `ButtonAction::MAIN_MENU` is ignored during `BankingPhase`, `FarklingPhase`, `PenaltyFarklingPhase`, and `EndOfTurnPhase` (`canReturnToMainMenu() == false`), keeping animations and turn journaling uninterrupted.
    *   **`test_MainMenu_FromPostGameExitsAfterFinalization`**: Verifies `PostGamePhase_V1` blocks `MAIN_MENU` until archival (`m_finalized == true`) runs on its first `update()`, after which `MAIN_MENU` stops victory audio and returns cleanly to `StartupPhase`.

*   **`test_house_rules.cpp`** (Owner Decisions)
    *   Holds the real phases to the decisions recorded in `decisions/`. The rules live in `decisions/rules/*.sur`, each with a plain Python version used only to generate `*.cases.json`. If one of these tests fails, fix the code or ask the owner; never edit the saved cases to make it pass.
    *   **`test_HouseRules_ThirdFarkleBelowPenaltyGoesToZero`**: Verifies that a third farkle on 600 points leaves 0, not -400.
    *   **`test_HouseRules_ThirdFarkleAroundPenalty`**: Verifies the penalty at 0, 999, 1,000 and 1,001 points.
    *   **`test_HouseRules_ThirdFarkleSavedCases`**: Replays every case in `third_farkle.cases.json`.
    *   **`test_HouseRules_PassedOnLastTurnGetsNoReply`**: Verifies, through the buttons, that the first player to reach the target gets no further turn when passed on the last turn.
    *   **`test_HouseRules_TieGoesToFirstThere`**: Verifies that a tie at the top after the last round goes to the player who got there first.
    *   **`test_HouseRules_LastRoundSavedCases`**: Replays every case in `last_round.cases.json` (ties, late overtakes, one to eight players).

*   **`test_tie_breaking.cpp`**
    *   **`test_TieBreaking_Case1`**: Verifies that if multiple players reach the same score (exactly at target), the first one who reached it in the rotation wins. Also verifies the in-game ranked list logic during tiebreakers.
    *   **`test_TieBreaking_Case2`**: Verifies that if multiple players reach the same score (above target), the first one who reached it in the rotation wins. Also verifies the in-game ranked list logic during tiebreakers.
    *   **`test_TieBreaking_Case3`**: Edge case verifying that "first" is calculated relative to the player who triggered the final round, even if the trigger happens late in the roster. Also verifies the in-game ranked list logic during tiebreakers.

*   **`test_conditional_at_risk_display.cpp`**
    *   **`test_DisplayLogic_PlayerSelection_DisplaysOff`**: Verifies that during the selection phase, `ScoreDisplay` segments and `FarkleWarningLights` are explicitly cleared (except `COMPETITION_SCORE` which shows the target score).
    *   **`test_DisplayLogic_WaitingPhase_ShowsZero`**: Verifies that in `WaitingPhase`, an `atRiskScore` of 0 is displayed as "0" on the `ScoreDisplay`.
    *   **`test_DisplayLogic_BankingPhase_ClearsZero`:** Verifies that in `BankingPhase`, an `atRiskScore` of 0 results in the display being cleared.
    *   **`test_DisplayLogic_FarklingPhase_ClearsZero`:** Verifies that in `FarklingPhase`, an `atRiskScore` of 0 results in the display being cleared.
    *   **`test_DisplayLogic_PenaltyFarklingPhase_ClearsOnlyAtZero`:** Verifies that in `PenaltyFarklingPhase`, the at-risk display remains visible while the score is negative (during "the pain" and "the drain" stages) and only turns off once the animation completes at exactly 0.
    *   **`test_DisplayLogic_InGamePhase_PassesAllFarkleCounts`:** Verifies that the game logic correctly passes all players' farkle counts (not just the current player's) to the `FarkleWarningLights` component, enabling system-wide status display.
    *   **`test_DisplayLogic_BankingPhase_NoBlinking`:** Verifies that during BankingPhase, blinkingPlayerIndex should be -1.
    *   **`test_DisplayLogic_ScoreToggle`:** Verifies that toggling the score display mode between PENDING and BANKED correctly updates the current player's score display.

### 4.3 LARGE Tests (System / End-to-End Tests)
**Focus:** The Macro Game Loop. Win conditions and game completion.
**Location:** `test/test_game_logic/large_tests/`

*   **`test_full_game.cpp`**
    *   **`test_FullGame_StandardGame`**: Simulates a full game until `PostGamePhase_V1` is reached. Also asserts that `MemoryCard::finalizeGame()` was called, verifying the archive step (copy-mark-delete to `/archive/`) is triggered at game end.
    *   **`test_FullGame_TripleFarkle`:** Verifies the triple farkle penalty and reset behavior.
    *   **`test_FullGame_TripleFarkle_ScoreLessThanPenalty`:** Verifies that player score does not go negative when triple farkled.
    *   **`test_FullGame_AutoAdvanceTurn`:** Verifies that a full game can be completed solely via the 3-second automatic timeout for turn advancement.
    *   **`test_FullGame_FinalRoundBlinking`**: Verifies that the Competition Score display begins blinking as soon as the final round is triggered and remains blinking until the game ends.
    *   **`test_FullGame_ScoreToggle`**: Verifies a full game loop incorporating the Total Score Toggle functionality, ensuring the display reads differently based on the switch state.
    *   **`test_PostGame_FinalizeCalledOnce`**: Verifies that `MemoryCard::finalizeGame()` is called exactly once when the game ends, even when `PostGamePhase_V1::update()` is called multiple times in the frozen state. Also asserts the correct sequence: final round triggered → last player takes turn → WaitingPhase detects win on next entry.
    *   **`test_FullGame_ResumeActiveGame`**: Verifies the end-to-end recovery of an active game. Ensures that when `MemoryCard::hasActiveGame()` is true, the `StartupPhase` allows selecting "Resume Game" which loads metadata and game journal successfully, skips player selection, and starts directly in the `WaitingPhase` with the correct state.
    *   **`test_FullGame_ResumeActiveGame_GridInitialization`**: Verifies that resuming an active game correctly calls `resumeGameDisplays()` to initialize the hardware progress grid with restored players and target score.
    *   **`test_FullGame_AllGameSoundsTriggered`**: Simulates a full game flow and verifies that all game sounds (score clicks, banking, farkle, penalty farkle, final round bell, victory fanfare) play correctly at the appropriate moments.
    *   **`test_FullGame_SystemSoundsTriggered`**: Verifies that system sounds (startup chime, new game sound, resume game sound) are triggered correctly during initialization and game launch.
    *   **`test_PostGame_EncodesAndDisplaysPage0QROnce`**: Verifies `PostGamePhase_V1` captures the pre-finalization game ID (`42`, not `0`), invokes `encodeArchivedGame(42)` and `generateQRMatrix(0)` exactly once across multiple idle frames after `finalizeGame()` clears `mock_activeGameId`, and calls `drawQRCode` with Page `0` and the encoder's `modules` (`57`), `pageCount` (`2`), and matrix pointer.
    *   **`test_PostGame_QREncodeFailureFallsBackToWinnerText`**: Verifies that when `encodeArchivedGame` returns `false`, `generateQRMatrix` and `drawQRCode` are not called and `display()` gracefully prints `<Winner> WINS!`.
    *   **`test_PostGame_QRStateAllowsMainMenuExitAfterFinalization`**: Verifies Hold-CLEAR 2s (`ButtonAction::MAIN_MENU`) still exits cleanly to `StartupPhase` once finalization and Page 0 QR generation complete (`canReturnToMainMenu() == true`).


## 5. Implementation Steps

1.  **Create `platformio.ini` Native Env:** Configure build flags and library ignores.
2.  **Scaffold Mocks:** Create `test/mocks/include` and copy the public function signatures from `lib/components`. Remove all private hardware variables and includes.
3.  **Implement Fake Logic:** Update `FakeScoreDisplay.cpp` to store values in public variables for inspection.
4.  **Write Tests:** Create `test/test_game_logic/test_transitions.cpp` using the Unity `TEST_ASSERT` macros.
5.  **Run:** Execute `pio test -e native`.

## 6. Component Performance Testing

To verify the performance and correctness of individual hardware components (like `ScoreDisplay`) without flashing hardware, we use a specialized test environment `env:component_tests`.

### 6.1 Strategy: "Double Mocking"
We employ a two-layer mocking strategy to isolate different parts of the system:
1.  **Game Logic Tests (`env:native`):** We mock the *Component* (e.g., `FakeScoreDisplay`). This assumes the component works and tests the game rules.
2.  **Component Tests (`env:component_tests`):** We use the **REAL** component code (`ScoreDisplay.cpp`, `TextDisplayV2.cpp`) but mock the **External Hardware Library** (e.g., `SPI.h`, `Adafruit_ST7789.h`).

### 6.2 Why this is needed
*   **Hardware-Independent Correctness:** Verifies logic like "splitting a 5-digit number into characters" or "padding with spaces" works correctly before it touches a real chip.
*   **Performance Benchmarking:** Tests can use `std::chrono` to measure execution time (e.g., "10,000 writes in 500us"), helping us catch regressions in critical loops.

### 6.3 Running Component Tests
To run these tests, use the PlatformIO CLI:
```bash
pio test -e component_tests
```

### 6.4 Directory Structure
*   `test/test_component_*/`: Contains the test suites for components (e.g., `test_component_score_display/`, `test_component_led_progress_grid/`).
    *   **Note on Subdirectories**: Individual components have their own test subdirectories to avoid linker conflicts. The Unity framework's `setUp`, `tearDown`, and `main` functions would otherwise cause multiple-definition errors when compiling all component tests into a single test runner.
*   `test/mocks/libs/`: Contains mocks for external libraries (e.g., `SPI.h`, `Adafruit_NeoPixel.h`, `Adafruit_ST7789.h`) used by components.

### 6.5 Example Test Cases: `ScoreDisplay`
*   **`test_ScoreDisplay_Correctness_Overflow`**: Verifies that numbers greater than 99,999 are capped and displayed as "99999".
*   **`test_ScoreDisplay_Blinking_Intensity`**: Verifies that when `blink` is enabled, calling `print_number` (which should be called every frame) results in the intensity toggling between `SCORE_BLINK_LOW` (2) and `SCORE_BLINK_HIGH` (12) as time advances.
*   **`test_ScoreDisplay_HardwareInteractionOptimization`**: Verifies that the internal state caching prevents redundant hardware calls when the requested state (number, blink mode, intensity) has not changed.
*   **`test_ScoreDisplay_Performance`**: Benchmarks the execution time of repeated display updates to ensure high-speed SPI transactions perform adequately in critical loops.
*   **`test_ScoreDisplay_Security_InvalidType`**: Verifies that passing an invalid `DisplayType` enum value does not crash the system and is gracefully rejected.
*   **`test_ScoreDisplay_Security_NegativeOverflow`**: Verifies that deeply negative numbers (e.g., -12345, which would require 6 digits including the sign) are clamped to `-9999` to prevent out-of-bounds memory writes when formatting the display segments.
*   **`test_ScoreDisplay_BrightnessScale`**: Verifies `setBrightnessScale()` scales normal (`8`) and blink (`2`/`12`) intensities within `0–15`, clamps out-of-range scales (negative and `> 1.0`), short-circuits unchanged scales, and invalidates cached intensity so the next `print_number()` updates hardware.

### 6.6 Example Test Cases: `TextDisplayV2`
*   **`test_begin`**: Verifies that the display initialization sequence correctly configures the Adafruit ST7789 library (init, setRotation, fillScreen).
*   **`test_print`**: Verifies that `print()` passes the correct text content and mapped RGB565 color to the underlying Adafruit display graphics API.
*   **`test_print_caching`**: Verifies that repeated calls to `print()` with the exact same text and color do not trigger redundant hardware rendering.
*   **`test_printSelectionScreen`**: Verifies that the selection screen correctly renders both the title text and the item text, along with generating the geometric up/down arrow indicators.
*   **`test_mode_switching`**: Verifies that transitioning between different display modes (e.g., MESSAGE to SELECTION) correctly invalidates the cache and forces a full screen redraw even if text overlaps.
*   **`test_selection_screen_caching`**: Verifies that state caching works correctly for the interactive selection screen to optimize layout updates.
*   **`test_colorHSVtoRGB565`**: Verifies that the custom, lightweight hue-to-RGB565 math correctly converts extreme inputs, mapping Hue 0 correctly to Red (0xF800).
*   **`test_printColorSelectionScreen`**: Verifies that `printColorSelectionScreen()` renders the title (`"Starting Color"` / `"Fine Tune Color"`), Hue in degrees (`0`–`359`) with a drawn degree circle (`drawCircle`) positioned to the upper-right of the degree text, and standard `0–255` `#RRGGBB` hex string tinted in the selected RGB565 color (treating `0xFFFF` as a real hue rather than the white sentinel).
*   **`test_colorHSVtoRGB888_AllSextants`**: Verifies `colorHSVtoRGB888()` and `printColorSelectionScreen()` across remaining HSV sextants and mixed hues (Orange `30°`, Yellow `60°`, Cyan `180°`, Blue `240°`, Magenta `300°`).
*   **`test_printColorSelectionScreen_caching`**: Verifies repeated calls with identical `(title, hue)` skip redundant SPI redraws, changing `hue` alone refreshes only the dynamic readout region with exact `fillRect` erase bounds without a full-screen clear, changing `title` triggers a full redraw, and `SELECTION <-> COLOR_SELECTION` mode switches force full redraws (`fillScreen`).
*   **`test_drawQRCode_SinglePageGeometry`**: Verifies pure white `fillScreen(ST77XX_WHITE)`, no footer text, and exact integer scaling, centering, and quiet-zone geometry for V6 (`41`), V10 (`57`), and V14 (`73`).
*   **`test_drawQRCode_HorizontalRunMerging`**: Verifies consecutive dark modules per row merge into single `fillRect` calls while isolated modules remain 1-module wide, empty rows emit nothing, and rows never merge vertically.
*   **`test_drawQRCode_CachingSkipsRedundantRedraw`**: Verifies identical bitmap contents and pagination metadata skip `fillScreen` and `fillRect` redraws via FNV-1a state caching.
*   **`test_drawQRCode_CacheInvalidation`**: Verifies cache invalidates on in-place bitmap mutation (same pointer), `pageIndex` change, `pageCount` change, and `MESSAGE <-> QR_CODE` mode switches.
*   **`test_drawQRCode_MultiPageFooterAndHeightAdjustment`**: Verifies `pageCount > 1` reserves `QR_PAGE_FOOTER_HEIGHT_PX` (dropping V10 from scale `4` to `3`) and renders centered `"1 / 2"` in `ST77XX_BLACK` with `&FreeSans9pt7b` at `LCD_HEIGHT - 4`.
*   **`test_drawQRCode_InvalidInputsAreNoOps`**: Verifies `nullptr` bitmap, zero/negative `modules`, zero `pageCount`, and oversized unscalable `modules` (`230`) are safe no-ops that leave display output and existing cache untouched.

### 6.7 Example Test Cases: `ControlPad`
*   **`test_bus_stability_check`**: Verifies that the 3-bit bus enforces a 50ms stability window before emitting a new action, preventing noisy transitions from causing false button presses.
*   **`test_ghost_undo`**: Verifies that the simultaneous bus state for Bank + Clear (101 binary, 5 decimal) correctly maps to the secret `UNDO` action.
*   **`test_input_priority`**: Verifies that the independent SELECT button takes precedence over the 3-bit bus and encoder rotations in the same frame.
*   **`test_no_auto_repeat`**: Verifies that holding down a bus combination emits the corresponding action exactly once, requiring a return to 0 (NONE) to trigger again.
*   **`test_clear_short_press_fires_on_release`**: Verifies that holding `CLEAR` for `< 2000ms` emits `NONE` while held (and suppresses encoder rotation) and emits `ButtonAction::CLEAR` once when released back to `NONE`.
*   **`test_clear_long_hold_fires_main_menu`**: Verifies that holding `CLEAR` for `>= 2000ms` emits `ButtonAction::MAIN_MENU` immediately at the threshold (once only) and suppresses `ButtonAction::CLEAR` on subsequent release.
*   **`test_clear_undo_chord_cancels_spurious_clear`**: Verifies that transitioning `CLEAR -> UNDO` cancels the pending short `CLEAR`, and transitioning `UNDO -> CLEAR -> NONE` (lifting `BANK` slightly before `CLEAR`) does not emit a stray `CLEAR`.

### 6.8 Example Test Cases: `LedProgressGrid`
*   **`test_LedProgressGrid_Update_Basic`**: Verifies that 50% progress (5,000 / 10,000) fills exactly 5 of 10 columns across single-player rows (2–5) in serpentine order.
*   **`test_LedProgressGrid_SetTargetScore`**: Verifies that lowering the target score invalidates cached state and expands 1,000 points from 1 column to all 10 columns.
*   **`test_LedProgressGrid_MaxScore_Exact`**: Verifies that `_maxScore` scales exactly to the highest score (if above target) rather than jumping by fixed increments.
*   **`test_LedProgressGrid_MaxScore_IncludesAtRisk`**: Verifies that the dynamic grid maximum correctly incorporates the current player's at-risk points.
*   **`test_LedProgressGrid_MaxScore_Shrinking`**: Verifies that the grid bounds can shrink back to the target score if a leading player farkles or a turn ends without banking.
*   **`test_LedProgressGrid_SerpentinePixelIndex`**: Verifies the 8×10 grid dimensions (`GRID_ROWS = 8`, `GRID_COLS = 10`, `GRID_NUM_PIXELS = 80`) and serpentine pixel index mapping on even (Right-to-Left) and odd (Left-to-Right) rows matching `LedGrid_StatusStrip.kicad_sch` (`(0,9) -> 0`, `(0,0) -> 9`, `(1,0) -> 10`, `(1,9) -> 19`, `(7,9) -> 79`).
*   **`test_LedProgressGrid_TenColumnProgressFill`**: Verifies 10-column progress fill and 4th-degree polynomial partial-pixel brightness math at 500, 1,000, 1,500, and 10,000 points across all 80 addressable pixels (including Row 7 Col 9 = index 79).
*   **`test_LedProgressGrid_BrightnessScale_AndPreview`**: Verifies `setBrightnessScale()` scales pixel brightness proportionally (clamped `>= 1` for positive scales, `0` for `<= 0.0f`, `1.0f` for `> 1.0f`), short-circuits unchanged scales, scales `displayPlayersPregame()`, and `displayBrightnessPreview()` fills all 80 pixels across 8 distinct saturated row hues and re-renders after `clear()`.
*   **`test_LedProgressGrid_ColorWheelCoarse`**: Verifies `displayColorWheelCoarse(baseHue, cursorIndex)` anchors pixel `(0,0)` at an arbitrary non-aligned `baseHue` (`12345`), illuminates all 32 perimeter pixels in clockwise order at `(baseHue + idx * 2048) % 65536` with dimmed palette brightness (including bottom-right corner and bottom edge), blinks the cursor pixel on the 500ms timer, lights the 6×8 inner swatch solid in the selected hue at scaled brightness, caches state to skip redundant NeoPixel updates, and invalidates cache on cursor or `baseHue`-only changes.
*   **`test_LedProgressGrid_ColorWheelFine`**: Verifies `displayColorWheelFine()` illuminates only the 16-LED top-half open arch (`(3,0)..(0,0)..(0,9)..(3,9)`), keeps the bottom perimeter completely OFF, blinks the cursor pixel, lights the 6×8 inner swatch in the fine-tuned hue, respects `_brightnessScale`, caches state, and invalidates cache on `centerHue`-only and `cursorIndex`-only changes.
*   **`test_LedProgressGrid_ColorWheelEdgeCases`**: Verifies lower and upper fine hue wraparound (`centerHue = 0` -> `63488`, `centerHue = 65000` -> `1256`), out-of-bounds `cursorIndex` clamping (`< 0`, `>= 32` / `>= 16`) for both coarse and fine modes, and bidirectional `Coarse <-> Fine` mode switches with the same `cursorIndex` clearing and re-illuminating all 16 bottom perimeter pixels.
*   **`test_LedProgressGrid_MixedColorBrightnessCompensation`**: Verifies pure primaries (Red, Green, Blue; $t = 0$) and upper wraparound (`65535`) receive `1.00×` brightness, 50/50 mixed corners (Yellow, Cyan, Magenta; $t = 1$) receive `1 / (1 + HUE_MIXED_BRIGHTNESS_FACTOR)` (`0.67×` at `k = 0.5f`), ascending and descending sextant midpoints (Orange, Chartreuse; $t = 0.5$) scale smoothly, and solid bars, remainder pixels, blinking at-risk extensions, `displayPlayersPregame()` (existing and pending players), and tiny-scale `>= 1` clamping all apply the compensation alongside `_brightnessScale`.
*   **`test_LedProgressGrid_RemoveLastPlayer`**: Verifies `removeLastPlayer()` returns `false` when empty, decrements `_playerCount` and clears `isMaxPlayersReached()`, invalidates cached state, and recomputes pre-game row layouts cleanly (e.g., 2 players → 1 player).

### 6.9 Example Test Cases: `FarkleWarningLights`
*   **`test_Update_SetsCorrectColorsAndBrightness`**: Verifies that the component correctly sets NeoPixel colors and brightness based on player status (Active/Idle) and farkle count (0: White/Off, 1: Yellow, 2+: Red).
*   **`test_FarkleWarningLights_BrightnessScale`**: Verifies `setBrightnessScale()` scales standard (`128`) and alternate/pain (`255`) NeoPixel brightness, clamps `0.0f`/negative/`> 1.0f` scales, short-circuits unchanged scales, and confirms `alternate()` invalidates `_lastState.isDirty`.

### 6.10 Example Test Cases: `SoundPlayer`
*   **`test_begin_initializes_serial_and_volume`**: Verifies that the component configures UART and sets default volume, triggering the startup boot chime (index 100).
*   **`test_begin_disables_ack_to_prevent_deadlock`**: Verifies that `begin()` initializes `DFRobotDFPlayerMini` with `isACK = false` (while keeping `doReset = true`), preventing the `sendStack()` infinite loop on missed ACKs (Issue #179).
*   **`test_setVolume_clamps_and_updates_dfplayer`**: Verifies `setVolume()` clamps values to `0–30` and forwards them to `_dfPlayer.volume()`, and `begin(initialVolume)` applies custom boot volume strictly before `SFX_STARTUP`.
*   **`test_play_maps_enum_directly_to_file`**: Verifies that playing a game sound maps directly to the corresponding file on the SD card (no offsets).
*   **`test_play_system_sound_maps_directly`**: Verifies that playing a system sound (index 100+) maps directly to the corresponding file on the SD card.
*   **`test_stop_stops_active_sustaining_effect`**: Verifies that stop logic appropriately halts the currently playing sustaining track.
*   **`test_stop_ignores_one_shots`**: Verifies that stop logic does not interfere with one-shot sound effects (like score clicks).

### 6.11 Example Test Cases: `MemoryCard`
*   **`test_MemoryCard_LoadSettings_MissingCreatesDefaults`**: Verifies failed `SD.begin()` skips SD writes and returns defaults, while missing `/sys/settings.jsn` on an available SD falls back to defaults (`volume=7`, `brightness=11`, `animSpeed=NORMAL`) and auto-creates the file.
*   **`test_MemoryCard_SaveAndLoadSettings_RoundTrip`**: Verifies saved settings persist cleanly via `/sys/settings.tmp` safe replace and reload accurately from `/sys/settings.jsn`.
*   **`test_MemoryCard_LoadSettings_CorruptOrOutOfRange`**: Verifies malformed and non-object JSON fall back to and rewrite valid defaults on disk; partial, wrong-typed, and float keys retain defaults; and out-of-range integer fields clamp safely to `1–11` / `0–2`.
*   **`test_MemoryCard_ReplayGameJournal`**: Verifies that 64-bit `TurnRecord::pack()` records are replayed accurately from 8-byte `journal.bin` entries.
*   **`test_MemoryCard_ReplayGameJournal_RestoresLastRound`**: Verifies that a game resumed after a power cut in the last round is still in the last round (using 64-bit `TurnRecord::pack()` records), so the first player to reach the target gets no extra turn (decision `be2851d53574`), and that an ordinary round is not resumed as the last one.
*   **`test_MemoryCard_FinalizeGame_UnifiedFormat`**: Verifies `finalizeGame()` copies an exact `TURN_RECORD_SIZE` (8-byte) `uint64_t` record into `/archive/00000042/journal.bin` identically.
*   **`test_MemoryCard_LostAtRisk_FinalizeRoundTrip`**: Verifies `lostAtRisk` (bits `32–47`, including `0`, mid-value `1450`, and max `0xFFFF`) persists through `appendTurnRecord()` and `finalizeGame()`, exact 8-byte record sizing (`3 * 8 = 24` bytes), and reserved bits `28–31` and `48–63` strictly `0`.
*   **`test_MemoryCard_UndoLastTurn_SingleAndMultiPlayer`**: Verifies 8-byte `undoLastTurn()` on an empty journal (fails safely), single-turn undo (`8 → 0` bytes, restores `0`), and multi-turn multi-player undo (`24 → 16 → 8` bytes, restores prior score and farkle count or `0` on the first turn).
*   **`test_MemoryCard_SanitizeTornWrite_TruncatesToCompleteRecords`**: Verifies a `2 * 8 + 5 = 21`-byte journal truncates to `16` bytes on boot recovery (`hasActiveGame()`), leaves no `journal.tmp`, replays both intact records, and handles a subsequent torn tail inside `undoLastTurn()` (`21 → 8` bytes).
*   **`test_MemoryCard_SanitizeTornWrite_ShorterThanOneRecord`**: Verifies `< 8` bytes (`5` torn bytes) truncates cleanly to `0` bytes with no `journal.tmp`, replays as a fresh game, and returns `success == false` from `undoLastTurn()`.
*   **`test_MemoryCard_UnreservePlayer`**: Verifies `unreservePlayer(name)` restores a `SELECTED` player back to `AVAILABLE` so they reappear during navigation without incrementing their frequency on `finalizeSelection()`, and safely ignores unknown or non-selected names.

### 6.12 Example Test Cases: `GameReportEncoder`
Location: `src/farkle/test/test_component_game_report_encoder/test_game_report_encoder.cpp`
*   **`test_GameReportEncoder_Crc8Smbus_StandardAndEmpty`**: Verifies CRC-8/SMBUS standard check vector (`"123456789" -> 0xF4`), empty, and null inputs.
*   **`test_GameReportEncoder_Crc16Ccitt_StandardAndEmpty`**: Verifies CRC-16/CCITT-FALSE standard check vector (`"123456789" -> 0x29B1`), empty, and null inputs.
*   **`test_GameReportEncoder_EncodeBase32_Rfc4648Vectors`**: Verifies unpadded RFC 4648 uppercase Base32 vectors (`""` through `"foobar"`) and undersized output buffer rejection.
*   **`test_GameReportEncoder_HeaderLayout_BigEndianAndUtf8Names`**: Verifies byte-level `v1` header layout (version, flags, target clamping `[1, 255]`, big-endian `firstPlayerHue`, UTF-8 byte-length names, big-endian `turnCount`, and CRC-8 trailer).
*   **`test_GameReportEncoder_AllSixPrefixClassesAndBoundaries`**: Verifies all 6 MSB-first prefix classes (`00`, `010`, `011`, `10`, `110`, `111`) at min/max unit boundaries (`u = 0, 1, 31, 32, 159, 160, 1055, 4255`) and final partial-byte zero padding (108 bits → 14 bytes, 4 trailing zero bits).
*   **`test_GameReportEncoder_ByteAlignedTurnStream_NoExtraPaddingByte`**: Verifies 4 Instant Farkles (8 bits exact) emit 1 byte with no extra trailing `0x00`.
*   **`test_GameReportEncoder_ExtremeLostAtRisk_ClampedSafely`**: Verifies `lostAtRisk = 65535` clamps cleanly to Mega Bust `u = 1055`.
*   **`test_GameReportEncoder_RejectsInvalidInputs`**: Verifies invalid inputs are rejected (`playerCount` 0/9, empty name, out-of-range `playerIndex`, and sub-50 banked delta).
*   **`test_GameReportEncoder_EndToEndWireVector_HexAndBase32`**: Verifies exact hex (`01010A02A41005416C69636503426F620006988D8030200070`), CRC-16 (`0xC794`), and suffix (`G1:AEAQUAVECACUC3DJMNSQGQTPMIAANGENQAYCAADQ`) for cross-language parity with `web/shared/`.
*   **`test_GameReportEncoder_GenerateQRMatrix_SinglePageAndFinderPatterns`**: Verifies single-page mixed-mode ECC-L QR generation (`<= QR_MAX_VERSION`), invalid state before generation, and all three `7×7` finder patterns via the packed LSB-first bitmap contract.
*   **`test_GameReportEncoder_MultiPagePagination_AndFormatSuffix`**: Verifies a large 8-player game splits into `>= 2` pages, generates valid page `0` and last-page matrices, clears the matrix on out-of-range page index, and formats `P1:<TAG4>-<PAGE>-<TOTAL>:<BASE32_CHUNK>`.
*   **`test_GameReportEncoder_EncodeArchivedGame_MatchesBufferEncode`**: Verifies SD round-trip streaming `/archive/00000042/meta.jsn` + 8-byte `journal.bin` produces byte-identical payload, CRC-16, and `pageCount` to `encodeFromBuffers()`, and that missing archives fail cleanly.


## 7. 3-Bit Bus Input & Parallel Architecture (v2.1)

With the move from the analog ladder to the 3-Bit Digital Bus, testing must ensure that digital bus values, the select button, and encoder rotations are resolved correctly.

### 7.1 Priority Matrix Testing
Mocks must simulate simultaneous inputs to verify the following priority rules:
1.  **Select Button Dominance**: If `SELECT` is pressed, any simultaneous bus activity (e.g., `PLUS_50`, `BANK`) or `Rotation` (Encoder) signals must be suppressed or ignored in the `GameInput` result for that frame.
2.  **Exclusive Discrete Action**: The `read()` method must return only ONE `ButtonAction` per frame.

### 7.2 Temporal Stability (3-Bit Bus)
To prevent phantom inputs when pressing multiple buttons on the bus (like the Ghost Undo), the bus requires temporal validation:
*   **Stability Window**: The combined 3-bit value must remain stable for **exactly 50ms** before a `ButtonAction` is emitted.
*   **Noise Rejection**: Mocks must verify that a 40ms transient bus state is ignored.

### 7.3 Encoder & Buffer Validation
*   **Atomic Consumption**: Verify that `read()` returns the *full* `rotationDelta` accumulated since the last call and resets the internal atomic buffer to zero.
*   **Directionality**: Ensure `rotationDelta` correctly reflects positive (clockwise) and negative (counter-clockwise) ticks.

### 7.4 No-Repeat & Undefined States
*   **Single Trigger**: Holding a bus button (e.g., `PLUS_50`) must result in exactly one action. A return to the "Neutral" bus state (0) is required before another action can be triggered.
*   **Undefined States**: Ensure that any unmapped decimal bus values default gracefully to `ButtonAction::NONE`.

## 8. Setup and Pregame Flow Principles
To ensure tests are concise, robust, and fast, the following setup principles must be adhered to:
1.  **Direct State Setup:** For all small and intermediate (medium) game logic tests, do NOT simulate the pregame flow (Target Score Selection, Player Selection). Use the provided `setupGameWithPlayers` helper, which directly constructs the game state internally, forces a jump to `WaitingPhase`, and bypasses the lengthy initial user interface sequences.
2.  **Full Lifecycle Simulation:** For large end-to-end tests (or tests specifically designed to verify the pregame phase input logic), use the `simulatePregameFlow` helper to walk through the actual button inputs and rotation commands required to set up and start a game.
