/* Calls into the game, and words in the letters of its menus (menu_text.c). */
#ifndef MC_MENU_TEXT_H
#define MC_MENU_TEXT_H

#include <stdint.h>

/* For guest code's thread only. Needs recomp_funcs.h where used. */
uint32_t mc_f2u(float f);
uint32_t mc_call(uint32_t va, void (*fn)(void), int n, const uint32_t *arg);
#define MC_CALL(va, ...) mc_call(0x##va##u, sub_##va, \
    (int)(sizeof((uint32_t[]){ __VA_ARGS__ }) / sizeof(uint32_t)), (uint32_t[]){ __VA_ARGS__ })
#define MC_CALL0(va) mc_call(0x##va##u, sub_##va, 0, NULL)

#define COL_NORMAL   0xFFA0B496u
#define LAYER        0x108u
#define LAYER_TOP    0x109u

extern float mc_text_narrow;    /* across only: a value too wide for its place */
void mc_sprite(uint32_t rect, float x, float y, float scale, uint32_t layer, uint32_t colour, float alpha);
void mc_list(uint32_t sprites, uint32_t texture);
float mc_text_width(const char *s, int big, float scale);
float mc_text(const char *s, int big, float x, float y, float scale, uint32_t layer, uint32_t colour, float alpha);
void mc_centred(const char *s, float y);

#endif
