/*
 * mouse.c -- INT 33h Mouse Driver (Game _TEXT 0000:5326 .. 0000:53F0)
 *
 * Original .OBJ module:
 *   0000:5326 .. 0000:53F0 : INT 33h Mouse driver
 *                            (ends with 0x00 inter-module pad at 0000:53F1)
 *
 * NOTE: Dead code -- none of the 6 functions in this module are called
 * anywhere in retail HHH.EXE, but the entire .OBJ was linked into the binary.
 *
 * Compiler target : Microsoft QuickC 2.00 / 2.01 Small-model (/AS /Gs /G0 /Od)
 *                   qcl /c /AS /Gs /G0 /Iinclude src\mouse.c
 *
 * All 6 functions in mouse (0000:5326 .. 0000:53F0) decompiled cleanly.
 */

#include "hugo.h"

/* ============================================================================
 * Module Globals (DGROUP _BSS:0x8AE0)
 * ============================================================================ */

/* WARNING: Must remain non-static so QuickC emits a COMDEF record matching
 * retail HHH.EXE's _BSS layout (DGROUP:0x8AE0). */
union REGS m_regs;                        /* DGROUP:0x8AE0 */

/* ============================================================================
 * INT 33h Mouse Driver Functions (unused dead code in retail HHH.EXE)
 * ============================================================================ */

/* 0000:5326 - sub_5326 (unused dead code) */
int mouse_installed(void)
{
    m_regs.x.ax = MOUSE_FN_RESET;
    int86(INT_MOUSE, &m_regs, &m_regs);
    return (int)m_regs.x.ax;
}

/* 0000:5342 - sub_5342 (unused dead code) */
void mouse_reset(void)
{
    m_regs.x.ax = MOUSE_FN_RESET;
    int86(INT_MOUSE, &m_regs, &m_regs);
}

/* 0000:535C - sub_535C (unused dead code) */
void mouse_status(int *x, int *y, int *buttons)
{
    m_regs.x.ax = MOUSE_FN_STATUS;
    int86(INT_MOUSE, &m_regs, &m_regs);
    *buttons = (int)(m_regs.x.bx & MOUSE_BTN_MASK);
    *x = (int)m_regs.x.cx;
    *y = (int)m_regs.x.dx;
}

/* 0000:5394 - sub_5394 (unused dead code) */
void mouse_set_pos(int x, int y)
{
    m_regs.x.ax = MOUSE_FN_SET_POS;
    m_regs.x.cx = (unsigned int)x;
    m_regs.x.dx = (unsigned int)y;
    int86(INT_MOUSE, &m_regs, &m_regs);
}

/* 0000:53BE - sub_53BE (unused dead code) */
void mouse_show(void)
{
    m_regs.x.ax = MOUSE_FN_SHOW;
    int86(INT_MOUSE, &m_regs, &m_regs);
}

/* 0000:53D8 - sub_53D8 (unused dead code) */
void mouse_hide(void)
{
    m_regs.x.ax = MOUSE_FN_HIDE;
    int86(INT_MOUSE, &m_regs, &m_regs);
}
