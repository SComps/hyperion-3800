//PATWTR   JOB (01),'PATCH IOEDKWTR',CLASS=A,MSGCLASS=A,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//*-------------------------------------------------------------------*
//* FIX IBM APAR @ZA29643 REGRESSION IN HERC01.IEBDISKT.SRC(IOEDKWTR) *
//* Inserts 'ST @14,SSIBPTR' at seq 00669500 (right after seq         *
//* 00669000 'L @14,JESSSCT(,@14)') so DALSSREQ passes 'JES2'         *
//* instead of low-core PSA bytes (fixes SVC 99 0478).                *
//*-------------------------------------------------------------------*
//PATCH    EXEC PGM=IEBUPDTE,PARM=MOD
//SYSPRINT DD  SYSOUT=A
//SYSUT1   DD  DSN=HERC01.IEBDISKT.SRC,DISP=SHR
//SYSUT2   DD  DSN=HERC01.IEBDISKT.SRC,DISP=SHR
//SYSIN    DD  DATA,DLM=XX
./ CHANGE NAME=IOEDKWTR
         ST    @14,SSIBPTR                                              00669500
./ ENDUP
XX
//
