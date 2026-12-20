/* PRT3800.H    (C) Copyright SDL-Hyperion Contributors, 2026        */
/*              IBM 3800 Model 1 Printing Subsystem Device Handler   */
/*                                                                   */
/*   Released under "The Q Public License Version 1"                 */
/*   (http://www.hercules-390.org/herclic.html) as modifications to  */
/*   Hercules.                                                       */

/*-------------------------------------------------------------------*/
/* Reference:                                                        */
/*    GA26-1635-2 "Reference Manual for the IBM 3800 Printing        */
/*                 Subsystem"                                        */
/*    GC26-3846   "IBM 3800 Printing Subsystem Programmer's Guide"   */
/*    GA26-1633   "Forms Design Reference Guide for the IBM 3800     */
/*                 Printing Subsystem"                               */
/*-------------------------------------------------------------------*/

#ifndef _PRT3800_H
#define _PRT3800_H

/*-------------------------------------------------------------------*/
/* IBM 3800 Model 1 Hardware Geometry & Limits                       */
/*-------------------------------------------------------------------*/
#define PRT3800_H_DPI           180     /* 180 pels/inch horizontal  */
#define PRT3800_V_DPI           144     /* 144 pels/inch vertical    */

#define PRT3800_CHAR_WIDTH      18      /* Max 18 pels wide (10 cpi) */
#define PRT3800_CHAR_HEIGHT     24      /* 24 scan rows high (6 lpi) */
#define PRT3800_CHAR_ROW_BYTES  3       /* 18 pel bits + 6 pad/par   */
#define PRT3800_CHAR_BYTES      72      /* 24 * 3 bytes per glyph    */

#define PRT3800_MAX_WCGMS       4       /* 2 standard, 4 optional    */
#define PRT3800_WCGM_CHARS      64      /* 64 character slots / WCGM */
#define PRT3800_MAX_XLATE       4       /* 4 translate tables (0..3) */
#define PRT3800_MAX_FCB_LINES   144     /* Max lines per form        */
#define PRT3800_MAX_COPYMODS    64      /* Max copy-mod segments     */
#define PRT3800_MAX_OVLY_GROUPS 256     /* Max overlay seq groups    */

#define PRT3800_SENSE_LEN       24      /* 24-byte 3800 sense data   */
#define PRT3800_DEVID_LEN       7       /* 7-byte Sense ID response  */
#define PRT3800_SIB_LEN         24      /* Sense Intermediate Buffer */
#define PRT3800_BUFF_SIZE       65536   /* Channel I/O buffer size   */

/* Default continuous form: 14.875" x 11.0" (standard 132-col form)  */
#define PRT3800_DEF_WIDTH_MIL   14875   /* 14.875 inches in mils     */
#define PRT3800_DEF_HEIGHT_MIL  11000   /* 11.000 inches in mils     */
#define PRT3800_MARGIN_TOP_PELS 72      /* 0.5" unprintable top      */
#define PRT3800_MARGIN_BOT_PELS 72      /* 0.5" unprintable bottom   */
#define PRT3800_MARGIN_LEFT_PELS 114    /* ~0.633" left tractor/edge */

/*-------------------------------------------------------------------*/
/* IBM 3800-1 Channel Command Word (CCW) Opcodes                     */
/*-------------------------------------------------------------------*/
#define CCW3800_WRITE_NOSP      0x01    /* Write Without Spacing     */
#define CCW3800_NOP             0x03    /* Control No-Op             */
#define CCW3800_SENSE           0x04    /* Basic Sense (24 bytes)    */
#define CCW3800_EOT             0x07    /* End of Transmission       */
#define CCW3800_WRITE_SP1       0x09    /* Write and Space 1 Line    */
#define CCW3800_SPACE1_IMM      0x0B    /* Space 1 Line Immediate    */
#define CCW3800_WRITE_SP2       0x11    /* Write and Space 2 Lines   */
#define CCW3800_SPACE2_IMM      0x13    /* Space 2 Lines Immediate   */
#define CCW3800_SENSE_IB        0x14    /* Sense Intermediate Buffer */
#define CCW3800_MARK_FORM       0x17    /* Mark Form (carrier strip) */
#define CCW3800_WRITE_SP3       0x19    /* Write and Space 3 Lines   */
#define CCW3800_SPACE3_IMM      0x1B    /* Space 3 Lines Immediate   */
#define CCW3800_LOAD_COPY_NUM   0x23    /* Load Starting Copy Number */
#define CCW3800_SENSE_ERRLOG    0x24    /* Sense Error Log           */
#define CCW3800_LOAD_GCM        0x25    /* Load Graphic Char Mod     */
#define CCW3800_EXEC_ORDER      0x33    /* Execute Order (Any State) */
#define CCW3800_LOAD_COPY_MOD   0x35    /* Load Copy Modification    */
#define CCW3800_INIT_PRINTER    0x37    /* Initialize Printer        */
#define CCW3800_LOAD_OVLY_SEQ   0x43    /* Load Forms Overlay Seq    */
#define CCW3800_SEL_XLATE0      0x47    /* Select Translate Table 0  */
#define CCW3800_LOAD_WCGM       0x53    /* Load WCGM                 */
#define CCW3800_SEL_XLATE1      0x57    /* Select Translate Table 1  */
#define CCW3800_LOAD_FCB        0x63    /* Load Forms Control Buffer */
#define CCW3800_SEL_XLATE2      0x67    /* Select Translate Table 2  */
#define CCW3800_BLOCK_DC        0x73    /* Block Data Check          */
#define CCW3800_SEL_XLATE3      0x77    /* Select Translate Table 3  */
#define CCW3800_ALLOW_DC        0x7B    /* Allow Data Check          */
#define CCW3800_LOAD_XLATE      0x83    /* Load Translate Table      */
#define CCW3800_CLEAR_PRINTER   0x87    /* Clear Printer             */
#define CCW3800_SENSE_ID        0xE4    /* Sense ID                  */

/*-------------------------------------------------------------------*/
/* Sense Byte 0 Bit Definitions (GA26-1635)                          */
/*-------------------------------------------------------------------*/
#define PRT3800_SNS0_CMDREJ     0x80    /* Command Reject            */
#define PRT3800_SNS0_INTREQ     0x40    /* Intervention Required     */
#define PRT3800_SNS0_BUSOUT     0x20    /* Bus Out Check             */
#define PRT3800_SNS0_EQUIPCK    0x10    /* Equipment Check           */
#define PRT3800_SNS0_DATACK     0x08    /* Data Check                */
#define PRT3800_SNS0_LOADCK     0x04    /* Load Check / Overrun      */
#define PRT3800_SNS0_CH9        0x02    /* Channel 9 / Subsystem     */
#define PRT3800_SNS0_EXT        0x01    /* Extended Sense Format     */

/*-------------------------------------------------------------------*/
/* WCGM Bank & Pre-Packed Glyph Structures                           */
/*-------------------------------------------------------------------*/
typedef struct _PRT3800_WCGM {
    BYTE    loaded;                     /* 1 = loaded (or default)   */
    BYTE    pitch;                      /* 10, 12, or 15 cpi         */
    BYTE    raw[PRT3800_WCGM_CHARS][PRT3800_CHAR_BYTES];
    /* Pre-packed 18-bit row masks (bit 17 = leftmost pel, bit 0 = right) */
    U32     rows[PRT3800_WCGM_CHARS][PRT3800_CHAR_HEIGHT];
} PRT3800_WCGM;

/*-------------------------------------------------------------------*/
/* Forms Control Buffer (FCB)                                        */
/*-------------------------------------------------------------------*/
typedef struct _PRT3800_FCB {
    int     loaded;                     /* 1 = loaded by host        */
    int     num_lines;                  /* Total lines on form       */
    BYTE    lpi[PRT3800_MAX_FCB_LINES]; /* 6, 8, or 12 lpi per line  */
    BYTE    chan[PRT3800_MAX_FCB_LINES];/* Channel 1..12 (0 = none)  */
    int     cur_line;                   /* Current line (1-based)    */
    int     cur_y_pel;                  /* Current vertical pel      */
} PRT3800_FCB;

/*-------------------------------------------------------------------*/
/* Copy Modification & Forms Overlay Sequence Structures             */
/*-------------------------------------------------------------------*/
typedef struct _PRT3800_COPYMOD {
    BYTE    copy_start;                 /* First copy number (1..255)*/
    BYTE    copy_count;                 /* Number of copies          */
    BYTE    line_start;                 /* Starting line (1-based)   */
    BYTE    line_count;                 /* Number of lines           */
    BYTE    col_start;                  /* Starting column (1-based) */
    BYTE    trc;                        /* Translate table (0..3)    */
    U16     text_len;                   /* Length of text bytes      */
    BYTE    text[256];                  /* Replacement EBCDIC data   */
} PRT3800_COPYMOD;

typedef struct _PRT3800_OVLY_GRP {
    BYTE    copies;                     /* Copies in this group      */
    BYTE    flash;                      /* 1 = forms flash active    */
    BYTE    copymod;                    /* 1 = copy mod active       */
} PRT3800_OVLY_GRP;

/*-------------------------------------------------------------------*/
/* Incremental PDF Writer Context                                    */
/*-------------------------------------------------------------------*/
typedef struct _PRT3800_PDF {
    FILE   *fp;                         /* Open PDF file handle      */
    char    cur_path[PATH_MAX];         /* Current open PDF filename */
    char    job_ts[32];                 /* Job start YYYYMMDD_HHMMSS */
    char    job_user[16];               /* Sniffed userid (optional) */
    char    job_name[16];               /* Sniffed jobname           */
    char    job_id[16];                 /* Sniffed JOBnnn/STCnnn/id  */
    int     meta_found;                 /* 1 = valid job meta found  */
    int     end_banner_seen;            /* 1 = END trailer seen      */
    U32     next_obj;                   /* Next PDF object number    */
    U32     page_count;                 /* Pages written to this PDF */
    U32     page_cap;                   /* Allocated page_objs slots */
    U32    *page_objs;                  /* Object IDs of /Page objs  */
    U32     xref_cap;                   /* Allocated xref slots      */
    U64    *xref_offsets;               /* Byte offsets per obj ID   */
} PRT3800_PDF;

/*-------------------------------------------------------------------*/
/* Main Per-Device IBM 3800-1 Context (stored in dev->dev_data)      */
/*-------------------------------------------------------------------*/
typedef struct _PRT3800_CTX {
    DEVBLK *dev;

    /* Configuration options (parsed from hercules.cnf / attach) */
    char    out_path[PATH_MAX];         /* Output .pdf file or dir   */
    char    overlay_dir[PATH_MAX];      /* Host forms overlay dir    */
    char    overlay_name[64];           /* Mounted flash overlay     */
    int     is_dir_mode;                /* 1 = split PDFs per job    */
    int     job_names;                  /* 1 = name PDFs from banner */
    int     num_wcgms;                  /* 2 or 4 (default 4)        */
    int     has_bts;                    /* 1 = Burster-Trimmer-Stack */
    int     senseid_enabled;            /* 1 = respond to 0xE4       */
    int     width_mil;                  /* Form width in 1/1000 in   */
    int     height_mil;                 /* Form height in 1/1000 in  */
    int     width_pels;                 /* Canvas width in H pels    */
    int     height_pels;                /* Canvas height in V pels   */
    int     row_stride;                 /* Bytes per scanline        */
    int     x_offset_pels;              /* Text H offset (+R / -L)   */
    int     y_offset_pels;              /* Text V offset (+D / -U)   */
    int     flash_x_pels;               /* Overlay H offset (+R/-L)  */
    int     flash_y_pels;               /* Overlay V offset (+D/-U)  */

    /* Dynamic printer subsystem state */
    PRT3800_WCGM     wcgm[PRT3800_MAX_WCGMS];
    BYTE             xlate[PRT3800_MAX_XLATE][256];
    BYTE             xlate_loaded[PRT3800_MAX_XLATE];
    BYTE             active_xlate;      /* 0..3                      */
    BYTE             trc_enabled;       /* 1 = OPTCD=J TRC active    */
    BYTE             block_dc;          /* 1 = Block Data Check      */
    BYTE             start_copy_num;    /* 1..255 (from 0x23)        */
    PRT3800_FCB      fcb;

    /* Copy modification & forms overlay sequence control */
    PRT3800_COPYMOD  copymods[PRT3800_MAX_COPYMODS];
    int              num_copymods;
    PRT3800_OVLY_GRP ovly_groups[PRT3800_MAX_OVLY_GROUPS];
    int              num_ovly_groups;

    /* Paper path & job counters (for Sense Intermediate Buffer) */
    U32     job_seq;                    /* Job file counter (dir)    */
    U32     pages_received;             /* Total pages received      */
    U32     pages_in_buffer;            /* Pages currently buffered  */
    U32     pages_at_transfer;          /* Pages at transfer station */
    U32     pages_at_fuser;             /* Pages at fuser            */
    U32     pages_stacked;              /* Total pages stacked       */
    BYTE    mark_form_pending;          /* 1 = draw carrier mark     */
    BYTE    errlog[PRT3800_SENSE_LEN];  /* Last 24-byte error log    */

    /* Reusable 1-bit monochrome page canvas (1 = black pel) */
    BYTE   *canvas;
    size_t  canvas_size;
    int     page_dirty;                 /* 1 = marks drawn on canvas */

    /* Loaded optical forms overlay ("flash") 1-bit bitmap */
    BYTE   *overlay_bits;               /* Same stride/size as canvas*/
    int     overlay_loaded;             /* 1 = overlay_bits valid    */
    int     flash_active;               /* 1 = composite on flush    */

    /* Active PDF stream */
    PRT3800_PDF pdf;
} PRT3800_CTX;

/*-------------------------------------------------------------------*/
/* Internal Module Functions                                         */
/*-------------------------------------------------------------------*/

/* prt3800_fonts.c */
void prt3800_pack_glyph( const BYTE raw[PRT3800_CHAR_BYTES],
                         U32 rows[PRT3800_CHAR_HEIGHT] );
void prt3800_init_default_fonts( PRT3800_CTX *ctx );
void prt3800_get_fallback_glyph( BYTE ebcdic,
                                 U32 rows[PRT3800_CHAR_HEIGHT] );

/* prt3800_render.c */
int  prt3800_canvas_init( PRT3800_CTX *ctx );
void prt3800_canvas_free( PRT3800_CTX *ctx );
void prt3800_canvas_clear( PRT3800_CTX *ctx );
void prt3800_render_line( PRT3800_CTX *ctx, const BYTE *data, U32 len,
                          int *data_check );
void prt3800_render_mark_form( PRT3800_CTX *ctx );
int  prt3800_overlay_load( PRT3800_CTX *ctx, const char *name );
void prt3800_overlay_free( PRT3800_CTX *ctx );
int  prt3800_pdf_flush_page( PRT3800_CTX *ctx );
int  prt3800_pdf_finish_job( PRT3800_CTX *ctx );
void prt3800_pdf_close( PRT3800_CTX *ctx );

#endif /* _PRT3800_H */
