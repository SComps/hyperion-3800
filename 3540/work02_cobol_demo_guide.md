# Running the `WORK02.d3540` COBOL Primes Demo on MVS 3.8J (TK5)

Step-by-step guide and complete JCL / parameter reference for running the two-dataset **`WORK02.d3540`** IBM Diskette 1 sample on MVS 3.8J (TK5) using the **IBM 3540 Diskette I/O Unit (`hdt3540`)** and printing its output on the **IBM 3800-1 Laser Printer (`hdt3800`)**.

---

## 1. What Is on `WORK02.d3540`?

`WORK02.d3540` (`VOLSER=WORK02`, `H3540DSK` v1 container, 258,368 bytes) contains **two** IBM Basic Data Exchange data sets in its Track 0 directory:

| Dataset # | Track 0 Slot | `DSID` | Extent (`BOE`–`EOE`, `EOD`) | LRECL | Contents |
| :---: | :---: | :--- | :--- | :---: | :--- |
| **1** | Sector 8 | `PRIMJCL` | Track 01 (`01001`–`01026`, `EOD=01007`) | `80` | 6-card `COBUCG` compile-and-go JCL (`JOB PRIMES`) referencing Dataset 2 (`DSID=PRIMSRC`) and routing output to `SYSOUT=E` (IBM 3800) |
| **2** | Sector 9 | `PRIMSRC` | Tracks 02–04 (`02001`–`04026`, `EOD=04012`) | `80` | 63-line ANSI COBOL (`IKFCBL00`) program that calculates and displays all **367 prime numbers up to 2500** (`2` through `2477`) |

Dataset 1 (`PRIMJCL`) itself contains:
```jcl
//PRIMES   JOB (01),'COBOL PRIMES 2500',CLASS=A,MSGCLASS=A,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//STEP1    EXEC COBUCG
//COB.SYSIN DD *,DSID=PRIMSRC,VOL=SER=WORK02
//GO.SYSOUT DD SYSOUT=E
//
```

---

## 2. Step-by-Step Instructions

### Step 1 — Mount `WORK02.d3540` in Hercules
From the Hercules console (or HTTP console), mount `WORK02.d3540` on 3540 drive `001C` (or `001D`):

```text
devinit 001C diskettes/WORK02.d3540
```

Verify the mount with `devlist 001C` (expected: `vol=WORK02`). If `01C` is not already online in MVS, vary it online from the MVS console:

```text
/V 01C,ONLINE
```
*(If you installed with `tk5_install_3800_3540.jcl`, `STARTSTD` automatically varies `01C`/`01D` online and starts `PRINTER4` on `11E` at IPL.)*

### Step 2 — Submit the Runner JCL via the Card Reader
Save one of the two JCL decks below as `run_work02.jcl` and submit it through Hercules reader `000C`:

```text
devinit 000C run_work02.jcl
```

#### Option A — Using `SYS1.PROCLIB(DSKRDR)` (Installed by Latest `tk5_install_3800_3540.jcl`)
```jcl
//RUNWORK2 JOB (01),'RUN WORK02 COBOL',CLASS=A,MSGCLASS=A,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//*-------------------------------------------------------------------*
//* STAGE 1: READ DATASET 1 (PRIMJCL) FROM WORK02 (01C)               *
//* STAGE 2: FEED PRIMJCL INTO DSKRDR TO MERGE DATASET 2 (PRIMSRC)    *
//* STAGE 3: COMPILE & RUN COBOL PRIMES -> PRINT ON IBM 3800 (E)      *
//*-------------------------------------------------------------------*
//STAGE1   EXEC DSKRDR,UNIT=01C,ADS=10
//RDR.IEFRDER DD DATA,DLM=XX
//RUNWK2B  JOB (01),'MERGE PRIMSRC',CLASS=A,MSGCLASS=A,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//STAGE2   EXEC DSKRDR,UNIT=01C,ADS=10
//RDR.IEFRDER DD DATA,DSID=PRIMJCL,VOL=SER=WORK02
//
XX
//
```

#### Option B — Standalone `PGM=IEBDKRDR` (Works Without `SYS1.PROCLIB(DSKRDR)`)
Use this form if you are running on a `TK5RES` snapshot that does not yet have the `DSKRDR` cataloged procedure:
```jcl
//RUNWORK2 JOB (01),'RUN WORK02 COBOL',CLASS=A,MSGCLASS=A,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//STAGE1   EXEC PGM=IEBDKRDR,PARM='10'
//SYSDATA  DD  UNIT=01C
//SYSUT2   DD  SYSOUT=(A,INTRDR)
//SYSUT3   DD  UNIT=SYSDA,SPACE=(TRK,(10,5,5))
//IEFRDER  DD  DATA,DLM=XX
//RUNWK2B  JOB (01),'MERGE PRIMSRC',CLASS=A,MSGCLASS=A,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//STAGE2   EXEC PGM=IEBDKRDR,PARM='10'
//SYSDATA  DD  UNIT=01C
//SYSUT2   DD  SYSOUT=(A,INTRDR)
//SYSUT3   DD  UNIT=SYSDA,SPACE=(TRK,(10,5,5))
//IEFRDER  DD  DATA,DSID=PRIMJCL,VOL=SER=WORK02
//
XX
//
```

*(If you mounted `WORK02.d3540` on drive `001D` instead of `001C`, change `UNIT=01C` to `UNIT=01D` in both stages.)*

---

## 3. Detailed Breakdown of Every Program, DD, and Parameter

### 3.1 `EXEC PGM=IEBDKRDR,PARM='10'` (IBM 3540 Diskette Reader)
`IEBDKRDR` (alias of `IOEDKRDR` in `SYS1.LINKLIB`, APF-authorized `AC=1`) is IBM's MVS 3.8J Diskette Reader utility. It scans an input JCL stream (`IEFRDER`), intercepts any `DD *` or `DD DATA` cards that carry a `DSID=` parameter, reads those data sets from the 3540 drive (`SYSDATA`), merges them inline into the JCL stream, and writes the resulting complete JCL job to `SYSUT2` (normally JES2 `INTRDR`).

| Parameter / Mode | Value | Explanation |
| :--- | :---: | :--- |
| **`PARM='10'`** | Numeric `1`–`99` | **Associated Data Set (ADS) Mode.** Specifies the maximum number of `DSID=` data sets (`ADS#`) that `IEBDKRDR` may stage and merge in a single job stream. Here `10` allows up to 10 `DSID=` datasets. |
| *(omitted or `PARM='0'`)* | `0` | **Direct Mode.** Disables `DSID=` merging. If a JCL stream contains `DSID=` when `PARM` is omitted, `IEBDKRDR` rejects it with **`IEB556E`**. |

### 3.2 `EXEC DSKRDR,UNIT=01C,ADS=10` (Cataloged Procedure)
`SYS1.PROCLIB(DSKRDR)` is a convenience wrapper around `IEBDKRDR`:
```jcl
//DSKRDR   PROC UNIT=01C,CLASS=A,ADS=10,WORK=SYSDA,IN=NULLFILE
//RDR      EXEC PGM=IEBDKRDR,PARM='&ADS'
//SYSDATA  DD   UNIT=&UNIT
//SYSUT2   DD   SYSOUT=(&CLASS,INTRDR)
//SYSUT3   DD   UNIT=&WORK,SPACE=(TRK,(10,5,5))
//IEFRDER  DD   DSN=&IN,DISP=SHR
```

| Symbolic Parameter | Default | Purpose |
| :--- | :---: | :--- |
| `UNIT=` | `01C` | 3-digit MVS unit address of the IBM 3540 drive (`01C` or `01D`). |
| `CLASS=` | `A` | JES2 output class for the `INTRDR` submission (`SYSOUT=(&CLASS,INTRDR)`). |
| `ADS=` | `10` | Passed to `PARM='&ADS'` on `IEBDKRDR` (maximum associated data sets). |
| `WORK=` | `SYSDA` | DASD esoteric unit for `SYSUT3` temporary PDS staging space. |
| `IN=` | `NULLFILE` | Input JCL dataset when invoked from the console via `/S DSKRDR,IN='HERC01.JCL(MYJOB)'`. Overridden in batch with `//RDR.IEFRDER DD DATA,DLM=XX`. |

### 3.3 Required DD Statements for `IEBDKRDR`

| DD Name | Example | Purpose & Rules |
| :--- | :--- | :--- |
| **`SYSDATA`** | `//SYSDATA DD UNIT=01C` | Allocates the physical IBM 3540 diskette drive (`01C` or `01D`) used to read `DSID=` data sets. Must point to a 3540 UCB (otherwise `IEBDKRDR` fails with `IEB543I`). |
| **`SYSUT2`** | `//SYSUT2 DD SYSOUT=(A,INTRDR)` | Output destination for the merged JCL job stream. Routing to `(A,INTRDR)` submits the resulting job directly into JES2 for execution. |
| **`SYSUT3`** | `//SYSUT3 DD UNIT=SYSDA,SPACE=(TRK,(10,5,5))` | Temporary **Partitioned Data Set (PDS)** work area (note the 3rd subparameter `5` directory blocks) where `IEBDKRDR` stages associated data sets read from the 3540 before merging them into `SYSUT2`. **Do not add a `DCB=` parameter** — `IEBDKRDR` opens `SYSUT3` internally with `RECFM=VB`, and supplying `DCB=(RECFM=FB,...)` causes an `S013` / `IEC141I` open failure. |
| **`IEFRDER`** | `//IEFRDER DD DATA,DLM=XX` | Input JCL stream scanned by `IEBDKRDR`. May be an inline `DD DATA,DLM=...` stream, a DASD sequential dataset/PDS member, or a card reader. |

### 3.4 Understanding `DD DATA,DLM=XX` and the Closing `XX` Card

In MVS JCL, there are two ways to embed inline card data:
- **`DD *`** — Reads inline cards until JES2 encounters **either `/*` or `//`** in columns 1–2. Because of this, `DD *` **cannot** safely contain embedded JCL statements (a `//JOB` card immediately terminates `DD *`).
- **`DD DATA`** — Reads inline cards **including `//` JCL statements**, stopping only at `/*` in columns 1–2.
- **`DD DATA,DLM=XX`** — Overrides the default `/*` terminator with a custom **2-character delimiter** (`XX`). JES2 treats *every* line literally—including `//` JCL cards, `//` null statements, and `/*` cards—until it encounters a line beginning with **`XX`** in columns 1–2.

In `RUNWORK2`, the `IEFRDER` stream contains an entire inner JCL job (`//RUNWK2B JOB ...` through its trailing `//` null card), so `DLM=XX` ensures JES2 passes the entire inner job intact to `IEBDKRDR` and only closes `IEFRDER` when it hits the standalone `XX` line. Any 2-character delimiter that cannot appear in columns 1–2 of your payload works (e.g., `XX`, `ZZ`, `$$`, `@@`).

### 3.5 Understanding `DSID=` and `VOL=SER=` (and Why Stage 2 Uses `DD DATA` While `PRIMJCL` Uses `DD *`)

| Statement | Explanation |
| :--- | :--- |
| `//RDR.IEFRDER DD DATA,DSID=PRIMJCL,VOL=SER=WORK02` | Tells Stage 1 `IEBDKRDR` to pull dataset **`PRIMJCL`** from 3540 volume **`WORK02`** and expand it inline as `RUNWK2B`'s `RDR.IEFRDER` input. **`DD DATA`** is mandatory here because `PRIMJCL` contains `//` JCL cards (`//PRIMES JOB ...`); using `DD *` would truncate the stream at the very first `//` card. |
| `//COB.SYSIN DD *,DSID=PRIMSRC,VOL=SER=WORK02` | Tells Stage 2 `IEBDKRDR` to pull dataset **`PRIMSRC`** from 3540 volume **`WORK02`** and expand it inline as the COBOL compiler's `SYSIN`. **`DD *`** works cleanly here because ANSI COBOL source never has `//` or `/*` in columns 1–2. |
| **`VOL=SER=WORK02`** | Instructs `IEBDKRDR` to verify Track 0 Sector 7 (`VOL1`) on the mounted diskette matches `WORK02`. If the wrong diskette is mounted, `IEBDKRDR` ejects it (`CCW 0x17`) and requests `WORK02`. |

### 3.6 Inside `PRIMJCL`: `EXEC COBUCG` and `SYSOUT=E`
- **`EXEC COBUCG`**: Standard TK5 cataloged procedure (`SYS1.PROCLIB(COBUCG)`) that runs two steps:
  1. **`COB` (`PGM=IKFCBL00`)** — IBM OS/VS ANSI COBOL compiler reading `//COB.SYSIN` (`PRIMSRC` from `WORK02`).
  2. **`GO` (`PGM=LOADER,COND=(5,LT,COB)`)** — In-memory link-edit and execute (runs automatically if compile RC ≤ 4).
- **`//GO.SYSOUT DD SYSOUT=E`**: Routes all COBOL `DISPLAY` output to JES2 Class **`E`**, which is serviced by **`PRINTER4`** (`UNIT=11E`, IBM 3800-1 laser printer).

---

## 4. Why Two `IEBDKRDR` Stages?

Because **both** the JCL (`PRIMJCL`) and the COBOL source (`PRIMSRC`) live on the diskette:
1. **Stage 1 (`RUNWORK2`)** reads Dataset 1 (`PRIMJCL`) off `WORK02` and submits `RUNWK2B` to `INTRDR` with `PRIMJCL` expanded as `RUNWK2B`'s input stream.
2. **Stage 2 (`RUNWK2B`)** scans `PRIMJCL`, sees `//COB.SYSIN DD *,DSID=PRIMSRC,VOL=SER=WORK02`, reads Dataset 2 (`PRIMSRC`) off `WORK02`, and submits the complete compile-and-go job **`PRIMES`** to `INTRDR`.
3. **Stage 3 (`PRIMES`)** compiles `PRIMSRC` with `IKFCBL00`, executes it via `LOADER`, prints the 43-line primes table to **`PRINTER4` (`11E`)**, and auto-purges immediately.

---

## 5. Expected Console & 3800 Output

On the MVS / Hercules console you should see:
```text
JOB   43  $HASP100 RUNWORK2 ON READER1     RUN WORK02 COBOL
JOB   44  $HASP100 RUNWK2B  ON INTRDR      MERGE PRIMSRC
JOB   45  $HASP100 PRIMES   ON INTRDR      COBOL PRIMES 2500
JOB   45  $HASP150 PRIMES   ON PRINTER4        43 LINES
JOB   45  $HASP250 PRIMES   IS PURGED
          $HASP160 PRINTER4 INACTIVE - CLASS=E
```

In your 3800 output directory (`prt3800/`), a single job-named PDF is created:
- **`PRIMES-JOB<n>-<YYYYMMDD_HHMMSS>.pdf`**
- Page 1: JES2 `START` banner (`PRIMES`, `COBOL PRIMES 2500`, `PRINTER4`)
- Page 2: All **367 prime numbers** from `2` to `2477` (10 per row) + `TOTAL PRIMES UP TO 2500:    367`
- Page 3: JES2 `END` banner

---

## 6. Quick Troubleshooting

| Symptom | Cause & Fix |
| :--- | :--- |
| `IEF452I DSKRDR JOB NOT RUN - JCL ERROR` | `SYS1.PROCLIB(DSKRDR)` is not installed on your `TK5RES`. Use **Option B** (standalone `PGM=IEBDKRDR`) above, or run the latest `tk5_install_3800_3540.jcl`. |
| `IEB556E` from `IEBDKRDR` | `PARM='10'` was omitted (defaults to Direct Mode `ADS#=0`, which rejects `DSID=`). |
| `IEF244I ... SYSDATA MUST WAIT FOR UNIT 01C` | `01C` is still allocated to an active `DSKWTR` task or offline. Run `/V 01C,ONLINE` or use `UNIT=01D` with `devinit 001D diskettes/WORK02.d3540`. |
| `IEB530I INVALID VOL1 LABEL` / wrong volume | Make sure `WORK02.d3540` is mounted on the unit specified by `UNIT=` (`devlist 001C` should show `vol=WORK02`). |
