/* l3dtest.c: Linux3D 0.07's reason 6 (RISC3D_Statistics) on the build
   machine, with a fake IXSupport_LinuxSyscall that answers as rol-3d 0.21
   does on "rol-3d-stats". Built -no-pie, so the module's pointer casts to
   unsigned hold (everything it passes is static data, below 4 GB).
   Copyright (c) 2026 Andrew Youll. MIT licence (see LICENSE). */
#include <stdio.h>
#include <string.h>
#include "../../modules/Linux3D/linux3d.c"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf ("FAIL %s:%d: ", __FILE__, __LINE__); printf (__VA_ARGS__); printf ("\n"); } } while (0)

void driver_entry (void) {}
void write0 (const char *s) { (void) s; }
void newline (void) {}
void write_hex8 (unsigned v) { (void) v; }
void write_dec (unsigned v) { (void) v; }

static const char *answer;		/* what "rol-3d-stats" says; 0: no such socket */
static size_t sent;
static int chunk = 7;			/* a few bytes a read, as a socket may */
static unsigned cur_task = 0x12340;
static const char *task_name = "YSFlight";

oserror *
swix_regs (unsigned swi, regs *r)
{
  if (swi == IXSupport_LinuxSyscall)
    {
      switch (r->r[7])
	{
	case NR_socket: r->r[0] = 9; sent = 0; return 0;
	case NR_connect:
	  {
	    const char *a = (const char *) (unsigned long) r->r[1];
	    int ok = answer && r->r[2] == 15 && !memcmp (a, "\1\0\0rol-3d-stats", 15);
	    r->r[0] = ok ? 0 : (unsigned) -111;
	    return 0;
	  }
	case NR_read:
	  {
	    size_t left = strlen (answer) + 1 - sent, n = left < (size_t) chunk ? left : (size_t) chunk;
	    if (n > r->r[2])
	      n = r->r[2];
	    memcpy ((char *) (unsigned long) r->r[1], answer + sent, n);
	    sent += n;
	    r->r[0] = (unsigned) n;
	    return 0;
	  }
	case NR_close: r->r[0] = 0; return 0;
	}
      r->r[0] = (unsigned) -38;
      return 0;
    }
  if (swi == Wimp_ReadSysInfo)
    {
      r->r[0] = cur_task;
      return 0;
    }
  if (swi == TaskManager_TaskNameFromHandle)
    {
      static char nm[40];
      snprintf (nm, sizeof nm, "%s\r", task_name);	/* control-terminated */
      r->r[0] = (unsigned) (unsigned long) nm;
      return 0;
    }
  return 0;
}

static uint64_t buf[1024];

static oserror *
stats (unsigned size)
{
  memset (buf, 0, sizeof buf);
  regs r = {{ 6, (unsigned) (unsigned long) buf, size }};
  static regs keep;
  oserror *e = driver_call (&r);
  keep = r;
  buf[1023] = keep.r[2];		/* (the size needed, for the checks) */
  return e;
}

int
main (void)
{
  /* (Linux3D 0.08) the SWI number itself: 0.07's stub answered whatever
     number the module used, so &42681 (EnumerateTasks) passed here and
     aborted on the Pi. RISC OS's Switcher: TaskNameFromHandle is &42680. */
  CHECK (TaskManager_TaskNameFromHandle == 0x42680, "TaskManager_TaskNameFromHandle is &42680");

  struct r3d_stats *s = (struct r3d_stats *) buf;
  CHECK ((unsigned long) buf < 0x80000000u, "the buffer is below 2 GB (built -no-pie)");

  /* two contexts of ours in one process (shared), one in another; and a
     process rol-3d knows that isn't ours (another session) */
  ctx[0].used = 1, ctx[0].pid = 4100, ctx[0].task = 0x12340;
  ctx[1].used = 1, ctx[1].pid = 4100, ctx[1].task = 0x12340;
  ctx[2].used = 1, ctx[2].pid = 4200, ctx[2].task = 0;	/* not a task */
  answer = "rol-3d-stats 1\nnow 5000000000\nclock 960 960\ntemp 58250\nmemlimit 8442880000\n"
	   "engine bin 1000000\nengine render 9000000\nengine tfu 0\nengine csd 12\nengine cache_clean 5\n"
	   "client 4100 6000000 1048576\nclient 4200 3000000 4194304\nclient 9999 1 1\nend\n";
  CHECK (stats (sizeof buf - 8) == 0, "answered");
  CHECK (s->version == 1, "version");
  CHECK (s->flags == (R3D_STATS_CLIENTS | R3D_STATS_CLOCK | R3D_STATS_TEMPERATURE | R3D_STATS_MEMORY), "flags %x", s->flags);
  CHECK (s->now_ns == 5000000000ull, "now");
  CHECK (s->clock_mhz == 960 && s->clock_max_mhz == 960, "clock");
  CHECK (s->temp_mc == 58250, "temperature");
  CHECK (s->mem_limit == 8442880000ull, "limit");
  CHECK (s->mem_used == 1048576 + 4194304 + 1, "used: every rol-3d process's memory (%llu)", (unsigned long long) s->mem_used);
  CHECK (s->nengines == 5 && !strcmp (s->engine[1].name, "render") && s->engine[1].busy_ns == 9000000
	 && !strcmp (s->engine[4].name, "cache_clean") && s->engine[4].busy_ns == 5, "engines");
  CHECK (s->nclients == 2, "our two processes (%u)", s->nclients);
  CHECK (s->client[0].task == 0x12340 && !strcmp (s->client[0].name, "YSFlight") && s->client[0].busy_ns == 6000000
	 && s->client[0].mem_bytes == 1048576, "client 1: task, name, time, memory (%s)", s->client[0].name);
  CHECK (s->client[1].task == 0 && !s->client[1].name[0] && s->client[1].mem_bytes == 4194304, "client 2: not a task");
  CHECK (s->size == 288 + 2 * 56 && buf[1023] == 288 + 2 * 56, "sizes %u, %llu", s->size, (unsigned long long) buf[1023]);

  /* room for the header and one client: the other is left out, and the
     size needed says so */
  CHECK (stats (288 + 56) == 0 && s->nclients == 1 && buf[1023] == 288 + 2 * 56 && s->size == 288 + 56, "one client fits");
  /* not even the header: only the size needed */
  CHECK (stats (100) == 0 && buf[1023] == 288 && s->version == 0, "too small");

  /* no clock or temperature or limit: their flags are clear */
  answer = "rol-3d-stats 1\nnow 7\nengine render 3\nend\n";
  stats (sizeof buf - 8);
  CHECK (s->flags == R3D_STATS_CLIENTS && s->nengines == 1 && s->nclients == 0, "only what's known (%x)", s->flags);

  /* in software: an error, so the panel says "Drawn in software" */
  answer = "software llvmpipe (LLVM 15.0.6, 128 bits)\n";
  oserror *e = stats (sizeof buf - 8);
  CHECK (e && e->errnum == 0x823C08, "software: error &823C08");

  /* an older rol-3d: no "rol-3d-stats" socket */
  answer = 0;
  e = stats (sizeof buf - 8);
  CHECK (e && e->errnum == 0x823C09, "no socket: error &823C09 (%s)", e ? e->errmess : "none");

  /* a garbled answer */
  answer = "hello\n";
  e = stats (sizeof buf - 8);
  CHECK (e && e->errnum == 0x823C09, "garbled: error");

  /* the open records the opening task (Wimp_ReadSysInfo 5) */
  CHECK (ctx[0].task == 0x12340, "task kept");

  printf ("l3dtest: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}
