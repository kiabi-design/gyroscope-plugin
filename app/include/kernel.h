// Wrapper header for kernel.h - stub for CI compilation
// Defines kernel functions used by the app
#ifndef KERNEL_H
#define KERNEL_H

#include <stdint.h>
#include <stddef.h>

// Thread priority
#define SCE_KERNEL_PRIO_FIFO_DEFAULT  64

// Function declarations (stubs for CI)
#ifdef __cplusplus
extern "C" {
#endif

int sceKernelGetProcessTime(uint64_t* time);
int sceKernelSendNotificationRequest(uint32_t type, const void* request, size_t size, int blocking);
int sceKernelUsleep(uint64_t usec);
int sceKernelNanosleep(const void* req, void* rem);
int sceKernelCreateThread(const char* name, void* entry, int initPriority, size_t stackSize, uint32_t attr, const void* options, int* threadId);
int sceKernelStartThread(int threadId, size_t argsSize, void* args);
int sceKernelWaitThreadEnd(int threadId, void* result, void* timeout);
int sceKernelDeleteThread(int threadId);

#ifdef __cplusplus
}
#endif

#endif // KERNEL_H