//BLD3540  JOB (01),'BUILD 3540 UTILS',CLASS=A,MSGCLASS=A,REGION=4096K,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//*===================================================================*
//* ASSEMBLE & LINK-EDIT IBM 3540 MODULES FROM MVSSRC.SYM202.F23      *
//*                                                                   *
//* SOURCE PDS (ON SRC001): MVSSRC.SYM202.F23                         *
//*   All 14 members:                                                 *
//*     IEBDISKT - 3540 Diskette Utility                              *
//*     IGE0002C - 3540 Error Recovery Procedure (ERP)                *
//*     IGG019VV - 3540 Access Method / Appendage                     *
//*     IGG019VW - 3540 Access Method / Appendage                     *
//*     IOEDKCLS - Diskette Close        IOEDKGET - Diskette Get      *
//*     IOEDKMSG - Diskette Messages     IOEDKOPN - Diskette Open     *
//*     IOEDKPUT - Diskette Put          IOEDKRDR - Diskette Reader   *
//*     IOEDKWTR - Diskette Writer       IOEESTAE - ESTAE Recovery    *
//*     IOESDKTI - Diskette Input        IOESDKTO - Diskette Output   *
//*                                                                   *
//* TARGET LOADLIB: SYS1.LINKLIB (APF-authorized; required by         *
//*                 IEBDKWTR for SVC 99 DALSSREQ / JES2 SSSO)         *
//*===================================================================*
//ASMONLY  PROC SRC='HERC01.IEBDISKT.SRC',MEM=
//ASM      EXEC PGM=IFOX00,PARM='NODECK,LOAD'
//SYSLIB   DD  DSN=SYS1.MACLIB,DISP=SHR
//         DD  DSN=SYS1.AMODGEN,DISP=SHR
//SYSUT1   DD  UNIT=SYSDA,SPACE=(CYL,(5,2))
//SYSUT2   DD  UNIT=SYSDA,SPACE=(CYL,(5,2))
//SYSUT3   DD  UNIT=SYSDA,SPACE=(CYL,(5,2))
//SYSPRINT DD  SYSOUT=A
//SYSGO    DD  DSN=&&OBJLIB(&MEM),DISP=(OLD,PASS)
//SYSIN    DD  DSN=&SRC(&MEM),DISP=SHR
//         PEND
//*-------------------------------------------------------------------*
//* STEP 0: ALLOCATE TEMP OBJECT PDS FOR ALL COMPILED MODULES         *
//*-------------------------------------------------------------------*
//ALLOCOBJ EXEC PGM=IEFBR14
//OBJLIB   DD  DSN=&&OBJLIB,DISP=(NEW,PASS),UNIT=SYSDA,
//             SPACE=(CYL,(2,1,20)),
//             DCB=(RECFM=FB,LRECL=80,BLKSIZE=3120)
//*-------------------------------------------------------------------*
//* STEP 1: ASSEMBLE ALL 3540 UTILITY / READER / WRITER MODULES       *
//*-------------------------------------------------------------------*
//IEBDISKT EXEC ASMONLY,MEM=IEBDISKT
//IOEDKRDR EXEC ASMONLY,MEM=IOEDKRDR
//IOEDKWTR EXEC ASMONLY,MEM=IOEDKWTR
//IOEDKCLS EXEC ASMONLY,MEM=IOEDKCLS
//IOEDKGET EXEC ASMONLY,MEM=IOEDKGET
//IOEDKMSG EXEC ASMONLY,MEM=IOEDKMSG
//IOEDKOPN EXEC ASMONLY,MEM=IOEDKOPN
//IOEDKPUT EXEC ASMONLY,MEM=IOEDKPUT
//IOEESTAE EXEC ASMONLY,MEM=IOEESTAE
//IOESDKTI EXEC ASMONLY,MEM=IOESDKTI
//IOESDKTO EXEC ASMONLY,MEM=IOESDKTO
//*-------------------------------------------------------------------*
//* STEP 2: LINK-EDIT IEBDISKT, IOEDKRDR, IOEDKWTR -> SYS1.LINKLIB    *
//*-------------------------------------------------------------------*
//LKDISKT  EXEC PGM=IEWL,COND=(4,LT),
//             PARM='LIST,MAP,LET,XREF,AC=1'
//SYSLIB   DD  DSN=SYS1.LINKLIB,DISP=SHR
//OBJLIB   DD  DSN=&&OBJLIB,DISP=(OLD,PASS)
//SYSLMOD  DD  DSN=SYS1.LINKLIB,DISP=SHR
//SYSUT1   DD  UNIT=SYSDA,SPACE=(CYL,(2,1))
//SYSPRINT DD  SYSOUT=A
//SYSLIN   DD  *
  INCLUDE OBJLIB(IEBDISKT,IOEESTAE)
  ENTRY IEBDISKT
  NAME IEBDISKT(R)
/*
//*
//LKRDR    EXEC PGM=IEWL,COND=(4,LT),
//             PARM='LIST,MAP,LET,XREF,AC=1'
//SYSLIB   DD  DSN=SYS1.LINKLIB,DISP=SHR
//OBJLIB   DD  DSN=&&OBJLIB,DISP=(OLD,PASS)
//SYSLMOD  DD  DSN=SYS1.LINKLIB,DISP=SHR
//SYSUT1   DD  UNIT=SYSDA,SPACE=(CYL,(2,1))
//SYSPRINT DD  SYSOUT=A
//SYSLIN   DD  *
  INCLUDE OBJLIB(IOEDKRDR,IOEDKOPN,IOEDKGET,IOEDKCLS)
  INCLUDE OBJLIB(IOEDKMSG,IOEESTAE,IOESDKTI)
  ENTRY IOEDKRDR
  ALIAS IEBDKRDR
  NAME IOEDKRDR(R)
/*
//*
//LKWTR    EXEC PGM=IEWL,COND=(4,LT),
//             PARM='LIST,MAP,LET,XREF,AC=1'
//SYSLIB   DD  DSN=SYS1.LINKLIB,DISP=SHR
//OBJLIB   DD  DSN=&&OBJLIB,DISP=(OLD,PASS)
//SYSLMOD  DD  DSN=SYS1.LINKLIB,DISP=SHR
//SYSUT1   DD  UNIT=SYSDA,SPACE=(CYL,(2,1))
//SYSPRINT DD  SYSOUT=A
//SYSLIN   DD  *
  INCLUDE OBJLIB(IOEDKWTR,IOEDKOPN,IOEDKPUT,IOEDKCLS)
  INCLUDE OBJLIB(IOEDKMSG,IOEESTAE,IOESDKTI,IOESDKTO)
  ENTRY IOEDKWTR
  ALIAS IEBDKWTR
  NAME IOEDKWTR(R)
/*
//*-------------------------------------------------------------------*
//* NOTE: IGE0002C (ERP), IGG019VV, and IGG019VW are system appendage *
//* / ERP modules that belong in SYS1.LPALIB / SYS1.SVCLIB (already   *
//* built into MVS 3.8J during sysgen if 3540 support is installed).  *
//*-------------------------------------------------------------------*
//
