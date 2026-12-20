/* !RISC3DStats (was !RISC3DStats to 0.03): what the 3D driver's GPU is doing, as it happens.

   Twice a second it asks RISC3D for the driver's statistics
   (RISC3D_Statistics, RISC3D 0.12 on; lib/r3d_stats.h) and shows:
   - how busy each of the GPU's engines is (bin, render, TFU, compute...),
     as a graph of the last 75 seconds;
   - the GPU's buffer memory in use, against the most it may have;
   - the GPU's and the ARM's clocks and the chip's temperature;
   - frames shown by the GPU's copy, and desktop copies and fills on the
     GPU, a second;
   - each program with the GPU open: its share of the GPU, jobs a second,
     and memory.

   Only through RISC3D (the owner's rule): it never calls a driver's own
   SWIs. A driver that gives no statistics, or no driver, is said so in
   the window.

   0.14 (20 Dec 2026): built with riscos-crossdev 1.16 (UnixLib 5.0.3.14
   inside); no source change.
   0.13 (15 Dec 2026): room for a driver name up to 63 characters in
   the title and the driver box (32 cut "Linux3D (Linux's graphics
   driver)" short: ROL's Pi 4 test, 15 Dec).
   0.12 (13 Dec 2026): counter sets for the GPU in use, chosen by
   RISC3D_Info's DRM name: V3D's four, or six for Vivante's GPUs
   (EtnaRender's suggestions: Load, Pixels, Shaders, Textures, Memory,
   Geometry), with friendly names and Vivante's 8-byte units shown as
   bytes. The driver is looked at again at every sample, so one loaded
   after the window opened (with counters where the last had none) is
   picked up, and the set buttons change with it. The buttons wrap onto
   a second row if they don't fit.
   0.11 (28 Nov 2026): the QPU shares are of 2 x GPU cycles, what all 8
   QPUs can issue (V3DRender's correction: a QPU issues once every 4
   cycles); and on V3DRender, the two events found to read 0 on the Pi 4
   (waiting for the scoreboard, zero-coverage quads) say "not counted".
   0.10 (28 Nov 2026): the Shaders set's QPU figures are shares of 8 QPUs
   x GPU cycles (V3DRender 0.46 measured that the QPU counters are
   totals over all 8 QPUs, and that much of their time is in no
   counter), with a line saying so; without cycle-count (a GPU that has
   none), still shares of the QPU time counted, and the line says that.
   "Texture reads (quads)" is "Texture accesses" (the counter counts
   something smaller than quads). RISC3DStats$Demo makes up counter
   figures too.
   0.09 (28 Nov 2026): the Engines key spread across its box in fixed
   slots, so it stays inside the border ("cache 1%" ran over it).
   0.08 (28 Nov 2026): the graphs' scale labels kept inside their boxes
   ("64 MB" was over the Memory box's border).
   0.07 (28 Nov 2026): drawn as RISC OS draws its own windows, at the
   owner's request ("less AI"): the Wimp's grey and desktop font, grooved
   boxes titled in the border, plain line graphs, the Wimp's radio
   buttons, and label: value lines in place of the dark dashboard.
   0.06 (27 Nov 2026): the GPU's performance counters (RISC3D_Counters,
   RISC3D 0.13 on; V3DRender 0.45): a card with four sets (shaders,
   textures, pixels, geometry), each event a second, and the shader
   cores' time as a share.
   0.05 (27 Nov 2026): a new icon, from the RISC3D logo's cube with a small
   graph panel in front (art/risc3dstats_icon.py).
   0.04 (27 Nov 2026): renamed !RISC3DStats (from !GPUTop), at the owner's
   request; the window's title is "RISC3D Stats".
   0.03 (27 Nov 2026): drawn into a sprite, then plotted: no flicker.
   0.02 (27 Nov 2026): a dark dashboard: rounded cards, the main figures
   as large numbers, filled graphs, a share bar for each program, and
   the outline fonts.
   0.01 (27 Nov 2026): the first.

   Copyright (c) 2026 Andrew Youll. MIT licence (see LICENSE). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdint.h>
#include <stdarg.h>
#include <kernel.h>
#include <swis.h>
#include "r3d_stats.h"

#define VERSION "0.14 (20 Dec 2026)"
#define RISC3D_Info 0x5AF80

/* --- the samples ------------------------------------------------------ */

#define HIST 150			/* 75 s at 2 a second */
#define MAXCLIENTS 16
#define BUFSIZE (sizeof (struct r3d_stats) + MAXCLIENTS * sizeof (struct r3d_client))

static union { struct r3d_stats s; uint64_t align[BUFSIZE / 8 + 1]; } cur_u, prev_u;
#define cur (cur_u.s)
#define prev (prev_u.s)
static int have_prev;
static char driver_name[64];		/* (0.13) 64: "Linux3D (Linux's graphics driver)" is 33 */
static char problem[160];		/* why there are no figures, or "" */

static float busy[R3D_STATS_ENGINES][HIST];	/* percent */
static float mem_mb[HIST];
static int nhist;			/* samples kept, up to HIST */
static int nengines;
static char engine_name[R3D_STATS_ENGINES][12];
static float presents_s, d2d_s;

static struct
{
  uint32_t task;
  char name[28];
  float pct, jobs_s;
  uint64_t mem;
} shown[MAXCLIENTS];
static int nshown;

static void
push (float *h, float v)
{
  if (nhist < HIST)
    h[nhist] = v;
  else
    {
      memmove (h, h + 1, (HIST - 1) * sizeof *h);
      h[HIST - 1] = v;
    }
}

static const struct r3d_client *
prev_client (uint32_t task, const char *name)
{
  if (!have_prev || !(prev.flags & R3D_STATS_CLIENTS))
    return 0;
  for (unsigned i = 0; i < prev.nclients; i++)
    if (prev.client[i].task == task && !strncmp (prev.client[i].name, name, sizeof prev.client[i].name))
      return &prev.client[i];
  return 0;
}

/* A test of the window with made-up figures, for when no driver gives
   statistics yet: *Set RISC3DStats$Demo 1 before starting it. */
static _kernel_oserror *
demo (struct r3d_stats *s, const char **name)
{
  static uint64_t t, busy[5], jobs[5], cb[3], cj[3];
  static unsigned presents, d2d;
  static int n;
  static const char *en[5] = { "bin", "render", "TFU", "compute", "cache" };
  static const float load[5] = { 8, 55, 3, 6, 1 };
  n++;
  t += 500000000u;
  memset (s, 0, sizeof *s);
  s->version = 1;
  s->flags = 0xFF;
  s->nengines = 5;
  s->now_ns = t;
  for (int k = 0; k < 5; k++)
    {
      float f = load[k] * (1.0f + 0.6f * (float) ((n * (k + 3)) % 11) / 11.0f);
      busy[k] += (uint64_t) (f / 100.0f * 500000000.0f);
      jobs[k] += 30 + k;
      snprintf (s->engine[k].name, sizeof s->engine[k].name, "%s", en[k]);
      s->engine[k].busy_ns = busy[k];
      s->engine[k].jobs = (uint32_t) jobs[k];
    }
  s->mem_used = (uint64_t) (180 + (n % 40) * 3) << 20;
  s->mem_limit = (uint64_t) 1024 << 20;
  s->clock_mhz = 500, s->clock_max_mhz = 500;
  s->temp_mc = 52300 + (n % 7) * 200;
  s->arm_mhz = 1800;
  presents += 30, d2d += 4;
  s->presents = presents, s->desktop2d_ops = d2d;
  static const char *cn[3] = { "YSFlight", "OpenLara", "" };
  s->nclients = 3;
  for (int i = 0; i < 3; i++)
    {
      cb[i] += (uint64_t) ((i == 0 ? 0.4 : i == 1 ? 0.2 : 0.01) * 500000000.0);
      cj[i] += 60 - i * 25;
      s->client[i].task = i == 2 ? 0 : 0x10000 + i;
      snprintf (s->client[i].name, sizeof s->client[i].name, "%s", cn[i]);
      s->client[i].busy_ns = cb[i];
      s->client[i].jobs = (uint32_t) cj[i];
      s->client[i].mem_bytes = (uint64_t) (i == 0 ? 120 : i == 1 ? 64 : 2) << 20;
    }
  *name = "Demo figures (RISC3DStats$Demo)";
  return 0;
}

static int demo_on = -1;		/* (0.10) RISC3DStats$Demo: made-up figures, counters too */

static void
sample (void)
{
  int size = 0;
  const char *name = 0;
  if (demo_on < 0)
    demo_on = getenv ("RISC3DStats$Demo") != 0;
  _kernel_oserror *e = demo_on ? demo (&cur, &name)
    : _swix (RISC3D_Statistics, _INR (0, 2) | _OUTR (2, 3), 0, &cur, (int) BUFSIZE, &size, &name);
  if (e)
    {
      if ((e->errnum & 0xFFFFFF) == 0x823D05)
	snprintf (problem, sizeof problem, "The 3D driver here doesn't give statistics yet: a newer version will.");
      else if ((e->errnum & 0xFFFFFF) == 0x1E6 || (e->errnum & 0xFFFFFF) == 0x1E4)	/* no such SWI */
	snprintf (problem, sizeof problem, "Needs RISC3D 0.12 or later (!RISC3D in !Boot.Resources).");
      else
	snprintf (problem, sizeof problem, "%s", e->errmess);
      have_prev = 0;
      driver_name[0] = 0;
      return;
    }
  problem[0] = 0;
  snprintf (driver_name, sizeof driver_name, "%s", name ? name : "");
  if (cur.version < 1)
    {
      snprintf (problem, sizeof problem, "The driver's statistics are in a form this !RISC3DStats doesn't know.");
      return;
    }
  if (have_prev && cur.now_ns <= prev.now_ns)
    have_prev = 0;			/* the driver restarted */

  double dt = have_prev ? (double) (cur.now_ns - prev.now_ns) : 0;
  nengines = cur.nengines > R3D_STATS_ENGINES ? R3D_STATS_ENGINES : (int) cur.nengines;
  for (int k = 0; k < nengines; k++)
    {
      memcpy (engine_name[k], cur.engine[k].name, sizeof engine_name[k]);
      engine_name[k][sizeof engine_name[k] - 1] = 0;
      float v = 0;
      if (dt > 0 && cur.engine[k].busy_ns >= prev.engine[k].busy_ns)
	v = (float) ((cur.engine[k].busy_ns - prev.engine[k].busy_ns) * 100.0 / dt);
      if (v > 100)
	v = 100;
      push (busy[k], v);
    }
  push (mem_mb, (float) (cur.mem_used / 1048576.0));
  presents_s = dt > 0 ? (float) ((cur.presents - prev.presents) * 1e9 / dt) : 0;
  d2d_s = dt > 0 ? (float) ((cur.desktop2d_ops - prev.desktop2d_ops) * 1e9 / dt) : 0;

  nshown = 0;
  if (cur.flags & R3D_STATS_CLIENTS)
    for (unsigned i = 0; i < cur.nclients && nshown < MAXCLIENTS; i++)
      {
	const struct r3d_client *c = &cur.client[i], *p = prev_client (c->task, c->name);
	shown[nshown].task = c->task;
	memcpy (shown[nshown].name, c->name, sizeof shown[nshown].name);
	shown[nshown].name[sizeof shown[nshown].name - 1] = 0;
	shown[nshown].pct = p && dt > 0 && c->busy_ns >= p->busy_ns ? (float) ((c->busy_ns - p->busy_ns) * 100.0 / dt) : 0;
	shown[nshown].jobs_s = p && dt > 0 && c->jobs >= p->jobs ? (float) ((c->jobs - p->jobs) * 1e9 / dt) : 0;
	shown[nshown].mem = c->mem_bytes;
	nshown++;
      }
  if (nhist < HIST)
    nhist++;
  memcpy (&prev_u, &cur_u, sizeof prev_u);
  have_prev = 1;
}

/* --- the GPU's performance counters (0.06; RISC3D_Counters) ---------- */

/* Sets of events, by the driver's names (Linux's v3d_perfmon.c for V3D
   4.2); a name the driver doesn't list is left out. */
struct cset { const char *name, *hint; const char *events[8]; };
static const struct cset csets_v3d[] = {
  { "Shaders", "where the shader cores' (QPUs') time goes",
    { "cycle-count", "QPU-total-active-clk-cycles-fragment-shading",
      "QPU-total-active-clk-cycles-vertex-coord-shading", "QPU-total-clk-cycles-waiting-TMU",
      "QPU-total-clk-cycles-waiting-varyings", "QPU-total-clk-cycles-waiting-scoreboard",
      "QPU-total-idle-clk-cycles", 0 } },
  { "Textures", "texture reads and the caches behind them",
    { "cycle-count", "TMU-total-text-quads-access", "TMU-total-text-cache-miss",
      "QPU-total-clk-cycles-waiting-TMU", "L2T-total-cache-hit", "L2T-total-cache-miss", 0 } },
  { "Pixels", "fragments: depth tested, written, wasted",
    { "FEP-valid-quads", "TLB-quads-passing-z-and-stencil-test",
      "TLB-quads-not-passing-z-and-stencil-test", "TLB-quads-not-passing-stencil-test",
      "TLB-quads-written-to-color-buffer", "TLB-quads-with-zero-coverage", 0 } },
  { "Geometry", "primitives: drawn, culled, clipped",
    { "FEP-valid-primitives-rendered-pixels", "FEP-valid-primitives-no-rendered-pixels",
      "PTB-primitives-discarded-outside-viewport", "PTB-primitives-discarded-reversed",
      "PTB-primitives-need-clipping", "CLE-bin-thread-active-cycles",
      "CLE-render-thread-active-cycles", 0 } },
};
/* (0.12) Vivante GC cores (EtnaRender: Linux's etnaviv_perfmon.c names,
   "DOMAIN-SIGNAL"), EtnaRender's suggested sets. HI-IDLE_CYCLES is left
   out: on the GC2000 it's a second total-cycles register, not idle. */
static const struct cset csets_viv[] = {
  { "Load", "the GPU's cycles and the shaders' share",
    { "HI-TOTAL_CYCLES", "SH-SHADER_CYCLES", 0 } },
  { "Pixels", "quads in, early Z, pixels drawn and killed",
    { "RA-TOTAL_QUAD_COUNT", "RA-VALID_QUAD_COUNT_AFTER_EARLY_Z", "RA-CULLED_QUAD_COUNT",
      "PE-PIXEL_COUNT_DRAWN_BY_COLOR_PIPE", "PE-PIXEL_COUNT_KILLED_BY_DEPTH_PIPE",
      "PE-PIXEL_COUNT_KILLED_BY_COLOR_PIPE", 0 } },
  { "Shaders", "instructions for pixels and vertices",
    { "SH-PS_INST_COUNTER", "SH-RENDERED_PIXEL_COUNTER", "SH-VS_INST_COUNTER",
      "SH-RENDERED_VERTICE_COUNTER", 0 } },
  { "Textures", "texture requests and the cache",
    { "TX-TOTAL_TEXTURE_REQUESTS", "TX-CACHE_MISS_COUNT", "TX-CACHE_HIT_TEXEL_COUNT",
      "TX-CACHE_MISS_TEXEL_COUNT", 0 } },
  { "Memory", "bytes read and written, and stalls",
    { "HI-TOTAL_CYCLES", "HI-TOTAL_READ_BYTES8", "HI-TOTAL_WRITE_BYTES8",
      "HI-AXI_CYCLES_READ_REQUEST_STALLED", "HI-AXI_CYCLES_WRITE_REQUEST_STALLED", 0 } },
  { "Geometry", "primitives in, culled, rejected",
    { "PA-INPUT_PRIM_COUNTER", "PA-CULLED_COUNTER", "PA-TRIVIAL_REJECTED_COUNTER",
      "SE-CULLED_TRIANGLE_COUNT", 0 } },
};
static const struct cset *csets = csets_v3d;
static int NSETS = (int) (sizeof csets_v3d / sizeof csets_v3d[0]);
static int viv;				/* (0.12) the GPU is a Vivante (DRM name "etnaviv") */
#define MAXSETS 6
#define NQPU 8				/* V3D 4.2 on the Pi 4: 2 slices of 4 */

static int my_task;

/* *Set RISC3DStats$Log <file> to log clicks and counter calls */
static void
dlog (const char *fmt, ...)
{
  const char *f = getenv ("RISC3DStats$Log");
  if (!f)
    return;
  FILE *o = fopen (f, "a");
  if (!o)
    return;
  va_list ap;
  va_start (ap, fmt);
  vfprintf (o, fmt, ap);
  va_end (ap);
  fputc ('\n', o);
  fclose (o);
}
static int cset = -1;			/* the set being counted, or -1 */
static int force_redraw;		/* (0.12) the buttons changed without a click: redraw it all */
static int have_counters = -1;		/* the driver gives them: -1 not known yet */
static char counters_problem[120];
static int nev;
static unsigned ev_num[R3D_COUNTERS_MAX];
static char ev_name[R3D_COUNTERS_MAX][64];
static struct r3d_counters cprev, ccur;
static int cprev_ok;
static double ev_rate[R3D_COUNTERS_MAX];	/* a second */
static double cycles_rate;		/* cycle-count a second, if selected */

static int
event_number (const char *name)
{
  if (demo_on > 0)
    return 0;				/* (0.10) the demo has every event */
  for (unsigned n = 0; n < 256; n++)
    {
      const char *nm = 0, *desc = 0;
      if (_swix (RISC3D_Counters, _INR (0, 2) | _OUTR (0, 1), 0, 0, n, &nm, &desc))
	return -1;			/* past the last */
      if (nm && !strcmp (nm, name))
	return (int) n;
    }
  return -1;
}

static void
counters_choose (int set)
{
  cprev_ok = 0;
  nev = 0;
  counters_problem[0] = 0;
  if (set < 0)
    {
      if (cset >= 0)
	_swix (RISC3D_Counters, _INR (0, 3), 0, 1, ev_num, 0);	/* stop */
      cset = -1;
      return;
    }
  for (int i = 0; i < 8 && csets[set].events[i]; i++)
    {
      int n = event_number (csets[set].events[i]);
      if (n < 0)
	continue;
      ev_num[nev] = (unsigned) n;
      snprintf (ev_name[nev], sizeof ev_name[nev], "%s", csets[set].events[i]);
      nev++;
    }
  _kernel_oserror *e = nev && demo_on <= 0 ? _swix (RISC3D_Counters, _INR (0, 3), 0, 1, ev_num, nev) : 0;
  dlog ("choose %d: %d events, %s", set, nev, e ? e->errmess : "ok");
  if (e || !nev)
    {
      snprintf (counters_problem, sizeof counters_problem, "%s", e ? e->errmess : "The driver has none of this set's events.");
      cset = -1;
      nev = 0;
      return;
    }
  cset = set;
}

static void
counters_sample (void)
{
  if (demo_on > 0)
    {
      /* (0.10) made-up rates: 500 MHz, fragment shading about half of what the QPUs can issue */
      have_counters = 1;
      static const struct { const char *ev; double rate; } d[] = {
	{ "cycle-count", 500e6 }, { "QPU-total-active-clk-cycles-fragment-shading", 0.52e9 },
	{ "QPU-total-active-clk-cycles-vertex-coord-shading", 0.08e9 }, { "QPU-total-clk-cycles-waiting-TMU", 0.15e9 },
	{ "QPU-total-clk-cycles-waiting-varyings", 0.01e9 }, { "QPU-total-clk-cycles-waiting-scoreboard", 0.03e9 },
	{ "QPU-total-idle-clk-cycles", 0.12e9 } };
      cycles_rate = 0;
      for (int i = 0; i < nev; i++)
	{
	  ev_rate[i] = 2.5e6 * (i + 1);
	  for (unsigned k = 0; k < sizeof d / sizeof d[0]; k++)
	    if (!strcmp (ev_name[i], d[k].ev))
	      ev_rate[i] = d[k].rate * (0.9 + 0.2 * (rand () % 100) / 100.0);
	  if (!strcmp (ev_name[i], "cycle-count"))
	    cycles_rate = ev_rate[i];
	}
      return;
    }
  /* (0.12) the driver may have changed since the last look (one loaded
     later, with counters where the last had none, or another GPU): look
     every sample, and start again when it has */
  {
    const char *dn = 0, *drm = 0;
    unsigned fl = 0;
    static char last[96] = "?";
    char now[96];
    if (_swix (RISC3D_Info, _OUTR (3, 4) | _OUT (6), &dn, &fl, &drm))
      dn = 0, drm = 0;
    snprintf (now, sizeof now, "%s|%s", dn ? dn : "", drm ? drm : "");
    if (strcmp (now, last))
      {
	dlog ("driver now %s (was %s)", now, last);
	snprintf (last, sizeof last, "%s", now);
	viv = drm && !strcmp (drm, "etnaviv");
	csets = viv ? csets_viv : csets_v3d;
	NSETS = viv ? (int) (sizeof csets_viv / sizeof csets_viv[0]) : (int) (sizeof csets_v3d / sizeof csets_v3d[0]);
	have_counters = -1;
	cset = -1;
	nev = 0;
	cprev_ok = 0;
	counters_problem[0] = 0;
	force_redraw = 1;
      }
  }
  if (have_counters < 0)
    {
      const char *nm = 0, *desc = 0;
      _kernel_oserror *e = _swix (RISC3D_Counters, _INR (0, 2) | _OUTR (0, 1), 0, 0, 0, &nm, &desc);
      have_counters = !e;
      if (e)
	snprintf (counters_problem, sizeof counters_problem, "%s",
		  (e->errnum & 0xFFFFFF) == 0x823D06 ? "The 3D driver here doesn't give performance counters."
		  : (e->errnum & 0xFFFFFF) == 0x1E6 ? "Needs RISC3D 0.13 or later." : e->errmess);
    }
  if (cset < 0)
    return;
  int size = (int) sizeof ccur;
  if (_swix (RISC3D_Counters, _INR (0, 3) | _OUT (3), 0, 2, &ccur, size, &size))
    return;
  if (ccur.task != (unsigned) my_task || ccur.count != (unsigned) nev)
    {
      /* (0.12) no selection at all: the driver was reloaded (or stopped
	 them), not another program */
      snprintf (counters_problem, sizeof counters_problem, "%s",
		ccur.count == 0 ? "Counting stopped (the driver was restarted): choose a set to start again."
		: "Another program has chosen the counters: choose a set to take them back.");
      cset = -1;
      nev = 0;
      force_redraw = 1;
      return;
    }
  if (cprev_ok && ccur.now_ns > cprev.now_ns)
    {
      double dt = (double) (ccur.now_ns - cprev.now_ns) / 1e9;
      cycles_rate = 0;
      for (int i = 0; i < nev; i++)
	{
	  ev_rate[i] = ccur.values[i] >= cprev.values[i] ? (double) (ccur.values[i] - cprev.values[i]) / dt : 0;
	  if (!strcmp (ev_name[i], "cycle-count") || !strcmp (ev_name[i], "HI-TOTAL_CYCLES"))
	    cycles_rate = ev_rate[i];
	}
    }
  cprev = ccur;
  cprev_ok = 1;
}

/* A friendlier name for an event, and whether it's QPU time (shown as a
   share of the QPUs' time) */
static const char *
event_label (const char *n, int *qpu_time)
{
  static const struct { const char *ev, *label; int qpu; } t[] = {
    { "cycle-count", "GPU cycles", 0 },
    { "QPU-total-active-clk-cycles-fragment-shading", "Shading pixels", 1 },
    { "QPU-total-active-clk-cycles-vertex-coord-shading", "Shading vertices", 1 },
    { "QPU-total-clk-cycles-waiting-TMU", "Waiting for textures", 1 },
    { "QPU-total-clk-cycles-waiting-varyings", "Waiting for varyings", 1 },
    { "QPU-total-clk-cycles-waiting-scoreboard", "Waiting for the tile buffer", 1 },
    { "QPU-total-idle-clk-cycles", "Idle", 1 },
    { "TMU-total-text-quads-access", "Texture accesses", 0 },
    { "TMU-total-text-cache-miss", "Texture cache misses", 0 },
    { "L2T-total-cache-hit", "L2 cache hits", 0 },
    { "L2T-total-cache-miss", "L2 cache misses", 0 },
    { "FEP-valid-quads", "Pixel quads in", 0 },
    { "TLB-quads-passing-z-and-stencil-test", "Passed depth test", 0 },
    { "TLB-quads-not-passing-z-and-stencil-test", "Failed depth test", 0 },
    { "TLB-quads-not-passing-stencil-test", "Failed stencil test", 0 },
    { "TLB-quads-written-to-color-buffer", "Written to colour", 0 },
    { "TLB-quads-with-zero-coverage", "No coverage", 0 },
    { "FEP-valid-primitives-rendered-pixels", "Primitives drawn", 0 },
    { "FEP-valid-primitives-no-rendered-pixels", "Primitives drawing nothing", 0 },
    { "PTB-primitives-discarded-outside-viewport", "Off screen", 0 },
    { "PTB-primitives-discarded-reversed", "Back-facing", 0 },
    { "PTB-primitives-need-clipping", "Clipped", 0 },
    { "CLE-bin-thread-active-cycles", "Binning (cycles)", 0 },
    { "CLE-render-thread-active-cycles", "Rendering (cycles)", 0 },
    /* (0.12) Vivante */
    { "HI-TOTAL_CYCLES", "GPU cycles", 0 },
    { "SH-SHADER_CYCLES", "Shader cycles", 0 },
    { "RA-TOTAL_QUAD_COUNT", "Pixel quads in", 0 },
    { "RA-VALID_QUAD_COUNT_AFTER_EARLY_Z", "Passed early Z", 0 },
    { "RA-CULLED_QUAD_COUNT", "Culled quads", 0 },
    { "PE-PIXEL_COUNT_DRAWN_BY_COLOR_PIPE", "Pixels drawn", 0 },
    { "PE-PIXEL_COUNT_KILLED_BY_DEPTH_PIPE", "Killed by depth", 0 },
    { "PE-PIXEL_COUNT_KILLED_BY_COLOR_PIPE", "Killed by colour", 0 },
    { "SH-PS_INST_COUNTER", "Pixel shader instructions", 0 },
    { "SH-RENDERED_PIXEL_COUNTER", "Pixels shaded", 0 },
    { "SH-VS_INST_COUNTER", "Vertex shader instructions", 0 },
    { "SH-RENDERED_VERTICE_COUNTER", "Vertices shaded", 0 },
    { "TX-TOTAL_TEXTURE_REQUESTS", "Texture requests", 0 },
    { "TX-CACHE_MISS_COUNT", "Texture cache misses", 0 },
    { "TX-CACHE_HIT_TEXEL_COUNT", "Texels from the cache", 0 },
    { "TX-CACHE_MISS_TEXEL_COUNT", "Texels missed", 0 },
    { "HI-TOTAL_READ_BYTES8", "Read from memory", 0 },
    { "HI-TOTAL_WRITE_BYTES8", "Written to memory", 0 },
    { "HI-AXI_CYCLES_READ_REQUEST_STALLED", "Reads stalled (cycles)", 0 },
    { "HI-AXI_CYCLES_WRITE_REQUEST_STALLED", "Writes stalled (cycles)", 0 },
    { "PA-INPUT_PRIM_COUNTER", "Primitives in", 0 },
    { "PA-CULLED_COUNTER", "Culled", 0 },
    { "PA-TRIVIAL_REJECTED_COUNTER", "Rejected", 0 },
    { "SE-CULLED_TRIANGLE_COUNT", "Triangles culled", 0 },
  };
  for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++)
    if (!strcmp (t[i].ev, n))
      {
	*qpu_time = t[i].qpu;
	return t[i].label;
      }
  *qpu_time = 0;
  return n;
}

/* --- drawing ---------------------------------------------------------- */

/* 0.07: drawn the way RISC OS draws its own windows, not as a web
   dashboard: the Wimp's grey, the desktop font, grooved boxes with their
   titles in the border (as Configure's), plain line graphs on white,
   the Wimp's own radio buttons, and label: value lines. */

#define WIN_W 1120
static int WIN_H = 1220;
#define PAD 20
#define LINE 44				/* a line of desktop text */

static int nev_shown (void) { return nev; }
static int chip_rows = 1;		/* (0.12) rows of set buttons */
#define QPU_ISSUE 2			/* (0.11) what 8 QPUs can issue a GPU cycle: each
					   issues once every 4 cycles (V3DRender, measured) */

static int
counters_height (void)
{
  /* (0.10) the Shaders set has a line saying what its shares are of */
  return 50 + 56 * chip_rows + (nev_shown () ? nev_shown () * LINE : LINE) + (cset == 0 && nev && !viv ? LINE : 0) + 20;
}

static int
content_height (void)
{
  int rows = nshown < 1 ? 1 : nshown;
  return 16 + (50 + 3 * LINE + 16) + 24 + 330 + 24 + 210 + 24 + counters_height () + 24
    + (50 + LINE + rows * LINE + 16) + 20;
}

static unsigned
rgb (unsigned r, unsigned g, unsigned b)
{
  return b << 24 | g << 16 | r << 8;
}

#define C_WIMP    rgb (221, 221, 221)	/* the Wimp's grey (colour 1) */
#define C_WHITE   rgb (255, 255, 255)
#define C_BLACK   rgb (0, 0, 0)
#define C_DARK    rgb (85, 85, 85)	/* colour 5 */
#define C_MID     rgb (153, 153, 153)	/* colour 4 */
#define C_GRID    rgb (221, 221, 221)
#define C_RED     rgb (221, 0, 0)

static unsigned
engine_rgb (int k)
{
  /* the Wimp's palette, as near as it goes */
  static const unsigned char c[R3D_STATS_ENGINES][3] = {
    { 0, 68, 153 }, { 0, 153, 0 }, { 238, 153, 0 }, { 153, 0, 153 },
    { 119, 119, 119 }, { 0, 187, 187 }, { 187, 170, 0 }, { 187, 0, 0 }
  };
  return rgb (c[k][0], c[k][1], c[k][2]);
}

static int ox, oy;			/* screen position of the work area's origin */
static int chip_x0[MAXSETS + 1], chip_x1[MAXSETS + 1], chip_y0[MAXSETS + 1], chip_y1[MAXSETS + 1];	/* (0.12) a row each */	/* the counters' radio buttons, work area */

static void
gcol (unsigned colour)
{
  _swix (ColourTrans_SetGCOL, _IN (0) | _INR (3, 4), colour, 0, 0);
}

static void
plot (int code, int x, int y)
{
  _swix (OS_Plot, _INR (0, 2), code, ox + x, oy + y);
}

static void
rect (int x0, int y0, int x1, int y1, unsigned colour)
{
  if (x1 < x0 || y1 < y0)
    return;
  gcol (colour);
  plot (4, x0, y0);
  plot (96 + 5, x1, y1);
}

static void
hline (int x0, int x1, int y, unsigned colour)
{
  gcol (colour);
  plot (4, x0, y);
  plot (5, x1, y);
}

static void
vline (int x, int y0, int y1, unsigned colour)
{
  gcol (colour);
  plot (4, x, y0);
  plot (5, x, y1);
}

/* --- text, in the desktop font --- */

static void fonts_find (void) {}
static void fonts_lose (void) {}

static int
width (const char *s)
{
  int w = 0;
  _swix (Wimp_TextOp, _INR (0, 2) | _OUT (0), 1, s, 0, &w);
  return w;
}

static void
say (int x, int y, unsigned fg, const char *s)
{
  _swix (Wimp_TextOp, _INR (0, 2), 0, fg, C_WIMP);
  _swix (Wimp_TextOp, _INR (0, 5), 2u | 1u << 30, s, -1, -1, ox + x, oy + y);
}

static void
say_right (int x, int y, unsigned fg, const char *s)
{
  say (x - width (s), y, fg, s);
}

/* a grooved box with its title in the top border, as in Configure */
static void
box (int x0, int y0, int x1, int y1, const char *title)
{
  int ty = y1 - 22;			/* the border's line, through the title */
  int tw = width (title);
  /* the groove: dark, then white just inside */
  hline (x0, x0 + 24, ty, C_MID), hline (x0 + 40 + tw, x1, ty, C_MID);
  hline (x0 + 2, x0 + 24, ty - 2, C_WHITE), hline (x0 + 40 + tw, x1 - 2, ty - 2, C_WHITE);
  vline (x0, y0, ty, C_MID), vline (x0 + 2, y0 + 2, ty - 2, C_WHITE);
  vline (x1 - 2, y0 + 2, ty, C_MID), vline (x1, y0, ty, C_WHITE);
  hline (x0, x1, y0 + 2, C_MID), hline (x0, x1, y0, C_WHITE);
  say (x0 + 32, y1 - 34, C_BLACK, title);
}

/* a radio button as the Wimp draws one: a sunken white circle, with a
   dark dot when it's chosen. (The Wimp's own radiooff/radioon sprites
   came out as slivers when plotted into the 32 bpp sprite.) x, y is the
   bottom left of a 40 x 40 square. */
static void
circle (int cx, int cy, int r, unsigned colour)
{
  gcol (colour);
  plot (4, cx, cy);
  plot (152 + 5, cx + r, cy);
}

static void
radio (int x, int y, int on)
{
  int cx = x + 20, cy = y + 20;
  circle (cx - 1, cy + 1, 18, C_MID);		/* the shadow, up and left */
  circle (cx + 1, cy - 1, 18, C_WHITE);		/* the light, down and right */
  circle (cx, cy, 16, C_WHITE);
  if (on)
    circle (cx, cy, 8, C_BLACK);
}

/* --- graphs: plain lines on white --- */

static void
line_graph (const float *h, float ymax, int x0, int y0, int x1, int y1, unsigned colour)
{
  if (nhist < 2 || ymax <= 0)
    return;
  gcol (colour);
  for (int pass = 0; pass < 2; pass++)
    for (int i = 0; i < nhist; i++)
      {
	int x = x1 - (nhist - 1 - i) * (x1 - x0) / (HIST - 1);
	float v = h[i] > ymax ? ymax : h[i] < 0 ? 0 : h[i];
	int y = y0 + (int) (v / ymax * (y1 - y0)) + pass * 2;
	plot (i ? 5 : 4, x, y);
      }
}

static void
graph_frame (int x0, int y0, int x1, int y1, int lines, const char *(*label) (int))
{
  rect (x0, y0, x1, y1, C_WHITE);
  for (int k = 1; k < lines; k++)
    hline (x0, x1, y0 + (y1 - y0) * k / lines, C_GRID);
  /* a slab, inset, as a writable icon's */
  hline (x0 - 2, x1 + 2, y1 + 2, C_MID), vline (x0 - 2, y0 - 2, y1 + 2, C_MID);
  hline (x0 - 2, x1 + 2, y0 - 2, C_WHITE), vline (x1 + 2, y0 - 2, y1 + 2, C_WHITE);
  if (label)
    for (int k = 0; k <= lines; k += lines / 2 ? lines / 2 : 1)
      say_right (x0 - 12, y0 + (y1 - y0) * k / lines - 10, C_DARK, label (k));
}

static const char *
pct_label (int k)
{
  static char b[8];
  snprintf (b, sizeof b, "%d%%", k * 25);
  return b;
}

static float mem_top;
static const char *
mem_label (int k)
{
  static char b[16];
  snprintf (b, sizeof b, "%.0f MB", mem_top * k / 4);
  return b;
}

static void
fmt_mem (char *b, size_t n, uint64_t bytes)
{
  if (bytes >= 10u * 1048576u)
    snprintf (b, n, "%.0f MB", bytes / 1048576.0);
  else if (bytes >= 1048576u)
    snprintf (b, n, "%.1f MB", bytes / 1048576.0);
  else
    snprintf (b, n, "%.0f KB", bytes / 1024.0);
}

/* label: value, the value at a fixed column */
static void
field (int x, int y, int col, const char *label, const char *value)
{
  say (x, y, C_DARK, label);
  say (x + col, y, C_BLACK, value);
}

/* a bar as the Task Manager draws one */
static void
bar (int x0, int y, int x1, float pct, unsigned colour)
{
  rect (x0, y, x1, y + 24, C_WHITE);
  int bx = x0 + (int) ((x1 - x0) * (pct > 100 ? 100 : pct < 0 ? 0 : pct) / 100);
  if (bx > x0)
    rect (x0, y, bx, y + 24, colour);
  hline (x0 - 2, x1 + 2, y + 26, C_MID), vline (x0 - 2, y - 2, y + 26, C_MID);
  hline (x0 - 2, x1 + 2, y - 2, C_WHITE), vline (x1 + 2, y - 2, y + 26, C_WHITE);
}

static void
redraw_contents (void)
{
  char b[200], c[64];
  rect (0, -WIN_H, WIN_W, 0, C_WIMP);
  int x0 = PAD, x1 = WIN_W - PAD;

  /* GPU */
  int y = -16, h = 50 + 3 * LINE + 16;
  box (x0, y - h, x1, y, driver_name[0] ? driver_name : "GPU");
  int ly = y - 50 - 30, cx2 = WIN_W / 2 + 10, col = 200;
  if (problem[0])
    {
      say (x0 + 32, ly, C_RED, problem);
      return;
    }
  float busiest = 0;
  for (int k = 0; k < nengines; k++)
    if (nhist && busy[k][nhist - 1] > busiest)
      busiest = busy[k][nhist - 1];
  snprintf (b, sizeof b, "%.0f%%", busiest);
  field (x0 + 32, ly, col, "Busy:", b);
  if (cur.flags & R3D_STATS_MEMORY)
    {
      fmt_mem (b, sizeof b, cur.mem_used);
      fmt_mem (c, sizeof c, cur.mem_limit);
      size_t n = strlen (b);
      snprintf (b + n, sizeof b - n, " of %s", c);
      field (cx2, ly, col, "Memory:", b);
    }
  ly -= LINE;
  if (cur.flags & R3D_STATS_CLOCK)
    {
      snprintf (b, sizeof b, "%u MHz", cur.clock_mhz);
      field (x0 + 32, ly, col, "Clock:", b);
    }
  if (cur.flags & R3D_STATS_TEMPERATURE)
    {
      snprintf (b, sizeof b, "%.0f\xB0" "C", cur.temp_mc / 1000.0);
      field (cx2, ly, col, "Temperature:", b);
    }
  ly -= LINE;
  if (cur.flags & R3D_STATS_PRESENTS)
    {
      snprintf (b, sizeof b, "%.0f a second", presents_s);
      field (x0 + 32, ly, col, "Frames:", b);
    }
  if (cur.flags & R3D_STATS_ARM_CLOCK)
    {
      snprintf (b, sizeof b, "%u MHz", cur.arm_mhz);
      field (cx2, ly, col, "ARM clock:", b);
    }

  /* engines */
  y -= h + 24;
  h = 330;
  box (x0, y - h, x1, y, "Engines (last 75 seconds)");
  int gx0 = x0 + 140, gx1 = x1 - 24, gy1 = y - 74, gy0 = y - h + 70;	/* (0.08) room for the labels inside the box */
  graph_frame (gx0, gy0, gx1, gy1, 4, pct_label);
  for (int k = nengines - 1; k >= 0; k--)
    line_graph (busy[k], 100, gx0, gy0, gx1, gy1, engine_rgb (k));
  /* (0.09) the key: each engine gets a fixed slot wide enough for
     "name 100%", spread across the box, so it stays inside the box's
     border and doesn't shift as the figures change */
  int slot[R3D_STATS_ENGINES], used = 0;
  for (int k = 0; k < nengines; k++)
    {
      snprintf (b, sizeof b, "%s 100%%", engine_name[k]);
      slot[k] = 30 + width (b);
      used += slot[k];
    }
  int kx0 = x0 + 32, kx1 = x1 - 32;
  int gap = nengines > 1 ? (kx1 - kx0 - used) / (nengines - 1) : 0;
  if (gap < 8)
    gap = 8;
  int lx = kx0, lyy = y - h + 22;
  for (int k = 0; k < nengines; k++)
    {
      float v = nhist ? busy[k][nhist - 1] : 0;
      snprintf (b, sizeof b, "%s %.0f%%", engine_name[k], v);
      rect (lx, lyy + 4, lx + 20, lyy + 24, engine_rgb (k));
      say (lx + 30, lyy, C_BLACK, b);
      lx += slot[k] + gap;
    }

  /* memory */
  y -= h + 24;
  h = 210;
  if (cur.flags & R3D_STATS_MEMORY)
    {
      float peak = 0, limit = (float) (cur.mem_limit / 1048576.0);
      for (int i = 0; i < nhist; i++)
	if (mem_mb[i] > peak)
	  peak = mem_mb[i];
      float want = peak * 1.25f > 16 ? peak * 1.25f : 16;
      mem_top = 16;
      while (mem_top < want)
	mem_top *= 2;
      if (limit > 0 && mem_top > limit)
	mem_top = limit;
      box (x0, y - h, x1, y, "Memory");
      gy1 = y - 74, gy0 = y - h + 34;
      graph_frame (gx0, gy0, gx1, gy1, 4, mem_label);
      line_graph (mem_mb, mem_top, gx0, gy0, gx1, gy1, C_RED);
    }
  else
    {
      box (x0, y - h, x1, y, "Memory");
      say (x0 + 32, y - 90, C_DARK, "The driver doesn't say.");
    }

  /* the performance counters */
  y -= h + 24;
  h = counters_height ();
  box (x0, y - h, x1, y, "Counters");
  {
    int rx = x0 + 32, ry = y - 50 - 34;
    chip_rows = 1;
    for (int k = -1; k < NSETS; k++)
      {
	const char *nm = k < 0 ? "Off" : csets[k].name;
	if (rx + 48 + width (nm) > x1 - 32)	/* (0.12) wrap */
	  {
	    rx = x0 + 32, ry -= 56;
	    chip_rows++;
	  }
	radio (rx, ry - 6, k == cset);
	say (rx + 48, ry, C_BLACK, nm);
	int w = 48 + width (nm);
	chip_x0[k + 1] = rx, chip_x1[k + 1] = rx + w, chip_y0[k + 1] = ry - 10, chip_y1[k + 1] = ry + 34;
	rx += w + 40;
      }
    ry -= 56;
    if (counters_problem[0] || have_counters == 0)
      say (x0 + 32, ry, C_RED, counters_problem);
    else if (cset < 0)
      say (x0 + 32, ry, C_DARK, "Not counting.");
    double qpu_total = 0, tmu_reads = 0, l2_all = 0, quads_in = 0;
    for (int i = 0; i < nev; i++)
      {
	int q = 0;
	event_label (ev_name[i], &q);
	if (q)
	  qpu_total += ev_rate[i];
	if (!strcmp (ev_name[i], "TMU-total-text-quads-access"))
	  tmu_reads = ev_rate[i];
	if (!strncmp (ev_name[i], "L2T-total-cache-", 16))
	  l2_all += ev_rate[i];
	if (!strcmp (ev_name[i], "FEP-valid-quads"))
	  quads_in = ev_rate[i];
      }
    int c_bar = x0 + 440, c_bar1 = x0 + 700;
    for (int i = 0; i < nev; i++, ry -= LINE)
      {
	int qpu = 0;
	const char *lab = event_label (ev_name[i], &qpu);
	/* (0.11) events V3DRender found read 0 on the Pi 4 (0 A.D.'s runs) */
	if (!strncmp (driver_name, "V3DRender", 9)
	    && (!strcmp (ev_name[i], "QPU-total-clk-cycles-waiting-scoreboard")
		|| !strcmp (ev_name[i], "TLB-quads-with-zero-coverage")))
	  lab = !strcmp (ev_name[i], "TLB-quads-with-zero-coverage") ? "No coverage (not counted)" : "Tile buffer (not counted)";
	/* (0.12) EtnaRender: it reads 0 on the GC2000 in every test so far */
	if (viv && !strcmp (ev_name[i], "SH-SHADER_CYCLES") && ev_rate[i] == 0)
	  lab = "Shader cycles (reads 0 so far)";
	say (x0 + 32, ry, C_BLACK, lab);
	double v = ev_rate[i], pct = -1;
	/* (0.10, 0.11) QPU time: of what all 8 QPUs can issue, 2 x GPU
	   cycles, when the driver gives cycle-count (V3DRender: the
	   counters are totals over the QPUs, one a QPU every 4 cycles at
	   most, and much of their time is in none of them), else of the
	   QPU time counted */
	if (qpu && cset == 0 && cycles_rate > 0)
	  pct = v * 100.0 / (QPU_ISSUE * cycles_rate);
	else if (qpu && qpu_total > 0 && cset == 0)
	  pct = v * 100.0 / qpu_total;
	if (pct > 100)
	  pct = 100;
	else if (!strcmp (ev_name[i], "TMU-total-text-cache-miss") && tmu_reads > 0)
	  pct = v * 100.0 / tmu_reads;
	else if (!strncmp (ev_name[i], "L2T-total-cache-", 16) && l2_all > 0)
	  pct = v * 100.0 / l2_all;
	else if (!strncmp (ev_name[i], "TLB-", 4) && quads_in > 0)
	  pct = v * 100.0 / quads_in;
	/* (0.12) Vivante: the shaders' share of the GPU's cycles, and its
	   8-byte units as bytes */
	if (viv && !strcmp (ev_name[i], "SH-SHADER_CYCLES") && cycles_rate > 0)
	  pct = v * 100.0 / cycles_rate, pct = pct > 100 ? 100 : pct;
	int bytes = viv && (strstr (ev_name[i], "BYTES8") || strstr (ev_name[i], "8B"));
	if (bytes)
	  v *= 8;
	char vb[64];
	if (bytes)
	  snprintf (vb, sizeof vb, v >= 1e9 ? "%.2f GB/s" : v >= 1e6 ? "%.1f MB/s" : "%.1f KB/s",
		    v >= 1e9 ? v / 1e9 : v >= 1e6 ? v / 1e6 : v / 1e3);
	else if (v >= 1e9)
	  snprintf (vb, sizeof vb, "%.2f G/s", v / 1e9);
	else if (v >= 1e6)
	  snprintf (vb, sizeof vb, "%.1f M/s", v / 1e6);
	else if (v >= 1e3)
	  snprintf (vb, sizeof vb, "%.1f K/s", v / 1e3);
	else
	  snprintf (vb, sizeof vb, "%.0f/s", v);
	if (pct >= 0)
	  {
	    bar (c_bar, ry - 2, c_bar1, (float) pct, engine_rgb (0));
	    char pb[16];
	    snprintf (pb, sizeof pb, "%.0f%%", pct);
	    say_right (c_bar1 + 90, ry, C_BLACK, pb);
	  }
	say_right (x1 - 32, ry, C_BLACK, vb);
      }
    if (cset == 0 && nev && !viv)
      say (x0 + 32, ry, C_DARK, cycles_rate > 0 ? "Shares are of what all 8 QPUs can issue (2 x GPU cycles)."
				   : "Shares are of the QPU time counted.");
  }

  /* programs */
  y -= h + 24;
  h = y + WIN_H - 20;
  box (x0, y - h, x1, y, "Programs");
  int ry = y - 50 - 34;
  int c_bar = x0 + 440, c_bar1 = x0 + 700, c_jobs = x1 - 200, c_mem = x1 - 32;
  say (x0 + 32, ry, C_DARK, "Name");
  say (c_bar, ry, C_DARK, "GPU");
  say_right (c_jobs, ry, C_DARK, "Jobs/s");
  say_right (c_mem, ry, C_DARK, "Memory");
  ry -= LINE;
  if (!(cur.flags & R3D_STATS_CLIENTS))
    say (x0 + 32, ry, C_DARK, "The driver doesn't list them.");
  else if (!nshown)
    say (x0 + 32, ry, C_DARK, "None.");
  for (int i = 0; i < nshown && ry > -WIN_H + 30; i++, ry -= LINE)
    {
      const char *nm = shown[i].name[0] ? shown[i].name : shown[i].task ? "(a task)" : "(not a task)";
      say (x0 + 32, ry, C_BLACK, nm);
      bar (c_bar, ry - 2, c_bar1, shown[i].pct, engine_rgb (1));
      snprintf (b, sizeof b, "%.0f%%", shown[i].pct);
      say_right (c_bar1 + 90, ry, C_BLACK, b);
      snprintf (b, sizeof b, "%.0f", shown[i].jobs_s);
      say_right (c_jobs, ry, C_BLACK, b);
      fmt_mem (b, sizeof b, shown[i].mem);
      say_right (c_mem, ry, C_BLACK, b);
    }
}

/* --- the Wimp --------------------------------------------------------- */

static int win = -1;
static char title[96] = "RISC3D Stats";	/* (0.13) room for a 63-character driver name */

static int
create_window (void)
{
  static int blk[23];
  memset (blk, 0, sizeof blk);
  blk[0] = 0, blk[1] = -WIN_H, blk[2] = WIN_W, blk[3] = 0;
  blk[6] = -1;
  /* new format, moveable; back, close, title, toggle size, vertical
     scroll bar, adjust size */
  blk[7] = (int) (0x80000002u | (1u << 24) | (1u << 25) | (1u << 26) | (1u << 27) | (1u << 28) | (1u << 29));
  unsigned char *col = (unsigned char *) &blk[8];
  col[0] = 7, col[1] = 2, col[2] = 7, col[3] = 1, col[4] = 3, col[5] = 1, col[6] = 12, col[7] = 0;
  blk[10] = 0, blk[11] = -WIN_H, blk[12] = WIN_W, blk[13] = 0;
  blk[14] = 0x119;				/* title: text, centred, indirected */
  blk[15] = 3 << 12;			/* (0.06) clicks: the counters' buttons */
  blk[16] = 1;
  blk[17] = 0;
  blk[18] = (int) title, blk[19] = -1, blk[20] = (int) sizeof title;
  blk[21] = 0;
  int h = -1;
  if (_swix (Wimp_CreateWindow, _IN (1) | _OUT (0), blk, &h))
    return -1;
  return h;
}

static void
open_centred (void)
{
  int sw = 0, sh = 0, ex = 1, ey = 1;
  _swix (OS_ReadModeVariable, _INR (0, 1) | _OUT (2), -1, 11, &sw);
  _swix (OS_ReadModeVariable, _INR (0, 1) | _OUT (2), -1, 12, &sh);
  _swix (OS_ReadModeVariable, _INR (0, 1) | _OUT (2), -1, 4, &ex);
  _swix (OS_ReadModeVariable, _INR (0, 1) | _OUT (2), -1, 5, &ey);
  int w = (sw + 1) << ex, h = (sh + 1) << ey;
  int vh = WIN_H < h - 200 ? WIN_H : h - 200;
  int x = (w - WIN_W) / 2, y = (h + vh) / 2;
  int b[8] = { win, x, y - vh, x + WIN_W, y, 0, 0, -1 };
  _swix (Wimp_OpenWindow, _IN (1), b);
}

/* (0.03) Drawn once a sample into a sprite in the screen's own depth,
   then plotted: the window no longer flickers as it's repainted. If the
   sprite can't be made (no memory), it's drawn straight to the screen as
   before. */
static int *spr_area;
static int spr_w, spr_h, spr_ex, spr_ey, spr_log2bpp;

static int
sprite_make (void)
{
  int ex = 1, ey = 1, l2 = 5;
  _swix (OS_ReadModeVariable, _INR (0, 1) | _OUT (2), -1, 4, &ex);
  _swix (OS_ReadModeVariable, _INR (0, 1) | _OUT (2), -1, 5, &ey);
  _swix (OS_ReadModeVariable, _INR (0, 1) | _OUT (2), -1, 9, &l2);
  int w = WIN_W >> ex, h = WIN_H >> ey;
  if (spr_area && w == spr_w && h == spr_h && ex == spr_ex && ey == spr_ey && l2 == spr_log2bpp)
    return 1;
  free (spr_area);
  spr_area = 0;
  if (l2 < 4)				/* 256 colours or fewer: draw directly */
    return 0;
  int type = l2 == 5 ? 6 : 5;		/* 32 or 16 bits a pixel */
  int row = l2 == 5 ? w * 4 : ((w * 2 + 3) & ~3);
  int size = 16 + 44 + row * h + 16;
  spr_area = malloc (size);
  if (!spr_area)
    return 0;
  spr_area[0] = size;
  spr_area[2] = 16;
  _swix (OS_SpriteOp, _INR (0, 1), 256 + 9, spr_area);
  unsigned mode = (unsigned) type << 27 | (unsigned) (180 >> ey) << 14 | (unsigned) (180 >> ex) << 1 | 1u;
  if (_swix (OS_SpriteOp, _INR (0, 6), 256 + 15, spr_area, "stats", 0, w, h, mode))
    {
      free (spr_area);
      spr_area = 0;
      return 0;
    }
  spr_w = w, spr_h = h, spr_ex = ex, spr_ey = ey, spr_log2bpp = l2;
  return 1;
}

static void
sprite_render (void)
{
  if (!sprite_make ())
    return;
  int s0, s1, s2, s3;
  if (_swix (OS_SpriteOp, _INR (0, 3) | _OUTR (0, 3), 256 + 60, spr_area, "stats", 0, &s0, &s1, &s2, &s3))
    {
      free (spr_area);
      spr_area = 0;
      return;
    }
  ox = 0, oy = WIN_H;			/* the sprite's bottom left is (0, -WIN_H) */
  redraw_contents ();
  _swix (OS_SpriteOp, _INR (0, 3), s0, s1, s2, s3);
}

static void
paint (int *b)
{
  ox = b[1] - b[5];
  oy = b[4] - b[6];
  if (spr_area)
    _swix (OS_SpriteOp, _INR (0, 7), 256 + 52, spr_area, "stats", ox, oy - WIN_H, 0, 0, 0);
  else
    redraw_contents ();
}

static void
redraw (int *b)
{
  int more = 0;
  b[0] = win;
  _swix (Wimp_RedrawWindow, _IN (1) | _OUT (0), b, &more);
  while (more)
    {
      paint (b);
      _swix (Wimp_GetRectangle, _IN (1) | _OUT (0), b, &more);
    }
}

static void
refresh (void)
{
  int b[11];
  sprite_render ();
  b[0] = win;
  b[1] = 0, b[2] = -WIN_H, b[3] = WIN_W, b[4] = 0;
  int more = 0;
  _swix (Wimp_UpdateWindow, _IN (1) | _OUT (0), b, &more);
  while (more)
    {
      paint (b);
      _swix (Wimp_GetRectangle, _IN (1) | _OUT (0), b, &more);
    }
}

/* the programs card grows with the programs listed: so does the window's
   work area, and its visible height where it showed it all */
static void
fit_height (void)
{
  int want = content_height ();
  if (want == WIN_H)
    return;
  int st[9] = { win };
  _swix (Wimp_GetWindowState, _IN (1), st);
  int was_all = st[4] - st[2] >= WIN_H - 4;
  WIN_H = want;
  int ext[4] = { 0, -WIN_H, WIN_W, 0 };
  _swix (Wimp_SetExtent, _INR (0, 1), win, ext);
  if (was_all && (st[8] & (1 << 16)))	/* open, and showed it all */
    {
      st[2] = st[4] - WIN_H;
      _swix (Wimp_OpenWindow, _IN (1), st);
    }
  _swix (Wimp_ForceRedraw, _INR (0, 4), win, 0, -WIN_H, WIN_W, 0);
}

int
main (void)
{
  static int msgs[] = { 0x400C1, 0 };	/* Message_ModeChange */
  int task = 0;
  if (_swix (Wimp_Initialise, _INR (0, 3) | _OUT (1), 380, 0x4B534154, "RISC3D Stats", msgs, &task))
    return 1;
  my_task = task;
  fonts_find ();
  sample ();
  counters_sample ();
  /* (0.07) *Set RISC3DStats$Counters Shaders (or Textures, Pixels,
     Geometry) to start counting that set at once */
  const char *want = getenv ("RISC3DStats$Counters");
  if (want && have_counters > 0)
    for (int k = 0; k < NSETS; k++)
      if (!strcasecmp (want, csets[k].name))
	counters_choose (k);
  WIN_H = content_height ();
  win = create_window ();
  if (win < 0)
    return 1;
  snprintf (title, sizeof title, "RISC3D Stats%s%s", driver_name[0] ? " - " : "", driver_name);
  sprite_render ();
  open_centred ();
  int t = 0;
  _swix (OS_ReadMonotonicTime, _OUT (0), &t);
  static int b[64];
  for (;;)
    {
      int ev = 0;
      _swix (Wimp_PollIdle, _INR (0, 2) | _OUT (0), 0, b, t + 50, &ev);
      switch (ev)
	{
	case 0:				/* null: sample */
	  {
	    int now = 0;
	    _swix (OS_ReadMonotonicTime, _OUT (0), &now);
	    if (now - t < 50)
	      break;
	    t = now;
	    char old[64];
	    snprintf (old, sizeof old, "%s", title);
	    sample ();
	    counters_sample ();
	    snprintf (title, sizeof title, "RISC3D Stats%s%s", driver_name[0] ? " - " : "", driver_name);
	    if (strcmp (old, title))
	      {
		_swix (Wimp_ForceRedraw, _INR (0, 2), win, 0x4B534154, 3);	/* the title bar */
	      }
	    fit_height ();
	    if (force_redraw)		/* (0.12) */
	      {
		force_redraw = 0;
		_swix (Wimp_ForceRedraw, _INR (0, 4), win, 0, -WIN_H, WIN_W, 0);
	      }
	    else
	      refresh ();
	    break;
	  }
	case 1:
	  redraw (b);
	  break;
	case 2:
	  _swix (Wimp_OpenWindow, _IN (1), b);
	  break;
	case 6:				/* a click: the counters' set buttons */
	  dlog ("click %d,%d buttons %d window %d (ours %d) counters %d", b[0], b[1], b[2], b[3], win, have_counters);
	  if (b[3] == win && have_counters > 0)
	    {
	      int st[9] = { win };
	      _swix (Wimp_GetWindowState, _IN (1), st);
	      int wx = b[0] - (st[1] - st[5]), wy = b[1] - (st[4] - st[6]);
	      dlog ("  work area %d,%d; chips x %d..%d", wx, wy, chip_x0[0], chip_x1[NSETS]);
		for (int k = 0; k <= NSETS; k++)
		  if (wy >= chip_y0[k] && wy <= chip_y1[k] && wx >= chip_x0[k] && wx <= chip_x1[k])
		    {
		      counters_choose (k - 1);
		      fit_height ();
		      refresh ();
		      break;
		    }
	    }
	  break;
	case 3:				/* close: quit */
	  fonts_lose ();
	  _swix (Wimp_CloseDown, _INR (0, 1), task, 0x4B534154);
	  return 0;
	case 17:
	case 18:
	  if (b[4] == 0x400C1)		/* the mode changed: a new sprite */
	    refresh ();
	  if (b[4] == 0)			/* Message_Quit */
	    {
	      fonts_lose ();
	      _swix (Wimp_CloseDown, _INR (0, 1), task, 0x4B534154);
	      return 0;
	    }
	  break;
	}
    }
}
