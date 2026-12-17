# IBM 3540 Diskette Input/Output Unit (`hdt3540`) — Technical Reference Manual

**Repository:** `hyperion-3800` (Branch: `feature/3540-diskette`)  
**Module:** `hdt3540` (`dsk3540.h`, `dsk3540.c`)  
**Container Format:** `H3540DSK` v1 (`.d3540`, 258,368 bytes) + transparent raw 256 KB `.img` fallback

---

## 1. Hardware Overview & Guest OS Support

The **IBM 3540 Diskette Input/Output Unit** is a System/370 channel-attached 8-inch flexible diskette subsystem designed for high-speed batch data interchange with IBM 3740 data-entry equipment and offline diskette media.

### 1.1 Models & Channel Attachment
| Model | Drives | Autoloader Hopper | Channel Attachment | Hercules Aliases (`hdteq.c`) |
| :--- | :---: | :---: | :--- | :--- |
| **3540 Model B1** | 1 | 20 diskettes | S/370 Byte or Block Multiplexer | `3540`, `3540-B1` |
| **3540 Model B2** | 2 | 2 x 20 diskettes | Two adjacent unit addresses (e.g. `000E`, `000F`) | `3540`, `3540-B2` |

### 1.2 Operating System Compatibility
| Guest OS | Device Support | Notes |
| :--- | :--- | :--- |
| **MVS 3.8J (TK4-/TK5)** | Native (`IODEVICE UNIT=3540`, `UCB3UREC`) | Supported via 3540 Diskette Reader/Writer (`DSID` JCL parameter, external writer, BSAM/EXCP). Requires IOGEN + MINIGEN. |
| **DOS/VS & DOS/VSE** | Native | Supports `SYSIPT`/`SYSPUNCH`, sequential diskette files, and diskette IPL (DOS/VS R34+). |
| **VM/370** | Native | Supported via `DEDICATE`/`ATTACH` and CMS diskette utilities. |
| **z/OS 3.1** | Not supported | 3540 device support was retired prior to modern z/OS. |

---

## 2. IBM Diskette 1 Physical & Logical Format (Basic Data Exchange, GA21-9182)

### 2.1 Physical Geometry
| Parameter | Value | Notes |
| :--- | :---: | :--- |
| Media Type | IBM Diskette 1 | 8-inch, single-sided, single-density (FM), soft-sectored |
| Total Tracks (Cylinders) | `77` (`00`–`76`) | 1 head (`00`) |
| Index Cylinder | Track `00` | Volume label (`VOL1`), error map (`ERMAP`), data set labels (`HDR1`) |
| Usable Data Tracks | Tracks `01`–`73` (`73` tracks) | 1,898 usable sectors (242,944 bytes) |
| Alternate / CE Tracks | Tracks `74`–`76` (`3` tracks) | Defective-track replacement (`74`–`75`) and CE diagnostics (`76`) |
| Sectors per Track | `26` (`01`–`26`) | 1-based sector numbering |
| Bytes per Sector | `128` | Fixed sector size |
| Total Sectors | `2,002` | `77 x 26` |
| Total Raw Payload | `256,256` bytes | `2,002 x 128` |

### 2.2 Linear Sector Addressing
```c
sector_index = (track * 26) + (sector - 1);          /* 0 .. 2001           */
raw_offset   = sector_index * 128;                   /* 0 .. 256128         */
d3540_offset = 2112 + (sector_index * 128);          /* 0x0840 .. 0x3F0C0   */
```

### 2.3 Track 0 (Index Cylinder) Sector Map
| Sector(s) | Label | Purpose |
| :---: | :---: | :--- |
| `01`–`04` | — | Reserved / unused (filled with EBCDIC spaces `0x40`) |
| `05` | `ERMAP` | Error Map (bad track mapping; bytes 0–4 = EBCDIC `"ERMAP"`) |
| `06` | — | Reserved |
| **`07`** | **`VOL1`** | **Volume Label** (required by Basic Data Exchange) |
| **`08`–`26`** | **`HDR1`** | **Data Set Labels** (up to 19 data sets per diskette) |

### 2.4 Track 0 Sector 7 (`VOL1`) Layout (EBCDIC, 128 Bytes)
| Byte Offset (0-based) | Length | Field | Description |
| :---: | :---: | :--- | :--- |
| `0`–`3` | 4 | Label Identifier | EBCDIC `"VOL1"` (`E5 D6 D3 F1`) |
| `4`–`9` | 6 | Volume Serial (`VOLSER`) | 1–6 uppercase EBCDIC alphanumeric characters, right-padded with `0x40` |
| `10` | 1 | Accessibility | `0x40` = unrestricted; non-blank = restricted |
| `11`–`36` | 26 | Reserved | EBCDIC blanks (`0x40`) |
| `37`–`50` | 14 | Owner ID | Optional EBCDIC owner identifier |
| `51`–`70` | 20 | Reserved | EBCDIC blanks (`0x40`) |
| `71` | 1 | Surface Indicator | `0x40` = single-sided (Diskette 1) |
| `72`–`78` | 7 | Reserved | EBCDIC blanks (`0x40`) |
| `79` | 1 | Label Standard | EBCDIC `'W'` (`E6`) = Basic Data Exchange |
| `80`–`127` | 48 | Unused | EBCDIC blanks (`0x40`) |

### 2.5 Track 0 Sectors 8–26 (`HDR1`) Layout (EBCDIC, 128 Bytes)
| Byte Offset (0-based) | Length | Field | Description |
| :---: | :---: | :--- | :--- |
| `0`–`3` | 4 | Label Identifier | EBCDIC `"HDR1"` (`C8 C4 D9 F1`) or `"DDR1"` (deleted data set) |
| `4` | 1 | Reserved | `0x40` |
| `5`–`12` | 8 | Data Set Identifier (`DSID`) | 1–8 character name referenced by MVS JCL `DSID=` |
| `13`–`21` | 9 | Reserved | `0x40` |
| `22`–`26` | 5 | Block Length | EBCDIC digits (`00080` or `00128`) |
| `27` | 1 | Record Attribute | `0x40` = fixed unblocked |
| `28`–`32` | 5 | Beginning of Extent (`BOE`) | `TT0SS` (2-digit track, `'0'`, 2-digit sector) |
| `33` | 1 | Physical Record Length | `0x40` = 128 bytes |
| `34`–`38` | 5 | End of Extent (`EOE`) | `TT0SS` |
| `39` | 1 | Record Format | `0x40` = fixed |
| `40` | 1 | Bypass Indicator | `'B'` = bypass data set; `0x40` = active |
| `41` | 1 | Accessibility | `0x40` = unrestricted |
| `42` | 1 | Write Protect | `'P'` = read-only data set; `0x40` = writable |
| `43` | 1 | Exchange Type | `0x40` = Basic Data Exchange |
| `44` | 1 | Multi-Volume Indicator | `'C'` = continued, `'L'` = last, `0x40` = single-volume |
| `45`–`46` | 2 | Volume Sequence | EBCDIC digits (`01`–`99`) |
| `47`–`52` | 6 | Creation Date | `YYMMDD` |
| `53`–`65` | 13 | Reserved | `0x40` |
| `66`–`71` | 6 | Expiration Date | `YYMMDD` |
| `72` | 1 | Verify / Copy Mark | `'V'` = verified |
| `73` | 1 | Reserved | `0x40` |
| `74`–`78` | 5 | End of Data (`EOD`) | `TT0SS` (next sector after last written record) |
| `79`–`127` | 49 | Reserved | `0x40` |

### 2.6 Deleted-Data Address Marks (DDAM)
In IBM 3740/3540 Basic Data Exchange, individual sectors can be written with a **Deleted-Data Address Mark** instead of a normal Data Address Mark. This allows data-entry stations and host utilities to logically delete records without rewriting the rest of the track.
- **Writing deleted data** sets the sector's DDAM flag (`0x01`).
- **Writing normal data** clears the sector's DDAM flag.
- **Reading normal data (`0x06`)** on a deleted sector transfers the sector data and signals **Unit Exception (`CSW_UX`)** with Sense Byte 1 `DELDATA` (`0x40`).
- **Reading data & deleted (`0x0E`)** transfers the sector data without raising Unit Exception.

---

## 3. Single-File `.d3540` Container Specification (`H3540DSK` v1)

To make diskettes effortless to share between Hercules users—**one file per floppy disk, no sidecars**—`hdt3540` uses the self-describing `H3540DSK` container format by default while transparently auto-detecting legacy plain 256 KB raw `.img` files.

### 3.1 File Layout (Total Size: `258,368` Bytes)
| Offset (Hex) | Offset (Dec) | Size (Bytes) | Region |
| :---: | :---: | :---: | :--- |
| `0x0000`–`0x003F` | `0`–`63` | `64` | **Container Header** |
| `0x0040`–`0x083F` | `64`–`2,111` | `2,048` | **Per-Sector Metadata Table** (2,002 active bytes + 46 zero-pad bytes) |
| `0x0840`–`0x3F13F` | `2,112`–`258,367` | `256,256` | **Sector Data Area** (Track 0 Sector 1 through Track 76 Sector 26) |

### 3.2 64-Byte Header Layout (Big-Endian Integers)
| Offset | Size | Field | Value / Description |
| :---: | :---: | :--- | :--- |
| `0x00`–`0x07` | 8 | `magic` | ASCII `"H3540DSK"` (`48 33 35 34 30 44 53 4B`) |
| `0x08`–`0x09` | 2 | `version` | `0x0001` (Format Version 1) |
| `0x0A`–`0x0B` | 2 | `flags` | Bit `0x0001` = Write-Protect Tab (`DSK3540_HDRFLG_RO`); bits 1–15 reserved (`0`) |
| `0x0C` | 1 | `tracks` | `77` (`0x4D`) |
| `0x0D` | 1 | `sectors` | `26` (`0x1A`) |
| `0x0E`–`0x0F` | 2 | `secsize` | `0x0080` (`128` bytes/sector) |
| `0x10`–`0x17` | 8 | `volser` | Informative ASCII VOLSER mirror (null-padded; authoritative label is Track 0 Sector 7) |
| `0x18`–`0x3F` | 40 | `reserved` | Zero-filled (`0x00`) |

### 3.3 2,048-Byte Per-Sector Metadata Table (`0x0040`–`0x083F`)
Byte `64 + sector_index` (`sector_index = track * 26 + (sector - 1)`) holds the bitflags for that sector:

| Bit Mask | Constant | Meaning |
| :---: | :--- | :--- |
| `0x01` | `DSK3540_SECFLG_DDAM` | **Deleted-Data Address Mark** — sector was written as deleted data |
| `0x02` | `DSK3540_SECFLG_BADCRC` | **Simulated Data Check** — reading this sector raises `CSW_UC` + `SNS0_DATACK` (cleared when overwritten) |
| `0x04`–`0x80` | *(reserved)* | Must be `0` |

Bytes `2066`–`2111` (46 bytes) are zero-padded so the sector data begins at 64-byte-aligned offset `0x0840` (`2,112`).

### 3.4 Format Auto-Detection Rules
1. On open, `dsk3540_load_diskette()` reads the first 64 bytes and checks bytes `0..7` against `"H3540DSK"`.
2. **Match:** Validates version (`1`) and geometry (`77 x 26 x 128`), applies `DSK3540_HDRFLG_RO` if set, loads the 2,002-byte metadata table into `ctx->ddam[]`, and loads 256,256 bytes into `ctx->data[]`.
3. **No match:** Treats the file as a plain 256,256-byte raw image (`DSK3540_FMT_RAW`) with all metadata flags cleared to `0`.
4. **Creation (`init=VOLSER`):** Creates an `H3540DSK` file by default unless the `raw` keyword is explicitly specified.

---

## 4. Hercules Device Handler (`hdt3540`) Internals

### 4.1 Codebase Touchpoints
| File | Role |
| :--- | :--- |
| `dsk3540.h` | Geometry constants, `H3540DSK` header definitions, CCW opcodes, Sense masks, `DSK3540_CTX` struct |
| `dsk3540.c` | HDL device module (`init`, `execute_ccw`, `close`, `query`), diskette I/O & hopper engine |
| `Makefile.am` | Autotools build target `hdt3540.la` |
| `msvc.makefile.includes/MODULES.msvc` | MSVC module list entry `$(X)hdt3540.dll` |
| `msvc.makefile.includes/MOD_RULES2.msvc` | MSVC link rule for `hdt3540.dll` |
| `hdteq.c` | Device aliases `3540-B1` and `3540-B2` -> `3540` |

### 4.2 CCW Command Reference (Phase 1 Implementation)
> **Note:** Phase 1 implements the verified S/370 base commands (`0x03`, `0x04`) plus standard 3540 command mappings. Because **GA21-9197** is not publicly OCR'd online, any unrecognized opcode is **always logged** (`UNHANDLED CCW=...`), and passing `debug` logs **every** CCW so Phase 2 can lock in 100% exact MVS 3.8J / DOS/VS modifiers from a live trace.

| Hex | Mnemonic | Immed | Argument / Payload | Ending Status | Behavior |
| :---: | :--- | :---: | :--- | :--- | :--- |
| `0x03` | `NOP` | Yes | None | `CE \| DE` | No-operation; succeeds even if drive is empty. |
| `0x04` | `SENSE` | No | Output: 2 bytes | `CE \| DE` | Transfers `dev->sense[0..1]` and clears sense buffer; succeeds even if empty. |
| `0x07` | `SEEK` | No | Input: 6B (`BBCCHH`), 4B (`00 CC 00 SS`), or 2B (`CC SS`) | `CE \| DE` (or `UC` + `SEEKCK`) | Positions `cur_track` (`0..76`) and optional `cur_sector` (`1..26`). |
| `0x31` | `SEARCH_ID_EQ` | No | Input: 5B (`CCHHR`) or 4B (`00 CC 00 SS`) | `CE \| DE \| SM` (or `UC` + `NO_REC`) | Locates target track/sector and sets Status Modifier (`CSW_SM`) on match. |
| `0x06` | `READ_DATA` | No | Output: up to 128 B | `CE \| DE` (+ `UX` if DDAM) | Reads current sector, advances sector; raises `CSW_UX` + `SNS1_DELDATA` on DDAM. |
| `0x0E` | `READ_DATA_DEL` | No | Output: up to 128 B | `CE \| DE` | Reads current sector including DDAM sectors without raising `CSW_UX`. |
| `0x02` | `READ_SEQ` | No | Output: up to 128 B | `CE \| DE` (+ `UX` if DDAM) | Sequential / IPL read of current sector, advances sector. |
| `0x12`, `0x92` | `READ_ID` | No | Output: 5 bytes (`CCHHR`) | `CE \| DE` | Returns current track/head/sector ID (`CC 00 00 SS`). |
| `0x05`, `0x01`, `0x15` | `WRITE_DATA` / `SEQ` / `VER` | No | Input: up to 128 B | `CE \| DE` (or `UC` + `WRTPROT`) | Pads short writes with `0x40`, clears DDAM/BADCRC, flushes image, advances sector. |
| `0x0D`, `0x1D` | `WRITE_DELETED` / `VER` | No | Input: up to 128 B | `CE \| DE` (or `UC` + `WRTPROT`) | Same as Write Data, but sets `DSK3540_SECFLG_DDAM` (`0x01`) for that sector. |
| `0x23`, `0x33`, `0x43`, `0x63` | `FEED` / `STACKER` | Yes | None | `CE \| DE` (or `CE \| DE \| UX`) | Flushes current diskette and loads next diskette from hopper; sets `UX` + `HOPPER_EMP` if empty. |
| *(other)* | *(unhandled)* | No | — | `UC` + `CMDREJ` | Logs `HHC3540I ... UNHANDLED CCW=...` with full hex dump. |

### 4.3 2-Byte Sense Data Reference
**Sense Byte 0 (Standard S/370):**
| Bit | Mask | Constant | Meaning |
| :-: | :---: | :--- | :--- |
| 0 | `0x80` | `DSK3540_SNS0_CMDREJ` | Command Reject (unrecognized opcode or write to RO diskette) |
| 1 | `0x40` | `DSK3540_SNS0_INTREQ` | Intervention Required (drive empty or stopped) |
| 2 | `0x20` | `DSK3540_SNS0_BUSOUT` | Bus-Out Check |
| 3 | `0x10` | `DSK3540_SNS0_EQUIPCK` | Equipment Check |
| 4 | `0x08` | `DSK3540_SNS0_DATACK` | Data Check (`BADCRC` flag or invalid record ID) |
| 5 | `0x04` | `DSK3540_SNS0_OVERRUN` | Overrun |
| 6 | `0x02` | `DSK3540_SNS0_TRKCOND` | Track Condition / Overrun |
| 7 | `0x01` | `DSK3540_SNS0_SEEKCK` | Seek Check (track outside `0..76`) |

**Sense Byte 1 (3540 Device-Specific):**
| Bit | Mask | Constant | Meaning |
| :-: | :---: | :--- | :--- |
| 0 | `0x80` | `DSK3540_SNS1_WRTPROT` | Write Protected / File Protected |
| 1 | `0x40` | `DSK3540_SNS1_DELDATA` | Deleted Data Record encountered |
| 4 | `0x08` | `DSK3540_SNS1_NO_REC` | No Record Found / ID Check |
| 5 | `0x04` | `DSK3540_SNS1_END_CYL` | End of Cylinder / Track |
| 6 | `0x02` | `DSK3540_SNS1_HOPPER_EMP` | Input Hopper Empty |

### 4.4 Console Messages (`HHC3540*`)
- `HHC3540I <dev>: Created blank <fmt> diskette '<path>' (VOLSER=<vol>)`
- `HHC3540I <dev>: Loaded '<path>' (<fmt> VOLSER=<vol> <RO|RW>) [<n>/<total>]`
- `HHC3540I <dev>: [UNHANDLED ]CCW=<xx> flg=<xx> chn=<xx> cnt=<n> prev=<xx> trk=<tt> sec=<ss> data=[...]`
- `HHC3540W <dev>: Hopper full (20 max), ignoring '<path>'`
- `HHC3540W <dev>: Truncated metadata/data in '<path>'`
- `HHC3540E <dev>: Cannot open/write diskette '<path>'`

---

## 5. Hercules Configuration & Console Usage

### 5.1 `hercules.cnf` Examples
```text
# Mount a single shared .d3540 diskette (simplest everyday usage)
000F  3540  diskettes/shared.d3540

# Create and mount a new blank formatted diskette (VOLSER=VOL001)
000F  3540  diskettes/vol001.d3540 init=VOL001

# Mount with CCW debug tracing enabled (for Phase 1->2 MVS verification)
000F  3540  diskettes/vol001.d3540 init=VOL001 debug

# Mount read-only
000F  3540  diskettes/archive.d3540 ro

# IBM 3540 Model B2 (two drives on adjacent unit addresses)
000E  3540-B2  diskettes/input1.d3540 diskettes/input2.d3540 ro
000F  3540-B2  diskettes/output1.d3540 init=OUT001

# Start empty (mount later with devinit)
000F  3540
```

### 5.2 Hercules Console Commands
- **Check drive & VOLSER status:** `devlist 000F`  
  Example output: `0:000F 3540 diskettes/vol001.d3540 [3540 d3540 vol=VOL001 trk=00 sec=01 RW hopper=1/1]`
- **Hot-swap / mount a different diskette:** `devinit 000F diskettes/other.d3540`
- **Enable Hercules channel-level CCW trace:** `t+000F` (disable with `t-000F`)

---

## 6. MVS 3.8J (TK5) Setup & Verification Workflow

1. **Back up** your TK5 `dasd/` directory and `SYS1.NUCLEUS(IEANUC01)`.
2. Add `DSK00F IODEVICE UNIT=3540,ADDRESS=00F` to `SYS1.SYSGEN.CNTL(IOGEN)` and run `IOGEN` (`RC=0000`).
3. Submit `3540/jcl/tk5_minigen_3540.jcl` (preserves RAKF and TK5 usermods).
4. Re-IPL MVS with `CLPA`, confirm `D U,,,00F,1` shows `00F 3540 O`, then vary online: `V 00F,ONLINE`.
5. Run `3540/jcl/tk5_test_3540.jcl` with `debug` enabled on `000F`.
6. Review `HHC3540I 000F:` lines in the Hercules log to verify every opcode, argument length, and sense check issued by MVS 3.8J's 3540 access method and ERP.

---

## 7. Building Locally & Safe Git Backout

### 7.1 Local Windows Build (MSVC / `hercules-helper-windows`)
From `e:\forks\hyperion-3800` (inside a Visual Studio Developer Command Prompt or via `hercules-helper-windows`):
- `hdt3540.dll` is automatically built alongside `hdt3800.dll` because `MODULES.msvc` and `MOD_RULES2.msvc` include `dsk3540.obj` -> `hdt3540.dll`.
- Confirm `hdt3540.dll` exists in the output `msvc.AMD64.bin` (or `msvc.debug.AMD64.bin`) directory next to `hercules.exe` and `hdt3800.dll`.

### 7.2 Linux Build (Autotools / `hercules-helper`)
- Run `./autogen.sh` (or `hercules-buildall.sh --auto --flavor=3800` once merged/pointed at the branch) so `Makefile.in` picks up `hdt3540.la` from `Makefile.am`.

### 7.3 Instant Backout to Working 3800-Only `master`
```powershell
git -C e:\forks\hyperion-3800 checkout master
```
`master` remains untouched at `d80234ea` until `feature/3540-diskette` is fully verified and you explicitly choose to merge it.
