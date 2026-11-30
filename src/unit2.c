/*
 * unit2.c -- Translation Unit 2 (Game _TEXT 0000:374E .. 0000:5324)
 *
 * Original .OBJ module:
 *   0000:374E .. 0000:5324 : File I/O, PCX image/art loaders, save/restore,
 *                            playback/record, EXE/BSF check, intro/title
 *                            (ends with 0x00 inter-module pad at 0000:5325)
 *
 * Compiler target : Microsoft QuickC 2.00 / 2.01 Small-model (/AS /Gs /G0 /Od)
 *                   qcl /c /AS /Gs /G0 /Iinclude src\unit2.c
 *
 * All 20 functions in unit2 (0000:374E .. 0000:5324) decompiled cleanly.
 */

#include "hugo.h"
#include <fcntl.h>
#include <io.h>
#include <malloc.h>
#include <sys/types.h>
#include <sys/stat.h>

/* ============================================================================
 * Constants & Data Structures (16-bit QuickC Small Model)
 * ============================================================================ */

#define READ_BUF_SIZE       2500    /* 0x09C4: buffered PCX read chunk size */
#define PCX_HEADER_SIZE     128     /* 0x0080: ZSoft PCX header size */
#define PCX_MAGIC           0x0A    /* ZSoft PCX manufacturer byte */
#define PCX_RLE_MASK        0xC0    /* Top 2 bits indicate RLE count byte */
#define PCX_RLE_COUNT_MASK  0x3F    /* Lower 6 bits = repeat count */
#define SCREEN_LINES        200     /* 0x00C8: EGA 320x200 scanlines */
#define SCREEN_BYTES_PLANE  40      /* 0x0028: bytes per EGA bitplane per line */
#define SCREEN_LINE_BYTES   160     /* 0x00A0: 4 planes * 40 bytes */
#define NUM_SAVE_SLOTS      8       /* HHH0.sav .. HHH7.sav */
#define SAVE_DESC_LEN       27      /* 0x001B: 26 chars + NUL */
#define EXE_CHUNK_SIZE      0x0C00  /* 3072-byte EXE checksum read buffer */
#define BSF_HEADER_SIZE     0x2C    /* 44-byte encrypted HUGO.BSF header */

/* Key codes (KEY_ESC is defined in hugo.h) */
#define KEY_CR              0x0D
#define KEY_UP              0x48
#define KEY_DOWN            0x50

/* Copyright / XOR key used for HUGO.BSF header and banner decryption */
#define BSF_XOR_KEY "Copyright 1992, David P Gray, Gray Design Associates"
#define VERSION_STR (hdr.registered != 0 ? "2.0R" : "2.0S")

/* ZSoft PCX 128-byte file header */
typedef struct pcx_hdr_s {
    unsigned char mfctr;            /* +0x00: 0x0A = ZSoft PCX */
    unsigned char vers;             /* +0x01 */
    unsigned char enc;              /* +0x02 */
    unsigned char bpp;              /* +0x03 */
    int           xmin;             /* +0x04 */
    int           ymin;             /* +0x06 */
    int           xmax;             /* +0x08 */
    int           ymax;             /* +0x0A */
    int           hres;             /* +0x0C */
    int           vres;             /* +0x0E */
    unsigned char palette[48];      /* +0x10 */
    unsigned char reserved;         /* +0x40 */
    unsigned char planes;           /* +0x41 */
    unsigned int  bytes_per_line;   /* +0x42 */
    unsigned char pad[60];          /* +0x44..+0x7F */
} pcx_hdr_t;                        /* sizeof == 0x80 (128) */

/* Playback / record event entry (6 bytes at DGROUP:0x88BC) */
typedef struct playback_rec_s {
    int           key;              /* +0x00: key code from getch() */
    unsigned long time;             /* +0x02: game clock timestamp */
} playback_rec_t;                   /* sizeof == 0x06 (6) */

/* bsf_hdr_t is defined in hugo.h */

/* ============================================================================
 * External Game Globals (DGROUP)
 * ============================================================================ */

extern unsigned char  g_score;         /* DGROUP:0x0042 */
extern unsigned char  g_game_over;              /* DGROUP:0x0048 (init 0) */
extern unsigned char *g_screen_p;               /* DGROUP:0x27C0 */
extern unsigned char  g_hero_image;             /* DGROUP:0x27C2 */
extern object_t       g_objects[NUM_OBJECTS];   /* DGROUP:0x27C4 (3286 bytes) */
extern POINT          g_points[];               /* DGROUP:0x3C10 */
extern int            g_score_table_len;        /* DGROUP:0x3C24 (init 10) */

static playback_rec_t g_playback_rec;           /* DGROUP:0x88BC */
extern bsf_hdr_t      hdr;                    /* DGROUP:0xAA2E */
extern FILE          *playfp;            /* DGROUP:0xAC5C */
extern struct videoconfig vc;                 /* DGROUP:0xCBA4 */

/* ============================================================================
 * Unit 2 Module Globals (DGROUP:0x3E12 .. 0x3E39)
 * ============================================================================ */

unsigned char g_exe_checksum = 0x7B;            /* DGROUP:0x3E12 */

/* ============================================================================
 * Internal Forward Declarations (within unit2)
 * ============================================================================ */

void          set_title_font(int font_idx, int height, int width);
void          outgtext_centered(int y, char *text);
void          draw_diamond(int x, int y, int color1, int color2);

/* ============================================================================
 * 1. PCX Image / Background Loaders, Overlay I/O, Save/Restore & Help
 * ============================================================================ */

/* 0000:374E - sub_374E */
void read_image(char *filename, object_t *obj)
{
    int                handle;                  /* [bp - 0x002] */
    unsigned int       raw_size;                /* [bp - 0x004] */
    unsigned int       img_size;                /* [bp - 0x006] */
    unsigned int       count;                   /* [bp - 0x008] */
    unsigned int       col;                     /* [bp - 0x00A] */
    unsigned char      c;                       /* [bp - 0x00C] */
    unsigned char      run_val;                 /* [bp - 0x00E] */
    int                bit_pos;                 /* [bp - 0x010] */
    int                i;                       /* [bp - 0x012] */
    int                seq;                     /* [bp - 0x014] */
    int                frame;                   /* [bp - 0x016] */
    int                x_byte;                  /* [bp - 0x018] */
    int                plane;                   /* [bp - 0x01A] */
    int                x_pixels;                /* [bp - 0x01C] */
    int                x_bytes;                 /* [bp - 0x01E] */
    unsigned char      buf[READ_BUF_SIZE];      /* [bp - 0x9E2] */
    int                buf_idx;                 /* [bp - 0x9E4] */
    pcx_hdr_t          pcx_hdr;                 /* [bp - 0xA64] */
    seq_t             *seq_p;                   /* [bp - 0xA66] */
    unsigned char far *img_p;                   /* [bp - 0xA6A] */
    unsigned char far *mask_p;                  /* [bp - 0xA6E] */

    buf_idx = READ_BUF_SIZE;

    if (g_exe_checksum != 0) {
        printf("7");
        exit(7);
    }

    if (obj->seq_number == 0)
        return;

    handle = open(filename, O_RDONLY | O_BINARY);
    if (handle == -1)
        Error(ERR_OPEN, filename);

    for (seq = 0; (unsigned int)seq < obj->seq_number; seq++) {
        seq_p = NULL;
        for (frame = 0; frame < (int)obj->seq_list[seq].image_nbr; frame++) {
            /* Read 128-byte PCX header through 2500-byte read buffer */
            for (i = 0; i < PCX_HEADER_SIZE; i++) {
                if (buf_idx == READ_BUF_SIZE) {
                    buf_idx = 0;
                    read(handle, buf, READ_BUF_SIZE);
                }
                ((unsigned char *)&pcx_hdr)[i] = buf[buf_idx++];
            }

            if (pcx_hdr.mfctr != PCX_MAGIC)
                Error(ERR_READ, filename);

            if (seq_p == NULL) {
                if ((seq_p = (seq_t *)malloc(sizeof(seq_t))) == NULL)
                    Error(ERR_OOM, "Read_image");
                obj->seq_list[seq].seq_p = seq_p;
            } else {
                if ((seq_p->next_seq_p = (seq_t *)malloc(sizeof(seq_t))) == NULL)
                    Error(ERR_OOM, "Read_image");
                seq_p = seq_p->next_seq_p;
            }

            seq_p->bytes = pcx_hdr.bytes_per_line;
            seq_p->lines = pcx_hdr.ymax - pcx_hdr.ymin + 1;
            raw_size = seq_p->lines * seq_p->bytes;
            raw_size = raw_size << 2;

            x_pixels = pcx_hdr.xmax - pcx_hdr.xmin + 1;
            x_bytes = (x_pixels + 7) >> 3;
            img_size = (x_bytes * seq_p->lines) << 2;

            if ((img_p = (unsigned char far *)_fmalloc(img_size)) == NULL)
                Error(ERR_OOM, "Read_image");

            if ((mask_p = (unsigned char far *)_fmalloc(img_size >> 2)) == NULL)
                Error(ERR_OOM, "Read_image");

            seq_p->image_p = img_p;
            seq_p->mask_p = mask_p;

            count = 0;
            col = 0;
            do {
                if (buf_idx == READ_BUF_SIZE) {
                    buf_idx = 0;
                    read(handle, buf, READ_BUF_SIZE);
                }
                c = buf[buf_idx++];

                if ((c & PCX_RLE_MASK) == PCX_RLE_MASK) {
                    if (buf_idx == READ_BUF_SIZE) {
                        buf_idx = 0;
                        read(handle, buf, READ_BUF_SIZE);
                    }
                    run_val = buf[buf_idx++];
                    for (i = 0; (unsigned int)i < (unsigned int)(c & PCX_RLE_COUNT_MASK); i++) {
                        if ((unsigned int)(img_p - seq_p->image_p) < img_size)
                            *img_p = run_val;
                        count++;
                        if (col < (unsigned int)x_bytes)
                            img_p++;
                        if (++col == seq_p->bytes)
                            col = 0;
                    }
                } else {
                    if ((unsigned int)(img_p - seq_p->image_p) < img_size)
                        *img_p = c;
                    count++;
                    if (col < (unsigned int)x_bytes)
                        img_p++;
                    if (++col == seq_p->bytes)
                        col = 0;
                }
            } while (count < raw_size);

            img_p = seq_p->image_p;

            /* Mask unused right-edge bits if sprite width is not byte-aligned */
            if (x_pixels & 7) {
                for (i = x_bytes - 1; i < img_size; i += x_bytes)
                    img_p[i] &= (unsigned char)(0xFF << (8 - (x_pixels & 7)));
            }

            seq_p->bytes = x_bytes;

            /* Clear transparency mask buffer */
            for (i = 0; (unsigned int)i < (img_size >> 2); i++)
                mask_p[i] = 0;

            /* Initialize tight bounding box to inverted extrema */
            seq_p->x1 = (unsigned char)(seq_p->bytes << 3);
            seq_p->x2 = 0;
            seq_p->y1 = (unsigned char)seq_p->lines;
            seq_p->y2 = 0;

            /* Build 1-plane OR mask across all 4 EGA planes and compute tight bbox */
            for (i = 0; (unsigned int)i < seq_p->lines; i++) {
                for (x_byte = 0; (unsigned int)x_byte < seq_p->bytes; x_byte++) {
                    for (plane = 0; plane < EGA_NUM_PLANES; plane++) {
                        count = i * x_bytes + x_byte;
                        col = ((i << 2) * x_bytes)
                            + (plane * x_bytes)
                            + x_byte;
                        mask_p[count] |= img_p[col];
                    }

                    if (mask_p[count] != 0) {
                        if ((unsigned int)i < seq_p->y1)
                            seq_p->y1 = (unsigned char)i;
                        if ((unsigned int)i > seq_p->y2)
                            seq_p->y2 = (unsigned char)i;

                        if ((unsigned int)x_byte <= (seq_p->x1 >> 3)) {
                            bit_pos = First_bit(mask_p[count]);
                            if ((unsigned int)seq_p->x1 > (unsigned int)((x_byte << 3) + bit_pos))
                                seq_p->x1 = (unsigned char)((x_byte << 3) + bit_pos);
                        }
                        if ((unsigned int)x_byte >= (seq_p->x2 >> 3)) {
                            bit_pos = Last_bit(mask_p[count]);
                            if ((unsigned int)seq_p->x2 < (unsigned int)((x_byte << 3) + bit_pos))
                                seq_p->x2 = (unsigned char)((x_byte << 3) + bit_pos);
                        }
                    }
                }
            }

            /* Invert mask for EGA AND-blitting */
            for (i = 0; i <= count; i++)
                mask_p[i] = (unsigned char)(~mask_p[i]);
        }

        /* Close circular linked list for this animation sequence */
        seq_p->next_seq_p = obj->seq_list[seq].seq_p;
    }

    /* Select initial animation frame based on object cycle mode */
    switch (obj->cycling) {
    case 0:
    case 1:
    case 2:
    case 3:
        obj->curr_seq_p = obj->seq_list[0].seq_p;
        break;
    case CYCLE_REVERSE:
        obj->curr_seq_p = seq_p;
        break;
    }

    close(handle);
}

/* 0000:3E06 - sub_3E06 */
void read_pcx_screen(char *filename)
{
    int            handle;                      /* [bp - 0x002] */
    unsigned long  total_bytes;                 /* [bp - 0x006] */
    unsigned long  count;                       /* [bp - 0x00A] */
    int            unused_c;                    /* [bp - 0x00C] original unused stack slot */
    unsigned char  c;                           /* [bp - 0x00E] */
    unsigned char  run_val;                     /* [bp - 0x010] */
    int            i;                           /* [bp - 0x012] */
    int            unused_14;                   /* [bp - 0x014] original unused stack slot */
    int            lines;                       /* [bp - 0x016] */
    int            line_num;                    /* [bp - 0x018] */
    unsigned char  line_buf[SCREEN_LINE_BYTES]; /* [bp - 0x0B8] */
    unsigned char *line_p;                      /* [bp - 0x0BA] */
    unsigned char  buf[READ_BUF_SIZE];          /* [bp - 0xA7E] */
    int            buf_idx;                     /* [bp - 0xA80] */
    pcx_hdr_t      pcx_hdr;                     /* [bp - 0xB00] */

    buf_idx = READ_BUF_SIZE;

    handle = open(filename, O_RDONLY | O_BINARY);
    if (handle == -1)
        Error(ERR_OPEN, filename);

    for (i = 0; i < PCX_HEADER_SIZE; i++) {
        if (buf_idx == READ_BUF_SIZE) {
            buf_idx = 0;
            read(handle, buf, READ_BUF_SIZE);
        }
        ((unsigned char *)&pcx_hdr)[i] = buf[buf_idx++];
    }

    if (pcx_hdr.mfctr != PCX_MAGIC)
        Error(ERR_READ, filename);

    lines = SCREEN_LINES;
    total_bytes = ((long)lines * (long)SCREEN_BYTES_PLANE) << 2;
    count = 0;
    unused_c = 0;
    line_p = line_buf;
    line_num = 0;

    do {
        if (buf_idx == READ_BUF_SIZE) {
            buf_idx = 0;
            read(handle, buf, READ_BUF_SIZE);
        }
        c = buf[buf_idx++];

        if ((c & PCX_RLE_MASK) == PCX_RLE_MASK) {
            if (buf_idx == READ_BUF_SIZE) {
                buf_idx = 0;
                read(handle, buf, READ_BUF_SIZE);
            }
            run_val = buf[buf_idx++];
            for (i = 0; (unsigned int)i < (unsigned int)(c & PCX_RLE_COUNT_MASK); i++) {
                count++;
                *line_p++ = run_val;
                if (line_p - line_buf == SCREEN_LINE_BYTES) {
                    line_p = line_buf;
                    write_ega_scanline(line_num++, line_buf, 0);
                }
            }
        } else {
            count++;
            *line_p++ = c;
            if (line_p - line_buf == SCREEN_LINE_BYTES) {
                line_p = line_buf;
                write_ega_scanline(line_num++, line_buf, 0);
            }
        }
    } while (count < total_bytes);

    close(handle);
    copy_ega_page(0, 1);
    copy_ega_page(0, PAGE_BACKUP);
}

/* 0000:402A - sub_402A (dead/uncalled in retail HHH.EXE; preserved for byte match) */
int file_exists(char *filename)
{
    int handle;

    if ((handle = open(filename, O_RDONLY | O_BINARY)) != -1)
        close(handle);
    return (handle != -1);
}

/* 0000:4060 - sub_4060 */
void read_overlay(char *filename, void *buf)
{
    int handle;

    if ((handle = open(filename, O_RDWR | O_CREAT | O_BINARY, S_IWRITE)) == -1)
        Error(ERR_OPEN, filename);
    read(handle, buf, ROOM_LAYER_SIZE);
    close(handle);
}

/* 0000:40AA - sub_40AA (dead/uncalled in retail HHH.EXE; preserved for byte match) */
void write_overlay(char *filename, void *buf)
{
    int handle;

    if ((handle = open(filename, O_WRONLY | O_TRUNC | O_BINARY, S_IWRITE)) == -1)
        Error(ERR_OPEN, filename);
    write(handle, buf, ROOM_LAYER_SIZE);
    close(handle);
}

/* 0000:40F4 - sub_40F4 */
void save_game(char *filename, char *desc, int desc_len)
{
    int           handle;       /* [bp - 0x02] */
    int           i;            /* [bp - 0x04] */
    int           seq;          /* [bp - 0x06] */
    int           frame;        /* [bp - 0x08] */
    object_t     *obj;          /* [bp - 0x0A] */
    seq_t        *seq_p;        /* [bp - 0x0C] */
    unsigned char found;        /* [bp - 0x0E] */

    if ((handle = open(filename, O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, S_IWRITE)) == -1)
        Error(ERR_OPEN, filename);

    write(handle, VERSION_STR, strlen(VERSION_STR));
    write(handle, desc, desc_len);

    /* Convert each object's curr_seq_p pointer into (curr_seq, curr_frame) indices */
    for (i = 0; i < NUM_OBJECTS; i++) {
        obj = &g_objects[i];
        for (seq = 0, found = 0; !found && (unsigned int)seq < obj->seq_number; seq++) {
            seq_p = obj->seq_list[seq].seq_p;
            for (frame = 0; !found && frame < (int)obj->seq_list[seq].image_nbr; frame++) {
                if (obj->curr_seq_p == seq_p) {
                    found = 1;
                    obj->curr_seq = (unsigned char)seq;
                    obj->curr_frame = (unsigned char)frame;
                } else {
                    seq_p = seq_p->next_seq_p;
                }
            }
        }
    }

    write(handle, g_objects, sizeof(g_objects));
    write(handle, &g_hero_image, sizeof(g_hero_image));
    write(handle, &g_score, sizeof(g_score));
    write(handle, g_points, g_score_table_len * sizeof(POINT));
    Save_events(handle);
    close(handle);
}

/* 0000:428E - sub_428E */
void restore_game(char *filename, char *desc, int desc_len)
{
    int           handle;       /* [bp - 0x02] */
    int           i;            /* [bp - 0x04] */
    int           frame;        /* [bp - 0x06] */
    object_t     *obj;          /* [bp - 0x08] */
    seq_t        *seq_p;        /* [bp - 0x0A] */
    seq_list_t    saved_seqs[NUM_SEQ_DIRS]; /* [bp - 0x1A] (16 bytes) */

    if ((handle = open(filename, O_RDONLY | O_BINARY)) == -1)
        Error(ERR_OPEN, filename);

    read(handle, desc, strlen(VERSION_STR));
    read(handle, desc, desc_len);

    /* Restore default hero sequence pointers before overwriting g_objects */
    if (g_hero_image != 0)
        Swap_images(0, g_hero_image);

    for (i = 0; i < NUM_OBJECTS; i++) {
        obj = &g_objects[i];
        memcpy(saved_seqs, obj->seq_list, sizeof(saved_seqs));
        read(handle, obj, sizeof(object_t));
        memcpy(obj->seq_list, saved_seqs, sizeof(saved_seqs));
    }

    read(handle, &g_hero_image, sizeof(g_hero_image));
    read(handle, &g_score, sizeof(g_score));
    read(handle, g_points, g_score_table_len * sizeof(POINT));

    /* Reconstruct curr_seq_p pointers from serialized (curr_seq, curr_frame) */
    for (i = 0; i < NUM_OBJECTS; i++) {
        obj = &g_objects[i];
        seq_p = obj->seq_list[obj->curr_seq].seq_p;
        for (frame = 0; (unsigned int)frame < obj->curr_frame; frame++)
            seq_p = seq_p->next_seq_p;
        obj->curr_seq_p = seq_p;
    }

    if ((i = (int)g_hero_image) != 0)
        Swap_images(0, g_hero_image);
    g_hero_image = (unsigned char)i;

    Restore_events(handle);
    close(handle);
    Restore_screen(*g_screen_p);
}

/* 0000:4456 - sub_4456 */
void show_help_unit2(void)
{
    int   handle;               /* [bp - 0x002] */
    char  buf[1024];            /* [bp - 0x402] */
    char *p;                    /* [bp - 0x404] */

    if ((handle = open("help.dat", O_RDONLY)) == -1)
        Error(ERR_OPEN, "help.dat");

    while (!eof(handle)) {
        p = buf;
        do {
            read(handle, p, 1);
        } while (*p++ != '#');
        *(p - 2) = '\0';
        Box(0, buf);
        read(handle, p, 1);
    }

    close(handle);
}

/* 0000:44E4 - sub_44E4 */
void save_restore_menu(unsigned char is_save)
{
    char          fname[12];                        /* [bp - 0x00C] */
    char          buf[80];                          /* [bp - 0x05C] */
    char          key;                              /* [bp - 0x05E] */
    char         *mode_str[2];                      /* [bp - 0x062] */
    char          desc[NUM_SAVE_SLOTS][SAVE_DESC_LEN]; /* [bp - 0x13A] */
    unsigned char valid[NUM_SAVE_SLOTS];            /* [bp - 0x142] */
    unsigned char any_valid;                        /* [bp - 0x144] */
    int           handle;                           /* [bp - 0x146] */
    int           i;                                /* [bp - 0x148] */
    int           slot;                             /* [bp - 0x14A] */

    /* Original quirk: mode_str is populated from init_mode_str and never read;
     * preserved to keep _DATA strings ("restore"/"save") and stack frame identical. */
    static char *init_mode_str[2] = { "restore", "save" }; /* DGROUP:0x3E14 */
    memcpy(mode_str, init_mode_str, sizeof(mode_str));

    any_valid = 0;
    Open_box(6, 4, 30, 15);

    /* Probe all 8 save slots HHH0.sav .. HHH7.sav */
    for (i = 0; i < NUM_SAVE_SLOTS; i++) {
        valid[i] = 0;
        desc[i][0] = '\0';
        sprintf(fname, "HHH%d.sav", i);
        if ((handle = open(fname, O_RDONLY)) != -1) {
            read(handle, buf, strlen(VERSION_STR));
            if (strncmp(buf, VERSION_STR, strlen(VERSION_STR)) == 0) {
                read(handle, desc[i], SAVE_DESC_LEN);
                valid[i] = 1;
                any_valid = 1;
            }
            close(handle);
        }
    }

    if (!is_save && !any_valid) {
        Close_box(6, 4, 30, 15);
        Box(0, "No games to restore!");
        return;
    }

    if (is_save)
        Center_text(5, "Select a slot to SAVE game");
    else
        Center_text(5, "Select a game to RESTORE  ");
    Center_text(6, "by using the up/down arrow");
    Center_text(7, "keys, then hit return.    ");

    for (i = 0; i < NUM_SAVE_SLOTS; i++) {
        if (strlen(desc[i]) != 0)
            strcpy(buf, desc[i]);
        else
            strcpy(buf, "..........................");
        Print_text(9, i + 9, buf);
    }

    slot = 0;
    /* Original quirk: pre-increment + self-assignment (UB in strict C); preserved for QuickC codegen */
    while (!is_save && !valid[slot])
        slot = (++slot) % NUM_SAVE_SLOTS;

    /* Arrow-key slot selection loop */
    do {
        Out_char(7, slot + 9, CHAR_CURSOR_ARROW); /* Right-pointing arrow cursor */
        key = (char)getch();
        if (key == 0) {
            key = (char)getch();
            Out_char(7, slot + 9, ' ');
            switch (key) {
            case KEY_UP:
                slot--;
                break;
            case KEY_DOWN:
                slot++;
                break;
            }
            if (slot < 0)
                slot = NUM_SAVE_SLOTS - 1;
            slot %= NUM_SAVE_SLOTS;
            /* Original quirk: pre-increment + self-assignment; preserved for QuickC codegen */
            while (!is_save && !valid[slot])
                slot = (++slot) % NUM_SAVE_SLOTS;
        }
        if (key == KEY_ESC) {
            Close_box(6, 4, 30, 15);
            return;
        }
    } while (key != KEY_CR);

    sprintf(fname, "HHH%d.sav", slot);

    if (is_save) {
        for (i = 5; i < 8; i++)
            Print_text(7, i, "                          ");

        Center_text(5, "Enter a description for");
        if (!valid[slot])
            Center_text(6, "this game:");
        else
            Center_text(6, "this game or hit return");

        /* Blink cursor until user presses a key */
        do {
            Out_char(7, slot + 9, ' ');
            Delay_ms(100);
            Out_char(7, slot + 9, CHAR_CURSOR_ARROW);
            Delay_ms(100);
        } while (!kbhit());

        key = (char)getch();
        if (key != KEY_CR) {
            ungetch(key);
            Print_text(9, slot + 9, "                          ");
            Out_char(8, slot + 9, ' ');
            Get_line(0, desc[slot], SAVE_DESC_LEN - 1);
        }

        Close_box(6, 4, 30, 15);
        save_game(fname, desc[slot], SAVE_DESC_LEN);
    } else {
        Close_box(6, 4, 30, 15);
        restore_game(fname, desc[slot], SAVE_DESC_LEN);
        g_game_over = 0;
    }
}

/* ============================================================================
 * 2. Playback / Recording Engine
 * ============================================================================ */

static int    g_unit2_pad[2] = { 0, 0 };        /* DGROUP:0x3E18..3E1B (original _DATA pad) */
unsigned char g_playback_mode = 0;              /* DGROUP:0x3E1C */
unsigned char g_record_mode = 0;                /* DGROUP:0x3E1E (dead/always 0 in retail) */

/* 0000:495A - sub_495A */
void init_playback(void)
{
    if (g_playback_mode) {
        if ((playfp = fopen("playback.dat", "rb")) == NULL)
            Error(ERR_OPEN, "playback.dat");
    } else if (g_record_mode) {
        playfp = fopen("playback.dat", "wb");
    }
    g_playback_rec.time = 0;
}

/* 0000:49AE - sub_49AE */
void close_playback(void)
{
    fclose(playfp);
}

/* 0000:49BA - sub_49BA */
int playback_ready(void)
{
    if (g_playback_rec.time != 0) {
        return (g_playback_rec.time <= Get_ticks(0));
    } else {
        fread(&g_playback_rec, sizeof(g_playback_rec), 1, playfp);
        return (g_playback_rec.time <= Get_ticks(0));
    }
}

/* 0000:4A22 - sub_4A22 */
int playback_getch(void)
{
    if (g_playback_mode) {
        if (!(unsigned char)playback_ready())
            fread(&g_playback_rec, sizeof(g_playback_rec), 1, playfp);
        g_playback_rec.time = 0;
    } else if (g_record_mode) {
        g_playback_rec.key = getch();
        g_playback_rec.time = Get_ticks(0);
        fwrite(&g_playback_rec, sizeof(g_playback_rec), 1, playfp);
    }
    return g_playback_rec.key;
}

/* ============================================================================
 * 3. Executable Checksum & HUGO.BSF Startup/License File
 * ============================================================================ */

/* 0000:4A8E - sub_4A8E */
unsigned char checksum_exe(void)
{
    char *buf;                  /* [bp - 0x02] */
    char *p;                    /* [bp - 0x04] */
    int   handle;               /* [bp - 0x06] */
    int   nread;                /* [bp - 0x08] */

    handle = open("HHH.EXE", O_RDONLY | O_BINARY);
    if (handle == -1)
        return 1;

    if ((buf = (char *)alloca(EXE_CHUNK_SIZE)) == NULL) {
        printf("Alloca failed\n");
        exit(1);
    }

    do {
        p = buf;
        nread = read(handle, p, EXE_CHUNK_SIZE);
        while (nread--)
            g_exe_checksum ^= (unsigned char)*p++;
    } while (!eof(handle));

    close(handle);

    p = VERSION_STR;
    /* Original quirk: reads the NUL terminator p[strlen(VERSION_STR)] (always 0); preserved */
    nread = (int)g_exe_checksum + (int)p[strlen(VERSION_STR)];
    return (unsigned char)(nread & 0xFF);
}

/* 0000:4B70 - sub_4B70 */
void print_bsf_banner(void)
{
    int   handle;               /* [bp - 0x02] */
    int   i;                    /* [bp - 0x04] */
    char *buf;                  /* [bp - 0x06] */

    handle = open("HUGO.BSF", O_RDONLY | O_BINARY);
    if (handle == -1)
        Error(ERR_OPEN, "HUGO.BSF");

    buf = (char *)alloca(hdr.text_len + 1);
    if (buf != NULL) {
        lseek(handle, (long)BSF_HEADER_SIZE, SEEK_SET);
        if (read(handle, buf, hdr.text_len) != hdr.text_len)
            Error(ERR_OPEN, "HUGO.BSF");

        for (i = 0; i < hdr.text_len; i++)
            buf[i] ^= BSF_XOR_KEY[i % (int)strlen(BSF_XOR_KEY)];

        buf[i] = '\0';
        /* Original quirk: passes decrypted banner directly as printf format string; preserved */
        printf(buf);
        printf("\n");
    }

    close(handle);
}

/* 0000:4C54 - sub_4C54 */
void read_bsf_header(void)
{
    unsigned char csum;         /* [bp - 0x02] */
    char         *p;            /* [bp - 0x04] */
    int           handle;       /* [bp - 0x06] */
    int           i;            /* [bp - 0x08] */

    handle = open("HUGO.BSF", O_RDONLY | O_BINARY);
    if (handle == -1)
        Error(ERR_OPEN, "HUGO.BSF");

    if (read(handle, &hdr, BSF_HEADER_SIZE) != BSF_HEADER_SIZE)
        Error(ERR_OPEN, "HUGO.BSF");

    p = (char *)&hdr;
    for (i = 0, csum = 0; i < BSF_HEADER_SIZE; i++) {
        csum ^= (unsigned char)p[i];
        p[i] ^= BSF_XOR_KEY[i % (int)strlen(BSF_XOR_KEY)];
    }

    close(handle);

    if (csum != 0)
        Error(ERR_GENERIC, "Program startup file invalid");
}

/* ============================================================================
 * 4. Intro / Title Screen & GRAPHICS.LIB Font Helpers
 * ============================================================================ */

/* Dead/unreferenced in retail HHH.EXE; preserved for _DATA layout at DGROUP:0x3E20 */
static char *g_font_names_cap[6] = {            /* DGROUP:0x3E20 */
    "Courier",
    "Helvetica",
    "Times Roman",
    "Modern",
    "Script",
    "Roman"
};

static char *g_font_names[6] = {                /* DGROUP:0x3E2C */
    "courier",
    "helv",
    "tms rmn",
    "modern",
    "script",
    "roman"
};

static int g_intro_step = 0;                    /* DGROUP:0x3E38 */

/* 0000:4D16 - sub_4D16 */
void set_title_font(int font_idx, int height, int width)
{
    char opt[20];               /* [bp - 0x14] */

    sprintf(opt, "t'%s'h%dw%db", g_font_names[font_idx], height, width);
    _setfont(opt);
}

/* 0000:4D4E - sub_4D4E */
void outgtext_centered(int y, char *text)
{
    int x;                      /* [bp - 0x02] */
    int center_x;               /* [bp - 0x04] */

    center_x = vc.numxpixels / 2;
    x = center_x - _getgtextextent(text) / 2;
    _moveto(x, y);
    _outgtext(text);
}

/* 0000:4D9E - sub_4D9E */
void draw_diamond(int x, int y, int color1, int color2)
{
    _setcolor(color1);
    _moveto(x, y + 23);
    _lineto(x + 23, y);
    _lineto(x + 23, y + 46);
    _lineto(x, y + 23);
    _floodfill(x + 21, y + 24, color1);

    _setcolor(color2);
    _moveto(x + 47, y + 23);
    _lineto(x + 24, y);
    _lineto(x + 24, y + 46);
    _lineto(x + 47, y + 23);
    _floodfill(x + 27, y + 24, color2);
}

/* 0000:4E8C - sub_4E8C */
void intro_screen(void)
{
    char buf[80];               /* [bp - 0x50] */

    switch (g_intro_step++) {
    case 0:
        if (_registerfonts("*.fon") <= 0)
            Error(ERR_CLOSE, "Register fonts");
        _getvideoconfig(&vc);
        _setcolor(COLOR_MAGENTA);
        _rectangle(_GFILLINTERIOR, 0, 0, 319, 199);
        _setcolor(COLOR_BLACK);
        _rectangle(_GFILLINTERIOR, 10, 10, 309, 189);
        break;

    case 1:
        draw_diamond(20, 92, COLOR_LMAGENTA, COLOR_MAGENTA);
        draw_diamond(250, 92, COLOR_LMAGENTA, COLOR_MAGENTA);
        _setcolor(COLOR_LMAGENTA);
        set_title_font(FONT_TMS_RMN, 10, 5);
        if (hdr.registered)
            strcpy(buf, "Registered Version ");
        else
            strcpy(buf, "Shareware Version ");
        strcat(buf, VERSION_STR);
        outgtext_centered(163, buf);
        outgtext_centered(176, "Copyright 1990-1992 David P Gray, All Rights Reserved.");
        sprintf(buf, "Distributed by %s.", hdr.distributor);
        _setcolor(COLOR_MAGENTA);
        if (strcmpi(hdr.distributor, "David P. Gray") != 0)
            outgtext_centered(75, buf);
        set_title_font(FONT_SCRIPT, 24, 16);
        outgtext_centered(20, "Hugo's");
        _setcolor(COLOR_LMAGENTA);
        set_title_font(FONT_TMS_RMN, 30, 24);
        outgtext_centered(50, "House of Horrors !");
        break;

    case 2:
        _setcolor(COLOR_BLACK);
        _rectangle(_GFILLINTERIOR, 82, 92, 237, 138);
        set_title_font(FONT_TMS_RMN, 16, 9);
        _setcolor(COLOR_MAGENTA);
        outgtext_centered(95, "S t a r r i n g :");
        break;

    case 3:
        set_title_font(FONT_TMS_RMN, 20, 9);
        _setcolor(COLOR_LMAGENTA);
        outgtext_centered(115, "Hugo !");
        break;

    case 4:
        _setcolor(COLOR_BLACK);
        _rectangle(_GFILLINTERIOR, 82, 92, 237, 138);
        set_title_font(FONT_TMS_RMN, 16, 9);
        _setcolor(COLOR_MAGENTA);
        outgtext_centered(95, "P r o d u c e d  b y :");
        break;

    case 5:
        set_title_font(FONT_TMS_RMN, 16, 9);
        _setcolor(COLOR_LMAGENTA);
        outgtext_centered(115, "David P Gray !");
        break;

    case 6:
        _setcolor(COLOR_BLACK);
        _rectangle(_GFILLINTERIOR, 82, 92, 237, 138);
        set_title_font(FONT_TMS_RMN, 16, 9);
        _setcolor(COLOR_MAGENTA);
        outgtext_centered(95, "D i r e c t e d   b y :");
        break;

    case 7:
        set_title_font(FONT_TMS_RMN, 16, 9);
        _setcolor(COLOR_LMAGENTA);
        outgtext_centered(115, "David P Gray !");
        break;

    case 8:
        _setcolor(COLOR_BLACK);
        _rectangle(_GFILLINTERIOR, 82, 92, 237, 138);
        set_title_font(FONT_TMS_RMN, 16, 9);
        _setcolor(COLOR_MAGENTA);
        outgtext_centered(95, "M u s i c   b y :");
        break;

    case 9:
        set_title_font(FONT_TMS_RMN, 16, 9);
        _setcolor(COLOR_LMAGENTA);
        outgtext_centered(115, "David P Gray !");
        break;

    case 10:
        _setcolor(COLOR_BLACK);
        _rectangle(_GFILLINTERIOR, 82, 92, 237, 138);
        set_title_font(FONT_TMS_RMN, 20, 14);
        _setcolor(COLOR_LMAGENTA);
        outgtext_centered(100, "E n j o y !");
        _unregisterfonts();
        break;
    }
}
