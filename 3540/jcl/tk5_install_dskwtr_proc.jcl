//INSTPROC JOB (01),'INSTALL DSKWTR',CLASS=A,MSGCLASS=A,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//*-------------------------------------------------------------------*
//* INSTALL IBM 3540 DISKETTE WRITER STARTED TASK PROC (DSKWTR)       *
//* INTO SYS2.PROCLIB(DSKWTR)                                         *
//*                                                                   *
//* USAGE FROM MVS CONSOLE:                                           *
//*   /S DSKWTR              (defaults: CLASS=D, UNIT=01C)            *
//*   /S DSKWTR,CLASS=D,UNIT=01C                                      *
//*   /P DSKWTR              (stop cleanly)                           *
//*-------------------------------------------------------------------*
//ADDPROC  EXEC PGM=IEBGENER
//SYSPRINT DD  SYSOUT=A
//SYSIN    DD  DUMMY
//SYSUT1   DD  DATA,DLM=XX
//DSKWTR   PROC CLASS=D,UNIT=01C
//WTR      EXEC PGM=IEBDKWTR,PARM='&CLASS'
//IEFRDER  DD   UNIT=&UNIT
XX
//SYSUT2   DD  DSN=SYS2.PROCLIB(DSKWTR),DISP=SHR
//
