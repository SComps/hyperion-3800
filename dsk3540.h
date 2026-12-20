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
/* Single-File Diskette Container Format ("H3540DSK" v1)             */
/*   Offset     0..63      : 64-byte header                          */
/*   Offset    64..2111    : 2,048-byte sector flags table           */
/*                           (first 2,002 bytes = 1 byte/sector,     */
/*                            46 bytes zero padding)                 */
/*   Offset  2112..258367  : 256,256-byte sector data (77x26x128)    */
/*   Total file size       : 258,368 bytes                           */
/*-------------------------------------------------------------------*/
#define DSK3540_MAGIC           "H3540DSK"
#define DSK3540_MAGIC_LEN       8
#define DSK3540_FMT_VERSION     1
#define DSK3540_HDR_SIZE        64
#define DSK3540_META_SIZE       2048
#define DSK3540_DATA_OFFSET     (DSK3540_HDR_SIZE + DSK3540_META_SIZE)
#define DSK3540_FILE_SIZE       (DSK3540_DATA_OFFSET + DSK3540_RAW_SIZE)

/* Header flag bits */
#define DSK3540_HDRFLG_RO       0x0001  /* Write-protect tab set     */

/* Per-sector metadata byte flags */
#define DSK3540_SECFLG_DDAM     0x01    /* Deleted Data Address Mark */
#define DSK3540_SECFLG_BADCRC   0x02    /* Simulated Data Check/CRC  */

typedef enum _DSK3540_FMT
{
    DSK3540_FMT_D3540 = 0,              /* Single-file H3540DSK      */
    DSK3540_FMT_RAW   = 1               /* Plain 256,256-byte raw    */
} DSK3540_FMT;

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
#define CCW3540_FEED_0          0x17    /* Feed / Eject Diskette     */
#define CCW3540_WRITE_DEL_VER   0x1D    /* Write Deleted with Verify */
#define CCW3540_WRITE_CNTL      0x21    /* Write with Control (DDR1) */
#define CCW3540_FEED_1          0x23    /* Feed / Stacker Select 1   */
#define CCW3540_DEFINE_OP       0x2F    /* Define Operation          */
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
#define DSK3540_SNS1_SPECREC    0x08    /* Special / Deleted Rec Xfr */
#define DSK3540_SNS1_DELDATA    0x08    /* Alias for SPECREC (IOBS1B4) */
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
    int         force_raw;                      /* 1 = init as raw   */
    int         dirty;                          /* 1 = needs flush   */
    int         debug;                          /* 1 = trace CCWs    */
    DSK3540_FMT img_fmt;                        /* D3540 or RAW      */
    char        volser[8];                      /* ASCII VOLSER      */

    /* Current Head Position */
    int         cur_track;                      /* 0..76             */
    int         cur_sector;                     /* 1..26             */
    int         search_matched;                 /* Last Search ID ok */

    /* In-Memory Diskette Media & Per-Sector Metadata (DDAM, etc.) */
    BYTE        data[DSK3540_RAW_SIZE];
    BYTE        ddam[DSK3540_TOTAL_SECTORS];    /* DSK3540_SECFLG_*  */
} DSK3540_CTX;

#endif /* _DSK3540_H_ */
