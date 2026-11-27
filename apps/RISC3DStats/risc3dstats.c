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
#include <stdint.h>
#include <stdarg.h>
#include <kernel.h>
#include <swis.h>
#include "r3d_stats.h"

#define VERSION "0.06 (27 Nov 2026)"
#define RISC3D_Info 0x5AF80

/* --- the samples ------------------------------------------------------ */

#define HIST 150			/* 75 s at 2 a second */
#define MAXCLIENTS 16
#define BUFSIZE (sizeof (struct r3d_stats) + MAXCLIENTS * sizeof (struct r3d_client))

static union { struct r3d_stats s; uint64_t align[BUFSIZE / 8 + 1]; } cur_u, prev_u;
#define cur (cur_u.s)
#define prev (prev_u.s)
static int have_prev;
static char driver_name[32];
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

static void
sample (void)
{
  int size = 0;
  const char *name = 0;
  static int demo_on = -1;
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
static const struct cset csets[] = {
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
#define NSETS ((int) (sizeof csets / sizeof csets[0]))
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
  _kernel_oserror *e = nev ? _swix (RISC3D_Counters, _INR (0, 3), 0, 1, ev_num, nev) : 0;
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
      snprintf (counters_problem, sizeof counters_problem, "Another program has chosen the counters: choose a set to take them back.");
      cset = -1;
      nev = 0;
      return;
    }
  if (cprev_ok && ccur.now_ns > cprev.now_ns)
    {
      double dt = (double) (ccur.now_ns - cprev.now_ns) / 1e9;
      cycles_rate = 0;
      for (int i = 0; i < nev; i++)
	{
	  ev_rate[i] = ccur.values[i] >= cprev.values[i] ? (double) (ccur.values[i] - cprev.values[i]) / dt : 0;
	  if (!strcmp (ev_name[i], "cycle-count"))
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
    { "TMU-total-text-quads-access", "Texture reads (quads)", 0 },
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

/* 0.02: a dark dashboard. Cards with rounded corners, the figures that
   matter as large numbers in tiles, filled graphs, and a bar for each
   program's share, in the outline fonts (Homerton). */

#define WIN_W 1240
static int WIN_H = 1220;

static int nev_shown (void) { return nev; }

static int
counters_height (void)
{
  return 160 + (nev_shown () ? nev_shown () * 46 : 40);
}

static int
content_height (void)
{
  int rows = nshown < 2 ? 2 : nshown;
  return 24 + 96 + 20 + 120 + 20 + 380 + 20 + 250 + 20 + counters_height () + 20 + 120 + rows * 50 + 24 + 24;
}
#define PAD 24

static unsigned
rgb (unsigned r, unsigned g, unsigned b)
{
  return b << 24 | g << 16 | r << 8;
}

static unsigned
mix (unsigned a, unsigned b, int pct)	/* pct of a, the rest b */
{
  unsigned r = 0;
  for (int sh = 8; sh <= 24; sh += 8)
    {
      unsigned ca = (a >> sh) & 255, cb = (b >> sh) & 255;
      r |= ((ca * pct + cb * (100 - pct)) / 100) << sh;
    }
  return r;
}

#define C_BG      rgb (24, 27, 32)
#define C_CARD    rgb (36, 41, 49)
#define C_EDGE    rgb (52, 58, 68)
#define C_GRID    rgb (50, 56, 66)
#define C_TEXT    rgb (230, 233, 238)
#define C_DIM     rgb (150, 159, 172)
#define C_MEM     rgb (242, 102, 92)
#define C_WARN    rgb (255, 120, 110)

static unsigned
engine_rgb (int k)
{
  static const unsigned char c[R3D_STATS_ENGINES][3] = {
    { 76, 141, 246 }, { 61, 214, 140 }, { 245, 165, 36 }, { 182, 124, 242 },
    { 138, 147, 160 }, { 0, 190, 200 }, { 220, 200, 60 }, { 200, 90, 160 }
  };
  return rgb (c[k][0], c[k][1], c[k][2]);
}

static int ox, oy;			/* screen position of the work area's origin */
static int chip_x0[8], chip_x1[8], chip_y0, chip_y1;	/* the counters' set buttons, work area */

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
rrect (int x0, int y0, int x1, int y1, int r, unsigned colour)
{
  rect (x0 + r, y0, x1 - r, y1, colour);
  rect (x0, y0 + r, x1, y1 - r, colour);
  int cx[4] = { x0 + r, x1 - r, x0 + r, x1 - r }, cy[4] = { y0 + r, y0 + r, y1 - r, y1 - r };
  for (int i = 0; i < 4; i++)
    {
      plot (4, cx[i], cy[i]);
      plot (152 + 5, cx[i] + r, cy[i]);	/* circle fill */
    }
}

static void
card (int x0, int y0, int x1, int y1)
{
  rrect (x0 - 2, y0 - 2, x1 + 2, y1 + 2, 18, C_EDGE);
  rrect (x0, y0, x1, y1, 16, C_CARD);
}

/* --- fonts --- */

static int f_small, f_text, f_bold, f_big;

static void
fonts_find (void)
{
  _swix (Font_FindFont, _INR (1, 5) | _OUT (0), "Homerton.Medium", 8 * 16, 8 * 16, 0, 0, &f_small);
  _swix (Font_FindFont, _INR (1, 5) | _OUT (0), "Homerton.Medium", 11 * 16, 11 * 16, 0, 0, &f_text);
  _swix (Font_FindFont, _INR (1, 5) | _OUT (0), "Homerton.Bold", 11 * 16, 11 * 16, 0, 0, &f_bold);
  _swix (Font_FindFont, _INR (1, 5) | _OUT (0), "Homerton.Bold", 22 * 16, 22 * 16, 0, 0, &f_big);
}

static void
fonts_lose (void)
{
  int *f[4] = { &f_small, &f_text, &f_bold, &f_big };
  for (int i = 0; i < 4; i++)
    if (*f[i] > 0)
      _swix (Font_LoseFont, _IN (0), *f[i]), *f[i] = 0;
}

static int
width (int font, const char *s)
{
  int mp = 0, os = 0;
  if (font <= 0)
    return 0;
  _swix (Font_ScanString, _INR (0, 4) | _OUT (3), font, s, 1 << 8, 0x7FFFFFFF, 0x7FFFFFFF, &mp);
  _swix (Font_ConverttoOS, _INR (1, 2) | _OUT (1), mp, 0, &os);
  return os;
}

static void
say (int font, int x, int y, unsigned fg, unsigned bg, const char *s)
{
  if (font <= 0)
    {
      _swix (Wimp_TextOp, _INR (0, 2), 0, fg, bg);
      _swix (Wimp_TextOp, _INR (0, 5), 2u | 1u << 30, s, -1, -1, ox + x, oy + y);
      return;
    }
  _swix (ColourTrans_SetFontColours, _INR (0, 3), font, bg, fg, 14);
  _swix (Font_Paint, _INR (0, 4), font, s, 1 << 4 | 1 << 8, ox + x, oy + y);
}

static void
say_right (int font, int x, int y, unsigned fg, unsigned bg, const char *s)
{
  say (font, x - width (font, s), y, fg, bg, s);
}

/* --- graphs --- */

/* h[0..nhist) as a filled area with its line on top, between x0..x1 and
   y0 (bottom) .. y1 (top), ymax at the top */
static void
area (const float *h, float ymax, int x0, int y0, int x1, int y1, unsigned colour, int fill)
{
  if (nhist < 2 || ymax <= 0)
    return;
  int px = 0, py = 0;
  for (int i = 0; i < nhist; i++)
    {
      int x = x1 - (nhist - 1 - i) * (x1 - x0) / (HIST - 1);
      float v = h[i] > ymax ? ymax : h[i] < 0 ? 0 : h[i];
      int y = y0 + (int) (v / ymax * (y1 - y0));
      if (i && fill)
	{
	  int lo = py < y ? py : y;
	  rect (px, y0, x + 2, lo, mix (colour, C_CARD, 30));
	  gcol (mix (colour, C_CARD, 30));
	  plot (4, px, py);
	  plot (4, x + 2, y);
	  plot (85, py > y ? px : x + 2, lo);	/* the sloping top */
	}
      px = x, py = y;
    }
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
grid (int x0, int y0, int x1, int y1, int lines, const char *(*label) (int))
{
  gcol (C_GRID);
  for (int k = 0; k <= lines; k++)
    {
      int y = y0 + (y1 - y0) * k / lines;
      plot (4, x0, y);
      plot (5, x1, y);
      if (label)
	say_right (f_small, x0 - 12, y - 8, C_DIM, C_CARD, label (k));
    }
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

/* a figure tile: a large value, its unit and a label under it */
static void
tile (int x0, int y0, int x1, int y1, const char *value, const char *unit, const char *label, unsigned accent)
{
  card (x0, y0, x1, y1);
  rrect (x0 + 18, y1 - 14, x0 + 70, y1 - 8, 3, accent);
  say (f_big, x0 + 18, y0 + 58, C_TEXT, C_CARD, value);
  if (unit[0])
    say (f_text, x0 + 22 + width (f_big, value), y0 + 58, C_DIM, C_CARD, unit);
  say (f_small, x0 + 18, y0 + 20, C_DIM, C_CARD, label);
}

static void
redraw_contents (void)
{
  char b[200], u[16];
  rect (0, -WIN_H, WIN_W, 0, C_BG);

  /* the heading */
  int y = -24;
  card (PAD, y - 96, WIN_W - PAD, y);
  if (problem[0])
    {
      say (f_bold, PAD + 24, y - 44, C_TEXT, C_CARD, "No GPU figures");
      say (f_text, PAD + 24, y - 80, C_WARN, C_CARD, problem);
      return;
    }
  say (f_bold, PAD + 24, y - 44, C_TEXT, C_CARD, driver_name[0] ? driver_name : "The 3D driver");
  size_t n = 0;
  b[0] = 0;
  if (cur.flags & R3D_STATS_CLOCK)
    n += snprintf (b + n, sizeof b - n, "GPU up to %u MHz", cur.clock_max_mhz);
  if (cur.flags & R3D_STATS_ARM_CLOCK)
    n += snprintf (b + n, sizeof b - n, "%sARM %u MHz", n ? "   \xB7   " : "", cur.arm_mhz);
  if (cur.flags & R3D_STATS_RESETS)
    n += snprintf (b + n, sizeof b - n, "%s%u resets, %u timeouts", n ? "   \xB7   " : "", cur.resets, cur.timeouts);
  say (f_small, PAD + 24, y - 78, C_DIM, C_CARD, b);

  /* the tiles */
  y -= 96 + 20;
  int tw = (WIN_W - 2 * PAD - 4 * 16) / 5, th = 120;
  float busiest = 0;
  for (int k = 0; k < nengines; k++)
    if (nhist && busy[k][nhist - 1] > busiest)
      busiest = busy[k][nhist - 1];
  int x = PAD;
  snprintf (b, sizeof b, "%.0f", busiest);
  tile (x, y - th, x + tw, y, b, "%", "GPU busy", engine_rgb (1));
  x += tw + 16;
  if (cur.flags & R3D_STATS_MEMORY)
    {
      snprintf (b, sizeof b, "%.0f", cur.mem_used / 1048576.0);
      snprintf (u, sizeof u, "MB");
      tile (x, y - th, x + tw, y, b, u, "GPU memory", C_MEM);
    }
  else
    tile (x, y - th, x + tw, y, "-", "", "GPU memory", C_MEM);
  x += tw + 16;
  if (cur.flags & R3D_STATS_CLOCK)
    snprintf (b, sizeof b, "%u", cur.clock_mhz);
  else
    snprintf (b, sizeof b, "-");
  tile (x, y - th, x + tw, y, b, "MHz", "GPU clock", rgb (76, 141, 246));
  x += tw + 16;
  if (cur.flags & R3D_STATS_TEMPERATURE)
    snprintf (b, sizeof b, "%.0f", cur.temp_mc / 1000.0);
  else
    snprintf (b, sizeof b, "-");
  tile (x, y - th, x + tw, y, b, "\xB0" "C", "Temperature",
	(cur.flags & R3D_STATS_TEMPERATURE) && cur.temp_mc >= 75000 ? C_WARN : rgb (245, 165, 36));
  x += tw + 16;
  snprintf (b, sizeof b, "%.0f", presents_s);
  tile (x, y - th, x + tw, y, (cur.flags & R3D_STATS_PRESENTS) ? b : "-", "", "Frames a second", rgb (182, 124, 242));

  /* the engines */
  y -= th + 20;
  int ch = 380;
  card (PAD, y - ch, WIN_W - PAD, y);
  say (f_bold, PAD + 24, y - 44, C_TEXT, C_CARD, "How busy the GPU is");
  say_right (f_small, WIN_W - PAD - 24, y - 42, C_DIM, C_CARD, "the last 75 seconds");
  int gx0 = PAD + 90, gx1 = WIN_W - PAD - 24, gy1 = y - 66, gy0 = y - ch + 76;
  grid (gx0, gy0, gx1, gy1, 4, pct_label);
  if (nengines > 1)
    area (busy[1], 100, gx0, gy0, gx1, gy1, engine_rgb (1), 1);	/* render, filled */
  for (int k = nengines - 1; k >= 0; k--)
    area (busy[k], 100, gx0, gy0, gx1, gy1, engine_rgb (k), 0);
  int lx = gx0, ly = y - ch + 26;
  for (int k = 0; k < nengines; k++)
    {
      float v = nhist ? busy[k][nhist - 1] : 0;
      snprintf (b, sizeof b, "%s  %.0f%%", engine_name[k], v);
      int w = width (f_small, b);
      rrect (lx, ly + 2, lx + 22, ly + 18, 4, engine_rgb (k));
      say (f_small, lx + 32, ly + 2, C_TEXT, C_CARD, b);
      lx += 32 + w + 36;
    }

  /* memory */
  y -= ch + 20;
  ch = 250;
  card (PAD, y - ch, WIN_W - PAD, y);
  say (f_bold, PAD + 24, y - 44, C_TEXT, C_CARD, "GPU memory");
  gx0 = PAD + 110, gy1 = y - 66, gy0 = y - ch + 30;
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
      char a[24], c[24];
      fmt_mem (a, sizeof a, cur.mem_used);
      fmt_mem (c, sizeof c, cur.mem_limit);
      snprintf (b, sizeof b, "%s in use, of up to %s", a, c);
      say_right (f_small, WIN_W - PAD - 24, y - 42, C_DIM, C_CARD, b);
      grid (gx0, gy0, gx1, gy1, 4, mem_label);
      area (mem_mb, mem_top, gx0, gy0, gx1, gy1, C_MEM, 1);
    }
  else
    say (f_text, gx0, (gy0 + gy1) / 2, C_DIM, C_CARD, "The driver doesn't say");

  /* the GPU's performance counters */
  y -= ch + 20;
  ch = counters_height ();
  card (PAD, y - ch, WIN_W - PAD, y);
  say (f_bold, PAD + 24, y - 44, C_TEXT, C_CARD, "What the GPU is doing (performance counters)");
  {
    int cx = PAD + 24, cy = y - 104;
    for (int k = -1; k < NSETS; k++)
      {
	const char *nm = k < 0 ? "Off" : csets[k].name;
	int w = width (f_text, nm) + 40;
	int on = k == cset;
	if (have_counters == 0)
	  on = 0;
	rrect (cx, cy - 10, cx + w, cy + 34, 20, on ? engine_rgb (0) : C_GRID);
	say (f_text, cx + 20, cy + 2, on ? rgb (255, 255, 255) : C_TEXT, on ? engine_rgb (0) : C_GRID, nm);
	chip_x0[k + 1] = cx, chip_x1[k + 1] = cx + w, chip_y0 = cy - 10, chip_y1 = cy + 34;
	cx += w + 14;
      }
    if (cset >= 0)
      say (f_small, cx + 10, cy + 6, C_DIM, C_CARD, csets[cset].hint);
    int ry = cy - 62;
    if (counters_problem[0] || have_counters == 0)
      say (f_text, PAD + 24, ry, have_counters == 0 ? C_DIM : C_WARN, C_CARD, counters_problem);
    else if (cset < 0)
      say (f_text, PAD + 24, ry, C_DIM, C_CARD, "Choose a set to count it, for every program, until you choose Off or quit.");
    int c_bar = PAD + 460, c_bar1 = PAD + 800, c_val = WIN_W - PAD - 24;
    /* shares: QPU time as a share of all the QPU time counted (the
       QPUs' counters run only while they're powered for work, so GPU
       cycles aren't the base); a miss as a share of its reads; a pixel
       quad's fate as a share of the quads in */
    double qpu_total = 0;
    for (int i = 0; i < nev; i++)
      {
	int q = 0;
	event_label (ev_name[i], &q);
	if (q)
	  qpu_total += ev_rate[i];
      }
    double tmu_reads = 0, l2_all = 0, quads_in = 0;
    for (int i = 0; i < nev; i++)
      {
	if (!strcmp (ev_name[i], "TMU-total-text-quads-access"))
	  tmu_reads = ev_rate[i];
	if (!strncmp (ev_name[i], "L2T-total-cache-", 16))
	  l2_all += ev_rate[i];
	if (!strcmp (ev_name[i], "FEP-valid-quads"))
	  quads_in = ev_rate[i];
      }
    for (int i = 0; i < nev; i++, ry -= 46)
      {
	int qpu = 0;
	const char *lab = event_label (ev_name[i], &qpu);
	say (f_text, PAD + 24, ry, C_TEXT, C_CARD, lab);
	double v = ev_rate[i], pct = -1;
	const char *of = "";
	if (qpu && qpu_total > 0 && cset == 0)
	  pct = v * 100.0 / qpu_total, of = "of shader time";
	else if (!strcmp (ev_name[i], "TMU-total-text-cache-miss") && tmu_reads > 0)
	  pct = v * 100.0 / tmu_reads, of = "of texture reads";
	else if (!strncmp (ev_name[i], "L2T-total-cache-", 16) && l2_all > 0)
	  pct = v * 100.0 / l2_all, of = "of L2 reads";
	else if (!strncmp (ev_name[i], "TLB-", 4) && quads_in > 0)
	  pct = v * 100.0 / quads_in, of = "of quads in";
	char vb[64], rate[32];
	if (v >= 1e9)
	  snprintf (rate, sizeof rate, "%.2f G", v / 1e9);
	else if (v >= 1e6)
	  snprintf (rate, sizeof rate, "%.1f M", v / 1e6);
	else if (v >= 1e3)
	  snprintf (rate, sizeof rate, "%.1f K", v / 1e3);
	else
	  snprintf (rate, sizeof rate, "%.0f", v);
	if (pct >= 0)
	  {
	    if (pct > 100)
	      pct = 100;
	    rrect (c_bar, ry - 2, c_bar1, ry + 22, 10, C_GRID);
	    int bx = c_bar + (int) ((c_bar1 - c_bar) * pct / 100);
	    if (bx > c_bar + 20)
	      rrect (c_bar, ry - 2, bx, ry + 22, 10, !strcmp (lab, "Idle") ? C_DIM : engine_rgb (1));
	    snprintf (vb, sizeof vb, "%.0f%% %s", pct, of);
	  }
	else
	  snprintf (vb, sizeof vb, "%s a second", rate);
	say_right (f_text, c_val, ry, C_TEXT, C_CARD, vb);
      }
  }

  /* programs */
  y -= ch + 20;
  ch = y + WIN_H - 24;			/* to the foot of the window */
  card (PAD, y - ch, WIN_W - PAD, y);
  say (f_bold, PAD + 24, y - 44, C_TEXT, C_CARD, "Programs using the GPU");
  if (cur.flags & R3D_STATS_DESKTOP2D)
    {
      snprintf (b, sizeof b, "desktop 2D: %.0f a second", d2d_s);
      say_right (f_small, WIN_W - PAD - 24, y - 42, C_DIM, C_CARD, b);
    }
  int ry = y - 92;
  int c_bar = PAD + 360, c_bar1 = PAD + 700, c_jobs = WIN_W - PAD - 220, c_mem = WIN_W - PAD - 24;
  say (f_small, PAD + 24, ry, C_DIM, C_CARD, "Program");
  say (f_small, c_bar, ry, C_DIM, C_CARD, "Share of the GPU");
  say_right (f_small, c_jobs, ry, C_DIM, C_CARD, "Jobs a second");
  say_right (f_small, c_mem, ry, C_DIM, C_CARD, "Memory");
  ry -= 52;
  if (!(cur.flags & R3D_STATS_CLIENTS))
    say (f_text, PAD + 24, ry, C_DIM, C_CARD, "The driver doesn't list them");
  else if (!nshown)
    say (f_text, PAD + 24, ry, C_DIM, C_CARD, "None just now");
  for (int i = 0; i < nshown && ry > -WIN_H + 50; i++, ry -= 50)
    {
      const char *nm = shown[i].name[0] ? shown[i].name : shown[i].task ? "(a task)" : "(not a Wimp task)";
      say (f_text, PAD + 24, ry, C_TEXT, C_CARD, nm);
      float p = shown[i].pct > 100 ? 100 : shown[i].pct;
      rrect (c_bar, ry - 2, c_bar1, ry + 22, 10, C_GRID);
      int bx = c_bar + (int) ((c_bar1 - c_bar) * p / 100);
      if (bx > c_bar + 20)
	rrect (c_bar, ry - 2, bx, ry + 22, 10, engine_rgb (1));
      snprintf (b, sizeof b, "%.0f%%", shown[i].pct);
      say (f_small, c_bar1 + 14, ry + 2, C_TEXT, C_CARD, b);
      snprintf (b, sizeof b, "%.0f", shown[i].jobs_s);
      say_right (f_text, c_jobs, ry, C_TEXT, C_CARD, b);
      fmt_mem (b, sizeof b, shown[i].mem);
      say_right (f_text, c_mem, ry, C_TEXT, C_CARD, b);
    }
}

/* --- the Wimp --------------------------------------------------------- */

static int win = -1;
static char title[64] = "RISC3D Stats";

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
  col[0] = 7, col[1] = 2, col[2] = 7, col[3] = 7, col[4] = 3, col[5] = 1, col[6] = 12, col[7] = 0;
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
	      dlog ("  work area %d,%d; chips y %d..%d, x %d..%d", wx, wy, chip_y0, chip_y1, chip_x0[0], chip_x1[NSETS]);
	      if (wy >= chip_y0 && wy <= chip_y1)
		for (int k = 0; k <= NSETS; k++)
		  if (wx >= chip_x0[k] && wx <= chip_x1[k])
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
