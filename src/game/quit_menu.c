/*
 * quit_menu.c - QUIT, a sixth entry on the game's main menu.
 *
 * The main menu (NEW GAME, CONTINUE, OPTION, SPECIAL, STATUS) is the task
 * handler 0x000CA650: its selection is the first word of its state block
 * (task + 0xC), 0 to 4 [verified: read in code]. It is reached through an
 * indirect call, so recomp_lookup_manual hands out the wrapper here. QUIT is
 * selection 5, where the game's own code draws nothing, does nothing on
 * confirm, and gives 4 on up and 0 on down.
 *
 * Each word is one piece of art, 160x32, in three states: plain, bright, and
 * a glow added over the bright one. QUIT is put together from CONTINUE's
 * letters, the Q an O with a small tail. A asks first, in the letters of the
 * other menus; A again quits, B or moving away takes it back.
 *
 * It leaves as the overlay's Quit game does: the window's own close event, so
 * the settings are written, the window layer waits for the saves, and the
 * program ends with 0. The game itself saves in its save screens and after a
 * chase, not here.
 */
#include "quit_menu.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__has_include)
#if __has_include(<SDL.h>)
#include <SDL.h>
#elif __has_include(<SDL2/SDL.h>)
#include <SDL2/SDL.h>
#endif
#endif

#include "menu_text.h"
#include "recomp_types.h"
#include "recomp_funcs.h"

void recomp_quit_request(const char *why);

#define G_FLAGS_BUSY 0x0048358Cu        /* & 2: no input */
#define G_PAD        0x00BA84D0u
#define G_FILM       0x00928950u        /* the menu's film is running */
#define G_DRAWMODE   0x008A3230u
#define G_SAVES      0x00AC20A4u        /* 1: CONTINUE can be chosen */
#define G_NEW_STAGE  0x00481E34u        /* NEW GAME copies it to the stage, 0x004C1074 (0 to 9) */
#define ST_FRAMES    4u                 /* in the state block: counts while the film runs */
#define ST_LEAVING   0x434u

#define QUIT 5

/* The words: plain art; the bright one is 28 bytes on. */
static const struct { uint32_t plain; float y; } k_words[] = {
    { 0x0032F9B0u, 157.0f }, { 0x0032F95Cu, 190.0f }, { 0x0032FA04u, 223.0f },
    { 0x0032FA58u, 256.0f }, { 0x0032FAACu, 289.0f },
};
#define WORD_X   240.0f
#define QUIT_Y   322.0f
#define WORD_TEX 0x11u

/* CONTINUE's three states, OPTION's the same way 0xA8 on. QUIT's pieces: the
 * art, the part of it (whole pixels), and where it goes from the word's left.
 * The Q and the T's right end come from the ends of words, where the glow
 * around the letters is not cut. */
#define ART_GLOW   0x0032F940u
#define ART_PLAIN  0x0032F95Cu
#define ART_BRIGHT 0x0032F978u
#define OPTION     0xA8u
static const struct { uint32_t art; float x0, x1, y0, y1, x; } k_quit[] = {
    { OPTION, 29.0f,  53.0f,  0.0f,  32.0f, -6.0f },    /* Q, an O */
    { 0,      109.0f, 126.0f, 0.0f,  32.0f, 17.75f },   /* U */
    { 0,      85.0f,  92.0f,  0.0f,  32.0f, 34.5f },    /* I */
    { 0,      70.0f,  83.0f,  0.0f,  11.0f, 41.25f },   /* T's bar */
    { 0,      139.0f, 148.0f, 0.0f,  11.0f, 54.0f },    /* its end: the last E's */
    { 0,      70.0f,  85.0f,  11.0f, 32.0f, 41.25f },   /* its stem */
};
#define QUIT_X   292.0f

static int s_armed;
static int s_stage = -1;

/* A record like the game's (u0 v0 u1 v1, width, height, texture) for a part of
 * one, on the guest stack; g_esp is put back by the caller. */
static uint32_t part(uint32_t art, float x0, float x1, float y0, float y1)
{
    float r[6] = { MEMF(art) + x0, MEMF(art + 4) + y0, MEMF(art) + x1, MEMF(art + 4) + y1, x1 - x0, y1 - y0 };

    g_esp -= 28;
    for (int i = 0; i < 6; i++)
        MEMF(g_esp + 4u * (uint32_t)i) = r[i];
    MEM32(g_esp + 24) = MEM32(art + 24);
    return g_esp;
}

static void quit_word(uint32_t art, uint32_t layer)
{
    uint32_t sp = g_esp, one = mc_f2u(1.0f), half = mc_f2u(0.5f), rect;

    for (unsigned i = 0; i < sizeof k_quit / sizeof *k_quit; i++) {
        uint32_t x = mc_f2u(QUIT_X + k_quit[i].x), y = mc_f2u(QUIT_Y + k_quit[i].y0);

        rect = part(art + k_quit[i].art, k_quit[i].x0, k_quit[i].x1, k_quit[i].y0, k_quit[i].y1);
        if (art == ART_GLOW)
            MC_CALL(000FF9F0, rect, x, y, one, one, layer, 0xFFFFFFFFu, one, 0, WORD_TEX);
        else
            MC_CALL(000FF950, rect, x, y, one, one, layer, 0xFFFFFFFFu, one, 0, WORD_TEX);
        g_esp = sp;
    }
    if (art != ART_GLOW) {              /* the Q's tail: a bit of the I, turned */
        rect = part(art, 87.0f, 90.0f, 10.0f, 20.0f);
        MC_CALL(000FFB50, rect, mc_f2u(QUIT_X + 14.0f), mc_f2u(QUIT_Y + 24.0f), mc_f2u(1.2f), one, layer,
                0xFFFFFFFFu, one, mc_f2u(0.8f), half, half, half, half, WORD_TEX);
        g_esp = sp;
    }
}

/* The game draws the words over the last frames of the menu's film and while
 * it is still; the count is another one on a 50 Hz console. */
static int words_shown(uint32_t state)
{
    uint32_t n = MEM32(state + ST_FRAMES), first = MEMF(0x0020AE40u) == MEMF(0x004821DCu) ? 0x39u : 0x3Cu;

    return n >= first && n < first + 15u;
}

static void draw(int focus)
{
    MEM32(G_DRAWMODE) = 0xA0000000u;
    if (!focus) {
        quit_word(ART_PLAIN, 0x108u);
        return;
    }
    for (int i = 0; i < 5; i++)
        MC_CALL(000FF950, k_words[i].plain, mc_f2u(WORD_X), mc_f2u(k_words[i].y), mc_f2u(1.0f), mc_f2u(1.0f), 0x108u,
                i == 1 && MEM32(G_SAVES) != 1 ? 0xFF404040u : 0xFFFFFFFFu, mc_f2u(1.0f), 0, WORD_TEX);
    quit_word(ART_BRIGHT, 0x108u);
    quit_word(ART_GLOW, 0x109u);
    if (s_armed)
        mc_centred("PRESS A AGAIN TO QUIT", 372.0f);
}

static void quit_game(void)
{
    fprintf(stderr, "[QUIT] main menu\n");
    recomp_quit_request("the main menu's QUIT");
#if defined(SDL_MAJOR_VERSION)
    if (SDL_WasInit(SDL_INIT_VIDEO)) {
        SDL_Event q;

        memset(&q, 0, sizeof q);
        q.type = SDL_QUIT;
        SDL_PushEvent(&q);
        return;
    }
#endif
    exit(0);                            /* no window */
}

static int pressed(uint32_t a, uint32_t b)
{
    uint32_t pad = MEM32(G_PAD);

    return (MC_CALL(000F9F80, pad, a) & 0xFFu) || (MC_CALL(000F9F80, pad, b) & 0xFFu);
}

/* cdecl (task). */
void mc_main_menu(void)
{
    uint32_t state = MEM32(MEM32(g_esp + 4) + 0xC);
    int was = (int16_t)MEM16(state), now;
    int idle = !MEM32(G_FILM) && !MEM32(state + ST_LEAVING) && !(MEM8(G_FLAGS_BUSY) & 2);

    if (words_shown(state))
        draw(was == QUIT);
    if (was != QUIT) {
        s_armed = 0;
    } else if (idle && pressed(8, 4)) {
        MC_CALL(000E0530, 0x26u);
        MEM32(state + 0x438u) = 0;      /* the wait before the demo starts */
        if (s_armed)
            quit_game();
        s_armed = !s_armed;
    } else if (idle && s_armed && pressed(9, 5)) {
        MC_CALL(000E0530, 0x28u);
        s_armed = 0;
    }

    if (s_stage < 0) {                  /* tests: MC_STAGE=1..10, the stage NEW GAME starts */
        const char *e = getenv("MC_STAGE");
        int n = e ? atoi(e) : 0;

        s_stage = n >= 1 && n <= 10 ? n : 0;
    }
    if (s_stage)
        MEM16(G_NEW_STAGE) = (uint16_t)(s_stage - 1);

    sub_000CA650();

    now = (int16_t)MEM16(state);
    if ((was == 4 && now == 0) || (was == 0 && now == 4))
        MEM16(state) = QUIT;
    else if (now != QUIT)
        s_armed = 0;
}
