/*
 * unit0.c -- Translation Unit 0 (Game _TEXT 0000:0010 .. 0000:2FDC)
 *
 * Hugo's House of Horrors v2.0 (1990-1992, David P. Gray)
 * Target compiler : Microsoft QuickC 2.00 / 2.01 (/AS /Gs /G0 /Od)
 * Memory model    : 16-bit Small model (int=16-bit, near ptr=16-bit, far ptr=32-bit)
 *
 * Contains all 55 functions in unit0 in exact address order (0000:0010 .. 0000:2FDC):
 *   0000:0010 .. 0000:17EC : main, args, init, room/object loading, keyboard/parser,
 *                            inventory commands, AI movement, horizontal collision (21 funcs)
 *   0000:196A .. 0000:2F2E : vertical collision, baseline, display list, inventory UI,
 *                            teardown, room actions, hotspots, scoring, SIGINT,
 *                            dialog box, text/video UI, exit & error handling (34 funcs)
 */

#include "hugo.h"
#include <ctype.h>
#include <signal.h>
#include <stdarg.h>

#if defined(MSDOS) || defined(_QC) || (defined(_MSC_VER) && _MSC_VER < 800)
#include <direct.h>
#endif

/* ==========================================================================
 * Constants & Enumerations
 * ========================================================================== */

#define MAX_LINE_LEN        38      /* 0x26 max characters in command buffer */
#define ROW_BYTES           40      /* 0x28 bytes per 320px 1bpp boundary row */
#define SCREEN_COLS         40      /* 0x28 text columns (320px / 8) */
#define SCREEN_HEIGHT_PX    200     /* 0xC8 EGA mode 0x0D pixel height */

/* Object path_type values */
#define PATH_USER           0
#define PATH_AUTO           1
#define PATH_CHASE          2
#define PATH_WANDER         3

/* Object cycling states (CYCLE_REVERSE == 4 is in hugo.h) */
#define CYCLE_INVISIBLE     0
#define CYCLE_ALMOST_INVIS  1
#define CYCLE_NOT_CYCLING   2
#define CYCLE_CYCLING       3

/* Object priority modes */
#define PRI_FOREGROUND      0
#define PRI_BACKGROUND      1
#define PRI_FLOATING        2

/* Generic command bitmask flags (obj->generic_cmd) */
#define GEN_LOOK            0x0001
#define GEN_TAKE            0x0002
#define GEN_DROP            0x0004

/* Extended PC keyboard scan codes */
#define KEY_F1              0x3B
#define KEY_F2              0x3C
#define KEY_F3              0x3D
#define KEY_F4              0x3E
#define KEY_F5              0x3F
#define KEY_F6              0x40
#define KEY_F9              0x43
#define KEY_HOME            0x47
#define KEY_UP              0x48
#define KEY_PGUP            0x49
#define KEY_LEFT            0x4B
#define KEY_RIGHT           0x4D
#define KEY_END             0x4F
#define KEY_DOWN            0x50
#define KEY_PGDN            0x51

/* ==========================================================================
 * External Globals (DGROUP & FAR_BSS)
 * ========================================================================== */

unsigned char           g_score = 0;            /* DS:0x0042 */
unsigned char           g_max_score = 0;        /* DS:0x0044 */
unsigned char           g_sound_on = 1;         /* DS:0x0046 (init 1) */
unsigned char           g_game_over = 0;        /* DS:0x0048 */
char                    g_cmd_line[40] = { 0 }; /* DS:0x004A */
int                     g_line_len = 0;         /* DS:0x0072 */
char                    g_hero_dir = 0;         /* DS:0x0074 */

extern char           **g_nouns[];              /* DS:0x0236 */
extern char            *g_take_verbs[];         /* DS:0x02E6 ("take") */
extern char            *g_drop_verbs[];         /* DS:0x02F2 ("drop") */
extern char            *g_look_verbs[];         /* DS:0x0330 ("look") */
extern char           **g_verbs[];              /* DS:0x03DE */

extern object_t        *g_hero;                 /* DS:0x27BE (&g_objects[0]) */
extern unsigned char   *g_screen_p;             /* DS:0x27C0 (&g_objects[0].screen) */
extern object_t         g_objects[];            /* DS:0x27C4 */

extern char            *g_screen_names[];       /* DS:0x349A */
extern int            **g_screen_acts[];        /* DS:0x34FE */
extern bg_cmd_t         g_global_cmds[];        /* DS:0x367A */
extern bg_cmd_t        *g_room_cmds[];          /* DS:0x3AA0 */
extern hotspot_t        g_hotspots[];           /* DS:0x3AC0 */
extern POINT            g_points[];             /* DS:0x3C10 */
extern int              g_score_table_len;      /* DS:0x3C24 */

extern char            *g_tune_p;               /* DS:0x3DF6 */
extern int              g_active_page;          /* DS:0x3DF8 */
extern int              g_cursor_saved_color;   /* DS:0x3DFA */
extern unsigned char    g_exe_checksum;       /* DS:0x3E12 */
extern unsigned char    g_playback_mode;             /* DS:0x3E1C */
extern unsigned char    g_record_mode;               /* DS:0x3E1E */

static char             g_last_key;             /* DS:0x88B2 */
static int              g_prev_vx;              /* DS:0x88B4 */
static int              g_prev_vy;              /* DS:0x88B6 */
static int              g_cursor_x;             /* DS:0x88B8 */
static int              g_cursor_y;             /* DS:0x88BA */
extern unsigned char    ovlbase[8000];        /* DS:0x8AEE */
extern bsf_hdr_t        hdr;                  /* DS:0xAA2E */
#define g_playback_arg_flag (hdr.registered)  /* DS:0xAA2F */
#define g_playback_switch   ((char *)hdr.reserved) /* DS:0xAA30 */
#define g_distributor       (hdr.distributor) /* DS:0xAA38 */
extern unsigned char    ovlobj[8000];         /* DS:0xAC5E */

/* FAR_BSS (segment 0x0F19): 8000-byte 1bpp room & object boundary bitmaps */
#define g_boundary      g_far_layer_a           /* 0F19:0000 */
#define g_objbound      g_far_layer_b           /* 0F19:1F40 */

/* ==========================================================================
 * Forward Declarations for Internal unit0.c Functions
 * ========================================================================== */

void            parse_args(int argc, char *argv[]);
void            init_game(int argc, char *argv[]);
void            load_objects(void);
void            load_screen(int screen_num);
void            redraw_command_line(void);
void            handle_keyboard(void);
void            move_hero(char key);
void            parse_command(char *line);
unsigned char   check_room_cmd(char *noun, char *verb, bg_cmd_t *cmd_tbl);
unsigned char   check_bg_cmd(unsigned char exact, char *noun, char *verb, bg_cmd_t *cmd_tbl);
unsigned char   is_object_near(char *verb, char *noun, object_t *obj, char *far_buf);
char           *find_next_noun(char *prev_noun, char *line);
char           *find_verb(char *line);
void            take_object(object_t *obj);
void            drop_object(object_t *obj);
unsigned char   do_generic_cmd(char *verb, object_t *obj);
unsigned char   is_carrying(char *name);
unsigned char   do_object_cmd(char *verb, object_t *obj);
void            move_objects(void);
int             delta_x(int x1, int x2, int vx, int y);
int             Delta_y(int x1, int x2, int dy, int y);
void            Store_baseline(int x1, int x2, int y);
void            Clear_baseline(int x1, int x2, int y);
int             Compare_objects(unsigned char *a, unsigned char *b);
void            Display_list(void);
void            Show_inventory(void);
void            Free_objects(void);
void            Run_screen_actions(int screen_id);
void            Set_screen(int screen_id);
void            Boundary_collision(object_t *obj);
void            Init_screen_display(void);
void            Calc_max_score(void);
void            Sig_int_handler(int sig);
void            Box(unsigned char wait_flag, char *fmt, ...);
void            Open_box(int x, int y, int w, int h);
void            Close_box(int x, int y, int w, int h);
void            Out_char(int col, int row, int c);
void            Center_text(int row, char *str);
void            Print_text(int col, int row, char *str);
void            Init_graphics(void);
void            Plot_red_pixel(int x, int y);
void            Restore_pixel(int x, int y);
void            Move_cursor_pixel(int x, int y, unsigned char force);
void            Restore_video_mode(void);
void            Draw_prompt(void);
void            Clear_command_line(void);
void            Text_out(unsigned char both_pages, char *fmt, ...);
void            Backspace_text(unsigned char both_pages);
int             Shift_pressed(void);
void            Draw_status_line(void);
void            Show_help(void);
void            Boss_screen(void);
void            End_game(void);
void            Error(int err_num, char *msg);

/* ==========================================================================
 * Functions (0000:0010 .. 0000:2FDC)
 * ========================================================================== */

/* 0000:0010 - main (original QuickC void main preserved for byte match) */
void main(int argc, char *argv[])
{
    init_game(argc, argv);

    while (1) {
        if (g_sound_on)
            update_music();
        handle_keyboard();
        if (!g_game_over) {
            move_objects();
            Do_events();
            Display_list();
        }
    }
}

/* 0000:0046 - sub_0046 */
void parse_args(int argc, char *argv[])
{
    int i;

    for (i = 1; i < argc; i++) {
        if (g_playback_arg_flag != 0 && strcmpi(argv[i], g_playback_switch) == 0)
            g_playback_mode = 1;
        if (strcmp(argv[i], "-s") == 0)
            g_sound_on = 0;
    }

    if (g_record_mode && g_playback_mode)
        Error(ERR_GENERIC, "Can't record AND playback simultaneously!");

    if (g_record_mode || g_playback_mode)
        init_playback();
}

/* 0000:00E8 - sub_00E8 */
void init_game(int argc, char *argv[])
{
    read_bsf_header();
    if (strcmpi(g_distributor, "Sofsource, Inc") == 0)
        g_exe_checksum = 0;
    else if (checksum_exe()) {
        printf("Warning: this file has been corrupted or tampered with!\n");
        printf("Please destroy it and inform your source\n");
        exit(1);
    }

    parse_args(argc, argv);
    sound_init();
    Init_queue();
    Init_graphics();
    signal(SIGABRT, Sig_int_handler);
    signal(SIGINT, Sig_int_handler);
    load_objects();
    load_screen(0);
    Calc_max_score();
    Draw_prompt();
    Draw_status_line();
    srand(42);
    Run_screen_actions(0);
}

/* 0000:018A - sub_018A */
void load_objects(void)
{
    char filename[80];
    int i;
    unsigned long now;
    unsigned long next_tick;

    next_tick = 0;
    for (i = 0; i < NUM_OBJECTS; i++) {
        now = Get_ticks(1);
        if (now > next_tick) {
            intro_screen();
            next_tick = now + 1;
        }
        strcat(strcpy(filename, g_objects[i].noun_p[0]), ".PIX");
        read_image(filename, &g_objects[i]);
    }
}

/* 0000:0222 - sub_0222 */
void load_screen(int screen_num)
{
    int i;
    char filename[80];

    read_pcx_screen(strcat(strcpy(filename, g_screen_names[screen_num]), ".ART"));
    read_overlay(strcat(strcpy(filename, g_screen_names[screen_num]), ".B"), ovlbase);
    for (i = 0; i < ROOM_LAYER_SIZE; i++)
        g_boundary[i] = ovlbase[i];
    read_overlay(strcat(strcpy(filename, g_screen_names[screen_num]), ".O"), ovlbase);
    read_overlay(strcat(strcpy(filename, g_screen_names[screen_num]), ".OB"), ovlobj);
}

/* 0000:02EA - sub_02EA */
void redraw_command_line(void)
{
    Clear_command_line();
    if (g_line_len)
        Text_out(BOTH_PAGES, g_cmd_line);
}

/* 0000:0304 - sub_0304 */
void handle_keyboard(void)
{
    char ch;

    if (!(g_playback_mode ? playback_ready() : kbhit()))
        return;

    ch = (g_playback_mode || g_record_mode) ? (char)playback_getch() : getch();
    switch (ch) {
    case 0:
    case KEY_EXT_E0: /* Original signed char switch quirk preserved for byte match */
        ch = (g_playback_mode || g_record_mode) ? (char)playback_getch() : getch();
        switch (ch) {
        case KEY_HOME:
        case KEY_UP:
        case KEY_PGUP:
        case KEY_LEFT:
        case KEY_RIGHT:
        case KEY_END:
        case KEY_DOWN:
        case KEY_PGDN:
            move_hero(ch);
            break;

        case KEY_F1:
            if (g_last_key == ch) {
                show_help_unit2();
                ch = 0;
            } else {
                Show_help();
            }
            break;

        case KEY_F2:
            g_sound_on ^= 1;
            g_tune_p = NULL;
            speaker_off();
            Draw_status_line();
            break;

        case KEY_F3:
            Clear_command_line();
            Text_out(BOTH_PAGES, g_cmd_line);
            g_line_len = strlen(g_cmd_line);
            break;

        case KEY_F4:
            speaker_off();
            if (!g_game_over)
                save_restore_menu(SAVE_MODE);
            else
                Box(0, "I'm afraid all you can do\nat this point is restore\na saved game or quit!");
            break;

        case KEY_F5:
            speaker_off();
            save_restore_menu(RESTORE_MODE);
            break;

        case KEY_F6:
            Show_inventory();
            break;

        case KEY_F9:
            speaker_off();
            Restore_video_mode();
            getcwd(g_cmd_line, MAX_LINE_LEN);
            system("command");
            if (g_cmd_line[1] == ':') {
                ch = g_cmd_line[2];
                g_cmd_line[2] = '\0';
                system(g_cmd_line);
                g_cmd_line[2] = ch;
            }
            chdir(g_cmd_line);
            Init_graphics();
            Boss_screen();
            load_screen(*g_screen_p);
            Draw_prompt();
            Draw_status_line();
            break;
        }
        break;

    case '\b':
    case KEY_DEL:
        if (g_line_len) {
            g_cmd_line[--g_line_len] = '\0';
            Backspace_text(BOTH_PAGES);
        }
        break;

    case '\r':
        if (g_line_len) {
            g_cmd_line[g_line_len] = '\0';
            g_line_len = 0;
            parse_command(g_cmd_line);
        }
        break;

    case KEY_ESC:
        if (!g_playback_mode && (g_last_key < KEY_F1 || g_last_key > KEY_F9)) {
            Box(0, "Are you sure you want to QUIT?");
            ch = (g_playback_mode || g_record_mode) ? (char)playback_getch() : getch();
            if (tolower(ch) == 'y')
                End_game();
        }
        break;

    default:
        if (g_line_len >= MAX_LINE_LEN) {
            sound_click();
        } else if (isprint(ch)) {
            Text_out(BOTH_PAGES, "%c", ch);
            g_cmd_line[g_line_len++] = ch;
            g_cmd_line[g_line_len] = '\0';
        }
        break;
    }

    g_last_key = ch;
}

/* 0000:0636 - sub_0636 */
void move_hero(char key)
{
    object_t *hero;

    hero = g_hero;
    if (hero->path_type != PATH_USER)
        return;

    if (hero->vx_curr == 0 && hero->vy_curr == 0)
        g_hero_dir = 0;

    if (key != g_hero_dir) {
        hero->vx_curr = 0;
        hero->vy_curr = 0;
        switch (key) {
        case KEY_UP:
            hero->vy_curr = -4;
            hero->curr_seq_p = hero->seq_list[DIR_UP].seq_p;
            break;
        case KEY_DOWN:
            hero->vy_curr = 4;
            hero->curr_seq_p = hero->seq_list[DIR_DOWN].seq_p;
            break;
        case KEY_LEFT:
            hero->vx_curr = -5;
            hero->curr_seq_p = hero->seq_list[DIR_LEFT].seq_p;
            break;
        case KEY_RIGHT:
            hero->vx_curr = 5;
            hero->curr_seq_p = hero->seq_list[DIR_RIGHT].seq_p;
            break;
        case KEY_HOME:
            hero->vx_curr = -5;
            hero->vy_curr = -4;
            hero->curr_seq_p = hero->seq_list[DIR_LEFT].seq_p;
            break;
        case KEY_END:
            hero->vx_curr = -5;
            hero->vy_curr = 4;
            hero->curr_seq_p = hero->seq_list[DIR_LEFT].seq_p;
            break;
        case KEY_PGUP:
            hero->vx_curr = 5;
            hero->vy_curr = -4;
            hero->curr_seq_p = hero->seq_list[DIR_RIGHT].seq_p;
            break;
        case KEY_PGDN:
            hero->vx_curr = 5;
            hero->vy_curr = 4;
            hero->curr_seq_p = hero->seq_list[DIR_RIGHT].seq_p;
            break;
        }
        g_hero_dir = key;
        hero->cycling = CYCLE_CYCLING;
    } else {
        hero->vy_curr = 0;
        hero->vx_curr = 0;
        g_hero_dir = 0;
        hero->cycling = CYCLE_NOT_CYCLING;
    }
}

/* 0000:07CC - sub_07CC */
void parse_command(char *line)
{
    char *noun;
    char *verb;
    int i;
    object_t *obj;
    char far_buf[200] = "";
    char *far_p;

    far_p = far_buf;
    Clear_command_line();
    strlwr(line);

    if (strcmp("exit", line) == 0 || strstr(line, "quit") != NULL) {
        Box(0, "Are you sure you want to QUIT?");
        i = (g_playback_mode || g_record_mode) ? (char)playback_getch() : getch();
        if (tolower(i) == 'y')
            End_game();
        else
            return;
    }

    if (strcmp("save", line) == 0) {
        speaker_off();
        if (!g_game_over)
            save_restore_menu(SAVE_MODE);
        else
            Box(0, "I'm afraid all you can do\nat this point is restore\na saved game or quit!");
        return;
    }

    if (strcmp("restore", line) == 0) {
        speaker_off();
        save_restore_menu(RESTORE_MODE);
        return;
    }

    if (strlen(line) == 0)
        return;

    if (strspn(line, " ") == strlen(line))
        return;

    if (g_game_over) {
        Box(0, "I'm afraid all you can do\nat this point is restore\na saved game or quit!");
        return;
    }

    verb = find_verb(line);
    noun = NULL;

    if (verb != NULL) {
        do {
            noun = find_next_noun(noun, line);
            for (i = 0; i < NUM_OBJECTS; i++) {
                obj = &g_objects[i];
                if (is_object_near(verb, noun, obj, far_p)) {
                    if (do_object_cmd(verb, obj) || do_generic_cmd(verb, obj))
                        return;
                }
            }
            if (strlen(far_p) == 0 && check_room_cmd(noun, verb, g_room_cmds[*g_screen_p]))
                return;
        } while (noun != NULL);
    }

    noun = find_next_noun(noun, line);
    if (strlen(far_p) != 0) {
        Box(0, far_p);
        return;
    }

    if (check_bg_cmd(1, noun, verb, g_global_cmds))
        return;

    if (!check_bg_cmd(0, noun, verb, g_room_cmds[*g_screen_p]))
        if (!check_bg_cmd(0, noun, verb, g_global_cmds))
            Box(0, "Apparently our hero either doesn't\nunderstand what you mean or doesn't\nthink that would be very useful!");
}

/* 0000:0A84 - sub_0A84 */
unsigned char check_room_cmd(char *noun, char *verb, bg_cmd_t *cmd_tbl)
{
    int i;

    if (noun == NULL)
        return 0;

    for (i = 0; *cmd_tbl[i].verb_p != NULL; i++) {
        if (verb == *cmd_tbl[i].verb_p && noun == *cmd_tbl[i].noun_p) {
            Box(0, cmd_tbl[i].text);
            return 1;
        }
    }

    return 0;
}

/* 0000:0B0E - sub_0B0E */
unsigned char check_bg_cmd(unsigned char exact, char *noun, char *verb, bg_cmd_t *cmd_tbl)
{
    int i;

    if (exact && noun == NULL)
        return 0;

    for (i = 0; *cmd_tbl[i].verb_p != NULL; i++) {
        if (verb == *cmd_tbl[i].verb_p &&
            (noun == *cmd_tbl[i].noun_p || *cmd_tbl[i].noun_p == NULL)) {
            Box(0, cmd_tbl[i].text);
            return 1;
        }
    }

    return 0;
}

/* 0000:0BB4 - sub_0BB4 */
unsigned char is_object_near(char *verb, char *noun, object_t *obj, char *far_buf)
{
    if (noun == NULL && !obj->verb_only)
        return 0;
    else if (noun != NULL && noun != *obj->noun_p)
        return 0;
    else if (obj->carried)
        return 1;
    else if (obj->screen != *g_screen_p) {
        if (obj->obj_value)
            strcpy(far_buf, "You don't have it!");
        return 0;
    }

    if (obj->cycling == CYCLE_INVISIBLE) {
        if (obj->seq_number) {
            strcpy(far_buf, "I don't see it anywhere");
            return 0;
        } else if (obj->radius < 0 ||
            ((unsigned)abs(obj->x - g_hero->x) <= obj->radius &&
             (unsigned)abs(obj->y - g_hero->y - g_hero->curr_seq_p->y2) <= obj->radius)) {
            return 1;
        } else {
            if (noun != NULL) {
                if (obj->obj_value && verb != g_take_verbs[0])
                    strcpy(far_buf, "You don't have it!");
                else
                    strcpy(far_buf, "You're not close enough!");
            }
            return 0;
        }
    }

    if (obj->radius < 0 ||
        ((unsigned)abs(obj->x - g_hero->x) <= obj->radius &&
         (unsigned)abs(obj->y + obj->curr_seq_p->y2 - g_hero->y - g_hero->curr_seq_p->y2) <= obj->radius)) {
        return 1;
    } else {
        if (noun != NULL) {
            if (obj->obj_value && verb != g_take_verbs[0])
                strcpy(far_buf, "You don't have it!");
            else
                strcpy(far_buf, "You're not close enough!");
        }
        return 0;
    }

    return 1;
}

/* 0000:0DEE - sub_0DEE */
char *find_next_noun(char *prev_noun, char *line)
{
    int i;
    int j;
    int start;

    start = -1;
    if (prev_noun != NULL) {
        for (start = 0; g_nouns[start] != NULL; start++) {
            if (prev_noun == g_nouns[start][0])
                break;
        }
    }

    for (i = start + 1; g_nouns[i] != NULL; i++) {
        for (j = 0; strlen(g_nouns[i][j]) != 0; j++) {
            if (strstr(line, g_nouns[i][j]) != NULL)
                return g_nouns[i][0];
        }
    }

    return NULL;
}

/* 0000:0EAE - sub_0EAE */
char *find_verb(char *line)
{
    int i;
    int j;

    for (i = 0; g_verbs[i] != NULL; i++) {
        for (j = 0; strlen(g_verbs[i][j]) != 0; j++) {
            if (strstr(line, g_verbs[i][j]) != NULL)
                return g_verbs[i][0];
        }
    }

    return NULL;
}

/* 0000:0F2E - sub_0F2E */
void take_object(object_t *obj)
{
    obj->carried = 1;
    if (obj->seq_number)
        obj->cycling = CYCLE_ALMOST_INVIS;
    g_score += obj->obj_value;
    Draw_status_line();
    Box(0, "Ok");
}

/* 0000:0F68 - sub_0F68 */
void drop_object(object_t *obj)
{
    obj->carried = 0;
    obj->screen = *g_screen_p;
    if (obj->seq_number)
        obj->cycling = CYCLE_NOT_CYCLING;
    obj->x = g_hero->x - 1;
    obj->y = g_hero->y + g_hero->curr_seq_p->y2 - 1;
    g_score -= obj->obj_value;
    Draw_status_line();
    Box(0, "Ok");
}

/* 0000:0FE4 - sub_0FE4 */
unsigned char do_generic_cmd(char *verb, object_t *obj)
{
    int unused; /* Original unused stack slot preserved for exact frame size */

    if (obj->generic_cmd == 0)
        return 0;

    if (verb == g_look_verbs[0]) {
        if ((GEN_LOOK & obj->generic_cmd) == GEN_LOOK)
            Box(0, obj->desc_p);
        else
            Box(0, "I see nothing special about it");
    } else if (verb == g_take_verbs[0]) {
        if (obj->carried)
            Box(0, "You already have it");
        else if ((GEN_TAKE & obj->generic_cmd) == GEN_TAKE)
            take_object(obj);
        else if (!obj->verb_only)
            Box(0, "It is of no use to you");
        else
            return 0;
    } else if (verb == g_drop_verbs[0]) {
        if (!obj->carried)
            Box(0, "You don't have it");
        else if ((GEN_DROP & obj->generic_cmd) == GEN_DROP)
            drop_object(obj);
        else
            Box(0, "No! You'll be needing it");
    } else {
        return 0;
    }

    return 1;
}

/* 0000:10FA - sub_10FA */
unsigned char is_carrying(char *name)
{
    int i;

    for (i = 0; i < NUM_OBJECTS; i++) {
        if (strcmp(name, g_objects[i].noun_p[0]) == 0 && g_objects[i].carried)
            return 1;
    }

    return 0;
}

/* 0000:1152 - sub_1152 */
unsigned char do_object_cmd(char *verb, object_t *obj)
{
    int i;
    cmd_t *cmd;
    cmd_t **cmd_list;
    char ***req_list;
    int unused; /* Original unused stack slot preserved for exact frame size */

    cmd_list = obj->cmd_list;
    if (cmd_list == NULL)
        return 0;

    for (i = 0; cmd_list[i] != NULL; i++) {
        if (strcmp(verb, *cmd_list[i]->verb_p) == 0)
            break;
    }

    if (cmd_list[i] == NULL)
        return 0;

    cmd = cmd_list[i];
    req_list = cmd->req_p;
    if (req_list != NULL) {
        for (i = 0; req_list[i] != NULL; i++) {
            if (!is_carrying(*req_list[i])) {
                Box(0, cmd->req_txt);
                return 1;
            }
        }
    }

    if (obj->state != cmd->req_state && cmd->req_state != STATE_ANY) {
        Box(0, cmd->state_txt);
        return 1;
    }

    if (cmd->req_state != STATE_ANY)
        obj->state = cmd->new_state;

    Box(0, cmd->done_txt);
    /* Reinterpret int field as ACT ** without int->ptr cast so QuickC emits push [bx+0Ch] */
    Insert_action_list(*(ACT ***)&cmd->act_index);

    if (verb == g_take_verbs[0] || verb == g_drop_verbs[0])
        do_generic_cmd(verb, obj);

    return 1;
}

/* 0000:12C8 - sub_12C8 */
void move_objects(void)
{
    object_t *obj;
    seq_t *seq;
    int i;
    int x1;
    int x2;
    int y1; /* Original unused local computed in Pass 2; preserved for byte match */
    int y2;
    int dx;
    int dy;

    /* Pass 1: update AI velocities and stamp floating object boundaries */
    for (i = 0; i < NUM_OBJECTS; i++) {
        obj = &g_objects[i];
        seq = obj->curr_seq_p;
        if (obj->screen == *g_screen_p) {
            switch (obj->path_type) {
            case PATH_CHASE:
                dx = g_hero->x + g_hero->curr_seq_p->x1 - obj->x - seq->x1;
                dy = g_hero->y + g_hero->curr_seq_p->y2 - obj->y - seq->y2 - 1;

                if (abs(dx) <= 1)
                    obj->vx_curr = 0;
                else
                    obj->vx_curr = (char)((dx > 0)
                        ? ((dx < obj->vx) ? dx : obj->vx)
                        : ((dx > -obj->vx) ? dx : -obj->vx));

                if (abs(dy) <= 1)
                    obj->vy_curr = 0;
                else
                    obj->vy_curr = (char)((dy > 0)
                        ? ((dy < obj->vy) ? dy : obj->vy)
                        : ((dy > -obj->vy) ? dy : -obj->vy));

                if (obj->seq_number == NUM_SEQ_DIRS) {
                    if (obj->vx_curr == 0) {
                        if (obj->vx_curr != g_prev_vx) {
                            if (dy > 0)
                                obj->curr_seq_p = obj->seq_list[DIR_DOWN].seq_p;
                            else
                                obj->curr_seq_p = obj->seq_list[DIR_UP].seq_p;
                        }
                    } else {
                        if (obj->vx_curr != g_prev_vx) {
                            if (dx > 0)
                                obj->curr_seq_p = obj->seq_list[DIR_RIGHT].seq_p;
                            else
                                obj->curr_seq_p = obj->seq_list[DIR_LEFT].seq_p;
                        }
                    }
                }

                if (obj->vx_curr != 0 || obj->vy_curr != 0) {
                    if (obj->seq_number > 1)
                        obj->cycling = CYCLE_CYCLING;
                } else {
                    obj->cycling = CYCLE_NOT_CYCLING;
                    Boundary_collision(obj);
                }

                g_prev_vx = obj->vx_curr;
                g_prev_vy = obj->vy_curr;
                seq = obj->curr_seq_p;
                break;

            case PATH_WANDER:
                if (rand() % 24 == 0) {
                    /* Original (vx << 1) wander range quirk preserved for byte match */
                    obj->vx_curr = (char)(((obj->vx << 1) ? (rand() % (obj->vx << 1)) : 0) - obj->vx);
                    obj->vy_curr = (char)(((obj->vy << 1) ? (rand() % (obj->vy << 1)) : 0) - obj->vy);

                    if (obj->seq_number > 1) {
                        if (obj->vx_curr == 0 && obj->seq_number > 2) {
                            if (obj->vx_curr != g_prev_vx) {
                                if (obj->vy_curr > 0)
                                    obj->curr_seq_p = obj->seq_list[DIR_DOWN].seq_p;
                                else
                                    obj->curr_seq_p = obj->seq_list[DIR_UP].seq_p;
                            }
                        } else {
                            if (obj->vx_curr != g_prev_vx) {
                                if (obj->vx_curr > 0)
                                    obj->curr_seq_p = obj->seq_list[DIR_RIGHT].seq_p;
                                else
                                    obj->curr_seq_p = obj->seq_list[DIR_LEFT].seq_p;
                            }
                        }

                        if (obj->vx_curr != 0 || obj->vy_curr != 0)
                            obj->cycling = CYCLE_CYCLING;
                        else
                            obj->cycling = CYCLE_NOT_CYCLING;
                    }

                    g_prev_vx = obj->vx_curr;
                    g_prev_vy = obj->vy_curr;
                    seq = obj->curr_seq_p;
                }
            }

            if (obj->cycling > CYCLE_ALMOST_INVIS && obj->priority == PRI_FLOATING)
                Store_baseline(obj->x + seq->x1, obj->x + seq->x2, obj->y + seq->y2);
        }
    }

    /* Pass 2: test boundary collisions and advance moving objects */
    for (i = 0; i < NUM_OBJECTS; i++) {
        obj = &g_objects[i];
        if (obj->screen == *g_screen_p) {
            if (obj->vx_curr != 0 || obj->vy_curr != 0) {
                seq = obj->curr_seq_p;
                x1 = obj->x + seq->x1;
                x2 = obj->x + seq->x2;
                y1 = obj->y + seq->y1;
                y2 = obj->y + seq->y2;

                if (obj->cycling > CYCLE_ALMOST_INVIS && obj->priority == PRI_FLOATING)
                    Clear_baseline(x1, x2, y2);

                dx = delta_x(x1, x2, obj->vx_curr, y2);
                if (dx != obj->vx_curr) {
                    obj->vx_curr = 0;
                    Boundary_collision(obj);
                }

                dy = Delta_y(x1, x2, obj->vy_curr, y2);
                if (dy != obj->vy_curr) {
                    obj->vy_curr = 0;
                    Boundary_collision(obj);
                }

                if (obj->cycling > CYCLE_ALMOST_INVIS && obj->priority == PRI_FLOATING)
                    Store_baseline(x1, x2, y2);

                obj->x += dx;
                obj->y += dy;

                if (obj->vx_curr == 0 && obj->vy_curr == 0)
                    obj->cycling = CYCLE_NOT_CYCLING;
            }
        }
    }

    /* Pass 3: clear previous-frame floating object footprints */
    for (i = 0; i < NUM_OBJECTS; i++) {
        obj = &g_objects[i];
        seq = obj->curr_seq_p;
        if (obj->screen == *g_screen_p) {
            if (obj->cycling > CYCLE_ALMOST_INVIS && obj->priority == PRI_FLOATING)
                Clear_baseline(obj->oldx + seq->x1, obj->oldx + seq->x2, obj->oldy + seq->y2);
        }
    }
}

/* 0000:17EC - sub_17EC */
int delta_x(int x1, int x2, int vx, int y)
{
    int i;
    int col;

    if (vx == 0)
        return 0;

    y *= ROW_BYTES;
    if (vx > 0) {
        for (i = x1 >> 3; i <= (x2 + vx) >> 3; i++) {
            if ((col = First_bit(g_boundary[y + i] | g_objbound[y + i])) < 8) {
                col += i << 3;
                if (col >= x1 && col <= x2 + vx) {
                    return (col < ((x2 - x1) >> 1) + x1) ? vx : (col - x2 - 1);
                }
            }
        }
    } else {
        for (i = x2 >> 3; i >= (x1 + vx) >> 3; i--) {
            if ((col = Last_bit(g_boundary[y + i] | g_objbound[y + i])) < 8) {
                col += i << 3;
                if (col >= x1 + vx && col <= x2) {
                    return (col > ((x2 - x1) >> 1) + x1) ? vx : (col - x1 + 1);
                }
            }
        }
    }

    return vx;
}


/* =========================================================================
 * 0000:196A - sub_196A
 * Vertical boundary / object-baseline collision test.
 * Returns the maximum signed delta Y (up to dy) before hitting a set bit in
 * either the room boundary layer (g_boundary) or object baseline layer
 * (g_objbound).
 * ========================================================================= */
int Delta_y(int x1, int x2, int dy, int y)
{
    int step;       /* [bp - 2] */
    int i;          /* [bp - 4] (register si) */
    int row;        /* [bp - 6] */
    int mask;       /* [bp - 8] (register di) */

    if (dy == 0)
        return 0;

    step = (dy > 0) ? 1 : -1;

    for (row = y + step; row != y + dy + step; row += step) {
        for (i = x1 >> 3; i <= (x2 >> 3); i++) {
            if ((mask = (int)g_boundary[row * ROW_BYTES + i] |
                        (int)g_objbound[row * ROW_BYTES + i]) != 0) {
                if (i == (x2 >> 3)) {
                    mask &= (0xFF << ((i << 3) + 7 - x2));
                } else if (i == (x1 >> 3)) {
                    mask &= (0xFF >> (x1 - (i << 3)));
                }

                if (mask != 0)
                    return row - y - step;
            }
        }
    }

    return dy;
}


/* =========================================================================
 * 0000:1A80 - sub_1A80
 * Set horizontal baseline bits [x1..x2] at scanline y in g_objbound.
 * ========================================================================= */
void Store_baseline(int x1, int x2, int y)
{
    int i;                      /* [bp - 2] (register si) */
    unsigned char far *p;       /* [bp - 6] */

    for (i = x1 >> 3; i <= (x2 >> 3); i++) {
        p = &g_objbound[y * ROW_BYTES + i];
        if (i == (x2 >> 3)) {
            *p |= (unsigned char)(0xFF << ((i << 3) + 7 - x2));
        } else if (i == (x1 >> 3)) {
            *p |= (unsigned char)(0xFF >> (x1 - (i << 3)));
        } else {
            *p = 0xFF;
        }
    }
}


/* =========================================================================
 * 0000:1B28 - sub_1B28
 * Clear horizontal baseline bits [x1..x2] at scanline y in g_objbound.
 * ========================================================================= */
void Clear_baseline(int x1, int x2, int y)
{
    int i;                      /* [bp - 2] (register si) */
    unsigned char far *p;       /* [bp - 6] */

    for (i = x1 >> 3; i <= (x2 >> 3); i++) {
        p = &g_objbound[y * ROW_BYTES + i];
        if (i == (x2 >> 3)) {
            *p &= (unsigned char)~(0xFF << ((i << 3) + 7 - x2));
        } else if (i == (x1 >> 3)) {
            *p &= (unsigned char)~(0xFF >> (x1 - (i << 3)));
        } else {
            *p = 0;
        }
    }
}


/* =========================================================================
 * 0000:1BD4 - sub_1BD4
 * qsort() comparator for depth-sorting visible object indices.
 * priority == PRI_BACKGROUND (1) -> always behind
 * priority == PRI_FOREGROUND (0) -> always in front
 * otherwise                      -> sorted by baseline (y + curr_seq_p->y2)
 * ========================================================================= */
int Compare_objects(unsigned char *a, unsigned char *b)
{
    int y_a;        /* [bp - 2] */
    int y_b;        /* [bp - 4] */
    object_t *obj_a;/* [bp - 6] */
    object_t *obj_b;/* [bp - 8] */

    obj_a = &g_objects[*a];
    obj_b = &g_objects[*b];

    y_a = obj_a->y + obj_a->curr_seq_p->y2;
    y_b = obj_b->y + obj_b->curr_seq_p->y2;

    if (obj_a->priority == PRI_BACKGROUND)
        return -1;
    else if (obj_b->priority == PRI_BACKGROUND)
        return 1;
    else if (obj_a->priority == PRI_FOREGROUND)
        return 1;
    else if (obj_b->priority == PRI_FOREGROUND)
        return -1;
    else
        return y_a - y_b;
}


/* =========================================================================
 * 0000:1C8C - sub_1C8C
 * Collect visible objects in current room, depth-sort with qsort, draw
 * sprites, flip EGA page, wait for vertical retrace, erase old sprite
 * positions on the back page, and advance animation frame timers.
 * ========================================================================= */
void Display_list(void)
{
    int i;                          /* [bp - 2] */
    int j;                          /* [bp - 4] */
    int count;                      /* [bp - 6] */
    object_t *obj;                  /* [bp - 8] */
    seq_t *seq_p;                   /* [bp - 0x0A] */
    unsigned char list[NUM_OBJECTS];/* [bp - 0x40] */

    /* Gather all objects in the current room with cycling >= CYCLE_ALMOST_INVIS */
    for (i = 0, count = 0; i < NUM_OBJECTS; i++) {
        obj = &g_objects[i];
        if (*g_screen_p == obj->screen && obj->cycling >= CYCLE_ALMOST_INVIS) {
            list[count++] = (unsigned char)i;
        }
    }

    qsort(list, count, 1, (int (*)(const void *, const void *))Compare_objects);

    /* Pass 1: decrement frame timers and draw active objects */
    for (i = 0; i < count; i++) {
        obj = &g_objects[list[i]];
        if (obj->frame_timer != 0)
            obj->frame_timer--;

        if (obj->cycling > CYCLE_ALMOST_INVIS) {
            switch (obj->cycling) {
            case CYCLE_NOT_CYCLING:
                draw_sprite(obj->x, obj->y, obj->curr_seq_p);
                break;

            case CYCLE_CYCLING:
                if (obj->frame_timer != 0)
                    draw_sprite(obj->x, obj->y, obj->curr_seq_p);
                else
                    draw_sprite(obj->x, obj->y, obj->curr_seq_p->next_seq_p);
                break;

            case CYCLE_REVERSE:
                seq_p = obj->curr_seq_p;
                if (obj->frame_timer == 0) {
                    while (seq_p->next_seq_p != obj->curr_seq_p)
                        seq_p = seq_p->next_seq_p;
                }
                draw_sprite(obj->x, obj->y, seq_p);
                break;
            }
        }
    }

    /* Flip video page, wait for VSync, sync timer, begin back-page erase */
    flip_ega_page();
    wait_vretrace();
    Sync_tick();
    ega_set_write_mode1();

    /* Pass 2: erase previous positions and advance sequence pointers */
    for (i = 0; i < count; i++) {
        obj = &g_objects[list[i]];
        if (obj->cycling == CYCLE_INVISIBLE)
            continue;
        if (obj->cycling == CYCLE_ALMOST_INVIS)
            obj->cycling = CYCLE_INVISIBLE;

        erase_sprite(obj->oldx, obj->oldy, obj->curr_seq_p);

        switch (obj->cycling) {
        case CYCLE_NOT_CYCLING:
            break;

        case CYCLE_CYCLING:
            if (obj->frame_timer == 0) {
                obj->curr_seq_p = obj->curr_seq_p->next_seq_p;
                if (obj->frame_int != 0 || obj->cycle_numb != 0) {
                    obj->frame_timer = obj->frame_int;
                    for (j = 0; j < obj->seq_number; j++) {
                        if (obj->curr_seq_p->next_seq_p == obj->seq_list[j].seq_p) {
                            if (obj->cycle_numb != 0) {
                                if (--obj->cycle_numb == 0)
                                    obj->cycling = CYCLE_NOT_CYCLING;
                            }
                        }
                    }
                }
            }
            break;

        case CYCLE_REVERSE:
            if (obj->frame_timer == 0) {
                seq_p = obj->curr_seq_p;
                while (obj->curr_seq_p->next_seq_p != seq_p)
                    obj->curr_seq_p = obj->curr_seq_p->next_seq_p;
                if (obj->frame_int != 0 || obj->cycle_numb != 0) {
                    obj->frame_timer = obj->frame_int;
                    for (j = 0; j < obj->seq_number; j++) {
                        if (obj->curr_seq_p == obj->seq_list[j].seq_p) {
                            if (obj->cycle_numb != 0) {
                                if (--obj->cycle_numb == 0)
                                    obj->cycling = CYCLE_NOT_CYCLING;
                            }
                        }
                    }
                }
            }
            break;
        }

        obj->oldx = obj->x;
        obj->oldy = obj->y;
    }

    ega_reset_mode();
}


/* =========================================================================
 * 0000:1F80 - sub_1F80
 * Build a two-column inventory string of all carried objects and display
 * it inside a centered Box().
 * ========================================================================= */
void Show_inventory(void)
{
    int i;                  /* [bp - 2] (register si) */
    int count;              /* [bp - 4] */
    int len;                /* [bp - 6] (register di) */
    int col1_w = 0;         /* [bp - 8] */
    int col2_w = 0;         /* [bp - 0x0A] */
    /* Local static string pointers pinned in _DATA (DS:0x0076..0x007A) for byte match */
    static char *g_inv_header = "You are carrying:";                /* DS:0x0076 */
    static char *g_inv_footer = "\nPress ESCAPE to continue";       /* DS:0x0078 */
    static char *g_spaces_40  = "                                        "; /* DS:0x007A */
    char buf[1000] = "\0";  /* [bp - 0x3F2] */

    /* Measure widest item name in left (even) and right (odd) columns */
    for (i = 0, count = 0; i < NUM_OBJECTS; i++) {
        if (g_objects[i].carried) {
            len = (int)strlen(g_objects[i].noun_p[0]);
            if (count++ & 1) {
                col2_w = (len > col2_w) ? len : col2_w;
            } else {
                col1_w = (len > col1_w) ? len : col1_w;
            }
        }
    }

    col1_w++;
    col1_w = ((unsigned int)(col1_w + col2_w) < strlen(g_inv_footer))
             ? (int)strlen(g_inv_footer) : col1_w;

    /* Center header string */
    strncat(buf, g_spaces_40, ((unsigned int)(col1_w + col2_w) - strlen(g_inv_header)) / 2);
    strcat(strcat(buf, g_inv_header), "\n");

    /* Format carried items into two columns */
    for (i = 0, count = 0; i < NUM_OBJECTS; i++) {
        if (g_objects[i].carried) {
            if (count++ & 1) {
                strcat(strcat(buf, g_objects[i].noun_p[0]), "\n");
            } else {
                strncat(strcat(buf, g_objects[i].noun_p[0]),
                        g_spaces_40,
                        col1_w - strlen(g_objects[i].noun_p[0]));
            }
        }
    }

    if (count & 1)
        strcat(buf, "\n");
    strcat(buf, g_inv_footer);

    Box(0, buf);
}


/* =========================================================================
 * 0000:218E - sub_218E
 * [DEAD CODE -- uncalled in retail binary; preserved for byte match]
 * Free all far sprite image/mask buffers and near sequence nodes for
 * every object in g_objects[].
 * ========================================================================= */
void Free_objects(void)
{
    int i;              /* [bp - 2] (register si) */
    int j;              /* [bp - 4] */
    int unused;         /* [bp - 6] Original unused stack slot preserved for exact frame size */
    object_t *obj;      /* [bp - 8] */
    seq_t *seq_p;       /* [bp - 0x0A] (register di) */

    for (i = 0; i < NUM_OBJECTS; i++) {
        obj = &g_objects[i];
        for (j = 0; j < obj->seq_number; j++) {
            seq_p = obj->seq_list[j].seq_p;
            do {
                _ffree(seq_p->image_p);
                seq_p = seq_p->next_seq_p;
            } while (seq_p != obj->seq_list[j].seq_p);

            seq_p = obj->seq_list[j].seq_p;
            do {
                _ffree(seq_p->mask_p);
                seq_p = seq_p->next_seq_p;
            } while (seq_p != obj->seq_list[j].seq_p);

            free(seq_p);
        }
    }
}


/* =========================================================================
 * 0000:2268 - sub_2268
 * Execute all room-entry / screen action lists for screen_id.
 * ========================================================================= */
void Run_screen_actions(int screen_id)
{
    int i;          /* [bp - 2] (register si) */
    ACT ***acts;    /* [bp - 4] (register di) */

    acts = (ACT ***)g_screen_acts[screen_id];
    for (i = 0; acts[i] != NULL; i++) {
        Insert_action_list(acts[i]);
    }
}


/* =========================================================================
 * 0000:22B8 - sub_22B8
 * Change the current room/screen and move all carried objects to it.
 * ========================================================================= */
void Set_screen(int screen_id)
{
    int i;          /* [bp - 2] (register si) */

    *g_screen_p = (unsigned char)screen_id;
    for (i = 1; i < NUM_OBJECTS; i++) {
        if (g_objects[i].carried)
            g_objects[i].screen = (unsigned char)screen_id;
    }
}


/* =========================================================================
 * 0000:2314 - sub_2314
 * Check collisions:
 *  - If obj == g_hero: test hero's baseline point against all room hotspots
 *    in g_hotspots[] and trigger matching actions.
 *  - Otherwise: test if obj is within obj->radius of g_hero in both X and Y
 *    and trigger obj->act_id.
 * ========================================================================= */
void Boundary_collision(object_t *obj)
{
    int i;              /* [bp - 2] */
    int hx;             /* [bp - 4] */
    int hy;             /* [bp - 6] */
    int dx;             /* [bp - 8] */
    int dy;             /* [bp - 0x0A] */
    hotspot_t *hp;      /* [bp - 0x0C] (register si) */

    if (obj == g_hero) {
        for (i = 0; g_hotspots[i].screen >= 0; i++) {
            hp = &g_hotspots[i];
            if (hp->screen == obj->screen) {
                hx = obj->x + obj->curr_seq_p->x1;
                hy = obj->y + obj->curr_seq_p->y2;
                if (hx >= hp->x1 && hx <= hp->x2 &&
                    hy >= hp->y1 && hy <= hp->y2) {
                    /* Reinterpret int field as ACT ** so QuickC emits push [si+0Ah] */
                    Insert_action_list(*(ACT ***)&hp->act_id);
                }
            }
        }
    } else {
        dx = g_hero->x + g_hero->curr_seq_p->x1 -
             obj->x - obj->curr_seq_p->x1;
        dy = g_hero->y + g_hero->curr_seq_p->y2 -
             obj->y - obj->curr_seq_p->y2;
        if ((unsigned int)abs(dx) <= (unsigned int)obj->radius &&
            (unsigned int)abs(dy) <= (unsigned int)obj->radius) {
            /* Reinterpret int field as ACT ** so QuickC emits push [bx+08h] */
            Insert_action_list(*(ACT ***)&obj->act_id);
        }
    }
}


/* =========================================================================
 * 0000:2486 - sub_2486
 * Initialize screen UI chrome: reset command line, draw status line, set
 * EGA background color to black (0L).
 * ========================================================================= */
void Init_screen_display(void)
{
    redraw_command_line();
    Draw_status_line();
    _setbkcolor((long)COLOR_BLACK);
}


/* =========================================================================
 * 0000:249C - sub_249C
 * Compute maximum possible game score by summing object point values and
 * bonus score table entries into g_max_score.
 * ========================================================================= */
void Calc_max_score(void)
{
    int i;          /* [bp - 2] (register si) */

    for (i = 0; i < NUM_OBJECTS; i++) {
        g_max_score += g_objects[i].obj_value;
    }
    for (i = 0; i < g_score_table_len; i++) {
        g_max_score += g_points[i].val;
    }
}


/* =========================================================================
 * 0000:24E4 - sub_24E4
 * SIGINT (Ctrl-C) signal handler. Prompts user to confirm quitting; if
 * cancelled, restores the current room display and re-arms SIGINT.
 * ========================================================================= */
void Sig_int_handler(int sig)
{
    int ch;         /* [bp - 2] */
    (void)sig;

    signal(SIGINT, SIG_IGN);
    Box(0, "Are you sure you want to QUIT?");
    ch = getch();
    if (tolower(ch) == 'y')
        End_game();

    Boss_screen();
    load_screen((int)*g_screen_p);
    Draw_prompt();
    Draw_status_line();
    signal(SIGINT, Sig_int_handler);
}

/* Pinned immediately after Sig_int_handler so CONST string boundaries stay byte-identical */
#include "u0data.h"

int g_active_page = 1;                  /* DS:0x3DF8 */
int g_cursor_saved_color = -1;          /* DS:0x3DFA */


/* =========================================================================
 * 0000:255A - sub_255A
 * Format a multi-line message (via vsprintf into an alloca buffer), draw a
 * centered bordered dialog box over a saved screen region, wait for user
 * keypress (or timed playback delay), and restore the screen underneath.
 * ========================================================================= */
void Box(unsigned char wait_flag, char *fmt, ...)
{
    va_list ap;         /* [bp - 2] */
    char *buf;          /* [bp - 4] */
    int len;            /* [bp - 6] */
    int col;            /* [bp - 8] */
    int row;            /* [bp - 0x0A] */
    int max_w;          /* [bp - 0x0C] */
    int height;         /* [bp - 0x0E] */
    int box_x;          /* [bp - 0x10] */
    int box_y;          /* [bp - 0x12] */
    char *p;            /* [bp - 0x14] */
    char *ch_str;       /* [bp - 0x16] */
    int wait_ticks;     /* [bp - 0x18] */
    char key;           /* [bp - 0x1A] */
    unsigned char esc;  /* [bp - 0x1C] */

    ch_str = "X";
    speaker_off();

    len = (int)strlen(fmt);
    len = len + 256;
    if ((buf = (char *)alloca(len)) == NULL)
        Error(ERR_OOM, "Box");

    va_start(ap, fmt);
    vsprintf(buf, fmt, ap);
    va_end(ap);

    if (fmt == NULL)
        return;

    /* Measure line count and maximum line width */
    max_w = col = 0;
    row = 1;
    p = buf;
    while (*p != '\0') {
        if (*p++ != '\n') {
            col++;
        } else {
            row++;
            if (col > max_w)
                max_w = col;
            col = 0;
        }
    }

    height = row;
    if (col > max_w)
        max_w = col;

    max_w += 2;
    height += 2;
    if (max_w > SCREEN_COLS || height >= SCREEN_ROWS)
        Error(ERR_GENERIC, "String too big.  Please inform Author!");

    col = box_x = (SCREEN_COLS - max_w) / 2;
    row = box_y = (SCREEN_ROWS - height) / 2;

    /* Save screen area under dialog box */
    save_screen_rect(col - 2,
             ((row - 2) * SCREEN_HEIGHT_PX) / SCREEN_ROWS,
             max_w + 2,
             ((height + 2) * SCREEN_HEIGHT_PX) / SCREEN_ROWS);

    /* Draw black interior and light-red border on active display page */
    _setactivepage(g_active_page ^ 1);
    _setcolor(COLOR_BLACK);
    _rectangle(_GFILLINTERIOR,
               (col - 1) << 3,
               ((row - 1) * SCREEN_HEIGHT_PX) / SCREEN_ROWS,
               (col + max_w - 1) << 3,
               ((row + height - 1) * SCREEN_HEIGHT_PX) / SCREEN_ROWS);
    _setcolor(COLOR_LIGHTRED);
    _rectangle(_GBORDER,
               (col - 1) << 3,
               ((row - 1) * SCREEN_HEIGHT_PX) / SCREEN_ROWS,
               (col + max_w - 1) << 3,
               ((row + height - 1) * SCREEN_HEIGHT_PX) / SCREEN_ROWS);

    /* Print formatted text inside box in light cyan */
    _settextcolor(COLOR_LIGHTCYAN);
    _settextposition(row + 1, col + 1);
    p = buf;
    while (*p != '\0') {
        if (*p == '\n') {
            _settextposition(++row + 1, col + 1);
        } else {
            *ch_str = *p;
            _outtext(ch_str);
        }
        p++;
    }

    /* Determine wait duration */
    wait_ticks = (g_playback_mode || g_record_mode) ? ((len - 240) >> 2) : (wait_flag ? 24 : 0);

    /* Flush pending keyboard input during interactive play */
    if (!g_playback_mode && !g_record_mode) {
        while (kbhit())
            getch();
    }

    /* Timed wait loop (can be interrupted by ESC or CR) */
    esc = 0;
    for (col = 0; col < wait_ticks; col++) {
        if (!g_playback_mode && !g_record_mode && kbhit()) {
            key = (char)getch();
            if (key == KEY_ESC || key == '\r') {
                esc = 1;
                break;
            } else {
                sound_click();
            }
        }
        update_music();
        Delay_ms(108);
    }

    if (g_record_mode)
        sound_click();

    /* Wait for key press if not in playback mode and not already dismissed */
    if (!g_playback_mode && !esc) {
        while (!(g_playback_mode ? playback_ready() : kbhit())) {
            update_music();
            Delay_ms(108);
        }
    }

    /* Restore background under dialog box and refresh command line/timer */
    restore_screen_rect(box_x - 2,
             ((box_y - 2) * SCREEN_HEIGHT_PX) / SCREEN_ROWS,
             max_w + 2,
             ((height + 2) * SCREEN_HEIGHT_PX) / SCREEN_ROWS);
    Clear_command_line();
    Sync_tick();
}


/* =========================================================================
 * 0000:28E8 - sub_28E8
 * Save screen region and draw a bordered dialog box at text coords (x,y,w,h).
 * ========================================================================= */
void Open_box(int x, int y, int w, int h)
{
    speaker_off();
    save_screen_rect(x - 2,
             ((y - 2) * SCREEN_HEIGHT_PX) / SCREEN_ROWS,
             w + 2,
             ((h + 2) * SCREEN_HEIGHT_PX) / SCREEN_ROWS);

    _setactivepage(g_active_page ^ 1);
    _setcolor(COLOR_BLACK);
    _rectangle(_GFILLINTERIOR,
               (x - 1) << 3,
               ((y - 1) * SCREEN_HEIGHT_PX) / SCREEN_ROWS,
               (x + w - 1) << 3,
               ((y + h - 1) * SCREEN_HEIGHT_PX) / SCREEN_ROWS);
    _setcolor(COLOR_LIGHTRED);
    _rectangle(_GBORDER,
               (x - 1) << 3,
               ((y - 1) * SCREEN_HEIGHT_PX) / SCREEN_ROWS,
               (x + w - 1) << 3,
               ((y + h - 1) * SCREEN_HEIGHT_PX) / SCREEN_ROWS);

    _settextcolor(COLOR_LIGHTCYAN);
    _settextposition(y + 1, x + 1);
}


/* =========================================================================
 * 0000:2A06 - sub_2A06
 * Close a box opened with Open_box(): restore saved region, clear command
 * line, and reset frame timer.
 * ========================================================================= */
void Close_box(int x, int y, int w, int h)
{
    restore_screen_rect(x - 2,
             ((y - 2) * SCREEN_HEIGHT_PX) / SCREEN_ROWS,
             w + 2,
             ((h + 2) * SCREEN_HEIGHT_PX) / SCREEN_ROWS);
    Clear_command_line();
    Sync_tick();
}


/* =========================================================================
 * 0000:2A4A - sub_2A4A
 * Output a single character at text position (row, col).
 * Note: passes &c as a far char* (relies on 16-bit int zero high byte).
 * ========================================================================= */
void Out_char(int col, int row, int c)
{
    _settextposition(row, col);
    _outtext((char far *)&c);
}


/* =========================================================================
 * 0000:2A6C - sub_2A6C
 * Output a horizontally centered string on text row `row` (40-col screen).
 * ========================================================================= */
void Center_text(int row, char *str)
{
    _settextposition(row, (SCREEN_COLS - (int)strlen(str)) / 2);
    _outtext(str);
}


/* =========================================================================
 * 0000:2AA2 - sub_2AA2
 * Output string `str` at text position (row, col).
 * ========================================================================= */
void Print_text(int col, int row, char *str)
{
    _settextposition(row, col);
    _outtext(str);
}


/* =========================================================================
 * 0000:2AC4 - sub_2AC4
 * Initialize EGA 320x200 16-color graphics mode (0x0D) and visual page 0.
 * ========================================================================= */
void Init_graphics(void)
{
    if (_setvideomode(HUGO_VIDEO_MODE_EGA) == 0) {
        Error(ERR_VIDEO, "Your video adapter does not appear to support graphics mode 13.");
    }
    _setvisualpage(0);
}


/* =========================================================================
 * 0000:2AEE - sub_2AEE
 * [DEAD CODE -- uncalled in retail binary; preserved for byte match]
 * Plot a single light-red (COLOR_LIGHTRED) pixel at (x, y).
 * ========================================================================= */
void Plot_red_pixel(int x, int y)
{
    _setcolor(COLOR_LIGHTRED);
    _setpixel(x, y);
}


/* =========================================================================
 * 0000:2B0E - sub_2B0E
 * [DEAD CODE -- uncalled in retail binary; preserved for byte match]
 * Copy a single pixel at (x, y) from backup page (PAGE_BACKUP) to the
 * active display page (g_active_page ^ 1).
 * ========================================================================= */
void Restore_pixel(int x, int y)
{
    int color;      /* [bp - 2] */

    _setactivepage(PAGE_BACKUP);
    color = _getpixel(x, y);
    _setactivepage(g_active_page ^ 1);
    _setcolor(color);
    _setpixel(x, y);
}


/* =========================================================================
 * 0000:2B5E - sub_2B5E
 * [DEAD CODE -- uncalled in retail binary; preserved for byte match]
 * Move an inverted-color single-pixel cursor to (x, y), restoring the
 * previously saved pixel if moved (or if `force` is non-zero).
 * ========================================================================= */
void Move_cursor_pixel(int x, int y, unsigned char force)
{
    if (g_cursor_saved_color != -1 &&
        (force || g_cursor_x != x || g_cursor_y != y)) {
        _setcolor(g_cursor_saved_color);
        _setpixel(g_cursor_x, g_cursor_y);
    }

    g_cursor_x = x;
    g_cursor_y = y;
    g_cursor_saved_color = _getpixel(x, y);
    _setcolor((~g_cursor_saved_color) & EGA_COLOR_MASK);
    _setpixel(x, y);
}


/* =========================================================================
 * 0000:2BDA - sub_2BDA
 * Restore default video mode (_DEFAULTMODE = -1).
 * ========================================================================= */
void Restore_video_mode(void)
{
    _setvideomode(_DEFAULTMODE);
}


/* =========================================================================
 * 0000:2BE8 - sub_2BE8
 * Draw the command prompt character at row 25, col 1 in yellow:
 * "P" during playback, "R" during recording, or ">" in normal play.
 * ========================================================================= */
void Draw_prompt(void)
{
    _settextposition(SCREEN_ROWS, 1);
    _settextcolor(COLOR_YELLOW);
    if (g_playback_mode)
        Text_out(BOTH_PAGES, "P");
    else if (g_record_mode)
        Text_out(BOTH_PAGES, "R");
    else
        Text_out(BOTH_PAGES, ">");
}


/* =========================================================================
 * 0000:2C44 - sub_2C44
 * Clear the bottom command line (row 25, col 2..39) in yellow and
 * reset the text cursor to (25, 2).
 * ========================================================================= */
void Clear_command_line(void)
{
    /* Local static string pointer pinned in _DATA (DS:0x3DFC) for byte match */
    static char *g_clear_line_str = "                                      "; /* DS:0x3DFC */

    _settextcolor(COLOR_YELLOW);
    _settextposition(SCREEN_ROWS, 2);
    Text_out(BOTH_PAGES, g_clear_line_str);
    _settextposition(SCREEN_ROWS, 2);
}


/* =========================================================================
 * 0000:2C80 - sub_2C80
 * Format a printf-style string (into an alloca buffer) and output it at the
 * current text position on g_active_page (if both_pages != 0) and on the
 * opposite page (g_active_page ^ 1).
 * ========================================================================= */
void Text_out(unsigned char both_pages, char *fmt, ...)
{
    va_list ap;             /* [bp - 2] */
    char *buf;              /* [bp - 4] */
    int len;                /* [bp - 6] */
    struct rccoord pos;     /* [bp - 0x0A] */

    len = (int)strlen(fmt);
    len = (len > 512) ? 512 : (5 * len);
    if ((buf = (char *)alloca(len)) == NULL)
        Error(ERR_OOM, "Text_out");

    va_start(ap, fmt);
    vsprintf(buf, fmt, ap);
    va_end(ap);

    pos = _gettextposition();
    if (both_pages) {
        _setactivepage(g_active_page);
        _outtext(buf);
    }

    _settextposition(pos.row, pos.col);
    _setactivepage(g_active_page ^ 1);
    _outtext(buf);
}


/* =========================================================================
 * 0000:2D40 - sub_2D40
 * Erase one character to the left of the current text cursor on one or
 * both video pages, leaving the cursor positioned one column left.
 * ========================================================================= */
void Backspace_text(unsigned char both_pages)
{
    struct rccoord pos;     /* [bp - 4] */

    pos = _gettextposition();
    if (both_pages) {
        _settextposition(pos.row, pos.col - 1);
        _setactivepage(g_active_page);
        _outtext(" ");
    }

    _settextposition(pos.row, pos.col - 1);
    _setactivepage(g_active_page ^ 1);
    _outtext(" ");
    _settextposition(pos.row, pos.col - 1);
}


/* =========================================================================
 * 0000:2DC8 - sub_2DC8
 * [DEAD CODE -- uncalled in retail binary; preserved for byte match]
 * Query BIOS keyboard shift status (INT 16h, AH=02h) and return non-zero
 * if either Left Shift or Right Shift is pressed (bits 0..1).
 * ========================================================================= */
int Shift_pressed(void)
{
    union REGS regs;        /* [bp - 0x0E] */

    regs.h.ah = BIOS_GET_SHIFT;
    int86(INT_KEYBOARD, &regs, &regs);
    return regs.h.al & SHIFT_MASK;
}


/* =========================================================================
 * 0000:2DF0 - sub_2DF0
 * Redraw the top status line ("F1-Help    Score: %3d of %3d   Sound %3s")
 * at row 1, col 1 in cyan, refresh the prompt, and restore text cursor.
 * ========================================================================= */
void Draw_status_line(void)
{
    /* Local static string array pinned in _DATA (DS:0x3DFE) for byte match */
    static char *g_sound_state_str[2] = { "off", "on" }; /* DS:0x3DFE */
    struct rccoord pos;     /* [bp - 4] */

    pos = _gettextposition();
    _settextposition(1, 1);
    _settextcolor(COLOR_CYAN);
    Text_out(BOTH_PAGES,
             "F1-Help    Score: %3d of %3d   Sound %3s",
             (int)g_score,
             (int)g_max_score,
             g_sound_state_str[g_sound_on]);
    Draw_prompt();
    _settextposition(pos.row, pos.col);
}


/* =========================================================================
 * 0000:2E5E - sub_2E5E
 * Display the F1 function-key help summary in a dialog box.
 * ========================================================================= */
void Show_help(void)
{
    Box(0,
        "F1  - Press F1 again\n"
        "      for instructions\n"
        "F2  - Sound on/off\n"
        "F3  - Recall last line\n"
        "F4  - Save game\n"
        "F5  - Restore game\n"
        "F6  - Inventory\n"
        "F9  - Boss button\n\n"
        "ESC - Return to game");
}


/* =========================================================================
 * 0000:2E6C - sub_2E6C
 * Save the entire 40x200 screen and switch to visual page PAGE_BOSS (boss
 * screen / blank screen).
 * ========================================================================= */
void Boss_screen(void)
{
    save_screen_rect(0, 0, SCREEN_COLS, SCREEN_HEIGHT_PX);
    _setvisualpage(PAGE_BOSS);
}


/* =========================================================================
 * 0000:2E8E - sub_2E8E
 * Cleanly terminate the game: silence sound, restore text mode, close any
 * record/playback file, print copyright and optional centered distributor
 * banner, run final cleanup, and exit(0).
 * ========================================================================= */
void End_game(void)
{
    int i;              /* [bp - 2] (register si) */
    char buf[80];       /* [bp - 0x52] */

    speaker_off();
    Restore_video_mode();
    if (g_record_mode || g_playback_mode)
        close_playback();

    printf("HUGO'S HOUSE OF HORRORS %s\n",
           "Copyright 1990-1992 David P Gray, All Rights Reserved.");

    if (strcmpi(g_distributor, "David P. Gray") != 0) {
        sprintf(buf, "Distributed by %s.\n", g_distributor);
        for (i = 0; i < (TEXT_MODE_COLS - (int)strlen(buf)) / 2; i++) {
            printf(" ");
        }
        printf(buf);
    }

    print_bsf_banner();
    exit(0);
}


/* =========================================================================
 * 0000:2F2E - sub_2F2E
 * Fatal error handler: silence sound, restore text mode, report the error
 * according to `err_num`, close record/playback if active, and exit(1).
 * ========================================================================= */
void Error(int err_num, char *msg)
{
    speaker_off();
    Restore_video_mode();
    printf("Fatal error: ");

    switch (err_num) {
    case ERR_OPEN:
    case ERR_WRITE:
    case ERR_CLOSE:
        perror(msg);
        break;
    case ERR_READ:
        printf("Corrupt image data file! %s\n", msg);
        break;
    case ERR_OOM:
        printf("Insufficient memory! Routine %s\n", msg);
        break;
    case ERR_MUSIC:
        printf("Bad music notes!");
        break;
    default:
        printf("%s\n", msg);
        break;
    }

    if (g_record_mode || g_playback_mode)
        close_playback();

    exit(1);
}
