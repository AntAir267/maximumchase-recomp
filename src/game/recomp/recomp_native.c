/**
 * Native replacements for library routines the lifter gets wrong or that are
 * worth running as host code. Each address is listed in
 * config/manual_functions.json, so its generated body is not emitted, and
 * recomp_lookup_manual() (recomp_manual.c) hands out the function here, which
 * is how direct calls reach it too.
 *
 * Calling convention as lifted: on entry g_esp points at the return address,
 * arguments follow it, and the function pops what its `ret` popped.
 */

#include <string.h>

#include "recomp_types.h"

/* memmove / memcpy (the XDK CRT's one routine for both), 0x00156820.
 * cdecl (dst, src, n), returns dst.
 *
 * [verified: func_id names it memmove; its first 33 instructions are DS2's
 * 0x0011C1B0 with only the addresses moved (work/mm_*.txt)]. DS2 replaced
 * that copy because the takedawn lifter cut it short at its inline jump
 * tables, leaving a copy's last words uncopied; a host memmove is right
 * either way, and faster. */
void sub_00156820(void)
{
    uint32_t dst = MEM32(g_esp + 4);
    uint32_t src = MEM32(g_esp + 8);
    uint32_t n   = MEM32(g_esp + 12);

    if (n)
        memmove((void *)XBOX_PTR(dst), (const void *)XBOX_PTR(src), n);
    g_eax = dst;
    g_esp += 4;                         /* ret */
}
