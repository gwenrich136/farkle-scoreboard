> **Scope:** Details the game phases that make up the core gameplay loop.
> **Status:** **LIVE DOCUMENT**

# In-Game Phases

## 1. Overview
In-game phases manage the active gameplay where players take turns, roll dice, and bank points.

## 2. General Purpose
This category handles user input for scoring, provides feedback through animations, and manages turn transitions.

## 3. Phase Relationships
- `WaitingPhase` is the main hub.
- `WaitingPhase` -> `BankingPhase` (on Bank button)
- `WaitingPhase` -> `FarklingPhase` (on Farkle button)
- `WaitingPhase` -> `PenaltyFarklingPhase` (on 3rd consecutive Farkle)
- All animation phases (`BankingPhase`, `FarklingPhase`, `PenaltyFarklingPhase`) return to `EndOfTurnPhase` after animation completion.
- `EndOfTurnPhase` returns to `WaitingPhase` after a button press or after 3 seconds of inactivity.
- `WaitingPhase` transitions to `PostGamePhase_V1` when a player reaches the target score and the final round completes.
- `PostGamePhase_V1` is the terminal state. On its first `update()`, it calls `MemoryCard::finalizeGame()` to archive the game. Once finalized, holding `CLEAR` (2s) returns to `StartupPhase` via `Game::returnToMainMenu()`.
- **Main Menu Escape (`MAIN_MENU` / Hold `CLEAR` 2s):**
  - **Allowed:** `WaitingPhase` (active game stays preserved in `/partial/[ID]/` for `"Resume Game"`, discarding only unbanked `atRiskScore`) and finalized `PostGamePhase_V1`.
  - **Blocked (Animation & Transition Lock):** `BankingPhase`, `FarklingPhase`, `PenaltyFarklingPhase`, and `EndOfTurnPhase` override `canReturnToMainMenu()` to return `false`.

## 4. Technical Details

### WaitingPhase
*   **Why:** Implements the main interactive phase and serves as the entry point for a player's turn.
*   **Defined in:** `src/farkle/include/phases/WaitingPhase.h` & `src/farkle/src/phases/WaitingPhase.cpp`
*   **Implementation Details:** The `update()` method contains all logic for this phase:
    *   **Check for Game End:** At the start of the `update` method, it checks if `state.finalRoundTriggered` is true. If it is, and the current player's score is `>= state.targetScore`, it immediately `return game.getPhase<PostGamePhase_V1>();`.
    *   **Handle Score Input:** A `switch(input.action)` block handles `PLUS_50`, `PLUS_100`, and `PLUS_500` by modifying `state.atRiskScore`.
    *   **Handle Navigation (Competitor Preview):** Uses `input.rotationDelta` (Encoder) to cycle through other players' scores on the `COMPETITION_SCORE` display.
    *   **Handle Transitions:** If `BANK` is pressed, `return game.getPhase<BankingPhase>();`. If `FARKLE` is pressed, it checks the current player's `farkle_count`. If the count is 2 or more, it `return game.getPhase<PenaltyFarklingPhase>();`. Otherwise, it `return game.getPhase<FarklingPhase>();`.
    *   **Handle Undo:** If `UNDO` is pressed (mapped to `BANK + CLEAR` combo), it calls `game.getMemoryCard().undoLastTurn()`. On success:
        1. Steps `currentPlayerIndex` back one with wrap-around (e.g., 0 → last player).
        2. Restores the previous player's `score` and `farkle_count` from the `UndoResult`.
        3. Clears `state.atRiskScore` to 0.
        4. Recomputes `state.finalRoundTriggered` from the remaining players' scores (`true` if any player's score is still `>= state.targetScore`, `false` otherwise), ensuring that undoing the turn that triggered the final round clears the blinking competition-score indicator (and allows `SFX_FINAL_ROUND_BELL` to fire again when the target is re-reached), while undoing a later turn within the final round keeps it active.
        5. Calls `_recomputeLeaderboard(state)` to re-rank players and set the correct default competitor (e.g., if the undo lands on the leader, rank 1 is shown rather than the leader seeing their own score).
        On failure (empty journal), state is left unchanged.
*   **Private Helpers:**
    *   **`_recomputeLeaderboard(state)`**: Sorts `state.rankedPlayerIndices` by score (with turn-distance tie-breaking) and sets `state.currentCompetitorRank`. Defaults competitor to rank 0, but bumps to rank 1 if rank 0 is the current player. Called by both `onEnter()` and the `UNDO` handler to guarantee consistent competitor display behavior on any turn change.

### BankingPhase
*   **Why:** Implements the banking animation and the end-of-turn logic that follows.
*   **Defined in:** `src/farkle/include/phases/BankingPhase.h` & `src/farkle/src/phases/BankingPhase.cpp`
*   **Implementation Details:**
    0.  **Reset Farkle Count & Lost At-Risk:** The `onEnter()` method resets the current player's `farkle_count` to 0 and defensively resets `state.lostAtRiskThisTurn = 0` so no stale value can leak onto a banked turn.
    1.  **Sound Effects:** Plays `SFX_BANKING` when entering the phase, and stops it when transitioning to `EndOfTurnPhase`.
    1.  **Animate Score Transfer:** While `state.atRiskScore > 0`, run the time-based animation logic using `deltaTime` and `SCORE_ANIMATION_SPEED * state.settings.getAnimationSpeedMultiplier()` (`0.5×` Slow, `1.0×` Normal, `1.5×` Fast) to incrementally move points from `state.atRiskScore` to the current player's banked score. Ignore all input during this stage (including `MAIN_MENU` via `canReturnToMainMenu() == false`).
    2.  **Transition:** Once `state.atRiskScore == 0`, the animation is complete and returns `game.getPhase<EndOfTurnPhase>()`.

### FarklingPhase
*   **Why:** Implements the farkle animation and the end-of-turn logic.
*   **Defined in:** `src/farkle/include/phases/FarklingPhase.h` & `src/farkle/src/phases/FarklingPhase.cpp`
*   **Implementation Details:**
    1.  **Capture Lost At-Risk & Increment Count:** The `onEnter()` method captures `state.lostAtRiskThisTurn = (state.atRiskScore > 0) ? state.atRiskScore : 0;` before the drain animation reduces `state.atRiskScore` to `0`. It then checks if `player.score > 0`. If true, it increments the `farkle_count`. If false (score is 0), the count is **not** incremented ("No Harm, No Foul").
    2.  **Animate Score Loss:** The `update()` method runs a time-based animation using `FARKLE_DRAIN_SPEED * state.settings.getAnimationSpeedMultiplier()` to drain `state.atRiskScore` to 0. It ignores all input during the animation (including `MAIN_MENU` via `canReturnToMainMenu() == false`).
    3.  **Transition:** Once `state.atRiskScore == 0`, the animation is complete and returns `game.getPhase<EndOfTurnPhase>()`.

### PenaltyFarklingPhase
*   **Why:** Implements the catastrophic farkle penalty for a player's third consecutive farkle.
*   **Defined in:** `src/farkle/include/phases/PenaltyFarklingPhase.h` & `src/farkle/src/phases/PenaltyFarklingPhase.cpp`
*   **Implementation Details:**
    1.  **Initialize & Reset:** The `onEnter()` method:
        *   Captures `state.lostAtRiskThisTurn = (state.atRiskScore > 0) ? state.atRiskScore : 0;` **strictly before** `state.atRiskScore` is overwritten with the negative penalty.
        *   Calculates penalty: `min(1000, player.score)`.
        *   Sets `atRiskScore` to negative penalty (e.g., -1000).
        *   Resets the player's `farkle_count` to 0 immediately.
        *   Initializes a phase-local timer/state for the animation sequence.
    2.  **3-Stage Animation (`update()`):** Ignores all input (including `MAIN_MENU` via `canReturnToMainMenu() == false`).
        *   **Stage 1: The Pain (0s - 5s):** No score changes. `atRisk` display is set to blink/flash. Warning lights alternate. *(Fixed 5-second `PAIN_DURATION` — intentionally not scaled by `animSpeed` so the penalty siren and dramatic pause stay intact.)*
        *   **Stage 2: The Drain:** `atRisk` display stops blinking. Values animate at `PENALTY_DRAIN_SPEED * state.settings.getAnimationSpeedMultiplier()`: `atRisk` goes up to 0, Banked score goes down. Warning lights continue alternating.
        *   **Stage 3: The Wait:** Animation complete. Warning lights turn OFF. Transitions to `EndOfTurnPhase`.

### EndOfTurnPhase
*   **Why:** Implements a single unified state to wait for turn dismissal across all in-game scoring outcomes.
*   **Defined in:** `src/farkle/include/phases/EndOfTurnPhase.h` & `src/farkle/src/phases/EndOfTurnPhase.cpp`
*   **Implementation Details:**
    1.  **Wait for Dismissal:** The `update()` method waits for any button press (`input.action != NONE`), encoder rotation (`input.rotationDelta != 0`), or for a 3-second timeout (`m_elapsedTime >= END_OF_TURN_TIMEOUT_MS`, `3000` ms).
    2.  **Finalize Turn:** Once a button is pressed, the encoder is rotated, or the 3-second timeout occurs:
        a. Check if `!state.finalRoundTriggered` and if the current player's score is now `>= state.targetScore`. If so, set `state.finalRoundTriggered = true;`.
        b. Clamp `state.lostAtRiskThisTurn` to `[0, TURN_RECORD_LOST_RISK_MAX]` (`0–65,535`), pack the turn data (Score, Player Index, Farkle Count, Final Round flag, Penalty flag, and Lost At-Risk) into a 64-bit `TurnRecord` (`uint64_t`), and call `MemoryCard::appendTurnRecord(uint64_t)` to save the 8-byte turn record to the SD card's journal file (`journal.bin`).
        c. Clear `state.penaltyAppliedThisTurn = false` and `state.lostAtRiskThisTurn = 0` (both transient flags are also reset in `GameState::reset()`), and call `this->endTurn(state)` to advance `currentPlayerIndex`.
        d. `return game.getPhase<WaitingPhase>();`.
    3.  **Main Menu Guard:** Overrides `canReturnToMainMenu()` to return `false`, ensuring completed turns are always journaled through the normal dismissal path before the user exits to the main menu.

*   **Refactoring Note:** To support the unique display requirements (flashing score, alternating lights, and conditional at-risk display), `InGamePhase::display()` is refactored into smaller virtual hooks:
    *   `updateWarningLights()`: Collects the `farkle_count` for all players and the `currentPlayerIndex`. It passes this data to the `FarkleWarningLights` component to update the entire 8-LED Status Strip (current player flashing, others dim/solid).
    *   `updateScoreDisplays()`: Decomposed into sub-hooks for the three segments: `updateAtRiskScoreDisplay()`, `updateCurrentPlayerScoreDisplay()`, and `updateCompetitionScoreDisplay()`.

### PostGamePhase_V1
*   **Why:** Implements the terminal game-over state that archives the completed game to the SD card and freezes the display on the winner.
*   **Defined in:** `src/farkle/include/phases/PostGamePhase_V1.h` & `src/farkle/src/phases/PostGamePhase_V1.cpp`
*   **Implementation Details:**
    1.  **On Enter (`onEnter`):** Identifies the winner from `state.rankedPlayerIndices[0]`, captures the winner's name and score for display, and caches all player scores for the final grid render. Resets the `m_finalized` guard flag to `false`.
    2.  **Archiving (first `update()`):** On the first invocation of `update()`, it calls `game.getMemoryCard().finalizeGame(state)` to move the game from `/partial/` to `/archive/` using a copy-mark-delete flow:
        *   Create `/archive/[ID]/` directory.
        *   Copy `journal.bin` from `/partial/[ID]/` to `/archive/[ID]/`.
        *   Rewrite `meta.jsn` into `/archive/[ID]/` with `"completed": true`.
        *   Delete `/partial/[ID]/journal.bin`, `/partial/[ID]/meta.jsn`, and the `/partial/[ID]/` directory.
        *   Delete `/sys/curr_id.txt`.
        *   Reset the internal `_activeGameId` to 0.
    3.  **Freeze & Main Menu Exit:** After finalization, `update()` returns `this` on every subsequent call, ignoring normal inputs. `canReturnToMainMenu()` returns `m_finalized` so the archive step always completes first, after which holding `CLEAR` (2s) returns cleanly to `StartupPhase` via `Game::returnToMainMenu()`.
    4.  **Display:** Shows the winner's name and score message, freezes the LED progress grid at the final scores, and blinks the winning score on the `COMPETITION_SCORE` display.

### Visual Feedback
-   **Unified Color Identity:** The `TextDisplayV2` renders the active player's name and critical turn information in the `Player.color` stored in the `GameState`. This matches the player's row on the `LedProgressGrid`, creating a cohesive visual link between the scoreboard and the high-resolution UI.
-   **Head-to-Head Display:** During all `InGamePhase` subclasses, the `TextDisplayV2` shows a split-screen "Leaderboard" view. The top half displays the current player's name and rank (e.g., "1st", "2nd"), colored in their hue. The bottom half displays the currently selected competitor's name and rank (which defaults to the 1st place player, or the 2nd place player if the current player is in 1st place), wrapped in selection arrows to indicate that the user can scroll through the competition. The user can scroll through the entire leaderboard, including selecting the current player, causing their name to appear on both the top and bottom halves of the screen. Both players' ranks are aligned to the left edge of their respective names.
-   **Turn Indicator (FarkleWarningLights):**
    -   **WaitingPhase:** The current player's LED blinks (White/Yellow/Red) to indicate it is their turn to act.
    -   **Banking/Farkling Phases:** The current player's LED becomes solid (like other players) during animations, reducing visual noise.
    -   **PenaltyFarklingPhase:** Triggers a special alternating animation during the penalty sequence.
-   **LED Progress Grid Animations:**
    -   **WaitingPhase:** Shows the banked score and blinks the potential score (`atRiskScore`).
    -   **BankingPhase:** Shows only the banked score growing smoothly. No blinking score.
    -   **FarklingPhase:** Shows the potential score (banked + `atRiskScore`) shrinking smoothly back to the banked score. No blinking score.
    -   **PenaltyFarklingPhase:** Shows only the banked score shrinking smoothly. No blinking score.

### Score Display Behavior
- **Default (InGamePhase):** If `atRiskScore` is 0, the display is cleared.
- **WaitingPhase:** Overrides `updateAtRiskScoreDisplay` to show 0 even when `atRiskScore` is 0.
- **Rationale:** This provides clear visual feedback of when a turn has truly ended and the next turn is ready to begin.
- **Final Round Feedback:** In all `InGamePhase` subclasses, the `COMPETITION_SCORE` display (showing the leading score) will blink if `state.finalRoundTriggered` is true. This signals to the current player that they are in the "bell lap" and must catch the leader.
- **Toggle Display:** The current player's score display changes based on the state of the physical toggle switch (`CURRENT_PLAYER_TOGGLE_PIN`). When the switch is set to "Pending", the display shows the sum of the player's banked score and the current `atRiskScore`. When set to "Banked", it shows only their banked score. This behavior applies across all in-game phases, meaning animations will appear differently based on the switch state.
