/* !GPUTop: what the 3D driver's GPU is doing, as it happens.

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

   0.01 (27 Nov 2026): the first.

   Copyright (c) 2026 Andrew Youll. MIT licence (see LICENSE). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <kernel.h>
#include <swis.h>
#include "r3d_stats.h"

#define VERSION "0.01 (27 Nov 2026)"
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
   statistics yet: *Set GPUTop$Demo 1 before starting it. */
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
  *name = "Demo figures (GPUTop$Demo)";
  return 0;
}

static void
sample (void)
{
  int size = 0;
  const char *name = 0;
  static int demo_on = -1;
  if (demo_on < 0)
    demo_on = getenv ("GPUTop$Demo") != 0;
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
      snprintf (problem, sizeof problem, "The driver's statistics are in a form this !GPUTop doesn't know.");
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

/* --- drawing ---------------------------------------------------------- */

#define WIN_W 1200
#define WIN_H 1180
#define GX0 160			/* graphs' left and right, work area */
#define GX1 1170

static unsigned
rgb (unsigned r, unsigned g, unsigned b)
{
  return b << 24 | g << 16 | r << 8;
}

static unsigned
engine_rgb (int k)
{
  static const unsigned char c[R3D_STATS_ENGINES][3] = {
    { 40, 110, 230 }, { 40, 170, 60 }, { 235, 140, 30 }, { 160, 60, 190 },
    { 128, 128, 128 }, { 0, 170, 170 }, { 190, 170, 0 }, { 60, 60, 60 }
  };
  return rgb (c[k][0], c[k][1], c[k][2]);
}

static int ox, oy;			/* screen position of the work area's origin */

static void
gcol (unsigned colour)
{
  _swix (ColourTrans_SetGCOL, _IN (0) | _INR (3, 4), colour, 0, 0);
}

static void
move (int x, int y)
{
  _swix (OS_Plot, _INR (0, 2), 4, ox + x, oy + y);
}

static void
draw (int x, int y)
{
  _swix (OS_Plot, _INR (0, 2), 5, ox + x, oy + y);
}

static void
rect (int x0, int y0, int x1, int y1, unsigned colour)
{
  gcol (colour);
  move (x0, y0);
  _swix (OS_Plot, _INR (0, 2), 96 + 5, ox + x1, oy + y1);
}

static void
text (int x, int y, unsigned colour, const char *s)
{
  _swix (Wimp_TextOp, _INR (0, 2), 0, colour, rgb (255, 255, 255));
  _swix (Wimp_TextOp, _INR (0, 5), 2u | 1u << 30, s, -1, -1, ox + x, oy + y);	/* (bit 30: no background; bit 31 would right-justify) */
}

static void
text_bg (int x, int y, unsigned colour, unsigned bg, const char *s)
{
  _swix (Wimp_TextOp, _INR (0, 2), 0, colour, bg);
  _swix (Wimp_TextOp, _INR (0, 5), 2, s, -1, -1, ox + x, oy + y);
}

static void
text_right (int x, int y, unsigned colour, const char *s)
{
  int w = 0;
  _swix (Wimp_TextOp, _INR (0, 2) | _OUT (0), 1, s, 0, &w);
  text (x - w, y, colour, s);
}

static const unsigned black = 0, grey = 0x70707000u, light = 0xE8E8E800u, white = 0xFFFFFF00u;

/* a graph of h[0..nhist) scaled so top is ymax, between y0 (bottom) and
   y1 (top), work area */
static void
plot_line (const float *h, float ymax, int y0, int y1, unsigned colour)
{
  if (nhist < 1 || ymax <= 0)
    return;
  gcol (colour);
  for (int pass = 0; pass < 2; pass++)	/* two pixels thick */
    for (int i = 0; i < nhist; i++)
      {
	int x = GX1 - (nhist - 1 - i) * (GX1 - GX0) / (HIST - 1);
	float v = h[i] > ymax ? ymax : h[i] < 0 ? 0 : h[i];
	int y = y0 + (int) (v / ymax * (y1 - y0)) + pass * 2;
	if (i == 0)
	  move (x, y);
	else
	  draw (x, y);
      }
}

static void
frame (int y0, int y1, const char *title, int lines, const char *(*label) (int))
{
  rect (GX0, y0, GX1, y1, white);
  gcol (light);
  for (int k = 1; k < lines; k++)
    {
      int y = y0 + (y1 - y0) * k / lines;
      move (GX0, y);
      draw (GX1, y);
    }
  gcol (grey);
  move (GX0, y0);
  draw (GX1, y0);
  draw (GX1, y1);
  draw (GX0, y1);
  draw (GX0, y0);
  for (int k = 0; k <= lines; k++)
    if (label)
      text_right (GX0 - 10, y0 + (y1 - y0) * k / lines - 12, grey, label (k));
  text (GX0, y1 + 14, black, title);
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

static void
redraw_contents (void)
{
  char b[200];
  rect (0, -WIN_H, WIN_W, 0, rgb (221, 221, 221));

  /* the heading */
  if (problem[0])
    {
      text (30, -70, rgb (180, 0, 0), problem);
      return;
    }
  snprintf (b, sizeof b, "%s", driver_name[0] ? driver_name : "The 3D driver");
  text (30, -60, black, b);
  b[0] = 0;
  size_t n = 0;
  if (cur.flags & R3D_STATS_CLOCK)
    n += snprintf (b + n, sizeof b - n, "GPU %u MHz (up to %u)   ", cur.clock_mhz, cur.clock_max_mhz);
  if (cur.flags & R3D_STATS_ARM_CLOCK)
    n += snprintf (b + n, sizeof b - n, "ARM %u MHz   ", cur.arm_mhz);
  if (cur.flags & R3D_STATS_TEMPERATURE)
    n += snprintf (b + n, sizeof b - n, "%.1f\xB0" "C", cur.temp_mc / 1000.0);
  text (30, -110, grey, b);

  /* how busy each engine is */
  int y1 = -170, y0 = -470;
  frame (y0, y1, "How busy the GPU is", 4, pct_label);
  for (int k = 0; k < nengines; k++)
    plot_line (busy[k], 100, y0, y1, engine_rgb (k));
  int lx = 40, ly = y0 - 52;
  for (int k = 0; k < nengines; k++)
    {
      float v = nhist ? busy[k][nhist - 1] : 0;
      snprintf (b, sizeof b, "%s %.0f%%", engine_name[k], v);
      int w = 0;
      _swix (Wimp_TextOp, _INR (0, 2) | _OUT (0), 1, b, 0, &w);
      if (lx > 40 && lx + 40 + w > WIN_W - 20)
	lx = 40, ly -= 40;		/* (a second row) */
      rect (lx, ly + 6, lx + 30, ly + 22, engine_rgb (k));
      text (lx + 40, ly, black, b);
      lx += 40 + w + 36;
    }

  /* memory */
  y1 = -600, y0 = -780;
  float used = nhist ? mem_mb[nhist - 1] : 0, peak = 0;
  for (int i = 0; i < nhist; i++)
    if (mem_mb[i] > peak)
      peak = mem_mb[i];
  if (cur.flags & R3D_STATS_MEMORY)
    {
      float limit = (float) (cur.mem_limit / 1048576.0);
      float want = peak * 1.25f > 16 ? peak * 1.25f : 16;
      mem_top = 16;
      while (mem_top < want)
	mem_top *= 2;
      if (limit > 0 && mem_top > limit)
	mem_top = limit;
      char a[24], c[24];
      fmt_mem (a, sizeof a, cur.mem_used);
      fmt_mem (c, sizeof c, cur.mem_limit);
      snprintf (b, sizeof b, "GPU memory: %s in use, of up to %s", a, c);
      frame (y0, y1, b, 4, mem_label);
      plot_line (mem_mb, mem_top, y0, y1, rgb (200, 60, 40));
      (void) used;
    }
  else
    {
      frame (y0, y1, "GPU memory: the driver doesn't say", 4, 0);
    }

  /* rates */
  n = 0;
  b[0] = 0;
  if (cur.flags & R3D_STATS_PRESENTS)
    n += snprintf (b + n, sizeof b - n, "Frames shown by the GPU: %.0f a second   ", presents_s);
  if (cur.flags & R3D_STATS_DESKTOP2D)
    n += snprintf (b + n, sizeof b - n, "Desktop 2D: %.0f a second   ", d2d_s);
  if (cur.flags & R3D_STATS_RESETS)
    n += snprintf (b + n, sizeof b - n, "Resets: %u", cur.resets);
  text (30, -840, black, b);

  /* programs */
  int y = -910;
  text (30, y, black, "Programs using the GPU");
  y -= 50;
  text (60, y, grey, "Program");
  text_right (620, y, grey, "GPU");
  text_right (900, y, grey, "Jobs a second");
  text_right (1160, y, grey, "Memory");
  y -= 46;
  if (!(cur.flags & R3D_STATS_CLIENTS))
    text (60, y, grey, "(the driver doesn't list them)");
  else if (!nshown)
    text (60, y, grey, "None just now");
  for (int i = 0; i < nshown && y > -WIN_H + 30; i++, y -= 44)
    {
      const char *nm = shown[i].name[0] ? shown[i].name : shown[i].task ? "(a task)" : "(not a Wimp task)";
      text (60, y, black, nm);
      snprintf (b, sizeof b, "%.0f%%", shown[i].pct);
      text_right (620, y, black, b);
      snprintf (b, sizeof b, "%.0f", shown[i].jobs_s);
      text_right (900, y, black, b);
      fmt_mem (b, sizeof b, shown[i].mem);
      text_right (1160, y, black, b);
    }
  (void) text_bg;
}

/* --- the Wimp --------------------------------------------------------- */

static int win = -1;
static char title[64] = "GPUTop";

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
  blk[15] = 0;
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

static void
redraw (int *b)
{
  int more = 0;
  b[0] = win;
  _swix (Wimp_RedrawWindow, _IN (1) | _OUT (0), b, &more);
  while (more)
    {
      ox = b[1] - b[5];
      oy = b[4] - b[6];
      redraw_contents ();
      _swix (Wimp_GetRectangle, _IN (1) | _OUT (0), b, &more);
    }
}

static void
refresh (void)
{
  int b[11];
  b[0] = win;
  b[1] = 0, b[2] = -WIN_H, b[3] = WIN_W, b[4] = 0;
  int more = 0;
  _swix (Wimp_UpdateWindow, _IN (1) | _OUT (0), b, &more);
  while (more)
    {
      ox = b[1] - b[5];
      oy = b[4] - b[6];
      redraw_contents ();
      _swix (Wimp_GetRectangle, _IN (1) | _OUT (0), b, &more);
    }
}

int
main (void)
{
  static int msgs[] = { 0 };
  int task = 0;
  if (_swix (Wimp_Initialise, _INR (0, 3) | _OUT (1), 380, 0x4B534154, "GPUTop", msgs, &task))
    return 1;
  win = create_window ();
  if (win < 0)
    return 1;
  sample ();
  snprintf (title, sizeof title, "GPUTop %s%s%s", driver_name[0] ? "- " : "", driver_name, "");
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
	    snprintf (title, sizeof title, "GPUTop %s%s", driver_name[0] ? "- " : "", driver_name);
	    if (strcmp (old, title))
	      {
		_swix (Wimp_ForceRedraw, _INR (0, 2), win, 0x4B534154, 3);	/* the title bar */
	      }
	    refresh ();
	    break;
	  }
	case 1:
	  redraw (b);
	  break;
	case 2:
	  _swix (Wimp_OpenWindow, _IN (1), b);
	  break;
	case 3:				/* close: quit */
	  _swix (Wimp_CloseDown, _INR (0, 1), task, 0x4B534154);
	  return 0;
	case 17:
	case 18:
	  if (b[4] == 0)			/* Message_Quit */
	    {
	      _swix (Wimp_CloseDown, _INR (0, 1), task, 0x4B534154);
	      return 0;
	    }
	  break;
	}
    }
}
