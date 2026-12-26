/* PRT3800.C    (C) Copyright SDL-Hyperion Contributors, 2026        */
/*              IBM 3800 Model 1 Printing Subsystem Device Handler   */
/*                                                                   */
/*   Released under "The Q Public License Version 1"                 */
/*   (http://www.hercules-390.org/herclic.html) as modifications to  */
/*   Hercules.                                                       */

/*-------------------------------------------------------------------*/
/* Loadable HDL device handler (hdt3800) for the IBM 3800 Model 1    */
/* Printing Subsystem. Supports MVS 3.8j, z/OS, VM/370, and z/VM     */
/* channel programs and renders 180x144 pel output directly to PDF.  */
/*-------------------------------------------------------------------*/

#include "hstdinc.h"
#include "hercules.h"
#include "devtype.h"
#include "parser.h"
#include "prt3800.h"

/*-------------------------------------------------------------------*/
/* Immediate CCW table for IBM 3800 Model 1                          */
/* 1 = Immediate command (returns CE without data transfer)          */
/*-------------------------------------------------------------------*/
static BYTE prt3800_immed_commands[256] =
/* 0 1 2 3 4 5 6 7 8 9 A B C D E F */
{  0,0,0,1,0,0,0,1,0,0,0,1,0,0,0,0,  /* 0: 03 NOP, 07 EOT, 0B SP1   */
   0,0,0,1,0,0,0,1,0,0,0,1,0,0,0,0,  /* 1: 13 SP2, 17 MARK, 1B SP3  */
   0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,  /* 2: 23 LD COPY NUM (data)    */
   0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,  /* 3: 37 INIT PRINTER          */
   0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,  /* 4: 47 SEL XLATE 0           */
   0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,  /* 5: 57 SEL XLATE 1           */
   0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,  /* 6: 67 SEL XLATE 2           */
   0,0,0,1,0,0,0,1,0,0,0,1,0,0,0,0,  /* 7: 73 BLK DC, 77 XL3, 7B DC */
   0,0,0,0,0,0,0,1,0,0,0,1,0,0,0,0,  /* 8: 87 CLR PRT, 8B SKP CH1   */
   0,0,0,1,0,0,0,0,0,0,0,1,0,0,0,0,  /* 9: 93 SKP CH2, 9B SKP CH3   */
   0,0,0,1,0,0,0,0,0,0,0,1,0,0,0,0,  /* A: A3 SKP CH4, AB SKP CH5   */
   0,0,0,1,0,0,0,0,0,0,0,1,0,0,0,0,  /* B: B3 SKP CH6, BB SKP CH7   */
   0,0,0,1,0,0,0,0,0,0,0,1,0,0,0,0,  /* C: C3 SKP CH8, CB SKP CH9   */
   0,0,0,1,0,0,0,0,0,0,0,1,0,0,0,0,  /* D: D3 SKP CH10, DB SKP CH11 */
   0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,  /* E: E3 SKP CH12              */
   0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0   /* F:                          */
};

/*-------------------------------------------------------------------*/
/* Configuration Parameter Parser Table                              */
/*-------------------------------------------------------------------*/
static PARSER prt3800_ptab[] =
{
    { "wcgm",      "%d"            },
    { "bts",       NULL            },
    { "cfs",       NULL            },
    { "trc",       NULL            },
    { "notrc",     NULL            },
    { "nosenseid", NULL            },
    { "paper",     PARSER_STR_TYPE },
    { "flash",     PARSER_STR_TYPE },
    { "xoffset",   PARSER_STR_TYPE },
    { "yoffset",   PARSER_STR_TYPE },
    { "flashx",    PARSER_STR_TYPE },
    { "flashy",    PARSER_STR_TYPE },
    { "jobnames",  NULL            },
    { "nojobnames",NULL            },
    { NULL,        NULL            }
};

enum
{
    PRT3800_KW_WCGM = 1,
    PRT3800_KW_BTS,
    PRT3800_KW_CFS,
    PRT3800_KW_TRC,
    PRT3800_KW_NOTRC,
    PRT3800_KW_NOSENSEID,
    PRT3800_KW_PAPER,
    PRT3800_KW_FLASH,
    PRT3800_KW_XOFFSET,
    PRT3800_KW_YOFFSET,
    PRT3800_KW_FLASHX,
    PRT3800_KW_FLASHY,
    PRT3800_KW_JOBNAMES,
    PRT3800_KW_NOJOBNAMES
};

/*-------------------------------------------------------------------*/
/* Helper: Parse signed registration offset (pels, "in", or "mm")    */
/*-------------------------------------------------------------------*/
static int prt3800_parse_offset( const char *str, int dpi, int *out_pels )
{
    double val = 0.0;
    char  *end = NULL;
    double pels;

    if (!str || !*str || !out_pels)
        return -1;

    val = strtod( str, &end );
    if (end == str)
        return -1;

    while (*end && isspace( (unsigned char)*end ))
        end++;

    if (*end == '\0' || strcasecmp( end, "pels" ) == 0 ||
        strcasecmp( end, "pel" ) == 0 || strcasecmp( end, "px" ) == 0)
    {
        pels = val;
    }
    else if (strcasecmp( end, "in" ) == 0)
    {
        pels = val * (double)dpi;
    }
    else if (strcasecmp( end, "mm" ) == 0)
    {
        pels = (val / 25.4) * (double)dpi;
    }
    else
    {
        return -1;
    }

    *out_pels = (int)((pels >= 0.0) ? (pels + 0.5) : (pels - 0.5));
    return 0;
}

/*-------------------------------------------------------------------*/
/* Helper: Check whether a path refers to an existing directory      */
/*-------------------------------------------------------------------*/
static int is_directory_path( const char *path )
{
    struct stat st;
    size_t      len;

    if (!path || !*path)
        return 0;

    len = strlen( path );
    if (path[len - 1] == '/' || path[len - 1] == '\\')
        return 1;

    if (stat( path, &st ) == 0 && S_ISDIR( st.st_mode ))
        return 1;

    return 0;
}

/*-------------------------------------------------------------------*/
/* Helper: Sync summary FCB fields into DEVBLK for `fcb` console cmd */
/*-------------------------------------------------------------------*/
static void prt3800_sync_devblk_fcb( PRT3800_CTX *ctx )
{
    DEVBLK *dev = ctx->dev;
    int     i;
    int     max_fcb = (int)(sizeof(dev->fcb) / sizeof(dev->fcb[0]));

    dev->lpi   = (ctx->fcb.num_lines > 0) ? ctx->fcb.lpi[0] : 6;
    dev->lpp   = (ctx->fcb.num_lines > 0) ? ctx->fcb.num_lines : 60;
    dev->index = 0;

    memset( dev->fcb, 0, sizeof(dev->fcb) );
    for (i = 0; i < ctx->fcb.num_lines && i < max_fcb; i++)
        dev->fcb[i] = ctx->fcb.chan[i];
}

/*-------------------------------------------------------------------*/
/* Initialize default 6-LPI / 60-line FCB                            */
/*-------------------------------------------------------------------*/
static void prt3800_init_default_fcb( PRT3800_CTX *ctx )
{
    int i;

    memset( &ctx->fcb, 0, sizeof(ctx->fcb) );
    ctx->fcb.num_lines = 60;
    for (i = 0; i < ctx->fcb.num_lines; i++)
    {
        ctx->fcb.lpi[i]  = 6;
        ctx->fcb.chan[i] = 0;
    }
    ctx->fcb.chan[0]  = 1;   /* Line 1  = Channel 1 (top of form) */
    ctx->fcb.chan[59] = 12;  /* Line 60 = Channel 12 (overflow)   */
    ctx->fcb.cur_line  = 1;
    ctx->fcb.cur_y_pel = PRT3800_MARGIN_TOP_PELS;

    prt3800_sync_devblk_fcb( ctx );
}

/*-------------------------------------------------------------------*/
/* Format 24-byte 3800-1 sense data for Hercules trace/console       */
/*-------------------------------------------------------------------*/
static void prt3800_format_sense( const DEVBLK *dev, char *buf,
                                  size_t len )
{
    snprintf( buf, len,
              "SNS0=%02X SNS1=%02X FMT/ERA=%02X %02X%02X%02X%02X%02X",
              dev->sense[0], dev->sense[1], dev->sense[2],
              dev->sense[3], dev->sense[4], dev->sense[5],
              dev->sense[6], dev->sense[7] );
}

/*-------------------------------------------------------------------*/
/* Set 24-byte sense condition and record in error log               */
/*-------------------------------------------------------------------*/
static void prt3800_set_sense( PRT3800_CTX *ctx, BYTE sns0, BYTE sns1,
                               BYTE era )
{
    DEVBLK *dev = ctx->dev;

    memset( dev->sense, 0, PRT3800_SENSE_LEN );
    dev->sense[0]  = sns0;
    dev->sense[1]  = sns1;
    dev->sense[2]  = era;
    dev->sense[12] = (BYTE)(ctx->pages_in_buffer   & 0xFF);
    dev->sense[13] = (BYTE)(ctx->pages_at_transfer & 0xFF);
    dev->sense[14] = (BYTE)(ctx->pages_at_fuser    & 0xFF);
    dev->numsense  = PRT3800_SENSE_LEN;

    memcpy( ctx->errlog, dev->sense, PRT3800_SENSE_LEN );
}

/*-------------------------------------------------------------------*/
/* Advance vertical position by N lines (flushing page on wrap)      */
/*-------------------------------------------------------------------*/
static void prt3800_space_lines( PRT3800_CTX *ctx, int lines,
                                 BYTE *unitstat )
{
    int i;

    for (i = 0; i < lines; i++)
    {
        int idx   = ctx->fcb.cur_line - 1;
        int lpi   = (idx >= 0 && idx < ctx->fcb.num_lines)
                    ? ctx->fcb.lpi[idx] : 6;
        int step  = (lpi == 12) ? 12 : (lpi == 8) ? 18 : 24;

        ctx->fcb.cur_line++;
        ctx->fcb.cur_y_pel += step;

        if (ctx->fcb.cur_line > ctx->fcb.num_lines ||
            ctx->fcb.cur_y_pel + PRT3800_CHAR_HEIGHT >
                ctx->height_pels - PRT3800_MARGIN_BOT_PELS)
        {
            if (ctx->page_dirty)
                prt3800_pdf_flush_page( ctx );
            ctx->fcb.cur_line  = 1;
            ctx->fcb.cur_y_pel = PRT3800_MARGIN_TOP_PELS;
        }

        idx = ctx->fcb.cur_line - 1;
        if (idx >= 0 && idx < ctx->fcb.num_lines)
        {
            if (ctx->fcb.chan[idx] == 12)
                *unitstat |= CSW_UX;
            else if (ctx->fcb.chan[idx] == 9)
            {
                prt3800_set_sense( ctx, PRT3800_SNS0_CH9, 0x00, 0x00 );
                *unitstat |= CSW_UC;
            }
        }
    }
}

/*-------------------------------------------------------------------*/
/* Skip vertically to FCB channel 1..12                              */
/*-------------------------------------------------------------------*/
static void prt3800_skip_channel( PRT3800_CTX *ctx, int target_ch,
                                  BYTE *unitstat )
{
    int start_line = ctx->fcb.cur_line;
    int max_steps  = ctx->fcb.num_lines + 1;
    int step;

    for (step = 0; step < max_steps; step++)
    {
        int idx = ctx->fcb.cur_line - 1;
        int lpi = (idx >= 0 && idx < ctx->fcb.num_lines)
                  ? ctx->fcb.lpi[idx] : 6;
        int dy  = (lpi == 12) ? 12 : (lpi == 8) ? 18 : 24;

        ctx->fcb.cur_line++;
        ctx->fcb.cur_y_pel += dy;

        if (ctx->fcb.cur_line > ctx->fcb.num_lines)
        {
            if (ctx->page_dirty)
                prt3800_pdf_flush_page( ctx );
            ctx->fcb.cur_line  = 1;
            ctx->fcb.cur_y_pel = PRT3800_MARGIN_TOP_PELS;
        }

        idx = ctx->fcb.cur_line - 1;
        if (idx >= 0 && idx < ctx->fcb.num_lines &&
            ctx->fcb.chan[idx] == (BYTE)target_ch)
        {
            if (target_ch == 12)
                *unitstat |= CSW_UX;
            return;
        }

        if (ctx->fcb.cur_line == start_line)
            break;
    }

    /* Channel not found in FCB: advance to top of next form */
    if (ctx->page_dirty)
        prt3800_pdf_flush_page( ctx );
    ctx->fcb.cur_line  = 1;
    ctx->fcb.cur_y_pel = PRT3800_MARGIN_TOP_PELS;
}

/*-------------------------------------------------------------------*/
/* Load FCB (CCW 0x63)                                               */
/*-------------------------------------------------------------------*/
static int prt3800_load_fcb( PRT3800_CTX *ctx, const BYTE *buf,
                             U32 count )
{
    U32 i;
    int line = 0;

    if (count < 2 || count > PRT3800_MAX_FCB_LINES + 2)
        return -1;

    memset( &ctx->fcb, 0, sizeof(ctx->fcb) );

    /* Byte 0 is FCB header/format byte; bytes 1..count-1 are lines  */
    for (i = 1; i < count && line < PRT3800_MAX_FCB_LINES; i++)
    {
        BYTE b    = buf[i];
        BYTE ch   = b & 0x0F;
        BYTE lpic = (b >> 4) & 0x07;

        if (ch > 12)
            return -1;

        ctx->fcb.chan[line] = ch;
        if (lpic == 0x02)
            ctx->fcb.lpi[line] = 12;
        else if (lpic == 0x01)
            ctx->fcb.lpi[line] = 8;
        else
            ctx->fcb.lpi[line] = 6;

        line++;
    }

    if (line == 0)
        return -1;

    ctx->fcb.loaded    = 1;
    ctx->fcb.num_lines = line;
    ctx->fcb.cur_line  = 1;
    ctx->fcb.cur_y_pel = PRT3800_MARGIN_TOP_PELS;

    prt3800_sync_devblk_fcb( ctx );
    return 0;
}

/*-------------------------------------------------------------------*/
/* Load WCGM (CCW 0x53) & Load Graphic Character Mod (CCW 0x25)      */
/*-------------------------------------------------------------------*/
static int prt3800_load_wcgm( PRT3800_CTX *ctx, const BYTE *buf,
                              U32 count )
{
    U32 off = 0;

    if (count < 2)
        return -1;

    /* Header: byte 0 = target WCGM (bits 0..1) / starting slot,     */
    /* followed by 72-byte glyph scan patterns                       */
    while (off + 2 + PRT3800_CHAR_BYTES <= count)
    {
        int wcgm_id = (buf[off] >> 6) & 0x03;
        int slot    =  buf[off]       & 0x3F;
        BYTE pcode  =  buf[off + 1]   & 0x03;

        if (wcgm_id >= ctx->num_wcgms)
            return -1;

        off += 2;
        memcpy( ctx->wcgm[wcgm_id].raw[slot],
                buf + off, PRT3800_CHAR_BYTES );
        prt3800_pack_glyph( ctx->wcgm[wcgm_id].raw[slot],
                            ctx->wcgm[wcgm_id].rows[slot] );
        ctx->wcgm[wcgm_id].loaded = 1;
        ctx->wcgm[wcgm_id].pitch  = (pcode == 2) ? 15 :
                                    (pcode == 1) ? 12 : 10;
        off += PRT3800_CHAR_BYTES;
    }

    return 0;
}

/*-------------------------------------------------------------------*/
/* Load Translate Table (CCW 0x83)                                   */
/*-------------------------------------------------------------------*/
static int prt3800_load_xlate( PRT3800_CTX *ctx, const BYTE *buf,
                               U32 count )
{
    int tbl;

    if (count == 256)
    {
        tbl = ctx->active_xlate & 0x03;
        memcpy( ctx->xlate[tbl], buf, 256 );
        ctx->xlate_loaded[tbl] = 1;
        return 0;
    }
    if (count >= 257)
    {
        tbl = buf[0] & 0x03;
        memcpy( ctx->xlate[tbl], buf + 1, 256 );
        ctx->xlate_loaded[tbl] = 1;
        return 0;
    }
    return -1;
}

/*-------------------------------------------------------------------*/
/* Device Initialization Handler                                     */
/*-------------------------------------------------------------------*/
static int prt3800_init_handler( DEVBLK *dev, int argc, char *argv[] )
{
    PRT3800_CTX *ctx;
    int          i, pc;
    union {
        int  num;
        char text[MAX_PARSER_STRLEN + 1];
    } res;

    if (dev->reinit && dev->dev_data)
    {
        PRT3800_CTX *old = (PRT3800_CTX *)dev->dev_data;
        prt3800_pdf_close( old );
        prt3800_overlay_free( old );
        prt3800_canvas_free( old );
        free( old );
        dev->dev_data = NULL;
    }

    ctx = (PRT3800_CTX *)calloc( 1, sizeof(PRT3800_CTX) );
    if (!ctx)
        return -1;

    ctx->dev             = dev;
    ctx->job_names       = 1;
    ctx->num_wcgms       = 4;
    ctx->has_bts         = 1;
    ctx->senseid_enabled = 1;
    ctx->start_copy_num  = 1;
    ctx->width_mil       = PRT3800_DEF_WIDTH_MIL;
    ctx->height_mil      = PRT3800_DEF_HEIGHT_MIL;

    /* First non-option argument is output PDF file or directory */
    if (argc < 1)
    {
        snprintf( ctx->out_path, sizeof(ctx->out_path),
                  "prt%04x.pdf", (unsigned)dev->devnum );
        i = 0;
    }
    else
    {
        STRLCPY( ctx->out_path, argv[0] );
        i = 1;
    }

    for (; i < argc; i++)
    {
        /* Handle overlay=<dir> directly so full PATH_MAX paths work */
        if (strncasecmp( argv[i], "overlay=", 8 ) == 0)
        {
            STRLCPY( ctx->overlay_dir, argv[i] + 8 );
            continue;
        }

        pc = parser( prt3800_ptab, argv[i], &res );
        if (pc <= 0)
        {
            WRMSG( HHC01012, "E", LCSS_DEVNUM, argv[i] );
            free( ctx );
            return -1;
        }

        switch (pc)
        {
            case PRT3800_KW_WCGM:
                if (res.num != 2 && res.num != 4)
                {
                    WRMSG( HHC01012, "E", LCSS_DEVNUM, argv[i] );
                    free( ctx );
                    return -1;
                }
                ctx->num_wcgms = res.num;
                break;

            case PRT3800_KW_BTS:
                ctx->has_bts = 1;
                break;

            case PRT3800_KW_CFS:
                ctx->has_bts = 0;
                break;

            case PRT3800_KW_TRC:
                ctx->trc_enabled = 1;
                break;

            case PRT3800_KW_NOTRC:
                ctx->trc_enabled = 0;
                break;

            case PRT3800_KW_NOSENSEID:
                ctx->senseid_enabled = 0;
                break;

            case PRT3800_KW_JOBNAMES:
                ctx->job_names = 1;
                break;

            case PRT3800_KW_NOJOBNAMES:
                ctx->job_names = 0;
                break;

            case PRT3800_KW_PAPER:
            {
                double w = 0.0, h = 0.0;
                if (sscanf( res.text, "%lf x %lf", &w, &h ) != 2 &&
                    sscanf( res.text, "%lfx%lf",   &w, &h ) != 2)
                {
                    WRMSG( HHC01012, "E", LCSS_DEVNUM, argv[i] );
                    free( ctx );
                    return -1;
                }
                if (w < 6.5 || w > 14.875 || h < 3.5 || h > 11.0)
                {
                    WRMSG( HHC01012, "E", LCSS_DEVNUM, argv[i] );
                    free( ctx );
                    return -1;
                }
                ctx->width_mil  = (int)(w * 1000.0 + 0.5);
                ctx->height_mil = (int)(h * 1000.0 + 0.5);
                break;
            }

            case PRT3800_KW_FLASH:
                STRLCPY( ctx->overlay_name, res.text );
                break;

            case PRT3800_KW_XOFFSET:
                if (prt3800_parse_offset( res.text, PRT3800_H_DPI,
                                          &ctx->x_offset_pels ) < 0)
                {
                    WRMSG( HHC01012, "E", LCSS_DEVNUM, argv[i] );
                    free( ctx );
                    return -1;
                }
                break;

            case PRT3800_KW_YOFFSET:
                if (prt3800_parse_offset( res.text, PRT3800_V_DPI,
                                          &ctx->y_offset_pels ) < 0)
                {
                    WRMSG( HHC01012, "E", LCSS_DEVNUM, argv[i] );
                    free( ctx );
                    return -1;
                }
                break;

            case PRT3800_KW_FLASHX:
                if (prt3800_parse_offset( res.text, PRT3800_H_DPI,
                                          &ctx->flash_x_pels ) < 0)
                {
                    WRMSG( HHC01012, "E", LCSS_DEVNUM, argv[i] );
                    free( ctx );
                    return -1;
                }
                break;

            case PRT3800_KW_FLASHY:
                if (prt3800_parse_offset( res.text, PRT3800_V_DPI,
                                          &ctx->flash_y_pels ) < 0)
                {
                    WRMSG( HHC01012, "E", LCSS_DEVNUM, argv[i] );
                    free( ctx );
                    return -1;
                }
                break;
        }
    }

    ctx->is_dir_mode = is_directory_path( ctx->out_path );

    if (prt3800_canvas_init( ctx ) < 0)
    {
        free( ctx );
        return -1;
    }

    if (ctx->overlay_dir[0] && ctx->overlay_name[0])
    {
        if (prt3800_overlay_load( ctx, ctx->overlay_name ) == 0)
            ctx->flash_active = 1;
    }

    prt3800_init_default_fonts( ctx );
    prt3800_init_default_fcb( ctx );

    /* Populate DEVBLK fields */
    dev->devtype   = 0x3800;
    dev->dev_data  = ctx;
    dev->fd        = 0;                 /* Ensure config.c calls close */
    dev->bufsize   = PRT3800_BUFF_SIZE;
    dev->cdwmerge  = 1;
    dev->numsense  = PRT3800_SENSE_LEN;
    dev->sns       = prt3800_format_sense;
    STRLCPY( dev->filename, ctx->out_path );

    /* Sense ID response: FF 38 00 01 38 00 01 (IBM 3800 Model 1) */
    dev->numdevid  = PRT3800_DEVID_LEN;
    dev->devid[0]  = 0xFF;
    dev->devid[1]  = 0x38;
    dev->devid[2]  = 0x00;
    dev->devid[3]  = 0x01;
    dev->devid[4]  = 0x38;
    dev->devid[5]  = 0x00;
    dev->devid[6]  = 0x01;

    return 0;
}

/*-------------------------------------------------------------------*/
/* Query Device Definition                                           */
/*-------------------------------------------------------------------*/
static void prt3800_query_device( DEVBLK *dev, char **devclass,
                                  int buflen, char *buffer )
{
    char         filename[PATH_MAX + 1];
    PRT3800_CTX *ctx;

    BEGIN_DEVICE_CLASS_QUERY( "PRT", dev, devclass, buflen, buffer );

    ctx = (PRT3800_CTX *)dev->dev_data;
    if (!ctx)
    {
        snprintf( buffer, buflen, "%s", filename );
        return;
    }

    {
        char offstr[64];
        offstr[0] = '\0';
        if (ctx->x_offset_pels || ctx->y_offset_pels ||
            ctx->flash_x_pels  || ctx->flash_y_pels)
        {
            snprintf( offstr, sizeof(offstr),
                      " off=(%+d,%+d) foff=(%+d,%+d)",
                      ctx->x_offset_pels, ctx->y_offset_pels,
                      ctx->flash_x_pels,  ctx->flash_y_pels );
        }

        snprintf( buffer, buflen,
                  "%s [3800-1 PDF%s wcgm=%d %s%s%s%s pages=%u]",
                  filename,
                  ctx->is_dir_mode ? "/dir" : "",
                  ctx->num_wcgms,
                  ctx->has_bts ? "bts" : "cfs",
                  ctx->overlay_loaded ? " flash=" : "",
                  ctx->overlay_loaded ? ctx->overlay_name : "",
                  offstr,
                  (unsigned)ctx->pages_stacked );
    }
}

/*-------------------------------------------------------------------*/
/* Close Device                                                      */
/*-------------------------------------------------------------------*/
static int prt3800_close_device( DEVBLK *dev )
{
    PRT3800_CTX *ctx = (PRT3800_CTX *)dev->dev_data;

    if (ctx)
    {
        prt3800_pdf_close( ctx );
        prt3800_overlay_free( ctx );
        prt3800_canvas_free( ctx );
        free( ctx );
        dev->dev_data = NULL;
    }

    dev->fd = -1;
    return 0;
}

/*-------------------------------------------------------------------*/
/* Execute a Channel Command Word (CCW)                              */
/*-------------------------------------------------------------------*/
static void prt3800_execute_ccw( DEVBLK *dev, BYTE code, BYTE flags,
                                 BYTE chained, U32 count, BYTE prevcode,
                                 int ccwseq, BYTE *iobuf, BYTE *more,
                                 BYTE *unitstat, U32 *residual )
{
    PRT3800_CTX *ctx = (PRT3800_CTX *)dev->dev_data;
    U32          num;
    int          dc = 0;

    UNREFERENCED( flags );
    UNREFERENCED( chained );
    UNREFERENCED( prevcode );
    UNREFERENCED( ccwseq );

    *more     = 0;
    *unitstat = 0;

    if (!ctx)
    {
        *unitstat = CSW_UC;
        dev->sense[0] = PRT3800_SNS0_EQUIPCK;
        return;
    }

    /* Basic Sense (0x04) & Sense ID (0xE4) allowed even if stopped */
    if (dev->stopdev &&
        code != CCW3800_SENSE &&
        code != CCW3800_SENSE_ID &&
        code != CCW3800_SENSE_IB &&
        code != CCW3800_SENSE_ERRLOG)
    {
        prt3800_set_sense( ctx, PRT3800_SNS0_INTREQ, 0x00, 0x00 );
        *unitstat = CSW_UC;
        return;
    }

    switch (code)
    {
        /*-----------------------------------------------------------*/
        /* Control No-Op                                             */
        /*-----------------------------------------------------------*/
        case CCW3800_NOP:
            *residual = count;
            *unitstat = CSW_CE | CSW_DE;
            break;

        /*-----------------------------------------------------------*/
        /* Basic Sense (24 bytes)                                    */
        /*-----------------------------------------------------------*/
        case CCW3800_SENSE:
            num = (count < dev->numsense) ? count : dev->numsense;
            if (count < dev->numsense)
                *more = 1;
            memcpy( iobuf, dev->sense, num );
            *residual = count - num;
            memset( dev->sense, 0, PRT3800_SENSE_LEN );
            *unitstat = CSW_CE | CSW_DE;
            break;

        /*-----------------------------------------------------------*/
        /* Sense Intermediate Buffer (0x14)                          */
        /* 12-byte Request Printer Information (X'F300') layout      */
        /* per IBM 3800-1 GA26-1635 & MVS 3.8J JES2 $BFW (BFWSENS):  */
        /*   0-1: BFWCPGID  Channel Page ID (16-bit BE)              */
        /*   2-3: BFWFCBLN  FCB Line Position (16-bit BE)            */
        /*   4-5: BFWSPGID  Stacker Page ID (16-bit BE)              */
        /*   6-7: BFWFPGID  Fuser Page ID (16-bit BE)                */
        /*   8-9: BFWXPGID  Transfer Station Page ID (16-bit BE)     */
        /*    10: BFWFWITH  Forms Width (half-inches)                */
        /*    11: BFWFLENG  Forms Length (half-inches, 11"=22)       */
        /*-----------------------------------------------------------*/
        case CCW3800_SENSE_IB:
        {
            BYTE sib[PRT3800_SIB_LEN];
            U16  cpg = (U16)(ctx->pages_received & 0xFFFF);
            U16  spg = (U16)(ctx->pages_stacked  & 0xFFFF);
            U16  fln = (U16)((ctx->fcb.cur_line + 1) & 0xFFFF);

            memset( sib, 0, sizeof(sib) );
            sib[0]  = (BYTE)((cpg >> 8) & 0xFF);
            sib[1]  = (BYTE)( cpg       & 0xFF);
            sib[2]  = (BYTE)((fln >> 8) & 0xFF);
            sib[3]  = (BYTE)( fln       & 0xFF);
            sib[4]  = (BYTE)((spg >> 8) & 0xFF);
            sib[5]  = (BYTE)( spg       & 0xFF);
            sib[6]  = (BYTE)((spg >> 8) & 0xFF);
            sib[7]  = (BYTE)( spg       & 0xFF);
            sib[8]  = (BYTE)((spg >> 8) & 0xFF);
            sib[9]  = (BYTE)( spg       & 0xFF);
            sib[10] = (BYTE)(((ctx->width_mil  + 250) / 500) & 0xFF);
            sib[11] = (BYTE)(((ctx->height_mil + 250) / 500) & 0xFF);
            num = (count < sizeof(sib)) ? count : (U32)sizeof(sib);
            if (count < sizeof(sib))
                *more = 1;
            memcpy( iobuf, sib, num );
            *residual = count - num;
            *unitstat = CSW_CE | CSW_DE;
            break;
        }

        /*-----------------------------------------------------------*/
        /* Sense Error Log (0x24)                                    */
        /*-----------------------------------------------------------*/
        case CCW3800_SENSE_ERRLOG:
            num = (count < PRT3800_SENSE_LEN) ? count : PRT3800_SENSE_LEN;
            if (count < PRT3800_SENSE_LEN)
                *more = 1;
            memcpy( iobuf, ctx->errlog, num );
            *residual = count - num;
            *unitstat = CSW_CE | CSW_DE;
            break;

        /*-----------------------------------------------------------*/
        /* Sense ID (0xE4)                                           */
        /*-----------------------------------------------------------*/
        case CCW3800_SENSE_ID:
            if (!ctx->senseid_enabled)
            {
                prt3800_set_sense( ctx, PRT3800_SNS0_CMDREJ, 0x00, 0x00 );
                *unitstat = CSW_UC;
                break;
            }
            num = (count < dev->numdevid) ? count : dev->numdevid;
            if (count < dev->numdevid)
                *more = 1;
            memcpy( iobuf, dev->devid, num );
            *residual = count - num;
            *unitstat = CSW_CE | CSW_DE;
            break;

        /*-----------------------------------------------------------*/
        /* Write Family: No Space / Space 1..3                       */
        /*-----------------------------------------------------------*/
        case CCW3800_WRITE_NOSP:
        case CCW3800_WRITE_SP1:
        case CCW3800_WRITE_SP2:
        case CCW3800_WRITE_SP3:
            prt3800_render_line( ctx, iobuf, count, &dc );
            *residual = 0;
            *unitstat = CSW_CE | CSW_DE;
            if (code != CCW3800_WRITE_NOSP)
                prt3800_space_lines( ctx, (code >> 3) & 0x03, unitstat );
            if (dc)
            {
                prt3800_set_sense( ctx, PRT3800_SNS0_DATACK, 0x00, 0x00 );
                *unitstat |= CSW_UC;
            }
            break;

        /*-----------------------------------------------------------*/
        /* Write and Skip to Channel 1..12                           */
        /*-----------------------------------------------------------*/
        case 0x89: case 0x91: case 0x99: case 0xA1:
        case 0xA9: case 0xB1: case 0xB9: case 0xC1:
        case 0xC9: case 0xD1: case 0xD9: case 0xE1:
            prt3800_render_line( ctx, iobuf, count, &dc );
            *residual = 0;
            *unitstat = CSW_CE | CSW_DE;
            prt3800_skip_channel( ctx, ((code - 0x89) >> 3) + 1,
                                  unitstat );
            if (dc)
            {
                prt3800_set_sense( ctx, PRT3800_SNS0_DATACK, 0x00, 0x00 );
                *unitstat |= CSW_UC;
            }
            break;

        /*-----------------------------------------------------------*/
        /* Space 1..3 Lines Immediate                                */
        /*-----------------------------------------------------------*/
        case CCW3800_SPACE1_IMM:
        case CCW3800_SPACE2_IMM:
        case CCW3800_SPACE3_IMM:
            *residual = count;
            *unitstat = CSW_CE | CSW_DE;
            prt3800_space_lines( ctx, (code >> 3) & 0x03, unitstat );
            break;

        /*-----------------------------------------------------------*/
        /* Skip to Channel 1..12 Immediate                           */
        /*-----------------------------------------------------------*/
        case 0x8B: case 0x93: case 0x9B: case 0xA3:
        case 0xAB: case 0xB3: case 0xBB: case 0xC3:
        case 0xCB: case 0xD3: case 0xDB: case 0xE3:
            *residual = count;
            *unitstat = CSW_CE | CSW_DE;
            prt3800_skip_channel( ctx, ((code - 0x8B) >> 3) + 1,
                                  unitstat );
            break;

        /*-----------------------------------------------------------*/
        /* 3800-1 Subsystem Control & Load Commands                  */
        /*-----------------------------------------------------------*/
        case CCW3800_EOT:
            if (ctx->page_dirty)
                prt3800_pdf_flush_page( ctx );
            /*
             * Keep multi-SYSOUT JES2 jobs together in a single PDF across
             * mid-job End of Transmission (EOT) boundaries; close the PDF
             * once the END banner has been printed (or immediately for
             * non-bannered / raw jobs where meta_found == 0).
             */
            if (ctx->is_dir_mode &&
                (!ctx->pdf.meta_found || ctx->pdf.end_banner_seen))
                prt3800_pdf_finish_job( ctx );
            *residual = count;
            *unitstat = CSW_CE | CSW_DE;
            break;

        case CCW3800_MARK_FORM:
            ctx->mark_form_pending = 1;
            *residual = count;
            *unitstat = CSW_CE | CSW_DE;
            break;

        case CCW3800_LOAD_COPY_NUM:
            if (count < 1 || iobuf[0] == 0)
            {
                prt3800_set_sense( ctx, PRT3800_SNS0_LOADCK, 0x00, 0x00 );
                *unitstat = CSW_CE | CSW_DE | CSW_UC;
                break;
            }
            ctx->start_copy_num = iobuf[0];
            *residual = 0;
            *unitstat = CSW_CE | CSW_DE;
            break;

        case CCW3800_LOAD_GCM:
        case CCW3800_LOAD_WCGM:
            if (prt3800_load_wcgm( ctx, iobuf, count ) < 0)
            {
                prt3800_set_sense( ctx, PRT3800_SNS0_LOADCK, 0x00, 0x00 );
                *unitstat = CSW_CE | CSW_DE | CSW_UC;
                break;
            }
            *residual = 0;
            *unitstat = CSW_CE | CSW_DE;
            break;

        case CCW3800_LOAD_COPY_MOD:
            /* Accept copy modification segments (full apply in Ph 2) */
            ctx->num_copymods = 0;
            *residual = 0;
            *unitstat = CSW_CE | CSW_DE;
            break;

        case CCW3800_EXEC_ORDER:
            /* Execute Order (0x33): accept order bytes (e.g. F3 00) */
            *residual = 0;
            *unitstat = CSW_CE | CSW_DE;
            break;

        case CCW3800_INIT_PRINTER:
            ctx->active_xlate    = 0;
            ctx->start_copy_num  = 1;
            ctx->num_copymods    = 0;
            ctx->num_ovly_groups = 0;
            /* Note: Initialize Printer (0x37) does NOT reset Block Data Check (0x73) */
            *residual = count;
            *unitstat = CSW_CE | CSW_DE;
            break;

        case CCW3800_LOAD_OVLY_SEQ:
        {
            /* Each entry specifies copy count & flash/copymod flags */
            U32 idx = 0;
            ctx->num_ovly_groups = 0;
            ctx->flash_active    = 0;
            while (idx + 1 < count &&
                   ctx->num_ovly_groups < PRT3800_MAX_OVLY_GROUPS)
            {
                PRT3800_OVLY_GRP *g =
                    &ctx->ovly_groups[ctx->num_ovly_groups++];
                g->copies  = iobuf[idx];
                g->flash   = (iobuf[idx + 1] & 0x80) ? 1 : 0;
                g->copymod = (iobuf[idx + 1] & 0x40) ? 1 : 0;
                if (g->flash && ctx->overlay_loaded)
                    ctx->flash_active = 1;
                idx += 2;
            }
            *residual = 0;
            *unitstat = CSW_CE | CSW_DE;
            break;
        }

        case CCW3800_SEL_XLATE0:
        case CCW3800_SEL_XLATE1:
        case CCW3800_SEL_XLATE2:
        case CCW3800_SEL_XLATE3:
            ctx->active_xlate = (BYTE)((code - CCW3800_SEL_XLATE0) >> 4);
            *residual = count;
            *unitstat = CSW_CE | CSW_DE;
            break;

        case CCW3800_LOAD_FCB:
            if (prt3800_load_fcb( ctx, iobuf, count ) < 0)
            {
                prt3800_set_sense( ctx, PRT3800_SNS0_LOADCK, 0x00, 0x00 );
                *unitstat = CSW_CE | CSW_DE | CSW_UC;
                break;
            }
            *residual = 0;
            *unitstat = CSW_CE | CSW_DE;
            break;

        case CCW3800_BLOCK_DC:
            ctx->block_dc = 1;
            *residual = count;
            *unitstat = CSW_CE | CSW_DE;
            break;

        case CCW3800_ALLOW_DC:
            ctx->block_dc = 0;
            *residual = count;
            *unitstat = CSW_CE | CSW_DE;
            break;

        case CCW3800_LOAD_XLATE:
            if (prt3800_load_xlate( ctx, iobuf, count ) < 0)
            {
                prt3800_set_sense( ctx, PRT3800_SNS0_LOADCK, 0x00, 0x00 );
                *unitstat = CSW_CE | CSW_DE | CSW_UC;
                break;
            }
            *residual = 0;
            *unitstat = CSW_CE | CSW_DE;
            break;

        case CCW3800_CLEAR_PRINTER:
            if (ctx->page_dirty)
                prt3800_pdf_flush_page( ctx );
            /*
             * Keep multi-SYSOUT / multi-font JES2 jobs together in a single
             * PDF across mid-job Clear Printer (0x87) font/FCB switches;
             * close the PDF once the END banner has been printed (or for
             * non-bannered / raw jobs where meta_found == 0).
             */
            if (ctx->is_dir_mode &&
                (!ctx->pdf.meta_found || ctx->pdf.end_banner_seen))
                prt3800_pdf_finish_job( ctx );
            ctx->pages_in_buffer   = 0;
            ctx->pages_at_transfer = 0;
            ctx->pages_at_fuser    = 0;
            *residual = count;
            *unitstat = CSW_CE | CSW_DE;
            break;

        default:
            prt3800_set_sense( ctx, PRT3800_SNS0_CMDREJ, 0x00, 0x00 );
            *unitstat = CSW_UC;
            break;
    }
}

/*-------------------------------------------------------------------*/
/* Device Handler Function Table                                     */
/*-------------------------------------------------------------------*/
static DEVHND prt3800_device_hndinfo =
{
    &prt3800_init_handler,              /* Device Initialization     */
    &prt3800_execute_ccw,               /* Device CCW execute        */
    &prt3800_close_device,              /* Device Close              */
    &prt3800_query_device,              /* Device Query              */
    NULL,                               /* Device Extended Query     */
    NULL,                               /* Device Start channel pgm  */
    NULL,                               /* Device End channel pgm    */
    NULL,                               /* Device Resume channel pgm */
    NULL,                               /* Device Suspend channel pgm*/
    NULL,                               /* Device Halt channel pgm   */
    NULL,                               /* Device Read               */
    NULL,                               /* Device Write              */
    NULL,                               /* Device Query used         */
    NULL,                               /* Device Reserve            */
    NULL,                               /* Device Release            */
    NULL,                               /* Device Attention          */
    prt3800_immed_commands,             /* Immediate CCW Codes       */
    NULL,                               /* Signal Adapter Input      */
    NULL,                               /* Signal Adapter Output     */
    NULL,                               /* Signal Adapter Sync       */
    NULL,                               /* Signal Adapter Output Mult*/
    NULL,                               /* QDIO subsys desc          */
    NULL,                               /* QDIO set subchan ind      */
    NULL,                               /* Hercules suspend          */
    NULL                                /* Hercules resume           */
};

/*-------------------------------------------------------------------*/
/* Hercules Dynamic Loader (HDL) Registration Sections               */
/*-------------------------------------------------------------------*/
#if defined( HDL_USE_LIBTOOL )
#define hdl_ddev hdt3800_LTX_hdl_ddev
#define hdl_depc hdt3800_LTX_hdl_depc
#define hdl_reso hdt3800_LTX_hdl_reso
#define hdl_init hdt3800_LTX_hdl_init
#define hdl_fini hdt3800_LTX_hdl_fini
#endif

HDL_DEPENDENCY_SECTION;
{
    HDL_DEPENDENCY( HERCULES );
    HDL_DEPENDENCY( DEVBLK );
    HDL_DEPENDENCY( SYSBLK );
}
END_DEPENDENCY_SECTION

HDL_DEVICE_SECTION;
{
    HDL_DEVICE( 3800, prt3800_device_hndinfo );
}
END_DEVICE_SECTION
