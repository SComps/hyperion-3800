//EXCP3540 JOB (01),'TEST 3540 EXCP',CLASS=A,MSGCLASS=A,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//*===================================================================*
//* MVS 3.8J ASSEMBLER EXCP TEST FOR IBM 3540 (HDT3540 AT 01C)        *
//*                                                                   *
//* TESTS:                                                            *
//*   1. Read Track 0 Sector 7 (VOL1 label) and print to SYSPRINT     *
//*   2. Write 128-byte record to Track 1 Sector 1, read back, verify *
//*   3. Write Deleted Data to Track 1 Sector 2, verify Read Data     *
//*      returns Unit Exception (X'01') and Read Deleted succeeds     *
//*                                                                   *
//* PREREQUISITE:                                                     *
//*   Ensure 01C is online in MVS (/V 01C,ONLINE) and mounted in      *
//*   Hercules: 001C 3540 diskettes/vol001.d3540 init=VOL001 debug    *
//*===================================================================*
//ASM      EXEC PGM=IFOX00,PARM='NODECK,LOAD'
//SYSLIB   DD  DSN=SYS1.MACLIB,DISP=SHR
//SYSUT1   DD  UNIT=SYSDA,SPACE=(TRK,(20,20))
//SYSUT2   DD  UNIT=SYSDA,SPACE=(TRK,(20,20))
//SYSUT3   DD  UNIT=SYSDA,SPACE=(TRK,(20,20))
//SYSPRINT DD  SYSOUT=A
//SYSGO    DD  DSN=&&OBJSET,DISP=(MOD,PASS),UNIT=SYSDA,
//             SPACE=(80,(200,50))
//SYSIN    DD  *
TST3540  CSECT
         STM   R14,R12,12(R13)
         LR    R12,R15
         USING TST3540,R12
         LA    R11,SAVEAREA
         ST    R13,4(R11)
         ST    R11,8(R13)
         LR    R13,R11
*
         OPEN  (SYSPRINT,(OUTPUT),DSK3540,(UPDAT))
*
*--- TEST 1: READ TRACK 0 SECTOR 7 (VOL1) ---*
         LA    R1,CCW1
         ST    R1,IOBSTART
         XC    ECB,ECB
         EXCP  IOB
         WAIT  ECB=ECB
         CLI   ECB,X'7F'
         BNE   ERR1
         MVC   PRTLINE+0(14),=CL14'TEST1 VOL1:   '
         MVC   PRTLINE+14(32),RDBUF
         PUT   SYSPRINT,PRTLINE
*
*--- TEST 2: WRITE + READ BACK TRACK 1 SECTOR 1 ---*
         LA    R1,CCW2W
         ST    R1,IOBSTART
         XC    ECB,ECB
         EXCP  IOB
         WAIT  ECB=ECB
         CLI   ECB,X'7F'
         BNE   ERR2
*
         XC    RDBUF,RDBUF
         LA    R1,CCW2R
         ST    R1,IOBSTART
         XC    ECB,ECB
         EXCP  IOB
         WAIT  ECB=ECB
         CLI   ECB,X'7F'
         BNE   ERR2
         CLC   RDBUF(32),WRBUF
         BNE   ERR2
         MVC   PRTLINE+0(14),=CL14'TEST2 R/W OK: '
         MVC   PRTLINE+14(32),RDBUF
         PUT   SYSPRINT,PRTLINE
*
*--- TEST 3: WRITE DELETED DATA TO TRACK 1 SECTOR 2 ---*
         LA    R1,CCW3W
         ST    R1,IOBSTART
         XC    ECB,ECB
         EXCP  IOB
         WAIT  ECB=ECB
         CLI   ECB,X'7F'
         BNE   ERR3
*
*--- TEST 4: READ DELETED SECTOR WITH READ DATA (EXPECT UX) ---*
         LA    R1,CCW3R
         ST    R1,IOBSTART
         XC    ECB,ECB
         EXCP  IOB
         WAIT  ECB=ECB
         TM    IOBCSW+4,X'01'      UNIT EXCEPTION EXPECTED
         BZ    ERR4
         MVC   PRTLINE(80),=CL80'TEST3/4 DDAM UNIT EXCEPTION OK'
         PUT   SYSPRINT,PRTLINE
*
*--- TEST 5: READ DELETED SECTOR WITH READ DATA & DELETED ---*
         XC    RDBUF,RDBUF
         LA    R1,CCW4R
         ST    R1,IOBSTART
         XC    ECB,ECB
         EXCP  IOB
         WAIT  ECB=ECB
         CLI   ECB,X'7F'
         BNE   ERR5
         MVC   PRTLINE+0(14),=CL14'TEST5 RDEL OK:'
         MVC   PRTLINE+14(32),RDBUF
         PUT   SYSPRINT,PRTLINE
*
         SR    R15,R15
         B     EXIT
*
ERR1     MVC   PRTLINE(80),=CL80'FAIL: TEST1 READ VOL1'
         B     FAILOUT
ERR2     MVC   PRTLINE(80),=CL80'FAIL: TEST2 WRITE/READ TRACK 1 SEC 1'
         B     FAILOUT
ERR3     MVC   PRTLINE(80),=CL80'FAIL: TEST3 WRITE DELETED TRACK 1 SEC2'
         B     FAILOUT
ERR4     MVC   PRTLINE(80),=CL80'FAIL: TEST4 EXPECTED UNIT EXCEPTION'
         B     FAILOUT
ERR5     MVC   PRTLINE(80),=CL80'FAIL: TEST5 READ DATA & DELETED'
FAILOUT  PUT   SYSPRINT,PRTLINE
         LA    R15,8
*
EXIT     LR    R2,R15
         CLOSE (SYSPRINT,,DSK3540)
         LR    R15,R2
         L     R13,4(R13)
         RETURN (14,12),RC=(15)
*
*--- CHANNEL PROGRAMS ---*
         DS    0D
CCW1     CCW   X'07',SEEK0,X'40',6       SEEK TRK 0
         CCW   X'31',ID007,X'40',5       SEARCH ID EQ (0,7)
         CCW   X'08',*-8,X'00',0         TIC *-8
         CCW   X'06',RDBUF,X'20',128     READ DATA (VOL1)
*
CCW2W    CCW   X'07',SEEK1,X'40',6       SEEK TRK 1
         CCW   X'31',ID101,X'40',5       SEARCH ID EQ (1,1)
         CCW   X'08',*-8,X'00',0         TIC *-8
         CCW   X'05',WRBUF,X'20',128     WRITE DATA
*
CCW2R    CCW   X'07',SEEK1,X'40',6       SEEK TRK 1
         CCW   X'31',ID101,X'40',5       SEARCH ID EQ (1,1)
         CCW   X'08',*-8,X'00',0         TIC *-8
         CCW   X'06',RDBUF,X'20',128     READ DATA
*
CCW3W    CCW   X'07',SEEK1,X'40',6       SEEK TRK 1
         CCW   X'31',ID102,X'40',5       SEARCH ID EQ (1,2)
         CCW   X'08',*-8,X'00',0         TIC *-8
         CCW   X'0D',DELBUF,X'20',128    WRITE DELETED DATA
*
CCW3R    CCW   X'07',SEEK1,X'40',6       SEEK TRK 1
         CCW   X'31',ID102,X'40',5       SEARCH ID EQ (1,2)
         CCW   X'08',*-8,X'00',0         TIC *-8
         CCW   X'06',RDBUF,X'20',128     READ DATA (EXPECT UX)
*
CCW4R    CCW   X'07',SEEK1,X'40',6       SEEK TRK 1
         CCW   X'31',ID102,X'40',5       SEARCH ID EQ (1,2)
         CCW   X'08',*-8,X'00',0         TIC *-8
         CCW   X'0E',RDBUF,X'20',128     READ DATA & DELETED
*
*--- SEEK / ID ARGUMENTS ---*
SEEK0    DC    XL6'000000000000'
SEEK1    DC    XL6'000000010000'
ID007    DC    XL5'0000000007'
ID101    DC    XL5'0001000001'
ID102    DC    XL5'0001000002'
*
*--- IOB / ECB / DCBS ---*
ECB      DC    F'0'
IOB      DS    0F
IOBFLAG1 DC    XL1'42'                   CMD CHAINING + UNRELATED
IOBFLAG2 DC    XL1'00'
IOBSENS0 DC    XL1'00'
IOBSENS1 DC    XL1'00'
IOBECBPT DC    A(ECB)
IOBFLAG3 DC    XL1'00'
IOBCSW   DC    XL7'00'
IOBSTART DC    A(0)
IOBDCBPT DC    A(DSK3540)
IOBRESTR DC    A(0)
IOBINCAM DC    H'0'
IOBERRCT DC    H'0'
*
DSK3540  DCB   DDNAME=DSK3540,MACRF=E
SYSPRINT DCB   DDNAME=SYSPRINT,DSORG=PS,MACRF=PM,                      X
               RECFM=FB,LRECL=80,BLKSIZE=80
*
WRBUF    DC    CL128'HELLO FROM MVS 3.8J EXCP TO IBM 3540 DISKETTE!'
DELBUF   DC    CL128'DELETED-DATA RECORD TEST ON TRACK 1 SECTOR 2'
RDBUF    DC    CL128' '
PRTLINE  DC    CL80' '
SAVEAREA DC    18F'0'
*
R0       EQU   0
R1       EQU   1
R2       EQU   2
R11      EQU   11
R12      EQU   12
R13      EQU   13
R14      EQU   14
R15      EQU   15
         END   TST3540
/*
//LKED     EXEC PGM=IEWL,COND=(4,LT),PARM='LIST,MAP,LET'
//SYSLIN   DD  DSN=&&OBJSET,DISP=(OLD,DELETE)
//SYSLMOD  DD  DSN=&&LOAD(TST3540),DISP=(NEW,PASS),UNIT=SYSDA,
//             SPACE=(TRK,(5,5,1))
//SYSUT1   DD  UNIT=SYSDA,SPACE=(TRK,(20,20))
//SYSPRINT DD  SYSOUT=A
//GO       EXEC PGM=*.LKED.SYSLMOD,COND=(4,LT)
//SYSPRINT DD  SYSOUT=A
//DSK3540  DD  UNIT=01C
//
