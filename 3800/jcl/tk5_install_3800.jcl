//INST3800 JOB (01),'ADD 3800 STAGE1',CLASS=A,MSGCLASS=A,REGION=4096K,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//*===================================================================*
//* ALL-IN-ONE TK5 IBM 3800-1 INSTALLER (PART 1 OF 2)                 *
//*                                                                   *
//* WHAT THIS DECK DOES:                                              *
//*   JOB 1 (INST3800):                                               *
//*     1. BAKNUC  - Backs up SYS1.NUCLEUS(IEANUC01) -> IEANUC09      *
//*     2. ADD3800 - Adds PRT01E (UNIT=3800,ADDRESS=01E,              *
//*                  FEATURE=(BURSTER,CGS2)) to SYS1.SYSGEN.CNTL(IOGEN)*
//*     3. SUBS1   - Submits SYS1.SYSGEN.CNTL(IOGEN) (Stage 1) to     *
//*                  generate SYS1.STAGE1.IOGEN.OUTPUT                *
//*                                                                   *
//*   JOB 2 (MINIGEN - SUBMITTED HELD VIA TYPRUN=HOLD):               *
//*     Runs TK5 SMP4 MINIGEN (JCLIN + APPLY SELECT(MINIGEN)) to      *
//*     update IEANUC01 and SYS1.LPALIB WITHOUT breaking RAKF or      *
//*     any TK5 USERMODs!                                             *
//*                                                                   *
//* HOW TO RUN (FROM HERCULES CONSOLE ON A FRESH TK5):                *
//*   1. devinit 000C 3800/jcl/tk5_install_3800.jcl                   *
//*   2. Wait for A0611GEN (Stage 1) to end (RC=0000).                *
//*   3. Release MINIGEN on the Hercules console:                     *
//*        /$A'MINIGEN'                                               *
//*   4. Wait for MINIGEN to end (RC=0000/0004).                      *
//*   5. Shut down (/S SHUTDOWN), add 001E 3800 to conf/tk5.cnf,      *
//*      re-IPL, and reply R 00,CLPA.                                 *
//*===================================================================*
//*
//* STEP 1: BACK UP IEANUC01 -> IEANUC09 (VIA &&TMPNUC)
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
  SELECT MEMBER=((IEANUC01,IEANUC09,R))
/*
//*
//* STEP 2: ADD PRT01E (IBM 3800-1) TO SYS1.SYSGEN.CNTL(IOGEN)
//*
//ADD3800  EXEC PGM=IKJEFT01,COND=(4,LT)
//SYSTSPRT DD  SYSOUT=A
//SYSTSIN  DD  *
EDIT 'SYS1.SYSGEN.CNTL(IOGEN)' CNTL OLD
TOP
FIND /NOTIFY=Z531415/
C /NOTIFY=Z531415/USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01/
TOP
FIND /ADDRESS=30F/
INSERT
PRT01E   IODEVICE UNIT=3800,ADDRESS=01E,FEATURE=(BURSTER,CGS2)

SAVE
END
/*
//*
//* STEP 3: SUBMIT STAGE 1 (SYS1.SYSGEN.CNTL(IOGEN))
//*
//SUBS1    EXEC PGM=IEBGENER,COND=(4,LT)
//SYSPRINT DD  SYSOUT=A
//SYSIN    DD  DUMMY
//SYSUT1   DD  DSN=SYS1.SYSGEN.CNTL(IOGEN),DISP=SHR
//SYSUT2   DD  SYSOUT=(A,INTRDR)
/*
//MINIGEN  JOB (01),'MINIGEN 3800',CLASS=A,MSGCLASS=A,REGION=7168K,
//             TYPRUN=HOLD,USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//*===================================================================*
//* ALL-IN-ONE TK5 IBM 3800-1 INSTALLER (PART 2 OF 2 - HELD)          *
//* RELEASE WITH /$A'MINIGEN' AFTER A0611GEN COMPLETES WITH RC=0000   *
//*===================================================================*
//CP       EXEC PGM=IEBGENER,REGION=512K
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
//RECEIVE  EXEC SMPREC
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
//SMPAPP   EXEC SMPAPP
//DCMLIB   DD  DSN=SYS1.DCMLIB,DISP=SHR
//SMPJCLIN DD  DSN=SYS1.STAGE1.IOGEN.OUTPUT,DISP=SHR
//DUMMYMAC DD  DSN=&&DUMMY,DISP=(OLD,DELETE)
//SMPCNTL  DD  *
  JCLIN.
  APPLY SELECT(MINIGEN) BYPASS(ID).
/*
//
