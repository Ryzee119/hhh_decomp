/*
 * sound.c -- PC Speaker PIT/PPI & MML Music Player (Game _TEXT 0000:53F2 .. 0000:5698)
 *
 * Original .OBJ module:
 *   0000:53F2 .. 0000:5698 : PC Speaker PIT/PPI hardware & MML music player
 *                            (ends with 0x00 inter-module pad at 0000:5699)
 *
 * Compiler target : Microsoft QuickC 2.00 / 2.01 Small-model (/AS /Gs /G0 /Od)
 *                   qcl /c /AS /Gs /G0 /Iinclude src\sound.c
 *
 * All 6 functions in sound (0000:53F2 .. 0000:5698) decompiled cleanly.
 */

#include "hugo.h"

/* ============================================================================
 * External Game Globals (DGROUP)
 * ============================================================================ */

extern unsigned char g_sound_on;           /* DGROUP:0x0046 (init 1) */
extern char         *g_tune_p;               /* DGROUP:0x3DF6 */

/* ============================================================================
 * Sound Module Globals (DGROUP:0x3E3A .. 0x3E6F)
 * ============================================================================ */

static signed char   g_note_ticks = 0;              /* DGROUP:0x3E3A */
static signed char   g_octave = MML_BASE_OCTAVE;    /* DGROUP:0x3E3C */
static unsigned char g_duration = 2;                /* DGROUP:0x3E3E */

/* PIT Channel 2 divisors for octave 3: notes A, B, C, D, E, F, G */
static unsigned int g_note_natural[8] = {       /* DGROUP:0x3E40 */
    1352, 1205, 2274, 2026, 1805, 1704, 1518, 0
};
static unsigned int g_note_sharp[8] = {         /* DGROUP:0x3E50 */
    1279, 1171, 2150, 1916, 1755, 1611, 1435, 0
};
static unsigned int g_note_flat[8] = {          /* DGROUP:0x3E60 */
    1435, 1279, 2342, 2150, 1916, 1755, 1611, 0
};

/* ============================================================================
 * PC Speaker PIT/PPI & MML Music Player Functions
 * ============================================================================ */

/* 0000:53F2 - sub_53F2 */
void sound_init(void)
{
    outp(PORT_PIT_CMD, PIT_CMD_CH2_SQUARE);
}

/* 0000:5402 - sub_5402 */
void speaker_on(void)
{
    outp(PORT_PPI_B, inp(PORT_PPI_B) | PPI_SPEAKER_MASK);
}

/* 0000:541C - sub_541C */
void speaker_off(void)
{
    outp(PORT_PPI_B, inp(PORT_PPI_B) & PPI_SPEAKER_OFF_MASK);
}

/* 0000:5436 - sub_5436 */
void speaker_set_divisor(unsigned int divisor)
{
    outp(PORT_PIT_CH2, divisor & 0xFF);
    outp(PORT_PIT_CH2, divisor >> 8);
}

/* 0000:5460 - sub_5460 */
void sound_click(void)
{
    if (!g_sound_on)
        return;

    Wait_tick();
    speaker_set_divisor(CLICK_DIVISOR);    /* 6000 (~199 Hz click) */
    speaker_on();
    Wait_tick();
    speaker_off();
}

/* 0000:5482 - sub_5482 */
void update_music(void)
{
    unsigned int  divisor;      /* [bp - 0x02] */
    unsigned char parsing;      /* [bp - 0x04] */

    if (!g_sound_on)
        return;

    if (*g_tune_p == '\0' && g_note_ticks < -1)
        return;

    if (--g_note_ticks == 0) {
        speaker_off();
        return;
    } else if (g_note_ticks >= 0) {
        return;
    }

    /* Parse MML prefix commands: O<0-7>, L<1-9>, < (octave up), > (octave down) */
    do {
        parsing = 1;
        switch (*g_tune_p) {
        case 'O':
            g_tune_p++;
            g_octave = (signed char)(*g_tune_p - '0');
            if (g_octave < 0 || g_octave > MML_MAX_OCTAVE)
                Error(ERR_MUSIC, "Bad octave");
            g_tune_p++;
            break;

        case 'L':
            g_tune_p++;
            g_duration = (unsigned char)(*g_tune_p - '0');
            /* Preserved original bug: g_duration is unsigned char, so < 0 is
             * always false; kept intact for exact QuickC 2.00 byte-match. */
            if (g_duration < 0)
                Error(ERR_MUSIC, "Bad duration");
            g_duration--;
            g_tune_p++;
            break;

        case '<':
            g_octave++;
            g_tune_p++;
            break;

        case '>':
            g_octave--;
            g_tune_p++;
            break;

        default:
            parsing = 0;
            break;
        }
    } while (parsing);

    /* Parse note ('A'..'G' with optional '#'/'b') or rest ('.') */
    switch (*g_tune_p) {
    case 'A':
    case 'B':
    case 'C':
    case 'D':
    case 'E':
    case 'F':
    case 'G':
        divisor = g_note_natural[*g_tune_p - 'A'];
        switch (g_tune_p[1]) {
        case '#':
            divisor = g_note_sharp[*g_tune_p++ - 'A'];
            break;
        case 'b':
            divisor = g_note_flat[*g_tune_p++ - 'A'];
            break;
        }
        if (g_octave > MML_BASE_OCTAVE)
            divisor /= (unsigned int)(1 << (g_octave - MML_BASE_OCTAVE));
        else if (g_octave < MML_BASE_OCTAVE)
            divisor *= (unsigned int)(1 << (MML_BASE_OCTAVE - g_octave));
        speaker_set_divisor(divisor);
        speaker_on();
        g_note_ticks = (signed char)g_duration;
        g_tune_p++;
        break;

    case '.':
        speaker_off();
        g_note_ticks = (signed char)g_duration;
        g_tune_p++;
        break;
    }
}
