/*
 * globals.c -- FAR_BSS (0F19) and c_common definitions for
 * Hugo's House of Horrors v2.0 (QuickC 2.00).
 *
 * Generated deterministically by tools/gen_globals.py from golden HHH.EXE.
 * Initialized _DATA (0042..3E01) and CONST (4562..8279) live in src/unit0.c
 * and include/u0data.h so unit0's first-half strings (4562..495F), data-table
 * strings (4960..800F), and second-half strings (8010..8279) match golden layout.
 *
 * WARNING -- c_common (COMDEF) SYMBOL-NAME SENSITIVITY:
 * Microsoft LINK.EXE v4.06 allocates uninitialized c_common (COMDEF) globals
 * in internal symbol-table hash-bucket order, NOT source declaration order.
 * Do NOT rename any of the 11 game c_common globals:
 *   - globals.c: ovlbase, hdr, playfp, ovlobj, log_fp, vc
 *   - mouse.c:   m_regs
 *   - unit3.c:   head_p, tail_p, free_p, events
 * and do NOT remove the unused `log_fp` (DS:0xCBA0) without verifying that
 * `python tools/build.py build` remains 100% SHA-256 identical to golden HHH.EXE.
 */

#include "hugo.h"

/* FAR_BSS (segment 0x0F19/0x0F1A): 2 x 8,000-byte 1bpp room/object bitmaps */
unsigned char far g_far_layer_a[ROOM_LAYER_SIZE];
unsigned char far g_far_layer_b[ROOM_LAYER_SIZE];

/* c_common uninitialized near globals */
unsigned char ovlbase[ROOM_LAYER_SIZE];
bsf_hdr_t     hdr;
FILE         *playfp;
unsigned char ovlobj[ROOM_LAYER_SIZE];
int           log_fp;  /* DS:0xCBA0: unused 2-byte c_common global in original EXE */
struct videoconfig vc;
