/*
 * unit4.c -- Translation Unit 4 (Game _TEXT 0000:6706 .. 0000:6887)
 *
 * Role: Low-level utility helpers -- MSB/LSB bit-scan primitives for EGA
 *       sprite/overlay collision masks, and interactive prompt line input
 *       with playback/record hook and lowercase normalization.
 *
 * Original .OBJ boundary : starts at 0000:6706 (after unit3's `c3 00` pad);
 *                          final game translation unit immediately preceding
 *                          Microsoft C CRT `_astart` at 0000:6888.
 * Compiler target        : qcl /c /AS /Gs /G0 /Iinclude src\unit4.c
 *
 * All 3 functions in unit4 decompiled from build/disasm/unit4.asm.
 */

#include "hugo.h"
#include <ctype.h>

/* ============================================================================
 * External Game Globals
 * ============================================================================ */

extern BYTE g_playback_mode;   /* DS:0x3E1C: non-zero during demo playback */
extern BYTE g_record_mode;     /* DS:0x3E1E: non-zero during demo recording */

/* ============================================================================
 * Functions (0000:6706 .. 0000:6887)
 * ============================================================================ */

/* 0000:6706 - sub_6706 */
int First_bit(BYTE b)
{
    int i;

    if (b == 0)
        return 8;

    for (i = 0; i < 8; i++) {
        if ((b << i) & 0x80)
            break;
    }
    return i;
}

/* 0000:6742 - sub_6742 */
int Last_bit(BYTE b)
{
    int i;

    if (b == 0)
        return 8;

    for (i = 7; i >= 0; i--) {
        if ((b << i) & 0x80)
            break;
    }
    return i;
}

/* 0000:6780 - sub_6780 */
void Get_line(BYTE prompt_f, char *buf, int max_len)
{
    char ch;
    int  idx;

    idx = 0;
    do {
        ch = (char)((g_playback_mode || g_record_mode) ? (char)playback_getch() : getch());
        switch (ch) {
        case '\0':
            (void)((g_playback_mode || g_record_mode) ? (char)playback_getch() : getch());
            sound_click();
            break;

        case '\b':
        case KEY_DEL:
            if (idx != 0) {
                idx--;
                Backspace_text(prompt_f);
            }
            break;

        case '\r':
            buf[idx] = '\0';
            break;

        default:
            if (idx >= max_len) {
                sound_click();
            } else if (isprint(ch)) {
                Text_out(prompt_f, "%c", ch);
                buf[idx++] = ch;
            } else {
                sound_click();
            }
            break;
        }
    } while (ch != '\r');

    strlwr(buf);
}
