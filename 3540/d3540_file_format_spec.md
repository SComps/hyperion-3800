# IBM 3540 Diskette Container Specification (`.d3540` / `H3540DSK` v1)

Complete byte-level specification for the single-file **`.d3540`** (`H3540DSK` Version 1) diskette image container used by the Hercules SDL-Hyperion **IBM 3540 Diskette Input/Output Unit** driver (`hdt3540`) and compatible external tools (such as IBM 3741/3742 key-to-diskette emulators and diskette utilities).

---

## 1. Design Goals & High-Level Layout

An 8-inch **IBM Diskette 1** (Basic Data Exchange format, IBM GA21-9182) stores **77 tracks × 26 sectors × 128 bytes = 256,256 bytes** of sector data, plus per-sector hardware address-mark metadata (specifically the **Deleted Data Address Mark**, or DDAM) that cannot be represented in a plain 256 KB raw sector dump.

The **`.d3540`** container wraps the header, per-sector metadata table, and all 2,002 sectors into a **single fixed-size 258,368-byte binary file** — no sidecar files required.

| Region | Byte Offset (Hex) | Byte Offset (Dec) | Length (Bytes) | Description |
| :--- | :---: | :---: | :---: | :--- |
| **Header** | `0x0000` – `0x003F` | `0` – `63` | `64` | Magic signature, version, flags, geometry, cached VOLSER, reserved zeros |
| **Sector Metadata Table** | `0x0040` – `0x083F` | `64` – `2,111` | `2,048` | 2,002 per-sector flag bytes (`DDAM`, `BADCRC`) + 46 zero-pad bytes |
| **Sector Data Payload** | `0x0840` – `0x3F13F` | `2,112` – `258,367` | `256,256` | Linear array of 2,002 × 128-byte EBCDIC sectors (Tracks 0–76, Sectors 1–26) |
| **Total File Size** | — | — | **`258,368`** | Exact fixed size for all valid `H3540DSK` v1 images |

> **Endianness:** All multi-byte integer fields in the header are **big-endian** (network / S/370 byte order).

---

## 2. Section 1 — 64-Byte File Header (`0x0000` – `0x003F`)

| Offset (Hex) | Offset (Dec) | Size | Type | Expected Value | Description |
| :---: | :---: | :---: | :---: | :---: | :--- |
| `0x00` – `0x07` | `0` – `7` | 8 | ASCII | `"H3540DSK"` (`48 33 35 34 30 44 53 4B`) | Fixed magic identifier used for format auto-detection |
| `0x08` – `0x09` | `8` – `9` | 2 | `uint16_be` | `0x0001` (`1`) | Container format version (`DSK3540_FMT_VERSION`) |
| `0x0A` – `0x0B` | `10` – `11` | 2 | `uint16_be` | `0x0000` or `0x0001` | Header flags bitmask (see table below) |
| `0x0C` | `12` | 1 | `uint8` | `0x4D` (`77`) | Total cylinders/tracks (`0..76`) |
| `0x0D` | `13` | 1 | `uint8` | `0x1A` (`26`) | Sectors per track (`1..26`) |
| `0x0E` – `0x0F` | `14` – `15` | 2 | `uint16_be` | `0x0080` (`128`) | Bytes per sector (fixed 128 bytes) |
| `0x10` – `0x17` | `16` – `23` | 8 | ASCII | e.g. `"WORK02\0\0"` | Informational ASCII VOLSER cache (null-padded; authoritative VOLSER is Track 0 Sector 7) |
| `0x18` – `0x3F` | `24` – `63` | 40 | `uint8[40]` | All `0x00` | Reserved for future versions; writers must zero-fill, readers should ignore |

### Header Flags (`0x0A` – `0x0B`)

| Bit Mask | Constant | Meaning |
| :---: | :--- | :--- |
| `0x0001` | `DSK3540_HDRFLG_RO` | **Write-protect tab set.** `hdt3540` enforces read-only mode even if `ro` is omitted from `hercules.cnf` (writes fail with Unit Check + `SNS0=80` Command Reject, `SNS1=80` Write Protect). |
| `0xFFFE` | *(reserved)* | Must be `0`. |

---

## 3. Section 2 — 2,048-Byte Sector Metadata Table (`0x0040` – `0x083F`)

Each of the **2,002 physical sectors** (`77 tracks × 26 sectors`) has a corresponding **1-byte flags entry** in this table.

### Linear Sector Indexing Formula

For a physical track `T` (`0 <= T <= 76`) and 1-based sector `S` (`1 <= S <= 26`):

```text
sector_index    = (T * 26) + (S - 1)             /* 0 .. 2001                */
meta_byte_off   = 64 + sector_index              /* 0x0040 .. 0x0811         */
data_sector_off = 2112 + (sector_index * 128)    /* 0x0840 .. 0x3F0C0        */
```

Bytes `2,066` through `2,111` (`0x0812` – `0x083F`, 46 bytes) are zero-padding to align the sector data payload cleanly on a 2,048-byte metadata boundary (`0x0840`).

### Per-Sector Metadata Bitmask

| Bit Mask | Constant | Meaning |
| :---: | :--- | :--- |
| `0x01` | `DSK3540_SECFLG_DDAM` | **Deleted Data Address Mark (DDAM).** Sector was written with `Write Deleted Data` (`0x0D` / `0x1D`) or marked deleted on an IBM 3741/3742 station. On `Read Data` (`0x06`), `hdt3540` transfers the 128 bytes and signals `Unit Check` (`0E00`) with `SNS0=08` (Data Check) + `SNS1=08` (Special Record / Deleted Data Transferred), matching IBM 3540 hardware (`GA21-9182`) and MVS 3.8J `IGE0002C` / `IEBDISKT`. On `Read Data & Deleted` (`0x0E`), the sector reads normally (`0C00`). |
| `0x02` | `DSK3540_SECFLG_BADCRC` | **Simulated CRC / Data Check.** Any read (`0x02`, `0x06`, `0x0E`) returns `Unit Check` (`0E00`) with `SNS0=08` (Data Check), `SNS1=00`. Cleared automatically when the sector is overwritten. |
| `0xFC` | *(reserved)* | Must be `0`. |

> **Important Track 0 Rule:** On real IBM Diskette 1 media, empty Track 0 directory entries (`DDR1` in Sectors 8–26) use a **normal Data Address Mark (`0x00`)** — NOT a hardware DDAM (`0x01`). IBM MVS `IEBDISKT` reads Track 0 `DDR1` entries with `CCW 0x06` expecting normal `0C00` completion and checks byte 0 == EBCDIC `'D'` (`0xC4`).

---

## 4. Section 3 — 256,256-Byte Sector Data Payload (`0x0840` – `0x3F13F`)

The data payload consists of **2,002 contiguous 128-byte sectors** stored in Track-major, Sector-minor order:

- **Track 0 (`T = 0`, Sectors 1–26)**: Volume & Data Set Label Track (Index Cylinder).
- **Tracks 1–73 (`T = 1..73`, Sectors 1–26)**: Usable data tracks (`73 × 26 = 1,898` sectors = **242,944 bytes**).
- **Tracks 74–76 (`T = 74..76`, Sectors 1–26)**: Alternate/diagnostic tracks (reserved on standard IBM Diskette 1).
- **Character Encoding:** Standard IBM **EBCDIC** (CP037 / CP1047). Unused bytes in any sector are padded with EBCDIC spaces (`0x40`).
- **Card-Image Records (`LRECL=80`):** Stored left-justified in bytes `0..79` of each 128-byte sector, with bytes `80..127` padded with EBCDIC blanks (`0x40`).

---

## 5. IBM Diskette 1 Track 0 Label Layout (Basic Data Exchange)

To be readable by MVS 3.8J (`IEBDISKT`, `IEBDKRDR`, `IEBDKWTR`), DOS/VS, and IBM 3741/3742 emulators, Track 0 must follow the IBM GA21-9182 Basic Data Exchange label layout:

| Track 0 Sector | File Offset (Hex) | Purpose | Required Contents (EBCDIC) |
| :---: | :---: | :--- | :--- |
| **Sectors 1–4** | `0x0840` – `0x0A3F` | Reserved / IPL | All EBCDIC blanks (`0x40`) on standard data diskettes |
| **Sector 5** | `0x0A40` – `0x0ABF` | **Error Map (`ERMAP`)** | Bytes `0..4` = `"ERMAP"` (`C5 D9 D4 C1 D7`), rest `0x40` |
| **Sector 6** | `0x0AC0` – `0x0B3F` | Reserved | All EBCDIC blanks (`0x40`) |
| **Sector 7** | `0x0B40` – `0x0BBF` | **Volume Label (`VOL1`)** | See `VOL1` table below |
| **Sectors 8–26** | `0x0BC0` – `0x153F` | **Data Set Labels (`HDR1` / `DDR1`)** | Up to **19 data sets** per diskette; unused slots contain `"DDR1"` (`C4 C4 D9 F1`) in bytes `0..3` and `0x40` in bytes `4..127` |

### `VOL1` Label Structure (Track 0, Sector 7 — File Offset `0x0B40`)

| Cols (1-based) | Byte Offset in Sector | Length | Contents (EBCDIC) |
| :---: | :---: | :---: | :--- |
| `1` – `4` | `0` – `3` | 4 | `"VOL1"` (`E5 D6 D3 F1`) |
| `5` – `10` | `4` – `9` | 6 | 6-character uppercase **VOLSER**, right-padded with EBCDIC spaces (`0x40`), e.g. `"WORK02"` |
| `11` – `79` | `10` – `78` | 69 | EBCDIC spaces (`0x40`) (optional accessibility / owner fields) |
| `80` | `79` | 1 | `"W"` (`E6`) — IBM Basic Data Exchange label standard indicator |
| `81` – `128` | `80` – `127` | 48 | EBCDIC spaces (`0x40`) |

### `HDR1` Data Set Label Structure (Track 0, Sectors 8–26)

| Cols (1-based) | Byte Offset in Sector | Length | Contents (EBCDIC) | Example (`WORK02` `PRIMSRC`) |
| :---: | :---: | :---: | :--- | :--- |
| `1` – `4` | `0` – `3` | 4 | `"HDR1"` (`C8 C4 D9 F1`) for active dataset, or `"DDR1"` (`C4 C4 D9 F1`) for deleted/empty slot | `HDR1` |
| `5` | `4` | 1 | Blank (`0x40`) | `' '` |
| `6` – `13` | `5` – `12` | 8 | **DSID** (Data Set Identifier, 1–8 uppercase chars, right-padded with `0x40`) | `PRIMSRC ` |
| `14` – `22` | `13` – `21` | 9 | Blanks (`0x40`) | *(9 spaces)* |
| `23` – `27` | `22` – `26` | 5 | **LRECL** (5-digit zero-padded ASCII/EBCDIC decimal, `00001`–`00128`) | `00080` |
| `28` | `27` | 1 | Blank (`0x40`) | `' '` |
| `29` – `33` | `28` – `32` | 5 | **BOE** — Beginning of Extent as `TT0SS` (`TT` = track `01..73`, `0`, `SS` = sector `01..26`) | `02001` (Trk 2, Sec 1) |
| `34` | `33` | 1 | Blank (`0x40`) | `' '` |
| `35` – `39` | `34` – `38` | 5 | **EOE** — End of Extent as `TT0SS` (inclusive last allocated sector) | `04026` (Trk 4, Sec 26) |
| `40` – `74` | `39` – `73` | 35 | Optional flags/bypass/creation/expiration date (or blanks `0x40`) | *(spaces or `YYMMDD`)* |
| `75` – `79` | `74` – `78` | 5 | **EOD** — End of Data as `TT0SS` (**first unwritten sector** immediately following the last data record) | `04012` (63 records: T02S01..T04S11) |
| `80` – `128` | `79` – `127` | 49 | Blanks (`0x40`) | *(spaces)* |

> **Note on `EOD`:** `EOD` points to the sector **after** the last valid record (exclusive end). For example, 63 records starting at Track 2 Sector 1 occupy Track 2 Sectors 1–26 (26), Track 3 Sectors 1–26 (26), and Track 4 Sectors 1–11 (11), so `EOD = 04012`.

---

## 6. Worked Example: Included `WORK02.d3540` Diskette

The release archive includes **`WORK02.d3540`**, a verified two-dataset diskette tested on both MVS 3.8J (TK5) and IBM 3741 emulation:

- **Header (`0x0000`):** `H3540DSK`, version `1`, flags `0x0000` (RW), `77 × 26 × 128`, VOLSER `"WORK02"`.
- **Metadata (`0x0040`):** All `0x00` (no deleted or bad-CRC sectors).
- **Track 0 Sector 7 (`0x0B40`):** `VOL1WORK02` ... `W`.
- **Track 0 Sector 8 (`0x0BC0`):** `HDR1 PRIMJCL          00080 01001 01026 ... 01007` — 6-card `COBUCG` JCL job (`PRIMES`) on Track 1 Sectors 1–6.
- **Track 0 Sector 9 (`0x0C40`):** `HDR1 PRIMSRC          00080 02001 04026 ... 04012` — 63-card ANSI COBOL program on Tracks 2–4 that computes and prints all 367 prime numbers up to 2500.
- **Track 0 Sectors 10–26 (`0x0CC0` – `0x153F`):** `DDR1` empty directory slots (normal DAM `0x00`).

---

## 7. Raw `.img` Interoperability

When `hdt3540` opens any image file, it probes the first 8 bytes:
- If bytes `0..7` equal `"H3540DSK"`, it validates the version/geometry header and loads both the 2,048-byte metadata table and the 256,256-byte sector payload (**`.d3540` mode**).
- Otherwise, it treats the file as a **plain 256,256-byte raw `.img` file** (identical to bytes `0x0840`–`0x3F13F` of a `.d3540` file, with all metadata flags initialized to `0x00`).
- Converting between `.d3540` and raw `.img` is trivial: stripping the first `2,112` bytes yields a raw `.img`; prepending a valid 64-byte `H3540DSK` header + 2,048-byte zeroed metadata table wraps any raw `.img` into a `.d3540` container.
