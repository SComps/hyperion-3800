//TST3540W JOB (01),'TEST 3540 WRITE',CLASS=A,MSGCLASS=A,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//*-------------------------------------------------------------------*
//* SAMPLE MVS 3.8J JOB TO TEST IBM 3540 DISKETTE WRITER (DSID)       *
//*                                                                   *
//* Start the MVS 3540 Diskette Writer from the MVS console first:    *
//*   /S DSKWTR,DEV=00F,CLASS=D   (or external writer XWTR)           *
//* Ensure 000F is configured in hercules.cnf with 'debug' enabled    *
//* during Phase 1 CCW verification:                                  *
//*   000F  3540  diskettes/vol001.img init=VOL001 debug              *
//*-------------------------------------------------------------------*
//WRITE    EXEC PGM=IEBGENER
//SYSPRINT DD  SYSOUT=*
//SYSIN    DD  DUMMY
//SYSUT1   DD  *
HELLO FROM MVS 3.8J TO IBM 3540 DISKETTE UNIT (HDT3540)
RECORD 002 - BASIC DATA EXCHANGE 8-INCH DISKETTE TEST
RECORD 003 - PHASE 1 CCW VERIFICATION TRACE
/*
//SYSUT2   DD  SYSOUT=D,DSID=(TEST01,V),
//             DCB=(RECFM=FB,LRECL=80,BLKSIZE=80)
//
