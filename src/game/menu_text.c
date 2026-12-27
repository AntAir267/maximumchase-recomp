/* menu_text.c - calls into the game, and words in the letters of its menus. */
#include "menu_text.h"

#include <string.h>

#include "recomp_types.h"
#include "recomp_funcs.h"

uint32_t mc_f2u(float f)
{
    uint32_t u;
    memcpy(&u, &f, 4);
    return u;
}

/* A cdecl call into the game: arguments on the guest stack, which is as it
 * was afterwards. */
uint32_t mc_call(uint32_t va, void (*fn)(void), int n, const uint32_t *arg)
{
    uint32_t sp = g_esp;

    while (n > 0)
        PUSH32(g_esp, arg[--n]);
    PUSH32(g_esp, 0x000F743Au);
    RECOMP_ABI_CALL_RAW(va, fn);
    g_esp = sp;
    return g_eax;
}

/* ── drawing ───────────────────────────────────────────────────────── */

float mc_text_narrow = 1.0f;           /* across only: a value too wide for its place */

void mc_sprite(uint32_t rect, float x, float y, float scale, uint32_t layer,
                   uint32_t colour, float alpha)
{
    MC_CALL(000FF950, rect, mc_f2u(x), mc_f2u(y), mc_f2u(scale * mc_text_narrow), mc_f2u(scale), layer, colour, mc_f2u(alpha), 0, 1);
}

void mc_list(uint32_t sprites, uint32_t texture) { MC_CALL(000FFF50, sprites, texture); }

/* The letters, in the order of their records (28 bytes each), and how far
 * each moves the next one, from the game's own words. '*' is a raised dot,
 * '~' the blank record. */
static const char k_small[] = "A&B-!C,DEFGHIJKLMNOP%.Q?RS~T*U_VWXYZ";
static const float k_small_w[] = {
    15, 16, 15, 12, 8, 14.5f, 8, 15, 15, 15, 15, 15, 11.5f, 15, 14, 12, 19, 15, 16, 15,
    18, 8, 17, 15, 15, 14.5f, 8, 11, 8, 14, 14, 11, 20, 14, 11, 15 };
static const char k_big[] = "AB!C,DEFGH-IJKLMNOPQRS/~T.U_VWXYZ";
static const float k_big_w[] = {
    23, 23, 12, 22, 12, 23, 24, 23, 23, 24, 18, 17.5f, 24, 22, 19, 30, 24, 25, 24, 25,
    24, 24.5f, 20, 12, 16, 12, 22, 22, 17, 34, 23, 16, 23 };
_Static_assert(sizeof k_small - 1 == sizeof k_small_w / sizeof *k_small_w, "small letters");
_Static_assert(sizeof k_big - 1 == sizeof k_big_w / sizeof *k_big_w, "big letters");

/* The record of c (0: none, a space), and its width at scale 1. */
static uint32_t letter(char c, int big, float *w)
{
    const char *set = big ? k_big : k_small, *p;

    if (c >= 'a' && c <= 'z')
        c = (char)(c - 'a' + 'A');
    if (!big && c >= '0' && c <= '9') {
        *w = c == '1' ? 13.5f : 15.0f;
        return 0x0032E2B0u + 28u * (uint32_t)(c - '0');
    }
    p = c == '~' || c == '*' ? NULL : strchr(set, c);
    if (!p || !*p) {
        *w = 7.5f;
        return 0;
    }
    *w = (big ? k_big_w : k_small_w)[p - set];
    return (big ? 0x0032D830u : 0x0032DBE8u) + 28u * (uint32_t)(p - set);
}

/* How far the letter at s (w wide) moves the next one: the game's words leave
 * more room before a T, except after an L. */
static float advance(const char *s, int big, float w)
{
    char c = s[0] & ~0x20, next = s[1] & ~0x20;

    if (next == 'T' && c >= 'A' && c <= 'Z' && c != 'L')
        w += c == 'T' ? (big ? 8.0f : 3.0f) : big ? 6.0f : 4.0f;
    else if (c == 'T' && next == 'U')
        w += big ? 6.0f : 3.0f;
    return w;
}

float mc_text_width(const char *s, int big, float scale)
{
    float x = 0, w;

    for (; *s; s++) {
        letter(*s, big, &w);
        x += advance(s, big, w) * scale;
    }
    return x;
}

float mc_text(const char *s, int big, float x, float y, float scale, uint32_t layer,
                  uint32_t colour, float alpha)
{
    float w;

    for (; *s; s++) {
        uint32_t rect = letter(*s, big, &w);
        if (rect)
            mc_sprite(rect, x, y, scale, layer, colour, alpha);
        x += advance(s, big, w) * scale * mc_text_narrow;
    }
    return x;
}

void mc_centred(const char *s, float y)
{
    mc_text(s, 0, 320.0f - mc_text_width(s, 0, 1.0f) / 2.0f, y, 1.0f, LAYER, COL_NORMAL, 1.0f);
}
