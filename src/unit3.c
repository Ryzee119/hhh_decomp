/*
 * unit3.c -- Translation Unit 3 (Game _TEXT 0000:569A .. 0000:6704)
 *
 * Role: Event/action queue scheduler, action VM dispatcher (Do_action),
 *       game clock / timing primitives, screen transitions, event queue
 *       save/restore, and object sprite sequence swapping.
 *
 * Original .OBJ boundary : starts at 0000:569A (after unit2's `c3 00` pad);
 *                          ends with 0x00 inter-module pad at 0000:6705
 *                          before unit4 (0000:6706).
 * Compiler target        : qcl /c /AS /Gs /G0 /Iinclude src\unit3.c
 *
 * All 17 functions in unit3 decompiled from build/disasm/unit3.asm.
 */

#include "hugo.h"
#include <io.h>
#include <sys/types.h>
#include <sys/timeb.h>

/* ============================================================================
 * Constants & Data Structures (16-bit Small-model layout)
 * ============================================================================ */

#define MAX_EVENTS       32      /* 32 * 12 = 0x180 bytes at DS:0xCBBA */
#define MAX_PROMPT_LEN   38      /* 0x26 bytes response buffer in Do_action */

/* POINT, ACT, ACT_* opcodes, and NUM_SEQ_DIRS are defined in hugo.h */

/* ============================================================================
 * External Game Globals & Internal Forward Declarations
 * ============================================================================ */

extern BYTE     g_score;         /* DS:0x0042 */
extern BYTE     g_game_over;     /* DS:0x0048 */
extern object_t *g_hero;         /* DS:0x27BE -> &g_objects[0] */
extern BYTE    *g_screen_p;      /* DS:0x27C0 -> &g_objects[0].screen */
extern BYTE     g_hero_image;    /* DS:0x27C2 */
extern object_t g_objects[];     /* DS:0x27C4 */
extern POINT    g_points[];      /* DS:0x3C10 */
extern char    *g_tune_p;        /* DS:0x3DF6 */
char            g_cypher[] = "Copyright (c) 1990, Gray Design Associates"; /* DS:0x3E70 */

/* Event queue state (BSS COMDEF in unit3 -- do NOT rename; LINK hash-bucket order matters) */
event_t *head_p;               /* DS:0xAC5A */
event_t *tail_p;               /* DS:0xCB9E */
event_t *free_p;               /* DS:0xCBA2 */
event_t  events[MAX_EVENTS];   /* DS:0xCBBA..0xCD39 */

/* Forward declarations for internal unit3 functions not in hugo.h */
event_t      *Get_queue(void);
void          Del_queue(event_t *ev_p);
void          Insert_action(ACT *act_p);
void          Str_cypher(char *str);
event_t      *Do_action(event_t *ev_p);

/* ============================================================================
 * Functions (0000:569A .. 0000:6704)
 * ============================================================================ */

/* 0000:569A - sub_569A */
void Init_queue(void)
{
    int i;

    for (i = MAX_EVENTS; --i; )
        events[i - 1].next = &events[i];
    events[MAX_EVENTS - 1].next = NULL;

    for (i = 1; i < MAX_EVENTS; i++)
        events[i].prev = &events[i - 1];
    events[0].prev = NULL;

    head_p = tail_p = NULL;
    free_p = events;
}

/* 0000:571A - sub_571A */
event_t *Get_queue(void)
{
    event_t *ev_p;

    if (free_p == NULL)
        Error(ERR_INTERNAL, "Get_queue");

    ev_p = free_p;
    free_p = free_p->next;
    ev_p->next = NULL;
    return ev_p;
}

/* 0000:5756 - sub_5756 */
void Del_queue(event_t *ev_p)
{
    if (head_p == ev_p)
        head_p = ev_p->next;

    if (head_p != NULL)
        head_p->prev = NULL;
    else
        tail_p = NULL;

    ev_p->next = free_p;
    if (free_p != NULL)
        free_p->prev = ev_p;
    free_p = ev_p;
}

/* 0000:57A6 - sub_57A6 */
void Insert_action(ACT *act_p)
{
    BYTE     inserted;
    event_t *new_p;
    event_t *ev_p;

    new_p = Get_queue();
    new_p->action = act_p;

    /* Original quirk: single-default switch preserved for QuickC codegen */
    switch (act_p->hdr.type) {
    default:
        new_p->local = 1;
        break;
    }

    new_p->time = (long)act_p->hdr.timer + Get_ticks(0);

    if (tail_p == NULL) {
        tail_p = head_p = new_p;
        new_p->next = new_p->prev = NULL;
    } else {
        ev_p = tail_p;
        inserted = 0;
        while (ev_p != NULL && !inserted) {
            if (ev_p->time <= new_p->time) {
                inserted = 1;
                if (ev_p == tail_p)
                    tail_p = new_p;
                else
                    ev_p->next->prev = new_p;
                new_p->next = ev_p->next;
                ev_p->next = new_p;
                new_p->prev = ev_p;
            }
            ev_p = ev_p->prev;
        }
        if (!inserted) {
            head_p->prev = new_p;
            new_p->next = head_p;
            new_p->prev = NULL;
            head_p = new_p;
        }
    }
}

/* 0000:58AE - sub_58AE */
void Insert_action_list(ACT **act_list)
{
    int i;

    if (act_list != NULL) {
        for (i = 0; act_list[i] != NULL; i++)
            Insert_action(act_list[i]);
    }
}

/* 0000:58F8 - sub_58F8 */
void Str_cypher(char *str)
{
    int i;

    for (i = 0; i < (int)strlen(str); i++) {
        str[i] = (char)((str[i] + g_cypher[i]) % 0x7E);
        if (str[i] < ' ')
            str[i] += ' ';
    }
}

/* 0000:5962 - sub_5962 */
event_t *Do_action(event_t *ev_p)
{
    ACT      *act_p;
    event_t  *wrk_ev_p;
    char      response[MAX_PROMPT_LEN];
    object_t *obj1;
    object_t *obj2;
    int       dx;
    int       dy;

    act_p = ev_p->action;

    switch (act_p->hdr.type) {
    case ACT_NULL:
        break;

    case ACT_SCHEDULE:
        Insert_action_list(act_p->a0.act_list);
        break;

    case ACT_START_OBJ:
        g_objects[act_p->a1.obj].cycle_numb = (BYTE)act_p->a1.cycling;
        g_objects[act_p->a1.obj].cycling = act_p->a1.path_type;
        break;

    case ACT_INIT_OBJXY:
        g_objects[act_p->a2.obj].x = act_p->a2.x;
        g_objects[act_p->a2.obj].y = act_p->a2.y;
        break;

    case ACT_PROMPT:
        Box(0, act_p->a3.prompt);
        Get_line(1, response, MAX_PROMPT_LEN);
        if (act_p->a3.encoded)
            Str_cypher(response);
        if (strstr(response, act_p->a3.response))
            Insert_action_list(act_p->a3.act_pass);
        else
            Insert_action_list(act_p->a3.act_fail);
        Clear_command_line();
        break;

    case ACT_BKGD_COLOR:
        _setbkcolor(act_p->a4.color);
        break;

    case ACT_INIT_OBJVXY:
        g_objects[act_p->a5.obj].vx_curr = (signed char)act_p->a5.vx;
        g_objects[act_p->a5.obj].vy_curr = (signed char)act_p->a5.vy;
        break;

    case ACT_INIT_CARRY:
        g_objects[act_p->a6.obj].carried = act_p->a6.carried;
        break;

    case ACT_INIT_HF_COORD:
        g_objects[act_p->a7.obj].x = g_hero->x - 1;
        g_objects[act_p->a7.obj].y = g_hero->y + g_hero->curr_seq_p->y2 - 1;
        g_objects[act_p->a7.obj].screen = *g_screen_p;
        break;

    case ACT_NEW_SCREEN:
        New_screen(act_p->a8.screen);
        break;

    case ACT_INIT_STATE:
        g_objects[act_p->a9.obj].state = act_p->a9.state;
        break;

    case ACT_INIT_CYCLE:
        g_objects[act_p->a10.obj].path_type = act_p->a10.cycle;
        g_objects[act_p->a10.obj].vx = (char)act_p->a10.vx_step;
        g_objects[act_p->a10.obj].vy = (char)act_p->a10.vy_step;
        break;

    case ACT_TEST_STATE:
        if (g_objects[act_p->a11.obj].state == act_p->a11.state)
            Insert_action_list(act_p->a11.act_pass);
        else
            Insert_action_list(act_p->a11.act_fail);
        break;

    case ACT_TEXT:
        Box(1, act_p->a12.text);
        break;

    case ACT_SWAP_IMAGES:
        Swap_images(act_p->a13.obj1, act_p->a13.obj2);
        break;

    case ACT_COND_SCR:
        if (*g_screen_p == act_p->a14.screen)
            Insert_action_list(act_p->a14.act_pass);
        else
            Insert_action_list(act_p->a14.act_fail);
        break;

    case ACT_HOME_SET:
        /* Original quirk: else-branch omits negation and abs() compared to if-branch; preserved */
        obj1 = &g_objects[act_p->a15.obj1];
        obj2 = &g_objects[act_p->a15.obj2];
        obj1->path_type = 1;
        dx = obj1->x + obj1->curr_seq_p->x1 - obj2->x - obj2->curr_seq_p->x1;
        dy = obj1->y + obj1->curr_seq_p->y1 - obj2->y - obj2->curr_seq_p->y1;
        if (abs(dx) > abs(dy)) {
            obj1->vx_curr = (signed char)(act_p->a15.vx * -((dx < 0) ? -1 : 1));
            obj1->vy_curr = (signed char)(abs(act_p->a15.vy * dy / dx) * -((dy < 0) ? -1 : 1));
        } else {
            obj1->vy_curr = (signed char)(act_p->a15.vy * ((dy < 0) ? -1 : 1));
            obj1->vx_curr = (signed char)((act_p->a15.vx * dx / dy) * ((dx < 0) ? -1 : 1));
        }
        break;

    case ACT_INIT_SEQ:
        g_objects[act_p->a16.obj].curr_seq_p =
            g_objects[act_p->a16.obj].seq_list[act_p->a16.seq_idx].seq_p;
        break;

    case ACT_SET_STATE_BITS:
        g_objects[act_p->a17.obj].state |= (BYTE)act_p->a17.mask;
        break;

    case ACT_CLR_STATE_BITS: /* opcode 0x12: unused in retail HHH.EXE; preserved for byte match */
        g_objects[act_p->a18.obj].state &= (BYTE)(~act_p->a18.mask);
        break;

    case ACT_TEST_STATE_BITS: /* opcode 0x13: unused in retail HHH.EXE; preserved for byte match */
        if ((g_objects[act_p->a19.obj].state & act_p->a19.mask) == act_p->a19.mask)
            Insert_action_list(act_p->a19.act_pass);
        else
            Insert_action_list(act_p->a19.act_fail);
        break;

    case ACT_DEL_EVENTS:
        wrk_ev_p = head_p;
        while (wrk_ev_p != NULL) {
            if (wrk_ev_p->action->hdr.type == act_p->a20.act_type)
                wrk_ev_p->action->hdr.type = ACT_NULL;
            wrk_ev_p = wrk_ev_p->next;
        }
        break;

    case ACT_GAMEOVER:
        g_game_over = 1;
        break;

    case ACT_INIT_HERO_COORD:
        g_objects[act_p->a22.obj].x = g_hero->x;
        g_objects[act_p->a22.obj].y = g_hero->y;
        g_objects[act_p->a22.obj].screen = *g_screen_p;
        break;

    case ACT_END_GAME:
        End_game();
        break;

    case ACT_ADD_POINTS:
        if (!g_points[act_p->a24.point_idx].done) {
            g_score += g_points[act_p->a24.point_idx].val;
            g_points[act_p->a24.point_idx].done = 1;
            Draw_status_line();
        }
        break;

    case ACT_COND_BOX:
        obj1 = &g_objects[act_p->a25.obj];
        dx = obj1->x + obj1->curr_seq_p->x1;
        dy = obj1->y + obj1->curr_seq_p->y2;
        if (dx >= act_p->a25.x1 && dx <= act_p->a25.x2 &&
            dy >= act_p->a25.y1 && dy <= act_p->a25.y2)
            Insert_action_list(act_p->a25.act_pass);
        else
            Insert_action_list(act_p->a25.act_fail);
        break;

    case ACT_PLAY_TUNE:
        g_tune_p = act_p->a26.tune_p;
        break;

    case ACT_ADD_OBJ_SCORE:
        g_score += g_objects[act_p->a27.obj].obj_value;
        Draw_status_line();
        break;

    case ACT_SUB_OBJ_SCORE:
        g_score -= g_objects[act_p->a28.obj].obj_value;
        Draw_status_line();
        break;

    case ACT_COND_CARRY:
        if (g_objects[act_p->a29.obj].carried)
            Insert_action_list(act_p->a29.act_pass);
        else
            Insert_action_list(act_p->a29.act_fail);
        break;

    default:
        Error(ERR_INTERNAL, "Do_action");
        break;
    }

    if (act_p->hdr.type == ACT_NEW_SCREEN)
        return NULL;
    else {
        wrk_ev_p = ev_p->next;
        Del_queue(ev_p);
        return wrk_ev_p;
    }
}

/* 0000:61F6 - sub_61F6 */
void Do_events(void)
{
    unsigned long cur_time;
    event_t      *ev_p;

    cur_time = Get_ticks(0);
    ev_p = head_p;
    while (ev_p != NULL && ev_p->time <= cur_time)
        ev_p = Do_action(ev_p);
}

/* 0000:6240 - sub_6240 */
unsigned long Get_ticks(BYTE update_f)
{
    static unsigned long ticks = 0;    /* DS:0x3E9C */
    static unsigned long old_time = 0; /* DS:0x3EA0 */
    struct timeb  tb;
    unsigned long cur_time;

    if (!update_f)
        return ticks;

    ftime(&tb);
    if (old_time == 0)
        old_time = tb.time << 3;

    cur_time = (tb.time << 3) +
               (unsigned long)((WORD)(tb.millitm << 3) / 1000U);
    if (cur_time - old_time > 0) {
        old_time = cur_time;
        ticks++;
    }
    return ticks;
}

/* 0000:62F4 - sub_62F4 */
void Sync_tick(void)
{
    static unsigned long next_tick = 0; /* DS:0x3EA4 */
    unsigned long cur_tick;

    if (next_tick == 0)
        next_tick = Get_ticks(1);

    while ((cur_tick = Get_ticks(1)) < next_tick)
        ;

    next_tick = ++cur_tick;
}

/* 0000:6354 - sub_6354 */
void Wait_tick(void)
{
    struct timeb  tb;
    unsigned long start_ms;

    ftime(&tb);
    start_ms = tb.time * 1000L + tb.millitm;
    do {
        ftime(&tb);
    } while (start_ms == tb.time * 1000L + tb.millitm);
}

/* 0000:63D6 - sub_63D6 */
void Delay_ms(int ms)
{
    static long          start_sec = 0; /* DS:0x3EA8 (_DATA) */
    static unsigned long end_ms;        /* DS:0x88C2 (_BSS)  */
    struct timeb  tb;
    unsigned long cur_ms;

    ftime(&tb);
    if (start_sec == 0)
        start_sec = tb.time;

    end_ms = (unsigned long)(tb.time - start_sec) * 1000UL +
             tb.millitm + (long)ms;
    do {
        ftime(&tb);
        cur_ms = (unsigned long)(tb.time - start_sec) * 1000UL + tb.millitm;
    } while (cur_ms < end_ms);
}

/* 0000:64AC - sub_64AC */
void New_screen(int screen)
{
    event_t *ev_p;
    event_t *next_p;

    speaker_off();

    ev_p = head_p;
    while (ev_p != NULL) {
        next_p = ev_p->next;
        if (ev_p->local)
            Del_queue(ev_p);
        ev_p = next_p;
    }

    Boss_screen();
    Set_screen(screen);
    load_screen(screen);
    Run_screen_actions(screen);
    Init_screen_display();
}

/* 0000:650C - sub_650C */
void Save_events(int fd)
{
    unsigned long save_time;

    save_time = Get_ticks(0);
    write(fd, &save_time, sizeof(save_time));
    write(fd, &free_p, sizeof(free_p));
    write(fd, &head_p, sizeof(head_p));
    write(fd, &tail_p, sizeof(tail_p));
    write(fd, events, sizeof(events));
}

/* 0000:657C - sub_657C */
void Restore_events(int fd)
{
    unsigned long cur_time;
    unsigned long save_time;
    int           unused_pad;   /* original unused stack slot; preserved for frame layout */
    event_t      *ev_p;

    read(fd, &save_time, sizeof(save_time));
    read(fd, &free_p, sizeof(free_p));
    read(fd, &head_p, sizeof(head_p));
    read(fd, &tail_p, sizeof(tail_p));
    read(fd, events, sizeof(events));

    cur_time = Get_ticks(0);
    ev_p = head_p;
    while (ev_p != NULL) {
        ev_p->time = ev_p->time - save_time + cur_time;
        ev_p = ev_p->next;
    }
}

/* 0000:661C - sub_661C */
void Restore_screen(int screen)
{
    Boss_screen();
    Set_screen(screen);
    load_screen(screen);
    Init_screen_display();
}

/* 0000:663A - sub_663A */
void Swap_images(int obj1, int obj2)
{
    seq_list_t tmp_seq[NUM_SEQ_DIRS];

    memcpy(tmp_seq, g_objects[obj1].seq_list, sizeof(tmp_seq));
    memcpy(g_objects[obj1].seq_list, g_objects[obj2].seq_list, sizeof(tmp_seq));
    memcpy(g_objects[obj2].seq_list, tmp_seq, sizeof(tmp_seq));

    g_objects[obj1].curr_seq_p = g_objects[obj1].seq_list[0].seq_p;
    g_objects[obj2].curr_seq_p = g_objects[obj2].seq_list[0].seq_p;

    g_hero_image = (BYTE)((g_hero_image == 0) ? obj2 : 0);
}
