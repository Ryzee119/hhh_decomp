/*
 * hugo.h -- Shared declarations for Hugo's House of Horrors v2.0 (1990-1992)
 *
 * Target compiler : Microsoft QuickC 2.00 / 2.01 (1989)
 * Memory model    : Small (/AS /Gs /G0), near code + near default data
 * Libraries       : SLIBCE.LIB, GRAPHICS.LIB
 * Linker          : Microsoft LINK /STACK:8192
 *
 * Golden binary   : hugos-house-of-horrors/HHH.EXE (114,419 bytes)
 *   _TEXT (game)  : 0000:0010 .. 0000:6887 (26,744 bytes, 5 .OBJ units)
 *   _TEXT (CRT)   : 0000:6888 .. 0000:B1FF (_astart, SLIBCE, GRAPHICS fonts)
 *   GRAPHICS_TEXT : 0B20:0000 .. 0B20:3EEF (GRAPHICS.LIB video primitives)
 *   FAR_BSS       : 0F19:0000 .. 0F19:3E7F (2 x 8,000-byte room layer buffers)
 *   DGROUP        : 1301:0000 .. 1301:ED3F (NULL, _DATA, XI, CONST, _BSS, STACK)
 */

#ifndef HUGO_H
#define HUGO_H

/* ==========================================================================
 * 16-bit DOS / QuickC 2.00 Compatibility Layer
 *
 * Under QuickC 2.0 (_QC / MSDOS / _MSC_VER < 800), native 16-bit keywords
 * and <graph.h> / <dos.h> / <conio.h> / <malloc.h> are used directly.
 * Under __HOST_SYNTAX_CHECK__ (or non-DOS host compilers), QuickC/DOS
 * extensions are shimmed for C89 syntax checking.
 * ========================================================================== */
#if defined(__HOST_SYNTAX_CHECK__) || (!defined(MSDOS) && !defined(_QC) && !(defined(_MSC_VER) && _MSC_VER < 800))

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef far
#define far
#endif
#ifndef near
#define near
#endif
#ifndef cdecl
#define cdecl
#endif
#ifndef _far
#define _far
#endif
#ifndef _near
#define _near
#endif
#ifndef _cdecl
#define _cdecl
#endif
#ifndef _asm
#define _asm
#endif

/* QuickC 2.0 <dos.h> register structs for int86() */
struct WORDREGS {
    unsigned int ax;
    unsigned int bx;
    unsigned int cx;
    unsigned int dx;
    unsigned int si;
    unsigned int di;
    unsigned int cflag;
};

struct BYTEREGS {
    unsigned char al, ah;
    unsigned char bl, bh;
    unsigned char cl, ch;
    unsigned char dl, dh;
};

union REGS {
    struct WORDREGS x;
    struct BYTEREGS h;
};

extern int int86(int intno, union REGS *inregs, union REGS *outregs);

/* QuickC 2.0 <graph.h> types & constants */
#ifndef _DEFAULTMODE
#define _DEFAULTMODE    (-1)
#endif
#ifndef _MRES16COLOR
#define _MRES16COLOR    13
#endif
#ifndef _GBORDER
#define _GBORDER        2
#endif
#ifndef _GFILLINTERIOR
#define _GFILLINTERIOR  3
#endif

struct videoconfig {
    short numxpixels;       /* 0x0000: horizontal pixel count */
    short numypixels;       /* 0x0002: vertical pixel count */
    short numtextcols;      /* 0x0004: text columns */
    short numtextrows;      /* 0x0006: text rows */
    short numcolors;        /* 0x0008: actual color count */
    short bitsperpixel;     /* 0x000A: bits per pixel */
    short numvideopages;    /* 0x000C: available video pages */
    short mode;             /* 0x000E: current video mode */
    short adapter;          /* 0x0010: active display adapter */
    short monitor;          /* 0x0012: active display monitor */
    short memory;           /* 0x0014: adapter video memory in KB */
};                          /* sizeof == 0x16 (22 bytes in 16-bit) */

struct xycoord {
    short xcoord;           /* 0x0000 */
    short ycoord;           /* 0x0002 */
};

struct rccoord {
    short row;              /* 0x0000 */
    short col;              /* 0x0002 */
};

/* GRAPHICS.LIB vector font routines (0000:A8F6 .. 0000:B0AC) */
extern short far _registerfonts(char far *filename);
extern void  far _unregisterfonts(void);
extern short far _setfont(char far *options);
extern void  far _outgtext(char far *text);
extern short far _getgtextextent(char far *text);

/* GRAPHICS.LIB video, drawing & text routines (0B20:0017 .. 0B20:0979) */
extern short far _setvideomode(short mode);
extern short far _setactivepage(short page);
extern short far _setvisualpage(short page);
extern struct videoconfig far * far _getvideoconfig(struct videoconfig far *config);
extern short far _setcolor(short color);
extern long  far _setbkcolor(long color);
extern struct xycoord far _moveto(short x, short y);
extern short far _lineto(short x, short y);
extern short far _rectangle(short control, short x1, short y1, short x2, short y2);
extern short far _setpixel(short x, short y);
extern short far _getpixel(short x, short y);
extern short far _floodfill(short x, short y, short boundary);
extern void  far _outtext(char far *text);
extern struct rccoord far _settextposition(short row, short col);
extern struct rccoord far _gettextposition(void);
extern short far _settextcolor(short index);

/* QuickC 2.0 / DOS SLIBCE.LIB extensions */
extern void far *_fmalloc(size_t size);
extern void  _ffree(void far *memblock);
extern int   inp(unsigned port);
extern int   outp(unsigned port, int databyte);
extern int   kbhit(void);
extern int   getch(void);
extern int   ungetch(int c);
extern char *strlwr(char *s);
extern int   stricmp(const char *s1, const char *s2);
extern int   strcmpi(const char *s1, const char *s2);
extern int   eof(int handle);
extern int   chdir(const char *dirname);
extern char *getcwd(char *buffer, int maxlen);
#ifndef alloca
extern void *alloca(size_t size);
#endif

#else /* Native Microsoft QuickC 2.00 / 2.01 DOS build */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <conio.h>
#include <dos.h>
#include <graph.h>
#include <malloc.h>

#endif

/* ==========================================================================
 * Basic 16-bit DOS C89 Scalar Types & Hardware Constants
 * ========================================================================== */

typedef unsigned char  BYTE;
typedef unsigned int   WORD;
typedef unsigned long  DWORD;

/* EGA / VGA and PC Speaker hardware constants (verified in 01_exe_scan.md) */
#define HUGO_VIDEO_MODE_EGA   0x0D    /* 320x200 16-color EGA */
#define PORT_PIT_CH2          0x42    /* 8253/8254 PIT Channel 2 data */
#define PORT_PIT_CMD          0x43    /* 8253/8254 PIT mode/command */
#define PORT_PPI_B            0x61    /* 8255 PPI Port B (speaker gate) */
#define PORT_EGA_STATUS       0x3DA   /* EGA/VGA Input Status Register 1 */

/* Engine dimensions */
#define ROOM_LAYER_SIZE       8000    /* 0x1F40: 320x200 1bpp layer size */
#define NUM_OBJECTS           53      /* 0x35: objects in g_objects[] */
#define NUM_SEQ_DIRS          4       /* 4 directional sequences (R,L,D,U) */

/* EGA video mode, pages & overlay state constants */
#define EGA_WMODE_1           1
#define EGA_NUM_PLANES        4
#define EGA_ALL_PAGES         (-1)
#define EGA_STATUS_VRETRACE   0x08
#define EGA_COLOR_MASK        0x0F
#define PAGE_BACKUP           2
#define PAGE_BOSS             3
#define OVL_UNCHECKED         0
#define OVL_IN_FRONT          1
#define OVL_BEHIND            2

/* EGA 16-color palette indices */
#define COLOR_BLACK           0
#define COLOR_CYAN            3
#define COLOR_MAGENTA         5
#define COLOR_LIGHTCYAN       11
#define COLOR_LIGHTRED        12
#define COLOR_LMAGENTA        13
#define COLOR_YELLOW          14

/* Keyboard & UI character codes */
#define KEY_EXT_E0            0xE0
#define KEY_ESC               0x1B
#define KEY_DEL               0x7F
#define CHAR_CURSOR_ARROW     0x10

/* INT 33h Mouse driver constants */
#define INT_MOUSE             0x33
#define MOUSE_FN_RESET        0
#define MOUSE_FN_SHOW         1
#define MOUSE_FN_HIDE         2
#define MOUSE_FN_STATUS       3
#define MOUSE_FN_SET_POS      4
#define MOUSE_BTN_MASK        3

/* PC Speaker (8253 PIT / 8255 PPI) & MML music constants */
#define PIT_CMD_CH2_SQUARE    0xB6
#define PPI_SPEAKER_MASK      0x03
#define PPI_SPEAKER_OFF_MASK  0xFFFC
#define CLICK_DIVISOR         0x1770
#define MML_BASE_OCTAVE       3
#define MML_MAX_OCTAVE        7

/* BIOS keyboard, UI, direction, font, animation & save/restore constants */
#define INT_KEYBOARD          0x16
#define BIOS_GET_SHIFT        2
#define SHIFT_MASK            3
#define DIR_RIGHT             0
#define DIR_LEFT              1
#define DIR_DOWN              2
#define DIR_UP                3
#define STATE_ANY             0xFF
#define FONT_TMS_RMN          2
#define FONT_SCRIPT           4
#define SCREEN_ROWS           25
#define TEXT_MODE_COLS        80
#define BOTH_PAGES            1
#define SAVE_MODE             1
#define RESTORE_MODE          0
#define CYCLE_REVERSE         4

/* Fatal error codes passed to Error() */
#define ERR_GENERIC           0
#define ERR_OPEN              1
#define ERR_READ              2
#define ERR_OOM               3
#define ERR_WRITE             4
#define ERR_VIDEO             5
#define ERR_INTERNAL          6
#define ERR_MUSIC             7
#define ERR_CLOSE             8

/* Action VM opcode values (act_p->hdr.type, 16-bit signed int at +0x00) */
#define ACT_SCHEDULE          0x00
#define ACT_START_OBJ         0x01
#define ACT_INIT_OBJXY        0x02
#define ACT_PROMPT            0x03
#define ACT_BKGD_COLOR        0x04
#define ACT_INIT_OBJVXY       0x05
#define ACT_INIT_CARRY        0x06
#define ACT_INIT_HF_COORD     0x07
#define ACT_NEW_SCREEN        0x08
#define ACT_INIT_STATE        0x09
#define ACT_INIT_CYCLE        0x0A
#define ACT_TEST_STATE        0x0B
#define ACT_TEXT              0x0C
#define ACT_SWAP_IMAGES       0x0D
#define ACT_COND_SCR          0x0E
#define ACT_HOME_SET          0x0F
#define ACT_INIT_SEQ          0x10
#define ACT_SET_STATE_BITS    0x11
#define ACT_CLR_STATE_BITS    0x12
#define ACT_TEST_STATE_BITS   0x13
#define ACT_DEL_EVENTS        0x14
#define ACT_GAMEOVER          0x15
#define ACT_INIT_HERO_COORD   0x16
#define ACT_END_GAME          0x17
#define ACT_ADD_POINTS        0x18
#define ACT_COND_BOX          0x19
#define ACT_PLAY_TUNE         0x1A
#define ACT_ADD_OBJ_SCORE     0x1B
#define ACT_SUB_OBJ_SCORE     0x1C
#define ACT_COND_CARRY        0x1D
#define ACT_NULL              0xFF

/*
 * Explicit far room/overlay layer buffers (segment 0x0F19, 16,000 bytes total).
 * Accessed with CX = 0x1F40 (8000) and DX = 0x0F19 for .B / .O / .OB layers.
 */
extern unsigned char far g_far_layer_a[ROOM_LAYER_SIZE];
extern unsigned char far g_far_layer_b[ROOM_LAYER_SIZE];

/* ==========================================================================
 * Core Game Structures (16-bit QuickC 2.00 Small-Model Exact Offsets)
 * ========================================================================== */

/*
 * Animation sequence frame node (circular singly-linked list).
 * Size in 16-bit Small model: 18 bytes (0x12).
 */
typedef struct seq_s {
    unsigned char far *image_p;     /* 0x0000: 4-plane EGA sprite bitmap */
    unsigned char far *mask_p;      /* 0x0004: 1-plane transparency mask */
    unsigned int       bytes;       /* 0x0008: width in EGA bytes (px / 8) */
    unsigned int       lines;       /* 0x000A: height in scanlines */
    unsigned char      x1;          /* 0x000C: bounding box left X offset */
    unsigned char      x2;          /* 0x000D: bounding box right X offset */
    unsigned char      y1;          /* 0x000E: bounding box top Y offset */
    unsigned char      y2;          /* 0x000F: bounding box bottom Y offset */
    struct seq_s      *next_seq_p;  /* 0x0010: next frame in circular list */
} seq_t;

/*
 * Directional sequence list entry inside object_t (+0x0E).
 * Size in 16-bit Small model: 4 bytes (0x04).
 */
typedef struct seq_list_s {
    unsigned int       image_nbr;   /* 0x0000: number of frames in sequence */
    seq_t             *seq_p;       /* 0x0002: head of circular seq_t list */
} seq_list_t;

/*
 * Object-specific verb command record.
 * Size in 16-bit Small model: 14 bytes (0x0E).
 */
typedef struct cmd_s {
    char             **verb_p;      /* 0x0000: pointer to verb synonym list */
    char            ***req_p;       /* 0x0002: NULL-terminated required items */
    char              *req_txt;     /* 0x0004: message when missing req item */
    unsigned char      req_state;   /* 0x0006: required state (0xFF = any) */
    unsigned char      new_state;   /* 0x0007: new state after success */
    char              *state_txt;   /* 0x0008: message on wrong state */
    char              *done_txt;    /* 0x000A: message on success */
    int                act_index;   /* 0x000C: action list index */
} cmd_t;

/*
 * Background / room verb+noun response triple.
 * Size in 16-bit Small model: 6 bytes (0x06).
 */
typedef struct bg_cmd_s {
    char             **verb_p;      /* 0x0000: pointer to verb synonym list */
    char             **noun_p;      /* 0x0002: pointer to noun synonym list */
    char              *text;        /* 0x0004: response text */
} bg_cmd_t;

/*
 * Game object / sprite descriptor (53 entries at DGROUP:0x27C4).
 * Size in 16-bit Small model: 62 bytes (0x3E).
 */
typedef struct object_s {
    char             **noun_p;      /* 0x0000: pointer to noun synonym list */
    char              *desc_p;      /* 0x0002: description string for look */
    int                path_type;   /* 0x0004: PATH_* movement mode */
    char               vx;          /* 0x0006: max horizontal speed */
    char               vy;          /* 0x0007: max vertical speed */
    int                act_id;      /* 0x0008: proximity/collision action index */
    unsigned char      seq_number;  /* 0x000A: number of directional sequences */
    unsigned char      pad_0B;      /* 0x000B: alignment pad */
    seq_t             *curr_seq_p;  /* 0x000C: current animation frame */
    seq_list_t         seq_list[4]; /* 0x000E: 4 directional sequences (R,L,D,U) */
    int                cycling;     /* 0x001E: CYCLE_* animation/visibility */
    unsigned char      cycle_numb;  /* 0x0020: remaining cycle count */
    unsigned char      frame_int;   /* 0x0021: frame interval reload value */
    unsigned char      frame_timer; /* 0x0022: frame countdown timer */
    unsigned char      radius;      /* 0x0023: interaction proximity radius */
    unsigned char      screen;      /* 0x0024: room index (0..15, 0xFF=none) */
    unsigned char      pad_25;      /* 0x0025: alignment pad */
    int                x;           /* 0x0026: current X coordinate */
    int                y;           /* 0x0028: current Y coordinate */
    int                oldx;        /* 0x002A: previous X coordinate */
    int                oldy;        /* 0x002C: previous Y coordinate */
    char               vx_curr;     /* 0x002E: current X velocity */
    char               vy_curr;     /* 0x002F: current Y velocity */
    unsigned char      obj_value;   /* 0x0030: score points for this object */
    unsigned char      pad_31;      /* 0x0031: alignment pad */
    unsigned int       generic_cmd; /* 0x0032: GEN_LOOK | GEN_TAKE | GEN_DROP */
    cmd_t            **cmd_list;    /* 0x0034: NULL-terminated cmd_t* list */
    unsigned char      carried;     /* 0x0036: non-zero if carried by hero */
    unsigned char      state;       /* 0x0037: object puzzle state / bitmask */
    unsigned char      verb_only;   /* 0x0038: non-zero if callable w/o noun */
    unsigned char      pad_39;      /* 0x0039: alignment pad */
    int                priority;    /* 0x003A: PRI_* draw/collision layer */
    unsigned char      curr_seq;    /* 0x003C: serialized sequence index */
    unsigned char      curr_frame;  /* 0x003D: serialized frame index */
} object_t;

/*
 * Room hotspot / exit trigger entry (28 entries at DGROUP:0x3AC0).
 * Terminated by screen < 0. Size in 16-bit Small model: 12 bytes (0x0C).
 */
typedef struct hotspot_s {
    int                screen;      /* 0x0000: room index (< 0 = sentinel) */
    int                x1;          /* 0x0002: left X */
    int                y1;          /* 0x0004: top Y */
    int                x2;          /* 0x0006: right X */
    int                y2;          /* 0x0008: bottom Y */
    int                act_id;      /* 0x000A: action list pointer/index */
} hotspot_t;

/*
 * Timed event queue node (32 entries at DGROUP:0xCBBA).
 * Size in 16-bit Small model: 12 bytes (0x0C).
 */
/* Score point table entry (2 bytes per entry, array at DS:0x3C10) */
typedef struct point_s {
    unsigned char      val;         /* 0x00: points awarded */
    unsigned char      done;        /* 0x01: non-zero once awarded */
} POINT;

/* Forward declaration for Action VM union */
union act_u;
typedef union act_u ACT;

/* Action VM union (all 30 action record layouts used in Do_action) */
union act_u {
    struct { int type; int timer; } hdr;
    struct { int type; int timer; ACT **act_list; } a0;
    struct { int type; int timer; int obj; int cycling; int path_type; } a1;
    struct { int type; int timer; int obj; int x; int y; } a2;
    struct { int type; int timer; BYTE encoded; BYTE pad5; char *prompt;
             char *response; ACT **act_pass; ACT **act_fail; } a3;
    struct { int type; int timer; long color; } a4;
    struct { int type; int timer; int obj; int vx; int vy; } a5;
    struct { int type; int timer; int obj; BYTE carried; } a6;
    struct { int type; int timer; int obj; } a7;
    struct { int type; int timer; int screen; } a8;
    struct { int type; int timer; int obj; BYTE state; } a9;
    struct { int type; int timer; int obj; int cycle; BYTE vx_step; BYTE vy_step; } a10;
    struct { int type; int timer; int obj; BYTE state; BYTE pad7;
             ACT **act_pass; ACT **act_fail; } a11;
    struct { int type; int timer; char *text; } a12;
    struct { int type; int timer; int obj1; int obj2; } a13;
    struct { int type; int timer; int screen; ACT **act_pass; ACT **act_fail; } a14;
    struct { int type; int timer; int obj1; int obj2; signed char vx; signed char vy; } a15;
    struct { int type; int timer; int obj; int seq_idx; } a16;
    struct { int type; int timer; int obj; int mask; } a17;
    struct { int type; int timer; int obj; int mask; } a18;
    struct { int type; int timer; int obj; int mask; ACT **act_pass; ACT **act_fail; } a19;
    struct { int type; int timer; int act_type; } a20;
    struct { int type; int timer; } a21;
    struct { int type; int timer; int obj; } a22;
    struct { int type; int timer; } a23;
    struct { int type; int timer; int point_idx; } a24;
    struct { int type; int timer; int obj; int x1; int y1; int x2; int y2;
             ACT **act_pass; ACT **act_fail; } a25;
    struct { int type; int timer; char *tune_p; } a26;
    struct { int type; int timer; int obj; } a27;
    struct { int type; int timer; int obj; } a28;
    struct { int type; int timer; int obj; ACT **act_pass; ACT **act_fail; } a29;
};

typedef struct event_s {
    union act_u       *action;      /* 0x0000: action record pointer (ACT *) */
    unsigned char      local;       /* 0x0002: 1 if cleared on screen change */
    unsigned char      pad_03;      /* 0x0003: alignment pad */
    unsigned long      time;        /* 0x0004: target game tick time */
    struct event_s    *prev;        /* 0x0008: previous event in list */
    struct event_s    *next;        /* 0x000A: next event in list */
} event_t;

/*
 * HUGO.BSF 44-byte startup/license header (DGROUP:0xAA2E).
 * Size in 16-bit Small model: 44 bytes (0x2C).
 */
typedef struct bsf_hdr_s {
    unsigned char checksum;         /* +0x00 (0xAA2E): XOR checksum byte */
    char          registered;       /* +0x01 (0xAA2F): 0=Shareware, !=0=Registered */
    unsigned char reserved[8];      /* +0x02..+0x09 (0xAA30..0xAA37) */
    char          distributor[32];  /* +0x0A..+0x29 (0xAA38..0xAA57) */
    int           text_len;         /* +0x2A..+0x2B (0xAA58..0xAA59): banner length */
} bsf_hdr_t;

/* ==========================================================================
 * Canonical Cross-Unit Function Prototypes (unit0 .. unit4)
 * ========================================================================== */

/* --- unit0.c (0000:0010 .. 0000:2FDC): Core loop, parser, collision, UI --- */
extern void load_screen(int screen_num);                        /* 0000:0222 */
extern void redraw_command_line(void);                          /* 0000:02EA */
extern void handle_keyboard(void);                              /* 0000:0304 */
extern void move_hero(char key);                                /* 0000:0636 */
extern void parse_command(char *line);                          /* 0000:07CC */
extern void move_objects(void);                                 /* 0000:12C8 */
extern int  delta_x(int x1, int x2, int vx, int y);             /* 0000:17EC */
extern int  Delta_y(int x1, int x2, int dy, int y);             /* 0000:196A */
extern void Store_baseline(int x1, int x2, int y);              /* 0000:1A80 */
extern void Clear_baseline(int x1, int x2, int y);              /* 0000:1B28 */
extern void Display_list(void);                                 /* 0000:1C8C */
extern void Show_inventory(void);                               /* 0000:1F80 */
extern void Free_objects(void);                                 /* 0000:218E */
extern void Run_screen_actions(int screen_id);                  /* 0000:2268 */
extern void Set_screen(int screen_id);                          /* 0000:22B8 */
extern void Boundary_collision(object_t *obj);                  /* 0000:2314 */
extern void Init_screen_display(void);                          /* 0000:2486 */
extern void Calc_max_score(void);                               /* 0000:249C */
extern void Box(unsigned char wait_flag, char *fmt, ...);       /* 0000:255A */
extern void Open_box(int x, int y, int w, int h);               /* 0000:28E8 */
extern void Close_box(int x, int y, int w, int h);              /* 0000:2A06 */
extern void Out_char(int col, int row, int ch);                 /* 0000:2A4A */
extern void Center_text(int row, char *str);                    /* 0000:2A6C */
extern void Print_text(int col, int row, char *str);            /* 0000:2AA2 */
extern void Init_graphics(void);                                /* 0000:2AC4 */
extern void Restore_video_mode(void);                           /* 0000:2BDA */
extern void Draw_prompt(void);                                  /* 0000:2BE8 */
extern void Clear_command_line(void);                           /* 0000:2C44 */
extern void Text_out(unsigned char both_pages, char *fmt, ...); /* 0000:2C80 */
extern void Backspace_text(unsigned char both_pages);           /* 0000:2D40 */
extern void Draw_status_line(void);                             /* 0000:2DF0 */
extern void Show_help(void);                                    /* 0000:2E5E */
extern void Boss_screen(void);                                  /* 0000:2E6C */
extern void End_game(void);                                     /* 0000:2E8E */
extern void Error(int err_num, char *msg);                      /* 0000:2F2E */

/* --- unit1.c (0000:2FDE .. 0000:374C): EGA planar video engine --- */
extern void copy_ega_page(unsigned char src_page, unsigned char dst_page); /* 0000:2FDE */
extern void write_ega_scanline(int y, unsigned char *buf, int page);       /* 0000:3080 */
extern void write_ega_plane_line(int y, int plane, unsigned char *buf, int page); /* 0000:3204 */
extern void ega_set_write_mode1(void);                          /* 0000:3344 */
extern void ega_reset_mode(void);                               /* 0000:336C */
extern void erase_sprite(int x, int y, seq_t *seq);             /* 0000:33A0 */
extern void draw_sprite(int x, int y, seq_t *seq);              /* 0000:3404 */
extern void flip_ega_page(void);                                /* 0000:35B8 */
extern void save_screen_rect(int x, int y, int w, int h);       /* 0000:35CA */
extern void restore_screen_rect(int x, int y, int w, int h);    /* 0000:3682 */
extern void wait_vretrace(void);                                /* 0000:373A */

/* --- unit2.c (0000:374E .. 0000:5324): I/O, PCX, save/restore, intro --- */
extern void read_image(char *filename, object_t *obj);          /* 0000:374E */
extern void read_pcx_screen(char *filename);                    /* 0000:3E06 */
extern int  file_exists(char *filename);                        /* 0000:402A */
extern void read_overlay(char *filename, void *buf);            /* 0000:4060 */
extern void write_overlay(char *filename, void *buf);           /* 0000:40AA */
extern void save_game(char *filename, char *desc, int desc_len);/* 0000:40F4 */
extern void restore_game(char *filename, char *desc, int desc_len); /* 0000:428E */
extern void show_help_unit2(void);                              /* 0000:4456 */
extern void save_restore_menu(unsigned char is_save);           /* 0000:44E4 */
extern void init_playback(void);                                /* 0000:495A */
extern void close_playback(void);                               /* 0000:49AE */
extern int  playback_ready(void);                               /* 0000:49BA */
extern int  playback_getch(void);                               /* 0000:4A22 */
extern unsigned char checksum_exe(void);                        /* 0000:4A8E */
extern void print_bsf_banner(void);                             /* 0000:4B70 */
extern void read_bsf_header(void);                              /* 0000:4C54 */
extern void intro_screen(void);                                 /* 0000:4E8C */

/* --- mouse.c (0000:5326 .. 0000:53F0): INT 33h Mouse driver --- */
extern int  mouse_installed(void);                              /* 0000:5326 */
extern void mouse_reset(void);                                  /* 0000:5342 */
extern void mouse_status(int *x, int *y, int *buttons);         /* 0000:535C */
extern void mouse_set_pos(int x, int y);                        /* 0000:5394 */
extern void mouse_show(void);                                   /* 0000:53BE */
extern void mouse_hide(void);                                   /* 0000:53D8 */

/* --- sound.c (0000:53F2 .. 0000:5698): PC Speaker PIT/PPI & MML music --- */
extern void sound_init(void);                                   /* 0000:53F2 */
extern void speaker_on(void);                                   /* 0000:5402 */
extern void speaker_off(void);                                  /* 0000:541C */
extern void speaker_set_divisor(unsigned int divisor);          /* 0000:5436 */
extern void sound_click(void);                                  /* 0000:5460 */
extern void update_music(void);                                 /* 0000:5482 */

/* --- unit3.c (0000:569A .. 0000:6704): Event queue, action VM, timing --- */
extern void Init_queue(void);                                   /* 0000:569A */
extern void Insert_action_list(union act_u **act_list);         /* 0000:58AE */
extern void Do_events(void);                                    /* 0000:61F6 */
extern unsigned long Get_ticks(BYTE update_f);                  /* 0000:6240 */
extern void Sync_tick(void);                                    /* 0000:62F4 */
extern void Wait_tick(void);                                    /* 0000:6354 */
extern void Delay_ms(int ms);                                   /* 0000:63D6 */
extern void New_screen(int screen);                             /* 0000:64AC */
extern void Save_events(int fd);                                /* 0000:650C */
extern void Restore_events(int fd);                             /* 0000:657C */
extern void Restore_screen(int screen);                         /* 0000:661C */
extern void Swap_images(int obj1, int obj2);                    /* 0000:663A */

/* --- unit4.c (0000:6706 .. 0000:6887): Bit-scan & line input helpers --- */
extern int  First_bit(BYTE b);                                  /* 0000:6706 */
extern int  Last_bit(BYTE b);                                   /* 0000:6742 */
extern void Get_line(BYTE prompt_f, char *buf, int max_len);    /* 0000:6780 */

#endif /* HUGO_H */
