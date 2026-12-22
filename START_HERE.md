# Start Here — IBM 3800-1 Laser Printer & IBM 3540 Diskette Unit for Hercules (TK5)

Welcome! This package brings **two classic IBM System/370 peripherals that have never existed in Hercules before** to SDL-Hyperion 4.9.1 and MVS 3.8J (TK5):

- **IBM 3800 Model 1 Printing Subsystem (`3800` / `hdt3800`)** — IBM's landmark 1975 continuous-forms laser printer. Instead of plain text files, `hdt3800` renders true **180 × 144 pel** monochrome **PDF 1.4** pages with real IBM 3800 character sets, Forms Control Buffers (FCB), optional optical forms overlays (`flash=`), and native JES2 4.1 page tracking + automatic job-named PDFs (`PRIMES-JOB45-20261221_092342.pdf`).
- **IBM 3540 Diskette Input/Output Unit (`3540` / `hdt3540`)** — IBM's 1973 8-inch floppy diskette subsystem (Models B1/B2, 20-diskette autoloader hopper). Works natively with IBM's own MVS 3.8J utilities (**`IEBDISKT`**, **`IEBDKWTR` / `DSKWTR`**, and **`IEBDKRDR` / `DSKRDR`**) and uses a single self-contained **`.d3540`** file format (`258,368` bytes) with full Deleted-Data Address Mark (DDAM) support.
- **Companion Windows App — IBM 3741 Data Entry Station**: Want to key your own 8-inch `.d3540` diskettes the way 1970s data-entry operators did and feed them straight into MVS? Grab the standalone Windows app at **https://github.com/SComps/ibm-3741**.

---

## 1. Choose Your Setup Path (5 Minutes)

### Path A — Fastest: Drop-In Pre-Built `tk5res.390` (Fresh TK5)
If you are starting from a standard, unmodified MVS 3.8J TK5 installation:

1. **Back up** your existing `dasd/tk5res.390` and your Hercules folder.
2. **Copy `Hercules/`** from this archive (or copy `hdt3800.dll` and `hdt3540.dll` into your matching SDL-Hyperion 4.9.1 `MAX_CPU_ENGS=16` directory).
3. **Replace `dasd/tk5res.390`** with the pre-built `tk5res.390` from this archive (already has IOGEN, `CLPA`, core 3800 fonts, FCBs, `JES2PARM`, `STARTSTD`, `SHUTNOW`, `DSKWTR`, and all 3540 LPA/LINKLIB modules installed).
4. **Create two folders** inside your TK5 directory: `prt3800` and `diskettes` (and copy `WORK02.d3540` into `diskettes/`).
5. **Add the devices** to `conf/tk5.cnf` (see Section 2 below) and **IPL TK5**.

### Path B — Custom TK5: Run the One-and-Done Installer (`tk5_install_3800_3540.jcl`)
If you want to keep your own customized TK5 system (requires the **SRCCBT** / `SRC001` add-on installed so `MVSSRC.SYM202.F23` is available):

1. **Back up** your `dasd/` directory!
2. Copy the new `Hercules/` binaries into place and add the `3540` and `3800` lines to `conf/tk5.cnf` (Section 2).
3. With TK5 running, submit the single installer JCL:
   ```text
   devinit 000C tk5_install_3800_3540.jcl
   ```
   - `INSTBOTH` verifies `MVSSRC.SYM202.F23` exists (without ever modifying it), backs up `IEANUC01` → `IEANUC09`, creates FCBs, copies 9 core 3800 fonts, installs `DSKWTR` & `DSKRDR`, updates `STARTSTD` / `SHUTNOW` / `JES2PARM`, builds all 3540 LPA & LINKLIB modules, updates `IOGEN`, and automatically submits `A0611GEN` (Stage 1 + SMP4 `MINIGEN` + `IEFSDPPT` zap).
   - Wait for **both** `INSTBOTH` (`RC=0000`) and `A0611GEN` (`RC=0000`/`0004`) to finish.
4. Shut down (`/S SHUTDOWN`) and **re-IPL with `/R 00,CLPA`** (required once to load the new LPA modules and PPT entry).

---

## 2. Add the New Devices to `conf/tk5.cnf`

Add these lines to your Hercules configuration file (Option B layout keeps Byte Multiplexor Channel 0 and Block Multiplexor Channel 1 cleanly separated):

```text
# Channel 0 (Byte Multiplexor) - IBM 3540 Diskette Drives
001C  3540  diskettes/vol001.d3540 init=VOL001
001D  3540  diskettes/vol002.d3540 init=VOL002

# Channel 1 (Block Multiplexor) - IBM 3800-1 Laser Printer
011E  3800  prt3800/ wcgm=4 bts paper=14.875x11
#011F 3800  prt3800_2/ wcgm=4 bts paper=14.875x11
```

- On IPL, `STARTSTD` automatically varies **`01C` and `01D` online** and starts **`PRINTER4` (`11E`, Class `E`)** with zero operator prompts.
- On shutdown (`/S SHUTDOWN`), `SHUTNOW` automatically drains `PRT4` cleanly.

---

## 3. Your First Two Tests (2 Minutes)

### Test 1 — Print to the IBM 3800 Laser Printer (`SYSOUT=E`)
Submit any JCL job with `SYSOUT=E` (for example, printing `SYS1.JES2PARM(JES2PARM)`):
```jcl
//HELLO38  JOB (01),'TEST 3800',CLASS=A,MSGCLASS=A,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//STEP1    EXEC PGM=IEBGENER
//SYSPRINT DD  SYSOUT=A
//SYSIN    DD  DUMMY
//SYSUT1   DD  DSN=SYS1.JES2PARM(JES2PARM),DISP=SHR
//SYSUT2   DD  SYSOUT=E
//
```
Within a second, JES2 logs `$HASP150 HELLO38 ON PRINTER4` and `$HASP250 HELLO38 IS PURGED`, and a job-named PDF (`HELLO38-JOB<n>-<YYYYMMDD_HHMMSS>.pdf`) appears in `prt3800/`!

### Test 2 — Compile & Run COBOL Directly from 8-Inch Diskette `WORK02.d3540`
1. Mount the included sample diskette on `001C`:
   ```text
   devinit 001C diskettes/WORK02.d3540
   ```
2. Submit the runner JCL from **`work02_cobol_demo_guide.pdf`** — it reads Dataset 1 (`PRIMJCL`) and Dataset 2 (`PRIMSRC`, an ANSI COBOL program) right off `WORK02.d3540`, compiles and runs it via `COBUCG`, and prints all **367 prime numbers up to 2500** (`2`–`2477`) directly to the IBM 3800 laser printer (`prt3800/PRIMES-JOB<n>-....pdf`)!

---

## 4. Which Guide Should I Read Next?

| Document | Best For |
| :--- | :--- |
| **`START_HERE.pdf`** *(this guide)* | 5-minute overview, setup paths, `tk5.cnf` lines, and first two tests |
| **`work02_cobol_demo_guide.pdf`** | Complete `WORK02.d3540` walkthrough — explains every JCL card, `DLM=XX`, `PARM='10'`, `DSID=`, and `IEBDKRDR` parameter in plain English |
| **`DEVICES_3800_3540_REFERENCE.pdf`** | Every `hercules.cnf` option & runtime console command for `3800` and `3540` (including `paper=`, `flash=`, `jobnames`, `hopper=<manifest>`) |
| **`mvs38j_tk5_3800_config_guide.pdf`** | Deep dive into MVS 3.8J / JES2 4.1 configuration, FCBs, character sets, and optical forms overlays on the 3800-1 |
| **`mvs38j_tk5_3540_guide.pdf`** | Deep dive into MVS 3.8J 3540 utilities (`IEBDISKT`, `DSKWTR`, `DSKRDR`), writing to diskettes, and individual installer JCLs |
| **`d3540_file_format_spec.pdf`** | Byte-level binary specification of `.d3540` (`H3540DSK` v1) containers and IBM Track 0 Basic Data Exchange labels (for tool/emulator authors) |
| **`ibm_3540_reference.pdf`** | IBM 3540 hardware architecture, CCW opcodes, and sense-byte reference |
