// Wrapper header for libsysmodule.h - stub for CI compilation
// Defines SCE_SYSMODULE_* constants used by the app
#ifndef LIBSYSMODULE_H
#define LIBSYSMODULE_H

#include <stdint.h>

// Sysmodule IDs (matching PS4 SDK definitions)
#define SCE_SYSMODULE_GNM            0x0001
#define SCE_SYSMODULE_VIDEO_OUT      0x0002
#define SCE_SYSMODULE_AUDIO          0x0003
#define SCE_SYSMODULE_PAD            0x0004
#define SCE_SYSMODULE_KBD            0x0005
#define SCE_SYSMODULE_MOUSE          0x0006
#define SCE_SYSMODULE_IME            0x0007
#define SCE_SYSMODULE_NET            0x0008
#define SCE_SYSMODULE_USB            0x0009
#define SCE_SYSMODULE_NP             0x000A

// Return codes
#define SCE_OK                       0
#define SCE_ERROR                   -1

// Function declarations (stubs for CI)
#ifdef __cplusplus
extern "C" {
#endif

int sceSysmoduleLoadModule(int moduleId);
int sceSysmoduleUnloadModule(int moduleId);
int sceSysmoduleIsLoaded(int moduleId);

#ifdef __cplusplus
}
#endif

#endif // LIBSYSMODULE_H