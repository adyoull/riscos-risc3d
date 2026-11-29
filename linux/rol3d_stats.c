/* rol3d_stats.c: what Linux knows of the GPU's work for rol-3d's
 * contexts, for RISC3D_Statistics through Linux3D (rol-3d 0.21 on).
 * Included by rol-3d.c (and by test/rol/statstest.c, with a fake /proc
 * and /sys under rs_root).
 *
 * The main process (root) remembers each context process it starts
 * (rs_add_child). Asked on the abstract socket "rol-3d-stats", it reads
 * each live child's open render-node files' DRM fdinfo
 * (/proc/<pid>/fdinfo: drm-engine-<name> ns, drm-resident-/total-/memory-
 * <region>), the GPU's clock and temperature from /sys (or, for the Pi 5's
 * v3d, the firmware), and the memory the GPU may use, and answers in
 * lines of text:
 *
 *   rol-3d-stats 1
 *   now <ns>                      CLOCK_MONOTONIC
 *   clock <MHz> <max MHz>         if known
 *   temp <millidegrees C>         if known
 *   memlimit <bytes>              VRAM, or the machine's memory
 *   engine <name> <busy ns>       all contexts' time, ever (ended ones kept)
 *   client <pid> <busy ns> <bytes>   each live context process
 *   end
 *
 * or "software <renderer>" when Linux draws in software (no GPU figures).
 *
 * Copyright (c) 2026 Andrew Youll. MIT licence (see LICENSE). */
#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#define RS_ENG 8			/* engines, at most (as RISC3D's statistics) */
#define RS_KIDS 64			/* context processes remembered */
#define RS_IDS 16			/* DRM clients a process, counted once each */

static const char *rs_root = "";	/* the tests' fake / */
static int rs_check_parent = 1;		/* a pid is ours only while its parent is us */

static struct
{
  pid_t pid;
  uint64_t eng[RS_ENG];			/* last seen, ns */
} rs_kid[RS_KIDS];
static int rs_nkids;
static char rs_name[RS_ENG][12];
static int rs_neng;
static uint64_t rs_gone[RS_ENG];	/* ended processes' time */

static void
rs_add_child (pid_t pid)
{
  if (pid <= 0)
    return;
  if (rs_nkids == RS_KIDS)
    {
      /* full: forget the oldest (its time is in its last sample) */
      for (int e = 0; e < RS_ENG; e++)
	rs_gone[e] += rs_kid[0].eng[e];
      memmove (rs_kid, rs_kid + 1, sizeof rs_kid[0] * (RS_KIDS - 1));
      rs_nkids--;
    }
  memset (&rs_kid[rs_nkids], 0, sizeof rs_kid[0]);
  rs_kid[rs_nkids++].pid = pid;
}

static int
rs_read (const char *path, char *buf, size_t n)
{
  char p[512];
  snprintf (p, sizeof p, "%s%s", rs_root, path);
  int f = open (p, O_RDONLY | O_CLOEXEC);
  if (f < 0)
    return -1;
  ssize_t got = read (f, buf, n - 1);
  close (f);
  if (got < 0)
    return -1;
  buf[got] = 0;
  return (int) got;
}

static int
rs_engine (const char *full)
{
  /* as RISC3D keeps it: 11 characters ("video-enhance" is "video-enhan") */
  char name[sizeof rs_name[0]];
  size_t n = strlen (full);
  if (n > sizeof name - 1)
    n = sizeof name - 1;
  memcpy (name, full, n);
  name[n] = 0;
  for (int e = 0; e < rs_neng; e++)
    if (!strcmp (rs_name[e], name))
      return e;
  if (rs_neng == RS_ENG)
    return -1;
  memcpy (rs_name[rs_neng], name, n + 1);
  return rs_neng++;
}

/* "123 KiB" and so on, as bytes */
static uint64_t
rs_bytes (const char *s)
{
  uint64_t v = strtoull (s, (char **) &s, 10);
  while (*s == ' ')
    s++;
  if (!strncmp (s, "KiB", 3))
    v <<= 10;
  else if (!strncmp (s, "MiB", 3))
    v <<= 20;
  else if (!strncmp (s, "GiB", 3))
    v <<= 30;
  return v;
}

/* Is pid still our live child? */
static int
rs_alive (pid_t pid)
{
  char b[512], p[64];
  snprintf (p, sizeof p, "/proc/%d/stat", (int) pid);
  if (rs_read (p, b, sizeof b) <= 0)
    return 0;
  if (!rs_check_parent)
    return 1;
  /* "pid (comm) state ppid ...": comm may hold spaces and ')' */
  char *q = strrchr (b, ')');
  int ppid = 0;
  return q && sscanf (q + 1, " %*c %d", &ppid) == 1 && ppid == (int) getpid ();
}

/* One process: its render-node files' engine time (eng[], added) and
   memory (returned) */
static uint64_t
rs_process (pid_t pid, uint64_t eng[RS_ENG])
{
  char d[512];
  snprintf (d, sizeof d, "%s/proc/%d/fd", rs_root, (int) pid);
  DIR *dir = opendir (d);
  if (!dir)
    return 0;
  uint64_t ids[RS_IDS];
  int nids = 0;
  uint64_t mem = 0;
  struct dirent *de;
  while ((de = readdir (dir)))
    {
      if (!isdigit ((unsigned char) de->d_name[0]))
	continue;
      char lp[1024], target[256];
      snprintf (lp, sizeof lp, "%s/%s", d, de->d_name);
      ssize_t tl = readlink (lp, target, sizeof target - 1);
      if (tl <= 0)
	continue;
      target[tl] = 0;
      if (strncmp (target, "/dev/dri/renderD", 16))
	continue;			/* only the GPU's (not the display card's dumb buffers) */
      char info[8192], ip[384];
      snprintf (ip, sizeof ip, "/proc/%d/fdinfo/%s", (int) pid, de->d_name);
      if (rs_read (ip, info, sizeof info) <= 0)
	continue;
      /* a client counted once, however many files share it */
      const char *cid = strstr (info, "drm-client-id:");
      if (cid)
	{
	  uint64_t id = strtoull (cid + 14, 0, 10);
	  int seen = 0;
	  for (int i = 0; i < nids; i++)
	    seen |= ids[i] == id;
	  if (seen)
	    continue;
	  if (nids < RS_IDS)
	    ids[nids++] = id;
	}
      uint64_t res = 0, tot = 0, old = 0;
      int have_res = 0, have_tot = 0;
      for (char *line = info; line && *line; line = strchr (line, '\n'), line = line ? line + 1 : 0)
	{
	  char key[64];
	  int k = 0;
	  while (line[k] && line[k] != ':' && line[k] != '\n' && k < (int) sizeof key - 1)
	    key[k] = line[k], k++;
	  key[k] = 0;
	  if (line[k] != ':')
	    continue;
	  const char *val = line + k + 1;
	  if (!strncmp (key, "drm-engine-", 11) && strncmp (key + 11, "capacity-", 9))
	    {
	      int e = rs_engine (key + 11);
	      if (e >= 0)
		eng[e] += strtoull (val, 0, 10);
	    }
	  else if (!strncmp (key, "drm-resident-", 13))
	    res += rs_bytes (val), have_res = 1;
	  else if (!strncmp (key, "drm-total-", 10))
	    tot += rs_bytes (val), have_tot = 1;
	  else if (!strncmp (key, "drm-memory-", 11))
	    old += rs_bytes (val);
	}
      mem += have_res ? res : have_tot ? tot : old;
    }
  closedir (dir);
  return mem;
}

/* the render node's device, in /sys */
static void
rs_device (int minor, char *dev, size_t n)
{
  snprintf (dev, n, "/sys/class/drm/renderD%d/device", minor);
}

/* the first line of a file as a number; -1 if none */
static long long
rs_number (const char *path)
{
  char b[64];
  if (rs_read (path, b, sizeof b) <= 0)
    return -1;
  return strtoll (b, 0, 10);
}

/* The Pi 5's V3D clock, from the firmware's mailbox (as vcgencmd
   measure_clock v3d) */
static int
rs_mailbox_clock (unsigned *mhz, unsigned *max)
{
  if (rs_root[0])
    return 0;				/* (not in the tests) */
  int f = open ("/dev/vcio", O_RDWR | O_CLOEXEC);
  if (f < 0)
    return 0;
  int ok = 0;
  for (int pass = 0; pass < 2; pass++)
    {
      /* GET_CLOCK_RATE_MEASURED (0x00030047), then GET_MAX_CLOCK_RATE
	 (0x00030004), clock 5 (V3D) */
      uint32_t m[8] __attribute__ ((aligned (16))) =
	{ sizeof m, 0, pass ? 0x00030004u : 0x00030047u, 8, 0, 5, 0, 0 };
      if (ioctl (f, _IOWR (100, 0, char *), m) == 0 && m[1] == 0x80000000u && m[6])
	{
	  *(pass ? max : mhz) = m[6] / 1000000;
	  ok |= !pass;
	}
    }
  close (f);
  return ok;
}

static int
rs_clock (const char *dev, unsigned *mhz, unsigned *max)
{
  char p[512], b[4096];
  *mhz = *max = 0;
  /* devfreq (panfrost, msm, ...): Hz */
  snprintf (p, sizeof p, "%s%s/devfreq", rs_root, dev);
  DIR *dir = opendir (p);
  if (dir)
    {
      struct dirent *de;
      while ((de = readdir (dir)))
	if (de->d_name[0] != '.')
	  {
	    char q[600];
	    snprintf (q, sizeof q, "%s/devfreq/%s/cur_freq", dev, de->d_name);
	    long long c = rs_number (q);
	    snprintf (q, sizeof q, "%s/devfreq/%s/max_freq", dev, de->d_name);
	    long long m = rs_number (q);
	    if (c > 0)
	      {
		*mhz = (unsigned) (c / 1000000);
		*max = m > 0 ? (unsigned) (m / 1000000) : 0;
		closedir (dir);
		return 1;
	      }
	  }
      closedir (dir);
    }
  /* Intel (i915): the card's gt_act_freq_mhz */
  snprintf (p, sizeof p, "%s%s/drm", rs_root, dev);
  dir = opendir (p);
  if (dir)
    {
      struct dirent *de;
      while ((de = readdir (dir)))
	if (!strncmp (de->d_name, "card", 4))
	  {
	    char q[600];
	    snprintf (q, sizeof q, "%s/drm/%s/gt_act_freq_mhz", dev, de->d_name);
	    long long c = rs_number (q);
	    snprintf (q, sizeof q, "%s/drm/%s/gt_RP0_freq_mhz", dev, de->d_name);
	    long long m = rs_number (q);
	    if (c >= 0)
	      {
		*mhz = (unsigned) c;
		*max = m > 0 ? (unsigned) m : 0;
		closedir (dir);
		return 1;
	      }
	  }
      closedir (dir);
    }
  /* AMD (amdgpu): pp_dpm_sclk, "1: 1800Mhz *" marks the current level */
  snprintf (p, sizeof p, "%s/pp_dpm_sclk", dev);
  if (rs_read (p, b, sizeof b) > 0)
    {
      unsigned cur = 0, top = 0;
      for (char *l = b; l && *l; l = strchr (l, '\n'), l = l ? l + 1 : 0)
	{
	  char *c = strchr (l, ':');
	  if (!c)
	    continue;
	  unsigned v = (unsigned) strtoul (c + 1, 0, 10);
	  char *nl = strchr (l, '\n');
	  char *star = strchr (l, '*');
	  if (star && (!nl || star < nl))
	    cur = v;
	  if (v > top)
	    top = v;
	}
      if (cur)
	{
	  *mhz = cur, *max = top;
	  return 1;
	}
    }
  /* the Pi 5's v3d: the firmware */
  snprintf (p, sizeof p, "%s%s/driver", rs_root, dev);
  char drv[256];
  ssize_t dl = readlink (p, drv, sizeof drv - 1);
  if (dl > 0)
    {
      drv[dl] = 0;
      const char *base = strrchr (drv, '/');
      if (!strcmp (base ? base + 1 : drv, "v3d"))
	return rs_mailbox_clock (mhz, max);
    }
  return 0;
}

static int
rs_temperature (const char *dev, int *mc)
{
  char p[512];
  /* the GPU's own sensor (hwmon), else the chip's (thermal zone 0) */
  snprintf (p, sizeof p, "%s%s/hwmon", rs_root, dev);
  DIR *dir = opendir (p);
  if (dir)
    {
      struct dirent *de;
      while ((de = readdir (dir)))
	if (!strncmp (de->d_name, "hwmon", 5))
	  {
	    char q[600];
	    snprintf (q, sizeof q, "%s/hwmon/%s/temp1_input", dev, de->d_name);
	    long long t = rs_number (q);
	    if (t > 0)
	      {
		*mc = (int) t;
		closedir (dir);
		return 1;
	      }
	  }
      closedir (dir);
    }
  long long t = rs_number ("/sys/class/thermal/thermal_zone0/temp");
  if (t > 0)
    {
      *mc = (int) t;
      return 1;
    }
  return 0;
}

static uint64_t
rs_memlimit (const char *dev)
{
  char p[512], b[4096];
  /* a card with its own memory (amdgpu) */
  snprintf (p, sizeof p, "%s/mem_info_vram_total", dev);
  long long v = rs_number (p);
  if (v > 0)
    return (uint64_t) v;
  /* else the GPU uses the machine's */
  if (rs_read ("/proc/meminfo", b, sizeof b) > 0)
    {
      const char *m = strstr (b, "MemTotal:");
      if (m)
	return (uint64_t) strtoull (m + 9, 0, 10) << 10;
    }
  return 0;
}

/* The answer, into out; minor: the render node rol-3d uses (128 on) */
static int
rs_answer (char *out, size_t n, int minor, uint64_t now_ns)
{
  size_t at = 0;
#define RS_PUT(...) do { int w_ = snprintf (out + at, at < n ? n - at : 0, __VA_ARGS__); if (w_ > 0) at += (size_t) w_; } while (0)
  RS_PUT ("rol-3d-stats 1\nnow %" PRIu64 "\n", now_ns);
  char dev[128];
  rs_device (minor, dev, sizeof dev);
  unsigned mhz, max;
  if (rs_clock (dev, &mhz, &max))
    RS_PUT ("clock %u %u\n", mhz, max);
  int mc;
  if (rs_temperature (dev, &mc))
    RS_PUT ("temp %d\n", mc);
  uint64_t lim = rs_memlimit (dev);
  if (lim)
    RS_PUT ("memlimit %" PRIu64 "\n", lim);

  /* each child: ended ones' last figures kept in rs_gone */
  uint64_t live[RS_ENG] = { 0 };
  char clients[RS_KIDS][80];
  int nc = 0;
  for (int k = 0; k < rs_nkids;)
    {
      if (!rs_alive (rs_kid[k].pid))
	{
	  for (int e = 0; e < RS_ENG; e++)
	    rs_gone[e] += rs_kid[k].eng[e];
	  memmove (rs_kid + k, rs_kid + k + 1, sizeof rs_kid[0] * (size_t) (rs_nkids - k - 1));
	  rs_nkids--;
	  continue;
	}
      uint64_t e[RS_ENG] = { 0 };
      uint64_t mem = rs_process (rs_kid[k].pid, e);
      uint64_t busy = 0;
      for (int j = 0; j < RS_ENG; j++)
	{
	  /* never backwards (a file closed and another opened) */
	  if (e[j] < rs_kid[k].eng[j])
	    {
	      rs_gone[j] += rs_kid[k].eng[j] - e[j];
	      rs_kid[k].eng[j] = e[j];
	    }
	  rs_kid[k].eng[j] = e[j];
	  live[j] += e[j];
	  busy += e[j];
	}
      snprintf (clients[nc++], sizeof clients[0], "client %d %" PRIu64 " %" PRIu64 "\n", (int) rs_kid[k].pid, busy, mem);
      k++;
    }
  for (int e = 0; e < rs_neng; e++)
    RS_PUT ("engine %s %" PRIu64 "\n", rs_name[e], rs_gone[e] + live[e]);
  for (int c = 0; c < nc; c++)
    RS_PUT ("%s", clients[c]);
  RS_PUT ("end\n");
#undef RS_PUT
  return at < n ? (int) at : -1;
}
