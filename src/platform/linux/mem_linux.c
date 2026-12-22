/* The Linux preview's memory figures (the TV's own: platform/webos/mem_webos.c). */
#include "platform/mem.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int plat_mem_free_mb(void) {
  if (getenv("SB_FREEMB")) return atoi(getenv("SB_FREEMB"));
  FILE *f = fopen("/proc/meminfo", "r"); if (!f) return -1; char l[128]; int kb = -1; while (fgets(l, sizeof l, f)) if (sscanf(l, "MemAvailable: %d", &kb) == 1) break; fclose(f); return kb < 0 ? -1 : kb / 1024;
}
void plat_mem_self(int *rssMb, int *swapMb) { *rssMb = *swapMb = -1; FILE *f = fopen("/proc/self/statm", "r"); if (!f) return; long a, b; if (fscanf(f, "%ld %ld", &a, &b) == 2) *rssMb = (int)(b * sysconf(_SC_PAGESIZE) >> 20); fclose(f); }
