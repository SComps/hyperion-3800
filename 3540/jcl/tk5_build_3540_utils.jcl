//BLD3540  JOB (01),'BUILD 3540 UTILS',CLASS=A,MSGCLASS=A,REGION=4096K,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//*===================================================================*
//* COMPILE (ASSEMBLE) & LINK-EDIT IBM 3540 UTILITIES FROM MVSSOURCE  *
//*                                                                   *
//* BUILDS:                                                           *
//*   1. IEBDSKT   - IBM 3540 Diskette Utility                        *
//*   2. DSKRDR    - IBM 3540 Diskette Reader                         *
//*   3. DSKWTR    - IBM 3540 Diskette Writer                         *
//*                                                                   *
//* BEFORE SUBMITTING:                                                *
//*   Because MVSSOURCE resides on your MVS 3.8J system, verify the   *
//*   exact source PDS name, member names, and target load library    *
//*   in the EXEC statements below:                                   *
//*     SRC=    Source PDS containing the assembler members           *
//*     MEM=    Source member name (and load module name)             *
//*     OUTLIB= Target APF/linklist load library                      *
//*             (default: SYS2.LINKLIB — change to SYS1.LINKLIB if    *
//*              you want them in the system linklist nucleus area)   *
//*                                                                   *
//* NOTES:                                                            *
//*   - Uses explicit PGM=IFOX00,PARM='NODECK,LOAD' + PGM=IEWL so     *
//*     there are no cataloged procedure dependencies on MVS 3.8J.    *
//*   - Includes SYS1.MACLIB and SYS1.AMODGEN in SYSLIB for DCB, IOB, *
//*     EXCP, and OS/VS2 macros.                                      *
//*===================================================================*
//ASMLNK   PROC SRC='MVSSOURCE',MEM=,OBJ='OBJSET',OUTLIB='SYS2.LINKLIB',
//             LPARM='LIST,MAP,LET,XREF,AC=1'
//*
//ASM      EXEC PGM=IFOX00,PARM='NODECK,LOAD'
//SYSLIB   DD  DSN=SYS1.MACLIB,DISP=SHR
//         DD  DSN=SYS1.AMODGEN,DISP=SHR
//SYSUT1   DD  UNIT=SYSDA,SPACE=(CYL,(5,2))
//SYSUT2   DD  UNIT=SYSDA,SPACE=(CYL,(5,2))
//SYSUT3   DD  UNIT=SYSDA,SPACE=(CYL,(5,2))
//SYSPRINT DD  SYSOUT=A
//SYSGO    DD  DSN=&&&OBJ,DISP=(NEW,PASS),UNIT=SYSDA,
//             SPACE=(80,(400,100))
//SYSIN    DD  DSN=&SRC(&MEM),DISP=SHR
//*
//LKED     EXEC PGM=IEWL,COND=(4,LT,ASM),PARM='&LPARM'
//SYSLIN   DD  DSN=&&&OBJ,DISP=(OLD,DELETE)
//SYSLMOD  DD  DSN=&OUTLIB(&MEM),DISP=SHR
//SYSUT1   DD  UNIT=SYSDA,SPACE=(CYL,(2,1))
//SYSPRINT DD  SYSOUT=A
//         PEND
//*-------------------------------------------------------------------*
//* STEP 1: IEBDSKT (3540 Diskette Utility)                           *
//*   Adjust MEM= if your source member in MVSSOURCE is named         *
//*   IEBDISKT or similar.                                            *
//*-------------------------------------------------------------------*
//IEBDSKT  EXEC ASMLNK,MEM=IEBDSKT,OBJ=OBJ1
//*
//*-------------------------------------------------------------------*
//* STEP 2: 3540 Diskette Reader                                      *
//*   Adjust MEM= to match the reader member name in MVSSOURCE        *
//*   (e.g., IEBDKRDR, DSKRDR, or RDR3540).                           *
//*-------------------------------------------------------------------*
//DSKRDR   EXEC ASMLNK,MEM=DSKRDR,OBJ=OBJ2
//*
//*-------------------------------------------------------------------*
//* STEP 3: 3540 Diskette Writer                                      *
//*   Adjust MEM= to match the writer member name in MVSSOURCE        *
//*   (e.g., IEBDKWTR, DSKWTR, or WTR3540).                           *
//*-------------------------------------------------------------------*
//DSKWTR   EXEC ASMLNK,MEM=DSKWTR,OBJ=OBJ3
//
