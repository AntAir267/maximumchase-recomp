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

#include <stdlib.h>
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

/* The CRI library's idle thread (start routine 0x00111160, made by
 * sub_00111730): it counts 0x00BABD2C up without a pause until the stop flag
 * 0x00BABD44 is set, then sets 0x00BABD48. On the console it only ran when
 * nothing else wanted the one CPU; here it kept a host core busy, 87% of the
 * guest threads' samples [verified: Deck profile, 2026-12-23]. Nothing else
 * reads the counter [verified: Ghidra xrefs], and the stop code
 * (sub_00111310) waits up to a second at a time for the thread to end. So:
 * the same thread, asleep between counts. MC_CRI_IDLE_SPIN=1 runs the
 * original, to compare. stdcall, one argument. */
extern void sub_00111160(void);
void xbox_GuestSleepNs(uint64_t ns);    /* the toolkit's platform/host_time.h */

void mc_cri_idle_thread(void)
{
    const char *spin = getenv("MC_CRI_IDLE_SPIN");

    if (spin && *spin == '1') {
        sub_00111160();
        return;
    }
    while (!MEM32(0x00BABD44u)) {
        MEM32(0x00BABD2Cu) = MEM32(0x00BABD2Cu) + 1;
        RECOMP_BACK_EDGE(0x00111160u);
        xbox_GuestSleepNs(5000000u);
    }
    MEM32(0x00BABD48u) = 1;
    g_eax = 0;
    g_esp += 8;                         /* ret 4 */
}
