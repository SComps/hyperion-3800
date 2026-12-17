# IBM 3540 Diskette Input/Output Unit (`hdt3540`) — MVS 3.8J / TK5 Guide

> **Branch:** `feature/3540-diskette` (isolated from `master` so you can back out anytime with `git checkout master`).

---

## 1. Hercules Configuration (`hercules.cnf`)

Add a `3540` device entry (e.g., at unit address `000F`, or two adjacent addresses for a Model B2):

```text
# Single 3540 drive with auto-formatted blank diskette + Phase 1 CCW debug trace
000F  3540  diskettes/vol001.img init=VOL001 debug

# Read-only existing diskette
000F  3540  diskettes/vol001.img ro

# Multi-diskette autoloader hopper (up to 20 diskettes; Feed CCW advances)
000F  3540  diskettes/disk1.img diskettes/disk2.img diskettes/disk3.img
```

### Supported Parameters
| Parameter | Description |
| :--- | :--- |
| `<file.img>` | Up to 20 diskette image paths (raw 256,256-byte IBM Diskette 1 format: 77 tracks × 26 sectors × 128 bytes). |
| `init=VOLSER` | If the first image file does not exist, automatically creates and formats a blank IBM Basic Data Exchange diskette with Track 0 Sector 5 (`ERMAP`) and Sector 7 (`VOL1` + 6-char EBCDIC VOLSER). |
| `ro` / `rw` | Write-protect (read-only) or read-write (default `rw`). |
| `debug` | Logs every CCW opcode, flags, byte count, track/sector, and payload bytes (`HHC3540I`) to the Hercules console. Unhandled opcodes are always logged regardless of `debug`. |

### Hot-Swap from Hercules Console
```text
devinit 000F diskettes/vol002.img
```

---

## 2. MVS 3.8J (TK5) Minigen Setup

1. **Back up** your TK5 `dasd/` directory and `SYS1.NUCLEUS(IEANUC01)`.
2. Edit `SYS1.SYSGEN.CNTL(IOGEN)` and add:
   ```asm
   DSK00F   IODEVICE UNIT=3540,ADDRESS=00F
   ```
3. Submit `SYS1.SYSGEN.CNTL(IOGEN)` and verify `RC=0000` (populates `SYS1.STAGE1.IOGEN.OUTPUT`).
4. **Do not** submit `SYS1.STAGE1.IOGEN.OUTPUT` directly. Submit [tk5_minigen_3540.jcl](jcl/tk5_minigen_3540.jcl) instead.
5. Re-IPL MVS with `CLPA` and verify `D U,,,00F,1` shows `00F  3540  O` (then `V 00F,ONLINE`).

---

## 3. Phase 1 CCW Verification Workflow

1. Enable `debug` on your `000F 3540` line in `hercules.cnf`.
2. Bring `00F` online in MVS (`V 00F,ONLINE`) and run [tk5_test_3540.jcl](jcl/tk5_test_3540.jcl) (or an EXCP/BSAM test).
3. Capture all `HHC3540I 000F:` lines from the Hercules log (especially any `UNHANDLED CCW=...` lines).
4. Use that exact trace to lock in any MVS 3.8J-specific 3540 CCW modifiers, argument formats, or Sense Byte 1 bits in Phase 2.
