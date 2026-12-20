//ZAPPPT35 JOB (01),'ZAP PPT IEBDKWTR',CLASS=A,MSGCLASS=A,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//*===================================================================*
//* ADD IEBDKWTR (3540 DISKETTE WRITER) TO SYS1.LPALIB(IEFSD060)      *
//* CSECT IEFSDPPT USING RESERVED EMPTY SLOT AT OFFSET X'00E0'.       *
//*                                                                   *
//* ATTRIBUTES MATCH IASXWR00 (OFFSET X'0090'):                       *
//*   C9C5C2C4 D2E6E3D9 = 'IEBDKWTR'                                  *
//*   C8                = PPTNCNCL + PPTSKEY + PPTSYSTK               *
//*   10                = PPTKEY1 (Storage Key 1, required for JES2   *
//*                       SVC 99 DALSSREQ external writer allocation) *
//*   FFFF 00000000     = No CPU affinity, flags 0                    *
//*                                                                   *
//* AFTER THIS JOB COMPLETES (RC=0000):                               *
//*   Shut down (/S SHUTDOWN) and re-IPL with /R 00,CLPA so LPA       *
//*   reloads IEFSD060 / IEFSDPPT.                                    *
//*===================================================================*
//ZAP      EXEC PGM=AMASPZAP
//SYSPRINT DD  SYSOUT=A
//SYSLIB   DD  DSN=SYS1.LPALIB,DISP=SHR
//SYSIN    DD  *
  NAME IEFSD060 IEFSDPPT
  VER  00E0 00000000,00000000,6260FFFF,20000000
  REP  00E0 C9C5C2C4,D2E6E3D9,C810FFFF,00000000
  DUMPT IEFSD060 IEFSDPPT
/*
//
