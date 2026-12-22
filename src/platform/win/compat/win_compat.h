/* The POSIX calls the app is written with, on Windows. Included before every source file of the Windows build (tools/build.sh
   gives it with -include), so the core needs no second version of itself. The parts mingw already has (pthread, dirent,
   unistd, clock_gettime, usleep) are used as they are. Bodies: platform/win/compat_win.c. */
#ifndef SB_WIN_COMPAT_H
#define SB_WIN_COMPAT_H
#define _CRT_RAND_S
#include <winsock2.h>
#include <ws2tcpip.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <io.h>
#include <direct.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <setjmp.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <pthread.h>
/* names windows.h takes that the app uses for its own */
#undef near
#undef far
#undef small
#undef min
#undef max
#undef IN
#undef OUT
#undef ERROR
#undef DELETE
#undef RGB
#undef interface
#undef TEXT
#undef PASSTHROUGH

/* ---- strings, time, environment ---- */
char *strcasestr(const char *h, const char *n);
void *memmem(const void *h, size_t hn, const void *n, size_t nn);
char *wc_strndup(const char *s, size_t n);
#define strndup wc_strndup
struct tm *wc_localtime_r(const time_t *t, struct tm *o);
struct tm *wc_gmtime_r(const time_t *t, struct tm *o);
#undef localtime_r
#undef gmtime_r
#define localtime_r wc_localtime_r
#define gmtime_r wc_gmtime_r
#define timegm _mkgmtime
int wc_setenv(const char *k, const char *v, int over);
#define setenv wc_setenv
#define unsetenv(k) _putenv_s(k, "")

/* ---- files ---- */
#ifndef IFF_RUNNING
#define IFF_RUNNING IFF_UP
#endif
#ifndef O_CLOEXEC
#define O_CLOEXEC _O_NOINHERIT
#endif
#ifndef O_NONBLOCK
#define O_NONBLOCK 0x4000000
#endif
#ifndef O_NOFOLLOW
#define O_NOFOLLOW 0
#endif
#define mkdir(p, m) _mkdir(p)
#define lstat stat
#ifndef S_ISLNK
#define S_ISLNK(m) 0
#endif
int wc_rename(const char *a, const char *b);   /* over an existing file, as POSIX does */
#define rename wc_rename
int wc_close(int fd); ssize_t wc_read(int fd, void *b, size_t n); int wc_dup2(int a, int b); int wc_pipe(int p[2]); int wc_fcntl(int fd, int cmd, ...);
#ifndef SB_OWN_CLOSE   /* (cwmenu.c has a close() of its own) */
#define close wc_close
#else
#define close sb_own_close
#endif
#define read wc_read
#define dup2 wc_dup2
#define pipe wc_pipe
#define fcntl wc_fcntl
#define fsync _commit
#define F_GETFD 1
#define F_SETFD 2
#define F_GETFL 3
#define F_SETFL 4
#define FD_CLOEXEC 1
#undef setvbuf
#define setvbuf(f, b, m, n) (setvbuf)(f, NULL, _IONBF, 0)   /* (only stderr's line buffering is asked for: Windows has none, it would hold the lines back) */
#ifndef AT_FDCWD
#define AT_FDCWD (-100)
#endif
#ifndef UTIME_NOW
#define UTIME_NOW  ((1l << 30) - 1l)
#define UTIME_OMIT ((1l << 30) - 2l)
#endif
int wc_utimensat(int d, const char *p, const struct timespec ts[2], int flags);
#define utimensat wc_utimensat
struct statvfs { unsigned long f_bsize, f_frsize; unsigned long long f_blocks, f_bfree, f_bavail; };
int statvfs(const char *p, struct statvfs *v);
#define PROT_READ 1
#define MAP_PRIVATE 2
#define MAP_FAILED ((void *)-1)
void *mmap(void *a, size_t n, int prot, int flags, int fd, long long off);
int munmap(void *p, size_t n);
#define geteuid() 0
#define getuid() 0

/* ---- processes ---- */
#define RUSAGE_SELF 0
#define PRIO_PROCESS 0
struct rusage { long ru_maxrss; };
int getrusage(int who, struct rusage *r);
#define setpriority(a, b, c) ((void)(c), 0)
#define SYS_gettid 0
#define syscall(...) ((long)GetCurrentThreadId())
#define _SC_PAGESIZE 1
#define _SC_NPROCESSORS_ONLN 2
long sysconf(int k);
#define alarm(s) ((void)(s))
#define major(d) 0
#define minor(d) 0
#define backtrace(f, n) ((void)(f), 0)
#define backtrace_symbols_fd(f, n, d) ((void)(n))

/* ---- libraries: none of the TV's own is here ---- */
#define RTLD_NOW 0
#define RTLD_LOCAL 0
#define RTLD_NOLOAD 0
#define RTLD_DEFAULT NULL
#define dlopen(n, f) ((void *)NULL)
#define dlsym(h, n) ((void *)(uintptr_t)(h))
#define dlclose(h) ((void)(h))
#define dlerror() "not on Windows"

/* ---- signals: Windows ends a program by other means (plat_win.c catches a crash); these stand still ---- */
#define SIGBUS 7
#define SIGALRM 14
#define SIGHUP 1
#define SIGUSR2 12
#define SIGPIPE 13
#define SA_SIGINFO 4
#define SA_RESTART 0
#define SA_ONSTACK 0
typedef struct { void *si_addr; } siginfo_t;
typedef struct { void *ss_sp; int ss_flags; size_t ss_size; } stack_t;
struct sigaction { void (*sa_handler)(int); void (*sa_sigaction)(int, siginfo_t *, void *); int sa_flags; int sa_mask; };
static inline int sigaction(int s, const struct sigaction *a, struct sigaction *o) { (void)s; (void)a; if (o) memset(o, 0, sizeof *o); return 0; }
#define sigemptyset(m) ((void)(m))
#define sigaltstack(a, b) ((void)(a), 0)
#undef pthread_kill
#define pthread_kill(t, s) ((void)(t), (void)(s), 0)
#undef sigjmp_buf
#undef sigsetjmp
#undef siglongjmp
#define sigjmp_buf jmp_buf
#define sigsetjmp(b, m) setjmp(b)
#define siglongjmp longjmp

/* ---- sockets: an int like any other file, told from the C library's own by SOCK_BASE ---- */
#define SOCK_BASE 0x20000000
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
#ifndef SHUT_RD
#define SHUT_RD SD_RECEIVE
#define SHUT_WR SD_SEND
#define SHUT_RDWR SD_BOTH
#endif
int wc_socket(int f, int t, int p); int wc_accept(int s, struct sockaddr *a, socklen_t *l); int wc_bind(int s, const struct sockaddr *a, socklen_t l); int wc_listen(int s, int n);
int wc_connect(int s, const struct sockaddr *a, socklen_t l); int wc_getsockname(int s, struct sockaddr *a, socklen_t *l); int wc_setsockopt(int s, int lv, int o, const void *v, socklen_t l);
int wc_getsockopt(int s, int lv, int o, void *v, socklen_t *l); int wc_shutdown(int s, int how);
ssize_t wc_send(int s, const void *b, size_t n, int f); ssize_t wc_recv(int s, void *b, size_t n, int f);
ssize_t wc_sendto(int s, const void *b, size_t n, int f, const struct sockaddr *a, socklen_t l); ssize_t wc_recvfrom(int s, void *b, size_t n, int f, struct sockaddr *a, socklen_t *l);
int wc_poll(struct pollfd *p, unsigned n, int ms);
#ifdef SB_OWN_SEND   /* (trailer.c and scrobble.c have a send() of their own) */
#define send sb_own_send
#endif
#ifndef SB_COMPAT_BODY
#define socket wc_socket
#define accept wc_accept
#define bind wc_bind
#define listen wc_listen
#define connect wc_connect
#define getsockname wc_getsockname
#define setsockopt wc_setsockopt
#define getsockopt wc_getsockopt
#define shutdown wc_shutdown
#ifndef SB_OWN_SEND
#define send wc_send
#endif
#define recv wc_recv
#define sendto wc_sendto
#define recvfrom wc_recvfrom
#define poll wc_poll
#endif
#ifdef SB_OWN_WORD   /* (third_party/crypto/sha256.h names a type WORD) */
#define WORD sb_own_word
#define BYTE sb_own_byte
#endif
struct ifaddrs { struct ifaddrs *ifa_next; char *ifa_name; unsigned ifa_flags; struct sockaddr *ifa_addr; };
int getifaddrs(struct ifaddrs **o); void freeifaddrs(struct ifaddrs *i);
#endif
