> **Scope:** Defines the complete user experience and gameplay flow, from pre-game setup to post-game replays, from a player's perspective.
> **Status:** **LIVE DOCUMENT** - This file represents the current source of truth. If code changes, this document MUST be updated.

# General Gameplay and User Experience Design for Farkle Scoreboard

This document outlines the desired user experience and general gameplay flow for the Farkle Scoreboard device. It focuses on how the game should behave from the player's perspective, without delving into specific technical implementation details.


---

## 0. Global Navigation
-   **Return to Main Menu (`Hold CLEAR` for 2 seconds):** Pressing and holding `CLEAR` for 2 seconds returns directly to the Startup menu (`Farkle!`) from any interactive screen (Pre-Game, Settings, Waiting turn, and Post-Game).
    -   Any unsaved settings previews (Volume / Brightness) and active sound effects are reverted/stopped, and volatile game state is cleared.
    -   Active games already started remain saved on the SD card (`/partial/[ID]/`) so `"Resume Game"` stays available on the Startup menu (during `WaitingPhase`, only unbanked `atRiskScore` from the current roll is discarded).
    -   **Animation & Turn-Transition Lock:** Holding `CLEAR` is ignored during active score-transfer/drain animations (`BankingPhase`, `FarklingPhase`, `PenaltyFarklingPhase`) and the brief `EndOfTurnPhase` pause (where any tap or 5-second timeout advances to `WaitingPhase`).
-   **Short `CLEAR` (Back / Pop / Clear):** Because `CLEAR` doubles as the 2-second Home hold, short `CLEAR` fires on **button release** (when held for less than 2 seconds).

---

## 1. Pre-Game Experience

The game begins at the Startup menu (`Farkle!`) where players can resume an active game (if one exists), start a new game, or open **Settings**.

### 1.0 Settings Menu (Pre-Game Only)
-   **Access:** Select `"Settings"` from the Startup menu. To keep gameplay controls simple, settings are only accessible before starting or resuming a game (players can hold `CLEAR` for 2 seconds to return to the Startup menu, change settings, and select `"Resume Game"` to keep playing).
-   **Categories:** Scrollable menu with `"Volume"`, `"Brightness"`, `"Anim Speed"`, and `"Back"` (pressing `CLEAR` also returns to the Startup menu).
-   **Adjusting Values:**
    *   **Volume (`1`–`11`, clamped, default `7`):** Plays the banking chime live on each step so players can hear the level.
    *   **Brightness (`1`–`11`, clamped, default `11`):** Scales the 7-segment score displays and NeoPixel LEDs (LCD text display unchanged). Live preview illuminates the `Competition Score` (`10000`) and fills all 8 rows × 10 columns of the LED grid with 8 distinct saturated colors at the selected brightness.
    *   **Animation Speed (`Slow`, `Normal`, `Fast`, clamped, default `Normal`):** Controls how fast score-transfer/drain animations run (`-50%`, `100%`, `+50%`).
-   **Save vs. Cancel:** Pressing `SELECT` saves the setting to the SD card (`/sys/settings.jsn`) and returns to the Settings list; pressing `CLEAR` cancels without saving and reverts any live preview.

### 1.1 Target Score Selection
-   **Initial State:** The scoreboard asks "Target Score?". The default selection is 10,000.
-   **Navigation:** Players rotate the dial (Encoder) to increment or decrement the goal in steps of 1,000. The range is clamped between 1,000 and 20,000.
-   **Visual Feedback:** The `ScoreDisplay` segment for the "Competition Score" updates in real-time to show the currently selected target.
-   **Confirmation & Back:** Pressing `SELECT` (Encoder Push) confirms the target score and transitions to the "Starting Color Selection" screen. Pressing `CLEAR` resets target score to default and returns to the Startup menu (`Farkle!`).

### 1.2 Starting Color Selection
-   **Initial State:** The scoreboard starts on a **full-range random 16-bit hue** each time this screen is entered (including when backing out of Player Selection), anchored at the top-left corner `(0, 0)` of the perimeter wheel, so that pressing `SELECT` twice (or `FARKLE`) quickly preserves the default "fresh random palette" feel across the entire color spectrum.
-   **Stage 1 — Coarse Selection (`"Starting Color"`):**
    -   The **32-LED outer perimeter** of the 8×10 LED grid displays the full `360°` hue wheel (dimmed) rotated to start at the random hue on top-left `(0, 0)`, with the currently selected LED blinking at full scaled brightness.
    -   The **inner 6×8 block** glows solid in the currently selected color so players see a true WYSIWYG swatch.
    -   The LCD displays `"Starting Color"`, the current Hue in degrees (e.g., `28°`), and its Hex RGB code (e.g., `#FF7800`) in the selected color.
    -   Rotating the dial wraps smoothly around all 32 hues. Pressing `SELECT` locks the coarse hue and enters Fine Tune; pressing `FARKLE` skips Fine Tune and jumps straight to Player Selection with the current coarse color; pressing `CLEAR` returns to Target Score Selection.
-   **Stage 2 — Fine Tune (`"Fine Tune Color"`):**
    -   Only the **top half of the perimeter (16 LEDs)** lights up as an open rainbow arch centered on the coarse hue (`±11.25°`), while the bottom perimeter turns OFF to make it crystal clear that the fine-tune range is **clamped** at both ends.
    -   The **inner 6×8 block** continues to preview the fine-tuned color live.
    -   Pressing `SELECT` confirms Player 1's starting color (Players 2–8 automatically derive from it via the Golden Ratio jump) and transitions to Player Selection. Pressing `CLEAR` backs out to Coarse Selection.

### 1.3 Player Selection
-   **Initial State:** The scoreboard displays a "Player Selection" screen, presenting a list of pre-stored player names.
-   **Goal Persistence:** The "Competition Score" segment remains lit with the chosen target score throughout the selection process.
-   **Navigation:** Players rotate the dial (Encoder) to scroll through the available names. While scrolling, the `LedProgressGrid` visually indicates the "pending player" by blinking the rows that player would occupy with their assigned color.
-   **Selecting a Player:** Pressing the `SELECT` (Encoder Push) button on a highlighted name adds that player to the game. The player list refreshes, removing the selected player from the available list, and the system remains in the "Player Selection" state, ready for the next player.
-   **Removing / Backing Out (`CLEAR`):**
    -   If at least one player has been added, pressing `CLEAR` removes the most recently added player (returning them to the available pool and updating the LED grid layout — including backing out from `"ROSTER FULL"`).
    -   If no players have been added, pressing `CLEAR` returns to the Starting Color Selection screen (which rolls a fresh random starting hue).
-   **Player Limit**: Once the maximum number of players is reached (currently 8), the system stops showing a "pending" player and displays `"ROSTER FULL"` (adding more is disabled, while `CLEAR` can still remove the last added player).

### 1.4 Player Creation (Future — Issue #95)
-   **Purpose:** Allows users to input a new player name character by character.
-   **Input Method:** The screen (via `TextDisplay`) shows the name being built. The active character is highlighted and can be changed by rotating the dial (Encoder). Players navigate through the name by pressing `+100` (Left) or `+500` (Right).
-   **Confirmation:** Pressing `BANK` confirms the new name, adds the player to the game, and returns to the "Player Selection" screen.
-   **Back / Delete (`CLEAR`):** Follows the same selection-phase rule: removes the latest entered character if any exist, or returns to the "Player Selection" screen when empty.

### 1.5 Starting the Game
-   **Direct Start:** From the "Player Selection" screen (with at least 1 player added), pressing the `FARKLE` (Red) button immediately starts the game with the currently added players.

---

## 2. In-Game Experience

### 2.1 Player Turn Flow
-   **Turn Start:** The `TextDisplay` clearly indicates whose turn it is (e.g., "PLAYER 1'S TURN").
-   **Dice Rolling:** Players roll physical dice.
-   **Score Input:**
    -   Players use the dedicated buttons on the `ControlPad` to add points to their `at-risk` score. These buttons map to common Farkle score increments:
        -   `+50` button
        -   `+100` button
        -   `+500` button
    -   The `atRisk` score is displayed on a `ScoreDisplay` segment and as a blinking section on the `LedProgressGrid`.
    -   **Toggle View:** A physical latching switch on the device allows the current player to toggle their main score display between "Banked" (showing only their banked score) and "Pending" (showing their banked score + their current atRisk score). This allows players to easily see what their final score would be if they were to bank immediately, and it changes how the display updates during animations.
    -   **Visual Feedback Rule:** If the `atRiskScore` is 0, it is only displayed as "0" on the `ScoreDisplay` during the `WaitingPhase`. In all other phases (such as during animations in the `BankingPhase` or `FarklingPhase`), an `atRiskScore` of 0 is treated as an empty display. This helps visually distinguish between an active turn and the transition between turns.
    -   **Correction:** Pressing `CLEAR` resets the `atRisk` score to 0 for the current roll, allowing the player to re-enter their score.
    -   **Ghost Undo:** To save space and complexity, the scoreboard uses a "Ghost Undo" button. Pressing `BANK` and `CLEAR` simultaneously issues an `UNDO` command. Because both `BANK` and `CLEAR` are inert when the turn score is 0, this mapping works perfectly, allowing for a secret button combination to undo actions without adding a physical button. This action is currently defined but reserved for future implementation.

### 2.2 Score Animations
-   **Banking Animation:**
    -   When a player presses `BANK`, their `atRisk` score slowly drains to zero while their banked score simultaneously increases by the same amount. Both the `ScoreDisplay` segments and the `LedProgressGrid` animate this proportional change, with the `atRisk` portion shrinking and the banked portion growing.
    - The player's consecutive farkle count is also reset to zero at the beginning of this phase, causing the `FarkleWarningLights` to turn off immediately.
    -   **Note on Visuals:** The `LedProgressGrid` uses a logarithmic/exponential brightness curve for the "remainder" pixel. This ensures that the visual progression appears smooth and linear to the human eye, avoiding sudden jumps in brightness during these animations.
    -   Input is locked during this animation.
    -   **Manual Advance:** Once the animation completes (at-risk score is 0), the game persists in its final state, showing the updated score. The game waits until **any button** is pressed on the `ControlPad`, or automatically advances after 3 seconds of inactivity.
    -   **Transition:** Upon button press or timeout, the game advances to the next player's turn and returns to the `WaitingPhase`.
-   **Standard Farkle Animation:**
    -   If a player farkles (but it's not their third consecutive farkle), their `atRisk` score slowly drains to zero.
    -   **No Harm, No Foul Rule:** If the player's Banked Score is 0, their consecutive farkle count does **not** increment. Warning lights do not turn on. You cannot get "strikes" if you have no points to lose.
    -   A witty quip related to farkling is displayed on the `TextDisplay`.
    -   The `FarkleWarningLights` update to reflect the new farkle count (if applicable).
    -   Input is locked during this animation.
    -   **Manual Advance:** Once the animation completes, the game remains in this state (displaying the quip and updated lights) and waits for **any button** press or automatically advances after 3 seconds of inactivity.
    -   **Transition:** Upon button press or timeout, the game advances to the next player's turn and returns to the `WaitingPhase`.

### 2.3 Catastrophic Farkle (Third Consecutive Farkle)
-   **Trigger:** When a player gets their third consecutive farkle in a turn (and has points to lose).
-   **Penalty:** A player who gets a third consecutive farkle loses 1,000 points, or their entire score if it's less than 1,000. The score never goes below 0 (decision `fc5f55ef301b`).
-   **Dramatic Animation Sequence:**
    1.  **"The Pain Sets In" (approx 5 seconds):**
        *   The `TextDisplay` shows a penalty quip.
        *   The `atRisk` score display flashes the negative penalty amount (e.g., "-1000" or "-850").
        *   The `FarkleWarningLights` begin **alternating** (Yellow/Red) to signal the catastrophe.
        *   No points move yet; the user is forced to dwell on their mistake.
    2.  **The Drain:**
        *   The `atRisk` display stops flashing (becomes solid).
        *   The `atRisk` score animates upwards to 0.
        *   Simultaneously, the player's banked score drains downwards.
        *   The `FarkleWarningLights` **continue alternating** throughout this drain.
    3.  **The Aftermath:**
        *   Once the scores settle, the `FarkleWarningLights` turn **OFF**.
        *   The game waits for a button press or automatically advances after 3 seconds of inactivity.
    -   **Reset Logic:** The player's consecutive farkle count is internally reset to 0 immediately upon entering this phase, consistent with other phases. The lights alternate purely due to the phase state.

---

## 3. End-Game Experience

### 3.1 The "Last Round" Trigger
-   **Trigger Condition:** The first time any player's banked score reaches **the Target Score** (exactly on the target counts).
-   **Visual & Audio Cue:**
    -   The `ScoreDisplay` segment showing the Competition Score (leading score) begins to blink continuously.
    -   A "bell sound" plays (future implementation) to signify the final round.
-   **Game Rule:** The game does not end immediately; every *other* player gets one final turn to surpass the highest score. The player who reached the target first does **not** get another turn, even if someone passes them on the last turn (decision `be2851d53574`).
-   **Power Loss:** A game resumed during the last round is still in the last round.

### 3.2 Game End & Winner Celebration
-   **Game End:** The game concludes after all players have had their final turn. The player with the highest score is declared the winner. If scores tie at the top, the one who got there first wins alone (decision `966f67611c6b`).
-   **Celebration Sequence:**
    -   The `TextDisplay` prominently displays "{player_name} WINS!".
    -   The entire `LedProgressGrid` performs a dynamic visual celebration (e.g., flashing in the winner's color, or a "fireworks" animation).
    -   The `ScoreDisplay` segment showing the winning score flashes the winning player's final total.

---

## 4. Post-Game Experience

After the winner celebration, the device enters a continuous post-game loop.

### 4.1 Game Replay & Report Export (QR)
-   **Visual Replay:** The `LedProgressGrid` continuously replays the game's progress, showing how each player's score advanced throughout the session (and dims while a QR code is actively displayed to avoid screen glare).
-   **Game Report Export (Pure Data QR):** Rather than requiring Wi-Fi credentials or Bluetooth pairing, the scoreboard encodes the completed game directly into a compact, self-contained **QR code** displayed on the `240×240` `TextDisplay` (with rotary-encoder pagination if a marathon game spans multiple QR pages). Scanning the QR code with any phone opens the standalone web Game Report (traditional scoresheet, score-over-time graph, per-player stats, awards, and PDF/PNG/link sharing). See [`GAME_REPORT_AND_UPLOAD.md`](GAME_REPORT_AND_UPLOAD.md) for the complete wire format, pagination protocol, and web app specification.

### 4.2 Post-Game Menu (Planned Redesign — Issue #191)
-   **Note:** `PostGamePhase_V1` is a temporary frozen post-game screen. The full Post-Game experience (covering rankings, `LedProgressGrid` replay, Report QR export, and revisiting completed games from the archive) will be designed and built as a dedicated follow-up.
-   **`LedProgressGrid` Behavior:** The `LedProgressGrid` continues its game replay animation independently while the user interacts with the `TextDisplay` menu.

### 4.3 Reset Game
-   **Confirmation:** Selecting "Play Again" or triggering a reset (e.g., via `CLEAR` from a specific context) leads to a "Reset Game?" confirmation screen.
-   **Action:** Confirming the reset returns the device to the initial "Target Score Selection" state.
