/* DSK3540.H    (C) Copyright SDL-Hyperion Contributors, 2026        */
/*              IBM 3540 Diskette Input/Output Unit Definitions      */
/*                                                                   */
/*   Released under "The Q Public License Version 1"                 */
/*   (http://www.hercules-390.org/herclic.html) as modifications to  */
/*   Hercules.                                                       */

#ifndef _DSK3540_H_
#define _DSK3540_H_

/*-------------------------------------------------------------------*/
/* IBM Diskette 1 (3740 / 3540 Basic Data Exchange) Geometry         */
/*-------------------------------------------------------------------*/
#define DSK3540_TRACKS          77      /* Cylinders 0..76           */
#define DSK3540_DATA_TRACKS     73      /* Usable data tracks 1..73  */
#define DSK3540_SECTORS         26      /* Sectors 1..26 per track   */
#define DSK3540_SECSIZE         128     /* Fixed 128 bytes/sector    */
#define DSK3540_TOTAL_SECTORS   (DSK3540_TRACKS * DSK3540_SECTORS)
#define DSK3540_RAW_SIZE        (DSK3540_TOTAL_SECTORS * DSK3540_SECSIZE)

#define DSK3540_MAX_HOPPER      20      /* 20-diskette autoloader    */
#define DSK3540_SENSE_LEN       2       /* 2-byte sense data         */
#define DSK3540_BUFF_SIZE       4096    /* Channel I/O buffer size   */

/*-------------------------------------------------------------------*/
/* IBM 3540 Channel Command Word (CCW) Operation Codes               */
/* Note: Phase 1 includes standard S/370 + 3540 commands and a       */
/* built-in 'debug' CCW logger to verify exact MVS 3.8J / DOS/VS     */
/* opcodes and modifiers empirically during Phase 0/1 testing.       */
/*-------------------------------------------------------------------*/
#define CCW3540_WRITE_SEQ       0x01    /* Write (sequential)        */
#define CCW3540_READ_SEQ        0x02    /* Read (sequential / IPL)   */
#define CCW3540_NOP             0x03    /* Control No-Op (immediate) */
#define CCW3540_SENSE           0x04    /* Basic Sense (2 bytes)     */
#define CCW3540_WRITE_DATA      0x05    /* Write Data                */
#define CCW3540_READ_DATA       0x06    /* Read Data                 */
#define CCW3540_SEEK            0x07    /* Seek Track / Sector       */
#define CCW3540_WRITE_DELETED   0x0D    /* Write Deleted Data (DDAM) */
#define CCW3540_READ_DATA_DEL   0x0E    /* Read Data & Deleted Data  */
#define CCW3540_READ_ID         0x12    /* Read Sector ID            */
#define CCW3540_WRITE_DATA_VER  0x15    /* Write Data with Verify    */
#define CCW3540_WRITE_DEL_VER   0x1D    /* Write Deleted with Verify */
#define CCW3540_FEED_1          0x23    /* Feed / Stacker Select 1   */
#define CCW3540_SEARCH_ID_EQ    0x31    /* Search ID Equal           */
#define CCW3540_FEED_2          0x33    /* Feed / Stacker Select 2   */
#define CCW3540_FEED_3          0x43    /* Feed / Eject (Stacker 1)  */
#define CCW3540_FEED_4          0x63    /* Feed / Eject (Stacker 2)  */
#define CCW3540_READ_ID_ALT     0x92    /* Read ID (alternate/MT)    */

/*-------------------------------------------------------------------*/
/* Sense Byte 0 Bit Definitions (Standard S/370 Layout)              */
/*-------------------------------------------------------------------*/
#define DSK3540_SNS0_CMDREJ     0x80    /* Command Reject            */
#define DSK3540_SNS0_INTREQ     0x40    /* Intervention Required     */
#define DSK3540_SNS0_BUSOUT     0x20    /* Bus-Out Check             */
#define DSK3540_SNS0_EQUIPCK    0x10    /* Equipment Check           */
#define DSK3540_SNS0_DATACK     0x08    /* Data Check                */
#define DSK3540_SNS0_OVERRUN    0x04    /* Overrun                   */
#define DSK3540_SNS0_TRKCOND    0x02    /* Track Condition / Overrun */
#define DSK3540_SNS0_SEEKCK     0x01    /* Seek Check                */

/*-------------------------------------------------------------------*/
/* Sense Byte 1 Bit Definitions (3540 Device-Specific Indicators)    */
/*-------------------------------------------------------------------*/
#define DSK3540_SNS1_WRTPROT    0x80    /* Write Protected / File Pr */
#define DSK3540_SNS1_DELDATA    0x40    /* Deleted Data Record       */
#define DSK3540_SNS1_NO_REC     0x08    /* No Record Found / ID Chk  */
#define DSK3540_SNS1_END_CYL    0x04    /* End of Cylinder / Track   */
#define DSK3540_SNS1_HOPPER_EMP 0x02    /* Input Hopper Empty        */

/*-------------------------------------------------------------------*/
/* Per-Device Context Structure (stored in DEVBLK->dev_data)         */
/*-------------------------------------------------------------------*/
typedef struct _DSK3540_CTX
{
    DEVBLK     *dev;                            /* Back-pointer      */

    /* Hopper / Autoloader Queue (up to 20 diskettes) */
    char        hopper[DSK3540_MAX_HOPPER][PATH_MAX + 1];
    int         hopper_count;                   /* Total entries     */
    int         hopper_idx;                     /* Active index      */
    int         stacked_count;                  /* Diskettes ejected */

    /* Active Diskette State */
    int         loaded;                         /* 1 = disk in drive */
    int         readonly;                       /* 1 = write-protect */
    int         dirty;                          /* 1 = needs flush   */
    int         ddam_dirty;                     /* 1 = DDAM modified */
    int         debug;                          /* 1 = trace CCWs    */
    char        volser[8];                      /* ASCII VOLSER      */

    /* Current Head Position */
    int         cur_track;                      /* 0..76             */
    int         cur_sector;                     /* 1..26             */
    int         search_matched;                 /* Last Search ID ok */

    /* In-Memory Diskette Media & Deleted-Data Address Marks */
    BYTE        data[DSK3540_RAW_SIZE];
    BYTE        ddam[DSK3540_TOTAL_SECTORS];    /* 1 = deleted mark  */
} DSK3540_CTX;

#endif /* _DSK3540_H_ */
