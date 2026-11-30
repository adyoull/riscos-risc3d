/* hudtest.c: lib/r3d_hud.c on the build machine, with a fake clock, key,
   variable and statistics. Writes the panel as out/hud-*.ppm to look at.
   Copyright (c) 2026 Andrew Youll. MIT licence (see LICENSE). */
#include "r3d_hud.h"
#include "r3d_stats.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf ("FAIL %s:%d: ", __FILE__, __LINE__); printf (__VA_ARGS__); printf ("\n"); } } while (0)

static uint64_t t_ns;
static int key;
static const char *var;
static int stats_on;
static int no_figures;		/* (0.13-5) a driver without statistics */
static uint64_t eng_busy[2], mine_busy;

static uint64_t f_now (void) { return t_ns; }
static int f_key (void) { return key; }
static const char *f_var (void) { return var; }
static uint32_t f_task (void) { return 0x1234; }

static int
f_stats (struct r3d_stats *s, int size, const char **drv)
{
  if (no_figures)
    {
      *drv = "Linux3D (Linux's graphics driver)";
      return -2;
    }
  if (!stats_on)
    return -1;
  if (size < (int) (sizeof *s + 2 * sizeof (struct r3d_client)))
    return -1;
  s->version = 1;
  s->flags = R3D_STATS_MEMORY | R3D_STATS_CLOCK | R3D_STATS_TEMPERATURE | R3D_STATS_CLIENTS;
  s->nengines = 2;
  s->now_ns = t_ns;
  s->mem_used = 212ull << 20;
  s->mem_limit = 1024ull << 20;
  s->clock_mhz = 500;
  s->temp_mc = 61400;
  strcpy (s->engine[0].name, "bin");
  strcpy (s->engine[1].name, "render");
  s->engine[0].busy_ns = eng_busy[0];
  s->engine[1].busy_ns = eng_busy[1];
  s->nclients = 2;
  s->client[0].task = 0x9999;
  s->client[0].busy_ns = eng_busy[1] - mine_busy;
  s->client[1].task = 0x1234;
  s->client[1].busy_ns = mine_busy;
  *drv = "V3DRender";
  return 0;
}

/* frames for secs seconds at ms each; every spike_every-th frame takes spike ms */
static int
run (double secs, double ms, int spike_every, double spike)
{
  int shown = 0;
  for (int i = 0; i < (int) (secs * 1000 / ms); i++)
    {
      double d = spike_every && i % spike_every == spike_every - 1 ? spike : ms;
      t_ns += (uint64_t) (d * 1e6);
      eng_busy[0] += (uint64_t) (d * 1e6 * 0.10);
      eng_busy[1] += (uint64_t) (d * 1e6 * 0.43);
      mine_busy += (uint64_t) (d * 1e6 * 0.41);
      shown = r3d_hud_frame ();
    }
  return shown;
}

static void
ppm (const char *name)
{
  const struct r3d_hud_image *im = r3d_hud_image ();
  FILE *f = fopen (name, "wb");
  fprintf (f, "P6 %d %d 255\n", im->width, im->height);
  for (int y = 0; y < im->height; y++)
    for (int x = 0; x < im->width; x++)
      {
	/* over a mid-grey "game" */
	const uint8_t *p = im->rgba + y * im->stride + x * 4;
	int ia = 255 - p[3];
	unsigned char c[3] = { (unsigned char) (p[0] + 90 * ia / 255), (unsigned char) (p[1] + 120 * ia / 255),
			       (unsigned char) (p[2] + 150 * ia / 255) };
	fwrite (c, 1, 3, f);
      }
  fclose (f);
}

int
main (void)
{
  struct r3d_hud_source s = { f_now, f_key, f_var, f_task, f_stats };

  /* unset: hidden until Ctrl+Shift+H */
  var = 0; stats_on = 1; t_ns = 1000000000ull;
  r3d_hud_source (&s);
  CHECK (run (1, 16.7, 0, 0) == 0, "hidden with RISC3D$HUD unset");
  key = 1;
  CHECK (r3d_hud_frame () == 1, "the key shows it");
  CHECK (r3d_hud_frame () == 1, "held: stays shown");
  key = 0;
  CHECK (r3d_hud_frame () == 1, "released: stays shown");
  key = 1; CHECK (r3d_hud_frame () == 0, "pressed again: hidden"); key = 0;
  CHECK (r3d_hud_frame () == 0, "stays hidden");

  /* off: never, and the key does nothing */
  var = "OFF";
  r3d_hud_source (&s);
  key = 1; CHECK (r3d_hud_frame () == 0, "off: the key does nothing"); key = 0;

  /* on, 60 fps with a 45 ms frame every 2 s, on a GPU */
  var = "on";
  r3d_hud_source (&s);
  CHECK (run (30, 1000.0 / 60, 120, 45) == 1, "on: shown");
  const struct r3d_hud_image *im = r3d_hud_image ();
  CHECK (im->rgba && im->width == 16 + 32 * 9 && im->height > 100, "panel %dx%d", im->width, im->height);
  CHECK (im->corner == R3D_HUD_TOP_LEFT, "on is top left");
  unsigned ser = im->serial;
  while (r3d_hud_image ()->serial == ser)	/* to just after a redraw */
    run (1000.0 / 60 / 1000, 1000.0 / 60, 0, 0);
  ser = r3d_hud_image ()->serial;
  run (0.4, 1000.0 / 60, 0, 0);
  CHECK (r3d_hud_image ()->serial == ser, "not redrawn within the half-second");
  run (0.2, 1000.0 / 60, 0, 0);
  CHECK (r3d_hud_image ()->serial != ser, "redrawn after it");
  ppm ("out/hud-gpu.ppm");

  /* the corners */
  var = "Bottom-Right";
  r3d_hud_source (&s);
  run (1, 20, 0, 0);
  int x, y;
  r3d_hud_place (1920, 1080, &x, &y);
  im = r3d_hud_image ();
  CHECK (x == 1920 - im->width - 8 && y == 1080 - im->height - 8, "bottom right: %d,%d", x, y);
  var = "top-right"; r3d_hud_source (&s); run (1, 20, 0, 0);
  r3d_hud_place (640, 480, &x, &y);
  CHECK (x == 640 - r3d_hud_image ()->width - 8 && y == 8, "top right: %d,%d", x, y);

  /* in software: no statistics */
  var = "on"; stats_on = 0;
  r3d_hud_source (&s);
  run (10, 33.3, 0, 0);
  im = r3d_hud_image ();
  CHECK (im->height < 120, "software: a shorter panel (%d)", im->height);
  ppm ("out/hud-software.ppm");

  /* drawing into frames in memory: a black frame gets the panel's own
     (premultiplied) colours; formats and y_up */
  stats_on = 1; r3d_hud_source (&s); run (2, 16.7, 0, 0);
  im = r3d_hud_image ();
  static uint8_t f32[480][640][4];
  static uint16_t f16[480][640];
  memset (f32, 0, sizeof f32);
  r3d_hud_draw (f32, 640, 480, 640 * 4, R3D_HUD_RGBX, 0);
  const uint8_t *p = im->rgba + 20 * im->stride + 20 * 4;
  CHECK (f32[8 + 20][8 + 20][0] == p[0] && f32[8 + 20][8 + 20][2] == p[2], "RGBX: the panel's colour");
  CHECK (f32[8 + 20][8 + im->width + 5][0] == 0, "nothing right of the panel");
  memset (f32, 0, sizeof f32);
  r3d_hud_draw (f32, 640, 480, 640 * 4, R3D_HUD_BGRX, 1);
  CHECK (f32[479 - 28][28][2] == p[0] && f32[479 - 28][28][0] == p[2], "BGRX, y up");
  memset (f16, 0xFF, sizeof f16);
  r3d_hud_draw (f16, 640, 480, 640 * 2, R3D_HUD_BGR565, 0);
  CHECK (f16[28][28] != 0xFFFF, "565 drawn");
  CHECK (f16[4][4] == 0xFFFF, "565: margin untouched");
  /* a frame smaller than the panel: clipped, no crash */
  static uint8_t tiny[50][60][4];
  r3d_hud_draw (tiny, 60, 50, 60 * 4, R3D_HUD_RGBX, 0);
  CHECK (1, "tiny frame");

  /* a centisecond clock: averages, so 60 fps stays green */
  var = "on"; stats_on = 1; r3d_hud_source (&s);
  for (int i = 0; i < 300; i++)
    {
      t_ns += (i % 3 == 2) ? 20000000u : 10000000u;	/* 10, 10, 20 ms ... */
      t_ns = t_ns / 10000000u * 10000000u;
      r3d_hud_frame ();
    }
  ppm ("out/hud-coarse.ppm");
  CHECK (1, "coarse clock");
  /* r3d_hud_software: a driver, but this program draws in software */
  var = "on"; stats_on = 1; r3d_hud_source (&s);
  run (2, 16.7, 0, 0);
  int gpu_h = r3d_hud_image ()->height;
  unsigned before = r3d_hud_image ()->serial;
  r3d_hud_software (1);
  CHECK (r3d_hud_image ()->serial != before, "redrawn at once");
  CHECK (r3d_hud_image ()->height < gpu_h, "software: no GPU lines (%d < %d)", r3d_hud_image ()->height, gpu_h);
  run (2, 16.7, 0, 0);
  CHECK (r3d_hud_image ()->height < gpu_h, "stays software");
  ppm ("out/hud-software-with-driver.ppm");
  r3d_hud_software (1);
  before = r3d_hud_image ()->serial;
  r3d_hud_software (1);
  CHECK (r3d_hud_image ()->serial == before, "the same again: no redraw");
  r3d_hud_software (0);
  run (1.2, 16.7, 0, 0);
  CHECK (r3d_hud_image ()->height == gpu_h, "back to the GPU's lines");

  /* (0.13-5) a driver that gives no figures (Linux3D 0.06, V3DRender
     before 0.44): its name, not "Drawn in software" */
  r3d_hud_software (0);
  var = "on"; stats_on = 0; no_figures = 1; r3d_hud_source (&s);
  run (2, 16.7, 0, 0);
  int nf_h = r3d_hud_image ()->height;
  ppm ("out/hud-no-figures.ppm");
  stats_on = 0; no_figures = 0; r3d_hud_source (&s);
  run (2, 16.7, 0, 0);
  int sw_h = r3d_hud_image ()->height;
  CHECK (nf_h == sw_h + 18, "no figures: one line more than software (%d, %d)", nf_h, sw_h);
  /* and r3d_hud_software still wins */
  no_figures = 1; r3d_hud_source (&s); r3d_hud_software (1);
  run (2, 16.7, 0, 0);
  CHECK (r3d_hud_image ()->height == sw_h, "software beats no figures (%d)", r3d_hud_image ()->height);
  no_figures = 0;

  printf ("hudtest: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}
