> **Scope:** Defines the API and behavior of all custom hardware component libraries, such as `ControlPad`, `ScoreDisplay`, and `LedProgressGrid`.
> **Status:** **LIVE DOCUMENT** - This file represents the current source of truth. If code changes, this document MUST be updated.

# Component Library Designs for Farkle Scoreboard

This document outlines the design and intended functionality of the custom component libraries developed for the Farkle Scoreboard project. Each section details the purpose, API, and key behaviors of a specific component, reflecting the discussions and decisions made during the design phase.

---

## 1. ControlPad

### Purpose
The `ControlPad` component acts as a unified input manager, abstracting away the complex hardware interactions of the rotary encoder, the physical switches, and the 3-bit binary input bus into a single `GameInput` structure. It handles debouncing, bus stability, and prioritizing simultaneous inputs according to a digital dominance rule.

### API Design
-   **`ControlPad()`**: Constructor.
-   **`GameInput read()`**: Scans all inputs (Select Button, 3-Bit Bus, and Encoder buffer). Returns a `GameInput` struct containing the current discrete `ButtonAction` (`NONE`, `BANK`, `FARKLE`, `SELECT`, `CLEAR`, `PLUS_50`, `PLUS_100`, `PLUS_500`, `UNDO`, `MAIN_MENU`), any `rotationDelta` from the encoder, and the `scoreDisplayMode`.
    -   **Digital Priority**: The independent SELECT button is checked first.
    -   **Single Action per Press**: Discrete buttons return their action only once per distinct press/release cycle (no auto-repeat).
-   **`bool isToggled()`**: Returns the current state of the latching switch (A3), used for system-wide mode toggles (e.g., "Total Score" view).

### Key Logic & Behavior
-   **3-Bit Digital Bus**:
    -   All primary game buttons (BANK, FARKLE, CLEAR, +50, +100, +500, and UNDO) are wired onto a 3-bit binary bus (using pins D5, D6, and A2 as digital inputs).
    -   The pins use `INPUT_PULLUP` (active-low). A pressed button pulls the pin to GND.
    -   The software reads these, inverts them (so pressed = 1), and calculates a 3-bit integer (0-7).
    -   A **50ms stability window** debounces the complete 3-bit value before an action is emitted.
    -   **Ghost Undo**: Pressing Bank (100) and Clear (001) simultaneously produces the bus value 101 (5), which maps to the secret `UNDO` action.
-   **Dual-Function `CLEAR` (Release-Edge Short Press + 2s Hold `MAIN_MENU`)**:
    -   All non-`CLEAR` buttons fire immediately on the leading edge once debounced.
    -   `CLEAR` (`001`) is tracked as a special case using `CLEAR_HOLD_DURATION_MS` (`2000` ms):
        -   While `CLEAR` is held below 2000ms (starting from idle `NONE`), `read()` emits `NONE` (suppressing encoder rotation while held).
        -   If `CLEAR` is released back to `NONE` before 2000ms, `read()` emits `ButtonAction::CLEAR` on the release edge.
        -   If `CLEAR` stays held for `>= 2000ms`, `read()` immediately emits `ButtonAction::MAIN_MENU` once (while still held) and ignores the subsequent release.
        -   **Chord Safety (`UNDO`):** If the debounced bus transitions directly from `CLEAR` to another active action (e.g., `BANK + CLEAR` = `UNDO`) before release, the pending `CLEAR` press is cancelled without firing `CLEAR`. Likewise, transitioning directly from another active action into `CLEAR` (e.g., releasing `BANK` slightly before `CLEAR` after `UNDO`) does not arm a spurious `CLEAR` press until the bus returns to `NONE`.
-   **Encoder Rotation (D2, D3)**:
    -   Uses **Interrupts (ISR)** to ensure no pulses are missed during display updates.
    -   Maintains an **Atomic Rotation Buffer** that tracks net displacement (ticks).
    -   The `read()` method consumes this buffer, populating `GameInput.rotationDelta` and resetting the buffer to zero.
-   **Select Button Independence**: The rotary encoder's built-in push button (`SELECT`) is wired to an independent digital pin (D4). This allows for reliable "Press-and-Turn" interactions without signal conflict.
-   **Input Data Structures**: The `GameInput` struct and `ButtonAction` enum are defined in `src/farkle/include/Input.h`.

---

## 2. FarkleWarningLights

### Purpose
The `FarkleWarningLights` component provides a system-wide visual map of every player's "farkle" status using an 8-LED NeoPixel strip. It serves both as a "turn pointer" and a danger indicator.

### API Design
-   **`FarkleWarningLights(int pin)`**: Constructor. Initializes the component for an 8-LED strip (NeoPixel) on the specified digital pin.
-   **`void update(const int* farkleCounts, int playerCount, int blinkingPlayerIndex, bool isBlinking)`**: Updates the entire strip.
    -   `farkleCounts`: An array of the current farkle count for every player in the game.
    -   `playerCount`: Total number of active players.
    -   `blinkingPlayerIndex`: The index of the player who should receive the blinking "turn indicator" treatment. Pass `-1` if no player should blink (e.g., during banking or farkling animations).
    -   `isBlinking`: A flag (synced with the 500ms global timer) that toggles the blinking player's LED.
-   **`void alternate(int currentPlayerIndex, int playerCount)`**: Triggers the alternating Yellow/Red "Pain" animation for the specified player (used during `PenaltyFarklingPhase`).
-   **`void setBrightnessScale(float scale)`**: Sets a brightness multiplier (`0.0f <= scale <= 1.0f`, default `1.0f`; `0.0f` turns LEDs off, positive outputs are clamped to `>= 1`) using the shared `src/farkle/include/BrightnessScale.h` helper, applied to active/idle brightness (`128`) and penalty pain brightness (`255`). Short-circuits if the clamped scale is unchanged; otherwise invalidates the state cache so the next update refreshes hardware.

### Key Logic & Behavior
-   **Visual Hierarchy**:
    -   **Blinking Player (Active/Flashing)**: If `blinkingPlayerIndex` is valid, that player's LED flashes at **50% Brightness** (128).
    -   **Other Players (Idle/Solid)**: LEDs for other players are **Solid** and at **50% Brightness** (128).
    -   **Pain Animation (Alternate)**: When `alternate()` is called (e.g., during `PenaltyFarklingPhase`), the LEDs operate at **Full Brightness** (255) to maximize the "alarm" effect.
    -   **Global Brightness**: Generally, active LEDs use 50% brightness (128) to avoid being overpowering, with the exception of the "Pain" animation.
-   **Color Logic**:
    -   **0 Farkles**: **White** (Blinking player only; Idle/Solid players are **OFF**).
    -   **1 Farkle**: **Yellow** (Warning).
    -   **2+ Farkles**: **Red** (Danger).
-   **Hardware Optimization**: The component tracks the previous state and only calls `showNeoPixels(_pixels)` when a value, current player, or blink state has changed.
-   **RA4M1 NeoPixel Timing (`src/farkle/include/NeoPixelShow.h`)**: On Arduino Uno R4 WiFi (`ARDUINO_ARCH_RENESAS_UNO`), frames are transmitted via the shared `showNeoPixels()` helper instead of `Adafruit_NeoPixel::show()`. `Adafruit_NeoPixel`'s Renesas loop emits a ~417–458 ns `T0H` pulse that exceeds the `XL-5050RGBC-2812B` upper spec (410 ns), corrupting Bit 0 (`G7`) on the first LED of each chain (Issue #178). `showNeoPixels()` drives `POSR`/`PORR` with centered timings (~300 ns `T0H`, ~750 ns `T1H`, 1250 ns period) and an explicit 350 µs LOW reset while falling back to `strip.show()` on native unit tests.
-   **Safety**: The strip is automatically cleared during `reset()`.

---

## 3. LedProgressGrid

### Purpose
The `LedProgressGrid` component manages an 8x10 (80-LED) NeoPixel grid (8 player rows × 10 score columns) to display player scores as progress bars, dividing a standard 10,000-point Farkle game into clean 1,000-point increments per column. It is a stateful UI component that handles player configuration, color assignments, custom row layouts, and animated effects like blinking.

### API Design

#### Setup & State Management
-   **`LedProgressGrid(uint8_t pin)`**: Constructor. Initializes the NeoPixel strip for an 8x10 grid (`GRID_ROWS = 8`, `GRID_COLS = 10`, `GRID_NUM_PIXELS = 80`).
-   **`void reset()`**: Resets the component to its initial state, clearing all player configurations and turning off all LEDs, preparing for a new game.
-   **`int addPlayer(uint16_t hue)`**: Dynamically adds a player to the grid configuration.
    -   Assigns the given `hue` to the new player. The `GameState` is responsible for generating and providing this color.
    -   Returns the `playerIndex` (0-indexed) of the newly added player.
-   **`bool removeLastPlayer()`**: Removes the most recently added player from the grid configuration (decrementing `_playerCount` if `> 0`, clearing the slot hue, and setting `_lastState.isDirty = true` so the next pre-game render recomputes row layout). Returns `true` if a player was removed, `false` if already empty.

#### Display Modes

-   **`void displayPlayersPregame(std::optional<uint16_t> pendingPlayerHue)`**: Displays the current player setup in a pre-game or player selection screen.
    -   Illuminates all rows assigned to each existing player with their solid color.
    -   If `pendingPlayerHue` has a value: The rows that will be assigned to the *next* player will blink with the provided prospective hue.

-   **`void update(const std::vector<int>& scores, int currentPlayerIndex, int atRiskScore)`**: The primary method for rendering game scores during active gameplay. This should be called repeatedly in the main game loop.
    -   The `LedProgressGrid` internally calculates `maxScore` as the maximum of the `targetScore` and the highest potential score (banked + at-risk) among all players.
    -   Displays `scores[playerIndex]` as solid progress bars for all players, using their assigned colors. The progress bar fills **uniformly across all assigned rows simultaneously**. For example, if a player is assigned 2 rows and has 50% of the max score, both rows should be 50% illuminated (5 of 10 columns), rather than one row being full and the other empty.
    -   For the `currentPlayerIndex`:
        -   Their `scores[currentPlayerIndex]` (banked score) is shown as solid.
        -   Their `atRiskScore` is shown as a blinking extension to their progress bar, using half brightness and a 500ms on/off cycle.

-   **`void clear()`**: Turns off all pixels on the grid.
-   **`void setBrightnessScale(float scale)`**: Sets a brightness multiplier (`0.0f <= scale <= 1.0f`, default `1.0f`; `0.0f` turns LEDs off, positive outputs are clamped to `>= 1`) via `src/farkle/include/BrightnessScale.h`, applied to all row brightness calculations (`DEFAULT_BRIGHTNESS` and blinking at-risk brightness). Short-circuits when unchanged; otherwise invalidates `_lastState.isDirty` so the next render refreshes hardware.
-   **`void displayBrightnessPreview()`**: Renders a live brightness preview for `BrightnessSettingsPhase` by illuminating all 8 rows × 10 columns with 8 distinct saturated colors (spaced evenly across the 16-bit HSV hue wheel) at `DEFAULT_BRIGHTNESS * _brightnessScale * getHueBrightnessFactor(hue)` (including mixed-color brightness compensation). Using saturated colors rather than all-white previews realistic gameplay brightness while keeping peak current safely below the PCB's `~2.71 A` `TPS2595` eFuse limit.
-   **`void displayColorWheelCoarse(uint16_t baseHue, int cursorIndex)`**: Renders Stage 1 of `ColorSelectionPhase`:
    -   Illuminates the **32-LED outer perimeter** (clockwise: top edge `(0,0..9)`, right edge `(1..7,9)`, bottom edge `(7,8..0)`, left edge `(6..1,0)`) with the full 16-bit hue wheel anchored at `baseHue` on index `0` (`(0,0)`): `(baseHue + i * 2048) % 65536` at dimmed palette brightness (~30% of scaled brightness).
    -   Blinks the LED at `cursorIndex` (`0..31`) on the 500ms timer between 100% scaled brightness and dimmed/off.
    -   Illuminates the **inner 6×8 swatch** (`rows 1..6`, `cols 1..8`) solid in the selected hue (`colorWheelCoarseHue(baseHue, cursorIndex)`) at 100% scaled brightness.
    -   Caches `(mode, anchorHue, cursorIndex, isBlinkOn)` so changing `baseHue`, `cursorIndex`, or blink state invalidates the cache.
-   **`void displayColorWheelFine(uint16_t centerHue, int cursorIndex)`**: Renders Stage 2 of `ColorSelectionPhase`:
    -   Illuminates only the **16-LED top-half open arch** (left climb `(3,0)..(1,0)`, top edge `(0,0..9)`, right descent `(1,9)..(3,9)`) with the zoomed arc `(centerHue + (i - 8) * 256) % 65536` at dimmed palette brightness, leaving the bottom perimeter OFF to visually indicate clamped endpoints.
    -   Blinks the LED at `cursorIndex` (`0..15`) on the 500ms timer and illuminates the **inner 6×8 swatch** solid in the selected fine-tuned hue at 100% scaled brightness.
-   **`int getMaxScore() const`**: Returns the current internal `maxScore` used for scaling. Primarily used for testing.
-   **`static int get_pixel_index(int row, int col)`**: Maps a logical `(row, col)` coordinate (`row` in `0..7`, `col` in `0..9`) to its physical serpentine NeoPixel index (`0..79`). Exposed publicly for unit test verification.
-   **`static float getHueBrightnessFactor(uint16_t hue)`**: Computes the mixed-color apparent brightness compensation multiplier (`1.0 / (1.0 + HUE_MIXED_BRIGHTNESS_FACTOR * t)`) for any 16-bit HSV hue. Exposed publicly for unit test verification.

### Key Logic & Behavior
-   **Player-Agnostic Core:** The `update()` method is designed to be called with game state, while player-specific configurations (hues, row mapping) are managed internally.
-   **Dynamic Hue Assignment:** Colors are automatically generated and assigned using the golden ratio to ensure good visual distinction.
-   **Custom Row Mapping:** The component internally handles specific row assignments based on the total number of players (via `PlayerLayout` across the 8 player rows):
    -   **1 Player:** Uses rows 2, 3, 4, 5.
    -   **2 Players:** P1 uses rows 0, 1, 2; P2 uses rows 5, 6, 7.
    -   **3 Players:** P1 uses rows 0, 1; P2 uses rows 3, 4; P3 uses rows 6, 7.
    -   **4 Players:** P1 uses rows 0, 1; P2 uses rows 2, 3; P3 uses rows 4, 5; P4 uses rows 6, 7.
    -   **5-8 Players:** Each player gets one row, starting with Player 1 at row 0.
-   **Snaking (Serpentine) Pixel Layout:** The underlying 8x10 NeoPixel hardware (`LedGrid_StatusStrip.kicad_sch`, `LED1`–`LED80`) is wired in a serpentine chain handled by `get_pixel_index(row, col)`:
    -   **Even rows (`0, 2, 4, 6`):** Flow **Right-to-Left** (`Col 9` → `Col 0`), index = `(row * GRID_COLS) + (GRID_COLS - 1 - col)` (e.g., `(0,9) -> 0`, `(0,0) -> 9`).
    -   **Odd rows (`1, 3, 5, 7`):** Flow **Left-to-Right** (`Col 0` → `Col 9`), index = `(row * GRID_COLS) + col` (e.g., `(1,0) -> 10`, `(1,9) -> 19`, `(7,9) -> 79`).
-   **Internal `maxScore` Calculation:** The `update` method calculates the effective `maxScore` for display scaling as `max(targetScore, max_potential_player_score)`. This ensures that the grid bounds expand when a player reaches or exceeds the target, providing clear visual feedback on the progress relative to the goal and the competition.
-   **Non-Linear Brightness (Gamma Correction):** To align with human visual perception, the "remainder" pixel (the partially lit LED at the end of a bar) uses a 4th-degree polynomial brightness curve ($brightness = (2.7x^4 - 3.15x^3 + 1.2x^2 + 0.25x) \times max\_brightness$). This curve ($y'(0)=0.25$, $y'(1)=4$) ensures a slow increase at the low end to allow distinguishing small values, while ramping up significantly at the high end to account for the fact that a noticeable difference requires a larger absolute change when brightness is already high.
-   **Mixed-Color Apparent Brightness Compensation:** Because standard HSV defines $V = \max(R, G, B)$, mixed/secondary hues (Yellow, Cyan, Magenta) drive two RGB dice at `V` and appear noticeably brighter (and draw ~2× current) than pure primaries (Red, Green, Blue). `LedProgressGrid` applies a softened mixed-factor multiplier based on the hue's normalized sextant ramp $t \in [0, 1]$ ($t = 0$ at pure R/G/B, $t = 1$ at 50/50 Y/C/M):
    $$\text{factor}(hue) = \frac{1}{1 + k \cdot t}$$
    with a tunable macro `HUE_MIXED_BRIGHTNESS_FACTOR` (`k = 0.5f`, giving `1.00×` at primaries and `0.67×` at mixed corners). This is applied alongside `_brightnessScale` so solid bars, remainder pixels, and color-picker swatches maintain uniform apparent brightness across the spectrum.
-   **Blinking:** Blinking effects for at-risk scores and pending players are handled internally, using `millis()` for timing (500ms on/off cycle).
-   **Memory & Optimization:** To prevent unnecessary hardware communication, the component maintains a `State` "memory". It only calls `showNeoPixels(_pixels)` (see `src/farkle/include/NeoPixelShow.h` in Section 2 for the RA4M1 timing fix for Issue #178) if the input state (scores, current player, at-risk score, or blink state) has changed since the last refresh. An internal `isDirty` flag within the `State` struct can be used to force a refresh after operations like `reset()` or `addPlayer()`.

---

## 4. ScoreDisplay

### Purpose
The `ScoreDisplay` component controls three 5-digit 7-segment displays (driven by MAX7219 chips) to show various numerical scores from the game.

### API Design
-   **`ScoreDisplay(int csPin)`**: Constructor. Initializes the hardware SPI directly. It uses the default SPI MOSI (D11) and SCK (D13) pins.
-   **`void addDisplay(DisplayType type, int deviceIndex)`**: Maps a logical `DisplayType` to a physical `deviceIndex`.
-   **`void print_number(int number, DisplayType type, bool blink = false)`**: Displays an integer `number` on the display mapped to the given `DisplayType`.
    -   The number will be right-aligned on the 5-digit display.
    -   If `blink` is `true`, the display's intensity will alternate between LOW (2) and HIGH (12) periodically.
-   **`void clear(DisplayType type)`**: Clears all digits on the display mapped to the given `DisplayType`.
-   **`void setBrightnessScale(float scale)`**: Sets a brightness multiplier (`0.0f <= scale <= 1.0f`, default `1.0f`; `0.0f` maps to MAX7219 minimum hardware duty `0`) via `src/farkle/include/BrightnessScale.h`, applied to `SCORE_DEFAULT_INTENSITY` (`8`), `SCORE_BLINK_LOW` (`2`), and `SCORE_BLINK_HIGH` (`12`), rounded and clamped to MAX7219's valid `0–15` range. Short-circuits when unchanged; otherwise invalidates cached `lastIntensity` so subsequent `print_number()` calls immediately push the updated intensity.

### Key Logic & Behavior
-   **Shared SPI Bus**: To support the high-speed requirements of the IPS LCD, the `ScoreDisplay` is migrated to the hardware SPI bus (D11/D13). It shares these pins with the `TextDisplayV2` but is controlled by its dedicated **CS (D10)** line.
-   **Three Dedicated Displays:** The component provides three independent 5-digit displays, logically identified by the `DisplayType` enum:
    -   `AT_RISK_SCORE`
    -   `CURRENT_PLAYER_SCORE`
    -   `COMPETITION_SCORE`
-   **Score Overflow Handling:** If the input `number` exceeds 99,999, the display will show `99999`.
-   **Blinking Capability:** When enabled via `print_number`, the component uses `millis()` to toggle the device's intensity between two levels (`SCORE_BLINK_LOW = 2` and `SCORE_BLINK_HIGH = 12` on a 0–15 scale, scaled by brightness) every 500ms. This is non-blocking and relies on `print_number` being called frequently in the main game loop to update the intensity state.
-   **Memory-Efficient Implementation:** The digit extraction and formatting are implemented using stack-allocated character buffers and integer arithmetic to avoid dynamic memory allocation and `std::string` overhead on the embedded target.
- **Memory & Optimization:** To prevent unnecessary hardware communication, the component maintains a `State` "memory" for each of the three displays. It only writes to MAX7219 registers if the requested state (number, blink mode, or calculated intensity) has changed since the last update.

---

## 5. TextDisplay

### Purpose
The `TextDisplay` component acts as a versatile UI manager for the SH1106 128x64 OLED display, providing distinct display modes for various in-game messages and interactive screens.

### API Design

#### Static Text Display Modes
-   **`void print(const char* message)`**: Displays a single message centered on the screen.
-   **`void displayTitle(const char* title)`**: Displays a single line of `title` text, centered horizontally and vertically, using a default large font.
-   **`void displayTitleWithSubtitle(const char* title, const char* subtitle)`**: Displays a main `title` centered towards the top, with a smaller `subtitle` centered towards the bottom.
-   **`void displayTitleWithSubtitles(const char* title, const char* leftSubtitle, const char* rightSubtitle)`**: Displays a main `title` centered towards the top, with two smaller subtitles at the bottom: one left-aligned (`leftSubtitle`) and one right-aligned (`rightSubtitle`).

#### Animated Scrolling Mode (Future/TODO)
-   **`void setScrollingMessage(const char* message)`**: Sets the text to be scrolled.
-   **`void updateScrollingMessage()`**: To be called repeatedly in the main loop to animate a vertical (Star Wars-style) scroll of the message. (Currently a **TODO** for future implementation).

#### Interactive UI Modes
-   **`void printSelectionScreen(const char* selectionTitle, const char* selectionItem)`**: Renders an interactive selection screen.
    -   Displays `selectionTitle` centered near the top using a smaller font.
    -   Displays `selectionItem` centered below using a larger font.
    -   Draws up/down arrows above and below the `selectionItem` to indicate that the value can be changed.

-   **`void displayCharacterInput(const char* currentName, int activeIndex)`**: Renders an interactive screen for character-by-character name input.
    -   The character at `currentName[activeIndex]` is displayed large and centered, with "carrot-like" up/down arrows above and below it (to change the character).
    -   The rest of the `currentName` string is drawn in a smaller font to the left and right of the active character.
    -   As `activeIndex` changes (controlled by left/right buttons in the main game loop), the background string appears to slide, keeping the active character centered.
    -   Player names have a maximum length (e.g., 12 characters), but the display can handle names that temporarily extend beyond the screen width, which will scroll into view as `activeIndex` changes.

### Key Logic & Behavior
-   **Multi-Page Rendering**: The SH1106 display uses a page-buffered approach. The `do...while` loops in the drawing methods ensure that the entire screen is rendered correctly by running all drawing commands for each vertical "page" of the display.
-   **Deterministic Layout**: To prevent visual jitter or "shimmering" on the I2C OLED, all coordinates (x, y) are pre-calculated once per frame **before** entering the `do...while` page loop. This ensures that every page of the buffer is rendered with identical, stable coordinates.
-   **Vertical Alignment**: The component uses `setFontPosTop()` and fixed font height constants (e.g., `TEXT_DISPLAY_MAIN_HEIGHT`) to ensure that vertical positioning is absolute and independent of character-specific metrics (like descenders in 'y' or 'g'). This prevents text from "jumping" when the content changes.
-   **State Caching**: The component caches the last rendered content and current mode using `std::string` comparison to prevent unnecessary screen refreshes, optimizing I2C bus usage.
-   **I2C Communication**: Uses an SH1106 128x64 OLED display via I2C, with a confirmed address of `0x3C`.
-   **Visual Styling**: Uses specific fonts for titles and main text to ensure hierarchy and readability.

---

## 6. TextDisplayV2 (IPS LCD)

### Purpose
The `TextDisplayV2` component is a high-performance UI manager for the **ST7789 240x240 Color IPS LCD**. It is designed to be functionally equivalent to the original `TextDisplay` but utilizes the hardware SPI bus and is optimized for the larger color-capable resolution.

### API Design

#### Static Text Display Modes
-   **`void print(const char* message, uint16_t hue = 0xFFFF)`**: Displays a single message centered on the 240x240 screen, optionally rendering the text in a specific `hue`.
-   **`void displayTitle(const char* title)`**: Displays a single line of `title` text, centered horizontally and vertically.
-   **`void displayTitleWithSubtitle(const char* title, const char* subtitle)`**: Displays a main `title` centered towards the top, with a smaller `subtitle` centered towards the bottom.
-   **`void displayTitleWithSubtitles(const char* title, const char* leftSubtitle, const char* rightSubtitle)`**: Displays a main `title` centered towards the top, with two smaller subtitles at the bottom: one left-aligned (`leftSubtitle`) and one right-aligned (`rightSubtitle`).

#### Interactive UI Modes
-   **`void printSelectionScreen(const char* selectionTitle, const char* selectionItem, uint16_t hue = 0xFFFF)`**: Renders an interactive selection screen. The `selectionItem` can be rendered in a specific `hue` (defaulting to White) to highlight player identities during setup.
-   **`void printColorSelectionScreen(const char* title, uint16_t hue)`**: Renders the `ColorSelectionPhase` screen. Displays `title` (`"Starting Color"` or `"Fine Tune Color"`) centered near the top in White (`FreeSans12pt7b`), the Hue in degrees (`0`–`359`) large and centered in the selected color (`FreeSans18pt7b`) with a small drawn degree circle (`drawCircle`) to the upper-right of the last digit (since `FreeSans18pt7b` is 7-bit ASCII), and the standard `0–255` Hex RGB string (e.g., `#FF7800`) centered underneath (`FreeSans12pt7b`) in the selected color. Always treats `hue` as a real HSV hue (not the `0xFFFF` white sentinel) and caches `(mode, title, hue)` to avoid redundant SPI redraws.
-   **`void printHeadToHeadScreen(const char* p1Place, const char* p1Name, uint16_t p1Hue, const char* p2Place, const char* p2Name, uint16_t p2Hue)`**: Renders a split-screen "Leaderboard" or "Head-to-Head" display used during in-game phases. Displays the current player (P1) on the top half and the competitor/leader (P2) on the bottom half, including rank ordinal strings (e.g., "1st", "2nd") aligned to the left edge of the player names.
-   **`void displayCharacterInput(const char* currentName, int activeIndex, uint16_t hue = 0xFFFF)`**: Renders an interactive screen for name input, with the active character highlighted in the provided `hue`.
-   **`void drawQRCode(const uint8_t* packedBits, int modules, uint8_t pageIndex = 0, uint8_t pageCount = 1)`**: Renders a scannable QR code (`DisplayModeV2::QR_CODE`) from a row-major, LSB-first packed bitmap (`modules × modules`) onto a pure white (`0xFFFF`) `240×240` canvas with black (`0x0000`) modules.

### Key Logic & Behavior
-   **Unified Color Identity**: By accepting `uint16_t` hue values, the LCD can match the text and UI elements to the specific hue assigned to the current player on the LED grid, directly mapping standard color values to RGB565.
-   **QR Code Rendering (`DisplayModeV2::QR_CODE`)**:
    -   Uses a row-major, LSB-first packed bitmap (`bitIdx = y * modules + x`, dark when `((packedBits[bitIdx >> 3] >> (bitIdx & 7)) & 1) != 0`). Invalid inputs (`packedBits == nullptr`, `modules <= 0`, `pageCount == 0`, or unscalable `scale < 1`) are safe no-ops that leave display output and cache untouched.
    -   Enforces a minimum quiet zone of `QR_MIN_QUIET_PX` (`6` px) on all sides around the centered QR matrix, using integer module scaling (`scale = min(availW, availH) / modules`) to prevent aliasing:
        -   **Single-page (`pageCount == 1`):** V6 (`41`) → scale `5` (`205` px, quiet `17` px); V10 (`57`) → scale `4` (`228` px, quiet `6` px); V14 (`73`) → scale `3` (`219` px, quiet `10` px).
        -   **Multi-page (`pageCount > 1`):** reserves `QR_PAGE_FOOTER_HEIGHT_PX` (`18` px) along the bottom edge (`canvasH = 222`, `availH = 210`) — V6 → scale `5` (`205` px, `originY = 8`); V10 → scale `3` (`171` px, `originY = 25`); V14 → scale `2` (`146` px, `originY = 38`). Renders centered `"%u / %u"` (`pageIndex + 1`, `pageCount`) in `ST77XX_BLACK` with `&FreeSans9pt7b` at baseline `LCD_HEIGHT - QR_FOOTER_BASELINE_OFFSET_PX` (`236`).
    -   Merges consecutive black modules within each row into single horizontal `fillRect(..., ST77XX_BLACK)` calls to minimize SPI transactions.
    -   Uses **FNV-1a** 32-bit hashing (`FNV1A_OFFSET_BASIS = 2166136261u`, `FNV1A_PRIME = 16777619u`) over `(modules * modules + 7) / 8` bytes combined with `(modules, pageIndex, pageCount)` in state caching so redundant redraws are skipped without storing a full bitmap copy in RAM.
-   **Hardware SPI Bus**: Uses the Uno R4's hardware SPI (D11/D13) for zero-latency UI updates. It shares this bus with the `ScoreDisplay` (MAX7219) but uses a dedicated **CS (A4)** pin.
-   **Control Pins**:
    -   **CS (A4)**: Chip Select.
    -   **DC (A5)**: Data/Command.
    -   **RES (D7)**: Hardware Reset.
    -   **BLK (D8)**: Backlight Control (automatically set to 100% in `begin()`).
- **Resolution (240x240)**: Layouts are optimized for the high-resolution square format.
- **Color Defaults**: To ensure compatibility during migration, text defaults to **White (0xFFFF)** on a **Black (0x0000)** background (except `DisplayModeV2::QR_CODE`, which uses pure **Black (0x0000)** modules on a pure **White (0xFFFF)** canvas for phone camera contrast).
- **State Caching**: The component caches the last rendered content to skip redundant SPI updates.

---

## 7. MemoryCard

### Purpose
The `MemoryCard` component provides a high-level, game-aware interface for the SD card. It manages the global player name pool, tracks multiple game sessions (partial and completed), and provides "Live Snapshot" capabilities for game recovery and previews.

### API Design

#### Initialization & Global Setup
- **`bool begin()`**: Initializes the SD card hardware (SPI) and verifies/creates the required file tree (`/sys`, `/partial`, `/archive`).
    - Reserves a fixed-size memory allocation (buffer) for up to 50 players to hold their `Name` (max 12 chars), `PlayerState` enum (`AVAILABLE`, `UNUSED`, `SELECTED`, `DELETED`), and `Frequency` (integer).

#### Pre-Game Player Management API
The `MemoryCard` strictly owns the "cursor" (`currentIndex`) during the `PlayerSelectionPhase` to manage navigation and boundaries, acting as a stateful data source for the UI. The list is non-circular; scrolling out of bounds updates the cursor to special indices (`START_OF_LIST` -1, or `END_OF_LIST` 50) and returns an empty string `""` to signal "no selection" to the game (e.g., to trigger an "Add Player" UI prompt).

- **`void beginPlayerSelection()`**: Reads `players.csv` into the memory pool, self-sorts the pool in descending order based on frequency, and initializes the cursor.
- **`char* getNextPlayer()`**: Advances the internal cursor (skipping any slots not marked `AVAILABLE`) and returns a pointer to the current player's name. If it hits the end of the list, returns `""`.
- **`char* getPreviousPlayer()`**: Decrements the internal cursor (skipping any slots not marked `AVAILABLE`) and returns a pointer to the current player's name. If it hits the start of the list, returns `""`.
- **`AddPlayerResult addName(const char* name)`**: Attempts to append a new name to the list. The `AddPlayerResult` enum returns `{SUCCESS, NAME_TOO_LONG, ALREADY_EXISTS, EMPTY_STRING, PLAYER_POOL_FULL}`. On `SUCCESS`, it marks the slot `AVAILABLE`, frequency to 0, and updates the `currentIndex` to this new player.
    - **Buffer Compaction (Case A)**: If the buffer is full (no `UNUSED` slots) but contains `DELETED` slots, the `MemoryCard` will execute an expensive compacting operation: it shifts all `AVAILABLE` and `SELECTED` players forward to overwrite the `DELETED` slots, maintaining their relative order, and gathering all empty space as `UNUSED` slots at the end of the buffer. It then inserts the new name into the first newly `UNUSED` slot.
    - **Buffer Full (Case B)**: If the buffer is completely full of `AVAILABLE` or `SELECTED` players (no `UNUSED` and no `DELETED` slots), it returns `PLAYER_POOL_FULL`.
- **`char* deleteName()`**: Marks the player at the *current index* as `DELETED`, automatically advances the cursor to the next `AVAILABLE` player (like `getNextPlayer()`), and returns that name pointer.
- **`void reservePlayer(char* locationToCopy)`**: Marks the player at the *current index* as `SELECTED` and explicitly copies their name string into the provided `locationToCopy` (the `Game`'s allocated `char[13]`). The `MemoryCard`'s string allocation will be cleared when the game starts.
- **`void unreservePlayer(char* name)`**: Searches the memory pool for the given `name` string and changes their state from `SELECTED` back to `AVAILABLE`.
- **`void finalizeSelection()`**: Called at the end of the `PlayerSelectionPhase`.
    - Iterates through the memory pool and collects all names marked `AVAILABLE` and `SELECTED` (skipping `DELETED` and `UNUSED`).
    - Increments the frequency counter for all `SELECTED` players.
    - Rewrites `players.csv` from scratch with the retained players, keeping them in sorted order (descending by frequency).

#### Game Session Management
- **`struct UndoResult { bool success; uint8_t playerIndex; int previousScore; uint8_t previousFarkleCount; }`**: Data returned when a turn is reverted (`success == false` if the journal is empty).
- **`uint32_t getOrGenerateNextGameId()`**: Allocates or recovers the next unique Game ID.
- **`void setActiveGameId(uint32_t id)`**: Sets the active game ID tracked in memory.
- **`uint32_t getActiveGameId() const`**: Returns the currently active game ID (`0` when no game is active, e.g., after `finalizeGame()` or `clearActiveGame()`). Used by `PostGamePhase_V1` strictly before `finalizeGame()` to retain the archived game ID for QR encoding.
- **`void initializeGameDirectory(uint32_t id)`**: Creates `/partial/<id>/` for a new game session.
- **`void writeGameMetadata(uint32_t gameId, const GameState& state)`**: Writes `meta.jsn` with `"completed": false`.
- **`void appendTurnRecord(uint64_t record)`**: Appends a 64-bit packed `TurnRecord` (`TURN_RECORD_SIZE == 8` bytes, `journal.bin` v2; see `design/GAME_REPORT_AND_UPLOAD.md` §3) to the active game's `journal.bin`, including `lostAtRisk` in bits `32–47` and explicitly zeroed reserved regions (`28–31`, `48–63`).
- **`UndoResult undoLastTurn()`**: Reverts the last 8-byte record in `journal.bin` and returns the player's previous state (via "Scan Back" logic).
- **`void finalizeGame(const GameState& state)`**: Archives the completed game using a copy-mark-delete flow: copies 64-bit `journal.bin` to `/archive/[ID]/`, rewrites `meta.jsn` into `/archive/[ID]/` with `"completed": true`, deletes the `/partial/[ID]/` directory, clears `sys/curr_id.txt`, and zeroes `_activeGameId`.

#### Recovery & Preview
- **`std::vector<uint32_t> getPartialGameIds()`**: Returns a list of IDs currently in the `/partial/` directory.
- **`bool getSnapshot(uint32_t gameId, GameState& outState)`**: A "Quick Read" that populates a `GameState` object with the target score, players, their current scores, and the `currentPlayerIndex` by reading `meta.jsn` and the end of `journal.bin`.

#### Global Settings Persistence
- **`bool loadSettings(Settings& outSettings)`**: Reads `/sys/settings.jsn` using `ArduinoJson` and populates `outSettings` with clamped values (`volume`: `1–11`, `brightness`: `1–11`, `animSpeed`: `0–2`). Tracks SD availability via `_sdAvailable` (set in `begin()`) so failed SD init skips all SD calls. Missing or corrupt/non-object JSON falls back to defaults (`volume=7, brightness=11, animSpeed=NORMAL`) and auto-creates/rewrites `/sys/settings.jsn` when SD is available. Valid JSON objects retain defaults for missing/wrong-typed/float keys and return `true`.
- **`bool saveSettings(const Settings& settings)`**: Checks `_sdAvailable` and `SD.mkdir("/sys")`, writes and verifies serialized JSON via a temp file (`/sys/settings.tmp`), then replaces `/sys/settings.jsn` so a failed open/write never wipes an existing valid file. Returns `true` on success.

### Key Logic & Behavior
- **64-Bit Journaling (`journal.bin` v2)**: Uses a fixed-width 8-byte binary `TurnRecord` format (`sizeof(uint64_t)`) for turn logs, keeping the lower 32 bits compatible with v1 and storing `lostAtRisk` in byte-aligned bits `32–47`. This enables compact storage, deterministic "Undo"/"Recovery" by jumping to fixed record offsets, torn-write truncation to 8-byte boundaries, and full unbanked-loss reporting for QR game exports.
- **Fixed Memory Allocation & String Ownership**: To ensure the UI remains responsive during scrolling, global player names and metadata are loaded into a fixed-size RAM buffer at boot. The `MemoryCard` strictly owns these strings during the pre-game phases. Once selection is complete, the `Game` must copy the selected names into its own storage, as the `MemoryCard`'s RAM buffer will be wiped when the main game starts to conserve memory.
- **Self-Sorting Roster**: Players are automatically sorted by play frequency (highest first) when loaded from `players.csv`, reducing the amount of scrolling needed for common players.
- **Stateful Internal Cursor**: The `MemoryCard` maintains the active `currentIndex` (rather than accepting indices as arguments from the Game state machine). This encapsulates boundary logic, skipping, and out-of-bounds `""` signaling entirely within the component.
- **State-Based Selection**: The selection API uses a `PlayerState` enum to manage selection. Navigation methods (`getNextPlayer`, `getPreviousPlayer`) inherently skip any slot not marked `AVAILABLE`.
- **Self-Healing**: The component automatically reconstructs the `next_id.txt` by scanning the file system if system files are corrupted or missing.
- **Power-Loss Recovery**: By logging at the end of every turn (`EndOfTurnPhase`), the game minimizes data loss to at most the current turn's unsaved progress.


---

## 8. SoundPlayer

### Purpose
The `SoundPlayer` component provides a fire-and-forget interface for triggering sound effects from game phases. It wraps the `DFRobotDFPlayerMini` library and communicates with the MP3-TF-16P module over `Serial1` (UART, 9600 baud).

### API Design
-   **`SoundPlayer()`**: Constructor. No pin arguments — the component uses `Serial1` (D0/D1) exclusively.
-   **`void begin(uint8_t initialVolume = DEFAULT_SOUND_VOLUME)`**: Initializes the UART connection (`Serial1.begin(9600)`) and the DFPlayer library with ACK mode disabled (`DFPLAYER_USE_ACK = false`). Applies `initialVolume` (clamped `0–30`, loaded from `/sys/settings.jsn` on boot; default `19` matching setting level `7`), then plays `SFX_STARTUP`.
-   **`void setVolume(uint8_t volume)`**: Clamps `volume` to `0–30` and sends `_dfPlayer.volume(volume)` to update output gain dynamically (used on boot and during `VolumeSettingsPhase` live preview).
-   **`void play(SoundEffect sfx)`**: Starts playback of the MP3 file corresponding to the given `SoundEffect` enum value. Internally calls `_dfPlayer.playMp3Folder(sfx)` (enum value directly equals the SD file number).
-   **`void playRandomVictory()`**: Randomly selects one of the victory fanfare variants and plays it. Uses `random(SFX_VICTORY_COUNT)` to pick an index, then calls `play()` with the corresponding enum value.
-   **`void stop()`**: Immediately stops any currently playing sound. Internally calls `dfPlayer.stop()`.

### Key Logic & Behavior
-   **Fire-and-Forget (ACK Disabled):** Phases call `play()` or `stop()` without needing to poll or manage playback state. `begin()` passes `isACK = false` (`DFPLAYER_USE_ACK`) to `DFRobotDFPlayerMini::begin()` so `sendStack()` never blocks waiting on `Serial1` RX replies (preventing `sendStack()` deadlocks on missed ACKs or unplugged hardware).
-   **No Mute Awareness:** The software has no knowledge of the hardware mute switch state. Commands are sent regardless; silence is achieved purely by the DPDT switch disconnecting the speaker.
-   **Volume:** Configured via `setVolume(initialVolume)` during `begin()` (default `19`, corresponding to setting level `7`/`11`). The DFPlayer supports volume levels 0–30.
-   **Startup Delay:** The DFPlayer module requires approximately 200ms after power-on before it can accept commands. The `begin()` method should account for this with a brief delay or retry logic.
-   **File Numbering Convention:** Each `SoundEffect` enum value directly equals its 4-digit MP3 file number on the SD card (e.g., `SFX_BANKING = 4` → `0004.mp3`, `SFX_STARTUP = 100` → `0100.mp3`). `SFX_NONE = 0` is the sentinel (no playback).

---

## 9. GameReportEncoder

### Purpose
The `GameReportEncoder` component encodes a completed Farkle game (`meta.jsn` + 64-bit `journal.bin`) into the compact `v1` binary payload defined in `design/GAME_REPORT_AND_UPLOAD.md` §4, formats it into a mixed-mode QR URL fragment (`#G1:` single-page or `#P1:` paginated), and generates a scannable QR bitmap matrix ready for `TextDisplayV2::drawQRCode()`.

### Architecture & Configuration
-   **Location:** `src/farkle/lib/components/GameReportEncoder/` (`GameReportEncoder.h`, `GameReportEncoder.cpp`, plus vendored official MIT Nayuki zero-`malloc` C QR generator files: `qrcodegen.h` and `qrcodegen.c`).
-   **Hardware-Agnostic & Zero Dynamic Allocation:** Runs identically on Uno R4 hardware and native unit tests with **no** `malloc`/`calloc`/`realloc`/`free`/`new`/`delete`/`std::vector`/`std::string`. All payload, scratch, JSON pool, and QR matrix buffers are fixed-size static/member arrays (safe within the Uno R4's `32 KB` SRAM).
-   **Key Compile-Time Macros & Structs:**
    -   **`QR_REPORT_BASE_URL`**: URL prefix emitted in Byte mode before the uppercase fragment tag and Base32 payload. Currently set to the initial GitHub Pages URL `"https://gwenrich136.github.io/farkle-scoreboard/#"` (must end with `/#`; 1-line swap when moving to a short custom domain). Note: a ~49-char Byte-mode prefix reduces single-QR capacity compared to a shorter custom domain, so larger games paginate sooner.
    -   **`QR_MAX_VERSION`** (`14`): Maximum QR version (`73×73` modules, ECC-L) allowed on a single page before splitting the raw payload into multiple `#P1:` chunks.
    -   **`MAX_QR_PAYLOAD_BYTES`** (`1024`): Fixed upper bound for the encoded `v1` binary payload buffer (including header, names, `turnCount`, packed turn stream, and trailing `CRC-8/SMBUS`).
    -   **`QR_REPORT_MAX_PLAYERS`** (`8`), **`QR_REPORT_MAX_NAME_LEN`** (`12`): Roster and UTF-8 name bounds.
    -   **`QR_ENCODER_JSON_POOL_BYTES`**: Static `FixedJsonAllocator` pool backing `ArduinoJson` v7 parsing (`2048` B on 32-bit MCUs, `8192` B on 64-bit host tests to match `ARDUINOJSON_POOL_CAPACITY`).
    -   **`ReportPlayerMeta { char name[13]; uint16_t hue; }`** & **`ReportGameMeta { int targetScore; uint8_t playerCount; ReportPlayerMeta players[8]; }`**: In-memory metadata structs accepted by `encodeFromBuffers()`.

### API Design
-   **`void reset()`**: Clears encoded payload, pagination state, and generated QR matrix.
-   **`bool encodeFromBuffers(const ReportGameMeta& meta, const uint64_t* records, size_t recordCount)`**: Encodes an in-memory game descriptor and array of 64-bit `TurnRecord` entries into the internal payload buffer, appends `CRC-8/SMBUS`, computes `CRC-16/CCITT`, and determines page count via fast `Mask_0` version checking.
-   **`bool encodeArchivedGame(uint32_t gameId)`**: Streams `/archive/%08lu/meta.jsn` (via `FixedJsonAllocator`) and 8-byte `/archive/%08lu/journal.bin` (via `TurnRecord::unpack*`) from `MemoryCard` with zero heap allocation.
-   **`uint8_t getPageCount() const`**: Returns the number of QR pages required (`1` for `#G1:`, `>= 2` for `#P1:`) under `QR_MAX_VERSION`.
-   **`bool generateQRMatrix(uint8_t pageIndex)`**: Formats the `#G1:` or `#P1:<TAG4>-<PAGE>-<TOTAL>:` URL for `pageIndex`, encodes it using mixed-mode (Byte prefix + Alphanumeric payload) ECC-L Nayuki `qrcodegen` (`Mask_AUTO` final render). Clears the matrix and returns `false` on out-of-range `pageIndex`.
-   **`const uint8_t* getQRMatrix() const`**: Returns a zero-copy pointer (`_qrBuf + 1`) to the packed row-major LSB-first bitmap produced by the last successful `generateQRMatrix()` call (or `nullptr` if invalid/not yet generated).
-   **`int getQRSize() const`**: Returns the side length in modules (`modules`) of the last generated QR matrix (`0` if invalid).
-   **`getPayload()`, `getPayloadLength()`, `getCrc16Tag()`**: Read-only accessors for the raw encoded `v1` payload buffer, byte length, and 16-bit pagination tag.
-   **Static Helpers:** `computeCrc8Smbus(data, len)`, `computeCrc16Ccitt(data, len)`, `encodeBase32(src, srcLen, dst, dstCap)`, and `formatPageSuffix(payload, payloadLen, pageIndex, pageCount, chunkSize, crc16Tag, dst, dstCap)`.

### Wire Format Summary (`v1`)
For the complete byte-level specification and bit-packed prefix table, see `design/GAME_REPORT_AND_UPLOAD.md` §4:
-   **Header (byte-aligned):** `formatVersion` (`0x01`), `flags` (bit `0` = `hasLostAtRisk`), `targetScoreUnits` (`targetScore / 1000`, clamped `[1, 255]`), `playerCount`, `firstPlayerHue` (`uint16` BE), per-player `(nameLen, UTF-8 name)` entries, and `turnCount` (`uint16` BE).
-   **Turn Stream (MSB-first bit-packed):** Variable-length prefix-free codes over `u = points / 50` covering Instant Farkle (`00`), Greedy Farkle (`010`), Mega Bust Farkle (`011`), Standard Bank (`10`), Big Bank (`110`), and Monster Bank (`111`), zero-padded to the final byte boundary (no extra padding byte when already byte-aligned).
-   **Trailer:** Trailing `CRC-8/SMBUS` byte (poly `0x07`, init `0x00`) computed over all preceding payload bytes.
-   **URL Fragments:** Single-page games use `<QR_REPORT_BASE_URL>G1:<BASE32>`. Multi-page games split the raw binary payload into equal chunks tagged with uppercase 4-hex `CRC-16/CCITT-FALSE` (`<QR_REPORT_BASE_URL>P1:<TAG4>-<PAGE>-<TOTAL>:<BASE32_CHUNK>`).

