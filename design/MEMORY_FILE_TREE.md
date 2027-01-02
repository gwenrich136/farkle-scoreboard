# Memory File Tree & Data Specification

This document defines the file structure and binary data formats used by the `MemoryCard` component for persistent storage on the Farkle Scoreboard.

---

## 1. Directory Structure

The SD card is organized into three main areas: system configuration, the global player pool, and game-specific data folders.

```text
/players.csv               # Global pool of player names and their play frequencies
/sys/
    ├── next_id.txt        # 8-digit decimal ID for the next game (e.g., 00000042)
    ├── curr_id.txt        # 8-digit decimal ID of the current un-finalized game
    └── settings.jsn       # Global device settings (volume, brightness, animSpeed)
/partial/                  # Folders for games currently in progress
    └── [ID]/              # e.g., /partial/00000042/
        ├── meta.jsn       # Game configuration (Target, Players, Hues, completed flag)
        └── journal.bin    # 64-bit raw binary turn records
/archive/                  # Folders for completed games (same structure as /partial/)
    └── [ID]/              # e.g., /archive/00000042/
        ├── meta.jsn       # Same format as partial, with "completed": true
        └── journal.bin    # Complete turn history (identical binary format)
```

---

## 2. Global Player Pool (`players.csv`)
- **Format:** Plain text, comma-separated values (CSV), UTF-8.
- **Content:** `<Name>,<Frequency>` (e.g., `Sammy,14`).
- **Constraints:** Max 50 records. Name must be max 12 characters. Frequency is an unsigned integer.
- **Sorting:** The `MemoryCard` loads these into a fixed-size RAM buffer and sorts them in descending order based on `Frequency` so that the most frequently played names appear first.
- **Indexing:** While in the selection phase, the system uses a `PlayerState` enum (`AVAILABLE`, `SELECTED`, `UNUSED`, `DELETED`) rather than manipulating the pool index to support reserving and skipping names easily.

---

## 2.5 Global Device Settings (`/sys/settings.jsn`)
Stores persistent user preferences that apply globally across all new and resumed games. Uses the `.jsn` extension to satisfy FAT32 8.3 filename limits (`settings` = 8 chars, `jsn` = 3 chars) and is parsed/serialized with `ArduinoJson`.

**Schema & Defaults:**
```json
{
  "volume": 7,
  "brightness": 11,
  "animSpeed": 1
}
```

| Field | Type | Valid Range | Default | Meaning |
| :--- | :--- | :--- | :--- | :--- |
| **`volume`** | `uint8_t` | `1`–`11` | `7` | Linearly mapped to DFPlayer volume `3`–`30` (`(volume * 30 + 5) / 11`; `7` → `19`, `11` → `30`). |
| **`brightness`** | `uint8_t` | `1`–`11` | `11` | Linear scale `brightness / 11.0f` (`[1/11, 1.0f]`, within components' `[0.0f, 1.0f]` contract) applied to `ScoreDisplay`, `LedProgressGrid`, and `FarkleWarningLights`. `TextDisplayV2` is unaffected. |
| **`animSpeed`** | `uint8_t` | `0`–`2` | `1` | `0` = `Slow` (`0.5×`), `1` = `Normal` (`1.0×`), `2` = `Fast` (`1.5×`) multiplier for score-drain animations. |

- **Missing / Corrupt / Partial Fallback & Safe Writes:** On boot (`MemoryCard::loadSettings()`), if SD initialization failed (`_sdAvailable == false`), the method returns `false` with defaults without touching the SD card. If `/sys/settings.jsn` is missing, fails to parse, or is not a JSON object (e.g., `[]`), the system falls back to defaults, rewrites `/sys/settings.jsn` via a temp file (`/sys/settings.tmp`), and returns `false`. Valid JSON objects retain defaults for missing, wrong-typed, or float keys, clamp integer fields to valid ranges, and return `true`. `saveSettings()` checks `SD.mkdir("/sys")`, writes and verifies `/sys/settings.tmp` before replacing `/sys/settings.jsn`, so a failed write never wipes a valid existing file.

---

## 3. Game Metadata (`meta.jsn`)
Each game folder contains a `meta.jsn` that defines the "rules" and "players" for that specific session. This ensures the game remains resume-able even if the global `players.csv` is modified. It uses JSON for extensibility, but uses the `.jsn` extension to comply with the strict FAT32 8.3 file naming constraints (max 3 characters for the extension).

The `completed` field is a boolean that distinguishes partial (in-progress) games from finished ones. It is set to `false` when the game is created and updated to `true` during finalization. This provides an embedded marker of game state that survives directory corruption or accidental file moves.

**Example (in-progress game):**
```json
{
  "targetScore": 10000,
  "completed": false,
  "players": [
    { "name": "Sammy", "hue": 42000 },
    { "name": "Coach", "hue": 12000 },
    { "name": "Alex", "hue": 55000 }
  ]
}
```

**Example (completed game):**
```json
{
  "targetScore": 10000,
  "completed": true,
  "players": [
    { "name": "Sammy", "hue": 42000 },
    { "name": "Coach", "hue": 12000 },
    { "name": "Alex", "hue": 55000 }
  ]
}
```

---

## 4. The Journal Record (`journal.bin`)
The `journal.bin` is an append-only file where every turn is recorded as a single **64-bit unsigned integer** (`uint64_t`, 8 bytes per turn; `TURN_RECORD_SIZE = sizeof(uint64_t)`). Aligning `lostAtRisk` to bits `32–47` keeps the lower 32-bit word (`0–31`) bit-for-bit identical to v1 while avoiding cross-word bit-shifting on 32-bit MCUs.

> **Compatibility Note:** Because the project is still in early prototyping, backwards compatibility with legacy 32-bit `journal.bin` files is intentionally omitted. Existing SD card game folders should be wiped when upgrading firmware to the 64-bit v2 record format. See [`GAME_REPORT_AND_UPLOAD.md`](GAME_REPORT_AND_UPLOAD.md#3-firmware-storage-upgrade-64-bit-turnrecord-journalbin-v2) for the companion capture contract and report pipeline.

### Bit-Packing Specification (64-bit)

| Bits | Width | Field | Type / Range | Description |
| :--- | :--- | :--- | :--- | :--- |
| **`0–19`** | 20 | **`score`** | `0–1,048,575` | Player's literal cumulative banked score at end of turn. *(`TurnRecord::pack()` clamps negative inputs to `0`.)* |
| **`20–23`** | 4 | **`playerIndex`** | `0–15` | 0-based index of the player who took this turn. |
| **`24–25`** | 2 | **`farkleCount`** | `0–2` | Consecutive farkles at end of turn (resets to `0` on bank or 3rd-farkle penalty). |
| **`26`** | 1 | **`finalRound`** | `0 / 1` | Set to `1` if the Final Round has been triggered on or before this turn. |
| **`27`** | 1 | **`penalty`** | `0 / 1` | Set to `1` if this turn triggered the `-1,000` 3rd-consecutive-farkle penalty. |
| **`28–31`** | 4 | **`reservedFlags`** | `0` | **Explicitly zeroed** — reserved for future per-turn boolean flags. |
| **`32–47`** | 16 | **`lostAtRisk`** | `uint16_t` (`0–65,535`) | Unbanked `atRiskScore` lost on a Farkle turn (standard or penalty). Always `0` on a banked turn. |
| **`48–63`** | 16 | **`reserved`** | `0` | **Explicitly zeroed** — byte-aligned upper 16 bits reserved for future extensibility. |

### Operations:
- **Append:** Write 8 bytes (`TURN_RECORD_SIZE = sizeof(uint64_t)`) to the end of the file via `MemoryCard::appendTurnRecord(uint64_t)`.
- **Undo:**
    1. Sanitize any trailing torn write via `_sanitizeJournalTornWrite()` so `journal.bin` ends on an 8-byte boundary.
    2. Read the last 8-byte record to identify the player.
    3. Truncate the file by stripping the last complete 8-byte record (`TURN_RECORD_SIZE`, also safely handling any trailing torn bytes without underflow in `_truncateLastJournalRecord()`).
    4. Scan `journal.bin` backwards in 8-byte steps (with safe signed/unsigned bounds checks and full `sizeof(uint64_t)` reads) to find the *most recent* previous record for that same player.
    5. Return that player's previous score and farkle count (or `0` if no prior records exist).
- **Resume / Replay:** Sanitize any trailing torn write via `_sanitizeJournalTornWrite()`, then read the file from start to finish in 8-byte records using `TurnRecord::unpack*` helpers. For each record, update the corresponding player's score and farkle count in `GameState`. The last record in the file determines whose turn was just completed and restores `finalRoundTriggered`; the *next* player in the `meta.jsn` sequence is the current active player.
- **Snapshot Preview:** Jump to the end of the file (aligned to 8-byte `TURN_RECORD_SIZE` boundaries) and read backwards 8 bytes at a time. Update the preview score for a player if they haven't been seen yet. Stop reading once a record for all `N` players has been found, or the beginning of the file is reached (handling early-game states where not everyone has taken a turn).

---

## 5. Data Integrity & Recovery
- **Torn Write Protection:** Via `_sanitizeJournalTornWrite()` (called in `hasActiveGame()` on boot recovery when `_activeGameId > 0`, `replayGameJournal()`, and `undoLastTurn()`), `MemoryCard` checks if `journal.bin` size is a multiple of `TURN_RECORD_SIZE` (8 bytes). When `journal.bin` is missing or already 8-byte aligned, it is a fast-path no-op. Otherwise, it rewrites only the complete `(fileSize / TURN_RECORD_SIZE) * TURN_RECORD_SIZE` bytes through the 8.3-compliant temp file `/partial/%08lu/journal.tmp`, replaces `journal.bin`, and removes the temp file (files shorter than 8 bytes truncate cleanly to `0` bytes).
- **Finalization (Copy-Mark-Delete):** When a game is won, the finalization process:
    1. Creates the `/archive/[ID]/` directory.
    2. Copies complete 8-byte records from `/partial/[ID]/journal.bin` to `/archive/[ID]/journal.bin`.
    3. Rewrites `meta.jsn` into `/archive/[ID]/` with `"completed": true`.
    4. Deletes `/partial/[ID]/journal.bin`, `/partial/[ID]/meta.jsn`, and the `/partial/[ID]/` directory.
    5. Deletes `sys/curr_id.txt`.
    6. Resets the internal `_activeGameId` to 0.
    This avoids the lack of atomic directory moves on SD libraries. The `completed` flag in `meta.jsn` provides resilience: if the process is interrupted between steps 3 and 4, the game can be identified as completed even if files exist in both directories.
- **Recovery Flow:** If `sys/curr_id.txt` exists on boot, the `Game` should prompt to "Resume Game" via `StartupPhase`. Upon confirmation, it loads metadata from `meta.jsn` to restore player state and parses `journal.bin` to reconstruct scores, restore whether the last round has started (from the last record's final-round flag), and identify the next active player.
- **Self-Healing:** If `/sys/next_id.txt` is missing, the component scans both `/partial` and `/archive` for the highest existing ID and increments from there.
- **Unified Read Path:** Both partial and archived games use the identical `meta.jsn` + `journal.bin` format. The same `loadGameMetadata()` and `replayGameJournal()` methods work for both, with only the base path (`/partial/` vs `/archive/`) differing.
