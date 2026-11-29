/* statstest.c: linux/rol3d_stats.c against fake /proc and /sys trees
   (rol-3d 0.21's answer on "rol-3d-stats").
   Copyright (c) 2026 Andrew Youll. MIT licence (see LICENSE). */
#include "../../linux/rol3d_stats.c"
#include <errno.h>
#include <sys/stat.h>

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf ("FAIL %s:%d: ", __FILE__, __LINE__); printf (__VA_ARGS__); printf ("\n"); } } while (0)

static char root[256];

static void
mkdirs (const char *rel)
{
  char p[600];
  snprintf (p, sizeof p, "%s/%s", root, rel);
  for (char *q = p + strlen (root) + 1; *q; q++)
    if (*q == '/')
      {
	*q = 0;
	mkdir (p, 0755);
	*q = '/';
      }
  mkdir (p, 0755);
}

static void
put (const char *rel, const char *text)
{
  char p[600], d[600];
  snprintf (d, sizeof d, "%s", rel);
  char *sl = strrchr (d, '/');
  if (sl)
    {
      *sl = 0;
      mkdirs (d);
    }
  snprintf (p, sizeof p, "%s/%s", root, rel);
  FILE *f = fopen (p, "w");
  fputs (text, f);
  fclose (f);
}

static void
link_to (const char *rel, const char *target)
{
  char p[600], d[600];
  snprintf (d, sizeof d, "%s", rel);
  *strrchr (d, '/') = 0;
  mkdirs (d);
  snprintf (p, sizeof p, "%s/%s", root, rel);
  unlink (p);
  if (symlink (target, p)) { }
}

static void
rm (const char *rel)
{
  char cmd[700];
  snprintf (cmd, sizeof cmd, "rm -rf '%s/%s'", root, rel);
  if (system (cmd)) { }
}

/* a process with a render-node file (fd 5), its fdinfo, and a display
   card file (fd 6) that must be left out */
static void
proc (int pid, int client_id, uint64_t bin, uint64_t render, const char *mem)
{
  char r[128], t[2048];
  snprintf (r, sizeof r, "proc/%d/stat", pid);
  snprintf (t, sizeof t, "%d (rol-3d) S 1 1 1\n", pid);
  put (r, t);
  snprintf (r, sizeof r, "proc/%d/fd/5", pid);
  link_to (r, "/dev/dri/renderD128");
  snprintf (r, sizeof r, "proc/%d/fd/6", pid);
  link_to (r, "/dev/dri/card1");
  snprintf (r, sizeof r, "proc/%d/fd/7", pid);
  link_to (r, "/dev/dri/renderD128");	/* the same client again (a dup) */
  snprintf (t, sizeof t,
	    "pos:\t0\nflags:\t02100002\ndrm-driver:\tv3d\ndrm-client-id:\t%d\n"
	    "drm-engine-bin:\t%" PRIu64 " ns\ndrm-engine-render:\t%" PRIu64 " ns\n"
	    "drm-engine-tfu:\t0 ns\ndrm-engine-capacity-render:\t1\n%s",
	    client_id, bin, render, mem);
  snprintf (r, sizeof r, "proc/%d/fdinfo/5", pid);
  put (r, t);
  snprintf (r, sizeof r, "proc/%d/fdinfo/7", pid);
  put (r, t);
  snprintf (r, sizeof r, "proc/%d/fdinfo/6", pid);
  put (r, "drm-driver:\tvc4\ndrm-client-id:\t99\ndrm-engine-render:\t999999999 ns\ndrm-total-memory:\t1 GiB\n");
}

static const char *
line (const char *ans, const char *start)
{
  static char b[200];
  const char *p = strstr (ans, start);
  if (!p)
    return "";
  size_t n = strcspn (p, "\n");
  snprintf (b, sizeof b, "%.*s", (int) n, p);
  return b;
}

static uint64_t
engine (const char *ans, const char *name)
{
  char k[40];
  snprintf (k, sizeof k, "engine %s ", name);
  const char *p = strstr (ans, k);
  return p ? strtoull (p + strlen (k), 0, 10) : (uint64_t) -1;
}

int
main (void)
{
  snprintf (root, sizeof root, "/tmp/statstest-%d", (int) getpid ());
  mkdir (root, 0755);
  rs_root = root;
  rs_check_parent = 0;
  char ans[8192];

  /* a Pi 5: v3d, thermal zone, no clock in /sys (the firmware's isn't
     asked in tests), the machine's memory */
  mkdirs ("sys/class/drm/renderD128/device");
  link_to ("sys/class/drm/renderD128/device/driver", "../../../bus/platform/drivers/v3d");
  put ("sys/class/thermal/thermal_zone0/temp", "61400\n");
  put ("proc/meminfo", "MemTotal:        8245000 kB\nMemFree: 1 kB\n");
  proc (100, 7, 1000000, 5000000, "drm-total-memory:\t2048 KiB\ndrm-resident-memory:\t1 MiB\n");
  proc (200, 8, 0, 3000000, "drm-memory-memory:\t4 MiB\n");	/* an older kernel: drm-memory- */
  rs_add_child (100);
  rs_add_child (200);
  CHECK (rs_answer (ans, sizeof ans, 128, 123456789) > 0, "answered");
  CHECK (!strncmp (ans, "rol-3d-stats 1\nnow 123456789\n", 29), "header: %.40s", ans);
  CHECK (!strcmp (line (ans, "temp "), "temp 61400"), "temperature: %s", line (ans, "temp "));
  CHECK (!strstr (ans, "clock "), "no clock line without one");
  CHECK (!strcmp (line (ans, "memlimit "), "memlimit 8442880000"), "memory limit: %s", line (ans, "memlimit "));
  CHECK (engine (ans, "bin") == 1000000, "bin: %" PRIu64, engine (ans, "bin"));
  CHECK (engine (ans, "render") == 8000000, "render (the card's file left out, the dup counted once): %" PRIu64, engine (ans, "render"));
  CHECK (engine (ans, "capacity-render") == (uint64_t) -1, "capacity isn't an engine");
  CHECK (!strcmp (line (ans, "client 100 "), "client 100 6000000 1048576"), "client 100 (resident memory): %s", line (ans, "client 100 "));
  CHECK (!strcmp (line (ans, "client 200 "), "client 200 3000000 4194304"), "client 200 (drm-memory-): %s", line (ans, "client 200 "));
  CHECK (strstr (ans, "\nend\n") != 0, "ends");
  /* the engines keep their order: bin, render, tfu */
  CHECK (strstr (ans, "engine bin") < strstr (ans, "engine render") && strstr (ans, "engine render") < strstr (ans, "engine tfu"), "engine order");

  /* more work; then 200 ends: its time stays in the totals */
  proc (100, 7, 2000000, 9000000, "drm-resident-memory:\t3 MiB\n");
  rs_answer (ans, sizeof ans, 128, 2);
  CHECK (engine (ans, "render") == 12000000, "render grows: %" PRIu64, engine (ans, "render"));
  rm ("proc/200");
  rs_answer (ans, sizeof ans, 128, 3);
  CHECK (engine (ans, "render") == 12000000, "ended process's time kept: %" PRIu64, engine (ans, "render"));
  CHECK (!strstr (ans, "client 200 "), "ended process gone from clients");
  CHECK (!strcmp (line (ans, "client 100 "), "client 100 11000000 3145728"), "client 100: %s", line (ans, "client 100 "));

  /* a process that closed its file and opened another (counts restart):
     the total never goes backwards */
  proc (100, 9, 500000, 1000000, "drm-resident-memory:\t3 MiB\n");
  rs_answer (ans, sizeof ans, 128, 4);
  CHECK (engine (ans, "render") >= 12000000, "never backwards: %" PRIu64, engine (ans, "render"));

  /* Intel: the card's gt_act_freq_mhz; a hwmon sensor beats the zone */
  mkdirs ("sys/class/drm/renderD129/device/drm/card0");
  put ("sys/class/drm/renderD129/device/drm/card0/gt_act_freq_mhz", "1100\n");
  put ("sys/class/drm/renderD129/device/drm/card0/gt_RP0_freq_mhz", "1450\n");
  put ("sys/class/drm/renderD129/device/hwmon/hwmon3/temp1_input", "48000\n");
  rs_answer (ans, sizeof ans, 129, 5);
  CHECK (!strcmp (line (ans, "clock "), "clock 1100 1450"), "Intel clock: %s", line (ans, "clock "));
  CHECK (!strcmp (line (ans, "temp "), "temp 48000"), "hwmon temperature: %s", line (ans, "temp "));

  /* AMD: pp_dpm_sclk's starred level, and its own memory */
  mkdirs ("sys/class/drm/renderD130/device");
  put ("sys/class/drm/renderD130/device/pp_dpm_sclk", "0: 500Mhz\n1: 1200Mhz *\n2: 2100Mhz\n");
  put ("sys/class/drm/renderD130/device/mem_info_vram_total", "8573157376\n");
  rs_answer (ans, sizeof ans, 130, 6);
  CHECK (!strcmp (line (ans, "clock "), "clock 1200 2100"), "AMD clock: %s", line (ans, "clock "));
  CHECK (!strcmp (line (ans, "memlimit "), "memlimit 8573157376"), "AMD VRAM: %s", line (ans, "memlimit "));

  /* devfreq (Hz) */
  mkdirs ("sys/class/drm/renderD131/device/devfreq/fb000000.gpu");
  put ("sys/class/drm/renderD131/device/devfreq/fb000000.gpu/cur_freq", "800000000\n");
  put ("sys/class/drm/renderD131/device/devfreq/fb000000.gpu/max_freq", "1000000000\n");
  rs_answer (ans, sizeof ans, 131, 7);
  CHECK (!strcmp (line (ans, "clock "), "clock 800 1000"), "devfreq clock: %s", line (ans, "clock "));

  /* a long engine name is kept as 11 characters, and found again */
  put ("proc/100/fdinfo/5", "drm-client-id:\t9\ndrm-engine-video-enhance:\t100 ns\n");
  put ("proc/100/fdinfo/7", "drm-client-id:\t9\ndrm-engine-video-enhance:\t100 ns\n");
  rs_answer (ans, sizeof ans, 128, 8);
  put ("proc/100/fdinfo/5", "drm-client-id:\t9\ndrm-engine-video-enhance:\t300 ns\n");
  put ("proc/100/fdinfo/7", "drm-client-id:\t9\ndrm-engine-video-enhance:\t300 ns\n");
  rs_answer (ans, sizeof ans, 128, 9);
  int nve = 0;
  for (const char *q = ans; (q = strstr (q, "engine video-enhan ")); q++)
    nve++;
  CHECK (nve == 1 && engine (ans, "video-enhan") == 300, "long name once (%d), 300 ns (%" PRIu64 ")", nve, engine (ans, "video-enhan"));

  /* a small buffer: refused, not overrun */
  char tiny[40];
  CHECK (rs_answer (tiny, sizeof tiny, 128, 8) < 0, "too small: refused");

  /* the parent check: a pid whose parent isn't us isn't ours */
  rs_check_parent = 1;
  rs_answer (ans, sizeof ans, 128, 9);
  CHECK (!strstr (ans, "client 100 "), "a stranger's pid is dropped");

  rm ("");
  printf ("statstest: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}
