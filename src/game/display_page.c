/*
 * display_page.c - DISPLAY SETTING: this port's settings as a page of the
 * game's OPTIONS menu, in its own font, colours, brackets, film and sounds.
 *
 * The game's menu screens are tasks: the handler's address at task+8, the
 * state block at task+0xC, called once a frame [verified: sub_000F72E0 and
 * sub_000F8A40 read in code]. Handlers are reached through an indirect call,
 * so recomp_lookup_manual can hand out the functions here:
 *
 *   OPTIONS (0x000F8A40)  wrapped: one more row, DISPLAY SETTING, between
 *     CHEAT CODE and DEFAULT / EXIT. Its selection value is 10. The game's own
 *     code draws no row focused at 10 and does nothing on confirm; up gives 9
 *     and down gives 0, which the wrapper puts right (8, 10, 9 on screen).
 *   PAGE_SETUP, PAGE_HANDLER  our page. Both addresses are in the padding
 *     between two of the game's functions, so nothing else can mean them.
 *
 * The page copies KEY CONFIGURATION (set-up 0x000F72E0, handler 0x000F9880):
 * the same fades, film, input tests and way back. Words are drawn letter by
 * letter with the game's one-sprite call (sub_000FF950) from its own letters
 * (PUBLIC_pics), spaced as in its own words.
 *
 * Confirm on a row starts changing it, left and right change it (at once,
 * where it can be), confirm keeps it, back puts the old value back. EXIT, or
 * back, writes settings.toml and returns to OPTIONS.
 */
#include "display_page.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "menu_text.h"
#include "recomp_types.h"
#include "recomp_funcs.h"

#if defined(XBOXRECOMP_HAVE_OVERLAY) && defined(__has_include)
#if __has_include("overlay/xbox_settings_rows.h")
#include "overlay/xbox_settings_rows.h"
#endif
#endif

#if !defined(XBOX_SETTINGS_HAS_ROWS)

void (*mc_display_page_lookup(uint32_t va))(void)
{
    (void)va;
    return NULL;
}

#else

/* ── the game's functions and variables ────────────────────────────── */

#define OPTIONS_HANDLER  0x000F8A40u
#define OPTIONS_RETURN   0x000F96B0u    /* OPTIONS' set-up when a page returns to it */
#define PAGE_LEAVE       0x000F72A0u    /* after the fade: installs the address in G_NEXT */
#define PAGE_SETUP       0x000F72B1u    /* ours; int3 padding after 0x000F72B0's ret */
#define PAGE_HANDLER     0x000F743Au    /* ours; int3 padding after 0x000F7439's ret */

#define G_FLAGS      0x00874788u        /* 0x140: a fade runs */
#define G_FADE       0x008746E0u
#define G_FADE_OUT   0x00874820u        /* 10 and up: faded out */
#define G_BUSY       0x0048358Cu        /* & 2: no input */
#define G_PAD        0x00BA84D0u
#define G_ROW        0x00BA83C0u        /* OPTIONS' selection (word) */
#define G_NEXT       0x00BA83C4u        /* the page to go to */
#define G_MESSAGE    0x00BA83B0u        /* 1: a yes / no message is up */
#define G_ANSWER     0x00BA8410u
#define G_EDIT       0x00BA84BCu        /* 1: a value is being changed */
#define G_FOOTER     0x00BA84B8u        /* 0 EXIT, 1 DEFAULT */
#define G_TVSIZE     0x00BA8474u        /* 0 type A, else type B (thicker bars) */
#define G_FILM       0x00928950u
#define G_FILM_OBJ   0x00928958u
#define G_FILM_STOP  0x009B04CCu
#define G_FILM_END   0x009B04C8u
#define G_DRAWMODE   0x008A3230u
#define G_PULSE      0x003E57F0u        /* 0..1, the blink of what is being changed */
#define G_PULSE_UP   0x0032CC38u
#define G_BAND_Y     0x00482210u        /* the row marker behind the focused row */
#define G_BAND_ON    0x004C107Cu
#define ST_LEAVING   0x460u             /* in the state block */
#define ST_ENTERING  0x464u

#define SND_MOVE     0x2Au
#define SND_CONFIRM  0x26u
#define SND_BACK     0x28u
#define SND_REFUSED  0x2Cu

#define COL_FOCUS    0xFFFF8700u
#define COL_UNDER    0xFFC05800u        /* under a word that blinks */
#define COL_HELD     0xFF586050u        /* set from outside the game: can't be changed */

static void sound(uint32_t id) { MC_CALL(000E0530, id); }

/* A word with focus: the game draws it in the dark orange, then in the
 * bright one over it, blinking while its value is being changed. */
static float text_focus(const char *s, float x, float y, int editing)
{
    mc_text(s, 0, x, y, 1.25f, LAYER, COL_UNDER, 1.0f);
    return mc_text(s, 0, x, y, 1.25f, LAYER_TOP, COL_FOCUS, editing ? MEMF(G_PULSE) : 1.0f);
}

static void band(float y)
{
    MEMF(G_BAND_Y) = y;
    MEM32(G_BAND_ON) = 1;
}

/* ── input, as the game's handlers test it ─────────────────────────── */

static int held_off(uint32_t state)
{
    return (MEM32(G_FLAGS) & 0x140) || MEM32(state + ST_LEAVING) || MEM32(state + ST_ENTERING)
        || (MEM8(G_BUSY) & 2);
}

static int stick_only(uint32_t pad) { return !MC_CALL(000FA6C0, pad); }

static int press_up(uint32_t pad)
{
    return MC_CALL(000FA020, pad, 0) || (MC_CALL(000FA2F0, pad, 6, 0) && stick_only(pad));
}

static int press_down(uint32_t pad)
{
    return MC_CALL(000FA020, pad, 1) || (MC_CALL(000FA2F0, pad, 6, 1) && stick_only(pad));
}

static int press_left(uint32_t pad)
{
    return MC_CALL(000FA020, pad, 2) || MC_CALL(000FA0A0, pad, 0xE)
        || (MC_CALL(000FA120, pad, 6, 2) && stick_only(pad));
}

static int press_right(uint32_t pad)
{
    return MC_CALL(000FA020, pad, 3) || MC_CALL(000FA0A0, pad, 0xF)
        || (MC_CALL(000FA120, pad, 6, 3) && stick_only(pad));
}

static int press_confirm(uint32_t pad)
{
    return (MC_CALL(000F9F80, pad, 8) & 0xFF) || (MC_CALL(000F9F80, pad, 4) & 0xFF);
}

static int press_back(uint32_t pad)
{
    return (MC_CALL(000F9F80, pad, 9) & 0xFF) || (MC_CALL(000F9F80, pad, 5) & 0xFF);
}

static void go_to(uint32_t state, uint32_t page)
{
    MC_CALL0(0008AB50);                    /* fade out */
    MEM32(state + ST_LEAVING) = 1;
    MEM32(G_NEXT) = page;
}

/* ── the rows ──────────────────────────────────────────────────────── */

static const struct { const char *label; xs_id id; } k_rows[] = {
    { "RESOLUTION",     XS_GRAPHICS_RENDER_SCALE },
    { "WIDESCREEN",     XS_DISPLAY_ASPECT },    /* recomp_hooks.c */
    { "FRAME PACING",   XS_DISPLAY_FRAME_PACING },
    { "ANTI-ALIASING",  XS_GRAPHICS_AA },
    { "TEXTURE FILTER", XS_GRAPHICS_ANISO },
    { "FULL SCREEN",    XS_DISPLAY_FULLSCREEN },
};
#define N_ROWS ((int)(sizeof k_rows / sizeof k_rows[0]))

static int s_list[N_ROWS], s_n;         /* the ones offered here, k_rows indexes */
static int s_row;                       /* 0 .. s_n - 1, then s_n the footer */
static xbox_settings_edit s_edit;

static xs_id row_id(int r) { return k_rows[s_list[r]].id; }

static void row_log(int r, const char *what)
{
    char v[32];

    xbox_SettingRowValue(row_id(r), v, sizeof v);
    fprintf(stderr, "[DISPLAY SETTING] %s %s = %s%s%s\n", what, k_rows[s_list[r]].label, v,
            xbox_SettingRowPending(row_id(r)) ? " (after a restart)" : "",
            xbox_SettingRowInactive(row_id(r)) ? " (held)" : "");
}

/* A row's value in letters the game has: it has no ( or ), so AntBox's
 * "Match screen (1280x800)" is shown as SCREEN 1280X800; and no colon, so
 * 16:9 is 16-9, and 4:3 is OFF. */
static void row_value(int r, char *v, unsigned n)
{
    char in[32], *open;

    xbox_SettingRowValue(row_id(r), v, n);
    if (row_id(r) == XS_DISPLAY_ASPECT) {
        if (!strcmp(v, "4:3"))
            snprintf(v, n, "OFF");
        else if ((open = strchr(v, ':')))
            *open = '-';
        return;
    }
    open = strchr(v, '(');
    if (open && !strncmp(v, "Match screen", 12)) {
        snprintf(in, sizeof in, "%s", open + 1);
        in[strcspn(in, ")")] = 0;
        snprintf(v, n, "SCREEN %s", in);
    }
}

#define VALUE_ROOM 208.0f               /* from a focused value's start to its bracket */

#define ROW_Y(i)   (144.0f + 32.0f * (float)(i))
#define LABEL_END  311.0f               /* labels end here, 1.25 times as wide at 328 */

static void draw_row(int r)
{
    int focus = r == s_row, editing = focus && MEM32(G_EDIT);
    int held = xbox_SettingRowInactive(row_id(r));
    const char *label = k_rows[s_list[r]].label;
    float y = ROW_Y(r), end;
    char v[32];

    row_value(r, v, sizeof v);
    if (focus) {
        float room = VALUE_ROOM / mc_text_width(v, 0, 1.25f);

        band(y - 10.0f);
        text_focus(label, LABEL_END + 17.0f - mc_text_width(label, 0, 1.25f), y - 2.0f, editing);
        mc_sprite(editing ? 0x00330A3Cu : 0x003309CCu, 353.0f, y - 8.0f, 1.25f, LAYER, 0xFFFFFFFFu, 1.0f);
        mc_text_narrow = room < 1.0f ? room : 1.0f;
        end = held ? mc_text(v, 0, 379.0f, y - 2.0f, 1.25f, LAYER_TOP, COL_HELD, 1.0f)
                   : text_focus(v, 379.0f, y - 2.0f, editing);
        mc_text_narrow = 1.0f;
        mc_sprite(editing ? 0x00330A58u : 0x003309E8u, end + 5.0f, y - 8.0f, 1.25f, LAYER, 0xFFFFFFFFu, 1.0f);
    } else {
        mc_text(label, 0, LABEL_END - mc_text_width(label, 0, 1.0f), y, 1.0f, LAYER, COL_NORMAL, 1.0f);
        mc_sprite(0x00330A04u, 329.0f, y - 5.0f, 1.0f, LAYER, 0xFFFFFFFFu, 1.0f);
        end = mc_text(v, 0, 351.0f, y, 1.0f, LAYER, held ? COL_HELD : COL_NORMAL, 1.0f);
        mc_sprite(0x00330A20u, end + 3.0f, y - 5.0f, 1.0f, LAYER, 0xFFFFFFFFu, 1.0f);
    }
}

static void draw_page(void)
{
    int r, pending = 0;

    MEM32(G_DRAWMODE) = 0xA0000000u;
    mc_text("DISPLAY SETTING", 1, 48.0f, 36.0f, 1.0f, LAYER_TOP, COL_NORMAL, 1.0f);
    mc_list(MEM16(G_TVSIZE) ? 0x0037D308u : 0x0037D268u, 1);       /* the black bars */
    for (r = 0; r < s_n; r++) {
        draw_row(r);
        pending |= xbox_SettingRowPending(row_id(r));
    }
    if (s_row < s_n && xbox_SettingRowInactive(row_id(s_row)))
        mc_centred("SET OUTSIDE THE GAME", ROW_Y(s_n) + 24.0f);
    else if (pending)
        mc_centred("CHANGES AFTER A RESTART", ROW_Y(s_n) + 24.0f);

    /* DEFAULT and EXIT, from the game's own lists. */
    if (s_row != s_n) {
        mc_list(0x0034D3F8u, 1);
        mc_list(0x0037ADA8u, 1);
    } else if (!MEM32(G_FOOTER)) {
        mc_list(0x0037ADA8u, 1);
        mc_list(0x0034D710u, 1);
        mc_list(0x0034D818u, 0x65);
        MC_CALL0(0009D620);
    } else {
        mc_list(0x0034D3F8u, 1);
        mc_list(0x0037B288u, 1);
        mc_list(0x0034D8E8u, 0x65);
        MC_CALL0(0009D820);
    }

    /* The blink, as each of the game's pages steps it. */
    if (!MEM32(G_PULSE_UP)) {
        MEMF(G_PULSE) = MEMF(G_PULSE) - 0.05f;
        if (MEMF(G_PULSE) < 0.0f) {
            MEM32(G_PULSE_UP) = 1;
            MEMF(G_PULSE) = 0.0f;
        }
    } else {
        MEMF(G_PULSE) = MEMF(G_PULSE) + 0.05f;
        if (MEMF(G_PULSE) > 1.0f) {
            MEM32(G_PULSE_UP) = 0;
            MEMF(G_PULSE) = 1.0f;
        }
    }
}

/* ── the page's task ───────────────────────────────────────────────── */

/* The film behind the menu. */
static void film_frame(uint32_t *going)
{
    if (!MEM32(G_FILM))
        MC_CALL(000DB420, G_FILM_OBJ, 0x14, 640, 480, mc_f2u(6.0f));
    *going = MC_CALL(000DBFD0, G_FILM_OBJ);
    MEM32(G_FILM) = *going;
    if (!*going)
        MEM32(G_FILM_END) = 1;
}

/* cdecl (task), as 0x000F72E0. */
static void page_setup(void)
{
    uint32_t task = MEM32(g_esp + 4), state = MEM32(task + 0xC);
    int i;

    s_n = 0;
    for (i = 0; i < N_ROWS; i++)
        if (xbox_SettingRowOffered(k_rows[i].id))
            s_list[s_n++] = i;
    s_row = 0;
    for (i = 0; i < s_n; i++)
        row_log(i, "open");

    MEM16(0x00BA83CCu) = 0;
    MEM32(G_FOOTER) = 0;
    MEM32(G_EDIT) = 0;
    MEM32(G_MESSAGE) = 0;
    MEM16(G_ANSWER) = 0;
    MC_CALL(000DA2B0, 0x009288C4u, 640, 480, 1);
    MC_CALL(000DB420, G_FILM_OBJ, 0x14, 640, 480, mc_f2u(6.0f));
    MEM32(G_FILM) = 1;
    MEM32(G_FILM_STOP) = 0;
    MEM32(G_FILM_END) = 0;
    MEM32(G_FILM) = MC_CALL(000DBFD0, G_FILM_OBJ);
    MC_CALL0(0008AB70);                    /* fade in */
    MEM32(state + ST_ENTERING) = 1;
    MEM32(task + 8) = PAGE_HANDLER;
    g_esp += 4;                         /* ret */
}

static void leave(uint32_t state)
{
    xbox_SettingsFlush();
    fprintf(stderr, "[DISPLAY SETTING] closed\n");
    go_to(state, OPTIONS_RETURN);
}

static void step(int dir)
{
    if (xbox_SettingRowStep(row_id(s_row), dir, 1)) {
        row_log(s_row, "set");
        sound(SND_MOVE);
    }
}

static void page_input(uint32_t state)
{
    uint32_t pad = MEM32(G_PAD);
    int up = press_up(pad), down = press_down(pad), left = press_left(pad), right = press_right(pad);
    int i;

    if (MEM32(G_EDIT)) {
        if (press_confirm(pad)) {
            MEM32(G_EDIT) = 0;
            sound(SND_CONFIRM);
        } else if (press_back(pad)) {
            xbox_SettingsEditCancel(&s_edit);
            MEM32(G_EDIT) = 0;
            row_log(s_row, "undone");
            sound(SND_BACK);
        } else if (left != right) {
            step(right ? 1 : -1);
        }
        return;
    }
    if (up != down) {
        s_row = (s_row + (down ? 1 : s_n)) % (s_n + 1);
        MEM32(G_FOOTER) = 0;
        sound(SND_MOVE);
    } else if (s_row == s_n && left != right) {
        MEM32(G_FOOTER) = !MEM32(G_FOOTER);
        sound(SND_MOVE);
    } else if (press_confirm(pad)) {
        if (s_row < s_n) {
            xs_id id = row_id(s_row);
            if (xbox_SettingRowInactive(id)) {
                sound(SND_REFUSED);
                return;
            }
            xbox_SettingsEditBegin(&s_edit, &id, 1);
            MEM32(G_EDIT) = 1;
            sound(SND_CONFIRM);
        } else if (MEM32(G_FOOTER)) {
            sound(SND_CONFIRM);
            for (i = 0; i < s_n; i++) {
                xbox_SettingReset(row_id(i));
                row_log(i, "default");
            }
        } else {
            sound(SND_CONFIRM);
            leave(state);
        }
    } else if (press_back(pad)) {
        sound(SND_BACK);
        leave(state);
    }
}

/* cdecl (task), as 0x000F9880. */
static void page_handler(void)
{
    uint32_t task = MEM32(g_esp + 4), state = MEM32(task + 0xC), going;

    draw_page();
    if (!MEM32(G_FADE))
        MEM32(G_FLAGS) &= ~0x100u;
    if (MEM32(state + ST_ENTERING) && (MC_CALL0(0008AB10) & 0xFF) != 1)
        MEM32(state + ST_ENTERING) = 0;
    if (!held_off(state))
        page_input(state);
    film_frame(&going);
    if (MEM32(G_FADE_OUT) >= 10) {
        MEM32(G_FILM_STOP) = 1;
        MEM32(G_FILM) = 0;
        MEM32(task + 8) = PAGE_LEAVE;
    }
    if (MEM32(state + ST_LEAVING)) {
        MC_CALL0(0008AB10);
        if (MC_CALL0(0008AB20) < 3) {
            MEM32(G_FILM_STOP) = 1;
            MEM32(G_FILM) = 0;
            MEM32(task + 8) = PAGE_LEAVE;
            MEM32(state + ST_LEAVING) = 0;
        }
    }
    g_esp += 4;                         /* ret */
}

/* ── OPTIONS, with one more row ────────────────────────────────────── */

#define OUR_ROW    10
/* 32 under CHEAT CODE; closer with TV SIZE type B, whose black bar starts at 404. */
#define OUR_Y      (MEM16(G_TVSIZE) ? 388.0f : 400.0f)
static const char k_label[] = "DISPLAY SETTING";

/* cdecl (task). */
static void options_handler(void)
{
    uint32_t task = MEM32(g_esp + 4), state = MEM32(task + 0xC);
    uint32_t before = MEM16(G_ROW), after;
    int chosen = before == OUR_ROW && !held_off(state) && MEM32(G_MESSAGE) != 1
        && press_confirm(MEM32(G_PAD));

    MC_CALL(000F8A40, task);

    after = MEM16(G_ROW);
    if (before == 8 && after == 9)              /* down from CHEAT CODE */
        MEM16(G_ROW) = OUR_ROW;
    else if (before == OUR_ROW && after == 0)   /* down from ours */
        MEM16(G_ROW) = 9;
    else if (before == 9 && after == 8)         /* up from the footer */
        MEM16(G_ROW) = OUR_ROW;
    else if (before == OUR_ROW && after == 9)   /* up from ours */
        MEM16(G_ROW) = 8;

    if (before == OUR_ROW) {
        band(OUR_Y - 10.0f);
        text_focus(k_label, 320.0f - mc_text_width(k_label, 0, 1.25f) / 2.0f, OUR_Y - 2.0f, 0);
    } else {
        mc_centred(k_label, OUR_Y);
    }
    if (chosen)
        go_to(state, PAGE_SETUP);
    g_esp += 4;                         /* ret */
}

void (*mc_display_page_lookup(uint32_t va))(void)
{
    switch (va) {
    case OPTIONS_HANDLER: return options_handler;
    case PAGE_SETUP:      return page_setup;
    case PAGE_HANDLER:    return page_handler;
    }
    return NULL;
}

#endif
