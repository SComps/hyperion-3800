//TSTDISKT JOB (01),'TEST IEBDISKT',CLASS=A,MSGCLASS=A,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//*-------------------------------------------------------------------*
//* PURE-JCL TEST OF IBM IEBDISKT ON 3540 DRIVE 01C (ONE-DRIVE MODE)  *
//*   - SYSUT1 = 3540 drive (01C)                                     *
//*   - SYSUT2 = temporary DASD work file (ONE3540 mode)              *
//*   - Reads Track 0 (VOL1 + HDR1/DDR1) using real IBM 3540 CCWs     *
//*-------------------------------------------------------------------*
//STEP1    EXEC PGM=IEBDISKT
//SYSPRINT DD  SYSOUT=A
//SYSUT1   DD  UNIT=01C
//SYSUT2   DD  UNIT=SYSDA,SPACE=(CYL,(1,1))
//SYSIN    DD  DUMMY
//
