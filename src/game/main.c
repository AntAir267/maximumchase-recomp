/**
 * Maximum Chase - recompiled game entry point
 *
 * The native program that hosts the recompiled game code. Boot order is the
 * antbox template's (templates/new-game/src/main.c) on a POSIX host:
 *
 *   1. load default.xbe
 *   2. map the Xbox address space (data sections at their original VAs)
 *   3. the emulated APU, USB host controllers, kernel, paths, kernel bridge
 *   4. guest stack, flat dispatch table, hang watchdog
 *   5. call the recompiled entry point
 *
 * XBE (antbox tools.xbe_parser):
 *   Title:       MAXIMUM CHASE (North America), title ID 0x4D53002E
 *   Built:       2003-10-16, XDK 1.0.5558
 *   Debug path:  c:\WORK\chase\chase2\Release\chase2.exe
 *   Base addr:   0x00010000
 *   Entry point: 0x00106591
 *   Code:        .text 1.47 MB, plus D3D, D3DX, XGRPH, DSOUND, PSGSFD*, XPP
 *                and DOLBY sections
 *   Kernel imports: 158
 *
 * Usage: maximumchase [--game-dir DIR] [--save-dir DIR] [--headless]
 *   --game-dir  folder holding default.xbe and Media/ (default: "game")
 *   --save-dir  the Xbox hard disk's save folders
 *               (default: $XDG_DATA_HOME/maximumchase-native/save)
 */

#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <ucontext.h>
#include <unistd.h>
#include <dlfcn.h>
#include <execinfo.h>

#include <xbox/xboxrecomp.h>
#include "recomp/widescreen.h"
#include "video/video_player.h"     /* xbox_HostWindowMain */
#include "usb/ohci.h"               /* xbox_OhciInit */
#include "platform/recomp_env.h"    /* recomp_env */
#if defined(MC_HAVE_ENHANCE)
#include "platform/recomp_exe_dir.h"  /* recomp_exe_dir */
#include "enhance.h"                /* xbox_enhance_init */
#include "enhance_cfg.h"            /* enhance_cfg_report_unused */
#endif
#if defined(XBOXRECOMP_HAVE_OVERLAY)
#include "overlay/xbox_settings.h"  /* settings.toml, the overlay's settings */
#endif
/* antbox's crash and hang reports: <save dir>/crash, with every registered
 * thread sampled when no frame has flipped for a while (RECOMP_HANG_WATCHDOG). */
#if defined(__has_include)
#if __has_include("xbox_crash.h")
#include "xbox_crash.h"
#define MC_HAVE_CRASH_REPORTS 1
#endif
#endif

/* RECOMP_TLS is required: the runtime defines the guest registers
 * thread-local, and a plain extern resolves to the TLS template rather than
 * this thread's copy (Wreckless found this the hard way). */
extern RECOMP_TLS uint32_t g_eax, g_ecx, g_edx, g_esp;
extern RECOMP_TLS uint32_t g_ebx, g_esi, g_edi;
extern ptrdiff_t g_xbox_mem_offset;
extern volatile uint32_t g_icall_trace[16];
extern volatile uint32_t g_icall_trace_idx;

#define MC_ENTRY_POINT      0x00106591u
#define MC_GAME_DIR         "game"
/* D3D's global device pointer (XDK 5558 D3D8, in the D3D section's data).
 * [verified: the most-read absolute operand in the D3D section (195 reads),
 * and the fence wait at 0x00193E51 loads it; tools/d3dscan.py] */
#define MC_D3D_DEVICE_PTR   0x001A86F8u

extern void xbe_entry_point(void);
int recomp_dispatch_init(void);

typedef struct MCPXAPUState MCPXAPUState;
extern MCPXAPUState *mcpx_apu_init_standalone(uint8_t *ram_ptr);
extern MCPXAPUState *g_apu_state;

static char s_game_dir[PATH_MAX];
static char s_save_dir[PATH_MAX];
static char s_xbe_path[PATH_MAX + 16];

/* ── crash report ──────────────────────────────────────────── */

/* The guest's call chain: every lifted call pushes its guest return address
 * onto the guest stack, so scanning up from esp for values inside the code
 * sections recovers it (over-reports; these are FPO frames). */
static void print_guest_stack(void)
{
    const uint32_t *sp;
    int i, shown = 0;

    if (!g_xbox_mem_offset || !g_esp)
        return;
    sp = (const uint32_t *)((uintptr_t)g_xbox_mem_offset + g_esp);
    fprintf(stderr, "  guest stack (return addresses, innermost first):\n");
    for (i = 0; i < 256 && shown < 24; i++) {
        uint32_t v = sp[i];
        if (v > g_xbox_code_lo && v < g_xbox_code_hi) {
            fprintf(stderr, "    [esp+%-4d] 0x%08X\n", i * 4, v);
            shown++;
        }
    }
    if (!shown)
        fprintf(stderr, "    (no return addresses in range)\n");
    fprintf(stderr, "  recent ICALL targets:");
    for (i = 0; i < 16; i++)
        fprintf(stderr, " %08X", g_icall_trace[(g_icall_trace_idx + i) & 15]);
    fprintf(stderr, "\n");
}

static void on_fault(int sig, siginfo_t *si, void *ucv)
{
    ucontext_t *uc = ucv;
    uintptr_t fault = (uintptr_t)si->si_addr;
    void *rip = NULL;
    Dl_info di;

    /* Trapped hardware registers (APU, AC'97, USB OHCI): serviced, and the
     * program counter stepped past the access. */
    if ((sig == SIGSEGV || sig == SIGBUS) && xbox_PosixMmioFault(ucv, fault))
        return;

#if defined(__x86_64__)
    rip = (void *)(uintptr_t)uc->uc_mcontext.gregs[REG_RIP];
#endif
    fprintf(stderr, "\n[CRASH] signal %d at host pc %p, fault addr %p\n",
            sig, rip, si->si_addr);
    if (rip && dladdr(rip, &di) && di.dli_sname)
        fprintf(stderr, "  in %s+0x%lx\n", di.dli_sname,
                (unsigned long)((uintptr_t)rip - (uintptr_t)di.dli_saddr));
    fprintf(stderr, "  guest regs: eax=%08X ecx=%08X edx=%08X esp=%08X\n",
            g_eax, g_ecx, g_edx, g_esp);
    fprintf(stderr, "              ebx=%08X esi=%08X edi=%08X\n",
            g_ebx, g_esi, g_edi);
    if (g_xbox_mem_offset && fault >= (uintptr_t)g_xbox_mem_offset)
        fprintf(stderr, "  guest VA of fault: 0x%08llX\n",
                (unsigned long long)(fault - (uintptr_t)g_xbox_mem_offset));
    print_guest_stack();
    {
        void *bt[32];
        int n = backtrace(bt, 32);
        fprintf(stderr, "  host backtrace:\n");
        backtrace_symbols_fd(bt, n, 2);
    }
    fflush(stderr);
    signal(sig, SIG_DFL);
    raise(sig);
}

static void install_fault_handler(void)
{
    /* Its own stack: a guest stack overflow or a runaway copy can leave the
     * host stack unusable at exactly the moment the report is needed. */
    static uint8_t alt[256 * 1024];
    stack_t ss = { .ss_sp = alt, .ss_size = sizeof alt };
    struct sigaction sa;

    sigaltstack(&ss, NULL);
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = on_fault;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
    sigaction(SIGILL, &sa, NULL);
    sigaction(SIGFPE, &sa, NULL);
}

/* ── boot ──────────────────────────────────────────────────── */

static bool load_xbe(const char *path, void **out_data, size_t *out_size)
{
    FILE *f = fopen(path, "rb");
    long size;
    void *data;

    if (!f) {
        fprintf(stderr, "Cannot open XBE: %s (%s)\n", path, strerror(errno));
        return false;
    }
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size <= 0 || !(data = malloc((size_t)size))) {
        fclose(f);
        return false;
    }
    if (fread(data, 1, (size_t)size, f) != (size_t)size) {
        free(data);
        fclose(f);
        return false;
    }
    fclose(f);
    *out_data = data;
    *out_size = (size_t)size;
    return true;
}

static int boot_and_run(void)
{
    void *xbe_data = NULL;
    size_t xbe_size = 0;

    /* Here, not in main: the alternate signal stack belongs to the thread
     * that runs the guest (xbox_HostWindowMain may start a new one). */
    install_fault_handler();
#if defined(MC_HAVE_CRASH_REPORTS)
    xbox_crash_init(s_save_dir);
    xbox_crash_thread_register("host-main");
#endif

    printf("=== Maximum Chase - Static Recompilation ===\n");
    printf("game dir: %s\nsave dir: %s\n", s_game_dir, s_save_dir);

    if (!load_xbe(s_xbe_path, &xbe_data, &xbe_size))
        return 1;
    printf("XBE loaded: %zu bytes\n", xbe_size);

    if (!xbox_MemoryLayoutInit(xbe_data, xbe_size)) {
        fprintf(stderr, "Xbox memory layout init failed "
                        "(required VA range unavailable?)\n");
        free(xbe_data);
        return 1;
    }
    g_xbox_mem_offset = xbox_GetMemoryOffset();
    printf("Xbox memory mapped at host offset 0x%llX\n",
           (unsigned long long)g_xbox_mem_offset);

    /* The emulated APU walks Xbox physical RAM for voice buffers. Gated on
     * the variable that unmaps its registers: the two halves are useless
     * apart. Wreckless skipped its whole engine init when DirectSoundCreate
     * failed, so this matters for more than sound. */
    if (recomp_env(RENV_AC97_READY) && strcmp(recomp_env(RENV_AC97_READY), "0")) {
        g_apu_state = mcpx_apu_init_standalone((uint8_t *)xbox_GetMemoryBase());
        fprintf(stderr, "[BOOT] emulated APU %s\n",
                g_apu_state ? "up" : "FAILED to initialise");
    }

    /* XAPI is statically linked (the XPP section) and drives the OHCI
     * registers itself, so a pad only exists if the host controllers do. */
    xbox_OhciInit();

    xbox_kernel_init();
    mkdir(s_save_dir, 0755);
    xbox_path_init(s_game_dir, s_save_dir);
    xbox_kernel_bridge_init();

    /* The GPU fence D3D waits on. sub_00193E50 reserves pushbuffer space and
     * spins until the GPU has consumed enough of it:
     *
     *     mov e?x, [0x1A86F8]   ; the D3D device
     *     mov eax, [e?x+0x30]   ; -> what the GPU has consumed
     *     mov ecx, [eax]
     *     mov eax, [e?x+0x2C]   ;    what the title has submitted
     *
     * [verified: tools/d3dscan.py, the one such sequence, at 0x00193E51]
     * The same offsets as XDK 5849 (Double-S.T.E.A.L 2, Burnout 3). Re-read
     * and bounds-checked on every poll, so registering before the device
     * exists is harmless. */
    xbox_Nv2aMirrorFence(MC_D3D_DEVICE_PTR, 0x2Cu, 0x30u);

    /* The vblank count: D3D's GetDisplayFieldStatus (0x001899D0) hands back
     * [device+0x1DE8], which D3D's vblank handler moves (0x0019188A).
     * [verified: byte patterns matching DS2's 0x0012C3C0 and 0x001301FB, both
     * +0x1DE8] Sofdec may pace its films on it [guess]. The runtime stops
     * bumping it once the title moves it. */
    xbox_Nv2aFrameCounter(MC_D3D_DEVICE_PTR, 0x1DE8u);

    /* D3D software methods: the handler is sub_001973F0 [verified: same
     * prologue and 13-way switch as DS2's 0x00134B90; its only caller,
     * 0x001976DB, has DS2's "cmp ebp, 0x100" shape]. It is thiscall on the
     * GPU interrupt's miniport object, whose address is not in the file as a
     * constant (DS2's 0x0013DED8 isn't either): not registered until a run
     * shows it. */

    g_esp = XBOX_STACK_TOP;

    if (!recomp_dispatch_init())
        fprintf(stderr, "[BOOT] flat dispatch unavailable; "
                        "indirect calls will use the binary search\n");

    /* From this thread: the guest registers it samples are thread-local.
     * Inert unless RECOMP_WATCHDOG_SECS is set. */
    xbox_WatchdogStart();
#if defined(MC_HAVE_CRASH_REPORTS)
    xbox_crash_watchdog_start();
#endif

    printf("\nStarting game at entry point 0x%08X...\n", MC_ENTRY_POINT);
    fflush(stdout);
    xbe_entry_point();

    printf("\nGame returned. Cleaning up...\n");
    xbox_kernel_shutdown();
    xbox_MemoryLayoutShutdown();
    free(xbe_data);
    return 0;
}

static void env_default(const char *name, const char *value)
{
    setenv(name, value, 0);
#if defined(XBOXRECOMP_HAVE_OVERLAY)
    xbox_SettingsGameDefault(name, value);      /* what "reset" returns to */
#endif
}

/* The player's settings: <save dir>/settings.toml, read here and written when
 * a setting is changed. Before the defaults, so the file ranks above them; a
 * RECOMP_* variable the user set ranks above both. RECOMP_SETTINGS names
 * another file, or "none". */
static void settings_init(void)
{
#if defined(XBOXRECOMP_HAVE_OVERLAY)
    char path[PATH_MAX + 16];

    snprintf(path, sizeof path, "%s/settings.toml", s_save_dir);
    setenv("RECOMP_SETTINGS", path, 0);
    xbox_SettingsHide(XS_ONLINE_MODE);          /* no online play */
    xbox_SettingsHide(XS_ONLINE_REACTIONS);
    xbox_SettingsInit("maximumchase-native");
#endif
}

/* What this title needs from the runtime: the defaults DS2 and Wreckless
 * settled on, to be confirmed for this game in bring-up. Set before anything
 * in the runtime reads its settings; the environment wins. */
static void runtime_defaults(void)
{
    /* DirectSound checks the AC'97 codec and then drives the APU itself;
     * a failed probe skips the engine's whole init (Wreckless). */
    env_default("RECOMP_AC97_READY", "1");
    /* D3D's vblank interrupt: its handler moves the field count and
     * completes the flips. */
    env_default("RECOMP_VBLANK", "1");
    /* The NV2A pushbuffer executor: without it nothing is drawn. */
    env_default("RECOMP_PB_EXEC", "1");
#if defined(MC_HAVE_ENHANCE)
    /* How the game waited before the enhancements layer was built in: a held
     * flip sleeps, with no spinning before the vblank. Left unset, the layer
     * would add an 8 ms spin (its "Balanced" power mode). */
    env_default("RECOMP_PRESENT_PACING", "sleep");
    env_default("RECOMP_PRESENT_SPIN_LEAD", "0");
#endif
#if defined(XBOXRECOMP_HAVE_VULKAN)
    /* antbox's Vulkan NV2A backend; flips held to the emulated vblank. */
    env_default("RECOMP_PB_BACKEND", "vulkan");
    env_default("RECOMP_FLIP_PACING", "vblank");
#else
    /* Without Vulkan: the title may build its own KEVENTs; give them host
     * events (DS2's upstream build needed it). */
    env_default("RECOMP_TITLE_KEVENTS", "1");
#endif
}

static void absolute(char *out, size_t n, const char *path)
{
    char cwd[PATH_MAX];

    if (path[0] == '/' || !getcwd(cwd, sizeof cwd))
        snprintf(out, n, "%s", path);
    else
        snprintf(out, n, "%s/%s", cwd, path);
}

int main(int argc, char **argv)
{
    const char *game = MC_GAME_DIR, *save = NULL;
    int i;

    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);

    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--game-dir") && i + 1 < argc)
            game = argv[++i];
        else if (!strcmp(argv[i], "--save-dir") && i + 1 < argc)
            save = argv[++i];
        else if (!strcmp(argv[i], "--headless"))
            setenv("RECOMP_HEADLESS", "1", 1);
        else {
            fprintf(stderr, "usage: %s [--game-dir DIR] [--save-dir DIR] [--headless]\n",
                    argv[0]);
            return 2;
        }
    }
    absolute(s_game_dir, sizeof s_game_dir, game);
    if (save) {
        absolute(s_save_dir, sizeof s_save_dir, save);
    } else {
        const char *xdg = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
        char base[PATH_MAX];
        if (xdg && *xdg)
            snprintf(base, sizeof base, "%s/maximumchase-native", xdg);
        else
            snprintf(base, sizeof base, "%s/.local/share/maximumchase-native",
                     home ? home : ".");
        mkdir(base, 0755);
        snprintf(s_save_dir, sizeof s_save_dir, "%s/save", base);
    }
    snprintf(s_xbe_path, sizeof s_xbe_path, "%s/default.xbe", s_game_dir);

    settings_init();
    runtime_defaults();
#if defined(MC_HAVE_ENHANCE)
    /* After the defaults, before anything starts the guest or a backend.
     * xbox_SettingsInit left a cached copy of the environment, made before
     * the defaults: read it again, or the layer misses them. */
    recomp_env_reload();
    xbox_enhance_init(recomp_exe_dir(), NULL);
    enhance_cfg_report_unused();
    {
        int is_1610, wide = enhance_widescreen(&is_1610);
        mc_widescreen_init(wide, is_1610);
    }
#endif
#if defined(XBOXRECOMP_HAVE_OVERLAY)
    xbox_SettingsFinish();
#endif

    /* With RECOMP_FB_WINDOW set this opens the framebuffer window on the
     * main thread and runs the boot on a second one; otherwise it just
     * calls boot_and_run. */
    return xbox_HostWindowMain(boot_and_run);
}
