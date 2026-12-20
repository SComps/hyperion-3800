# Configuring the IBM 3800-1 Printer (`hdt3800`) for MVS 3.8j TK5

This guide provides the complete, live-tested procedure for configuring and printing to the SDL-Hyperion **`hdt3800`** loadable module under **MVS 3.8j TK5**, covering:
1. Hercules configuration (`conf/tk5.cnf`) & optional host PBM overlays
2. MVS 3.8j TK5 hardware configuration using Rob Prins's **SMP4 `MINIGEN`** (preserving RAKF and all TK5 USERMODs)
3. Expanding `SYS1.IMAGELIB` and loading IBM's 3800-1 fonts & FCBs from `SYS1.AOSD0`
4. JES2 4.1 configuration (`SYS1.JES2PARM(JES2PARM)`)
5. JCL printing guide (ANSI carriage control `RECFM=FBA` vs. plain `RECFM=FB`, and `GS10` vs. `GF10`/`TN` character sets)

---

## 1. Hercules Configuration (`conf/tk5.cnf`)

### 1.1 Choosing a Device Address (CUU) in TK5
Standard TK5 uses `000C` (3505), `000D` (3525), `000E` (`PRINTER1` 1403), `000F` (`PRINTER2` 1403), `0002` (`PRINTER3` 3211), and `0015` (hardcopy). Address **`001E`** on Channel 0 is completely free and verified working with `hdt3800`.

### 1.2 Host Output Directory & Naming Pattern
Create an output directory (e.g., `prt3800/`) inside your TK5 folder. When attached to a directory, `hdt3800` automatically creates one compressed PDF per print job using the naming pattern:

```text
prt001e_YYYYMMDD_HHMMSS_0001.pdf
```

### 1.3 Device Statement in `conf/tk5.cnf`
Ensure `MODPATH` points to the directory containing `hdt3800.dll` (Windows) or `hdt3800.so`/`.la` (Linux). Hercules auto-loads `hdt3800` when `3800` is attached.

**Standard setup (no forms overlay):**
```text
001E    3800    prt3800/ wcgm=4 bts paper=14.875x11
```

**With optional host forms overlay directory (`overlay=` / `flash=`):**
```text
001E    3800    prt3800/ wcgm=4 bts paper=14.875x11 overlay=overlays/ flash=STD1
```
*(Omit `overlay=` and `flash=` if you do not want any forms overlay—nothing is flashed unless an overlay is mounted.)*

> [!TIP]
> To create a 1-bit monochrome PBM (`P4`) overlay matching the IBM 3800-1 `180 × 144` pel drum (`2677 × 1584` pels for `14.875" × 11.0"` paper) with ImageMagick:
> ```bash
> magick form_template.png -resize 2677x1584! -monochrome overlays/STD1.pbm
> ```

#### Supported `hdt3800` Options
| Option | Default | Description |
| :--- | :--- | :--- |
| `<path>` | `prt<cuu>.pdf` | Single `.pdf` file path, or directory path (`prt3800/`) for per-job `prt<cuu>_YYYYMMDD_HHMMSS_nnnn.pdf` splitting |
| `wcgm=2\|4` | `wcgm=4` | Writable Character Generation Modules (match `FEATURE=CGS2` for 4 WCGMs) |
| `bts` / `cfs` | `bts` | Burster-Trimmer-Stacker (`bts`, match `FEATURE=BURSTER`) vs. Continuous Forms Stacker (`cfs`) |
| `paper=WxH` | `14.875x11` | Form dimensions in inches (Width `6.5`–`14.875`, Height `3.5`–`11.0`) |
| `overlay=<dir>` | *(none)* | Host directory containing `.pbm` (`P4`/`P1`) forms overlay negatives |
| `flash=<name>` | *(none)* | Mount `<overlay_dir>/<name>.pbm` as the active forms overlay |
| `trc` / `notrc` | `notrc` | Enable/disable Table Reference Character (`OPTCD=J`) |
| `nosenseid` | *(enabled)* | Disable `0xE4` Sense ID (leave enabled for z/OS and z/VM; harmless on MVS 3.8j) |

### 1.4 Hot-Swapping `hdt3800.dll` Without Rebooting MVS
Because `hdt3800` is a loadable HDL module, you can upgrade it on a live running MVS system:
```text
detach 001E
rmmod hdt3800
```
Replace `hdt3800.dll` on disk, then re-attach and restart JES2's printer:
```text
attach 001E 3800 prt3800/ wcgm=4 bts paper=14.875x11
/$SPRT4
```

---

## 2. MVS 3.8j TK5 Hardware Configuration (SMP4 `MINIGEN`)

> [!IMPORTANT]
> **Why TK5 MUST use `MINIGEN` (do NOT submit `SYS1.STAGE1.IOGEN.OUTPUT` directly!):**
> TK5 applies **RAKF** and custom exits as **non-accepted SMP4 USERMODs** in `SYS1.LPALIB` and `SYS1.NUCLEUS` (they are not accepted into the DLIBs on `TK5DLB`). Submitting `SYS1.STAGE1.IOGEN.OUTPUT` directly overwrites `SYS1.LPALIB` and `IEANUCxx` from the DLIBs, breaking RAKF (`RAKF0001` / `IEF174I SYSTEM ERROR BEFORE JOB INITIATION`).
>
> Rob Prins's **SMP4 `MINIGEN`** workflow runs `JCLIN` + `APPLY SELECT(MINIGEN) BYPASS(ID)` against `SYS1.STAGE1.IOGEN.OUTPUT`, reassembling and relinking only the IOGEN modules **through SMP4**—preserving RAKF and every TK5 USERMOD automatically!

### 2.1 Back Up Your TK5 DASD Images First
Shut down TK5 cleanly (`/S SHUTDOWN`, then `quit` in Hercules) and back up `dasd/`:
```powershell
Copy-Item -Recurse -Force .\dasd .\dasd_backup_pre3800
```
Restart TK5 after backing up.

### 2.2 Automated Install via `tk5_install_3800.jcl` (Recommended)
The included JCL deck **`3800/jcl/tk5_install_3800.jcl`** automates the entire hardware install on a fresh TK5 system:
1. **`BAKNUC`**: Copies `SYS1.NUCLEUS(IEANUC01)` → `&&TMPNUC` → `IEANUC09` (note: `IEBCOPY` requires a temp PDS to duplicate a member inside the same PDS; `INDD=NUC,OUTDD=NUC` with `SELECT` triggers `IEB134I`).
2. **`ADD3800`**: Uses batch TSO `EDIT` (`IKJEFT01`) on `SYS1.SYSGEN.CNTL(IOGEN)` to:
   - Replace `NOTIFY=Z531415` with `USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01` (so RAKF doesn't reject Stage 1 under default account `PROD`).
   - Insert the single-line 3800-1 definition right after `ADDRESS=30F` (using multi-line TSO `EDIT` `INSERT` mode):
     ```text
     PRT01E   IODEVICE UNIT=3800,ADDRESS=01E,FEATURE=(BURSTER,CGS2)
     ```
3. **`SUBS1`**: Submits `SYS1.SYSGEN.CNTL(IOGEN)` (`A0611GEN`), generating `SYS1.STAGE1.IOGEN.OUTPUT` (`RC=0000`).
4. **`MINIGEN`** (submitted `TYPRUN=HOLD`): Runs SMP4 `JCLIN` + `APPLY SELECT(MINIGEN) BYPASS(ID)` including **`IECIOSCN`** (the IOS/UCB module) in `ASSEM(...)` so `IEANUC01` grows from `88C60` → **`88CD8`** with `01E 3800` included and RAKF intact!

#### Commands to Run:
1. From the Hercules console:
   ```text
   devinit 000C 3800/jcl/tk5_install_3800.jcl
   ```
2. Wait ~25 seconds for **`A0611GEN`** to end (`RC=0000`), then release **`MINIGEN`**:
   ```text
   /$A'MINIGEN'
   ```
3. Wait ~15 seconds for **`MINIGEN`** to end (~61,590 lines).
4. Optional sanity check in RPF on `SYS1.NUCLEUS`: confirm **`IEANUC01`** size is **`88CD8`** (`SC`) and `IEANUC09` (`88C60`) is your backup.

---

## 3. Expanding `SYS1.IMAGELIB` & Loading IBM 3800-1 Fonts

Standard TK5 allocates `SYS1.IMAGELIB` at only **6 tracks** (`ALTRK=6`, 0 secondary), which causes `SD37-04` when loading IBM's 3800-1 font library from `SYS1.AOSD0`.

### 3.1 Expand `SYS1.IMAGELIB` to 30 Tracks
1. Submit **`3800/jcl/tk5_expimg.jcl`** from the Hercules console:
   ```text
   devinit 000C 3800/jcl/tk5_expimg.jcl
   ```
   This allocates `SYS1.IMAGELIB.NEW` on `TK5RES` (`SPACE=(TRK,(30,15,45))`, `RECFM=U,BLKSIZE=1024`) and copies all existing members.
2. In RPF **Option `3.4`**, rename on `TK5RES`:
   - `SYS1.IMAGELIB` → `SYS1.IMAGELIB.BAK`
   - `SYS1.IMAGELIB.NEW` → `SYS1.IMAGELIB`

### 3.2 Copy All 51 IBM 3800-1 Modules from `SYS1.AOSD0`
Submit **`3800/jcl/tk5_load_fonts.jcl`** from the Hercules console:
```text
devinit 000C 3800/jcl/tk5_load_fonts.jcl
```
This copies all 51 IBM 3800-1 Character Arrangement Tables (`XTB1GS10`/`12`/`15`, `XTB1GF10`/`12`/`15`, `XTB1GU10`/`12`/`15`, `XTB1TN`, `XTB1PN`, `XTB1QN`, `XTB1DUMP`, `XTB1FM10`/`12`/`15`, etc.), GCM modules (`GRAF`, `GRAFSPC1`), and **`FCB3STD3`**, plus creates convenience copies **`FCB36`** (from `FCB3STD3`) and **`XTB1GT10`** (from `XTB1GS10`).

> [!NOTE]
> **Why `FCB=6` needed `FCB36` on the 3800 when it worked on 1403/3211:**
> - **1403 (`00E`/`00F`)**: No electronic FCB (used physical carriage tape), so JES2 ignores `FCB=6`.
> - **3211 (`002`)**: MVS prefixes `FCB2` → loads `FCB26` (shipped by IBM).
> - **3800 (`01E`)**: MVS prefixes `FCB3` → loads `FCB36` or `FCB3STD3`. IBM shipped `FCB3STD3`, and `tk5_load_fonts.jcl` also creates `FCB36` so both `FCB=6` and `FCB=STD3` work seamlessly.

---

## 4. JES2 4.1 Configuration (`SYS1.JES2PARM(JES2PARM)`)

In TK5, `PRINTER1` (`00E`), `PRINTER2` (`00F`), and `PRINTER3` (`002`) are already defined, and **`CLASS=L` is reserved for SYSLOG**. Use **`PRINTER4`** on **`CLASS=E`** (which TK5 defines as a standard `NOHOLD` output class):

1. Open **`SYS1.JES2PARM(JES2PARM)`** in RPF (`RFEEDIT`).
2. Bump line `000057`:
   ```text
   &NUMPRTS=4                             NO. OF LOCAL PRINTERS
   ```
3. Add **`PRINTER4`** right after `PRINTER3` (lines `000075`–`000076`):
   ```text
   PRINTER4     UNIT=01E,CLASS=E,FCB=6,UCS=TN,BURST,                      +
                AUTO,NOPAUSE,SEP,START
   ```
   > [!IMPORTANT]
   > In MVS 3.8j JES2 4.1, **do NOT use `FLASH=0000` or `TRKCELL=YES`** on `PRINTERn`—JES2 4.1 rejects both with `$HASP467 INVALID KEYWORD`. Use bare flags (`BURST`, `AUTO`, `NOPAUSE`, `SEP`, `START`) and keep `+` in column 72 on the first line.
4. Save `JES2PARM`, add `CMD $SPRT4` to `SYS1.PARMLIB(STARTSTD)` and `COM $P PRT4` to `SYS1.PARMLIB(SHUTNOW)` (handled automatically by [tk5_install_3800_3540.jcl](../tk5_install_3800_3540.jcl)), shut down MVS (`/S SHUTDOWN`), verify `001E 3800 ...` is in `conf/tk5.cnf`, re-IPL, and reply **`R 00,CLPA`** at `IEA101A`.
5. Verify on the Hercules console:
   ```text
   /D U,,,01E,1
   /$DU,PRT4
   ```
   Expected output: `01E 3800 O` and `$HASP000 PRINTER4 01E INACTIVE`.

---

## 5. Printing from JCL (Carriage Control & Fonts)

### 5.1 Choosing the Right Character Set (`CHARS=`)
| `CHARS=` | `SYS1.IMAGELIB` Member | Behavior |
| :--- | :--- | :--- |
| **`TN`** | `XTB1TN` | **Full uppercase + lowercase** 10-pitch text (best for comments, source code, and mixed-case listings) |
| **`GF10`** | `XTB1GF10` | Gothic 10-pitch **Folded** (folds lowercase to uppercase) |
| **`GS10`** | `XTB1GS10` | Authentic IBM **uppercase-only** 64-char Gothic 10-pitch (lowercase bytes map to `X'FF'` and print blank!) |
| **`GS12` / `GS15`** | `XTB1GS12` / `XTB1GS15` | Compressed 12-cpi / 15-cpi Gothic |
| **`DUMP`** | `XTB1DUMP` | High-density dump character set |

### 5.2 Plain `RECFM=FB` Dataset (e.g., `SYS1.JES2PARM`, Source Code, JCL)
**Do NOT put `RECFM=FBA` on `SYSUT2`** when copying a plain `RECFM=FB` file—otherwise JES2 will consume column 1 as a carriage-control character (cutting off `&`, `P`, `$`, etc.)!

```jcl
//PRTPLAIN JOB (1),'PRINT JES2PARM',CLASS=A,MSGCLASS=A,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//STEP1    EXEC PGM=IEBGENER
//SYSPRINT DD  SYSOUT=A
//SYSIN    DD  DUMMY
//SYSUT1   DD  DSN=SYS1.JES2PARM(JES2PARM),DISP=SHR
//SYSUT2   DD  SYSOUT=E,FCB=6,CHARS=TN
/*
```
*(Alternatively, `PGM=IEBPTPCH` automatically adds its own carriage-control column when printing PDS members.)*

### 5.3 Report with ANSI Carriage Control in Column 1 (`1`=Page Eject, `0`=Double Space, ` `=Single Space)
When your input data **already has** ANSI carriage control in column 1, add **`DCB=(RECFM=FBA,LRECL=80,BLKSIZE=80)`** on `SYSUT2`:

```jcl
//TEST3800 JOB (1),'IBM 3800-1 TEST',CLASS=A,MSGCLASS=A,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//PRINT1   EXEC PGM=IEBGENER
//SYSPRINT DD  SYSOUT=A
//SYSIN    DD  DUMMY
//SYSUT2   DD  SYSOUT=E,FCB=6,CHARS=TN,
//             DCB=(RECFM=FBA,LRECL=80,BLKSIZE=80)
//SYSUT1   DD  *
1IBM 3800 MODEL 1 LASER PRINTER TEST ON MVS 3.8J TK5
0Line 1: Printed via SDL-Hyperion hdt3800 loadable module
 Line 2: Rendered at 180x144 pel directly to compressed PDF
1PAGE 2: Top-of-form skip verification (ANSI '1' in column 1)
0End of IBM 3800-1 test job
/*
```

### 5.4 Useful JES2 & Hercules Operator Commands
```text
/$DU,PRT4                   * Display PRINTER4 status, FCB, CHARS, class
/$SPRT4                     * Start PRINTER4
/$PPRT4                     * Drain PRINTER4 after current job
/$TPRT4,C=6,T=TN            * Change default FCB=6 and CHARS=TN on the fly
/$TPRT4,Q=AE                * Let PRINTER4 print both Class A and Class E
devlist 001E                * Show PDF output path, WCGM count, flash, stacked pages
fcb 001E                    * Display active FCB channel stops
t+001E / t-001E             * Enable / disable live CCW trace on 001E
```

---

## 6. Forms Overlay & Text Alignment Offsets

To fine-tune alignment between printed text and optical forms flash overlays (`flash=<name>`), `hdt3800` accepts signed (positive or negative) horizontal and vertical offsets in `hercules.cnf` or live via `devinit`:

| Parameter | Target | Positive (`+`) | Negative (`-`) | Units |
| :--- | :--- | :--- | :--- | :--- |
| `xoffset=<val>` | Printed text (H) | Shift right | Shift left | pels (default, 180/in), `in`, or `mm` |
| `yoffset=<val>` | Printed text (V) | Shift down | Shift up | pels (default, 144/in), `in`, or `mm` |
| `flashx=<val>` | Flash overlay (H) | Shift right | Shift left | pels (default, 180/in), `in`, or `mm` |
| `flashy=<val>` | Flash overlay (V) | Shift down | Shift up | pels (default, 144/in), `in`, or `mm` |

Example (`hercules.cnf` or `devinit`):
```text
001E  3800  prt/3800/ overlay=overlays/ flash=INVOICE xoffset=-18 yoffset=+12 flashx=+0.05in flashy=-2mm
```
Active non-zero offsets are shown in `devlist 001E` as `off=(+x,+y) foff=(+fx,+fy)`.
