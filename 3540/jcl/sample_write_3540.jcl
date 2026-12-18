//WRT3540  JOB (01),'WRITE 3540 SAMPLE',CLASS=A,MSGCLASS=A,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//*===================================================================*
//* SAMPLE JCL: WRITING DATA TO AN IBM 3540 DISKETTE (.d3540)         *
//*                                                                   *
//* BEFORE RUNNING:                                                   *
//*   1. Mount a writable diskette in Hercules (or live via console): *
//*        devinit 001C diskettes/shared.d3540 init=SHARE1            *
//*   2. Vary the 3540 drive online in MVS:                           *
//*        /V 01C,ONLINE                                              *
//*                                                                   *
//* WHAT THIS SAMPLE DOES:                                            *
//*   - Reads records from //SYSUT1 (any 80-byte sequential dataset   *
//*     or inline DD * card deck)                                     *
//*   - Writes a Basic Data Exchange HDR1 directory entry to          *
//*     Track 0 Sector 8 (DSID=MYDATA  , BOE=01001, EOE=01026)        *
//*   - Writes each 80-byte input record to Track 1, Sectors 1..N     *
//*     (1 record per 128-byte sector, blank-padded)                  *
//*   - Updates EOD in HDR1 so sample_read_3540.jcl knows exact count *
//*                                                                   *
//* NOTE (ALTERNATIVE - MVS EXTERNAL DISKETTE WRITER):                *
//*   If your MVS system has the 3540 Diskette Writer started on 01C  *
//*   for SYSOUT class D, you can also write via plain IEBGENER:      *
//*     //SYSUT2 DD SYSOUT=D,DSID=(MYDATA,V),                         *
//*     //          DCB=(RECFM=FB,LRECL=80,BLKSIZE=80)                *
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
WRT3540  CSECT
         STM   R14,R12,12(R13)
         LR    R12,R15
         USING WRT3540,R12
         LA    R11,SAVEAREA
         ST    R13,4(R11)
         ST    R11,8(R13)
         LR    R13,R11
*
         OPEN  (SYSUT1,(INPUT),SYSPRINT,(OUTPUT),DSK3540,(UPDAT))
*
         LA    R3,1                R3 = CURRENT SECTOR (1..26)
         SR    R4,R4               R4 = RECORDS WRITTEN COUNT
*
*--- LOOP: READ 80-BYTE RECORDS FROM SYSUT1, WRITE TO TRACK 1 ---*
RDLOOP   GET   SYSUT1,INREC
         C     R3,=F'26'           MAX 26 SECTORS ON TRACK 1 IN SAMPLE
         BH    DONELOOP
*
         MVI   SECBUF,C' '
         MVC   SECBUF+1(127),SECBUF
         MVC   SECBUF(80),INREC    COPY 80-BYTE CARD INTO 128B SECTOR
         STC   R3,ID1+4            SET TARGET SECTOR NUMBER (1..26)
*
         LA    R1,CCWWRT
         ST    R1,IOBSTART
         XC    ECB,ECB
         EXCP  IOB
         WAIT  ECB=ECB
         CLI   ECB,X'7F'
         BNE   IOERR
*
         LA    R3,1(R3)            NEXT SECTOR
         LA    R4,1(R4)            INCREMENT RECORD COUNT
         B     RDLOOP
*
*--- WRITE HDR1 LABEL TO TRACK 0 SECTOR 8 WITH ACTUAL EOD ---*
DONELOOP CVD   R3,DWORD            CONVERT NEXT-FREE SECTOR TO EBCDIC
         UNPK  HDR1+77(2),DWORD+6(2)
         OI    HDR1+78,X'F0'       FIX ZONE ON LAST DIGIT
*
         LA    R1,CCWHDR
         ST    R1,IOBSTART
         XC    ECB,ECB
         EXCP  IOB
         WAIT  ECB=ECB
         CLI   ECB,X'7F'
         BNE   IOERR
*
*--- REPORT SUCCESS ON SYSPRINT ---*
         CVD   R4,DWORD
         UNPK  OKMSG+24(4),DWORD+5(3)
         OI    OKMSG+27,X'F0'
         PUT   SYSPRINT,OKMSG
         SR    R15,R15
         B     EXIT
*
IOERR    PUT   SYSPRINT,ERRMSG
         LA    R15,8
*
EXIT     LR    R2,R15
         CLOSE (SYSUT1,,SYSPRINT,,DSK3540)
         LR    R15,R2
         L     R13,4(R13)
         RETURN (14,12),RC=(15)
*
*--- CHANNEL PROGRAMS ---*
         DS    0D
CCWWRT   CCW   X'07',SEEK1,X'40',6       SEEK TRACK 1
         CCW   X'31',ID1,X'40',5         SEARCH ID EQUAL (1,R3)
         CCW   X'08',*-8,X'00',0         TIC *-8
         CCW   X'05',SECBUF,X'20',128    WRITE DATA (128 BYTES)
*
CCWHDR   CCW   X'07',SEEK0,X'40',6       SEEK TRACK 0
         CCW   X'31',ID008,X'40',5       SEARCH ID EQUAL (0,8)
         CCW   X'08',*-8,X'00',0         TIC *-8
         CCW   X'05',HDR1,X'20',128      WRITE HDR1 LABEL
*
SEEK0    DC    XL6'000000000000'
SEEK1    DC    XL6'000000010000'
ID008    DC    XL5'0000000008'           TRACK 0, SECTOR 8 (HDR1)
ID1      DC    XL5'0001000001'           TRACK 1, SECTOR N
*
*--- BASIC DATA EXCHANGE HDR1 LABEL (GA21-9182, 128 BYTES) ---*
HDR1     DC    CL4'HDR1'                 0..3   LABEL ID
         DC    CL1' '                    4      RESERVED
         DC    CL8'MYDATA  '             5..12  DSID (DATASET NAME)
         DC    CL9' '                    13..21 RESERVED
         DC    CL5'00080'                22..26 BLOCK LENGTH (80)
         DC    CL1' '                    27     FIXED UNBLOCKED
         DC    CL5'01001'                28..32 BOE = TRK 01 SEC 01
         DC    CL1' '                    33     128B PHYSICAL RECORD
         DC    CL5'01026'                34..38 EOE = TRK 01 SEC 26
         DC    CL1' '                    39     FIXED
         DC    CL34' '                   40..73 FLAGS / DATES
         DC    CL5'01001'                74..78 EOD (UPDATED AT RUN)
         DC    CL49' '                   79..127 RESERVED
*
*--- IOB / ECB / DCBS ---*
ECB      DC    F'0'
IOB      DS    0F
         DC    XL1'42'
         DC    XL3'000000'
         DC    A(ECB)
         DC    XL8'00'
IOBSTART DC    A(0)
         DC    A(DSK3540)
         DC    A(0)
         DC    F'0'
*
DSK3540  DCB   DDNAME=DSK3540,MACRF=E
SYSUT1   DCB   DDNAME=SYSUT1,DSORG=PS,MACRF=GM,EODAD=DONELOOP
SYSPRINT DCB   DDNAME=SYSPRINT,DSORG=PS,MACRF=PM,                      X
               RECFM=FB,LRECL=80,BLKSIZE=80
*
DWORD    DC    D'0'
INREC    DC    CL80' '
SECBUF   DC    CL128' '
OKMSG    DC    CL80'WRT3540 COMPLETE: WROTE 0000 RECORDS TO DSID=MYDATA'
ERRMSG   DC    CL80'WRT3540 ERROR: I/O FAILURE WRITING TO 3540 AT 01C'
SAVEAREA DC    18F'0'
*
R1       EQU   1
R2       EQU   2
R3       EQU   3
R4       EQU   4
R11      EQU   11
R12      EQU   12
R13      EQU   13
R14      EQU   14
R15      EQU   15
         END   WRT3540
/*
//LKED     EXEC PGM=IEWL,COND=(4,LT),PARM='LIST,MAP,LET'
//SYSLIN   DD  DSN=&&OBJSET,DISP=(OLD,DELETE)
//SYSLMOD  DD  DSN=&&LOAD(WRT3540),DISP=(NEW,PASS),UNIT=SYSDA,
//             SPACE=(TRK,(5,5,1))
//SYSUT1   DD  UNIT=SYSDA,SPACE=(TRK,(20,20))
//SYSPRINT DD  SYSOUT=A
//GO       EXEC PGM=*.LKED.SYSLMOD,COND=(4,LT)
//SYSPRINT DD  SYSOUT=A
//DSK3540  DD  UNIT=01C
//* REPLACE SYSUT1 BELOW WITH ANY SEQUENTIAL DATASET OR INLINE CARDS:
//SYSUT1   DD  *
RECORD 01 - HELLO FROM MVS 3.8J ON AN IBM 3540 8-INCH FLOPPY!
RECORD 02 - THIS SINGLE .D3540 FILE CAN BE SHARED WITH OTHER USERS.
RECORD 03 - JUST MOUNT IT WITH: DEVINIT 001F SHARED.D3540
RECORD 04 - END OF SAMPLE DATASET.
/*
//
