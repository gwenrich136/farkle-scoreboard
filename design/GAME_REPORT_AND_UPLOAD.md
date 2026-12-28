> **Scope:** Defines the end-to-end architecture for exporting completed Farkle games via Pure Data QR codes and generating interactive, standalone game reports.
> **Status:** **LIVE DESIGN SPEC** — Approved architecture; ready for Milestone 1 (`web/` static app + synthetic fixtures) and Milestone 2 (64-bit `journal.bin` upgrade + IRL QR density verification).

# Game Report & Pure Data QR Upload Design

## 1. Overview & Design Principles

The Farkle Scoreboard records every turn of a game onto its microSD card (`meta.jsn` + `journal.bin`). When a game finishes—or when players revisit an archived game (Issue `#191`)—they should be able to scan the board with any phone and immediately open a rich, shareable **Game Report** featuring a traditional scoresheet, score-over-time graph, per-player analytics, and fun post-game awards.

### Core Principles
1. **Zero-Config, Offline-First Hardware Transfer:** No Wi-Fi passwords, no Bluetooth pairing (which iOS Safari does not support via Web Bluetooth), and no per-household network setup. The scoreboard encodes the game directly into a **Pure Data QR code** rendered on the `240×240` ST7789 IPS display (`TextDisplayV2`).
2. **Board-Variant Agnostic (No Radio Required):** Because transfer relies solely on `MemoryCard` and `TextDisplayV2`—with zero Wi-Fi/BLE dependencies—the exact same firmware runs unchanged across the **Arduino Uno R4** family (WiFi or cheaper non-WiFi drop-in replacements), future compact **travel edition** boards (Issue `#192`), or any future 32-bit microcontroller without paying for unused wireless hardware.
3. **Standalone & Stateless Reports:** Each report is completely self-contained inside the URL `#fragment` (`https://<domain>/#G1:<payload>`). Sharing a game in a family group chat requires **no database, no user accounts, and no persistent league/leaderboard tracking**.
4. **Modern Editorial / Classic Notebook Aesthetic:** Clean, high-craft light-mode UI rooted in a classic pen-and-paper scorecard—elevated with modern interactive charts, tap-to-inspect cells, readable player-color ink harmonization, and one-tap PDF / PNG / link exports.
5. **Phased Delivery:**
   * **Phase 1 (Static):** 100% client-side web app (`web/`) with deterministic stats, an extensible Awards Registry, and a `/demo` fixture harness—built and verified with synthetic data before wiring into the redesigned Post-Game firmware.
   * **Phase 2 (Optional LLM Layer):** A thin, stateless serverless endpoint that turns verified stats into fresh custom awards & a short recap, cached by payload hash so every recipient of a shared link sees identical results.

---

## 2. End-to-End System Architecture

```mermaid
flowchart TD
    subgraph Board["Farkle Scoreboard (Uno R4 / Compact Travel MCU)"]
        SD["SD Card (meta.jsn + 64-bit journal.bin)"]
        ENC["GameReportEncoder (Bit-Pack + CRC-8 + Base32 + Pagination)"]
        LCD["TextDisplayV2 (240x240 ST7789 QR Code)"]
        SD --> ENC --> LCD
    end

    CAM["Phone Camera (iOS / Android)"]
    LCD -->|"Scan QR (1 page, or 2+ pages via dial)"| CAM

    subgraph WebApp["Static Web App (web/) — Phase 1"]
        STITCH["Multi-QR Stitcher (if #P1: chunked)"]
        DEC["Wire Decoder + CRC-8 Verify + Rule Replay"]
        STATS["Deterministic Analytics + Hue-to-Ink"]
        AWARDS["Pluggable Awards Registry (4-6 top awards)"]
        UI["Interactive Report (Scoresheet, Graph, Stats, Awards)"]
        EXP["Exports: Share Link | Print/PDF | Recap PNG"]

        STITCH --> DEC --> STATS --> AWARDS --> UI --> EXP
    end

    CAM -->|"https://domain/#G1:... or #P1:..."| STITCH

    subgraph Phase2["Phase 2: Optional Stateless LLM Layer"]
        WORKER["Serverless Endpoint (POST /api/awards)"]
        KV["KV Cache (key = sha256 payload, 30d TTL)"]
        LLM["LLM API (Custom Titles + Recap)"]
        WORKER <--> KV
        WORKER --> LLM
    end

    STATS -.->|"Verified GameStatsDigest JSON"| WORKER
    WORKER -.->|"Cached Custom Awards (fallback to static)"| UI
```

### Repository Structure
The web application lives inside this repository under `web/` (alongside `src/farkle/`). Co-locating both codebases guarantees the TypeScript wire decoder stays version-locked with the C++ `GameReportEncoder` and allows both test suites to verify identical shared binary test vectors.

```text
farkle-scoreboard/
├── design/                  # Live design specs (including this file)
├── src/farkle/              # Embedded C++ firmware (PlatformIO)
└── web/                     # Standalone static report web app (Vite + TypeScript)
    ├── shared/              # Cross-language test vectors (fixtures + expected Base32/CRC-8)
    ├── src/
    │   ├── codec/           # Bit-packer, Base32, CRC-8, multi-QR chunk stitcher
    │   ├── engine/          # Deterministic Farkle replay, per-player stats, distributions
    │   ├── awards/          # Extensible Awards Registry & selection/ranking logic
    │   ├── theme/           # Hue-to-Ink OKLCH color harmonizer
    │   ├── components/      # Scorecard, ScoreGraph, PlayerStats, AwardCards, ExportBar
    │   └── demo/            # Synthetic game fixtures & QR density preview tool (/demo)
    └── workers/             # (Phase 2) Stateless Cloudflare Worker + KV LLM endpoint
```

---

## 3. Firmware Storage Upgrade: 64-Bit `TurnRecord` (`journal.bin` v2)

To capture unbanked points lost on a Farkle (enabling awards like *Icarus* and *Left on the Table*) while reserving ample room for future extensibility, `journal.bin` upgrades from **32-bit (`uint32_t`)** to **64-bit (`uint64_t`)** fixed-width records (8 bytes per turn).

> **Prototyping Note:** Because the project is still in early prototyping, backwards compatibility with legacy 32-bit `journal.bin` files is intentionally omitted. Existing SD card game folders will be wiped when upgrading firmware to the 64-bit record format.

### 3.1 64-Bit `TurnRecord` Bit-Packing Layout (Byte-Aligned Upper Word)

Aligning `lostAtRisk` to bits **`32–47`** (Bytes 4–5) keeps the lower 32-bit word (`0–31`) bit-for-bit identical to v1, places `lostAtRisk` on a clean 16-bit word boundary (zero cross-word bit-shifting on 32-bit MCUs: `(uint16_t)(record >> 32)`), and leaves two cleanly aligned reserved regions (`28–31` for future 1-bit flags and `48–63` for a future 16-bit value).

| Bits | Width | Field | Type / Range | Description |
| :--- | :--- | :--- | :--- | :--- |
| **`0–19`** | 20 | **`score`** | `0–1,048,575` | Player's literal cumulative banked score at end of turn. |
| **`20–23`** | 4 | **`playerIndex`** | `0–15` | 0-based index of the player who took this turn. |
| **`24–25`** | 2 | **`farkleCount`** | `0–2` | Consecutive farkles at end of turn (resets to `0` on bank or 3rd-farkle penalty). |
| **`26`** | 1 | **`finalRound`** | `0 / 1` | `1` if the Final Round has been triggered on or before this turn. |
| **`27`** | 1 | **`penalty`** | `0 / 1` | `1` if this turn triggered the 3rd-consecutive-farkle `-1,000` penalty. |
| **`28–31`** | 4 | **`reservedFlags`** | `0` | **Explicitly zeroed** — reserved for future per-turn boolean flags. |
| **`32–47`** | 16 | **`lostAtRisk`** | `0–65,535` | Unbanked `atRiskScore` lost on a Farkle turn (standard or penalty). Always `0` on a banked turn. |
| **`48–63`** | 16 | **`reserved`** | `0` | **Explicitly zeroed** — byte-aligned upper 16 bits reserved for future extensibility (turn duration is intentionally *not* logged). |

### 3.2 Firmware Capture Contract
1. **`GameState` (`src/farkle/include/GameState.h`):** Add transient field `int lostAtRiskThisTurn = 0;` (reset in `GameState::reset()` and after logging in `EndOfTurnPhase`, mirroring `penaltyAppliedThisTurn`).
2. **`FarklingPhase::onEnter()`:** Capture `state.lostAtRiskThisTurn = state.atRiskScore;` before the drain animation reduces `atRiskScore` to `0`.
3. **`PenaltyFarklingPhase::onEnter()`:** Capture `state.lostAtRiskThisTurn = state.atRiskScore;` **before** `state.atRiskScore` is overwritten with `-min(1000, player.score)`.
4. **`EndOfTurnPhase::onUpdate()`:** Pass `state.lostAtRiskThisTurn` into `TurnRecord::pack(...)`, append the 8-byte record via `MemoryCard::appendTurnRecord(uint64_t)`, and reset `state.lostAtRiskThisTurn = 0;`.
5. **`MemoryCard` (`MemoryCard.h` / `MemoryCard.cpp`):** Update record read/write/seek/truncate operations from `sizeof(uint32_t)` (4 bytes) to `sizeof(uint64_t)` (8 bytes).

---

## 4. Pure Data QR Wire Format & Pagination Protocol

### 4.1 Display Geometry & Density Ceiling (`240×240` ST7789 IPS)

QR codes are rendered in pure black modules on a pure white `240×240` canvas using **Error Correction Level L** (7% recovery—ideal for a clean, backlit IPS screen with zero print smudge) and an integer pixel-per-module scale to eliminate aliasing.

| QR Version | Modules | Scale on `240×240` | Quiet Zone (each side) | Alphanumeric Chars (ECC-L) | Usable Raw Payload (after ~22-char URL prefix) | Typical Farkle Capacity (~6.2 bits/turn) |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **V6** | 41×41 | **5×5 px** (205 px) | 17 px | 195 | ~108 bytes | ~60–75 turns (typical 4-player game) |
| **V10** | 57×57 | **4×4 px** (228 px) | 6 px | 395 | ~227 bytes | ~185–200 turns (large 6–8 player game) |
| **V14** | 73×73 | **3×3 px** (219 px) | 10 px | 666 | ~397 bytes | ~360–400 turns (marathon 8-player game) |

* **Configurable Ceiling:** `#define QR_MAX_VERSION 14` is the initial target ceiling before splitting into multiple QR pages. During Milestone 2, we will run an **IRL phone scan test** on the physical ST7789 screen comparing V10 vs. V14 across iOS and Android cameras. If V14 proves finicky in dim lighting, lowering `QR_MAX_VERSION` to `10` (or `12`) requires changing a single constant with zero wire-format changes.
* **Encoding Efficiency (Mixed-Mode QR):**
  * Segment 1 (Byte mode): lowercase URL prefix `https://<domain>/#` (~18–22 bytes).
  * Segment 2 (Alphanumeric mode, 5.5 bits/char): uppercase tag + unpadded RFC 4648 **Base32** (`A-Z`, `2-7`), which yields **~18% more byte capacity** than Base64url in Byte mode and requires only simple bit-shifts in C++.
  * *Domain tip:* Registering a short domain (ideally `≤ 12` characters) directly increases single-QR turn capacity.

### 4.2 Binary Payload Specification (`v1`)

The wire payload omits everything that can be deterministically derived from Farkle rules:
* Players rotate strictly in round-robin order (`turnIndex % playerCount`).
* Player hues derive from `firstPlayerHue` via `IRRATIONAL_RATIO_JUMP` (`40698`, mod `65536`).
* Consecutive farkle counts, `-1,000` penalties (3rd consecutive farkle while `banked > 0`), "No Harm, No Foul" at `0` banked, and the Final Round trigger (`score >= targetScore`) are deterministically replayed from `targetScore` and the turn stream.

#### Byte-Aligned Header
| Offset | Size | Field | Encoding |
| :--- | :--- | :--- | :--- |
| `0` | 1 byte | `formatVersion` | `0x01` (`uint8`) |
| `1` | 1 byte | `flags` | Bit `0`: `hasLostAtRisk` (`1` in v1); Bit `1`: `perPlayerHues` (`0` = derived from `firstPlayerHue`, reserved for future custom colors); Bits `2–7`: `0` |
| `2` | 1 byte | `targetScoreUnits` | `targetScore / 1000` (`uint8`, `1–255` → `1,000–255,000`) |
| `3` | 1 byte | `playerCount` | `N` (`uint8`, `1–8`) |
| `4` | 2 bytes | `firstPlayerHue` | `uint16` big-endian (`0–65,535`) |
| `6..` | variable | `players[0..N-1]` | For each player: `uint8 nameLen` (`1–12`) followed by `nameLen` UTF-8 bytes |
| `...` | 2 bytes | `turnCount` | `T` (`uint16` big-endian, exact number of turns in the stream) |

#### Bit-Packed Turn Stream (MSB-First, Directly Following `turnCount`)
Every banked delta and lost at-risk value is divided by `50` (`u = points / 50`, since all Farkle inputs are `+50`, `+100`, `+500`). Each turn uses a complete, prefix-free variable-bit code:

| Prefix | Extra Bits | Total Bits | Turn Type | Value Decoded (`u = points / 50`) |
| :--- | :--- | :--- | :--- | :--- |
| `00` | `0` | **2 bits** | **Instant Farkle** | Banked `+0`, `lostAtRisk = 0` |
| `010` | `5` (`val = u - 1`) | **8 bits** | **Greedy Farkle** | Banked `+0`, `lostAtRisk = (val + 1) * 50` (`50–1,550`) |
| `011` | `10` (`val = u - 32`) | **13 bits** | **Mega Bust Farkle** | Banked `+0`, `lostAtRisk = (val + 32) * 50` (`1,600–52,750`) |
| `10` | `5` (`val = u - 1`) | **7 bits** | **Standard Bank** | Banked `+(val + 1) * 50` (`50–1,550`), `lostAtRisk = 0` |
| `110` | `7` (`val = u - 32`) | **10 bits** | **Big Bank** | Banked `+(val + 32) * 50` (`1,600–7,950`), `lostAtRisk = 0` |
| `111` | `12` (`val = u - 160`) | **15 bits** | **Monster Bank** | Banked `+(val + 160) * 50` (`8,000–212,750`), `lostAtRisk = 0` |

After turn `T - 1`, any remaining bits in the final byte are zero-padded (`0`).

#### Integrity Trailer
| Offset | Size | Field | Encoding |
| :--- | :--- | :--- | :--- |
| Last byte | 1 byte | `crc8` | **CRC-8/SMBUS** (polynomial `0x07`, init `0x00`) computed over all preceding payload bytes (header + names + `turnCount` + packed turn bytes). |

> **Deterministic Replay Verification:** When decoding, if `crc8` fails, if `formatVersion` is unsupported, or if the bit-stream terminates unexpectedly before `T` turns, the web app halts cleanly and shows an actionable error (*"This game link appears incomplete or corrupted"*).

### 4.3 URL Fragment Format & Multi-QR Pagination

* **Single-QR URL (99%+ of games):**
  ```text
  https://<domain>/#G1:<BASE32_PAYLOAD>
  ```
* **Paginated Multi-QR URL (when encoded payload exceeds `QR_MAX_VERSION`):**
  The raw binary payload (including header and `crc8`) is split into `N` equal byte chunks (`N >= 2`). Each QR page carries a 4-character hex `tag` (16-bit `CRC-16/CCITT` of the full payload, formatted uppercase `0-9A-F`) so chunks from different games can never be accidentally stitched together:
  ```text
  https://<domain>/#P1:<TAG4>-<PAGE>-<TOTAL>:<BASE32_CHUNK>
  ```
  Example: `https://fkl.fun/#P1:A4F2-1-2:JBSWY3DPEHPK3PXP...` (100% valid QR Alphanumeric characters after `#`).

```mermaid
sequenceDiagram
    actor Player
    participant Board as Scoreboard (TextDisplayV2 + Dial)
    participant Phone as Phone Browser (Web App)

    Player->>Board: Open Report QR (large game = 2 pages)
    Board-->>Player: Displays QR Page 1/2 (#P1:A4F2-1-2:...)
    Player->>Phone: Scans Page 1 with native camera
    Phone->>Phone: Stores chunk 1/2 (tag A4F2)
    Phone-->>Player: Prompts "Turn dial to Page 2 & tap Scan Next QR"
    Player->>Board: Rotates encoder dial -> Page 2/2
    Board-->>Player: Displays QR Page 2/2 (#P1:A4F2-2-2:...)
    Player->>Phone: Scans Page 2 via inline camera scanner
    Phone->>Phone: Verifies tag A4F2, merges bytes, checks CRC-8
    Phone->>Phone: Replaces URL hash with unified #G1:<FULL_BASE32>
    Phone-->>Player: Renders complete standalone Game Report
```

### 4.4 Firmware Component Architecture (Hardware-Agnostic)

To respect the project's **Pure State** architecture and **NO Dynamic Allocation** rule (`AGENTS.md`):
* **`GameReportEncoder` (new component library under `src/farkle/lib/components/`):**
  * Owns fixed-size static buffers (e.g., `MAX_QR_PAYLOAD_BYTES = 1024`, QR module matrix + Reed-Solomon scratch buffer ≈ `2 KB` total SRAM—safe on Uno R4's `32 KB` SRAM).
  * Streams `meta.jsn` and 64-bit `journal.bin` from `MemoryCard` into the bit-packed buffer, computes `CRC-8` (and `CRC-16` tag if paginated), and exposes `getPageCount()` and `generateQRMatrix(pageIndex, ...)`.
  * Uses a lightweight, zero-`malloc` C QR generator (e.g., Nayuki's `qrcodegen` C implementation).
* **`TextDisplayV2::drawQRCode(...)`:**
  * Accepts a bit-matrix + size (`modules × modules`) and optional page footer (`pageIndex`, `pageCount`), fills the `240×240` screen white, computes integer `scale = (240 - 2 * QUIET_PX) / modules`, and draws centered crisp black rectangles.
  * When `pageCount > 1`, displays a compact `"1 / 2"` pill cleanly outside the quiet zone along the bottom edge (reducing available height slightly only on paginated codes).
* **Post-Game Integration Boundary:** `PostGamePhase_V1` will be replaced in a separate Post-Game UX redesign (covering Issue `#191` completed game previews, LED replay, rankings, and QR export). `GameReportEncoder` exposes a standalone interface so any future Post-Game or Archive phase can invoke it without coupling to specific phase transitions. Note: dimming `LedProgressGrid` while a QR code is actively displayed is recommended to minimize LED glare on the IPS glass during scanning.

---

## 5. Web Application Specification (`web/` — Phase 1 Static)

### 5.1 Tech Stack & Hosting
* **Framework:** Vite + TypeScript + React (or Preact), Tailwind CSS (or clean CSS modules with design tokens), zero heavy charting bloat (custom crisp responsive SVG charts for full print/PDF and PNG fidelity).
* **Inline QR Scanner (for `#P1:` multi-QR stitching):** Native browser `BarcodeDetector` API where available, with `jsQR` fallback over `getUserMedia`.
* **Hosting:** Deployed as a static site to **Cloudflare Pages** (zero cost at family scale, trivial upgrade path to Cloudflare Workers + KV in Phase 2) or GitHub Pages, paired with a custom short domain.

### 5.2 Visual Identity & "Hue-to-Ink" Color Harmonization

The UI adopts a **Crisp Modern Notebook / Classic Scorecard** aesthetic:
* **Surfaces:** Warm archival paper canvas (`#FAF8F4`), crisp white cards (`#FFFFFF`), fine notebook hairlines (`#E7E2D8`), deep charcoal primary ink (`#1C1917`), muted slate secondary ink (`#57534E`).
* **Typography:** Clean modern sans-serif for headers/UI paired with tabular lining numerals (`font-variant-numeric: tabular-nums`) and crisp monospace/editorial accents for scoresheet cells so columns align cleanly like a typeset ledger.
* **Hue-to-Ink Transform (`src/theme/hueToInk.ts`):**
  Raw board hues (`0–65,535`) look vibrant on black NeoPixel hardware, but saturated yellows (`~60°`) and cyans (`~180°`) fail contrast on white paper. We preserve each player's exact hue angle `θ = (hue / 65536) * 360°` while projecting into perceptually uniform **OKLCH** tokens:
  * **Ink / Chart Stroke (`--p-ink`):** `oklch(0.45 0.16 θ)` — guaranteed high-contrast readable color on light paper across all `360°` (yellow shifts naturally into a rich ochre/amber ink; cyan into deep teal).
  * **Soft Tint (`--p-tint`):** `oklch(0.95 0.035 θ)` — subtle highlight for scorecard headers, player pills, and award badges.
  * **Accent Border (`--p-border`):** `oklch(0.80 0.09 θ)` — crisp borders and active selection rings.
  * **Mid Fill (`--p-fill`):** `oklch(0.62 0.15 θ)` — distribution bars and chart point halos.

### 5.3 Report Sections & Interactions

#### 1. Report Header & Export Bar
* Winner headline (`<Winner> Wins!`), final winning score, target score badge, round/turn summary, and ranked final standings strip (in each player's harmonized color).
* **Three Primary Actions:**
  1. **Share Link:** Invokes `navigator.share({ title, url })` on mobile (falling back to Copy Link with toast confirmation) sharing the canonical `#G1:...` URL.
  2. **Save / Print PDF:** Triggers `window.print()` backed by a purpose-built `@media print` layout (clean multi-page pagination, hides interactive controls, preserves vector score graph, full traditional scoresheet, and awards).
  3. **Save Recap Image (PNG):** Renders a crisp, group-chat-friendly summary card (Winner, Final Standings, compact Score Graph, Top 3–4 Awards) to an offscreen `<canvas>` and triggers download or `navigator.share({ files })`.

#### 2. Score-Over-Time Graph
* Interactive responsive SVG chart plotting every player's cumulative banked score across the game in their harmonized `--p-ink` color.
* **X-Axis Toggle:** `By Round` (default—clean side-by-side pacing) or `By Turn` (highlights exact intra-round drama during the Final Round).
* **Visual Markers:** Dashed horizontal line at `targetScore`; vertical hairline & badge marking the exact round/turn where the **Final Round** was triggered; distinct hollow/red dot markers on `-1,000` triple-farkle drops.
* **Interactions:** Tap or hover a player pill to spotlight their line (dimming others); hover/tap any round to inspect the standings snapshot at that point in the game.

#### 3. Highlights & Awards (Pluggable Awards Registry)
* Fun, witty, editorial-style **Game Awards**.
* **Extensible Architecture (`src/awards/registry.ts`):**
  ```ts
  export interface AwardCandidate {
    awardId: string;
    title: string;           // e.g., "Biggest Comeback"
    moniker: string;         // e.g., "The Comeback Kid"
    playerIndex: number;
    statBadge: string;       // e.g., "Rallied +3,450 vs. leader"
    summary: string;         // e.g., "Climbed from 4th place in Round 9 to finish 2nd."
    interestingness: number; // 0..100 normalized score for ranking
  }

  export interface AwardEvaluator {
    id: string;
    minPlayers: number;
    evaluate(digest: GameStatsDigest): AwardCandidate | null;
  }
  ```
* **Selection & Fairness Policy:**
  * Every evaluator enforces a **minimum threshold** so weak/trivial outcomes never produce noisy cards (and gracefully handles 1–2 player games).
  * Candidates are sorted by `interestingness`, and the selector picks the **top 4–6 awards** with a mild diversity bonus for awarding distinct players when scores are close.
* **Starter Phase 1 Award Catalog (extensible):**
  | Award | What It Measures | Minimum Eligibility |
  | :--- | :--- | :--- |
  | **Farkle Magnet** | Highest total Farkles (or highest Farkle %) | `≥ 3` Farkles |
  | **Biggest Comeback** | Largest recovery by *any* player from their worst deficit / relative standing during the game (`worstDeficit - finalDeficit` & rank climb, not limited to the winner) | Recovered `≥ 1,500` pts vs. leader & climbed `≥ 1` place (2+ players) |
  | **Icarus** | Single highest `lostAtRisk` on a busted turn | Lost `≥ 500` at risk |
  | **Left on the Table** | Most total `lostAtRisk` points burned across the game | Total lost `≥ 1,000` pts |
  | **Steady Hand** | Lowest turn volatility relative to the table, evaluating both **farkle-included** `σ_all` (Farkles = `0`) and **non-farkle** `σ_banked` (consistently banking similar amounts without wild swings) | `σ_all ≤ 0.65 × tableMedian(σ_all)` or `σ_banked ≤ 0.65 × tableMedian(σ_banked)` (2+ players, `≥ 4` banked turns sample-size floor) |
  | **All or Nothing** | Highest boom-or-bust volatility relative to the table, evaluating both **farkle-included** `σ_all` (mixing big turns with `0`s) and **non-farkle** `σ_banked` (wide spread between small and massive banks) | `σ_all ≥ 1.35 × tableMedian(σ_all)` or `σ_banked ≥ 1.35 × tableMedian(σ_banked)` (2+ players, `≥ 4` banked turns sample-size floor) |
  | **Heavy Hitter** | Single largest banked turn of the game | `≥ 1,500` pts in one turn |
  | **Final-Round Heist** | Won by overtaking the Final-Round trigger player on the last turn | Winner != Final-Round trigger |
  | **Went Down Swinging** | Sibling to *Final-Round Heist*: biggest final-round push by a non-winner who came up short. Evaluates `max(finalTurnBanked, finalTurnLostAtRisk)` so it supports both strict rules (rolling until busting) and house rules where players bank their accumulated final-turn points even on a bust | Non-winner final-round effort `≥ 1,000` pts (banked or `lostAtRisk`) |
  | **Heartbreaker** | Closest runner-up finish | Margin `≤ 500` pts (2+ players) |
  | **Late Bloomer** | Most consecutive Farkles before scoring their first banked points | `≥ 2` opening Farkles |
  | **Triple-Farkle Survivor** | Most `-1,000` penalties endured (bonus note if they still won!) | `≥ 1` penalty |
  | **Hot Streak** | Longest consecutive streak of banked turns without a Farkle | `≥ 5` straight banks |

#### 4. Interactive Traditional Scorecard
* Mirrors the classic handwritten scorecard format:
  * **One column per player**, ordered by play order, header tinted with `--p-tint` and underlined with `--p-ink`.
  * **One row per round:**
    * Banked turn → **cumulative running total** (e.g., `4,350`).
    * Standard Farkle (1st or 2nd) → **`F`** (muted slate ink).
    * Catastrophic 3rd consecutive Farkle → **updated (post-penalty) score** (e.g., `3,350` in crisp crimson ink with a subtle marker so the `-1,000` drop stands out cleanly without cluttering the ledger).
    * Unplayed trailing cells after game end → blank (`—`).
  * **Final Round Marker:** Subtle horizontal dashed rule + `"Final Round"` tag directly above/at the trigger point.
* **Tap / Click Cell Inspection:** Clicking or tapping any cell reveals a crisp floating popover with the turn's exact breakdown:
  * Banked turn: `+650 banked` (plus `"Triggered Final Round"` badge if applicable).
  * Standard Farkle: `Farkle (#2 in a row)` + `Lost 850 at risk` (when `lostAtRisk > 0`).
  * Penalty Farkle: `3rd Consecutive Farkle: -1,000 penalty` + `Lost 400 at risk` (when `lostAtRisk > 0`).

#### 5. Per-Player Stats & Turn Distributions
* Clean tabbed or expandable cards per player showing:
  * **Core Metrics:** Final Score & Rank, Banked Turns / Total Turns, Farkle Count & Rate (`%`), `-1,000` Penalties.
  * **Distribution Stats:** Mean, Median, and Mode non-farkle turn; **two separate standard deviations**—`σ_banked` (non-farkle turns, measuring banking style) and `σ_all` (all turns with Farkles counted as `0`, measuring overall rollercoaster volatility); Best Single Turn; Longest Hot Streak & Cold Streak; Total & Max Lost At-Risk Points.
  * **Turn Score Histogram:** Compact horizontal/vertical bar distribution (e.g., `Farkle`, `50–300`, `350–600`, `650–1,000`, `1,050–1,500`, `1,550+`) visually explaining *why* a player earned distribution-based awards like *Steady Hand* or *All or Nothing*.

### 5.4 Synthetic Demo & QR Test Harness (`/demo`)

Visiting the root page without a `#G1:` hash—or navigating to `/demo`—presents a clean landing experience with:
1. **4 Realistic Synthetic Game Fixtures** (one-click preview into the full report):
   * *Classic 4-Player Nail-Biter* (comeback + final-round heist)
   * *6-Player Penalty Chaos* (multiple `-1,000` penalties + huge `lostAtRisk` busts)
   * *2-Player Duel* (tests compact layout and 2-player award rules)
   * *8-Player Marathon (`20,000` target, ~260 turns)* (exercises 2-page `#P1:` QR chunking & stitching)
2. **Interactive QR Generator & Vector Inspector:** Encodes any fixture (or pasted custom JSON) into the exact `v1` binary payload, displays payload byte count, QR version, and scannable QR code(s) at `V6`/`V10`/`V14`—and exports the raw hex + Base32 test vectors used by firmware unit tests.

---

## 6. Phase 2: Optional LLM-Enhanced Awards & Recap

Phase 2 layers fresh, varied narrative awards on top of Phase 1 **without breaking offline/static reliability or introducing a game database**.

### 6.1 Stateless Cached Endpoint (`POST /api/awards`)
* **Host:** Cloudflare Worker + Cloudflare KV (configured on the same domain as Cloudflare Pages).
* **Request Body:**
  ```json
  {
    "payloadHash": "<hex sha256 of raw binary payload>",
    "digest": { /* Deterministic GameStatsDigest: players, standings, distributions, turning points, candidate awards */ }
  }
  ```
* **Anti-Hallucination Contract:** The LLM **never** receives raw turn logs to sum or count. It receives *only* pre-verified stats, distribution shapes, and turning points computed by the deterministic engine, and is instructed to:
  1. Select the 4–6 most story-worthy moments/patterns for this specific game.
  2. Write crisp, witty, warm game-night award titles and 1-sentence descriptions.
  3. Write a 2–3 sentence sportscaster-style game summary.
* **Shared-Link Consistency (KV Cache):**
  * The Worker checks `KV.get(payloadHash)` first.
  * On cache miss, it validates the request schema, calls the LLM with structured JSON output, stores the result in KV with a **30-day TTL**, and returns it.
  * Anyone in the family group chat who opens the same `#G1:...` link hits the cache and sees the **exact same custom awards** with only a single LLM invocation per game.
* **Zero-Failure UX:** The frontend renders Phase 1 deterministic awards **immediately on load** (<10 ms), then seamlessly upgrades the awards section if `/api/awards` returns enhanced copy. If offline, disabled, or rate-limited, Phase 1 awards remain cleanly in place.
* **Abuse Protection:** Strict `Origin` validation, request body size cap (`≤ 16 KB`), JSON schema validation, and per-IP rate limiting.

---

## 7. Cross-Language Verification & Delivery Milestones

### Shared Binary Test Vectors
A shared fixture file (`web/shared/wire_test_vectors.json` mirrored in C++ native unit tests under `src/farkle/test/`) validates identical byte-for-byte output between the C++ `GameReportEncoder` and the TypeScript codec:
* Header packing (`formatVersion`, `flags`, `targetScoreUnits`, `firstPlayerHue`, UTF-8 player names, `turnCount`).
* Every bit-packed prefix class (`00`, `010`, `011`, `10`, `110`, `111`).
* `CRC-8/SMBUS` trailer and `CRC-16/CCITT` pagination tag.
* Deterministic rule replay (including "No Harm, No Foul", 3-farkle `-1,000` clamping at `0`, and Final Round tie-breaking).

### Implementation Roadmap
1. **Milestone 1 — Static Web App (`web/`):**
   * Wire codec (`#G1:` + `#P1:` multi-QR stitcher), deterministic replay & stats engine, OKLCH Hue-to-Ink theme, interactive traditional scorecard (with tap-for-diff), score graph, per-player distributions, pluggable Awards Registry, Print/PDF, Recap PNG, and `/demo` fixture + QR preview harness.
2. **Milestone 2 — Firmware 64-Bit Journal & IRL QR Density Test:**
   * Upgrade `TurnRecord` to 64-bit (`uint64_t`) with `lostAtRisk` across `GameState`, `FarklingPhase`, `PenaltyFarklingPhase`, `EndOfTurnPhase`, `MemoryCard`, and native/component tests.
   * Run an IRL scan test of V10 vs. V14 QR codes on the physical `240×240` ST7789 display to lock `QR_MAX_VERSION`.
3. **Milestone 3 — Firmware QR Encoder & Post-Game Integration:**
   * Implement zero-`malloc` `GameReportEncoder` + `TextDisplayV2::drawQRCode(...)` and wire into the redesigned Post-Game & Completed Games Archive flow (Issue `#191`).
4. **Milestone 4 (Phase 2) — Custom Domain & LLM Awards Worker:**
   * Register a short domain, deploy Cloudflare Pages + Worker + KV cache for `POST /api/awards`.
