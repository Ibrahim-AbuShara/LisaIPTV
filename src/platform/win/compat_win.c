/* The bodies of compat/win_compat.h: POSIX calls the app uses, made from Windows' own. */
#define SB_COMPAT_BODY 1
#include "win_compat.h"
#include <iphlpapi.h>
#include <psapi.h>
#include <sys/utime.h>
#include <stdarg.h>
/* (this file is given the header too, with every name replaced: here the real ones are meant) */
#undef socket
#undef accept
#undef bind
#undef listen
#undef connect
#undef getsockname
#undef setsockopt
#undef getsockopt
#undef shutdown
#undef send
#undef recv
#undef sendto
#undef recvfrom
#undef poll
#undef close
#undef read
#undef dup2
#undef rename
#undef fcntl

/* ---- strings, time, environment ---- */
char *strcasestr(const char *h, const char *n) { size_t l = strlen(n); if (!l) return (char *)h; for (; *h; h++) if (!_strnicmp(h, n, l)) return (char *)h; return NULL; }
void *memmem(const void *h, size_t hn, const void *n, size_t nn) { const char *p = h, *q = n; if (!nn) return (void *)h; if (hn < nn) return NULL;
  for (const char *e = p + (hn - nn); p <= e; p++) { p = memchr(p, q[0], (size_t)(e - p) + 1); if (!p) return NULL; if (!memcmp(p, q, nn)) return (void *)p; } return NULL; }
char *wc_strndup(const char *s, size_t n) { size_t l = strnlen(s, n); char *o = malloc(l + 1); if (o) { memcpy(o, s, l); o[l] = 0; } return o; }
struct tm *wc_localtime_r(const time_t *t, struct tm *o) { if (_localtime64_s(o, (const __time64_t *)t)) { memset(o, 0, sizeof *o); return NULL; } return o; }
struct tm *wc_gmtime_r(const time_t *t, struct tm *o) { if (_gmtime64_s(o, (const __time64_t *)t)) { memset(o, 0, sizeof *o); return NULL; } return o; }
int wc_setenv(const char *k, const char *v, int over) { if (!over && getenv(k)) return 0; return _putenv_s(k, v); }

/* ---- files ---- */
#define IS_SOCK(fd) ((fd) >= SOCK_BASE)
#define S(fd) ((SOCKET)((fd) - SOCK_BASE))
static int sock_err(void) { int e = WSAGetLastError(); errno = e == WSAEWOULDBLOCK || e == WSAETIMEDOUT ? EAGAIN : e == WSAEINTR ? EINTR : e == WSAEADDRINUSE || e == WSAEACCES ? EADDRINUSE : e == WSAEINPROGRESS ? EINPROGRESS : EIO; return -1; }
int wc_rename(const char *a, const char *b) {
  /* (another program, an antivirus for one, can hold a file just written for a moment: tried a few times) */
  for (int i = 0; i < 20; i++) { if (MoveFileExA(a, b, MOVEFILE_REPLACE_EXISTING)) return 0; DWORD e = GetLastError(); if (e != ERROR_ACCESS_DENIED && e != ERROR_SHARING_VIOLATION) { errno = e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? ENOENT : EIO; return -1; } Sleep(10); }
  errno = EACCES; return -1; }
int wc_close(int fd) { if (IS_SOCK(fd)) return closesocket(S(fd)) ? sock_err() : 0; return _close(fd); }
/* a pipe is read as a non-blocking one (the log's: nothing in it is EAGAIN) */
ssize_t wc_read(int fd, void *b, size_t n) {
  if (IS_SOCK(fd)) return wc_recv(fd, b, n, 0);
  HANDLE h = (HANDLE)_get_osfhandle(fd); if (h != INVALID_HANDLE_VALUE && GetFileType(h) == FILE_TYPE_PIPE) { DWORD a = 0; if (PeekNamedPipe(h, NULL, 0, NULL, &a, NULL) && !a) { errno = EAGAIN; return -1; } }
  return _read(fd, b, n > 0x7ffff000 ? 0x7ffff000u : (unsigned)n); }
/* a program without a console starts with no stderr: its FILE may then sit on another number than 2 */
int wc_dup2(int a, int b) { int r = _dup2(a, b); if (b == 2 && _fileno(stderr) != 2 && _fileno(stderr) >= 0) _dup2(a, _fileno(stderr)); return r; }
int wc_pipe(int p[2]) { return _pipe(p, 1 << 20, _O_BINARY | _O_NOINHERIT); }
int wc_fcntl(int fd, int cmd, ...) { va_list ap; va_start(ap, cmd); int v = cmd == F_SETFL || cmd == F_SETFD ? va_arg(ap, int) : 0; va_end(ap);
  if (cmd == F_SETFL && IS_SOCK(fd)) { u_long on = (v & O_NONBLOCK) != 0; return ioctlsocket(S(fd), FIONBIO, &on) ? sock_err() : 0; } return 0; }
int wc_utimensat(int d, const char *p, const struct timespec ts[2], int flags) { (void)d; (void)ts; (void)flags;   /* (used one way: "read now", the change time left alone) */
  HANDLE h = CreateFileA(p, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) return -1;
  FILETIME n; GetSystemTimeAsFileTime(&n); BOOL ok = SetFileTime(h, NULL, &n, NULL); CloseHandle(h); return ok ? 0 : -1; }
int statvfs(const char *p, struct statvfs *v) { ULARGE_INTEGER a, t, f; memset(v, 0, sizeof *v); if (!GetDiskFreeSpaceExA(p, &a, &t, &f)) { errno = ENOENT; return -1; }
  v->f_bsize = v->f_frsize = 4096; v->f_bavail = a.QuadPart / 4096; v->f_blocks = t.QuadPart / 4096; v->f_bfree = f.QuadPart / 4096; return 0; }
void *mmap(void *a, size_t n, int prot, int flags, int fd, long long off) { (void)a; (void)prot; (void)flags; HANDLE m = CreateFileMappingA((HANDLE)_get_osfhandle(fd), NULL, PAGE_READONLY, 0, 0, NULL); if (!m) return MAP_FAILED;
  void *p = MapViewOfFile(m, FILE_MAP_READ, (DWORD)(off >> 32), (DWORD)off, n); CloseHandle(m); return p ? p : MAP_FAILED; }
int munmap(void *p, size_t n) { (void)n; return UnmapViewOfFile(p) ? 0 : -1; }

/* ---- processes ---- */
int getrusage(int who, struct rusage *r) { (void)who; PROCESS_MEMORY_COUNTERS c; if (!GetProcessMemoryInfo(GetCurrentProcess(), &c, sizeof c)) return -1; r->ru_maxrss = (long)(c.PeakWorkingSetSize >> 10); return 0; }
long sysconf(int k) { SYSTEM_INFO i; GetSystemInfo(&i); return k == _SC_PAGESIZE ? (long)i.dwPageSize : (long)i.dwNumberOfProcessors; }

/* ---- sockets ---- */
static int wrap(SOCKET s) { if (s == INVALID_SOCKET) return sock_err(); SetHandleInformation((HANDLE)s, HANDLE_FLAG_INHERIT, 0); if (s >= SOCK_BASE) { closesocket(s); errno = EMFILE; return -1; } return (int)s + SOCK_BASE; }
int wc_socket(int f, int t, int p) { return wrap(socket(f, t, p)); }
/* a socket taken from a non-blocking listener is non-blocking too on Windows, not on Linux: made blocking again */
int wc_accept(int s, struct sockaddr *a, socklen_t *l) { SOCKET c = accept(S(s), a, l); if (c != INVALID_SOCKET) { u_long off = 0; ioctlsocket(c, FIONBIO, &off); } return wrap(c); }
int wc_bind(int s, const struct sockaddr *a, socklen_t l) { return bind(S(s), a, l) ? sock_err() : 0; }
int wc_listen(int s, int n) { return listen(S(s), n) ? sock_err() : 0; }
int wc_connect(int s, const struct sockaddr *a, socklen_t l) { return connect(S(s), a, l) ? sock_err() : 0; }
int wc_getsockname(int s, struct sockaddr *a, socklen_t *l) { return getsockname(S(s), a, l) ? sock_err() : 0; }
int wc_getsockopt(int s, int lv, int o, void *v, socklen_t *l) { return getsockopt(S(s), lv, o, v, l) ? sock_err() : 0; }
int wc_setsockopt(int s, int lv, int o, const void *v, socklen_t l) {
  if (lv == SOL_SOCKET && o == SO_REUSEADDR) { int t = 0; socklen_t tl = sizeof t; getsockopt(S(s), SOL_SOCKET, SO_TYPE, (char *)&t, &tl); if (t == SOCK_STREAM) return 0; }   /* (Windows would give one port to two programs) */
  if (lv == SOL_SOCKET && (o == SO_RCVTIMEO || o == SO_SNDTIMEO) && l == sizeof(struct timeval)) { const struct timeval *t = v; DWORD ms = (DWORD)(t->tv_sec * 1000 + t->tv_usec / 1000); return setsockopt(S(s), lv, o, (const char *)&ms, sizeof ms) ? sock_err() : 0; }
  return setsockopt(S(s), lv, o, v, l) ? sock_err() : 0; }
int wc_shutdown(int s, int how) { return shutdown(S(s), how) ? sock_err() : 0; }
#define CLAMP(n) ((n) > 0x40000000 ? 0x40000000 : (int)(n))
ssize_t wc_send(int s, const void *b, size_t n, int f) { int r = send(S(s), b, CLAMP(n), f); return r < 0 ? sock_err() : r; }
ssize_t wc_recv(int s, void *b, size_t n, int f) { int r = recv(S(s), b, CLAMP(n), f); return r < 0 ? sock_err() : r; }
ssize_t wc_sendto(int s, const void *b, size_t n, int f, const struct sockaddr *a, socklen_t l) { int r = sendto(S(s), b, CLAMP(n), f, a, l); return r < 0 ? sock_err() : r; }
ssize_t wc_recvfrom(int s, void *b, size_t n, int f, struct sockaddr *a, socklen_t *l) { int r = recvfrom(S(s), b, CLAMP(n), f, a, l); return r < 0 ? sock_err() : r; }
/* sockets through WSAPoll; one pipe (the log's) by looking into it */
int wc_poll(struct pollfd *p, unsigned n, int ms) {
  if (n == 1 && !IS_SOCK((int)p->fd)) { HANDLE h = (HANDLE)_get_osfhandle((int)p->fd); p->revents = 0;
    for (int t = 0;; t += 10) { DWORD a = 0; if (!PeekNamedPipe(h, NULL, 0, NULL, &a, NULL)) { p->revents = POLLHUP; return 1; } if (a) { p->revents = POLLIN; return 1; } if (t >= ms) return 0; Sleep(10); } }
  WSAPOLLFD q[16]; if (n > 16) { errno = EINVAL; return -1; }
  for (unsigned i = 0; i < n; i++) { q[i].fd = S((int)p[i].fd); q[i].events = p[i].events & (POLLIN | POLLOUT); q[i].revents = 0; }
  int r = WSAPoll(q, n, ms); if (r < 0) return sock_err(); for (unsigned i = 0; i < n; i++) p[i].revents = q[i].revents; return r; }
int getifaddrs(struct ifaddrs **o) { *o = NULL; ULONG sz = 32768; IP_ADAPTER_ADDRESSES *a = malloc(sz);
  ULONG r = a ? GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, NULL, a, &sz) : ERROR_OUTOFMEMORY;
  if (r == ERROR_BUFFER_OVERFLOW) { free(a); a = malloc(sz); r = a ? GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, NULL, a, &sz) : ERROR_OUTOFMEMORY; }
  if (r) { free(a); return -1; }
  for (IP_ADAPTER_ADDRESSES *x = a; x; x = x->Next) for (IP_ADAPTER_UNICAST_ADDRESS *u = x->FirstUnicastAddress; u; u = u->Next) {
    struct { struct ifaddrs i; struct sockaddr_in s; char n[128]; } *e = calloc(1, sizeof *e); if (!e || u->Address.iSockaddrLength > (int)sizeof e->s) { free(e); continue; }
    memcpy(&e->s, u->Address.lpSockaddr, (size_t)u->Address.iSockaddrLength); snprintf(e->n, sizeof e->n, "%s", x->AdapterName); e->i.ifa_addr = (struct sockaddr *)&e->s; e->i.ifa_name = e->n;
    e->i.ifa_flags = (x->OperStatus == IfOperStatusUp ? IFF_UP : 0) | (x->IfType == IF_TYPE_SOFTWARE_LOOPBACK ? IFF_LOOPBACK : 0); e->i.ifa_next = *o; *o = &e->i; }
  free(a); return 0; }
void freeifaddrs(struct ifaddrs *i) { while (i) { struct ifaddrs *n = i->ifa_next; free(i); i = n; } }
