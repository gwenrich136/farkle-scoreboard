> **Scope:** Compact record of each PCB/enclosure design session (human + AI): who took part, what was read, what was proposed or decided, and what is still open. Follows the project's "vibe coding" practice of distilling every design conversation into markdown in `design/`.
> **Status:** **LIVE LOG** - Append one entry per session, newest last. Decisions recorded here must also be reflected in `MODULAR_PCB_PROPOSAL.md` (or its successor spec).

# PCB & Enclosure Design: Session Log

## Folder Index (`design/pcb-design/`)
| File | Role |
|:--|:--|
| `ELECTRONICS_CURRENT_STATE.md` | Snapshot audit of the hand-wired build: subsystems, pin/power budgets, findings F1–F11 |
| `MODULAR_PCB_PROPOSAL.md` | Proposed board set, interconnect contract, power, certification, enclosure, phasing, open questions Q1–Q9 |
| `VIBE_CODING_PCB_PITFALLS.md` | Recurring mistakes in AI-drafted PCB work, from Bennett's earlier boards; A0→A1 and A1→order checklists |
| `SESSION_LOG.md` | This file |

---

## Session 1: 2026-10-16, Kickoff & Architecture Proposal

**Participants:** Bennett Dixon (helping on schematic/enclosure/PCB), Claude (AI, acting as senior EE reviewer). Guillermo not present, so everything below is a **proposal pending his review**.

**Brief from Bennett:**
1.  Follow this repo's design-doc layout and record sessions as markdown.
2.  All changes via PR (from a fork) to `dev`.
3.  Summarize the current electronics by subsystem: compute, screen, gamepad, power, and so on.
4.  Use **certified PSUs and pre-certified wireless** rather than certifying our own.
5.  Propose a set of PCBs. One board is acceptable, but modular is preferred.

**Read:** every file in `design/` (focus on `SCHEMATIC_AND_HARDWARE_GUIDE.md`, `HARDWARE_UPGRADE_MIGRATION_PLAN.md`, `SOUND_EFFECTS.md`, `COMPONENT_LIBRARIES.md`, `wiring.png`), plus `platformio.ini` and the component pin `#define`s.

**Key findings (see `ELECTRONICS_CURRENT_STATE.md` §5):**
*   **F1:** the no-CS ST7789 shares SPI with the MAX7219s and SD, so it sees their traffic. This is a probable contributor to LCD corruption.
*   **F2:** worst-case load is ~5.8 A against a 3 A USB-C source, with no current limiting.
*   **F3:** LED return current shares the logic ground. This is the likely root of the A2/LCD noise (Issue #80).
*   **F4/F5:** the multi-bit buttons need steering diodes, and two-button chords alias to score buttons (FARKLE+CLEAR → +500).
*   Documentation drift: `wiring.png` is V1; there's a Mermaid fence issue; and AGENTS.md says `esp32dev` while platformio only has `uno_r4_wifi`.

**Proposed (not yet decided):**
*   Four custom designs: **PWR, CORE-A (Uno R4 shield), SEG ×3, PAD**. Buy the grid, strip, LCD (with CS), and DFPlayer.
*   Phase A keeps the Uno R4 WiFi and the **existing pin map**, so there's no firmware change. Optional Phase B moves to a module-down ESP32-S3-WROOM-1 behind the same connectors.
*   Certification boundary: external UL/CE USB-C adapter, no internal battery, radio only via pre-certified module. The product still needs FCC Part 15B and, in the EU, RED.
*   eFuse current limit ~2.9 A plus a firmware LED budget ≤2.4 A.
*   Single-board alternative documented and deferred to "Phase C" once the layout freezes.

**Open questions for Guillermo:** Q1–Q9 in `MODULAR_PCB_PROPOSAL.md` §11. The most blocking are Q1 (goal/certification), Q3 (integrated vs tethered gamepad), and Q4 (current diode/CS reality).

**Next session agenda:**
1.  Walk Guillermo through the findings and answer Q1–Q9.
2.  Freeze the §5 interconnect pinout.
3.  Start KiCad schematics for PWR and CORE-A (create `hardware/kicad/`).

---

## Session 2: 2026-10-16, Build Photo Review

**Participants:** Bennett Dixon, Claude. Input relayed from Guillermo: a photo of the working breadboard build, and the answer to Q1.

**Answered:**
*   **Q1:** personal build, not a sales project. Certification becomes a *design-for* goal rather than a gate (proposal §7). We keep the certified-adapter and pre-certified-radio rules because they're cheap and keep a sale possible later.

**Learned from the photo (audit §7):**
*   The score displays are **off-the-shelf chainable 5-digit MAX7219 modules**, so a custom SEG board is no longer needed for Phase A.
*   Power is a **Xiaomi USB-A power bank** (typically rated 5.1 V/2.4 A). That is lower than the 3 A assumed in Session 1.
*   Power and ground go through breadboard rails and Dupont jumpers (new finding **F12**), which reinforces F3.
*   No mute switch, LED grid, or status strip is visible. F1 (LCD CS) and F4 (button diodes) can't be confirmed from the photo.

**Changed in `MODULAR_PCB_PROPOSAL.md`:**
*   Custom boards drop from four designs to **three: PWR, CORE-A, PAD**. SEG reuses the existing modules, and a custom SEG is optional.
*   eFuse limit goes to **~2.5 A** for the power bank (2.9 A with a 3 A USB-C adapter). The firmware LED budget goes to **≤2.0 A**.
*   Note added that CC-based source sensing can't work with USB-A banks.
*   PAD notes the current KY-040 encoder and self-locking switch modules.

**Still open:** Q2–Q9, especially Q3 (integrated vs tethered pad) and Q4 (LCD CS pin count, button diodes). A close-up photo of the LCD header and the underside of the button perfboard would answer Q4.

---

## Session 3: 2026-10-16, Portable Power

**Participants:** Bennett Dixon, Claude.

**Context:** Guillermo likely isn't attached to the current power bank, but portability is probably a feature he wants. Bennett asked whether a pre-certified battery module could be specced in.

**Proposed (`MODULAR_PCB_PROPOSAL.md` §6.1):**
*   **Recommended:** a certified USB-C PD power bank (5 V/3 A, ≥10,000 mAh) **docked** in an enclosure bay and removable. It carries all battery certification itself, and we design no charger or cell circuitry.
*   **Upgrade (PWR-2):** a second "wall" USB-C inlet with a priority power mux, so plugging in takes over without relying on the bank's pass-through charging. Many banks briefly drop their output during pass-through, which would reset the MCU.
*   **Rejected:** certified cells with our own charger and boost (brings in battery-safety design), and bare 18650s or uncertified power-bank boards.
*   Runtime is ~4 h typical on 10,000 mAh and ~8 h on 20,000 mAh.

**Decided:** the build photo is **not** committed to the repo.

**New open question:** Q10 (portability, and A vs B).

---

## Session 4: 2026-10-16, Design Review R1 and the Pitfalls Guide

**Participants:** Bennett Dixon, Claude (as senior EE reviewer). Reviewed `MODULAR_PCB_PROPOSAL.md` as it stood after Session 3, against the RA4M1, 74AHCT/74LVC, TPS2595 and DFPlayer datasheets from memory (every number below is to be re-confirmed from the PDF at A0, per the pitfalls guide §2).

**Checked and left alone:** the LCD level shift (74LVC245A at 3.3 V has 5 V-tolerant inputs); the SD MISO up-shift (74AHCT1G125 at 5 V reads a 3.3 V high, its active-low OE matches the active-low CS on D9); the LCD clock-gate fallback; MAX7221 as a register-compatible MAX7219 drop-in with `ScoreDisplay`'s CS-low/shift/CS-high sequence; the 6-pin power-only USB-C receptacle (VBUS×2, GND×2, CC1, CC2) with separate Rd; J6's reserved VPAD pin and the Phase B I2C reuse; the 3V3 LDO sizing for LCD + microSD; the power-bank options and runtime arithmetic.

**Findings, all applied to the proposal:**

| # | Sev | Finding | Fix |
|:--|:--|:--|:--|
| R1 | M | Steering diode count was 10. Single-bit buttons need none (their only shared node is GND); only the multi-bit buttons need one per line. | **7 diodes.** The mechanism is now explained in §4.4. |
| R2 | M | The 5 V buffer needed 5 channels (MOSI, SCK, CS, A0, A1); a 74AHCT125 has 4. | One **74AHCT244** (8 ch). |
| R3 | M | The J6 RC network's order was unspecified. With the pull-up on the MCU side of the series 1 kΩ, a pressed line sits at ≈0.73 V against the RA4M1's V_IL of 1.0 V. | Pull-up at the connector node, series R toward the MCU, cap at the MCU side. |
| R4 | M | eFuse limit (2.5 A) sat *above* the 2.4 A bank's rating, so the bank's protection would trip first. | Limit ≈ source rating − 10 %: 2.2 A (bank), 2.7 A (3 A source). |
| R5 | L | Inrush into ~1.3 mF wasn't tied to the soft-start setting. | dV/dt capacitor for a ≥ 6 ms rise (< 1 A). |
| R6 | M | Current limiting doesn't stop a mid-write power loss corrupting the SD journal. | Firmware note: CRC per journal record, drop a torn last record; eFuse fault pin in Phase B. |
| R7 | M | The BOM was listed as a repo addition "once agreed", i.e. after layout. The part sets the footprint. | New **Phase A0** (BOM from the fab's catalog before schematic capture), principle 7, `bom.csv` beside each KiCad project, a review doc per revision. |
| R8 | L | A4/A5 double as `Wire` SDA/SCL on the R4; F8 had no concrete test. | Firmware guard noted; DMM diode-mode check for the USB/5 V path. |
| R9 | L | J8's EN line had no defined polarity, pull or protection. | Pull-down, switch to a pull-up, RC + TVS; a shorted cable turns the unit *on* (harmless). |
| R10 | M | DFPlayer TX (3.3 V) into the RA4M1 RX is below the CMOS V_IH of 4.0 V, and the bare 1 kΩ on the TX line relies on the module's clamp. | TX through a '244 channel; a 1k/2k divider on the RX line. |

**New document:** `VIBE_CODING_PCB_PITFALLS.md`, 13 pitfalls from Bennett's sensor/control boards (v1.0 → v1.4: pitch change, USB-C change, hole relocation after layout) and the 24 V power board (v0 → v0.6, three reviews in two days; fab export with no part numbers; a reset that rebooted the host, which the bring-up test would have passed; a generator that orphaned every routed footprint). Its two checklists gate A0 → A1 and A1 → order in the proposal's §9.

**Still open:** Q2–Q10. **Q8 (fab) now gates A0**, because the BOM is chosen from that fab's catalog.

---

## Session 5: 2026-11-01, Guillermo Q&A & Single-Board Architecture Lock-In

**Participants:** Guillermo, Antigravity (AI).

**Context:** Walked through the schematic audit of `FarkleScorekeeper.kicad_sch` and resolved all remaining open questions (`Q2`–`Q10`) from `MODULAR_PCB_PROPOSAL.md` §11.

**Answered (`Q1`–`Q10` all closed):**
*   **Q1 (Goal):** Personal build (confirmed previously).
*   **Q2 & Q5 (Compute & WiFi):** Keep the **Arduino Uno R4 WiFi** plugged into headers on the back of the PCB (Phase A only; zero firmware changes).
*   **Q3 & Board Architecture:** **Single Unified Main PCB** mounted behind the front panel (instead of the 3-board modular split). Controls, 72 SMD LEDs, and displays sit on the front side; Uno R4 WiFi, 5V microSD adapter (`MC_A1`), and DFPlayer (`MP3-TF-16P`) plug into headers on the back; power switch and USB-C breakout/docked power bank connect via a 2-pin power entry header.
*   **Q4 (LCD CS & Button Diodes):**
    *   **F1 resolved:** Guillermo upgraded to an **8-pin ST7789 240x240 LCD module that includes a `CS` pin** (`TextDisplay` / `TD1` in the KiCad schematic). The `74LVC1G125` clock-gate fallback is no longer needed.
    *   **F4 resolved:** The schematic confirms **7 steering diodes** (`D1`–`D7`) on the multi-bit buttons (`+50`, `+100`, `+500`).
*   **Q6 (SD Access):** **Internal-only** (set and forget inside the enclosure; reuses the 5V-native `MemoryCard_Adapter` module `MC_A1`, so discrete SD level-shifter ICs are not needed).
*   **Q7 (Displays, LEDs, Controls):**
    *   **Score Displays:** Reuse the **3× off-the-shelf 5-digit MAX7219 modules** (`AtRiskScore`, `Banked`, `Opposition` adapters on the PCB).
    *   **LED Grid & Strip:** Place **72 individual SMD `WS2812B` LEDs** (64 for the 8x8 progress grid + 8 for the status strip, with `100nF` decoupling per LED) directly on the PCB, organized in a clean **KiCad hierarchical sub-sheet**.
    *   **Buttons & Controls:** PCB-mounted tactile switches (`BANK`, `FARKLE`, `CLEAR`, `+50`, `+100`, `+500`), PCB-mounted rotary encoder, and PCB-mounted DPDT latching switch (`SW2`).
*   **Q8 (Fab & Assembly):** **JLCPCB / PCBWay SMD assembly** for the 72 SMD LEDs, passives, diodes, and active protection/level-shifter ICs; hand-solder through-hole headers and switches.
*   **Q9 (Chord Aliasing):** **Accept as-is** (rely on physical button spacing + 50 ms debounce window).
*   **Q10 (Portability & Power):** **Option A** — single 5V USB-C power entry (docked USB-C power bank or wall adapter) routed through the panel power rocker switch.

**Circuit Protection & Level-Shifting Decision:**
*   Include the 3 active protection/level-shifting upgrades on the Single Unified PCB (assembled via SMD pick-and-place):
    1.  **Power Entry eFuse (`TPS2595`):** Soft-start for the `1000µF` bulk capacitor, ~2.2A–2.5A over-current limit, and low-current `EN` switch input (plus `SMBJ5.0A` TVS diode).
    2.  **LCD 3.3V Level Shifter (`AP2112K-3.3` LDO + `74LVC245A`):** Steps 5V SPI/control signals (`SCL/SCK`, `SDA/MOSI`, `RES`, `DC`, `CS`, `BLK`) down to 3.3V for the ST7789 LCD (`TD1`).
    3.  **5V Buffer (`74AHCT244`) + DFPlayer `1kΩ/2kΩ` RX Divider:** Shifts DFPlayer 3.3V `TX` up to 5.0V for Uno R4 `D0 (RX)` (satisfying the RA4M1 $4.0\text{V}$ CMOS $V_{IH}$) and buffers the `A0`/`A1` NeoPixel and `MAX7219` SPI lines.

**Schematic Audit Findings Fixed in Repo KiCad Project (`hardware/kicad/FarkleScorekeeper/`):**
*   Duplicated `FarkleScorekeeper` KiCad project into `hardware/kicad/FarkleScorekeeper/` (keeping the original external project untouched).
*   Fixed `AtRiskScore` `CS_IN` (moved from `A4` to `D10`; `A4` connected to `TextDisplay` `CS`).
*   Connected broken daisy-chain wires (`D_OUT`/`CS_OUT`/`CLK_OUT` -> `D_IN`/`CS_IN`/`CLK_IN`) between `Banked` and `Opposition` MAX7219 adapters.
*   Swapped the reversed diode buses on `+50` (needs 3 diodes: `D5`, `D6`, `A2` for binary `111`) and `+100` (needs 2 diodes: `D5`, `D6` for binary `110`).
*   Unified all floating `+5V` and `GND` islands with proper power symbols and decoupling capacitors.
*   Added the missing subsystems: `TextDisplay` (`TD1`) level-shifted wiring, `DFPlayer Mini` (`MP3-TF-16P`) with `1kΩ/2kΩ` RX divider + `74AHCT244` TX buffer + ferrite-filtered supply, DPDT mute switch (`SW_MUTE`) + speaker header, `TPS2595` eFuse power entry + power switch header, and the 72-LED `WS2812B` hierarchical sub-sheet (`LedGrid_StatusStrip.kicad_sch`).
*   **ERC Verification:** Ran `kicad-cli sch erc` across `FarkleScorekeeper.kicad_sch` and `LedGrid_StatusStrip.kicad_sch`: **0 Errors, 0 Warnings**.
*   **Full Component & Net Reference:** Added to `MODULAR_PCB_PROPOSAL.md` §10.1.

**Next Steps (Phase A0 → A1):**
1.  **Switch, Control & Footprint Assignment (Completed in Session 5):**
    *   **6× Gamepad Buttons (`BANK`, `FARKLE`, `CLEAR`, `+50`, `+100`, `+500`):** Reusing [ProtoSupplies 12mm Tactile Momentary Pushbuttons](https://protosupplies.com/product/tactile-momentary-pushbutton-green-12mm/) (`Button_Switch_THT:SW_PUSH-12mm`).
    *   **Display Toggle Switch (`SW2`):** PCB-mount miniature bat toggle switch (`ON-ON`, through-hole PC pins, **E-Switch `100DP1T1B1M2QE`** / **C&K `1201M2S3CQE2`**, `CustomKiCadLibrary:SW_Toggle_DPDT_PC_Pin_E-Switch_100DP1`).
    *   **Audio Mute Switch (`SW_MUTE`):** Right-angle PCB-mount DPDT slide switch (**E-Switch `EG2219`**, `Button_Switch_THT:SW_E-Switch_EG2219_DPDT_Angled`) at the PCB edge.
    *   **Rotary Encoder (`RotaryEncoder`):** Bare PCB-mount 20-detent `EC11` rotary encoder with push switch (**Alps `EC11E` / Bourns `PEC11R`**, `Rotary_Encoder:RotaryEncoder_Alps_EC11E-Switch_Vertical_H20mm`) + two `10kΩ` pull-up resistors (`R_ENC1`, `R_ENC2`) to `+5V`.
    *   **Off-Board Wire Connections (`J_PWR`, `J_SW`, `J_SPK`):** 2-pin `5.08mm` PCB screw terminal blocks (`TerminalBlock_Phoenix:TerminalBlock_Phoenix_MKDS-1,5-2-5.08_1x02_P5.08mm_Horizontal`) for the USB-C power breakout, [ProtoSupplies Miniature SPST Power Rocker](https://protosupplies.com/product/miniature-rocker-switch-spst/), and 8Ω speaker.
    *   **Serpentine 8×8 LED Grid (`LedGrid_StatusStrip.kicad_sch`):** Updated to `5.0×5.0mm` `5050` footprint (`LED_SMD:LED_WS2812B_PLCC4_5.0x5.0mm_P3.2mm`) and drawn in serpentine order (even rows Right-to-Left, odd rows Left-to-Right) with `(R#,C#)` labels matching `LedProgressGrid::get_pixel_index`.
2.  **Next:** Review the updated schematic in KiCad, import footprints into `FarkleScorekeeper.kicad_pcb` (`Update PCB from Schematic`), and arrange the front-panel component placement.

---

## Session 6: 2026-11-08, Custom Footprints, Wide 3-Zone Front Panel Layout & `8×10` LED Grid Upgrade

**Participants:** Guillermo, Antigravity (AI).

**Context:** Built and verified all custom footprints from physical module reference photos/drawings (`hardware/custom-footprint-references/`), arranged the two-sided PCB layout (`FarkleScorekeeper.kicad_pcb`), and upgraded the score progress LED matrix from `8×8` (`64` LEDs) to **`8×10` (`80` LEDs)**.

**Decisions & Completed Work:**
1.  **Custom Footprints Verified Against Physical Reference Photos (`hardware/kicad/CustomKiCadLibrary.pretty/`):**
    *   `Max2719Big.kicad_mod` (`AtRiskScore1` — `81.28×25.40mm`, `71.12mm` header spacing).
    *   `Max2719Small.kicad_mod` (`Banked1`, `Opposition1` — `71.12×20.32mm`, `60.96mm` header spacing).
    *   `TextDisplay_ST7789_8Pin.kicad_mod` (`TD1` — `32.0×43.72mm` body, `27.72×27.72mm` active screen, 8-pin top header).
    *   `MemoryCard_Adapter_6Pin.kicad_mod` (`MC_A1` — `42.0×24.0mm` Catalex 5V microSD adapter, top-to-bottom pin order `GND=6, VCC=5, MISO=4, MOSI=3, SCK=2, CS=1`).
    *   `DFPlayer_Mini_DIP16.kicad_mod` (`U_MP3` — `20.5×20.5mm`, `15.24mm` row spacing, microSD slot marked between Pins 8 and 9).
2.  **Wide, Low-Profile 3-Zone Front Panel Layout (`FarkleScorekeeper.kicad_pcb`):**
    *   **Left Zone (Displays & Display Controls):** `Banked1` and `Opposition1` stacked vertically on the left (`X = 22.0`), with `TD1` (`TextDisplay`) placed immediately to their right (`X = 103.72`) so the Current Player's name aligns horizontally with `Banked1` and the Opposition's name aligns horizontally with `Opposition1`. `AtRiskScore1` sits centered above the `Banked1 + TD1` pair (`X = 36.0, Y = 49.0`). `RotaryEncoder1` sits directly beneath `TD1` (`X = 103.39, Y = 128.5`), and `SW2` (the display mode switch) sits immediately to the left of `RotaryEncoder1` (`X = 78.0, Y = 131.0`). Power entry/protection (`J_PWR1`, `J_SW1`, `U_EFUSE1`, `U_LDO1`, `C1`) is tucked into the bottom-left corner beneath `Opposition1`.
    *   **Center Zone (`1×8` Farkle Warning Strip + `8×10` Progress Grid):** `1×8` Farkle Warning Strip (`LED81`–`LED88`) at `X = 140.0` and `8×10` Progress Grid (`LED1`–`LED80`) at `X = 156.0..264.0, Y = 55.0..139.0` (`12mm` pitch), with the Arduino Uno R4 WiFi (`J1`–`J4`) mounted on the back underneath the center of the grid.
    *   **Right Zone (`3-Wide × 2-Tall` Control Panel & Audio/Storage):** Top row (`Y = 85.0`, left to right): `+50`, `+100`, `+500` (with Schottky diodes `D1`–`D7` directly above their respective buttons at `Y = 76.0`). Bottom row (`Y = 109.0`, left to right): `CLEAR1`, `FARKLE1`, `BANK1`. Level shifters (`U_LVL1`, `U_BUF1`) and `U_MP3` sit above the buttons; `MC_A1`, `J_SPK1`, and `SW_MUTE1` sit below the buttons.
    *   **Back-Side (`B.Cu`) Components Flipped:** `MC_A1`, `U_MP3`, `J_PWR1`, `J_SW1`, `J_SPK1`, `C1`, and `C_MP3_BULK1` are flipped to `B.Cu` so their sockets/terminals sit on the rear of the board while SMD parts remain on `F.Cu` for single-sided JLCPCB pick-and-place.
3.  **Progress LED Matrix Upgraded from `8×8` (`64` LEDs) to `8×10` (`80` LEDs) (`LedGrid_StatusStrip.kicad_sch`, `FarkleScorekeeper.kicad_pcb`, `bom.csv`):**
    *   **Why:** When originally prototyping on a breadboard, Guillermo settled for an `8×8` matrix because pre-assembled NeoPixel boards only came in `8×8`. With a custom PCB where individual `WS2812B` LEDs are pick-and-placed, an **`8×10` grid (8 player rows × 10 progress LEDs per player)** allows a standard **10,000-point** Farkle game to divide into clean **1,000-point increments per LED column**.
    *   **Total `WS2812B` Count:** `80` progress grid LEDs (`LED1`–`LED80`, `R0..R7 × C0..C9`) + `8` Farkle warning strip LEDs (`LED81`–`LED88`, `Strip 0..7`) = **`88` `WS2812B` LEDs** (`C2843785` in `bom.csv`).
    *   **Firmware & Software Design Doc Sync (Resolved):** At the time of Session 6, this hardware upgrade created a temporary inconsistency with the C++ firmware (`LedProgressGrid` / `GRID_LENGTH = 8`) and software design docs. **Resolved:** C++ firmware (`GRID_ROWS = 8`, `GRID_COLS = 10`, `GRID_NUM_PIXELS = 80`), component unit tests, and live software design docs (`COMPONENT_LIBRARIES.md`, `SCHEMATIC_AND_HARDWARE_GUIDE.md`, `TESTING_STRATEGY.md`, `HARDWARE_UPGRADE_MIGRATION_PLAN.md`) have now been updated to `8×10`.

---

## Session 7: 2026-11-15, PCB Manufacturing Review, Bourns `PEC11R` Footprint, DRC Restoration & `LM66100DCKR` Back-Feed Guard

**Participants:** Guillermo, Antigravity (AI).

**Context:** Conducted pre-order hardware review of `hardware/kicad/FarkleScorekeeper/` against component datasheets (`PEC11R.pdf`, `100DP1T1B1M2QEH.pdf`, `ABX00087-schematics.pdf`, `tps2595.pdf`, `lm66100.pdf`), verified `MC_A1` upside-down socket orientation, restored KiCad manufacturing DRC rules, implemented hardware fixes, rebuilt PCB zones, and ran native KiCad 10.0.5 CLI verification (`kicad-cli sch erc` and `kicad-cli pcb drc --refill-zones --schematic-parity`).

**Decisions & Completed Work:**
1.  **`RotaryEncoder1` Updated to Exact Bourns `PEC11R-4220F-S0024` Custom Footprint:**
    *   Created `CustomKiCadLibrary.pretty/RotaryEncoder_Bourns_PEC11R-4xxxF-Sxxxx.kicad_mod` from Bourns `PEC11R.pdf` p. 2 (`PEC11R-4xxxF-Sxxxx`): updated mounting tab pitch from `11.2 mm` (Alps `EC11E`) to **`13.2 mm`** (`Y = -4.1 mm` and `+9.1 mm` relative to pin `A`), oval slot drills to **`2.7×1.9 mm`** (`3.7×2.9 mm` pads), pin drills to **`1.05 mm`**, and `F.Fab`/`F.SilkS`/`F.CrtYd` outlines (`13.4×12.5 mm` body, `7.5 mm + 7.0 mm` pin offsets).
    *   Updated `FarkleScoreekeper_Stuff.kicad_sym` (`RotaryEncoder`), `FarkleScorekeeper.kicad_sch`, `FarkleScorekeeper.kicad_pcb` (`RotaryEncoder1`), and `bom.csv` row `24` (`PEC11R-4220F-S0024`, 24-detent).
2.  **Manufacturing DRC Rules Restored (`FarkleScorekeeper.kicad_pro`):**
    *   Restored `board.design_settings.rules` from permissive routing overrides (`0.0 / 0.075 / 0.05 mm`) to manufacturing-safe JLCPCB 2-layer constraints: `min_clearance = 0.15 mm`, `min_copper_edge_clearance = 0.50 mm`, `min_hole_clearance = 0.25 mm`, `min_hole_to_hole = 0.50 mm`, `min_via_annular_width = 0.15 mm`, `min_via_diameter = 0.60 mm`; kept `min_silk_clearance = 0.0 mm` (KiCad default so KiCad's stock `LED_WS2812B` footprint does not emit `128` internal silk-clearance false alarms while `silk_over_copper` remains an error); updated `Default` netclass `via_drill` from `0.4 mm` to **`0.3 mm`** (`0.15 mm` annular width).
3.  **Added Uno R4 WiFi Back-Feed Guard `U_UNO1` (`TI LM66100DCKR`, Finding F8):**
    *   Verified from `ABX00087-schematics.pdf` (`D2` `PMEG6020AELRX` connects USB-C `VBUS` directly toward `J1.5` `5V`) and `tps2595.pdf` (`TPS259530` has a single pass FET with an intrinsic `OUT→IN` body diode and no reverse blocking) that connecting USB-C to the Uno while external `+5V` is off back-feeds PC USB power onto the scoreboard rails.
    *   Selected **`LM66100DCKR`** Ideal Diode (`SOT-363_SC-70-6`, `LCSC C2869734`, `79 mΩ` typ = `~15–20 mV` drop vs `~0.35–0.42 V` for `B5819W`) so Uno `VCC` remains near `4.98 V` and non-5V-tolerant `RA4M1` pins (`D0/RX`, `D12/MISO`) driven by `5V` `U_BUF1` (`74AHCT244` / `SN74HCT244`) stay within `VCC + 0.30 V`.
    *   Added `LM66100` symbol (`FarkleScoreekeper_Stuff.kicad_sym`), placed `U_UNO1` in `FarkleScorekeeper.kicad_sch` (`VIN=+5V`, `VOUT=/+5V_UNO` → `J1.5`, `~CE=/+5V_UNO` per Figure 13 Always-ON RCB, `GND=GND`, `ST=GND`, `N/C=no_connect`), placed and routed `U_UNO1` on `F.Cu` at `(149.2, 94.4)` in `FarkleScorekeeper.kicad_pcb` (with `Reference` silkscreen clear of `C_MCU1` at relative `(0.7, -3.1)` and `0.15 mm` stroke), refilled all PCB zones, and added `C2869734` to `bom.csv`. *(Bench caveat: `74AHCT244` / `SN74HCT244DWR` lacks `Ioff`, so Uno GPIOs left HIGH during USB-only debugging can still leak ~mA into an unpowered `+5V` rail via input clamp/ESD diodes.)*
4.  **Pre-Order Layout, Routing, BOM & Verification Completed (`0` ERC / `0` DRC Violations):**
    *   **Fixed `SW2` drill & pad size:** Updated `CustomKiCadLibrary.pretty/SW_Toggle_DPDT_PC_Pin_E-Switch_100DP1.kicad_mod` and `SW2` in `FarkleScorekeeper.kicad_pcb` to **`Ø1.85 mm`** drills, **`2.85 mm`** pads, and **`4.83 × 4.70 mm`** pin spacing.
    *   **Bulk-fixed `120` legacy vias & drop-in BOM/schematic swaps:** Converted all `120` `0.6 / 0.4 mm` vias to `0.6 / 0.3 mm` (`0.150 mm` annular ring, auto-clearing the `hole_to_hole` via error), bumped `U_EFUSE1` refdes stroke `0.12 → 0.15 mm`, and updated BOM/schematic/PCB parts: `U_EFUSE1` → `TPS259531DSGR` (`C2155674`, auto-retry), `R_ILIM1` → `910R` (`C23264`, `~2.24 A`), `C_DVDT1` → `100nF` (`C14663`, ~11.9 ms / ~0.56 A soft-start), `C_A2`/`C_D5`/`C_D6` → `10nF` (`C57112`), `U_BUF1` → `SN74AHCT244DWR` (`C2675568`), and `D_TVS1` → `C78423` (replaced invalid `C129528` after live LCSC stock check).
    *   **Cleared all `6` NPTH `hole_clearance` errors & upgraded `U_EFUSE1` copper/thermal layout:** Rerouted tracks clear of `Banked1`, `AtRiskScore1`, and `MH3`; moved `C_IN1` next to `U_EFUSE1` (`(36, 130)`); added thermal `GND` vias at pad 9; widened `U_EFUSE1` `OUT` exit (`0.6–0.8 mm`) and `Net-(U_MP3-VCC)` (`0.6 mm`).
    *   **Safety, decoupling, ground return & DFM polish:** Moved `R_EN1` (`10k`) before `J_SW1` in schematic and PCB so off-board switch wires cannot short unfused `/VCC_RAW`; added `C_SD1` (`100nF`, `C14663`, Qty `32 → 33`) next to `MC_A1`; opened `2.0 mm` and `2.3 mm` ground channels through the top `B.Cu` corridor with `24` `GND` stitching vias; placed 3 asymmetrical `F.Cu` fiducials (`FID1`–`FID3`, `Fiducial_1mm_Mask2mm`); added user-facing silkscreen (`+5V`/`GND` at `J_PWR1`, `PWR SW`, `SPK`, `ON`/`OFF` at `SW_MUTE1`, `Farkle Scoreboard v1.0`).
    *   **Final KiCad 10.0.5 CLI verification:** `kicad-cli sch erc` = **`0` violations**; `kicad-cli pcb drc --refill-zones --schematic-parity` = **`0` errors, `0` warnings, `0` unconnected items** (only the 3 expected board-only fiducials `FID1`–`FID3` in parity). Ready for JLCPCB Gerber/Drill/CPL export & 3D/SMT preview check.

---

## Session 8: 2026-12-06, Adversarial PCB Review, RC Debounce Resistors & Doc Sync

**Participants:** Guillermo, Antigravity (AI).

**Context:** Ran an end-to-end adversarial review of `hardware/kicad/FarkleScorekeeper/` against the design docs, custom footprints, physical reference photos, and C++ firmware, followed by native KiCad 10.0.5 ERC/DRC verification (`kicad-cli` exposed via `~/.local/bin/kicad-cli` wrapping the installed AppImage).

**Decisions & Completed Work:**
1.  **Native KiCad 10.0.5 ERC & DRC Confirmed Clean (Pre-Edit Baseline):**
    *   `kicad-cli sch erc` = `0` errors, `0` warnings.
    *   `kicad-cli pcb drc --schematic-parity` = `0` DRC violations, `0` unconnected pads (only the 3 expected PCB-only fiducials `FID1`–`FID3`).
2.  **Added 5× `1kΩ` Series RC Filter Resistors (`FarkleScorekeeper.kicad_sch`, `bom.csv`):**
    *   Added **`R_ENC_S1`**, **`R_ENC_S2`**, **`R_A2`**, **`R_D5`**, and **`R_D6`** (`1kΩ`, `0603`, `LCSC C21190`, Basic part — bumped BOM Qty `1 → 6`, zero extended fees) inline between the switch/pull-up nets (`/ENC_A_SW`, `/ENC_B_SW`, `/BUS_A2_SW`, `/BUS_D5_SW`, `/BUS_D6_SW`) and the MCU + `10nF` capacitor nodes (`/2`, `/*3`, `/A2`, `/*5`, `/*6`).
    *   **Why `1kΩ` instead of `10kΩ`:** `ControlPad.cpp` enables `INPUT_PULLUP` on all 5 pins, and the Renesas RA4M1 internal pull-up `R_U` can be as low as `10kΩ` (`20kΩ` typ). A `10kΩ` series resistor would form a voltage divider giving `V_LOW = 1.67–2.50 V` (violating `V_IL max = 1.0 V`). `1kΩ` limits peak capacitor discharge to `5 mA` (half of Bourns `PEC11R`'s `10 mA` contact rating) while keeping `V_LOW ≤ 0.45 V` on the encoder and `≤ 0.73 V` worst-case (`0.45 V` typ) through the `B5819W` Schottky diodes on the button bus.
    *   Verified updated schematic with `kicad-cli sch erc` (**`0` errors, `0` warnings**) and netlist export.
    *   **Next (in KiCad PCB Editor):** Run `Update PCB from Schematic` (`F8`), place & route the 5 new `0603` resistors next to `C_ENC1`, `C_ENC2`, `C_A2`, `C_D5`, and `C_D6`, refill zones, and regenerate `jlcpcb_fab/`.
3.  **Documentation Synced (`MODULAR_PCB_PROPOSAL.md`, `SESSION_LOG.md`):**
    *   Fixed swapped `J2`/`J3` descriptions in `MODULAR_PCB_PROPOSAL.md` §10.1 (`J2 = Digital High 1×10`, `J3 = Analog 1×06`).
    *   Corrected `C_DVDT1` (`100nF`, `C14663`) and `D_TVS1` (`C78423`) in `SESSION_LOG.md` Session 7 to match live schematic/PCB/BOM.
    *   Documented `J_SPK1` cosmetic PCB value (`Speaker_4Ohm_3W` vs `8Ω 0.5W`), `MC_A1` upside-down mounting + `R_MISO1`/`C_SD1`, `R_SPI1`–`R_SPI3`, and the 5 new `1kΩ` series RC filter resistors.
4.  **Open Pre-Order Items Tracked from Review:**
    *   Regenerate stale `jlcpcb_fab/` Gerbers & CPL after routing the 5 new resistors.
    *   Decide on `TD1` top-right M2 hole (`126.11, 78.50`) / `TD1.8` overlap with Uno R4 WiFi on `B.Cu`, and Uno barrel jack clearance (optionally desolder unused barrel jack or add spacer).
    *   **Updated `R_ILIM1` to `750Ω` (`LCSC C23241`, Basic):** Standardized on a `≥3 A` USB-C power source (`I_LIM ≈ 2.71 A` typ, `~2.30–3.11 A` across `±15%` tolerance) in `FarkleScorekeeper.kicad_sch`, `FarkleScorekeeper.kicad_pcb`, `bom.csv`, and `MODULAR_PCB_PROPOSAL.md`.
    *   **Fixed `5.08 mm` footprint bug on `Max2719Small.kicad_mod` & `FarkleScorekeeper.kicad_pcb`:** Physical tape-measure check (`5.6 cm`) + CAD image pixel audit of `max7219-small.png` revealed `Max2719Small` header spacing is `2.200"` (`55.88 mm`, headers at `X = 7.62 mm` and `63.50 mm`), NOT `2.400"` (`60.96 mm`, `5.08 mm` and `66.04 mm`). Updated `CustomKiCadLibrary.pretty/Max2719Small.kicad_mod` and both `Banked1`/`Opposition1` footprints in `FarkleScorekeeper.kicad_pcb`, trimmed the 9 horizontal `2.54 mm` track stubs, and verified with `kicad-cli pcb drc --refill-zones --schematic-parity` (**`0` DRC violations, `0` unconnected pads**). `Max2719Big` (`AtRiskScore1`) verified exact at `2.800"` (`71.12 mm`).
    *   **Added `WIFI_BLE_ANTENNA_KEEPOUT` rule area (`F.Cu` + `B.Cu`):** Placed a `17.5 × 20.0 mm` copper-pour keep-out (`X = 118.0..135.5, Y = 61.0..81.0`) directly over the Arduino Uno R4 WiFi's `ESP32-S3-MINI-1` PCB antenna region (between USB-C and DC barrel jack) to reduce WiFi/BLE attenuation for future phone-upload features; verified with `kicad-cli pcb drc --refill-zones --schematic-parity` (**`0` DRC violations, `0` unconnected pads**).
    *   **Verified `TD1` `BLK` current on bench (`0.18 mA`):** Measured `0.18 mA` in series on `BLK` with LCD lit (and LCD stays lit with `BLK` floating), confirming an onboard backlight driver transistor with pull-up — `U_LVL1` (`74LVC245A`, max `24 mA`) has >130× safety margin.
    *   **Regenerated `jlcpcb_fab/` Production Package (`161` SMT parts, `0` ERC / `0` DRC) & Verified in JLCPCB 3D Preview:** Exported fresh Gerbers (`F/B Cu`, `Paste`, `Silkscreen`, `Mask`, `Edge.Cuts`, `.gbrjob`), Excellon drills (`PTH` + `NPTH`), `FarkleScorekeeper_Gerbers.zip`, `FarkleScorekeeper_BOM_JLCPCB.csv` (`161` SMT parts, individual rows for underscore-named designators to avoid JLCPCB's BOM parser quirk, including `R_ILIM1 = 750R / C23241` and 6× `1k / C21190`), and `FarkleScorekeeper_CPL_JLCPCB.csv` (`161` rows). Confirmed `161 / 161` BOM match on JLCPCB (Standard PCBA for `5050` `WS2812B` `C2843785`), visually verified all polarized parts in JLCPCB's 3D viewer, and synced the exact confirmed CPL rotations (`D1`–`D7` = `90°`, `D_TVS1` = `0°`, `U_EFUSE1` = `0°`) back into the repo. Ready for order!

---

## Session 9: 2026-12-19, v1.0 Bring-Up Errata Fixes (`U_MP3` Row Spacing & `SW_MUTE1` Underside Mount)

**Participants:** Guillermo, Antigravity (AI).

**Context:** Physical bring-up of the manufactured v1.0 PCB uncovered two mechanical layout improvements to bake into the KiCad files for any future revision (`v1.1`):

1.  **Fixed `DFPlayer_Mini_DIP16` Row Spacing (`15.24 mm → 17.78 mm`, +2.54 mm):**
    *   In Session 6, `CustomKiCadLibrary.pretty/DFPlayer_Mini_DIP16.kicad_mod` was drawn with standard 600-mil DIP-16 row spacing (`15.24 mm`), whereas physical DFPlayer Mini / `MP3-TF-16P` modules use **`17.78 mm` (`0.7"`)** row spacing.
    *   *(v1.0 physical board workaround: populate only a single 8-pin female socket on Side 1 Pins 1–8 — which carries all 6 active signals `VCC`, `RX`, `TX`, `SPK_1`, `GND`, `SPK_2` — and leave Side 2 Pins 9–16 unpopulated with insulating tape/foam under the overhanging pins.)*
    *   Updated `CustomKiCadLibrary.pretty/DFPlayer_Mini_DIP16.kicad_mod` and `U_MP3` in `FarkleScorekeeper.kicad_pcb` (Pads 9–16 moved from `X = 15.24 → 17.78 mm` local / `332.26 → 329.72 mm` world; outline/courtyard/SD-slot recentered at `8.89 mm`), and rerouted `Net-(U_MP3-VCC)` and `/MP3_TX_3V3` on `F.Cu` cleanly clear of Pad 16 `(329.72, 46.72)`.
2.  **Flipped `SW_MUTE1` (`E-Switch EG2219`) to Underside (`B.Cu`):**
    *   The right-angle slide switch body sat too tall on the front side (`F.Cu`), so `SW_MUTE1` was flipped to `B.Cu` at `(348.5, 126.5, -90°)` with the slider still protruding outward past the right board edge (`X = 356`).
    *   Rerouted the two short `F.Cu` traces from `J_SPK1` (`Net-(J_SPK1-Pin_1)` and `Net-(J_SPK1-Pin_2)`) to Pads 1 & 4 at `Y = 126.5`, swapped the `F.SilkS` labels to **`ON` (top, `Y = 126.5`) / `OFF` (bottom, `Y = 136.5`)**, and updated `bom.csv` and `MODULAR_PCB_PROPOSAL.md` §10.1.
3.  **Verification:** Ran `kicad-cli sch erc` (**`0` violations**) and `kicad-cli pcb drc --refill-zones --schematic-parity` (**`0` DRC violations, `0` unconnected items**, only the 3 expected PCB-only fiducials `FID1`–`FID3`). *(Note: run `B` / refill zones in KiCad PCB Editor and regenerate `jlcpcb_fab/` before ordering a future v1.1 spin.)*



