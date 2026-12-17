//MINIG354 JOB (01),'MINIGEN 3540',CLASS=A,MSGCLASS=A,REGION=7168K,
//             USER=HERC01,PASSWORD=CUL8TR,NOTIFY=HERC01
//*-------------------------------------------------------------------*
//* TK5 MINIGEN FOR IBM 3540 DISKETTE UNIT (PRESERVES RAKF & USERMODS)*
//*                                                                   *
//* PREREQUISITES:                                                    *
//*   1. Back up host dasd/ folder and SYS1.NUCLEUS(IEANUC01)         *
//*   2. Add to SYS1.SYSGEN.CNTL(IOGEN):                              *
//*        DSK00F   IODEVICE UNIT=3540,ADDRESS=00F                    *
//*      and submit IOGEN (RC=0000) to generate                       *
//*      SYS1.STAGE1.IOGEN.OUTPUT                                     *
//*   3. DO NOT submit SYS1.STAGE1.IOGEN.OUTPUT directly!             *
//*   4. Submit this MINIGEN job instead (via RPF or Hercules         *
//*      devinit 000C tk5_minigen_3540.jcl).                          *
//*-------------------------------------------------------------------*
//CP       EXEC PGM=IEBGENER,REGION=512K
//SYSPRINT DD  SYSOUT=*
//SYSUT2   DD  DSN=&&DUMMY(MINIMAC0),DISP=(,PASS),UNIT=3390,
//             DCB=(RECFM=FB,LRECL=80,BLKSIZE=3120),SPACE=(TRK,(1,1,1))
//SYSIN    DD  DUMMY
//SYSUT1   DD  *
         MACRO
         MINIMAC0
         NOP
         MEND
/*
//RECEIVE  EXEC SMPREC
//SMPCNTL  DD  *
  REJECT  S(MINIGEN).
  RESETRC.
  RECEIVE S(MINIGEN).
//SMPPTFIN DD  *
++FUNCTION(MINIGEN).
++VER(Z038).
++MAC(MINIMAC0) DISTLIB(AMODGEN) TXLIB(DUMMYMAC)
  ASSEM(
  IEFWMAS1
  IEFDEVPT
  IEFWMSKA
  IEFEDTTB
  IEFSGOPT
  DCM010
  IEFSDPPT
  IEFYRCDS
  IKJEFLP0
  MSTRJCL
  IEFJESNM
  IEEMB850
  IEASVC00
  IEAVBK00
  IEECVUCM
  IECIOSCN
  IECZDTAB
  IFGDEBCK
  IFBCTA00
  IEAASU00
  IEECVH1
  IEECVH2
  IEECVSUB
  IEEPFKEY
  IKJEBEPD
  IKJEBEIN
  ).
/*
//SMPAPP   EXEC SMPAPP
//DCMLIB   DD  DSN=SYS1.DCMLIB,DISP=SHR
//SMPJCLIN DD  DSN=SYS1.STAGE1.IOGEN.OUTPUT,DISP=SHR
//DUMMYMAC DD  DSN=&&DUMMY,DISP=(OLD,DELETE)
//SMPCNTL  DD  *
  JCLIN.
  APPLY SELECT(MINIGEN) BYPASS(ID).
/*
//
