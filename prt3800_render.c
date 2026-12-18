/* PRT3800_RENDER.C (C) Copyright SDL-Hyperion Contributors, 2026    */
/*                  IBM 3800 Model 1 Pel Rasterizer & PDF Writer     */
/*                                                                   */
/*   Released under "The Q Public License Version 1"                 */
/*   (http://www.hercules-390.org/herclic.html) as modifications to  */
/*   Hercules.                                                       */

/*-------------------------------------------------------------------*/
/* Renders IBM 3800-1 180x144 pel monochrome pages onto a reusable   */
/* 1-bit canvas and streams compressed pages incrementally into      */
/* standard PDF 1.4 files (using zlib /FlateDecode when available,   */
/* or built-in PackBits /RunLengthDecode fallback).                  */
/*-------------------------------------------------------------------*/

#include "hstdinc.h"
#include "hercules.h"
#include "prt3800.h"

#if defined(HAVE_ZLIB) || defined(HAVE_LIBZ)
#include <zlib.h>
#define PRT3800_USE_ZLIB 1
#endif

/*-------------------------------------------------------------------*/
/* Allocate reusable 1-bit monochrome page canvas                    */
/*-------------------------------------------------------------------*/
int prt3800_canvas_init( PRT3800_CTX *ctx )
{
    ctx->width_pels  = (ctx->width_mil  * PRT3800_H_DPI + 500) / 1000;
    ctx->height_pels = (ctx->height_mil * PRT3800_V_DPI + 500) / 1000;
    ctx->row_stride  = (ctx->width_pels + 7) / 8;
    ctx->canvas_size = (size_t)ctx->row_stride * (size_t)ctx->height_pels;

    ctx->canvas = (BYTE *)calloc( 1, ctx->canvas_size );
    if (!ctx->canvas)
        return -1;

    ctx->page_dirty = 0;
    return 0;
}

/*-------------------------------------------------------------------*/
/* Free reusable page canvas                                         */
/*-------------------------------------------------------------------*/
void prt3800_canvas_free( PRT3800_CTX *ctx )
{
    if (ctx->canvas)
    {
        free( ctx->canvas );
        ctx->canvas = NULL;
        ctx->canvas_size = 0;
    }
}

/*-------------------------------------------------------------------*/
/* Clear page canvas to white (all 0 bits)                           */
/*-------------------------------------------------------------------*/
void prt3800_canvas_clear( PRT3800_CTX *ctx )
{
    if (ctx->canvas && ctx->canvas_size > 0)
        memset( ctx->canvas, 0, ctx->canvas_size );
    ctx->page_dirty = 0;
}

/*-------------------------------------------------------------------*/
/* Blit a pre-packed 18x24 pel glyph at (x_pel, y_pel)               */
/*-------------------------------------------------------------------*/
static void blit_glyph( PRT3800_CTX *ctx, int x_pel, int y_pel,
                        const U32 rows[PRT3800_CHAR_HEIGHT],
                        int cell_w )
{
    int r;

    if (x_pel >= ctx->width_pels || y_pel >= ctx->height_pels)
        return;

    for (r = 0; r < PRT3800_CHAR_HEIGHT; r++)
    {
        int py = y_pel + r;
        U32 mask;
        int byte_idx, bit_off;
        U32 shifted;
        BYTE *dst;

        if (py < 0 || py >= ctx->height_pels)
            continue;

        mask = rows[r];
        if (!mask)
            continue;

        /* Trim mask to cell width (18, 15, or 12 pels for 10/12/15 cpi) */
        if (cell_w < PRT3800_CHAR_WIDTH)
            mask &= (~0U << (PRT3800_CHAR_WIDTH - cell_w)) & 0x3FFFFU;

        /* Portable floor-division for negative x_pel offsets */
        byte_idx = (x_pel >= 0) ? (x_pel / 8) : ((x_pel - 7) / 8);
        bit_off  = x_pel - (byte_idx * 8);
        dst      = ctx->canvas + ((size_t)py * (size_t)ctx->row_stride);

        /* Place 18-bit mask starting at bit_off into up to 4 bytes   */
        /* Left-align 18 bits into top of 32-bit word (bits 31..14)   */
        shifted = (mask << 14) >> bit_off;

        if (byte_idx >= 0 && byte_idx < ctx->row_stride)
            dst[byte_idx]     |= (BYTE)((shifted >> 24) & 0xFF);
        if (byte_idx + 1 >= 0 && byte_idx + 1 < ctx->row_stride)
            dst[byte_idx + 1] |= (BYTE)((shifted >> 16) & 0xFF);
        if (byte_idx + 2 >= 0 && byte_idx + 2 < ctx->row_stride)
            dst[byte_idx + 2] |= (BYTE)((shifted >>  8) & 0xFF);
        if (byte_idx + 3 >= 0 && byte_idx + 3 < ctx->row_stride)
            dst[byte_idx + 3] |= (BYTE)( shifted        & 0xFF);
    }
}

/*-------------------------------------------------------------------*/
/* Render one print line onto the current page canvas                */
/*-------------------------------------------------------------------*/
void prt3800_render_line( PRT3800_CTX *ctx, const BYTE *data, U32 len,
                          int *data_check )
{
    U32  pos = 0;
    BYTE tbl = ctx->active_xlate & 0x03;
    int  x_pel = PRT3800_MARGIN_LEFT_PELS + ctx->x_offset_pels;
    int  y_pel = ctx->fcb.cur_y_pel + ctx->y_offset_pels;

    if (data_check)
        *data_check = 0;

    if (!ctx->canvas || !data || len == 0)
        return;

    /* Handle optional Table Reference Character (OPTCD=J) */
    if (ctx->trc_enabled && len > 0)
    {
        BYTE trc = data[0];
        if (trc <= 0x03)
            tbl = trc;
        else if (trc >= 0xF0 && trc <= 0xF3) /* EBCDIC '0'..'3' */
            tbl = (BYTE)(trc - 0xF0);
        pos = 1;
    }

    for (; pos < len; pos++)
    {
        BYTE ch = data[pos];
        U32  fallback_rows[PRT3800_CHAR_HEIGHT];
        const U32 *glyph_rows = NULL;
        int  pitch = 10;
        int  cell_w;

        if (ctx->xlate_loaded[tbl])
        {
            BYTE entry = ctx->xlate[tbl][ch];
            if (entry == 0xFF)
            {
                /* Unprintable character: blank + optional Data Check */
                if (!ctx->block_dc && data_check)
                    *data_check = 1;
                cell_w = 18;
                x_pel += cell_w;
                continue;
            }
            else
            {
                int wcgm_id = (entry >> 6) & 0x03;
                int slot    =  entry       & 0x3F;
                if (wcgm_id < ctx->num_wcgms && ctx->wcgm[wcgm_id].loaded)
                {
                    pitch      = ctx->wcgm[wcgm_id].pitch;
                    glyph_rows = ctx->wcgm[wcgm_id].rows[slot];
                }
            }
        }

        if (!glyph_rows)
        {
            /* Fallback Gothic 10-pitch glyph for unloaded WCGMs */
            prt3800_get_fallback_glyph( ch, fallback_rows );
            glyph_rows = fallback_rows;
            pitch = 10;
        }

        cell_w = (pitch == 15) ? 12 : (pitch == 12) ? 15 : 18;

        if (x_pel + cell_w > 0 && x_pel < ctx->width_pels)
            blit_glyph( ctx, x_pel, y_pel, glyph_rows, cell_w );

        x_pel += cell_w;
    }

    ctx->page_dirty = 1;
}

/*-------------------------------------------------------------------*/
/* Render IBM 3800 carrier-strip Mark Form bar on right margin       */
/*-------------------------------------------------------------------*/
void prt3800_render_mark_form( PRT3800_CTX *ctx )
{
    int y, x_start, x_end, b;

    if (!ctx->canvas)
        return;

    /* Draw a 0.25" x 0.15" solid black mark near top-right edge */
    x_start = ctx->width_pels - 54;
    x_end   = ctx->width_pels - 10;
    if (x_start < 0) x_start = 0;

    for (y = 18; y < 40 && y < ctx->height_pels; y++)
    {
        BYTE *row = ctx->canvas + ((size_t)y * (size_t)ctx->row_stride);
        for (b = x_start; b < x_end; b++)
            row[b >> 3] |= (BYTE)(0x80 >> (b & 7));
    }

    ctx->page_dirty = 1;
}

/*-------------------------------------------------------------------*/
/* Helper: Read next non-comment token from a PBM header             */
/*-------------------------------------------------------------------*/
static int pbm_read_token( FILE *fp, char *tok, size_t cap )
{
    int    ch;
    size_t n = 0;

    while ((ch = fgetc( fp )) != EOF)
    {
        if (ch == '#')
        {
            while ((ch = fgetc( fp )) != EOF && ch != '\n')
                ;
            continue;
        }
        if (!isspace( (unsigned char)ch ))
            break;
    }
    if (ch == EOF)
        return -1;

    while (ch != EOF && !isspace( (unsigned char)ch ))
    {
        if (n + 1 < cap)
            tok[n++] = (char)ch;
        ch = fgetc( fp );
    }
    tok[n] = '\0';
    return 0;
}

/*-------------------------------------------------------------------*/
/* Load a 1-bit PBM (P4 binary or P1 ASCII) forms overlay negative   */
/* from <overlay_dir>/<name>.pbm (or <overlay_dir>/<name>)           */
/*-------------------------------------------------------------------*/
int prt3800_overlay_load( PRT3800_CTX *ctx, const char *name )
{
    char        path[PATH_MAX];
    const char *sep;
    size_t      dlen;
    FILE       *fp;
    char        magic[8], w_tok[32], h_tok[32];
    int         w, h, y, x;
    BYTE       *bits;

    prt3800_overlay_free( ctx );

    if (!ctx->overlay_dir[0] || !name || !*name || !ctx->canvas_size)
        return -1;

    dlen = strlen( ctx->overlay_dir );
    sep  = (dlen > 0 &&
           (ctx->overlay_dir[dlen - 1] == '/' ||
            ctx->overlay_dir[dlen - 1] == '\\')) ? "" : "/";

    snprintf( path, sizeof(path), "%s%s%s.pbm",
              ctx->overlay_dir, sep, name );
    fp = fopen( path, "rb" );
    if (!fp)
    {
        snprintf( path, sizeof(path), "%s%s%s",
                  ctx->overlay_dir, sep, name );
        fp = fopen( path, "rb" );
    }
    if (!fp)
        return -1;

    if (pbm_read_token( fp, magic, sizeof(magic) ) < 0 ||
        (strcmp( magic, "P4" ) != 0 && strcmp( magic, "P1" ) != 0) ||
        pbm_read_token( fp, w_tok, sizeof(w_tok) ) < 0 ||
        pbm_read_token( fp, h_tok, sizeof(h_tok) ) < 0)
    {
        fclose( fp );
        return -1;
    }

    w = atoi( w_tok );
    h = atoi( h_tok );
    if (w <= 0 || h <= 0)
    {
        fclose( fp );
        return -1;
    }

    bits = (BYTE *)calloc( 1, ctx->canvas_size );
    if (!bits)
    {
        fclose( fp );
        return -1;
    }

    if (strcmp( magic, "P4" ) == 0)
    {
        int src_stride = (w + 7) / 8;
        int copy_bytes = (src_stride < ctx->row_stride)
                         ? src_stride : ctx->row_stride;
        BYTE *row_buf  = (BYTE *)malloc( (size_t)src_stride );
        if (!row_buf)
        {
            free( bits );
            fclose( fp );
            return -1;
        }
        for (y = 0; y < h; y++)
        {
            if (fread( row_buf, 1, (size_t)src_stride, fp ) !=
                (size_t)src_stride)
                break;
            if (y < ctx->height_pels)
                memcpy( bits + ((size_t)y * (size_t)ctx->row_stride),
                        row_buf, (size_t)copy_bytes );
        }
        free( row_buf );
    }
    else /* P1 ASCII PBM */
    {
        for (y = 0; y < h; y++)
        {
            for (x = 0; x < w; x++)
            {
                int ch;
                while ((ch = fgetc( fp )) != EOF &&
                       ch != '0' && ch != '1')
                    ;
                if (ch == '1' && y < ctx->height_pels &&
                    x < ctx->width_pels)
                {
                    bits[(size_t)y * (size_t)ctx->row_stride + (x >> 3)]
                        |= (BYTE)(0x80 >> (x & 7));
                }
            }
        }
    }

    fclose( fp );
    ctx->overlay_bits   = bits;
    ctx->overlay_loaded = 1;
    STRLCPY( ctx->overlay_name, name );
    return 0;
}

/*-------------------------------------------------------------------*/
/* Free loaded forms overlay bitmap                                  */
/*-------------------------------------------------------------------*/
void prt3800_overlay_free( PRT3800_CTX *ctx )
{
    if (ctx->overlay_bits)
    {
        free( ctx->overlay_bits );
        ctx->overlay_bits = NULL;
    }
    ctx->overlay_loaded = 0;
}

/*-------------------------------------------------------------------*/
/* Composite mounted optical forms overlay onto current page canvas  */
/*-------------------------------------------------------------------*/
static void composite_overlay( PRT3800_CTX *ctx )
{
    int dx, dy;

    if (!ctx->overlay_loaded || !ctx->overlay_bits || !ctx->canvas)
        return;

    dx = ctx->flash_x_pels;
    dy = ctx->flash_y_pels;

    /* Fast path when no overlay alignment offset is configured */
    if (dx == 0 && dy == 0)
    {
        size_t i;
        for (i = 0; i < ctx->canvas_size; i++)
            ctx->canvas[i] |= ctx->overlay_bits[i];
        return;
    }

    /* Offset-aware bit-level OR with full page-boundary clipping */
    {
        int sy;
        for (sy = 0; sy < ctx->height_pels; sy++)
        {
            int         ty = sy + dy;
            const BYTE *srow;
            BYTE       *drow;
            int         sb;

            if (ty < 0 || ty >= ctx->height_pels)
                continue;

            srow = ctx->overlay_bits + ((size_t)sy * (size_t)ctx->row_stride);
            drow = ctx->canvas       + ((size_t)ty * (size_t)ctx->row_stride);

            for (sb = 0; sb < ctx->row_stride; sb++)
            {
                BYTE b = srow[sb];
                int  bit;

                if (!b)
                    continue;

                for (bit = 0; bit < 8; bit++)
                {
                    if (b & (0x80 >> bit))
                    {
                        int tx = (sb * 8) + bit + dx;
                        if (tx >= 0 && tx < ctx->width_pels)
                            drow[tx >> 3] |= (BYTE)(0x80 >> (tx & 7));
                    }
                }
            }
        }
    }
}

/*-------------------------------------------------------------------*/
/* PackBits (/RunLengthDecode) fallback compressor (no zlib needed)  */
/*-------------------------------------------------------------------*/
#if !defined(PRT3800_USE_ZLIB)
static size_t packbits_compress( const BYTE *src, size_t src_len,
                                 BYTE *dst, size_t dst_cap )
{
    size_t i = 0, o = 0;

    while (i < src_len)
    {
        /* Check for run of identical bytes (min length 3) */
        size_t run = 1;
        while (i + run < src_len && run < 128 && src[i + run] == src[i])
            run++;

        if (run >= 3)
        {
            if (o + 2 > dst_cap) return 0;
            dst[o++] = (BYTE)(257 - run);
            dst[o++] = src[i];
            i += run;
        }
        else
        {
            size_t lit_start = i;
            size_t lit_len = 0;
            while (i < src_len && lit_len < 128)
            {
                if (i + 2 < src_len &&
                    src[i] == src[i + 1] && src[i] == src[i + 2])
                    break;
                i++;
                lit_len++;
            }
            if (o + 1 + lit_len > dst_cap) return 0;
            dst[o++] = (BYTE)(lit_len - 1);
            memcpy( dst + o, src + lit_start, lit_len );
            o += lit_len;
        }
    }

    if (o + 1 > dst_cap) return 0;
    dst[o++] = 128; /* EOD marker */
    return o;
}
#endif /* !PRT3800_USE_ZLIB */

/*-------------------------------------------------------------------*/
/* PDF Helper: Grow xref / page object tracking arrays               */
/*-------------------------------------------------------------------*/
static int pdf_record_xref( PRT3800_PDF *pdf, U32 obj_id, U64 offset )
{
    if (obj_id >= pdf->xref_cap)
    {
        U32  new_cap = (pdf->xref_cap == 0) ? 256 : pdf->xref_cap * 2;
        U64 *new_arr;
        while (new_cap <= obj_id) new_cap *= 2;
        new_arr = (U64 *)realloc( pdf->xref_offsets,
                                  (size_t)new_cap * sizeof(U64) );
        if (!new_arr)
            return -1;
        memset( new_arr + pdf->xref_cap, 0,
                (size_t)(new_cap - pdf->xref_cap) * sizeof(U64) );
        pdf->xref_offsets = new_arr;
        pdf->xref_cap     = new_cap;
    }
    pdf->xref_offsets[obj_id] = offset;
    return 0;
}

static int pdf_record_page( PRT3800_PDF *pdf, U32 page_obj_id )
{
    if (pdf->page_count >= pdf->page_cap)
    {
        U32  new_cap = (pdf->page_cap == 0) ? 64 : pdf->page_cap * 2;
        U32 *new_arr = (U32 *)realloc( pdf->page_objs,
                                       (size_t)new_cap * sizeof(U32) );
        if (!new_arr)
            return -1;
        pdf->page_objs = new_arr;
        pdf->page_cap  = new_cap;
    }
    pdf->page_objs[pdf->page_count++] = page_obj_id;
    return 0;
}

/*-------------------------------------------------------------------*/
/* Open a new PDF file (either fixed file path or next dir job file) */
/*-------------------------------------------------------------------*/
static int pdf_ensure_open( PRT3800_CTX *ctx )
{
    PRT3800_PDF *pdf = &ctx->pdf;
    const BYTE hdr[] = { '%','P','D','F','-','1','.','4','\n',
                         '%',0xE2,0xE3,0xCF,0xD3,'\n' };

    if (pdf->fp)
        return 0;

    if (ctx->is_dir_mode)
    {
        time_t    now = time( NULL );
        struct tm tm_now;
        char      ts[32];
        size_t    plen = strlen( ctx->out_path );
        const char *sep = (plen > 0 &&
                          (ctx->out_path[plen - 1] == '/' ||
                           ctx->out_path[plen - 1] == '\\')) ? "" : "/";

#if defined(_MSVC_)
        localtime_s( &tm_now, &now );
#else
        localtime_r( &now, &tm_now );
#endif
        strftime( ts, sizeof(ts), "%Y%m%d_%H%M%S", &tm_now );
        ctx->job_seq++;

        snprintf( pdf->cur_path, sizeof(pdf->cur_path),
                  "%s%sprt%04x_%s_%04u.pdf",
                  ctx->out_path, sep,
                  (unsigned)ctx->dev->devnum, ts,
                  (unsigned)ctx->job_seq );
    }
    else
    {
        STRLCPY( pdf->cur_path, ctx->out_path );
    }

    pdf->fp = fopen( pdf->cur_path, "wb" );
    if (!pdf->fp)
        return -1;

    fwrite( hdr, 1, sizeof(hdr), pdf->fp );
    pdf->next_obj   = 3; /* Reserve 1 = Catalog, 2 = Pages */
    pdf->page_count = 0;

    return 0;
}

/*-------------------------------------------------------------------*/
/* Flush current 1-bit page canvas as a compressed PDF page          */
/*-------------------------------------------------------------------*/
int prt3800_pdf_flush_page( PRT3800_CTX *ctx )
{
    PRT3800_PDF *pdf = &ctx->pdf;
    BYTE        *comp_buf = NULL;
    size_t       comp_len = 0;
    const char  *filter_name = NULL;
    U32          img_obj, cnt_obj, page_obj;
    double       w_pt, h_pt;
    char         cnt_stream[128];
    int          cnt_len;

    if (!ctx->canvas)
        return -1;

    if (pdf_ensure_open( ctx ) < 0)
        return -1;

    if (ctx->mark_form_pending)
    {
        prt3800_render_mark_form( ctx );
        ctx->mark_form_pending = 0;
    }

    if (ctx->flash_active && ctx->overlay_loaded)
        composite_overlay( ctx );

    /* Compress 1-bit monochrome canvas */
#if defined(PRT3800_USE_ZLIB)
    {
        uLongf bound = compressBound( (uLong)ctx->canvas_size );
        comp_buf = (BYTE *)malloc( bound );
        if (comp_buf &&
            compress2( comp_buf, &bound,
                       ctx->canvas, (uLong)ctx->canvas_size,
                       Z_BEST_SPEED ) == Z_OK)
        {
            comp_len    = (size_t)bound;
            filter_name = "/FlateDecode";
        }
        else
        {
            free( comp_buf );
            comp_buf = NULL;
        }
    }
#else
    {
        size_t bound = ctx->canvas_size + (ctx->canvas_size / 64) + 64;
        comp_buf = (BYTE *)malloc( bound );
        if (comp_buf)
        {
            comp_len = packbits_compress( ctx->canvas, ctx->canvas_size,
                                          comp_buf, bound );
            if (comp_len > 0)
                filter_name = "/RunLengthDecode";
            else
            {
                free( comp_buf );
                comp_buf = NULL;
            }
        }
    }
#endif

    w_pt = (double)ctx->width_mil  * 72.0 / 1000.0;
    h_pt = (double)ctx->height_mil * 72.0 / 1000.0;

    img_obj  = pdf->next_obj++;
    cnt_obj  = pdf->next_obj++;
    page_obj = pdf->next_obj++;

    /* 1. Write Image XObject */
    if (pdf_record_xref( pdf, img_obj, (U64)ftell( pdf->fp ) ) < 0)
        goto fail;

    if (filter_name)
    {
        fprintf( pdf->fp,
                 "%u 0 obj\n"
                 "<< /Type /XObject /Subtype /Image"
                 " /Width %d /Height %d"
                 " /ColorSpace /DeviceGray /BitsPerComponent 1"
                 " /Decode [1 0] /Filter %s /Length %lu >>\n"
                 "stream\n",
                 (unsigned)img_obj,
                 ctx->width_pels, ctx->height_pels,
                 filter_name, (unsigned long)comp_len );
        fwrite( comp_buf, 1, comp_len, pdf->fp );
        fprintf( pdf->fp, "\nendstream\nendobj\n" );
    }
    else
    {
        fprintf( pdf->fp,
                 "%u 0 obj\n"
                 "<< /Type /XObject /Subtype /Image"
                 " /Width %d /Height %d"
                 " /ColorSpace /DeviceGray /BitsPerComponent 1"
                 " /Decode [1 0] /Length %lu >>\n"
                 "stream\n",
                 (unsigned)img_obj,
                 ctx->width_pels, ctx->height_pels,
                 (unsigned long)ctx->canvas_size );
        fwrite( ctx->canvas, 1, ctx->canvas_size, pdf->fp );
        fprintf( pdf->fp, "\nendstream\nendobj\n" );
    }

    free( comp_buf );
    comp_buf = NULL;

    /* 2. Write Page Content Stream */
    cnt_len = snprintf( cnt_stream, sizeof(cnt_stream),
                        "q %.2f 0 0 %.2f 0 0 cm /Im0 Do Q\n",
                        w_pt, h_pt );

    if (pdf_record_xref( pdf, cnt_obj, (U64)ftell( pdf->fp ) ) < 0)
        goto fail;

    fprintf( pdf->fp,
             "%u 0 obj\n"
             "<< /Length %d >>\n"
             "stream\n%sendstream\nendobj\n",
             (unsigned)cnt_obj, cnt_len, cnt_stream );

    /* 3. Write Page Dictionary */
    if (pdf_record_xref( pdf, page_obj, (U64)ftell( pdf->fp ) ) < 0)
        goto fail;

    fprintf( pdf->fp,
             "%u 0 obj\n"
             "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 %.2f %.2f]"
             " /Resources << /XObject << /Im0 %u 0 R >> >>"
             " /Contents %u 0 R >>\n"
             "endobj\n",
             (unsigned)page_obj, w_pt, h_pt,
             (unsigned)img_obj, (unsigned)cnt_obj );

    if (pdf_record_page( pdf, page_obj ) < 0)
        goto fail;

    ctx->pages_received++;
    ctx->pages_stacked++;
    prt3800_canvas_clear( ctx );
    return 0;

fail:
    free( comp_buf );
    return -1;
}

/*-------------------------------------------------------------------*/
/* Finalize and close the active PDF document (Catalog, Pages, xref) */
/*-------------------------------------------------------------------*/
int prt3800_pdf_finish_job( PRT3800_CTX *ctx )
{
    PRT3800_PDF *pdf = &ctx->pdf;
    U64          xref_pos;
    U32          i;

    if (ctx->page_dirty)
    {
        if (prt3800_pdf_flush_page( ctx ) < 0)
            return -1;
    }

    if (!pdf->fp)
        return 0;

    /* Object 1: Catalog */
    if (pdf_record_xref( pdf, 1, (U64)ftell( pdf->fp ) ) < 0)
        return -1;
    fprintf( pdf->fp,
             "1 0 obj\n<< /Type /Catalog /Pages 2 0 R >>\nendobj\n" );

    /* Object 2: Pages Tree */
    if (pdf_record_xref( pdf, 2, (U64)ftell( pdf->fp ) ) < 0)
        return -1;
    fprintf( pdf->fp, "2 0 obj\n<< /Type /Pages /Kids [" );
    for (i = 0; i < pdf->page_count; i++)
        fprintf( pdf->fp, " %u 0 R", (unsigned)pdf->page_objs[i] );
    fprintf( pdf->fp, " ] /Count %u >>\nendobj\n",
             (unsigned)pdf->page_count );

    /* Cross-reference table */
    xref_pos = (U64)ftell( pdf->fp );
    fprintf( pdf->fp, "xref\n0 %u\n", (unsigned)pdf->next_obj );
    fprintf( pdf->fp, "0000000000 65535 f \n" );
    for (i = 1; i < pdf->next_obj; i++)
    {
        fprintf( pdf->fp, "%010llu 00000 n \n",
                 (unsigned long long)pdf->xref_offsets[i] );
    }

    fprintf( pdf->fp,
             "trailer\n<< /Size %u /Root 1 0 R >>\n"
             "startxref\n%llu\n%%%%EOF\n",
             (unsigned)pdf->next_obj,
             (unsigned long long)xref_pos );

    fclose( pdf->fp );
    pdf->fp = NULL;
    return 0;
}

/*-------------------------------------------------------------------*/
/* Finalize any open PDF and free PDF writer metadata                */
/*-------------------------------------------------------------------*/
void prt3800_pdf_close( PRT3800_CTX *ctx )
{
    PRT3800_PDF *pdf = &ctx->pdf;

    prt3800_pdf_finish_job( ctx );

    if (pdf->page_objs)
    {
        free( pdf->page_objs );
        pdf->page_objs = NULL;
        pdf->page_cap  = 0;
    }
    if (pdf->xref_offsets)
    {
        free( pdf->xref_offsets );
        pdf->xref_offsets = NULL;
        pdf->xref_cap     = 0;
    }
}
