/*
 * unit1.c -- Translation Unit 1 (Game _TEXT 0000:2FDE .. 0000:374C)
 *
 * Original .OBJ boundary : starts at 0000:2FDE (after unit0's `c3 00` pad);
 *                          ends with 0x00 inter-module pad at 0000:374D
 *                          before unit2 (0000:374E).
 * Compiler target        : qcl /c /AS /Gs /G0 /Od /Iinclude src\unit1.c
 * Contents               : Low-level EGA Mode 0x0D (320x200x16 planar) video
 *                          engine -- 4-page VRAM copies, scanline/plane writes,
 *                          latched background erase, shifted masked 4-plane
 *                          sprite blitter with .O/.OB foreground occlusion,
 *                          page flip, dialog rect save/restore, and vsync wait.
 */

#include "hugo.h"

#if defined(MSDOS) || defined(_QC) || (defined(_MSC_VER) && _MSC_VER < 800)
#define OUTP(port, val)  _asm mov dx, port _asm mov al, val _asm out dx, al
#define OUTP0(port)      _asm mov dx, port _asm xor al, al _asm out dx, al
#else
/* Host-side stubs for syntax verification outside QuickC 2.00 */
#define OUTP(port, val)  outp(port, val)
#define OUTP0(port)      outp(port, 0)
#endif

/* -------------------------------------------------------------------------
 * EGA hardware ports & register indices (Mode 0x0D: 320x200, 40 bytes/row)
 * ------------------------------------------------------------------------- */
#define EGA_SEQ_ADDR     0x3C4   /* Sequencer Address Register */
#define EGA_SEQ_DATA     0x3C5   /* Sequencer Data Register */
#define EGA_SEQ_MAPMASK  0x02    /* Map Mask register index */

#define EGA_GC_ADDR      0x3CE   /* Graphics Controller Address Register */
#define EGA_GC_DATA      0x3CF   /* Graphics Controller Data Register */
#define EGA_GC_ROTATE    0x03    /* Data Rotate / Function Select index */
#define EGA_GC_MODE      0x05    /* Graphics Mode register index */

#define EGA_FUNC_REPLACE 0x00    /* CPU data replaces latches */
#define EGA_FUNC_AND     0x08    /* CPU data ANDed with latches */
#define EGA_FUNC_OR      0x10    /* CPU data ORed with latches */

#define EGA_ALL_PLANES   0x0F    /* Enable all 4 bitplanes */
#define EGA_ROW_BYTES    40      /* 320 pixels / 8 pixels per byte */
#define EGA_HEIGHT       200     /* 200 scanlines */

#define EGA_PAGE0_PTR    ((unsigned char far *)0xA0000000UL)
#define EGA_PAGE1_PTR    ((unsigned char far *)0xA2000000UL)
#define EGA_PAGE2_PTR    ((unsigned char far *)0xA4000000UL)
#define EGA_PAGE3_PTR    ((unsigned char far *)0xA6000000UL)

/* -------------------------------------------------------------------------
 * Shared data (sprite frame structure `seq_t` is defined in hugo.h)
 * ------------------------------------------------------------------------- */

/* DGROUP globals referenced by unit1 */
extern int                g_active_page;         /* DS:0x3DF8 (init 1) */
unsigned char far        *g_ega_pages[4] = {     /* DS:0x3E02 (A000..A600) */
    EGA_PAGE0_PTR,
    EGA_PAGE1_PTR,
    EGA_PAGE2_PTR,
    EGA_PAGE3_PTR
};
extern unsigned char      ovlbase[ROOM_LAYER_SIZE];      /* DS:0x8AEE (.O)  */
extern unsigned char      ovlobj[ROOM_LAYER_SIZE]; /* DS:0xAC5E (.OB) */

/* =========================================================================
 * 0000:2FDE - sub_2FDE (162 bytes)
 * Copy an entire 320x200 EGA video page to another page using Write Mode 1
 * (32-bit hardware latch copy across all 4 bitplanes simultaneously).
 * ========================================================================= */
void copy_ega_page(unsigned char src_page, unsigned char dst_page)
{
    unsigned char far *src;     /* [bp - 4] */
    unsigned char far *dst;     /* [bp - 8] */
    unsigned char x;            /* [bp - 0xA] */
    unsigned char y;            /* [bp - 0xC] */

    OUTP(EGA_GC_ADDR, EGA_GC_MODE);
    OUTP(EGA_GC_DATA, EGA_WMODE_1);
    OUTP(EGA_SEQ_ADDR, EGA_SEQ_MAPMASK);
    OUTP(EGA_SEQ_DATA, EGA_ALL_PLANES);

    src = g_ega_pages[src_page];
    dst = g_ega_pages[dst_page];

    y = EGA_HEIGHT;
    while (y--) {
        x = EGA_ROW_BYTES;
        while (x--) {
            *dst++ = *src++;
        }
    }

    OUTP(EGA_GC_ADDR, EGA_GC_MODE);
    OUTP0(EGA_GC_DATA);
}

/* =========================================================================
 * 0000:3080 - sub_3080 (387 bytes)
 * Write a 4-plane planar scanline (4 x 40 = 160 bytes in `buf`) to row `y`
 * of EGA page 0, 1, 2, or all three pages (`page == -1`).
 * ========================================================================= */
void write_ega_scanline(int y, unsigned char *buf, int page)
{
    unsigned char x;            /* [bp - 2] */
    unsigned char far *dst;     /* [bp - 6] */
    unsigned char *src;         /* [bp - 8] */
    unsigned char plane;        /* [bp - 0xA] */
    unsigned char mask;         /* [bp - 0xC] */

    OUTP(EGA_GC_ADDR, EGA_GC_ROTATE);
    OUTP0(EGA_GC_DATA);

    for (plane = 0; plane < EGA_NUM_PLANES; plane++) {
        mask = (unsigned char)(1 << plane);
        OUTP(EGA_SEQ_ADDR, EGA_SEQ_MAPMASK);
        OUTP(EGA_SEQ_DATA, mask);

        if (page == 0 || page == EGA_ALL_PAGES) {
            src = buf + plane * EGA_ROW_BYTES;
            dst = EGA_PAGE0_PTR + EGA_ROW_BYTES * y;
            x = EGA_ROW_BYTES;
            while (x--) {
                *dst++ = *src++;
            }
        }

        if (page == 1 || page == EGA_ALL_PAGES) {
            src = buf + plane * EGA_ROW_BYTES;
            dst = EGA_PAGE1_PTR + EGA_ROW_BYTES * y;
            x = EGA_ROW_BYTES;
            while (x--) {
                *dst++ = *src++;
            }
        }

        if (page == 2 || page == EGA_ALL_PAGES) {
            src = buf + plane * EGA_ROW_BYTES;
            dst = EGA_PAGE2_PTR + EGA_ROW_BYTES * y;
            x = EGA_ROW_BYTES;
            while (x--) {
                *dst++ = *src++;
            }
        }
    }
}

/* =========================================================================
 * 0000:3204 - sub_3204 (320 bytes) [UNUSED DEAD CODE]
 * Write a single bitplane scanline (40 bytes in `buf`) for `plane` (0..3)
 * to row `y` of EGA page 0, 1, 2, or all three pages (`page == EGA_ALL_PAGES`).
 * NOTE: Never called anywhere in retail HHH.EXE; compiled into unit1.obj.
 * ========================================================================= */
void write_ega_plane_line(int y, int plane, unsigned char *buf, int page)
{
    unsigned char x;            /* [bp - 2] */
    unsigned char mask;         /* [bp - 4] */
    unsigned char far *dst;     /* [bp - 8] */
    unsigned char *src;         /* [bp - 0xA] */

    mask = (unsigned char)(1 << plane);
    OUTP(EGA_SEQ_ADDR, EGA_SEQ_MAPMASK);
    OUTP(EGA_SEQ_DATA, mask);
    OUTP(EGA_GC_ADDR, EGA_GC_ROTATE);
    OUTP0(EGA_GC_DATA);

    if (page == 0 || page == EGA_ALL_PAGES) {
        src = buf;
        dst = EGA_PAGE0_PTR + EGA_ROW_BYTES * y;
        x = EGA_ROW_BYTES;
        while (x--) {
            *dst++ = *src++;
        }
    }

    if (page == 1 || page == EGA_ALL_PAGES) {
        src = buf;
        dst = EGA_PAGE1_PTR + EGA_ROW_BYTES * y;
        x = EGA_ROW_BYTES;
        while (x--) {
            *dst++ = *src++;
        }
    }

    if (page == 2 || page == EGA_ALL_PAGES) {
        src = buf;
        dst = EGA_PAGE2_PTR + EGA_ROW_BYTES * y;
        x = EGA_ROW_BYTES;
        while (x--) {
            *dst++ = *src++;
        }
    }
}

/* =========================================================================
 * 0000:3344 - sub_3344 (39 bytes)
 * Configure EGA for Write Mode 1 (latched VRAM-to-VRAM copy) on all 4 planes.
 * Called before a batch of erase_sprite() calls.
 * ========================================================================= */
void ega_set_write_mode1(void)
{
    OUTP(EGA_GC_ADDR, EGA_GC_MODE);
    OUTP(EGA_GC_DATA, EGA_WMODE_1);
    OUTP(EGA_SEQ_ADDR, EGA_SEQ_MAPMASK);
    OUTP(EGA_SEQ_DATA, EGA_ALL_PLANES);
}

/* =========================================================================
 * 0000:336C - sub_336C (51 bytes)
 * Restore EGA Graphics Controller to normal Write Mode 0, Replace function,
 * and all 4 planes enabled. Called after a batch of erase_sprite() calls.
 * ========================================================================= */
void ega_reset_mode(void)
{
    OUTP(EGA_GC_ADDR, EGA_GC_ROTATE);
    OUTP0(EGA_GC_DATA);
    OUTP(EGA_GC_ADDR, EGA_GC_MODE);
    OUTP0(EGA_GC_DATA);
    OUTP(EGA_SEQ_ADDR, EGA_SEQ_MAPMASK);
    OUTP(EGA_SEQ_DATA, EGA_ALL_PLANES);
}

/* =========================================================================
 * 0000:33A0 - sub_33A0 (100 bytes)
 * Restore a sprite's bounding rectangle from clean background page 2
 * (0xA400) to the active offscreen draw page (0xA000 or 0xA200).
 * Caller must have already enabled EGA Write Mode 1 via ega_set_write_mode1().
 * ========================================================================= */
void erase_sprite(int x, int y, seq_t *seq)
{
    unsigned char height;       /* [bp - 2] */
    unsigned char width;        /* [bp - 4] */

    height = (unsigned char)seq->lines;
    width  = (unsigned char)seq->bytes;

#if defined(MSDOS) || defined(_QC) || (defined(_MSC_VER) && _MSC_VER < 800)
    _asm {
        push    ds
        mov     ax, 0A000h
        cmp     g_active_page, 0
        je      erase_page0
        mov     ax, 0A200h
    erase_page0:
        mov     es, ax
        mov     ax, 0A400h
        mov     ds, ax
        mov     al, byte ptr y
        mov     ah, 28h
        mul     ah
        mov     bx, x
        mov     cl, 3
        shr     bx, cl
        add     ax, bx
        mov     di, ax
        mov     si, ax
        xor     cx, cx
        mov     bl, width
        mov     cl, height
    erase_row:
        mov     dl, cl
        mov     cl, bl
        rep     movsb
        sub     di, bx
        add     di, 28h
        mov     si, di
        mov     cl, dl
        loop    erase_row
        pop     ds
    }
#else
    {
        unsigned char far *dst = (g_active_page == 0) ? EGA_PAGE0_PTR : EGA_PAGE1_PTR;
        unsigned char far *src = EGA_PAGE2_PTR;
        unsigned int off = (unsigned int)((unsigned char)y) * EGA_ROW_BYTES
                         + ((unsigned int)x >> 3);
        unsigned int row, col;

        for (row = 0; row < height; row++) {
            for (col = 0; col < width; col++) {
                dst[off + col] = src[off + col];
            }
            off += EGA_ROW_BYTES;
        }
    }
#endif
}

/* =========================================================================
 * 0000:3404 - sub_3404 (435 bytes)
 * Draw a shifted, masked 4-plane EGA sprite onto the active offscreen draw
 * page (0xA000 if g_active_page == 0, else 0xA200), testing and clipping
 * against the room's foreground overlay (.O) and overlay-base (.OB) layers.
 *
 * Pass 1 (GC Function = AND): shifts the 1-bit sprite mask right by (x & 7)
 *   and ANDs it into all 4 bitplanes. On first non-zero .O overlap, calls
 *   internal helper (0000:3512) to scan downward through .OB for remaining
 *   sprite rows: if any .OB byte is set, ovl_state = 1 (in front); else
 *   ovl_state = 2 (behind overlay, forcing mask bits to 1 where .O is set).
 * Pass 2 (GC Function = OR): for each row and each plane 0..3, shifts the
 *   sprite's planar row right by (x & 7), masks off .O bits when ovl_state==2,
 *   and ORs the result into the EGA latches.
 * ========================================================================= */
void draw_sprite(int x, int y, seq_t *seq)
{
    unsigned char height;       /* [bp - 2] */
    unsigned char width;        /* [bp - 4] */
    unsigned int  mask_off;     /* [bp - 6] */
    unsigned int  mask_seg;     /* [bp - 8] */
    unsigned int  img_off;      /* [bp - 0xA] */
    unsigned int  img_seg;      /* [bp - 0xC] */
    unsigned int  vram_off;     /* [bp - 0xE] */
    int           ovl_state;    /* [bp - 0x10] 0=unchecked, 1=front, 2=behind */

    height   = (unsigned char)seq->lines;
    width    = (unsigned char)seq->bytes;
    mask_off = (unsigned int)((unsigned long)seq->mask_p & 0xFFFFUL);
    mask_seg = (unsigned int)((unsigned long)seq->mask_p >> 16);
    img_off  = (unsigned int)((unsigned long)seq->image_p & 0xFFFFUL);
    img_seg  = (unsigned int)((unsigned long)seq->image_p >> 16);

#if defined(MSDOS) || defined(_QC) || (defined(_MSC_VER) && _MSC_VER < 800)
    _asm {
        mov     ax, 0A000h
        cmp     g_active_page, 0
        je      draw_page0
        mov     ax, 0A200h
    draw_page0:
        mov     es, ax
    }

    OUTP(EGA_GC_ADDR, EGA_GC_MODE);
    OUTP0(EGA_GC_DATA);
    OUTP(EGA_SEQ_ADDR, EGA_SEQ_MAPMASK);
    OUTP(EGA_SEQ_DATA, EGA_ALL_PLANES);
    OUTP(EGA_GC_ADDR, EGA_GC_ROTATE);
    OUTP(EGA_GC_DATA, EGA_FUNC_AND);

    ovl_state = OVL_UNCHECKED;

    _asm {
        /* Compute starting EGA VRAM byte offset: (BYTE)y * 40 + (x >> 3) */
        mov     al, byte ptr y
        mov     ah, 28h
        mul     ah
        mov     bx, x
        mov     cl, 3
        shr     bx, cl
        add     ax, bx
        mov     di, ax
        mov     vram_off, ax

        /* Pass 1: Mask (AND) pass across all 4 bitplanes */
        mov     si, mask_off
        xor     cx, cx
        mov     bl, width
        mov     dh, byte ptr x
        and     dh, 7
        mov     cl, height

    mask_row:
        mov     dl, cl
        mov     cl, bl

    mask_col:
        mov     al, es:[di]             /* dummy VRAM read to load EGA hardware latches */
        inc     al                      /* dummy op on AL (latch-load idiom; AX overwritten next) */
        push    ds
        mov     ds, mask_seg
        mov     ax, word ptr [si - 1]   /* al=prev byte, ah=curr byte */
        pop     ds
        xchg    al, ah                  /* ah=prev byte, al=curr byte */
        cmp     cl, width
        jne     mask_not_first
        mov     ah, 0FFh                /* leftmost byte: shift in 1s */
    mask_not_first:
        xchg    cl, dh
        shr     ax, cl
        cmp     ovl_state, 0
        jne     mask_ovl_known
        mov     ah, ovlbase[di]
        and     ah, ah
        je      mask_store
        call    check_overlay
    mask_ovl_known:
        cmp     ovl_state, 1
        je      mask_store
        mov     ah, ovlbase[di]
        or      al, ah                  /* protect foreground overlay pixels */
    mask_store:
        mov     es:[di], al
        xchg    cl, dh
        inc     si
        inc     di
        loop    mask_col

        sub     di, bx
        add     di, 28h
        mov     cl, dl
        loop    mask_row
        jmp     pass2_start

        /* Internal helper at 0000:3512: scan .OB downward from current di */
    check_overlay:
        push    di
        push    dx
        mov     ovl_state, 2            /* default: behind overlay */
    ovl_scan:
        cmp     ovlobj[di], 0
        jne     ovl_in_front
        add     di, 28h
        dec     dl
        jne     ovl_scan
        jmp     ovl_done
    ovl_in_front:
        mov     ovl_state, 1            /* feet reach .OB: in front */
    ovl_done:
        pop     dx
        pop     di
        ret

        /* Pass 2: Image (OR) pass, per row, per bitplane 0..3 */
    pass2_start:
    }

    OUTP(EGA_GC_ADDR, EGA_GC_ROTATE);
    OUTP(EGA_GC_DATA, EGA_FUNC_OR);

    _asm {
        mov     si, img_off
        mov     di, vram_off
        mov     dx, 3C4h
        mov     al, 2
        out     dx, al
        xor     cx, cx
        mov     bl, width
        mov     dh, byte ptr x
        and     dh, 7
        mov     cl, height

    img_row:
        mov     dl, cl
        xor     cl, cl

    img_plane:
        mov     bh, cl
        push    dx
        mov     dx, 3C5h
        mov     al, 1
        shl     al, cl
        out     dx, al
        pop     dx
        mov     cl, bl

    img_col:
        mov     al, es:[di]             /* dummy VRAM read to load EGA hardware latches */
        inc     al                      /* dummy op on AL (latch-load idiom; AX overwritten next) */
        push    ds
        mov     ds, img_seg
        mov     ax, word ptr [si - 1]
        pop     ds
        xchg    al, ah
        cmp     cl, width
        jne     img_not_first
        xor     ah, ah                  /* leftmost byte: shift in 0s */
    img_not_first:
        xchg    cl, dh
        shr     ax, cl
        cmp     ovl_state, 2
        jne     img_store
        mov     ah, ovlbase[di]
        not     ah
        and     al, ah                  /* clip sprite behind overlay */
    img_store:
        mov     es:[di], al
        xchg    cl, dh
        inc     si
        inc     di
        loop    img_col

        mov     di, vram_off
        mov     cl, bh
        inc     cl
        cmp     cl, 4
        jb      img_plane

        add     di, 28h
        mov     vram_off, di
        mov     cl, dl
        loop    img_row
    }
#else
    {
        unsigned int shift = (unsigned int)(x & 7);
        unsigned int row, col, plane;
        unsigned int di;
        unsigned int si;

        vram_off = (unsigned int)((unsigned char)y) * EGA_ROW_BYTES
                 + ((unsigned int)x >> 3);
        ovl_state = OVL_UNCHECKED;

        /* Pass 1: Mask (AND) pass */
        di = vram_off;
        si = 0;
        for (row = 0; row < height; row++) {
            for (col = 0; col < width; col++) {
                unsigned int word_val = (col == 0)
                    ? (0xFF00U | seq->mask_p[si])
                    : (((unsigned int)seq->mask_p[si - 1] << 8) | seq->mask_p[si]);
                unsigned char m = (unsigned char)(word_val >> shift);

                if (ovl_state == OVL_UNCHECKED && ovlbase[di] != 0) {
                    unsigned int scan_di = di;
                    unsigned int rem;
                    ovl_state = OVL_BEHIND;
                    for (rem = height - row; rem > 0; rem--) {
                        if (ovlobj[scan_di] != 0) {
                            ovl_state = OVL_IN_FRONT;
                            break;
                        }
                        scan_di += EGA_ROW_BYTES;
                    }
                }
                if (ovl_state != OVL_IN_FRONT) {
                    m |= ovlbase[di];
                }
                (void)m;
                si++;
                di++;
            }
            di = di - width + EGA_ROW_BYTES;
        }

        /* Pass 2: Image (OR) pass */
        di = vram_off;
        si = 0;
        for (row = 0; row < height; row++) {
            for (plane = 0; plane < EGA_NUM_PLANES; plane++) {
                for (col = 0; col < width; col++) {
                    unsigned int word_val = (col == 0)
                        ? (unsigned int)seq->image_p[si]
                        : (((unsigned int)seq->image_p[si - 1] << 8) | seq->image_p[si]);
                    unsigned char p = (unsigned char)(word_val >> shift);

                    if (ovl_state == OVL_BEHIND) {
                        p &= (unsigned char)~ovlbase[di];
                    }
                    (void)p;
                    si++;
                    di++;
                }
                di = vram_off;
            }
            vram_off += EGA_ROW_BYTES;
            di = vram_off;
        }
        (void)mask_off; (void)mask_seg; (void)img_off; (void)img_seg;
    }
#endif
}

/* =========================================================================
 * 0000:35B8 - sub_35B8 (18 bytes, frameless)
 * Display the newly rendered EGA page via GRAPHICS.LIB _setvisualpage()
 * and toggle g_active_page between 0 and 1 for double buffering.
 * ========================================================================= */
void flip_ega_page(void)
{
    _setvisualpage(g_active_page);
    g_active_page ^= 1;
}

/* =========================================================================
 * 0000:35CA - sub_35CA (184 bytes)
 * Save a rectangular region (x, y, w, h in byte columns / scanlines) from
 * the currently VISIBLE EGA page into EGA page 3 (0xA600) using Write Mode 1.
 * ========================================================================= */
void save_screen_rect(int x, int y, int w, int h)
{
    int col;                    /* [bp - 2] */
    int row;                    /* [bp - 4] */
    int off;                    /* [bp - 6] */
    unsigned char far *src;     /* [bp - 0xA] */
    unsigned char far *dst;     /* [bp - 0xE] */

    OUTP(EGA_GC_ADDR, EGA_GC_MODE);
    OUTP(EGA_GC_DATA, EGA_WMODE_1);
    OUTP(EGA_SEQ_ADDR, EGA_SEQ_MAPMASK);
    OUTP(EGA_SEQ_DATA, EGA_ALL_PLANES);

    src = (g_active_page == 0) ? EGA_PAGE1_PTR : EGA_PAGE0_PTR;
    dst = EGA_PAGE3_PTR;

    for (row = y; row < y + h; row++) {
        for (col = x; col < x + w; col++) {
            off = EGA_ROW_BYTES * row + col;
            dst[off] = src[off];
        }
    }

    OUTP(EGA_GC_ADDR, EGA_GC_MODE);
    OUTP0(EGA_GC_DATA);
}

/* =========================================================================
 * 0000:3682 - sub_3682 (184 bytes)
 * Restore a rectangular region (x, y, w, h in byte columns / scanlines)
 * from EGA page 3 (0xA600) back to the currently VISIBLE EGA page using
 * EGA Write Mode 1.
 * ========================================================================= */
void restore_screen_rect(int x, int y, int w, int h)
{
    int col;                    /* [bp - 2] */
    int row;                    /* [bp - 4] */
    int off;                    /* [bp - 6] */
    unsigned char far *dst;     /* [bp - 0xA] */
    unsigned char far *src;     /* [bp - 0xE] */

    OUTP(EGA_GC_ADDR, EGA_GC_MODE);
    OUTP(EGA_GC_DATA, EGA_WMODE_1);
    OUTP(EGA_SEQ_ADDR, EGA_SEQ_MAPMASK);
    OUTP(EGA_SEQ_DATA, EGA_ALL_PLANES);

    dst = (g_active_page == 0) ? EGA_PAGE1_PTR : EGA_PAGE0_PTR;
    src = EGA_PAGE3_PTR;

    for (row = y; row < y + h; row++) {
        for (col = x; col < x + w; col++) {
            off = EGA_ROW_BYTES * row + col;
            dst[off] = src[off];
        }
    }

    OUTP(EGA_GC_ADDR, EGA_GC_MODE);
    OUTP0(EGA_GC_DATA);
}

/* =========================================================================
 * 0000:373A - sub_373A (19 bytes, frameless)
 * Spin until EGA/VGA Vertical Retrace bit (bit 3 of port 0x3DA) goes high.
 * ========================================================================= */
void wait_vretrace(void)
{
    while (!(inp(PORT_EGA_STATUS) & EGA_STATUS_VRETRACE))
        ;
}
