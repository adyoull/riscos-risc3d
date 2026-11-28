/* hudrun: lib/r3d_hud.c on RISC OS without a game. Calls r3d_hud_frame
   60 times a second for some seconds (default 5), as a game would, says
   what it saw, and saves the panel as a sprite to look at.

     *hudrun [seconds] [sprite file]
   Hold Ctrl+Shift+H while it runs to see the key toggle (the counts say).

   Copyright (c) 2026 Andrew Youll. MIT licence (see LICENSE). */
#include "r3d_hud.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <kernel.h>
#include <swis.h>

static unsigned
cs (void)
{
  unsigned t = 0;
  _swix (OS_ReadMonotonicTime, _OUT (0), &t);
  return t;
}

static void
put32 (FILE *f, uint32_t v)
{
  fputc ((int) (v & 255), f), fputc ((int) (v >> 8 & 255), f), fputc ((int) (v >> 16 & 255), f), fputc ((int) (v >> 24), f);
}

int
main (int argc, char **argv)
{
  int secs = argc > 1 ? atoi (argv[1]) : 5;
  const char *file = argc > 2 ? argv[2] : "<Wimp$ScrapDir>.HUDPanel";
  const char *v = getenv ("RISC3D$HUD");
  printf ("hudrun: RISC3D$HUD is %s; %d s at 60 frames a second\n", v ? v : "unset", secs);
  int shown = 0, hidden = 0, toggles = 0, last = -1;
  unsigned t0 = cs (), next = t0;
  for (int i = 0; cs () - t0 < (unsigned) secs * 100; i++)
    {
      int s = r3d_hud_frame ();
      if (last >= 0 && s != last)
	toggles++;
      last = s;
      s ? shown++ : hidden++;
      /* about 60 a second: 5/3 cs each */
      next = t0 + (unsigned) ((i + 1) * 5 / 3);
      while ((int) (cs () - next) < 0)
	;
    }
  const struct r3d_hud_image *im = r3d_hud_image ();
  printf ("frames shown with the panel %d, without %d, changes %d; panel %dx%d, redrawn %u times\n",
	  shown, hidden, toggles, im->width, im->height, im->serial);
  if (!im->rgba)
    {
      printf ("no panel was drawn (RISC3D$HUD unset and the key not pressed?)\n");
      return 0;
    }
  /* a 32-bit sprite (type 6, 90 dpi): the panel over grey */
  FILE *f = fopen (file, "wb");
  if (!f)
    {
      printf ("can't write %s\n", file);
      return 1;
    }
  uint32_t words = (uint32_t) im->width, body = 44 + words * 4 * (uint32_t) im->height;
  put32 (f, 1), put32 (f, 16), put32 (f, 16 + body);
  put32 (f, body);
  char name[12] = "hudpanel";
  fwrite (name, 1, 12, f);
  put32 (f, words - 1), put32 (f, (uint32_t) im->height - 1), put32 (f, 0), put32 (f, 31);
  put32 (f, 44), put32 (f, 44), put32 (f, 6u << 27 | 90u << 14 | 90u << 1 | 1u);
  for (int y = 0; y < im->height; y++)
    for (int x = 0; x < im->width; x++)
      {
	const uint8_t *p = im->rgba + y * im->stride + x * 4;
	int ia = 255 - p[3];
	uint32_t r = p[0] + 90u * ia / 255, g = p[1] + 120u * ia / 255, b = p[2] + 150u * ia / 255;
	put32 (f, b << 16 | g << 8 | r);
      }
  fclose (f);
  _swix (OS_File, _INR (0, 2), 18, file, 0xFF9);
  printf ("saved the panel as %s\n", file);
  return 0;
}
