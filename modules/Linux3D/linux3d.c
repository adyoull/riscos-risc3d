/* Linux3D: the RISC3D driver for RISC OS on Linux.

   Each RISC3D context is a connection to the image's rol-3d helper (the
   abstract socket "rol-3d"), which makes a renderer for it on Linux's
   graphics driver and sends back the memory the two share: Linux3D maps
   it into RISC OS, and Mesa's front end writes its commands there. After
   that this module is only called to wake the renderer (one byte down the
   socket) or to wait for it (a byte down, a byte back).

   0.02: registered as a driver that may draw in software (flags bit 1),
   RISC3D asks it which (entry reason 3): rol-3d 0.7 on answers on the
   abstract socket "rol-3d-info" with "GPU ..." or "software ...". An
   older rol-3d has no such socket: then it says GPU, as before.

   0.06: shared contexts (RISC3D 0.06's Open flag bit 0; registered with
   flags bit 2). rol-3d 0.20 on sends its context process's pid with the
   memory ("OK bytes pid"); a context sharing another's objects is opened
   on that process's own socket, "rol-3d-<pid>", and is a thread there
   with an EGL context in the other's share group. Whether rol-3d can (its
   "rol-3d-info" answer ends ";share") is reason 3's r1 bit 0.

   0.09: the memory a context shares with its renderer is a dynamic area
   ("Linux3D context N"), backed by rol-3d's file (OS_DynamicArea 29 on
   RISC OS on Linux). It was mapped with Linux's mmap alone, which RISC OS
   didn't know of, so MWC's worker cores (another Linux process, which
   follows RISC OS's own map changes) didn't have it, and a program that
   drew from a worker aborted (the web browser, 31 Dec 2026). See map_area.

   0.08: the programs' names in the statistics come from
   TaskManager_TaskNameFromHandle (&42680). 0.07 called &42681
   (EnumerateTasks) and aborted as soon as a program had a context.
   0.07: statistics for RISC3D_Statistics (flags bit 5, entry reason 6),
   for !RISC3DStats and the stats panel in games. rol-3d 0.21 on answers
   on the abstract socket "rol-3d-stats" with what Linux's kernel knows of
   each context process's GPU work (its DRM fdinfo: time on each engine,
   memory), the GPU's clock and temperature and the memory it may use; or
   "software ..." when Linux draws in software, which is an error here (no
   GPU figures). Each process is a client, with the RISC OS task that
   opened its first context. Also: rol-3d's error text was copied from 3
   bytes past the end of its buffer.

   Copyright (c) 2026 Andrew Youll. MIT licence (see LICENSE). */

#include "cmodule.h"
/* (the module build has no <stdint.h>) */
typedef unsigned int uint32_t;
typedef int int32_t;
typedef unsigned long long uint64_t;
typedef long long int64_t;
#define R3D_STATS_NO_STDINT
#include "../../lib/r3d_stats.h"
_Static_assert (sizeof (struct r3d_stats) == 288 && sizeof (struct r3d_client) == 56, "RISC3D's statistics block");

#define IXSupport_LinuxSyscall	0x59EC0
#define RISC3D_Register		0x5AF81		/* RISC3D_Register (allocated) */
#define NR_read		3
#define NR_write	4
#define NR_close	6
#define NR_access	33
#define NR_munmap	91
#define NR_fcntl64	221
#define F_DUPFD_CLOEXEC	1030
#define OS_DynamicArea	0x66
#define NR_mmap2	192
#define NR_socket	281
#define NR_connect	283
#define NR_recvmsg	297
#define O_CLOEXEC	02000000
#define MSG_CMSG_CLOEXEC 0x40000000
#define MAXCTX 32

void driver_entry (void);

/* da: the dynamic area's number, or 0 if the memory is only mapped with
   Linux's mmap (an older ROM); file: rol-3d's memory, kept open for as
   long as it's mapped; own: the file RISC OS made for the area */
static struct { int used, sock, pid, shares, da, file, own; unsigned area, bytes, wakes, waits, task; } ctx[MAXCTX];
static int registered;

ERROR_BLOCK (err_nohelper, 0x823C00, "Linux's 3D helper isn't running (rol-3d)");
ERROR_BLOCK (err_gone, 0x823C01, "Linux's 3D renderer for this context has gone");
ERROR_BLOCK (err_full, 0x823C02, "Too many Linux3D contexts");
ERROR_BLOCK (err_map, 0x823C03, "Linux3D couldn't map the renderer's memory");
ERROR_BLOCK (err_notrol, 0x823C05, "Linux3D is the 3D driver for RISC OS on Linux only");
ERROR_BLOCK (err_norol3d, 0x823C06, "Linux3D needs Linux's riscos-risc3d package (rol-3d), which isn't installed");
ERROR_BLOCK (err_oldhelper, 0x823C07, "Linux's rol-3d is too old to share objects between contexts (riscos-risc3d 0.23 on is needed)");
ERROR_BLOCK (err_software, 0x823C08, "Linux draws in software here, so there are no GPU figures");
ERROR_BLOCK (err_nostats, 0x823C09, "Linux's rol-3d is too old to give GPU figures (riscos-risc3d 0.24-1 on is needed)");
static struct { int errnum; char errmess[240]; } err_helper = { 0x823C04, "" };
#define Wimp_ReadSysInfo	0x400F2
#define TaskManager_TaskNameFromHandle 0x42680	/* (0.08: 0.07 had &42681, TaskManager_EnumerateTasks) */

static int
lsys (int nr, unsigned a, unsigned b, unsigned c, unsigned d, unsigned e, unsigned f)
{
  regs r = {{ a, b, c, d, e, f, 0, (unsigned) nr }};
  if (swix_regs (IXSupport_LinuxSyscall, &r))
    return -38;
  return (int) r.r[0];
}

/* one byte each way; interrupted calls (RISC OS's timer) go again */
static int
put_byte (int s, char c)
{
  for (;;)
    {
      int n = lsys (NR_write, (unsigned) s, (unsigned) &c, 1, 0, 0, 0);
      if (n == 1)
	return 1;
      if (n != -4 /* EINTR */ && n != -11 /* EAGAIN */)
	return 0;
    }
}

static int
get_byte (int s)
{
  char c;
  for (;;)
    {
      int n = lsys (NR_read, (unsigned) s, (unsigned) &c, 1, 0, 0, 0);
      if (n == 1)
	return 1;
      if (n != -4 && n != -11)
	return 0;
    }
}

static int
da_file (int da, int fd)
{
  /* OS_DynamicArea 29 (RISC OS on Linux's own): the area is backed by
     Linux file fd (-1: no change); returns the file it had, or -1 */
  regs r = {{ 29, (unsigned) da, (unsigned) fd, (unsigned) -1 }};
  if (swix_regs (OS_DynamicArea, &r))
    return -1;
  return (int) r.r[3];
}

static void
da_remove (int da)
{
  regs r = {{ 1, (unsigned) da }};
  swix_regs (OS_DynamicArea, &r);
}

/* (0.09) Maps rol-3d's file fd for context i, and takes fd over.

   MWC's worker cores are another Linux process for each task. It has
   RISC OS's dynamic areas from their files: it reads /proc/<pid>/maps and
   opens the file through RISC OS's /proc/<pid>/fd, when a worker first
   touches an area or when RISC OS's map change ring (ROM 5.31-36) says it
   has changed. So the file must stay open (0.08 closed it), and the change
   must be RISC OS's own. An empty area is made and its file replaced by
   rol-3d's. Area files are numbered from 1024: low numbers are RISC OS's
   interrupt and Wimp slot numbers.

   Where RISC OS can't (a ROM before 5.31-34: areas have no files), the
   memory is mapped as before, with the file kept open. */
static int
map_area (int i, int fd, unsigned bytes)
{
  int high = lsys (NR_fcntl64, (unsigned) fd, F_DUPFD_CLOEXEC, 1024, 0, 0, 0);
  if (high >= 0)
    {
      lsys (NR_close, (unsigned) fd, 0, 0, 0, 0, 0);
      fd = high;
    }
  ctx[i].file = fd;
  ctx[i].da = 0;
  ctx[i].bytes = bytes;
  char name[24] = "Linux3D context ";
  int n = 16;
  if (i + 1 >= 10)
    name[n++] = (char) ('0' + (i + 1) / 10);
  name[n++] = (char) ('0' + (i + 1) % 10);
  name[n] = 0;
  /* size 0; flags: can't be dragged, any mode may read and write */
  regs a = {{ 0, (unsigned) -1, 0, (unsigned) -1, 0x80, bytes, 0, 0, (unsigned) name }};
  if (!swix_regs (OS_DynamicArea, &a))
    {
      int da = (int) a.r[1];
      int own = a.r[5] >= bytes ? da_file (da, -1) : -1;
      if (own >= 0)
	{
	  da_file (da, fd);
	  /* (it gives no error if Linux wouldn't map it: ask) */
	  if (da_file (da, -1) == fd)
	    {
	      ctx[i].da = da;
	      ctx[i].own = own;
	      ctx[i].area = a.r[3];
	      return 1;
	    }
	}
      da_remove (da);
    }
  int m = lsys (NR_mmap2, 0, bytes, 3 /* read, write */, 1 /* MAP_SHARED */, (unsigned) fd, 0);
  if ((unsigned) m < 0xfffff000u)
    {
      ctx[i].area = (unsigned) m;
      return 1;
    }
  lsys (NR_close, (unsigned) fd, 0, 0, 0, 0, 0);
  return 0;
}

static void
unmap_area (int i)
{
  if (ctx[i].da)
    {
      /* the area's own, empty file back first. Removing an area shrinks
	 its file to nothing: rol-3d's would go from under the renderer,
	 which may still be drawing (or be another context's too), and RISC
	 OS would count pages free that it never took */
      da_file (ctx[i].da, ctx[i].own);
      if (da_file (ctx[i].da, -1) == ctx[i].own)
	da_remove (ctx[i].da);
      /* (else it's left: an area too many is better than that) */
    }
  else
    lsys (NR_munmap, ctx[i].area, ctx[i].bytes, 0, 0, 0, 0);
  lsys (NR_close, (unsigned) ctx[i].file, 0, 0, 0, 0, 0);
}

static oserror *
ctx_open (regs *r)
{
  int i;
  for (i = 0; i < MAXCTX && ctx[i].used; i++)
    ;
  if (i == MAXCTX)
    return ERR (err_full);
  /* the abstract name: "rol-3d", or (sharing context r2's objects, 0.06)
     its process's "rol-3d-<pid>" */
  char addr[32] = "\1\0\0rol-3d";
  unsigned alen = 2 + 7;
  unsigned sh = r->r[2] - 1;
  if (r->r[1] & 1)
    {
      if (sh >= MAXCTX || !ctx[sh].used)
	return ERR (err_gone);
      if (!ctx[sh].pid)
	return ERR (err_oldhelper);
      char dig[12];
      int nd = 0;
      for (unsigned p = (unsigned) ctx[sh].pid; p && nd < 11; p /= 10)
	dig[nd++] = (char) ('0' + p % 10);
      addr[alen++] = '-';
      while (nd)
	addr[alen++] = dig[--nd];
    }
  int s = lsys (NR_socket, 1 /* AF_UNIX */, 1 /* SOCK_STREAM */ | O_CLOEXEC, 0, 0, 0, 0);
  if (s < 0 || lsys (NR_connect, (unsigned) s, (unsigned) addr, alen, 0, 0, 0) != 0)
    {
      if (s >= 0)
	lsys (NR_close, (unsigned) s, 0, 0, 0, 0, 0);
      return r->r[1] & 1 ? ERR (err_gone) : ERR (err_nohelper);
    }
  /* "OK bytes" with the memory's file, or "ERR why" */
  char rep[240];
  struct { unsigned len; int level, type; int fd; } cm = { 16, 0, 0, -1 };
  struct { void *base; unsigned len; } iov = { rep, sizeof rep - 1 };
  struct { void *name; unsigned namelen; void *iov; unsigned iovlen; void *control; unsigned controllen; int flags; }
    mh = { 0, 0, &iov, 1, &cm, 16, 0 };
  memset (rep, 0, sizeof rep);
  int n;
  do
    n = lsys (NR_recvmsg, (unsigned) s, (unsigned) &mh, MSG_CMSG_CLOEXEC, 0, 0, 0);
  while (n == -4);
  int fd = mh.controllen >= 16 && cm.level == 1 && cm.type == 1 ? cm.fd : -1;
  if (n < 3 || rep[0] != 'O' || fd < 0)
    {
      lsys (NR_close, (unsigned) s, 0, 0, 0, 0, 0);
      if (fd >= 0)
	lsys (NR_close, (unsigned) fd, 0, 0, 0, 0, 0);
      if (n > 4 && rep[0] == 'E')
	{
	  /* (0.07: no further than rep's end; it read 3 bytes past it) */
	  memcpy (err_helper.errmess, rep + 4, sizeof rep - 4);
	  return (oserror *) &err_helper;
	}
      return ERR (err_gone);
    }
  unsigned bytes = 0, pid = 0;
  const char *p = rep + 3;
  for (; *p >= '0' && *p <= '9'; p++)
    bytes = bytes * 10 + (unsigned) (*p - '0');
  /* (rol-3d 0.20 on: " pid") */
  if (*p == ' ')
    for (p++; *p >= '0' && *p <= '9'; p++)
      pid = pid * 10 + (unsigned) (*p - '0');
  if (!bytes)
    lsys (NR_close, (unsigned) fd, 0, 0, 0, 0, 0);
  if (!bytes || !map_area (i, fd, bytes))
    {
      lsys (NR_close, (unsigned) s, 0, 0, 0, 0, 0);
      return ERR (err_map);
    }
  ctx[i].used = 1;
  ctx[i].sock = s;
  ctx[i].wakes = ctx[i].waits = 0;
  ctx[i].pid = (int) pid;
  ctx[i].shares = r->r[1] & 1 ? (int) sh + 1 : 0;
  /* (0.07) the task that opened it, for the statistics' clients */
  regs t = {{ 5 }};
  ctx[i].task = swix_regs (Wimp_ReadSysInfo, &t) ? 0 : t.r[0];
  r->r[0] = (unsigned) i + 1;
  r->r[1] = ctx[i].area;
  r->r[2] = bytes;
  return 0;
}

static void
ctx_close (int i)
{
  lsys (NR_close, (unsigned) ctx[i].sock, 0, 0, 0, 0, 0);	/* the renderer ends */
  unmap_area (i);
  ctx[i].used = 0;
}

/* reason 3: does Linux draw in software? r0 = 1 if so, 0 on a GPU, 2 not
   known (no helper, or one older than 0.7); r1 bit 0: contexts can share
   objects (rol-3d 0.20 on) */
static oserror *
describe (regs *r)
{
  r->r[0] = 2;
  r->r[1] = 0;
  int s = lsys (NR_socket, 1 /* AF_UNIX */, 1 /* SOCK_STREAM */ | O_CLOEXEC, 0, 0, 0, 0);
  static const char addr[] = "\1\0\0rol-3d-info";	/* abstract name */
  if (s < 0)
    return 0;
  if (lsys (NR_connect, (unsigned) s, (unsigned) addr, 2 + 12, 0, 0, 0) == 0)
    {
      /* "GPU ..." or "software ..."; ";share" at the end (0.20 on) */
      char b[240];
      unsigned got = 0;
      for (;;)
	{
	  int n = lsys (NR_read, (unsigned) s, (unsigned) (b + got), sizeof b - 1 - got, 0, 0, 0);
	  if (n == -4 || n == -11)
	    continue;
	  if (n <= 0)
	    break;
	  got += (unsigned) n;
	  if (got >= sizeof b - 1 || !b[got - 1])
	    break;
	}
      b[got] = 0;
      char c = b[0];
      r->r[0] = !got ? 2 : c == 's' ? 1 : c == 'G' ? 0 : 2;
      for (unsigned k = 0; k + 6 <= got; k++)
	if (b[k] == ';' && b[k + 1] == 's' && b[k + 2] == 'h' && b[k + 3] == 'a' && b[k + 4] == 'r' && b[k + 5] == 'e')
	  r->r[1] = 1;
    }
  lsys (NR_close, (unsigned) s, 0, 0, 0, 0, 0);
  return 0;
}

/* (0.07) reason 6: RISC3D_Statistics, from rol-3d's "rol-3d-stats" */
static int
eq (const char *a, const char *b)
{
  while (*a && *a == *b)
    a++, b++;
  return *a == *b;
}

static int
starts (const char *s, const char *with)
{
  while (*with && *s == *with)
    s++, with++;
  return !*with;
}

static int
word (const char **p, char *out, int n)
{
  while (**p == ' ')
    (*p)++;
  int k = 0;
  while (**p && **p != ' ' && **p != '\n')
    {
      if (k < n - 1)
	out[k++] = **p;
      (*p)++;
    }
  out[k] = 0;
  return k;
}

static uint64_t
number (const char **p)
{
  while (**p == ' ')
    (*p)++;
  uint64_t v = 0;
  int neg = **p == '-';
  if (neg)
    (*p)++;
  for (; **p >= '0' && **p <= '9'; (*p)++)
    v = v * 10 + (uint64_t) (**p - '0');
  return neg ? (uint64_t) -(int64_t) v : v;
}

static oserror *
statistics (regs *r)
{
  static char b[8192];
  int s = lsys (NR_socket, 1 /* AF_UNIX */, 1 /* SOCK_STREAM */ | O_CLOEXEC, 0, 0, 0, 0);
  static const char addr[] = "\1\0\0rol-3d-stats";	/* abstract name */
  if (s < 0)
    return ERR (err_nostats);
  if (lsys (NR_connect, (unsigned) s, (unsigned) addr, 2 + 13, 0, 0, 0) != 0)
    {
      lsys (NR_close, (unsigned) s, 0, 0, 0, 0, 0);
      return ERR (err_nostats);
    }
  unsigned got = 0;
  for (;;)
    {
      int n = lsys (NR_read, (unsigned) s, (unsigned) (b + got), sizeof b - 1 - got, 0, 0, 0);
      if (n == -4 || n == -11)
	continue;
      if (n <= 0)
	break;
      got += (unsigned) n;
      if (got >= sizeof b - 1 || !b[got - 1])
	break;
    }
  lsys (NR_close, (unsigned) s, 0, 0, 0, 0, 0);
  b[got] = 0;
  if (got >= 8 && starts (b, "software"))
    return ERR (err_software);
  if (got < 14 || !starts (b, "rol-3d-stats 1"))
    return ERR (err_nostats);

  struct r3d_stats *st = (struct r3d_stats *) r->r[1];
  unsigned size = r->r[2];
  unsigned head = (unsigned) sizeof (struct r3d_stats);
  if (size < head)
    {
      r->r[2] = head;
      return 0;
    }
  st->version = R3D_STATS_VERSION;
  st->flags = R3D_STATS_CLIENTS;
  unsigned room = (size - head) / (unsigned) sizeof (struct r3d_client), nc = 0, wanted = 0;
  uint64_t used = 0;
  for (const char *p = b; *p;)
    {
      char key[16];
      word (&p, key, sizeof key);
      if (eq (key, "now"))
	st->now_ns = number (&p);
      else if (eq (key, "clock"))
	{
	  st->clock_mhz = (uint32_t) number (&p);
	  st->clock_max_mhz = (uint32_t) number (&p);
	  st->flags |= R3D_STATS_CLOCK;
	}
      else if (eq (key, "temp"))
	{
	  st->temp_mc = (int32_t) number (&p);
	  st->flags |= R3D_STATS_TEMPERATURE;
	}
      else if (eq (key, "memlimit"))
	st->mem_limit = number (&p);
      else if (eq (key, "engine") && st->nengines < R3D_STATS_ENGINES)
	{
	  struct r3d_engine *e = &st->engine[st->nengines++];
	  word (&p, e->name, sizeof e->name);
	  e->busy_ns = number (&p);
	}
      else if (eq (key, "client"))
	{
	  unsigned pid = (unsigned) number (&p);
	  uint64_t busy = number (&p), mem = number (&p);
	  used += mem;
	  /* only our own contexts' processes: the task that opened the first */
	  int i;
	  for (i = 0; i < MAXCTX && !(ctx[i].used && ctx[i].pid == (int) pid); i++)
	    ;
	  if (i < MAXCTX)
	    {
	      wanted++;
	      if (nc < room)
		{
		  struct r3d_client *c = &st->client[nc++];
		  c->task = ctx[i].task;
		  c->busy_ns = busy;
		  c->mem_bytes = mem;
		  regs t = {{ ctx[i].task }};
		  /* (0.08) 0.07 called EnumerateTasks here (the SWI number was
		     one out), took its next-entry value for the name, and
		     aborted copying it (ROL's Pi 4 test, 15 Dec 2026, as soon
		     as a program had a context). A task that has gone gives an
		     error, so no name. */
		  if (ctx[i].task && !swix_regs (TaskManager_TaskNameFromHandle, &t) && t.r[0])
		    {
		      const char *nm = (const char *) t.r[0];
		      unsigned k = 0;
		      while (k < sizeof c->name - 1 && (unsigned char) nm[k] >= ' ')
			c->name[k] = nm[k], k++;
		      c->name[k] = 0;
		    }
		}
	    }
	}
      while (*p && *p != '\n')
	p++;
      if (*p)
	p++;
    }
  st->mem_used = used;
  if (st->mem_limit)
    st->flags |= R3D_STATS_MEMORY;
  st->nclients = nc;
  st->size = head + nc * (unsigned) sizeof (struct r3d_client);
  r->r[2] = head + wanted * (unsigned) sizeof (struct r3d_client);
  return 0;
}

oserror *driver_call (regs *r);
oserror *
driver_call (regs *r)
{
  if (r->r[0] == 0)
    return ctx_open (r);
  if (r->r[0] == 3)
    return describe (r);
  if (r->r[0] == 6)
    return statistics (r);
  unsigned i = r->r[1] - 1;
  if (i >= MAXCTX || !ctx[i].used)
    return ERR (err_gone);
  if (r->r[0] == 1)
    ctx_close ((int) i);
  else if (r->r[0] == 2)
    {
      if (r->r[2] & 1)
	{
	  ctx[i].waits++;
	  if (!put_byte (ctx[i].sock, 'S') || !get_byte (ctx[i].sock))
	    return ERR (err_gone);
	}
      else
	{
	  ctx[i].wakes++;
	  if (!put_byte (ctx[i].sock, 'W'))
	    return ERR (err_gone);
	}
    }
  return 0;
}

oserror *
mod_init (const char *tail, int instance, void *pw)
{
  (void) tail; (void) instance; (void) pw;
  /* 0.03: refuse to start where this isn't RISC OS on Linux, so that
     RISC3D (which tries each module in !RISC3D.GPU) moves on */
  regs x = {{ 0, (unsigned) "IXSupport_LinuxSyscall" }};
  if (swix_regs (0x39, &x))		/* OS_SWINumberFromString */
    return ERR (err_notrol);
  /* 0.04: and only where Linux's side is installed (riscos-risc3d), else
     programs would be sent to a helper that never comes and lose their
     software drawing (only "not there" refuses; anything else may be a
     call the gateway doesn't allow, so carry on) */
  if (lsys (NR_access, (unsigned) "/opt/riscos/rol-3d", 1 /* X_OK */, 0, 0, 0, 0) == -2)
    return ERR (err_norol3d);
  /* (flags bit 1: may draw in software, ask: reason 3) */
  /* (flags bit 2, 0.06: contexts may share objects: ask, reason 3) */
  /* (flags bit 5, 0.07: statistics, reason 6) */
  regs r = {{ 0, (unsigned) driver_entry, 0, (unsigned) "Linux3D (Linux's graphics driver)", 2 | 4 | 32 }};
  oserror *e = swix_regs (RISC3D_Register, &r);
  if (e)
    return e;				/* RISC3D isn't loaded */
  registered = 1;
  return 0;
}

oserror *
mod_final (int fatal)
{
  (void) fatal;
  if (registered)
    {
      regs r = {{ 1, (unsigned) driver_entry, 0 }};
      swix_regs (RISC3D_Register, &r);		/* (RISC3D closes our contexts) */
    }
  for (int i = 0; i < MAXCTX; i++)
    if (ctx[i].used)
      ctx_close (i);
  return 0;
}

oserror *
mod_command (int index, const char *tail, int argc)
{
  (void) index; (void) tail; (void) argc;
  int n = 0;
  for (int i = 0; i < MAXCTX; i++)
    if (ctx[i].used)
      {
	write0 ("Context ");
	write_dec ((unsigned) i + 1);
	write0 (": memory at &");
	write_hex8 (ctx[i].area);
	if (!ctx[i].da)
	  write0 (" (not a dynamic area: MWC's worker cores may not see it)");
	if (ctx[i].pid)
	  {
	    write0 (", Linux process ");
	    write_dec ((unsigned) ctx[i].pid);
	  }
	if (ctx[i].shares)
	  {
	    write0 (", sharing context ");
	    write_dec ((unsigned) ctx[i].shares);
	    write0 ("'s objects");
	  }
	write0 (", ");
	write_dec (ctx[i].waits);
	write0 (" waits, ");
	write_dec (ctx[i].wakes);
	write0 (" wakes");
	newline ();
	n++;
      }
  if (!n)
    {
      write0 ("No 3D contexts are open");
      newline ();
    }
  return 0;
}

/* (the module framework's entries this module doesn't use) */
oserror *mod_swi (unsigned number, regs *r) { (void) number; (void) r; return 0; }
void mod_service (regs *r) { (void) r; }
