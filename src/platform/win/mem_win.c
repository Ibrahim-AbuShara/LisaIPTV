/* The PC's memory figures (platform/mem.h). */
#include "platform/mem.h"
#include <psapi.h>
int plat_mem_free_mb(void) { if (getenv("SB_FREEMB")) return atoi(getenv("SB_FREEMB")); MEMORYSTATUSEX m; m.dwLength = sizeof m; return GlobalMemoryStatusEx(&m) ? (int)(m.ullAvailPhys >> 20) : -1; }
void plat_mem_self(int *rssMb, int *swapMb) { PROCESS_MEMORY_COUNTERS c; *swapMb = -1; *rssMb = GetProcessMemoryInfo(GetCurrentProcess(), &c, sizeof c) ? (int)(c.WorkingSetSize >> 20) : -1; }
