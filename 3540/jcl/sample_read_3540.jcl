//RD3540   JOB (01),'READ 3540 SAMPLE',CLASS=A,MSGCLASS=A,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//*===================================================================*
//* SAMPLE JCL: READING DATA FROM AN IBM 3540 DISKETTE (.d3540)       *
//*                                                                   *
//* BEFORE RUNNING:                                                   *
//*   1. Mount any .d3540 diskette in Hercules (can be read-only):    *
//*        devinit 001C diskettes/shared.d3540 ro                     *
//*   2. Vary the 3540 drive online in MVS:                           *
//*        /V 01C,ONLINE                                              *
//*                                                                   *
//* WHAT THIS SAMPLE DOES:                                            *
//*   1. Reads Track 0 Sector 7 (VOL1) and prints the Volume Serial   *
//*   2. Reads Track 0 Sector 8 (HDR1) and prints DSID, BOE, EOE, EOD *
//*   3. Reads every data sector from Track 1 Sector 1 up to EOD      *
//*      and prints the 80-byte records to //SYSPRINT                 *
//*      (flags any sector marked with a Deleted-Data Address Mark!)  *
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
RD3540   CSECT
         STM   R14,R12,12(R13)
         LR    R12,R15
         USING RD3540,R12
         LA    R11,SAVEAREA
         ST    R13,4(R11)
         ST    R11,8(R13)
         LR    R13,R11
*
         OPEN  (SYSPRINT,(OUTPUT),DSK3540,(INPUT))
*
*--- STEP 1: READ TRACK 0 SECTOR 7 (VOL1 LABEL) ---*
         MVI   ID0+4,7
         LA    R1,CCWRD0
         ST    R1,IOBSTART
         XC    ECB,ECB
         EXCP  IOB
         WAIT  ECB=ECB
         CLI   ECB,X'7F'
         BNE   IOERR
         MVC   VOLMSG+14(6),SECBUF+4
         PUT   SYSPRINT,VOLMSG
*
*--- STEP 2: READ TRACK 0 SECTOR 8 (HDR1 LABEL) ---*
         MVI   ID0+4,8
         LA    R1,CCWRD0
         ST    R1,IOBSTART
         XC    ECB,ECB
         EXCP  IOB
         WAIT  ECB=ECB
         CLI   ECB,X'7F'
         BNE   IOERR
         CLC   SECBUF(4),=CL4'HDR1'
         BNE   NOHDR
         MVC   HDRMSG+6(8),SECBUF+5      DSID
         MVC   HDRMSG+20(5),SECBUF+28    BOE
         MVC   HDRMSG+31(5),SECBUF+34    EOE
         MVC   HDRMSG+42(5),SECBUF+74    EOD
         PUT   SYSPRINT,HDRMSG
*
*--- PARSE 2-DIGIT EOD SECTOR NUMBER (HDR1 OFFSET 77..78) ---*
         PACK  DWORD,SECBUF+77(2)
         CVB   R5,DWORD            R5 = EOD SECTOR (STOP BEFORE R5)
         LA    R3,1                R3 = CURRENT SECTOR (1..26)
*
*--- STEP 3: READ DATA SECTORS FROM TRACK 1 ---*
RDLOOP   CR    R3,R5
         BNL   DONE
         C     R3,=F'26'
         BH    DONE
*
         STC   R3,ID1+4
         LA    R1,CCWRD1
         ST    R1,IOBSTART
         XC    ECB,ECB
         EXCP  IOB
         WAIT  ECB=ECB
*
*--- CHECK FOR DELETED-DATA ADDRESS MARK (UNIT EXCEPTION X'01') ---*
         TM    IOBCSW+4,X'01'
         BO    ISDEL
         CLI   ECB,X'7F'
         BNE   IOERR
         MVC   OUTLINE(80),SECBUF
         PUT   SYSPRINT,OUTLINE
         B     NEXTSEC
*
ISDEL    MVC   OUTLINE(12),=CL12'[DELETED]   '
         MVC   OUTLINE+12(68),SECBUF
         PUT   SYSPRINT,OUTLINE
*
NEXTSEC  LA    R3,1(R3)
         B     RDLOOP
*
NOHDR    PUT   SYSPRINT,NOHDRMSG
DONE     SR    R15,R15
         B     EXIT
*
IOERR    PUT   SYSPRINT,ERRMSG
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
CCWRD0   CCW   X'07',SEEK0,X'40',6       SEEK TRACK 0
         CCW   X'31',ID0,X'40',5         SEARCH ID EQUAL (0,SEC)
         CCW   X'08',*-8,X'00',0         TIC *-8
         CCW   X'06',SECBUF,X'20',128    READ DATA (128 BYTES)
*
CCWRD1   CCW   X'07',SEEK1,X'40',6       SEEK TRACK 1
         CCW   X'31',ID1,X'40',5         SEARCH ID EQUAL (1,SEC)
         CCW   X'08',*-8,X'00',0         TIC *-8
         CCW   X'06',SECBUF,X'20',128    READ DATA (128 BYTES)
*
SEEK0    DC    XL6'000000000000'
SEEK1    DC    XL6'000000010000'
ID0      DC    XL5'0000000007'
ID1      DC    XL5'0001000001'
*
*--- IOB / ECB / DCBS ---*
ECB      DC    F'0'
IOB      DS    0F
         DC    XL1'42'
         DC    XL3'000000'
         DC    A(ECB)
         DC    XL1'00'
IOBCSW   DC    XL7'00'
IOBSTART DC    A(0)
         DC    A(DSK3540)
         DC    A(0)
         DC    F'0'
*
DSK3540  DCB   DDNAME=DSK3540,MACRF=E
SYSPRINT DCB   DDNAME=SYSPRINT,DSORG=PS,MACRF=PM,                      X
               RECFM=FB,LRECL=80,BLKSIZE=80
*
DWORD    DC    D'0'
SECBUF   DC    CL128' '
OUTLINE  DC    CL80' '
VOLMSG   DC    CL80'DISKETTE VOL: ......'
HDRMSG   DC    CL80'DSID=........  BOE=.....  EOE=.....  EOD=.....'
NOHDRMSG DC    CL80'NO HDR1 DATASET FOUND ON TRACK 0 SECTOR 8'
ERRMSG   DC    CL80'RD3540 ERROR: I/O FAILURE READING 3540 AT 01C'
SAVEAREA DC    18F'0'
*
R1       EQU   1
R2       EQU   2
R3       EQU   3
R5       EQU   5
R11      EQU   11
R12      EQU   12
R13      EQU   13
R14      EQU   14
R15      EQU   15
         END   RD3540
/*
//LKED     EXEC PGM=IEWL,COND=(4,LT),PARM='LIST,MAP,LET'
//SYSLIN   DD  DSN=&&OBJSET,DISP=(OLD,DELETE)
//SYSLMOD  DD  DSN=&&LOAD(RD3540),DISP=(NEW,PASS),UNIT=SYSDA,
//             SPACE=(TRK,(5,5,1))
//SYSUT1   DD  UNIT=SYSDA,SPACE=(TRK,(20,20))
//SYSPRINT DD  SYSOUT=A
//GO       EXEC PGM=*.LKED.SYSLMOD,COND=(4,LT)
//SYSPRINT DD  SYSOUT=A
//DSK3540  DD  UNIT=01C
//
