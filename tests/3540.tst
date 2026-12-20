*Testcase IBM 3540 Diskette I/O Unit (hdt3540) and H3540DSK (.d3540) Format

mainsize    1
numcpu      1
archlvl     S/370
sysclear    # must FOLLOW archlvl command!

# Create a fresh single-file .d3540 diskette (VOLSER=TST354)
detach  001F
attach  001F  3540  "3540test.d3540"  init=TST354

# Common S/370 low-core PSWs and I/O driver at 0x200
r 00=0008000000000200       # Restart New PSW
r 68=000A00000000DEAD       # Program Check New PSW
r 78=000A000000000000       # I/O Interrupt New PSW (Wait = done)

r 200=41100500              # LA R1,X'500' (Channel program)
r 204=50100048              # ST R1,X'048' (CAW)
r 208=9C00001F              # SIO X'01F'
r 20C=4730021C              # BC 3,X'21C' (cc=2/3: FAIL)
r 210=47400218              # BC 4,X'218' (cc=1: CSW stored)
r 214=82000400              # LPSW X'400' (wait for I/O interrupt)
r 218=82000078              # LPSW X'078' (done)
r 21C=82000408              # LPSW X'408' (SIO failed)

r 400=020A000000000000      # Wait on I/O PSW
r 408=000A000000EEEEEE      # SIO failure PSW

# Seek & Search ID arguments
r 600=000000000000          # Seek Track 0
r 608=0000000007            # ID Track 0 Sector 7 (VOL1)
r 610=000000010000          # Seek Track 1
r 618=0001000001            # ID Track 1 Sector 1
r 620=0001000002            # ID Track 1 Sector 2

# Write payloads (EBCDIC)
r 800=C8C5D3D3D640F3F5F4F04040  # "HELLO 3540  "
r 880=C4C5D3C5E3C5C440          # "DELETED "

#----------------------------------------------------------------------
# TEST 1: NOP + Seek Track 0 + Search ID (0,7) + Read Data (VOL1)
#----------------------------------------------------------------------
r 500=0300000060000001      # NOP (CC|SLI)
r 508=0700060040000006      # Seek Track 0 (CC)
r 510=3100060840000005      # Search ID Equal (0,7) (CC)
r 518=0800051000000000      # TIC 0x510
r 520=0600070020000080      # Read Data 128 bytes -> 0x700 (SLI)

runtest 1

*Compare
r 44.4
*Want "Test 1 Good CSW" 0C000000
*Compare
r 700.A
*Want "Test 1 VOL1TST354" E5D6D3F1 E3E2E3F3 F5F4

#----------------------------------------------------------------------
# TEST 2: Write Data to Track 1 Sector 1, then Read Back
#----------------------------------------------------------------------
r 500=0700061040000006      # Seek Track 1
r 508=3100061840000005      # Search ID Equal (1,1)
r 510=0800050800000000      # TIC 0x508
r 518=0500080060000080      # Write Data 128 bytes from 0x800 (CC|SLI)
r 520=0700061040000006      # Seek Track 1
r 528=3100061840000005      # Search ID Equal (1,1)
r 530=0800052800000000      # TIC 0x528
r 538=0600090020000080      # Read Data 128 bytes -> 0x900 (SLI)

runtest 1

*Compare
r 44.4
*Want "Test 2 Good CSW" 0C000000
*Compare
r 900.A
*Want "Test 2 HELLO 3540" C8C5D3D3 D640F3F5 F4F0

#----------------------------------------------------------------------
# TEST 3: Write Deleted Data (0x0D) to Track 1 Sector 2
#----------------------------------------------------------------------
r 500=0700061040000006      # Seek Track 1
r 508=3100062040000005      # Search ID Equal (1,2)
r 510=0800050800000000      # TIC 0x508
r 518=0D00088020000080      # Write Deleted Data 128 bytes from 0x880

runtest 1

*Compare
r 44.4
*Want "Test 3 Write Deleted CSW" 0C000000

#----------------------------------------------------------------------
# TEST 4: Read Deleted Sector with Read Data (0x06) -> Expect UC (0x0E)
#         with Sense 0808 (Data Check + Special Record / DDAM)
#----------------------------------------------------------------------
r 500=0700061040000006      # Seek Track 1
r 508=3100062040000005      # Search ID Equal (1,2)
r 510=0800050800000000      # TIC 0x508
r 518=0600098020000080      # Read Data 128 bytes -> 0x980 (expect UC)

runtest 1

*Compare
r 44.4
*Want "Test 4 DDAM Unit Check CSW" 0E000000

# Verify Sense = 0x0808 (SNS0_DATACK | SNS1_SPECREC)
r 500=04000A0020000002      # Sense 2 bytes -> 0xA00

runtest 1

*Compare
r A00.2
*Want "Test 4 Sense DATACK+SPECREC" 0808

#----------------------------------------------------------------------
# TEST 5: Detach & Re-attach .d3540 (No init=) -> Verify Single-File
#         Persistence of BOTH Sector Data AND Deleted-Data Mark (DDAM)
#----------------------------------------------------------------------
detach  001F
attach  001F  3540  "3540test.d3540"

# 5A: Read Data (0x06) on Track 1 Sector 2 must STILL raise UC (DDAM persisted)
r 500=0700061040000006      # Seek Track 1
r 508=3100062040000005      # Search ID Equal (1,2)
r 510=0800050800000000      # TIC 0x508
r 518=06000A8020000080      # Read Data -> expect UC

runtest 1

*Compare
r 44.4
*Want "Test 5A Persisted DDAM UC" 0E000000

# 5B: Read Data & Deleted (0x0E) succeeds cleanly and returns "DELETED "
r 500=0700061040000006      # Seek Track 1
r 508=3100062040000005      # Search ID Equal (1,2)
r 510=0800050800000000      # TIC 0x508
r 518=0E000A8020000080      # Read Data & Deleted 128 bytes -> 0xA80

runtest 1

*Compare
r 44.4
*Want "Test 5B Read Deleted CSW" 0C000000
*Compare
r A80.8
*Want "Test 5B Persisted DELETED" C4C5D3C5 E3C5C440

#----------------------------------------------------------------------
# TEST 6: Re-attach Read-Only (ro) -> Write Rejected with UC + 8080
#----------------------------------------------------------------------
detach  001F
attach  001F  3540  "3540test.d3540"  ro

r 500=0700061040000006      # Seek Track 1
r 508=3100061840000005      # Search ID Equal (1,1)
r 510=0800050800000000      # TIC 0x508
r 518=0500080020000080      # Write Data -> expect UC

runtest 1

*Compare
r 44.4
*Want "Test 6 RO Write UC" 0E000000

r 500=04000B0020000002      # Sense 2 bytes -> 0xB00

runtest 1

*Compare
r B00.2
*Want "Test 6 Sense CMDREJ+WRTPROT" 8080

#----------------------------------------------------------------------
# TEST 7: Read ID (0x12) at Track 1 Sector 2 -> 00010000 02
#----------------------------------------------------------------------
r 500=0700061040000006      # Seek Track 1
r 508=3100062040000005      # Search ID Equal (1,2)
r 510=0800050800000000      # TIC 0x508
r 518=12000B2020000005      # Read ID 5 bytes -> 0xB20

runtest 1

*Compare
r 44.4
*Want "Test 7 Read ID CSW" 0C000000
*Compare
r B20.5
*Want "Test 7 ID CCHHR" 00010000 02

#----------------------------------------------------------------------
# TEST 8: Out-of-Range Seek (Track 99 = 0x63) -> UC + Sense 0100 (SEEKCK)
#----------------------------------------------------------------------
r 630=000000630000          # Invalid Track 99
r 500=0700063020000006      # Seek Track 99

runtest 1

*Compare
r 44.4
*Want "Test 8 Seek Check CSW" 0E000000

r 500=04000B4020000002      # Sense 2 bytes -> 0xB40

runtest 1

*Compare
r B40.2
*Want "Test 8 Sense SEEKCK" 0100

#----------------------------------------------------------------------
# TEST 9: Multi-Diskette Hopper Feed (0x23) & Hopper Empty
#----------------------------------------------------------------------
# Initialize second diskette image (VOLSER=HOP002)
detach  001F
attach  001F  3540  "3540hop2.d3540"  init=HOP002
detach  001F

# Load 2-diskette hopper: [3540test.d3540, 3540hop2.d3540]
attach  001F  3540  "3540test.d3540"  "3540hop2.d3540"

# Feed -> advances from diskette #1 (TST354) to #2 (HOP002)
r 500=2300000060000001      # Feed (CC|SLI)
r 508=0700060040000006      # Seek Track 0
r 510=3100060840000005      # Search ID Equal (0,7)
r 518=0800051000000000      # TIC 0x510
r 520=06000C0020000080      # Read VOL1 of diskette #2 -> 0xC00

runtest 1

*Compare
r 44.4
*Want "Test 9A Feed+Read CSW" 0C000000
*Compare
r C00.A
*Want "Test 9A VOL1HOP002" E5D6D3F1 C8D6D7F0 F0F2

# Second Feed -> hopper exhausted -> UX (0D000000) + Sense 4002
r 500=2300000020000001      # Feed (SLI)

runtest 1

*Compare
r 44.4
*Want "Test 9B Hopper Empty UX" 0D000001

r 500=04000C8020000002      # Sense 2 bytes -> 0xC80

runtest 1

*Compare
r C80.2
*Want "Test 9B Sense INTREQ+HOPPER_EMP" 4002

#----------------------------------------------------------------------
# TEST 10: Fresh Diskette DDR1 Labels (Track 0 Sectors 8..26) & 0x2F
#----------------------------------------------------------------------
detach  001F
attach  001F  3540  "3540test.d3540"

# 10A: Define Operation (0x2F) accepted with CE|DE
r 640=00000000
r 500=2F00064020000004      # Define Operation (4-byte parm, SLI)

runtest 1

*Compare
r 44.4
*Want "Test 10A Define Op 2F CSW" 0C000000

# 10B: Track 0 Sector 8 on fresh diskette is DDR1 with normal DAM (0C000000)
#      (Real IBM IEBDISKT reads Track 0 DDR1 with CCW 06 expecting 0C00)
r 648=0000000008            # ID Track 0 Sector 8 (DDR1)
r 500=0700060040000006      # Seek Track 0
r 508=3100064840000005      # Search ID Equal (0,8)
r 510=0800050800000000      # TIC 0x508
r 518=06000D0020000080      # Read Data -> expect normal 0C00

runtest 1

*Compare
r 44.4
*Want "Test 10B DDR1 Read Normal CSW" 0C000000
*Compare
r D00.4
*Want "Test 10B DDR1 Signature" C4C4D9F1

# 10C: Read Data & Deleted (0x0E) on Sector 8 returns "DDR1" (C4C4D9F1)
r 500=0700060040000006      # Seek Track 0
r 508=3100064840000005      # Search ID Equal (0,8)
r 510=0800050800000000      # TIC 0x508
r 518=0E000D0020000080      # Read Data & Deleted 128 bytes -> 0xD00

runtest 1

*Compare
r 44.4
*Want "Test 10C DDR1 Read Deleted CSW" 0C000000
*Compare
r D00.4
*Want "Test 10C DDR1 Signature" C4C4D9F1

#----------------------------------------------------------------------
# TEST 11: Hopper Manifest File (hopper=3540hop.lst)
#          Tests '#' and '*' comments, blank lines, quoted paths,
#          initial load (#1 = TST354), CCW 0x17 feed (#2 = HOP002),
#          and hopper exhaustion (UX + Sense 4002).
#----------------------------------------------------------------------
detach  001F
attach  001F  3540  hopper="3540hop.lst"

# 11A: Read VOL1 of diskette #1 (TST354) loaded from manifest
r 500=0700060040000006      # Seek Track 0
r 508=3100060840000005      # Search ID Equal (0,7)
r 510=0800050800000000      # TIC 0x508
r 518=06000D8020000080      # Read VOL1 -> 0xD80

runtest 1

*Compare
r 44.4
*Want "Test 11A Manifest Disk1 CSW" 0C000000
*Compare
r D80.A
*Want "Test 11A VOL1TST354" E5D6D3F1 E3E2E3F3 F5F4

# 11B: Feed (0x17) -> advances to diskette #2 (HOP002) from manifest
r 500=1700000060000001      # Feed 0x17 (CC|SLI)
r 508=0700060040000006      # Seek Track 0
r 510=3100060840000005      # Search ID Equal (0,7)
r 518=0800051000000000      # TIC 0x510
r 520=06000E0020000080      # Read VOL1 -> 0xE00

runtest 1

*Compare
r 44.4
*Want "Test 11B Manifest Feed+Read CSW" 0C000000
*Compare
r E00.A
*Want "Test 11B VOL1HOP002" E5D6D3F1 C8D6D7F0 F0F2

# 11C: Second Feed (0x17) -> hopper exhausted -> UX + Sense 4002
r 500=1700000020000001      # Feed 0x17 (SLI)

runtest 1

*Compare
r 44.4
*Want "Test 11C Manifest Hopper Empty UX" 0D000000

r 500=04000E8020000002      # Sense 2 bytes -> 0xE80

runtest 1

*Compare
r E80.2
*Want "Test 11C Sense INTREQ+HOPPER_EMP" 4002

detach  001F

*Done
