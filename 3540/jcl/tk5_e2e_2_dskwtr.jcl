//DSKWTR   JOB (01),'3540 DSK WRITER',CLASS=A,MSGCLASS=A,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//*-------------------------------------------------------------------*
//* END-TO-END TEST STEP 2 OF 3: IBM 3540 DISKETTE WRITER (IOEDKWTR)  *
//*   Drains SYSOUT Class D (DSID=TEST01) onto 3540 drive 01C.        *
//*   Once written (watch 3033.log / console), stop cleanly with:     *
//*     /P DSKWTR                                                     *
//*   so 01C is released for Step 3 (tk5_e2e_3_read_3800.jcl).        *
//*-------------------------------------------------------------------*
//WTR      EXEC PGM=IEBDKWTR,PARM='D'
//IEFRDER  DD  UNIT=01C
//
