//E2EWRT   JOB (01),'3540 E2E WRITE',CLASS=A,MSGCLASS=A,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//*-------------------------------------------------------------------*
//* END-TO-END TEST STEP 1 OF 3: SPOOL DATASET FOR 3540 DISKETTE      *
//*   Writes 80-byte test records to SYSOUT=D with DSID=(TEST01,V).   *
//*   Run Step 2 (tk5_e2e_2_dskwtr.jcl) next to flush Class D -> 01C. *
//*-------------------------------------------------------------------*
//GEN      EXEC PGM=IEBGENER
//SYSPRINT DD  SYSOUT=A
//SYSIN    DD  DUMMY
//SYSUT1   DD  *
========================================================================
  IBM 3540 DISKETTE -> IBM 3800 LASER PRINTER END-TO-END TEST (TK5)
========================================================================
RECORD 001: WRITTEN BY MVS 3.8J IEBGENER TO SYSOUT=D, DSID=TEST01
RECORD 002: FLUSHED TO 8-INCH DISKETTE (01C) BY IBM IOEDKWTR
RECORD 003: READ BACK FROM 8-INCH DISKETTE (01C) BY IBM IOEDKRDR
RECORD 004: PRINTED ON IBM 3800 LASER PRINTER (SYSOUT CLASS E)
RECORD 005: ZERO USER ASSEMBLER -- 100% NATIVE MVS 3.8J JCL!
========================================================================
/*
//SYSUT2   DD  SYSOUT=D,DSID=(TEST01,V),
//             DCB=(RECFM=FB,LRECL=80,BLKSIZE=80)
//
