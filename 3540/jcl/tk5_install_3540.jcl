//INST3540 JOB (01),'INSTALL 3540 TK5',CLASS=A,MSGCLASS=A,REGION=4096K,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//*===================================================================*
//* PRODUCTION ALL-IN-ONE TK5 IBM 3540 INSTALLER (SINGLE-DECK, AUTO)  *
//*                                                                   *
//* WHAT THIS DECK DOES AUTOMATICALLY (ZERO MANUAL STEPS):            *
//*   1. BAKNUC  - Backs up SYS1.NUCLEUS(IEANUC01) -> IEANUC08        *
//*                (preserves IEANUC09 if used by 3800 install)       *
//*   2. GEN3540 - Idempotently updates SYS1.SYSGEN.CNTL(IOGEN) with  *
//*                DSK01C IODEVICE UNIT=3540,ADDRESS=01C (removing    *
//*                any prior DSK01C line first), and submits ONE      *
//*                combined A0611GEN job (Stage 1 + SMP4 MINIGEN)     *
//*                authenticated as USER=HERC01,PASSWORD=CUL8TR so    *
//*                RAKF never rejects it and no manual /$A is needed! *
//*   3. SAVEIOG - Saves the updated IOGEN back to SYS1.SYSGEN.CNTL   *
//*                                                                   *
//* HOW TO RUN (FROM HERCULES CONSOLE ON TK5):                        *
//*   1. devinit 000C e:\forks\hyperion-3800\3540\jcl\tk5_install_3540.jcl
//*   2. Wait for INST3540 and A0611GEN to complete (RC=0000/0004).   *
//*   3. Shut down (/S SHUTDOWN), ensure conf/tk5.cnf has:            *
//*        001C  3540  diskettes/vol001.d3540 init=VOL001 debug       *
//*      re-IPL, and reply /R 00,CLPA.                                *
//*   4. Verify and vary online: /D U,,,01C,1  then  /V 01C,ONLINE    *
//*===================================================================*
//*
//* STEP 1: BACK UP IEANUC01 -> IEANUC08 (VIA &&TMPNUC)
//*
//BAKNUC   EXEC PGM=IEBCOPY
//SYSPRINT DD  SYSOUT=A
//SYSUT3   DD  UNIT=SYSDA,SPACE=(CYL,(2,2))
//SYSUT4   DD  UNIT=SYSDA,SPACE=(CYL,(2,2))
//NUC      DD  DSN=SYS1.NUCLEUS,DISP=SHR
//TMPNUC   DD  DSN=&&TMPNUC,DISP=(NEW,DELETE),UNIT=SYSDA,
//             SPACE=(CYL,(2,1,5)),DCB=SYS1.NUCLEUS
//SYSIN    DD  *
  COPY INDD=NUC,OUTDD=TMPNUC
  SELECT MEMBER=(IEANUC01)
  COPY INDD=TMPNUC,OUTDD=NUC
  SELECT MEMBER=((IEANUC01,IEANUC08,R))
/*
//*
//* STEP 2: UPDATE IOGEN IDEMPOTENTLY + SUBMIT COMBINED STAGE1+MINIGEN
//*
//GEN3540  EXEC ASMFCG,COND=(4,LT),PARM.ASM='NODECK,OBJECT'
//ASM.SYSIN DD *
GEN3540  CSECT
         STM   R14,R12,12(R13)
         LR    R12,R15
         USING GEN3540,R12
         LA    R11,SAVEAREA
         ST    R13,4(R11)
         ST    R11,8(R13)
         LR    R13,R11
*
         OPEN  (INIOGEN,(INPUT),MINICNTL,(INPUT),                      X
               OUTIOGEN,(OUTPUT),INTRDR,(OUTPUT))
*
*--- WRITE GUARANTEED AUTHENTICATED JOB CARD TO INTRDR ---*
         PUT   INTRDR,JOBCRD1
         PUT   INTRDR,JOBCRD2
*
         SR    R4,R4               R4 = 0: SKIPPING OLD JOB CARDS
         SR    R5,R5               R5 = 0: DSK01C NOT YET INSERTED
*
*--- MAIN LOOP: READ SYS1.SYSGEN.CNTL(IOGEN) ---*
RDLOOP   GET   INIOGEN,CARD
*
*--- IDEMPOTENCY: SKIP ANY EXISTING DSK01C LINE ---*
         CLC   CARD(6),=CL6'DSK01C'
         BE    RDLOOP
*
*--- COPY TO UPDATED IOGEN MEMBER BUFFER ---*
         PUT   OUTIOGEN,CARD
*
*--- DETECT FIRST // EXEC CARD TO BEGIN INTRDR STREAM ---*
         LTR   R4,R4
         BNZ   CHKNULL
         CLC   CARD(2),=CL2'//'
         BNE   CHK30F
         LA    R6,CARD+2
         LA    R7,60
EXLP     CLC   0(6,R6),=CL6' EXEC '
         BE    GOTEXEC
         LA    R6,1(R6)
         BCT   R7,EXLP
         B     CHK30F
*
GOTEXEC  LA    R4,1                START EMITTING TO INTRDR
*
*--- DO NOT EMIT TRAILING NULL JCL CARD (// + BLANKS) TO INTRDR ---*
CHKNULL  CLC   CARD(2),=CL2'//'
         BNE   EMITRDR
         CLC   CARD+2(70),BLANKS
         BE    CHK30F
*
EMITRDR  PUT   INTRDR,CARD
*
*--- INSERT DSK01C RIGHT AFTER ADDRESS=30F ---*
CHK30F   LTR   R5,R5
         BNZ   RDLOOP
         LA    R6,CARD
         LA    R7,60
A30LP    CLC   0(11,R6),=CL11'ADDRESS=30F'
         BE    INS3540
         LA    R6,1(R6)
         BCT   R7,A30LP
         B     RDLOOP
*
INS3540  LA    R5,1
         PUT   OUTIOGEN,DSKCRD
         LTR   R4,R4
         BZ    RDLOOP
         PUT   INTRDR,DSKCRD
         B     RDLOOP
*
*--- APPEND MINIGEN STEPS DIRECTLY INTO A0611GEN ---*
EOFIOG   GET   MINICNTL,CARD
         PUT   INTRDR,CARD
         B     EOFIOG
*
EOFMINI  CLOSE (INIOGEN,,MINICNTL,,OUTIOGEN,,INTRDR)
         SR    R15,R15
         L     R13,4(R13)
         RETURN (14,12),RC=(15)
*
*--- CONSTANTS & DATA ---*
JOBCRD1  DC    CL80'//A0611GEN JOB (01),''STAGE1+3540'',CLASS=A,MSGCLASX
               S=A,REGION=7168K,'
JOBCRD2  DC    CL80'//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HX
               ERC01'
DSKCRD   DC    CL80'DSK01C   IODEVICE UNIT=3540,ADDRESS=01C'
BLANKS   DC    CL72' '
CARD     DC    CL80' '
SAVEAREA DC    18F'0'
*
INIOGEN  DCB   DDNAME=INIOGEN,DSORG=PS,MACRF=GM,EODAD=EOFIOG
MINICNTL DCB   DDNAME=MINICNTL,DSORG=PS,MACRF=GM,EODAD=EOFMINI
OUTIOGEN DCB   DDNAME=OUTIOGEN,DSORG=PS,MACRF=PM,                      X
               RECFM=FB,LRECL=80,BLKSIZE=3120
INTRDR   DCB   DDNAME=INTRDR,DSORG=PS,MACRF=PM,                        X
               RECFM=F,LRECL=80,BLKSIZE=80
*
R4       EQU   4
R5       EQU   5
R6       EQU   6
R7       EQU   7
R11      EQU   11
R12      EQU   12
R13      EQU   13
R14      EQU   14
R15      EQU   15
         END   GEN3540
/*
//GO.INIOGEN  DD DSN=SYS1.SYSGEN.CNTL(IOGEN),DISP=SHR
//GO.OUTIOGEN DD DSN=&&NEWIOG,DISP=(NEW,PASS),UNIT=SYSDA,
//               SPACE=(TRK,(10,5)),
//               DCB=(RECFM=FB,LRECL=80,BLKSIZE=3120)
//GO.INTRDR   DD SYSOUT=(A,INTRDR)
//GO.MINICNTL DD DATA,DLM=$$
//*===================================================================*
//* SMP4 MINIGEN STEPS (RUN AUTOMATICALLY AFTER STAGE 1 SUCCEEDS)     *
//*===================================================================*
//CP       EXEC PGM=IEBGENER,COND=(4,LT),REGION=512K
//SYSPRINT DD  SYSOUT=*
//SYSUT2   DD  DSN=&&DUMMY(MINIMAC0),DISP=(,PASS),UNIT=3390,
//             DCB=(RECFM=FB,LRECL=80,BLKSIZE=3120),SPACE=(TRK,(1,1,1))
//SYSIN    DD  DUMMY
//SYSUT1   DD  *
         MACRO
         MINIMAC0
         NOP
         MEND
/*
//RECEIVE  EXEC SMPREC,COND=(4,LT)
//SMPCNTL  DD  *
  REJECT  S(MINIGEN).
  RESETRC.
  RECEIVE S(MINIGEN).
//SMPPTFIN DD  *
++FUNCTION(MINIGEN).
++VER(Z038).
++MAC(MINIMAC0) DISTLIB(AMODGEN) TXLIB(DUMMYMAC)
  ASSEM(
  IEFWMAS1
  IEFDEVPT
  IEFWMSKA
  IEFEDTTB
  IEFSGOPT
  DCM010
  IEFSDPPT
  IEFYRCDS
  IKJEFLP0
  MSTRJCL
  IEFJESNM
  IEEMB850
  IEASVC00
  IEAVBK00
  IEECVUCM
  IECIOSCN
  IECZDTAB
  IFGDEBCK
  IFBCTA00
  IEAASU00
  IEECVH1
  IEECVH2
  IEECVSUB
  IEEPFKEY
  IKJEBEPD
  IKJEBEIN
  ).
/*
//SMPAPP   EXEC SMPAPP,COND=(4,LT)
//DCMLIB   DD  DSN=SYS1.DCMLIB,DISP=SHR
//SMPJCLIN DD  DSN=SYS1.STAGE1.IOGEN.OUTPUT,DISP=SHR
//DUMMYMAC DD  DSN=&&DUMMY,DISP=(OLD,DELETE)
//SMPCNTL  DD  *
  JCLIN.
  APPLY SELECT(MINIGEN) BYPASS(ID).
/*
//
$$
//*
//* STEP 3: SAVE UPDATED IOGEN BACK TO SYS1.SYSGEN.CNTL(IOGEN)
//*
//SAVEIOG  EXEC PGM=IEBGENER,COND=(4,LT)
//SYSPRINT DD  SYSOUT=A
//SYSIN    DD  DUMMY
//SYSUT1   DD  DSN=&&NEWIOG,DISP=(OLD,DELETE)
//SYSUT2   DD  DSN=SYS1.SYSGEN.CNTL(IOGEN),DISP=SHR
//
