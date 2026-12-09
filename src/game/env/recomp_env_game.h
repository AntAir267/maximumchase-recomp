/*
 * recomp_env_game.h - Maximum Chase's defaults for runtime keys.
 *
 * Read by antbox's recomp_env.h (RECOMP_ENV_HAVE_GAME_KEYS, set on the
 * recomp_env target in CMakeLists.txt). A default here applies when the
 * environment sets neither the key's new nor its old spelling.
 */
#ifndef MC_RECOMP_ENV_GAME_H
#define MC_RECOMP_ENV_GAME_H

/* No title keys yet. */
#define RECOMP_ENV_GAME_KEYS(X)

/* DS2's (XDK 5849) defaults, to be confirmed here in bring-up [guess]:
 * APU_DSP_ACK: DirectSound waits on the DSP's command doorbell; the runtime
 *   acknowledges it where it finds it (GPSADDR).
 * USB: the title's own XPP driver runs the pads on the emulated OHCI
 *   controller, so a pad only exists with it. */
#define RECOMP_ENV_GAME_DEFAULTS(D) \
    D(APU_DSP_ACK, "auto") \
    D(USB, "1")

#endif
