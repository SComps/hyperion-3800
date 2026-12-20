/* DSK3540.C    (C) Copyright SDL-Hyperion Contributors, 2026        */
/*              IBM 3540 Diskette Input/Output Unit Device Handler   */
/*                                                                   */
/*   Released under "The Q Public License Version 1"                 */
/*   (http://www.hercules-390.org/herclic.html) as modifications to  */
/*   Hercules.                                                       */

/*-------------------------------------------------------------------*/
/* Loadable HDL device handler (hdt3540) for the IBM 3540 Diskette   */
/* Input/Output Unit (Models B1 and B2).                             */
/*                                                                   */
/* Supports IBM Diskette 1 (3740/3540 Basic Data Exchange) geometry: */
/*   77 tracks (0..76) x 26 sectors (1..26) x 128 bytes = 256,256 B  */
/*   - Single-file H3540DSK (.d3540) container holding header,       */
/*     per-sector DDAM/metadata flags, and 256 KB sector data        */
/*   - Transparent backward compatibility with plain 256 KB .img     */
/*   - Up to 20 stacked diskette images in the autoloader hopper     */
/*     (listed inline or loaded from a 'hopper=<manifest>' file)     */
/*   - Optional 'init=VOLSER' blank Diskette 1 VOL1/HDR1 formatter   */
/*   - Optional 'ro' write-protect, 'raw', and 'debug' CCW tracing   */
/*-------------------------------------------------------------------*/

#include "hstdinc.h"
#include "hercules.h"
#include "devtype.h"
#include "parser.h"
#include "dsk3540.h"

/*-------------------------------------------------------------------*/
/* Immediate CCW Table for IBM 3540                                  */
/* 1 = Immediate command (completes without channel data transfer)   */
/*-------------------------------------------------------------------*/
static BYTE dsk3540_immed_commands[256] =
/* 0 1 2 3 4 5 6 7 8 9 A B C D E F */
{  0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,  /* 0: 03 NOP                    */
   0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,  /* 1:                           */
   0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,  /* 2: 23 FEED/STACKER 1         */
   0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,  /* 3: 33 FEED/STACKER 2         */
   0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,  /* 4: 43 FEED/EJECT 1           */
   0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,  /* 5:                           */
   0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,  /* 6: 63 FEED/EJECT 2           */
   0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,  /* 7:                           */
   0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,  /* 8:                           */
   0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,  /* 9:                           */
   0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,  /* A:                           */
   0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,  /* B:                           */
   0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,  /* C:                           */
   0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,  /* D:                           */
   0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,  /* E:                           */
   0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0   /* F:                           */
};

/*-------------------------------------------------------------------*/
/* Configuration Parameter Parser Table                              */
/*-------------------------------------------------------------------*/
static PARSER dsk3540_ptab[] =
{
    { "ro",     NULL            },
    { "rw",     NULL            },
    { "raw",    NULL            },
    { "debug",  NULL            },
    { "init",   PARSER_STR_TYPE },
    { "hopper", PARSER_STR_TYPE },
    { NULL,     NULL            }
};

enum
{
    DSK3540_KW_RO = 1,
    DSK3540_KW_RW,
    DSK3540_KW_RAW,
    DSK3540_KW_DEBUG,
    DSK3540_KW_INIT,
    DSK3540_KW_HOPPER
};

/*-------------------------------------------------------------------*/
/* Helper: Linear sector index (0..2001) from track (0..76) &        */
/*         sector (1..26)                                            */
/*-------------------------------------------------------------------*/
static int dsk3540_sec_index( int track, int sector )
{
    if (track < 0 || track >= DSK3540_TRACKS ||
        sector < 1 || sector > DSK3540_SECTORS)
        return -1;
    return (track * DSK3540_SECTORS) + (sector - 1);
}

/*-------------------------------------------------------------------*/
/* Helper: Advance head to next sequential sector/track              */
/*-------------------------------------------------------------------*/
static void dsk3540_advance_sector( DSK3540_CTX *ctx )
{
    ctx->cur_sector++;
    if (ctx->cur_sector > DSK3540_SECTORS)
    {
        ctx->cur_sector = 1;
        if (ctx->cur_track + 1 < DSK3540_TRACKS)
            ctx->cur_track++;
    }
}

/*-------------------------------------------------------------------*/
/* Helper: Format 2-byte sense data for Hercules trace/console       */
/*-------------------------------------------------------------------*/
static void dsk3540_format_sense( const DEVBLK *dev, char *buf,
                                  size_t len )
{
    snprintf( buf, len, "SNS0=%02X SNS1=%02X",
              dev->sense[0], dev->sense[1] );
}

/*-------------------------------------------------------------------*/
/* Helper: Set 2-byte sense condition                                */
/*-------------------------------------------------------------------*/
static void dsk3540_set_sense( DSK3540_CTX *ctx, BYTE sns0, BYTE sns1 )
{
    DEVBLK *dev = ctx->dev;

    memset( dev->sense, 0, sizeof(dev->sense) );
    dev->sense[0] = sns0;
    dev->sense[1] = sns1;
    dev->numsense = DSK3540_SENSE_LEN;
}

/*-------------------------------------------------------------------*/
/* Helper: Extract VOLSER from Track 0 Sector 7 (VOL1 label)         */
/*-------------------------------------------------------------------*/
static void dsk3540_extract_volser( DSK3540_CTX *ctx )
{
    const BYTE *sec7 = ctx->data + (6 * DSK3540_SECSIZE);
    int         i;

    /* Check EBCDIC "VOL1" (0xE5 0xD6 0xD3 0xF1) */
    if (sec7[0] == 0xE5 && sec7[1] == 0xD6 &&
        sec7[2] == 0xD3 && sec7[3] == 0xF1)
    {
        for (i = 0; i < 6; i++)
        {
            char c = (char)guest_to_host( sec7[4 + i] );
            ctx->volser[i] = (c >= 0x20 && c < 0x7F) ? c : ' ';
        }
        ctx->volser[6] = '\0';
        /* Trim trailing spaces */
        for (i = 5; i >= 0 && ctx->volser[i] == ' '; i--)
            ctx->volser[i] = '\0';
    }
    else
    {
        STRLCPY( ctx->volser, "(unlbl)" );
    }
}

/*-------------------------------------------------------------------*/
/* Helper: Initialize a blank IBM Diskette 1 (Basic Data Exchange)   */
/*         Track 0 Sector 5 = ERMAP, Sector 7 = VOL1,                */
/*         Sectors 8..26 = DDR1 (normal DAM; logical 'D' deleted)    */
/*-------------------------------------------------------------------*/
static void dsk3540_format_blank_diskette( DSK3540_CTX *ctx,
                                           const char *volser )
{
    BYTE *sec5 = ctx->data + (4 * DSK3540_SECSIZE);
    BYTE *sec7 = ctx->data + (6 * DSK3540_SECSIZE);
    int   i;
    char  vbuf[7];

    /* Fill entire diskette with EBCDIC blanks (0x40) and clear DDAM */
    memset( ctx->data, 0x40, DSK3540_RAW_SIZE );
    memset( ctx->ddam, 0x00, DSK3540_TOTAL_SECTORS );

    /* Prepare uppercase 6-char VOLSER padded with spaces */
    memset( vbuf, ' ', 6 );
    vbuf[6] = '\0';
    if (volser)
    {
        for (i = 0; i < 6 && volser[i]; i++)
            vbuf[i] = (char)toupper( (unsigned char)volser[i] );
    }

    /* Track 0 Sector 5: ERMAP */
    sec5[0] = host_to_guest( 'E' );
    sec5[1] = host_to_guest( 'R' );
    sec5[2] = host_to_guest( 'M' );
    sec5[3] = host_to_guest( 'A' );
    sec5[4] = host_to_guest( 'P' );

    /* Track 0 Sector 7: VOL1 label (GA21-9182) */
    sec7[0] = host_to_guest( 'V' );
    sec7[1] = host_to_guest( 'O' );
    sec7[2] = host_to_guest( 'L' );
    sec7[3] = host_to_guest( '1' );
    for (i = 0; i < 6; i++)
        sec7[4 + i] = host_to_guest( (BYTE)vbuf[i] );
    sec7[79] = host_to_guest( 'W' );    /* Basic Data Exchange label */

    /* Sectors 8..26: deleted data set labels (DDR1, normal DAM —     */
    /* real IBM Diskette 1 Track 0 DDR1 labels do NOT set hardware    */
    /* DDAM; IEBDISKT reads them with CCW 06 expecting stat 0C00 and  */
    /* checks byte 0 == 'D' to recognize deleted directory entries)   */
    for (i = 8; i <= DSK3540_SECTORS; i++)
    {
        BYTE *s = ctx->data + ((i - 1) * DSK3540_SECSIZE);
        s[0] = host_to_guest( 'D' );
        s[1] = host_to_guest( 'D' );
        s[2] = host_to_guest( 'R' );
        s[3] = host_to_guest( '1' );
    }

    ctx->dirty = 1;
    dsk3540_extract_volser( ctx );
}

/*-------------------------------------------------------------------*/
/* Helper: Flush dirty diskette image (H3540DSK or RAW)              */
/*-------------------------------------------------------------------*/
static int dsk3540_flush_diskette( DSK3540_CTX *ctx )
{
    FILE       *fp;
    const char *path;

    if (!ctx->loaded || ctx->readonly || !ctx->dirty)
        return 0;

    if (ctx->hopper_idx < 0 || ctx->hopper_idx >= ctx->hopper_count)
        return 0;

    path = ctx->hopper[ctx->hopper_idx];
    if (!path || !*path)
        return 0;

    fp = fopen( path, "wb" );
    if (!fp)
    {
        logmsg( "HHC3540E %4.4X: Unable to write diskette '%s': %s\n",
                ctx->dev->devnum, path, strerror( errno ) );
        return -1;
    }

    if (ctx->img_fmt == DSK3540_FMT_D3540)
    {
        BYTE hdr[DSK3540_HDR_SIZE];
        BYTE meta[DSK3540_META_SIZE];
        U16  hdr_flags = ctx->readonly ? DSK3540_HDRFLG_RO : 0;

        memset( hdr,  0, sizeof(hdr) );
        memset( meta, 0, sizeof(meta) );

        memcpy( hdr, DSK3540_MAGIC, DSK3540_MAGIC_LEN );
        hdr[8]  = (BYTE)((DSK3540_FMT_VERSION >> 8) & 0xFF);
        hdr[9]  = (BYTE)( DSK3540_FMT_VERSION       & 0xFF);
        hdr[10] = (BYTE)((hdr_flags >> 8) & 0xFF);
        hdr[11] = (BYTE)( hdr_flags       & 0xFF);
        hdr[12] = (BYTE)DSK3540_TRACKS;
        hdr[13] = (BYTE)DSK3540_SECTORS;
        hdr[14] = (BYTE)((DSK3540_SECSIZE >> 8) & 0xFF);
        hdr[15] = (BYTE)( DSK3540_SECSIZE       & 0xFF);
        memcpy( hdr + 16, ctx->volser,
                (strlen( ctx->volser ) < 8) ? strlen( ctx->volser ) : 8 );

        memcpy( meta, ctx->ddam, DSK3540_TOTAL_SECTORS );

        if (fwrite( hdr,  1, sizeof(hdr),      fp ) != sizeof(hdr)  ||
            fwrite( meta, 1, sizeof(meta),     fp ) != sizeof(meta) ||
            fwrite( ctx->data, 1, DSK3540_RAW_SIZE, fp ) != DSK3540_RAW_SIZE)
        {
            logmsg( "HHC3540E %4.4X: Short write on d3540 image '%s'\n",
                    ctx->dev->devnum, path );
            fclose( fp );
            return -1;
        }
    }
    else
    {
        if (fwrite( ctx->data, 1, DSK3540_RAW_SIZE, fp ) != DSK3540_RAW_SIZE)
        {
            logmsg( "HHC3540E %4.4X: Short write on raw image '%s'\n",
                    ctx->dev->devnum, path );
            fclose( fp );
            return -1;
        }
    }

    fclose( fp );
    ctx->dirty = 0;
    return 0;
}

/*-------------------------------------------------------------------*/
/* Helper: Load diskette image at hopper[idx] into drive             */
/*         Auto-detects single-file H3540DSK vs. plain 256 KB RAW    */
/*-------------------------------------------------------------------*/
static int dsk3540_load_diskette( DSK3540_CTX *ctx, int idx,
                                  const char *init_volser )
{
    FILE       *fp;
    const char *path;
    BYTE        probe[DSK3540_HDR_SIZE];
    size_t      nread;

    if (idx < 0 || idx >= ctx->hopper_count)
    {
        ctx->loaded = 0;
        STRLCPY( ctx->volser, "(empty)" );
        return -1;
    }

    path = ctx->hopper[idx];
    ctx->hopper_idx     = idx;
    ctx->cur_track      = 0;
    ctx->cur_sector     = 1;
    ctx->search_matched = 0;
    ctx->dirty          = 0;
    ctx->img_fmt        = ctx->force_raw ? DSK3540_FMT_RAW
                                         : DSK3540_FMT_D3540;
    memset( ctx->data, 0x40, DSK3540_RAW_SIZE );
    memset( ctx->ddam, 0x00, DSK3540_TOTAL_SECTORS );

    fp = fopen( path, "rb" );
    if (!fp)
    {
        if (init_volser && *init_volser && !ctx->readonly)
        {
            dsk3540_format_blank_diskette( ctx, init_volser );
            ctx->loaded = 1;
            if (dsk3540_flush_diskette( ctx ) < 0)
                return -1;
            logmsg( "HHC3540I %4.4X: Created blank %s diskette '%s' (VOLSER=%s)\n",
                    ctx->dev->devnum,
                    (ctx->img_fmt == DSK3540_FMT_D3540) ? "d3540" : "raw",
                    path, ctx->volser );
            return 0;
        }
        logmsg( "HHC3540E %4.4X: Cannot open diskette '%s': %s\n",
                ctx->dev->devnum, path, strerror( errno ) );
        ctx->loaded = 0;
        return -1;
    }

    /* Probe header to auto-detect H3540DSK vs. plain raw image */
    nread = fread( probe, 1, sizeof(probe), fp );
    if (nread == sizeof(probe) &&
        memcmp( probe, DSK3540_MAGIC, DSK3540_MAGIC_LEN ) == 0)
    {
        U16  ver       = (U16)((probe[8] << 8) | probe[9]);
        U16  hdr_flags = (U16)((probe[10] << 8) | probe[11]);
        BYTE trks      = probe[12];
        BYTE secs      = probe[13];
        U16  secsize   = (U16)((probe[14] << 8) | probe[15]);
        BYTE meta[DSK3540_META_SIZE];

        if (ver != DSK3540_FMT_VERSION ||
            trks != DSK3540_TRACKS ||
            secs != DSK3540_SECTORS ||
            secsize != DSK3540_SECSIZE)
        {
            logmsg( "HHC3540E %4.4X: Unsupported d3540 header in '%s' "
                    "(v=%u %ux%ux%u)\n",
                    ctx->dev->devnum, path, (unsigned)ver,
                    (unsigned)trks, (unsigned)secs, (unsigned)secsize );
            fclose( fp );
            ctx->loaded = 0;
            return -1;
        }

        ctx->img_fmt = DSK3540_FMT_D3540;
        if (hdr_flags & DSK3540_HDRFLG_RO)
            ctx->readonly = 1;

        if (fread( meta, 1, sizeof(meta), fp ) != sizeof(meta))
        {
            logmsg( "HHC3540W %4.4X: Truncated metadata in '%s'\n",
                    ctx->dev->devnum, path );
        }
        else
        {
            memcpy( ctx->ddam, meta, DSK3540_TOTAL_SECTORS );
        }

        nread = fread( ctx->data, 1, DSK3540_RAW_SIZE, fp );
        fclose( fp );
        if (nread < DSK3540_RAW_SIZE)
        {
            logmsg( "HHC3540W %4.4X: Truncated data in '%s' (%u/%u bytes)\n",
                    ctx->dev->devnum, path, (unsigned)nread,
                    (unsigned)DSK3540_RAW_SIZE );
        }
    }
    else
    {
        /* Plain raw 256,256-byte image */
        ctx->img_fmt = DSK3540_FMT_RAW;
        if (nread > 0)
            memcpy( ctx->data, probe, nread );
        if (nread < DSK3540_RAW_SIZE)
            nread += fread( ctx->data + nread, 1,
                            DSK3540_RAW_SIZE - nread, fp );
        fclose( fp );

        if (nread < DSK3540_RAW_SIZE)
        {
            logmsg( "HHC3540W %4.4X: Raw diskette '%s' is %u bytes (expected %u); padded\n",
                    ctx->dev->devnum, path, (unsigned)nread,
                    (unsigned)DSK3540_RAW_SIZE );
        }
    }

    ctx->loaded = 1;
    dsk3540_extract_volser( ctx );
    STRLCPY( ctx->dev->filename, path );

    if (ctx->debug)
    {
        logmsg( "HHC3540I %4.4X: Loaded '%s' (%s VOLSER=%s %s) [%d/%d]\n",
                ctx->dev->devnum, path,
                (ctx->img_fmt == DSK3540_FMT_D3540) ? "d3540" : "raw",
                ctx->volser, ctx->readonly ? "RO" : "RW",
                idx + 1, ctx->hopper_count );
    }

    return 0;
}

/*-------------------------------------------------------------------*/
/* Helper: Log CCW details when 'debug' is enabled or opcode unknown */
/*-------------------------------------------------------------------*/
static void dsk3540_log_ccw( DSK3540_CTX *ctx, BYTE code, BYTE flags,
                             BYTE chained, U32 count, BYTE prevcode,
                             const BYTE *iobuf, const char *tag )
{
    char hexbuf[64];
    int  pos = 0;
    U32  i;
    U32  dump_len = (count < 16) ? count : 16;

    hexbuf[0] = '\0';
    if (iobuf && dump_len > 0)
    {
        for (i = 0; i < dump_len && pos < (int)sizeof(hexbuf) - 4; i++)
            pos += snprintf( hexbuf + pos, sizeof(hexbuf) - pos,
                             "%02X ", iobuf[i] );
    }

    logmsg( "HHC3540I %4.4X: %sCCW=%02X flg=%02X chn=%02X cnt=%u "
            "prev=%02X trk=%02d sec=%02d data=[%s]\n",
            ctx->dev->devnum, tag ? tag : "",
            code, flags, chained, (unsigned)count, prevcode,
            ctx->cur_track, ctx->cur_sector, hexbuf );
}

/*-------------------------------------------------------------------*/
/* Helper: Load diskette paths from a hopper manifest file           */
/*         Blank lines and '#' / '*' comment lines are ignored.      */
/*         Optional surrounding double quotes are stripped.          */
/*-------------------------------------------------------------------*/
static int dsk3540_load_hopper_manifest( DSK3540_CTX *ctx,
                                         const char *manifest_path )
{
    char  clean[PATH_MAX + 1];
    char  mpath[PATH_MAX + 1];
    char  line[PATH_MAX + 64];
    FILE *fp;
    int   added = 0;
    size_t mlen;

    /* Strip any stray leading/trailing double quotes (e.g. hopper="file") */
    while (*manifest_path == '"')
        manifest_path++;
    STRLCPY( clean, manifest_path );
    mlen = strlen( clean );
    while (mlen > 0 && clean[mlen - 1] == '"')
        clean[--mlen] = '\0';

    hostpath( mpath, clean, sizeof(mpath) );
    fp = fopen( mpath, "r" );
    if (!fp)
    {
        logmsg( "HHC3540E %4.4X: Cannot open hopper manifest '%s': %s\n",
                ctx->dev->devnum, mpath, strerror( errno ) );
        return -1;
    }

    while (fgets( line, sizeof(line), fp ))
    {
        char   *p = line;
        size_t  len;
        char    hpath[PATH_MAX + 1];

        /* Trim leading whitespace */
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
            p++;

        /* Trim trailing whitespace */
        len = strlen( p );
        while (len > 0 && (p[len - 1] == ' '  || p[len - 1] == '\t' ||
                           p[len - 1] == '\r' || p[len - 1] == '\n'))
            p[--len] = '\0';

        /* Skip empty lines and comments (# or *) */
        if (len == 0 || p[0] == '#' || p[0] == '*')
            continue;

        /* Strip optional surrounding double quotes */
        if (len >= 2 && p[0] == '"' && p[len - 1] == '"')
        {
            p[len - 1] = '\0';
            p++;
            len -= 2;
            if (len == 0)
                continue;
        }

        if (ctx->hopper_count < DSK3540_MAX_HOPPER)
        {
            hostpath( hpath, p, sizeof(hpath) );
            STRLCPY( ctx->hopper[ctx->hopper_count], hpath );
            ctx->hopper_count++;
            added++;
        }
        else
        {
            logmsg( "HHC3540W %4.4X: Hopper full (%d max), ignoring '%s'\n",
                    ctx->dev->devnum, DSK3540_MAX_HOPPER, p );
        }
    }

    fclose( fp );

    if (added == 0)
    {
        logmsg( "HHC3540W %4.4X: Hopper manifest '%s' contained no diskette entries\n",
                ctx->dev->devnum, mpath );
    }

    return 0;
}

/*-------------------------------------------------------------------*/
/* Device Initialization Handler                                     */
/*-------------------------------------------------------------------*/
static int dsk3540_init_handler( DEVBLK *dev, int argc, char *argv[] )
{
    DSK3540_CTX *ctx;
    char         init_volser[16];
    int          i;
    int          rc;
    union { int num; char text[MAX_PARSER_STRLEN + 1]; } res;

    ctx = (DSK3540_CTX *)calloc( 1, sizeof(DSK3540_CTX) );
    if (!ctx)
    {
        logmsg( "HHC3540E %4.4X: Out of memory allocating context\n",
                dev->devnum );
        return -1;
    }

    ctx->dev        = dev;
    ctx->cur_track  = 0;
    ctx->cur_sector = 1;
    init_volser[0]  = '\0';

    /* Parse arguments: keywords (ro, rw, raw, debug, init=VOLSER,   */
    /* hopper=MANIFEST) and up to 20 diskette image paths.           */
    for (i = 0; i < argc; i++)
    {
        rc = parser( dsk3540_ptab, argv[i], &res );
        if (rc == DSK3540_KW_RO)
            ctx->readonly = 1;
        else if (rc == DSK3540_KW_RW)
            ctx->readonly = 0;
        else if (rc == DSK3540_KW_RAW)
            ctx->force_raw = 1;
        else if (rc == DSK3540_KW_DEBUG)
            ctx->debug = 1;
        else if (rc == DSK3540_KW_INIT && res.text[0])
            STRLCPY( init_volser, res.text );
        else if (rc == DSK3540_KW_HOPPER && res.text[0])
        {
            if (dsk3540_load_hopper_manifest( ctx, res.text ) < 0)
            {
                free( ctx );
                dev->dev_data = NULL;
                dev->fd       = -1;
                return -1;
            }
        }
        else if (ctx->hopper_count < DSK3540_MAX_HOPPER)
        {
            char hpath[PATH_MAX + 1];
            hostpath( hpath, argv[i], sizeof(hpath) );
            STRLCPY( ctx->hopper[ctx->hopper_count], hpath );
            ctx->hopper_count++;
        }
        else
        {
            logmsg( "HHC3540W %4.4X: Hopper full (%d max), ignoring '%s'\n",
                    dev->devnum, DSK3540_MAX_HOPPER, argv[i] );
        }
    }

    /* Populate DEVBLK fields */
    dev->devtype  = 0x3540;
    dev->dev_data = ctx;
    dev->fd       = 0;                  /* Ensure config.c calls close */
    dev->bufsize  = DSK3540_BUFF_SIZE;
    dev->numsense = DSK3540_SENSE_LEN;
    dev->sns      = dsk3540_format_sense;
    dev->numdevid = 0;                  /* Original S/370 3540: no Sense ID */

    if (ctx->hopper_count > 0)
    {
        if (dsk3540_load_diskette( ctx, 0, init_volser ) < 0)
        {
            free( ctx );
            dev->dev_data = NULL;
            dev->fd       = -1;
            return -1;
        }
    }
    else
    {
        ctx->loaded = 0;
        STRLCPY( ctx->volser, "(empty)" );
        STRLCPY( dev->filename, "*empty*" );
    }

    return 0;
}

/*-------------------------------------------------------------------*/
/* Query Device Definition                                           */
/*-------------------------------------------------------------------*/
static void dsk3540_query_device( DEVBLK *dev, char **devclass,
                                  int buflen, char *buffer )
{
    char         filename[PATH_MAX + 1];
    DSK3540_CTX *ctx;

    BEGIN_DEVICE_CLASS_QUERY( "DSK", dev, devclass, buflen, buffer );

    ctx = (DSK3540_CTX *)dev->dev_data;
    if (!ctx)
    {
        snprintf( buffer, buflen, "%s", filename );
        return;
    }

    snprintf( buffer, buflen,
              "%s [3540 %s vol=%s trk=%02d sec=%02d %s hopper=%d/%d%s]",
              filename,
              (ctx->img_fmt == DSK3540_FMT_D3540) ? "d3540" : "raw",
              ctx->volser,
              ctx->cur_track,
              ctx->cur_sector,
              ctx->readonly ? "RO" : "RW",
              ctx->loaded ? (ctx->hopper_idx + 1) : 0,
              ctx->hopper_count,
              ctx->debug ? " debug" : "" );
}

/*-------------------------------------------------------------------*/
/* Close Device                                                      */
/*-------------------------------------------------------------------*/
static int dsk3540_close_device( DEVBLK *dev )
{
    DSK3540_CTX *ctx = (DSK3540_CTX *)dev->dev_data;

    if (ctx)
    {
        dsk3540_flush_diskette( ctx );
        free( ctx );
        dev->dev_data = NULL;
    }

    dev->fd = -1;
    return 0;
}

/*-------------------------------------------------------------------*/
/* Execute a Channel Command Word (CCW)                              */
/*-------------------------------------------------------------------*/
static void dsk3540_execute_ccw( DEVBLK *dev, BYTE code, BYTE flags,
                                 BYTE chained, U32 count, BYTE prevcode,
                                 int ccwseq, BYTE *iobuf, BYTE *more,
                                 BYTE *unitstat, U32 *residual )
{
    DSK3540_CTX *ctx = (DSK3540_CTX *)dev->dev_data;
    U32          num;
    int          sidx;

    UNREFERENCED( ccwseq );

    *more     = 0;
    *unitstat = 0;

    if (!ctx)
    {
        *unitstat     = CSW_UC;
        dev->sense[0] = DSK3540_SNS0_EQUIPCK;
        return;
    }

    if (ctx->debug)
        dsk3540_log_ccw( ctx, code, flags, chained, count, prevcode,
                         iobuf, "" );

    /* Sense (0x04) and NOP (0x03) are allowed even if drive is empty */
    if (code == CCW3540_SENSE)
    {
        num = (count < dev->numsense) ? count : dev->numsense;
        if (count < dev->numsense)
            *more = 1;
        memcpy( iobuf, dev->sense, num );
        *residual = count - num;
        memset( dev->sense, 0, DSK3540_SENSE_LEN );
        *unitstat = CSW_CE | CSW_DE;
        return;
    }

    if (code == CCW3540_NOP)
    {
        *residual = count;
        *unitstat = CSW_CE | CSW_DE;
        return;
    }

    /* Require a loaded diskette (and device not stopped) for all    */
    /* media/positioning commands                                    */
    if (dev->stopdev || !ctx->loaded)
    {
        dsk3540_set_sense( ctx, DSK3540_SNS0_INTREQ,
                           ctx->loaded ? 0x00 : DSK3540_SNS1_HOPPER_EMP );
        *unitstat = CSW_UC;
        return;
    }

    switch (code)
    {
        /*-----------------------------------------------------------*/
        /* Seek Track / Sector (0x07)                                */
        /*-----------------------------------------------------------*/
        case CCW3540_SEEK:
        {
            int trk = -1;
            int sec = 1;    /* Default to sector 1 when seek omits/zeros sector */

            if (count >= 6)
            {
                /* Standard 6-byte BBCCHH: CC in bytes 2..3 */
                trk = (iobuf[2] << 8) | iobuf[3];
                if (iobuf[5] >= 1 && iobuf[5] <= DSK3540_SECTORS)
                    sec = iobuf[5];
            }
            else if (count >= 4)
            {
                /* 4-byte 00 CC 00 SS */
                trk = iobuf[1];
                if (iobuf[3] >= 1 && iobuf[3] <= DSK3540_SECTORS)
                    sec = iobuf[3];
            }
            else if (count >= 2)
            {
                trk = iobuf[0];
                if (iobuf[1] >= 1 && iobuf[1] <= DSK3540_SECTORS)
                    sec = iobuf[1];
            }

            if (trk < 0 || trk >= DSK3540_TRACKS)
            {
                dsk3540_set_sense( ctx, DSK3540_SNS0_SEEKCK, 0x00 );
                *unitstat = CSW_CE | CSW_DE | CSW_UC;
                break;
            }

            ctx->cur_track      = trk;
            ctx->cur_sector     = sec;
            ctx->search_matched = 0;
            *residual           = 0;
            *unitstat           = CSW_CE | CSW_DE;
            break;
        }

        /*-----------------------------------------------------------*/
        /* Search ID Equal (0x31)                                    */
        /*-----------------------------------------------------------*/
        case CCW3540_SEARCH_ID_EQ:
        {
            int target_trk = -1;
            int target_sec = -1;

            if (count >= 5)
            {
                /* 5-byte CCHHR */
                target_trk = (iobuf[0] << 8) | iobuf[1];
                target_sec = iobuf[4];
            }
            else if (count >= 4)
            {
                /* 4-byte CC HH R N or 00 CC 00 SS */
                target_trk = (iobuf[0] == 0 && iobuf[2] == 0)
                             ? iobuf[1] : iobuf[0];
                target_sec = (iobuf[0] == 0 && iobuf[2] == 0)
                             ? iobuf[3] : iobuf[2];
            }

            if (target_trk < 0 || target_trk >= DSK3540_TRACKS ||
                target_sec < 1 || target_sec > DSK3540_SECTORS)
            {
                dsk3540_set_sense( ctx, DSK3540_SNS0_DATACK,
                                   DSK3540_SNS1_NO_REC );
                *unitstat = CSW_CE | CSW_DE | CSW_UC;
                break;
            }

            ctx->cur_track      = target_trk;
            ctx->cur_sector     = target_sec;
            ctx->search_matched = 1;
            *residual           = 0;
            *unitstat           = CSW_CE | CSW_DE | CSW_SM;
            break;
        }

        /*-----------------------------------------------------------*/
        /* Read Data (0x06), Read Data & Deleted (0x0E), Read (0x02) */
        /*-----------------------------------------------------------*/
        case CCW3540_READ_DATA:
        case CCW3540_READ_DATA_DEL:
        case CCW3540_READ_SEQ:
            sidx = dsk3540_sec_index( ctx->cur_track, ctx->cur_sector );
            if (sidx < 0)
            {
                dsk3540_set_sense( ctx, DSK3540_SNS0_DATACK,
                                   DSK3540_SNS1_NO_REC );
                *unitstat = CSW_CE | CSW_DE | CSW_UC;
                break;
            }

            /* Simulated bad-CRC / Data Check flag */
            if (ctx->ddam[sidx] & DSK3540_SECFLG_BADCRC)
            {
                dsk3540_set_sense( ctx, DSK3540_SNS0_DATACK, 0x00 );
                *unitstat = CSW_CE | CSW_DE | CSW_UC;
                break;
            }

            num = (count < DSK3540_SECSIZE) ? count : DSK3540_SECSIZE;
            memcpy( iobuf, ctx->data + (sidx * DSK3540_SECSIZE), num );
            *residual = count - num;
            *unitstat = CSW_CE | CSW_DE;

            /* Deleted-Data Address Mark handling:                     */
            /* Real IBM 3540 hardware (GA21-9182, MVS IGE0002C &       */
            /* IEBDISKT) never raises Unit Exception (0x01) on Read    */
            /* Data (0x06); it transfers the 128-byte record and       */
            /* signals Unit Check (0E00) with SNS0=08 (Data Check)     */
            /* and SNS1=08 (Special Record / Deleted Data Transferred) */
            if ((ctx->ddam[sidx] & DSK3540_SECFLG_DDAM) &&
                code != CCW3540_READ_DATA_DEL)
            {
                dsk3540_set_sense( ctx, DSK3540_SNS0_DATACK,
                                   DSK3540_SNS1_SPECREC );
                *unitstat |= CSW_UC;
            }

            dsk3540_advance_sector( ctx );
            break;

        /*-----------------------------------------------------------*/
        /* Read ID (0x12 / 0x92)                                     */
        /*-----------------------------------------------------------*/
        case CCW3540_READ_ID:
        case CCW3540_READ_ID_ALT:
        {
            BYTE idbuf[5];
            idbuf[0] = (BYTE)((ctx->cur_track >> 8) & 0xFF);
            idbuf[1] = (BYTE)(ctx->cur_track & 0xFF);
            idbuf[2] = 0x00;
            idbuf[3] = 0x00;
            idbuf[4] = (BYTE)(ctx->cur_sector & 0xFF);

            num = (count < sizeof(idbuf)) ? count : (U32)sizeof(idbuf);
            memcpy( iobuf, idbuf, num );
            *residual = count - num;
            *unitstat = CSW_CE | CSW_DE;
            break;
        }

        /*-----------------------------------------------------------*/
        /* Write Data / Write Deleted Data / Verify Variants         */
        /*-----------------------------------------------------------*/
        case CCW3540_WRITE_DATA:
        case CCW3540_WRITE_SEQ:
        case CCW3540_WRITE_DATA_VER:
        case CCW3540_WRITE_CNTL:
        case CCW3540_WRITE_DELETED:
        case CCW3540_WRITE_DEL_VER:
            if (ctx->readonly)
            {
                dsk3540_set_sense( ctx, DSK3540_SNS0_CMDREJ,
                                   DSK3540_SNS1_WRTPROT );
                *unitstat = CSW_CE | CSW_DE | CSW_UC;
                break;
            }

            sidx = dsk3540_sec_index( ctx->cur_track, ctx->cur_sector );
            if (sidx < 0)
            {
                dsk3540_set_sense( ctx, DSK3540_SNS0_SEEKCK,
                                   DSK3540_SNS1_NO_REC );
                *unitstat = CSW_CE | CSW_DE | CSW_UC;
                break;
            }

            num = (count < DSK3540_SECSIZE) ? count : DSK3540_SECSIZE;
            memset( ctx->data + (sidx * DSK3540_SECSIZE), 0x40,
                    DSK3540_SECSIZE );
            memcpy( ctx->data + (sidx * DSK3540_SECSIZE), iobuf, num );

            if (code == CCW3540_WRITE_DELETED ||
                code == CCW3540_WRITE_DEL_VER)
            {
                ctx->ddam[sidx] = (BYTE)((ctx->ddam[sidx] & ~DSK3540_SECFLG_BADCRC)
                                         | DSK3540_SECFLG_DDAM);
            }
            else
            {
                ctx->ddam[sidx] &= (BYTE)~(DSK3540_SECFLG_DDAM | DSK3540_SECFLG_BADCRC);
            }

            ctx->dirty = 1;
            if (ctx->cur_track == 0 && ctx->cur_sector == 7)
                dsk3540_extract_volser( ctx );

            dsk3540_flush_diskette( ctx );
            dsk3540_advance_sector( ctx );

            *residual = count - num;
            *unitstat = CSW_CE | CSW_DE;
            break;

        /*-----------------------------------------------------------*/
        /* Define Operation (0x2F)                                   */
        /*-----------------------------------------------------------*/
        case CCW3540_DEFINE_OP:
            *residual = 0;
            *unitstat = CSW_CE | CSW_DE;
            break;

        /*-----------------------------------------------------------*/
        /* Feed / Select Stacker (Autoloader Advance)                */
        /*-----------------------------------------------------------*/
        case CCW3540_FEED_0:
        case CCW3540_FEED_1:
        case CCW3540_FEED_2:
        case CCW3540_FEED_3:
        case CCW3540_FEED_4:
            dsk3540_flush_diskette( ctx );
            ctx->stacked_count++;

            if (ctx->hopper_idx + 1 < ctx->hopper_count)
            {
                if (dsk3540_load_diskette( ctx, ctx->hopper_idx + 1,
                                           NULL ) < 0)
                {
                    dsk3540_set_sense( ctx, DSK3540_SNS0_INTREQ,
                                       DSK3540_SNS1_HOPPER_EMP );
                    *unitstat = CSW_CE | CSW_DE | CSW_UC;
                    break;
                }
                *residual = count;
                *unitstat = CSW_CE | CSW_DE;
            }
            else
            {
                ctx->loaded = 0;
                STRLCPY( ctx->volser, "(empty)" );
                dsk3540_set_sense( ctx, DSK3540_SNS0_INTREQ,
                                   DSK3540_SNS1_HOPPER_EMP );
                *residual = count;
                *unitstat = CSW_CE | CSW_DE | CSW_UX;
            }
            break;

        /*-----------------------------------------------------------*/
        /* Unrecognized CCW — Always Log for Phase 1 Verification    */
        /*-----------------------------------------------------------*/
        default:
            dsk3540_log_ccw( ctx, code, flags, chained, count, prevcode,
                             iobuf, "UNHANDLED " );
            dsk3540_set_sense( ctx, DSK3540_SNS0_CMDREJ, 0x00 );
            *unitstat = CSW_UC;
            break;
    }
}

/*-------------------------------------------------------------------*/
/* Device Handler Function Table                                     */
/*-------------------------------------------------------------------*/
static DEVHND dsk3540_device_hndinfo =
{
    &dsk3540_init_handler,              /* Device Initialization     */
    &dsk3540_execute_ccw,               /* Device CCW execute        */
    &dsk3540_close_device,              /* Device Close              */
    &dsk3540_query_device,              /* Device Query              */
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
    dsk3540_immed_commands,             /* Immediate CCW Codes       */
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
#define hdl_ddev hdt3540_LTX_hdl_ddev
#define hdl_depc hdt3540_LTX_hdl_depc
#define hdl_reso hdt3540_LTX_hdl_reso
#define hdl_init hdt3540_LTX_hdl_init
#define hdl_fini hdt3540_LTX_hdl_fini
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
    HDL_DEVICE( 3540, dsk3540_device_hndinfo );
}
END_DEVICE_SECTION
