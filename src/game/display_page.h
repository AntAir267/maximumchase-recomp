/* display_page.h - the port's settings in the game's own OPTIONS menu. */
#ifndef MC_DISPLAY_PAGE_H
#define MC_DISPLAY_PAGE_H

#include <stdint.h>

/* The handler for a guest address of the options menu that this file adds or
 * wraps, or NULL (recomp_lookup_manual). NULL always in a build whose toolkit
 * has no settings or no setting rows: the menu is then the game's own. */
void (*mc_display_page_lookup(uint32_t va))(void);

#endif
