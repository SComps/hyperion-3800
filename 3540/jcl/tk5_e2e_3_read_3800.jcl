//E2ERDR   JOB (01),'3540 E2E READ',CLASS=A,MSGCLASS=A,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//*-------------------------------------------------------------------*
//* END-TO-END TEST STEP 3 OF 3: READ FROM 3540 -> PRINT ON 3800 (E)  *
//*   IBM IOEDKRDR reads DSID=TEST01 off 3540 drive 01C (SYSDATA),    *
//*   merges it into the inline PRT3540E job, and submits to INTRDR.  *
//*   PRT3540E then runs IEBGENER to print TEST01 to SYSOUT=E (3800)! *
//*-------------------------------------------------------------------*
//RDR      EXEC PGM=IEBDKRDR,PARM='10'
//SYSDATA  DD  UNIT=01C
//SYSUT2   DD  SYSOUT=(A,INTRDR)
//SYSUT3   DD  UNIT=SYSDA,SPACE=(TRK,(10,5,5))
//IEFRDER  DD  DATA,DLM=XX
//PRT3540E JOB (01),'PRINT 3540->3800',CLASS=A,MSGCLASS=A,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//PRINT    EXEC PGM=IEBGENER
//SYSPRINT DD  SYSOUT=A
//SYSIN    DD  DUMMY
//SYSUT1   DD  *,DSID=TEST01,VOL=SER=E2E001
//SYSUT2   DD  SYSOUT=E,DCB=(RECFM=FB,LRECL=80,BLKSIZE=80)
//
XX
//
