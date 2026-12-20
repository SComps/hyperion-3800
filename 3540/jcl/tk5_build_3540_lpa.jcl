//BLD3540L JOB (01),'BUILD 3540 LPA',CLASS=A,MSGCLASS=A,REGION=4096K,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//*===================================================================*
//* ASSEMBLE & LINK-EDIT IBM 3540 LPA MODULES FROM MVSSRC.SYM202.F23  *
//*                                                                   *
//* MODULES INSTALLED INTO SYS1.LPALIB (REQUIRES RE-IPL WITH CLPA):   *
//*   IGE0002C - IBM 3540 IOS Error Recovery Procedure (ERP)          *
//*   IGG019VV - IBM 3540 Data Management I/O Appendage               *
//*   IGG019VW - IBM 3540 Data Management I/O Appendage               *
//*                                                                   *
//* AFTER THIS JOB COMPLETES (RC=0000):                               *
//*   1. Shut down MVS (/S SHUTDOWN)                                  *
//*   2. Re-IPL and reply /R 00,CLPA so LPA loads the new modules     *
//*===================================================================*
//ASMLPA   PROC SRC='MVSSRC.SYM202.F23',MEM=
//ASM      EXEC PGM=IFOX00,PARM='NODECK,LOAD'
//SYSLIB   DD  DSN=SYS1.MACLIB,DISP=SHR
//         DD  DSN=SYS1.AMODGEN,DISP=SHR
//SYSUT1   DD  UNIT=SYSDA,SPACE=(CYL,(5,2))
//SYSUT2   DD  UNIT=SYSDA,SPACE=(CYL,(5,2))
//SYSUT3   DD  UNIT=SYSDA,SPACE=(CYL,(5,2))
//SYSPRINT DD  SYSOUT=A
//SYSGO    DD  DSN=&&OBJSET,DISP=(NEW,PASS),UNIT=SYSDA,
//             SPACE=(TRK,(5,5)),
//             DCB=(RECFM=FB,LRECL=80,BLKSIZE=3120)
//SYSIN    DD  DSN=&SRC(&MEM),DISP=SHR
//*
//LKED     EXEC PGM=IEWL,COND=(4,LT,ASM),
//             PARM='LIST,MAP,XREF,RENT,REUS,REFR,NCAL'
//SYSLIN   DD  DSN=&&OBJSET,DISP=(OLD,DELETE)
//SYSLMOD  DD  DSN=SYS1.LPALIB(&MEM),DISP=SHR
//SYSUT1   DD  UNIT=SYSDA,SPACE=(CYL,(2,1))
//SYSPRINT DD  SYSOUT=A
//         PEND
//*-------------------------------------------------------------------*
//* BUILD & INSTALL IGE0002C, IGG019VV, AND IGG019VW INTO SYS1.LPALIB *
//*-------------------------------------------------------------------*
//IGE0002C EXEC ASMLPA,MEM=IGE0002C
//IGG019VV EXEC ASMLPA,MEM=IGG019VV
//IGG019VW EXEC ASMLPA,MEM=IGG019VW
//
