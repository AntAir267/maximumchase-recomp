/*
 * recomp_hooks.c - functions of the game wrapped by hand: here, widescreen.
 *
 * regen.sh gives this file to the recompiler (--exclude-manual): a function
 * with `extern void sub_X_gen(void);` keeps its generated body under that
 * name, and every call to it, direct or not, comes to the sub_X here.
 *
 * WIDESCREEN (display.aspect 16:9 or 16:10). The game has no such mode, but a
 * chase is drawn wide already: view 0 is 640x360 at y 64, its camera 16:9,
 * between bars that hold the speed and damage meters [verified: every
 * sub_000D66C0 call of a stage 1 run, 2026-12-24]. So with the setting on:
 *   - that view fills the whole 640x480 frame, with the same 16:9 camera (at
 *     16:10 a little more above and below), and the window shows the frame in
 *     that shape (nv2a_present_frame_aspect_fn);
 *   - the bars are not drawn, and the tints and the fade made for the
 *     640x360 cover the frame;
 *   - everything flat is made narrower by as much as the window widens it, so
 *     it keeps its shape: the two meters against their own edges, an arrow
 *     about its own point, the rest about the middle.
 * Every other frame (menus, films) is shown 4:3. Off, nothing here changes
 * anything.
 */
#include <stdint.h>

#include "recomp_types.h"
#include "widescreen.h"

extern void sub_000D6610_gen(void);     /* every view to its default */
extern void sub_000D66C0_gen(void);     /* (view, params): set one */
extern void sub_001AC253_gen(void);     /* D3DXMatrixPerspectiveFovLH */
extern void sub_000423B0_gen(void);     /* draws a frame of the game */
extern void sub_000E49A0_gen(void);     /* text in the debug font */
extern void sub_001B119A_gen(void);     /* ID3DXSprite::DrawTransform */
extern void sub_000203C0_gen(void);     /* a fade over the picture's strip */
extern void sub_000A80C0_gen(void);     /* the damage meter's bar */
extern void sub_0018CFD0_gen(void);     /* D3DDevice_DrawVerticesUP */

void nv2a_present_frame_aspect_fn(double (*fn)(uint32_t flip));

#define G_SPRITES   0x0091E8A8u         /* this frame's sprites, 0x38 bytes each: */
#define SPRITE      0x38u               /* texture, x, y, colour, source rectangle (4 ints), */
#define G_N_SPRITES 0x008A3284u         /* scale x y, centre x y, angle, flags */
#define G_STRIP     0x0086DAACu         /* how far the strip's edges have moved in */
#define MAX_SPRITES 4096u

static double s_aspect;                 /* the picture's shape in a chase; 0: off */
static float s_k = 1.0f;                /* how much narrower flat things are drawn */
static volatile int s_wide;             /* view 0 is a chase's */
static float s_add[MAX_SPRITES];        /* sprite i: x' = s_k * x + s_add[i] */
static uint8_t s_as_is[MAX_SPRITES];    /* as wide as the frame */
static uint32_t s_n;
static int s_left;                      /* vertices drawn now belong to the left meter */

static double frame_aspect(uint32_t flip)
{
    (void)flip;
    return s_aspect <= 0.0 ? 0.0 : s_wide ? s_aspect : 4.0 / 3.0;
}

void mc_widescreen_init(int wide, int is_1610)
{
    if (!wide)
        return;
    s_aspect = is_1610 ? 16.0 / 10.0 : 16.0 / 9.0;
    s_k = (float)(4.0 / 3.0 / s_aspect);
    nv2a_present_frame_aspect_fn(frame_aspect);
}

void sub_000D6610(void)
{
    s_wide = 0;
    sub_000D6610_gen();
}

void sub_000D66C0(void)
{
    uint32_t view = MEM32(g_esp + 4) & 0xFFFFu, p = MEM32(g_esp + 8);
    int chase = MEM32(p) == 0 && MEM32(p + 4) == 64 && MEM32(p + 8) == 640 && MEM32(p + 12) == 360;

    sub_000D66C0_gen();
    if (view != 0 || s_aspect <= 0.0)
        return;
    s_wide = chase;
    if (chase) {
        MEM32(0x008A3064u) = 0;         /* y, height */
        MEM32(0x008A306Cu) = 480;
    }
}

/* (out, fovy, aspect, near, far). The callers make the aspect from view 0's
 * width and height, now 4:3; the two that pass a number of their own (the
 * reflections' 1.0 and the menu's 1.3333 at 0x000E3410) are left alone. */
void sub_001AC253(void)
{
    uint32_t ret = MEM32(g_esp), out = MEM32(g_esp + 4);
    float a = MEMF(g_esp + 12);
    int ours = s_wide && a > 1.333f && a < 1.334f && !(ret >= 0x000E3410u && ret < 0x000E4000u);

    if (ours)
        MEMF(g_esp + 12) = 16.0f / 9.0f;
    sub_001AC253_gen();
    if (ours)
        MEMF(out + 20) = MEMF(out) * (float)s_aspect;
}

/* Where each of the frame's sprites goes, before they are drawn. */
static void place_sprites(void)
{
    uint32_t n = s_wide ? MEM32(G_N_SPRITES) : 0;

    s_n = n < MAX_SPRITES ? n : MAX_SPRITES;
    for (uint32_t i = 0; i < s_n; i++) {
        uint32_t r = G_SPRITES + i * SPRITE;
        float x = MEMF(r + 4), y = MEMF(r + 8);
        float w = (float)((int32_t)MEM32(r + 24) - (int32_t)MEM32(r + 16)) * MEMF(r + 32);
        float h = (float)((int32_t)MEM32(r + 28) - (int32_t)MEM32(r + 20)) * MEMF(r + 36);

        s_as_is[i] = x <= 0.0f && x + w >= 640.0f;
        if (s_as_is[i]) {
            if (y + h <= 80.0f || y >= 400.0f) {        /* a bar */
                MEMF(r + 36) = 0.0f;
            } else if (h >= 300.0f) {                   /* a tint of the strip, lower with TYPE B */
                MEMF(r + 8) = 0.0f;
                MEMF(r + 36) = MEMF(r + 36) * (480.0f / h);
            }
        } else if (MEMF(r + 48) != 0.0f) {              /* turned: an arrow at a point */
            s_add[i] = (1.0f - s_k) * (x + MEMF(r + 40));
        } else if (y < 64.0f) {                         /* the meters; the left one ends at x 256, */
            s_add[i] = x < 256.0f ? 0.0f : (1.0f - s_k) * 640.0f;   /* a long gun's icon is at 272 */
        } else {
            s_add[i] = (1.0f - s_k) * 320.0f;
        }
    }
}

void sub_000423B0(void)
{
    place_sprites();
    sub_000423B0_gen();
}

/* thiscall (x, y, colour, text, flags). Every frame ends with a debug "0" in
 * black at (0, 450) (sub_00043670), which only the black bar hides. */
void sub_000E49A0(void)
{
    if (s_wide && MEM32(g_esp + 12) == 0xFF000000u) {
        g_eax = 0;
        g_esp += 4 + 5 * 4;
        return;
    }
    sub_000E49A0_gen();
}

/* (this, texture, source rectangle, matrix, colour). The rectangle is the one
 * inside the sprite's record, which tells which sprite this is; the matrix is
 * the caller's own copy, made for this draw. */
void sub_001B119A(void)
{
    uint32_t i = (MEM32(g_esp + 12) - 16u - G_SPRITES) / SPRITE, m = MEM32(g_esp + 16);

    if (s_wide && m && i < s_n && !s_as_is[i]) {
        MEMF(m + 0) = MEMF(m + 0) * s_k;
        MEMF(m + 16) = MEMF(m + 16) * s_k;
        MEMF(m + 48) = MEMF(m + 48) * s_k + s_add[i];
    }
    sub_001B119A_gen();
}

/* It covers y 64 + strip to 416 - strip. */
void sub_000203C0(void)
{
    float strip = MEMF(G_STRIP);

    if (s_wide)
        MEMF(G_STRIP) = -64.0f;
    sub_000203C0_gen();
    if (s_wide)
        MEMF(G_STRIP) = strip;
}

void sub_000A80C0(void)
{
    s_left = s_wide;
    sub_000A80C0_gen();
    s_left = 0;
}

/* (primitive, count, vertices, stride). The meter's vertices are on the
 * caller's stack, made anew for every draw. */
void sub_0018CFD0(void)
{
    if (s_left) {
        uint32_t n = MEM32(g_esp + 8), v = MEM32(g_esp + 12), stride = MEM32(g_esp + 16);

        for (uint32_t i = 0; i < n && i < 16; i++)
            MEMF(v + i * stride) = MEMF(v + i * stride) * s_k;
    }
    sub_0018CFD0_gen();
}
