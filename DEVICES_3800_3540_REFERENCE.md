# Hercules Device Configuration Reference: IBM 3800-1 & IBM 3540

Complete configuration reference for the **`3800`** (`hdt3800`) IBM 3800 Model 1 Printing Subsystem and **`3540`** (`hdt3540`) IBM 3540 Diskette Input/Output Unit loadable device drivers in SDL-Hyperion.

---

## 1. Recommended Channel & Device Address Layout (TK5 / MVS 3.8J)

To keep Byte Multiplexor (Channel 0) and Block Multiplexor (Channel 1) devices cleanly separated and avoid all stock TK5 UCBs (`002`–`003`, `009`, `00C`–`00F`, `010`–`011`, `01F` console, `070`–`097`, `0B0`–`0C7`):

```text
# Channel 0 (Byte Multiplexor) - IBM 3540 Diskette Drives (Model B2 dual-drive pair)
001C  3540  diskettes/vol001.d3540 init=VOL001
001D  3540  diskettes/vol002.d3540 init=VOL002

# Channel 1 (Block Multiplexor) - IBM 3800-1 Laser Printers
011E  3800  prt3800/ wcgm=4 bts paper=14.875x11
#011F 3800  prt3800_2/ wcgm=4 bts paper=14.875x11
```

> **Note:** On MVS 3.8J / TK5, [tk5_install_3800_3540.jcl](tk5_install_3800_3540.jcl) generates UCBs for all four addresses (`01C`, `01D`, `11E`, `11F`). Any address you omit from `hercules.cnf` simply stays offline as a zero-cost placeholder until you attach it.

---

## 2. IBM 3800 Model 1 Printing Subsystem (`3800` / `hdt3800`)

Emulates an IBM 3800 Model 1 electrophotographic laser printer (`180 × 144` pel monochrome rasterizer) that streams compressed PDF 1.4 output directly to a single file or a per-job output directory. Supports MVS 3.8J (JES2 4.1 with native 12-byte `BFWSENS` `0x14` page tracking and auto-purge), z/OS, VM/370, and z/VM.

### Syntax

```text
<devnum>  3800  [<output_path>]  [option ...]
```

- **`<devnum>`**: 4-digit hex device address (e.g. `011E`, `011F`).
- **`<output_path>`**: First non-option argument. May be either:
  - **Directory path** (e.g. `prt3800/` or `D:/spool/prt3800`): Enables **Directory Mode** — splits output into one PDF per print job.
  - **File path** (e.g. `prt011e.pdf`): Enables **Single-File Mode** — appends all pages into one PDF file until the device is detached/reinitialized or Hercules exits.
  - **Omitted**: Defaults to `prt<devnum>.pdf` (e.g. `prt011e.pdf`) in the current working directory.

### Directory Mode Job Naming & Grouping
When `<output_path>` is a directory and `jobnames` is enabled (the default):
- **Single PDF per job**: Mid-job `Clear Printer (0x87)` font/FCB switches keep the PDF open until the JES2 `END` separator banner arrives (with a safety net that closes the prior PDF if a new job's `START` banner arrives first).
- **OS-agnostic banner sniffer**:
  - **MVS 3.8J & z/OS JES2**: Parses `START JOB <num> <jobname>` / `START JOBnnnnn <jobname>` (also `STC`/`TSU`) plus optional `USER=` from printed JCL on pages 0–3.
  - **VM/370 & z/VM CP**: Parses `USERID:` and `FILE:` from CP separator pages.
  - **Filename format**:
    - With user: `<USER>-<JOBNAME>-<JOBID>-<YYYYMMDD_HHMMSS>.pdf` (e.g. `HERC01-PRTSRC-JOB89-20261220_012436.pdf`)
    - Without user: `<JOBNAME>-<JOBID>-<YYYYMMDD_HHMMSS>.pdf` (e.g. `PRT3540E-JOB168-20261220_020528.pdf`)
    - Same-second collisions automatically append `_01`, `_02`, …, `_99`.
  - **Fallback**: Unrecognized OS banners, `SEP=NO`, raw EXCP output, or `nojobnames` cleanly use `prt<devnum>_<YYYYMMDD_HHMMSS>_<seq>.pdf`.

### Configuration Options

| Option | Values / Syntax | Default | Description |
| :--- | :--- | :---: | :--- |
| `<output_path>` | File or directory path | `prt<devnum>.pdf` | Destination PDF file (single-file mode) or existing directory (per-job split mode). |
| `wcgm=<n>` | `2` or `4` | `4` | Number of Writable Character Generation Modules (WCGMs). Use `wcgm=4` to match MVS `FEATURE=CGS2` (256 simultaneously printable characters across 4 loaded character sets); use `wcgm=2` for base 128-character Model 1. |
| `bts` | *(flag)* | **Default** | Enables **Burster-Trimmer-Stacker (BTS)** hardware feature. Match with MVS `FEATURE=BURSTER`. |
| `cfs` | *(flag)* | *(off)* | Selects **Continuous Forms Stacker (CFS)** instead of BTS (disables burster feature). |
| `trc` | *(flag)* | *(off)* | Forces **Table Reference Character (`OPTCD=J`)** mode on at device init, interpreting byte 0 of every write line (`0x00`–`0x03` or EBCDIC `'0'`–`'3'`) as the translate table selector (`0..3`). Normally controlled dynamically by the host via `SETPRT` / CCWs. |
| `notrc` | *(flag)* | **Default** | Disables initial TRC mode (byte 0 is treated as normal print data unless enabled by host channel program). |
| `nosenseid` | *(flag)* | *(Sense ID on)* | Disables CCW `0xE4` (**Sense ID**). By default `hdt3800` responds to `0xE4` with `FF 38 00 01 38 00 01` (IBM 3800 Model 1). Specify `nosenseid` for legacy OSes or diagnostics that expect Command Reject on `0xE4`. |
| `jobnames` | *(flag)* | **Default** | Enables OS-agnostic banner sniffing and job-representative PDF filenames in directory mode. |
| `nojobnames` | *(flag)* | *(off)* | Disables banner sniffing in directory mode; all PDFs are named `prt<devnum>_<YYYYMMDD_HHMMSS>_<seq>.pdf`. |
| `paper=<W>x<H>` | Width `6.5`–`14.875`, Height `3.5`–`11.0` (inches) | `14.875x11` | Physical form dimensions in inches (e.g. `paper=14.875x11` for standard wide continuous forms, `paper=8.5x11` for letter, `paper=11x8.5` for landscape letter). Determines PDF MediaBox and 180×144 pel canvas size. |
| `overlay=<dir>` | Host directory path | *(none)* | Host directory containing 1-bit **PBM (`P4` binary or `P1` ASCII)** optical forms overlay negatives (`.pbm`). Full paths up to `PATH_MAX` are supported. |
| `flash=<name>` | Overlay base name | *(none)* | Mounts `<overlay_dir>/<name>.pbm` (or `<overlay_dir>/<name>`) as the active optical forms flash negative at device initialization. Requires `overlay=<dir>`. |
| `xoffset=<val>` | Signed number + unit | `0` | Horizontal registration offset for printed text. Positive shifts **right**, negative shifts **left**. Units: `pels`/`pel`/`px` (default, at 180 dpi), `in` (inches), or `mm` (millimeters). Example: `xoffset=0.25in`, `xoffset=-18pels`, `xoffset=5mm`. |
| `yoffset=<val>` | Signed number + unit | `0` | Vertical registration offset for printed text. Positive shifts **down**, negative shifts **up**. Units: `pels`/`pel`/`px` (default, at 144 dpi), `in`, or `mm`. Example: `yoffset=0.1in`, `yoffset=-12pels`. |
| `flashx=<val>` | Signed number + unit | `0` | Horizontal registration offset for the mounted optical forms overlay bitmap (`+` right / `-` left; units: `pels`/`pel`/`px` at 180 dpi, `in`, `mm`). |
| `flashy=<val>` | Signed number + unit | `0` | Vertical registration offset for the mounted optical forms overlay bitmap (`+` down / `-` up; units: `pels`/`pel`/`px` at 144 dpi, `in`, `mm`). |

### Runtime Hercules Console Commands (`3800`)

```text
devlist 011E                                  # Show output path, WCGMs, paper size, flash, stacked page count
fcb 011E                                      # Display active Forms Control Buffer (FCB) channel stops
t+011E  /  t-011E                             # Enable / disable live Hercules CCW trace on 011E
devinit 011E prt3800/ wcgm=4 bts flash=INV1   # Hot-reinitialize 011E (closes open PDF, mounts new flash)
detach 011E                                   # Finalize/close open PDF and detach device
```

### Example `hercules.cnf` Entries (`3800`)

```text
# Standard MVS 3.8J / TK5 directory mode (auto job-named PDFs, 4 WCGMs, BTS, 14.875x11")
011E  3800  prt3800/ wcgm=4 bts paper=14.875x11

# Letter-size forms with optical forms overlay and fine alignment
011F  3800  prt3800_forms/ wcgm=4 bts paper=8.5x11 overlay=overlays/ flash=INVOICE xoffset=0.1in flashy=-6pels

# Single continuous PDF file (no per-job splitting)
011E  3800  prt/laser_all.pdf wcgm=4 cfs

# Directory mode with sequential timestamp filenames only (disable banner sniffing)
011E  3800  prt3800/ wcgm=4 bts nojobnames
```

---

## 3. IBM 3540 Diskette Input/Output Unit (`3540` / `hdt3540`)

Emulates an IBM 3540 Diskette Input/Output Unit (Models B1 single-drive and B2 dual-drive) supporting 8-inch IBM Diskette 1 Basic Data Exchange geometry (**77 tracks × 26 sectors × 128 bytes = 256,256 data bytes**), Deleted-Data Address Marks (DDAM), a 20-diskette autoloader hopper, and native MVS 3.8J `IEBDISKT`, `IEBDKWTR`/`IOEDKWTR`, and `IEBDKRDR`/`IOEDKRDR`.

### Syntax

```text
<devnum>  3540  [<image1> [<image2> ... <image20>]]  [option ...]
```

- **`<devnum>`**: 4-digit hex device address (e.g. `001C`, `001D`).
- **`<image1> ... <image20>`**: Up to **20** host diskette image paths loaded into the drive's autoloader hopper. Each image is auto-detected on load as either:
  - **`.d3540` (`H3540DSK` v1 single-file container, 258,368 bytes)**: Self-contained file embedding a 64-byte header, 2,048-byte per-sector DDAM/CRC metadata table, and 256,256 bytes of sector data. No sidecar files required.
  - **Raw `.img` (256,256 bytes)**: Plain sector-data image (Tracks 0–76, Sectors 1–26, 128 bytes/sector).
- **Omitted image paths**: Drive starts **empty** (`*empty*`). Basic Sense (`0x04`) and NOP (`0x03`) succeed; data I/O returns Unit Check with Intervention Required (`SNS0_INTREQ`) until a diskette is mounted via `devinit`.

### Configuration Options

| Option | Values / Syntax | Default | Description |
| :--- | :--- | :---: | :--- |
| `<file1> ... <file20>` | Up to 20 file paths | *(empty drive)* | Diskette image files in the autoloader hopper. Host `Feed` / `Eject` CCWs (`0x17`, `0x23`, `0x33`, `0x43`, `0x63`) flush the current diskette and advance to the next hopper slot. |
| `hopper=<manifest>` | Path to text manifest file | *(none)* | Loads up to 20 diskette image paths (one per line) into the autoloader hopper. Blank lines and `#` / `*` comment lines are ignored; optional surrounding `"..."` quotes are supported for paths with spaces. Can be combined with inline image paths up to the 20-diskette hopper limit. |
| `init=<VOLSER>` | 1–6 char VOLSER (uppercase EBCDIC) | *(none)* | If `<image1>` does not exist on disk, automatically creates and formats a blank IBM Diskette 1 Basic Data Exchange volume: Track 0 Sector 5 (`ERMAP`), Track 0 Sector 7 (`VOL1` + 6-char EBCDIC VOLSER, space-padded), and Track 0 Sectors 8–26 (`DDR1` empty directory entries with normal DAM). Ignored if `<image1>` already exists. |
| `raw` | *(flag)* | *(off — uses `.d3540`)* | When combined with `init=<VOLSER>`, creates a plain 256,256-byte raw `.img` file instead of the 258,368-byte `H3540DSK` `.d3540` container. Existing files are always format auto-detected regardless of `raw`. |
| `rw` | *(flag)* | **Default** | Mounts the drive read-write. Writes are flushed back to the host image file on eject, `devinit`, or detach/shutdown. |
| `ro` | *(flag)* | *(off)* | Mounts the drive **write-protected (read-only)**. Any write CCW (`0x01`, `0x05`, `0x0D`, `0x15`, `0x1D`, `0x21`) returns Unit Check with `SNS0_CMDREJ` and `SNS1_WRTPROT` (`0x80`). |
| `debug` | *(flag)* | *(off)* | Logs every CCW opcode, flags, chaining, byte count, track/sector, and payload bytes (`HHC3540I`) to the Hercules console. Unhandled opcodes are always logged regardless of `debug`. |

### Runtime Hercules Console Commands (`3540`)

```text
devlist 001C                                      # Show image format, VOLSER, track/sector, RO/RW, hopper slot
devinit 001C diskettes/e2e001.d3540 init=E2E001   # Hot-swap (and auto-format if missing) diskette in 001C
devinit 001C hopper=diskettes/batch.lst           # Load up to 20 diskettes from a hopper manifest file
devinit 001C diskettes/archive.d3540 ro           # Hot-swap a write-protected diskette
devinit 001C                                      # Eject diskette (flushes changes and leaves drive empty)
detach 001C                                       # Flush image and detach drive
```

### Example `hercules.cnf` Entries (`3540`)

```text
# Dual-drive IBM 3540 Model B2 (auto-formats blank .d3540 volumes if missing)
001C  3540  diskettes/vol001.d3540 init=VOL001
001D  3540  diskettes/vol002.d3540 init=VOL002

# Single drive with live CCW debug trace enabled
001C  3540  diskettes/test01.d3540 init=TEST01 debug

# Read-only existing diskette (auto-detects .d3540 or 256 KB raw .img)
001C  3540  diskettes/archive.d3540 ro

# Multi-diskette autoloader hopper (inline — Feed CCW advances disk1 -> disk2 -> disk3)
001C  3540  diskettes/disk1.d3540 diskettes/disk2.d3540 diskettes/disk3.d3540

# Multi-diskette autoloader hopper loaded from a manifest file (up to 20 diskettes)
001C  3540  hopper=diskettes/batch.lst

# Example diskettes/batch.lst manifest:
#   # Monthly payroll batch (comments start with # or *)
#   diskettes/payroll_01.d3540
#   diskettes/payroll_02.d3540
#   "diskettes/payroll archive 03.d3540"

# Create a plain 256,256-byte raw image instead of .d3540 container
001C  3540  diskettes/rawvol.img init=RAWVOL raw

# Empty drive (mount diskettes dynamically later via devinit 001C ...)
001D  3540
```

---

## 4. Related Documentation & MVS 3.8J / TK5 Installers

- **One-and-Done TK5 Installer (3800 + 3540)**: [tk5_install_3800_3540.jcl](tk5_install_3800_3540.jcl)
- **IBM 3800-1 TK5 Configuration Guide**: [3800/mvs38j_tk5_3800_config_guide.md](3800/mvs38j_tk5_3800_config_guide.md)
- **IBM 3540 TK5 Guide**: [3540/mvs38j_tk5_3540_guide.md](3540/mvs38j_tk5_3540_guide.md)
- **IBM 3540 Hardware Reference**: [3540/ibm_3540_reference.md](3540/ibm_3540_reference.md)
- **`.d3540` File Format Specification (`H3540DSK` v1)**: [3540/d3540_file_format_spec.md](3540/d3540_file_format_spec.md)
