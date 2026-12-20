# IBM 3540 Diskette Input/Output Unit (`hdt3540`) — MVS 3.8J / TK5 Guide

---

## 1. Hercules Configuration (`hercules.cnf`)

Add a `3540` device entry (default Option B channel layout: `001C` and `001D` on Channel 0 Byte Multiplexer):

```text
# Single 3540 drive with auto-formatted single-file .d3540 image + CCW trace
001C  3540  diskettes/vol001.d3540 init=VOL001 debug

# Read-only existing diskette (auto-detects .d3540 or plain 256 KB raw .img)
001C  3540  diskettes/vol001.d3540 ro

# Multi-diskette autoloader hopper inline (up to 20 diskettes; Feed CCW advances)
001C  3540  diskettes/disk1.d3540 diskettes/disk2.d3540 diskettes/disk3.d3540

# Multi-diskette autoloader hopper via manifest file (one path per line; # or * comments)
001C  3540  hopper=diskettes/batch.lst
```

### Single-File `.d3540` Container Format (`H3540DSK` v1)
All newly initialized diskettes use a single self-contained **258,368-byte** file that embeds both the 256 KB sector data and per-sector Deleted-Data Address Mark (DDAM) flags—no sidecar files required:

| Offset | Size | Contents |
| :--- | :---: | :--- |
| `0x0000` (`0`) | 64 bytes | Header: magic `"H3540DSK"`, version (`1`), flags (`0x0001` = RO), geometry (`77 × 26 × 128`), 8-byte ASCII VOLSER cache, reserved zeros |
| `0x0040` (`64`) | 2,048 bytes | Per-sector metadata table (first 2,002 bytes = 1 byte/sector: bit `0x01` = DDAM, bit `0x02` = simulated CRC/Data Check; 46 bytes zero-pad) |
| `0x0840` (`2112`) | 256,256 bytes | Sector data (Track 0 Sector 1 through Track 76 Sector 26, 128 bytes/sector) |

Plain 256,256-byte raw `.img` files remain transparently supported via magic-header auto-detection on load (or forced on creation with `raw`).

### Supported Parameters
| Parameter | Description |
| :--- | :--- |
| `<file.d3540>` | Up to 20 diskette image paths (auto-detects `H3540DSK` single-file format or plain 256,256-byte raw `.img`). |
| `hopper=<manifest>` | Text file listing up to 20 diskette image paths (one per line). Blank lines and `#` / `*` comments are ignored; optional `"..."` quotes supported for paths with spaces. |
| `init=VOLSER` | If the first image file does not exist, automatically creates and formats a blank single-file `.d3540` IBM Basic Data Exchange diskette with Track 0 Sector 5 (`ERMAP`) and Sector 7 (`VOL1` + 6-char EBCDIC VOLSER). |
| `raw` | With `init=VOLSER`, create a plain 256,256-byte raw image instead of `H3540DSK`. |
| `ro` / `rw` | Write-protect (read-only) or read-write (default `rw`). |
| `debug` | Logs every CCW opcode, flags, byte count, track/sector, and payload bytes (`HHC3540I`) to the Hercules console. Unhandled opcodes are always logged regardless of `debug`. |

### Hot-Swap from Hercules Console
```text
devinit 001C diskettes/vol002.d3540
devinit 001C hopper=diskettes/batch.lst
```

---

## 2. MVS 3.8J (TK5) Setup

### Option A: One-and-Done Combined 3800 + 3540 Installer (Recommended)
All runtime modifications land on **`TK5RES`** (`SYS1.NUCLEUS`, `SYS1.IMAGELIB`, `SYS1.LPALIB`, `SYS1.LINKLIB`, `SYS1.PROCLIB`) without touching `MVSSRC.SYM202.F23`:

1. **Back up** your TK5 `dasd/` directory.
2. Submit [tk5_install_3800_3540.jcl](../tk5_install_3800_3540.jcl):
   ```text
   devinit 000C E:\forks\hyperion-3800\tk5_install_3800_3540.jcl
   ```
   This single job automatically:
   - Backs up `SYS1.NUCLEUS(IEANUC01)` → `IEANUC09` and compresses `SYS1.NUCLEUS`.
   - Creates 3800 FCBs `FCB3STD3` and `FCB36` in `SYS1.IMAGELIB`.
   - Installs the `DSKWTR` started-task PROC into `SYS1.PROCLIB(DSKWTR)`.
   - Assembles & installs the 3540 LPA/ERP modules (`IGE0002C`, `IGG019VV`, `IGG019VW`) into `SYS1.LPALIB`.
   - Applies non-intrusive temporary `IEBUPDTE` patches (into `&&PATCHSRC`) for two known 1977–1978 IBM MVS 3.8J source issues in `MVSSRC.SYM202.F23`:
     - `IEBDISKT`: removes `,DESC=7` from 4 `WTOR` macros (rejected by TK5's `SYS1.MACLIB(WTOR)`).
     - `IOEDKWTR`: inserts `ST @14,SSIBPTR` at seq `00669500` (fixes IBM APAR `@ZA29643` regression that caused `SVC 99` `0478` on `DALSSREQ`).
   - Assembles & links `IEBDISKT`, `IOEDKRDR` (`ALIAS IEBDKRDR`), and `IOEDKWTR` (`ALIAS IEBDKWTR`) with `AC=1` into APF-authorized `SYS1.LINKLIB`.
   - Idempotently updates `SYS1.SYSGEN.CNTL(IOGEN)` with `01C`/`01D` (`3540`) and `11E`/`11F` (`3800`), configures `STARTSTD`, `SHUTNOW`, and `JES2PARM`, and submits one combined `A0611GEN` job (Stage 1 + SMP4 `MINIGEN` + `AMASPZAP` adding `IEBDKWTR` with `PPTKEY1` to `SYS1.LPALIB(IEFSD060)` CSECT `IEFSDPPT` at offset `00E0`).
3. Wait for `INSTBOTH` and `A0611GEN` to finish (`RC=0000`/`0004`).
4. Shut down (`/S SHUTDOWN`), ensure `conf/tk5.cnf` has `001C`/`001D` (`3540`) and `011E` (`3800`), and re-IPL with `/R 00,CLPA` (required to load the new LPA modules and `IEFSDPPT`). `STARTSTD` automatically varies `01C`/`01D` online and starts `PRINTER4` (`11E`).

### Option B: Individual 3540-Only JCLs
If you only want to install or rebuild individual 3540 pieces:
- [tk5_install_3540.jcl](jcl/tk5_install_3540.jcl) — 3540-only Stage 1 + SMP4 `MINIGEN`.
- [tk5_build_3540_lpa.jcl](jcl/tk5_build_3540_lpa.jcl) — Build `IGE0002C`, `IGG019VV`, `IGG019VW` → `SYS1.LPALIB`.
- [tk5_build_3540_utils.jcl](jcl/tk5_build_3540_utils.jcl) — Build `IEBDISKT`, `IOEDKRDR`/`IEBDKRDR`, `IOEDKWTR`/`IEBDKWTR` → `SYS1.LINKLIB` (`AC=1`).
- [tk5_zap_ppt_3540.jcl](jcl/tk5_zap_ppt_3540.jcl) — `AMASPZAP` `IEBDKWTR` (`PPTKEY1`) into `SYS1.LPALIB(IEFSD060)` CSECT `IEFSDPPT` offset `00E0` (run *after* `MINIGEN`, then re-IPL with `CLPA`).
- [tk5_install_dskwtr_proc.jcl](jcl/tk5_install_dskwtr_proc.jcl) — Install `DSKWTR` started-task PROC.

---

## 3. End-to-End Pure-JCL Verification (Zero User Assembler)

1. Mount a fresh diskette on `001C` and vary it online:
   ```text
   devinit 001C diskettes/e2e001.d3540 init=E2E001
   /V 01C,ONLINE
   ```
2. **Write to JES2 Class W with `DSID=TEST01`** — submit [tk5_e2e_1_write.jcl](jcl/tk5_e2e_1_write.jcl):
   ```text
   devinit 000C E:\forks\hyperion-3800\3540\jcl\tk5_e2e_1_write.jcl
   ```
3. **Flush Class W spool to 3540 diskette (`01C`)** — start the IBM 3540 Diskette Writer STC:
   ```text
   /S DSKWTR
   ```
   Wait for `IEB571I E2EWRT  ,TEST01   ON VOL(S) E2E001`, then stop it cleanly with `/P DSKWTR` (or let it idle).
4. **Read `TEST01` back from `01C` via `IEBDKRDR` and print on the IBM 3800 (`SYSOUT=E`)** — submit [tk5_e2e_3_read_3800.jcl](jcl/tk5_e2e_3_read_3800.jcl):
   ```text
   devinit 000C E:\forks\hyperion-3800\3540\jcl\tk5_e2e_3_read_3800.jcl
   ```
   > **Note:** `IEBDKRDR` requires a numeric `PARM='10'` (max associated datasets) to enable `DSID=` merging mode; without `PARM`, it runs in Direct mode and rejects `DSID=` with `IEB556E`.

### Additional Test JCLs
- [tk5_test_iebdiskt.jcl](jcl/tk5_test_iebdiskt.jcl) — Pure-JCL test of IBM `IEBDISKT` on `01C`.
- [sample_write_3540.jcl](jcl/sample_write_3540.jcl) / [sample_read_3540.jcl](jcl/sample_read_3540.jcl) — Low-level EXCP write/read samples.
- [tk5_test_3540_excp.jcl](jcl/tk5_test_3540_excp.jcl) — Low-level EXCP R/W + DDAM verification test.
