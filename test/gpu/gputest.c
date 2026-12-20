/* gputest: RISC3D 0.16's and 0.17's GPU calls on the machine it runs on.
   Opens a RISC3D context and tries each call in its harmless form: a
   present with no rectangles (a check of the screen), a reserve of 0
   bytes (withdraws nothing), an import of nothing (expected to be
   refused); (0.17) the screen-only probe with every source field 0,
   GPUCaps (whole, short and for "the driver a new context gets"), a wait
   on fence 0, a release of a handle that isn't one. With a driver that
   answers them the checks give 0; with one that doesn't (or an older
   RISC3D) the call gives -ENOTTY (-25). A bad context gives -EBADF (-9).
   "gputest draw" also imports a 64x64 buffer the CPU writes, presents it
   at the screen's top left with CPU_WROTE | FENCE three times (changing
   it between), waits on each fence and releases it, then asks the Wimp
   to redraw the screen so the square doesn't stay.
   Copyright (c) 2026 Andrew Youll. MIT licence (see LICENSE). */
#include <stdio.h>
#include <string.h>
#include "r3d_gpu.h"

#define SWI(num, r0, r1, r2, out)					\
  do {									\
    register unsigned a0 __asm__ ("r0") = (r0);				\
    register unsigned a1 __asm__ ("r1") = (r1);				\
    register unsigned a2 __asm__ ("r2") = (r2);				\
    register unsigned a3 __asm__ ("r3") = 0;				\
    register unsigned a4 __asm__ ("r4") = 0;				\
    register unsigned a5 __asm__ ("r5") = 0;				\
    register unsigned a6 __asm__ ("r6") = 0;				\
    unsigned v_;							\
    __asm__ volatile ("swi %[n]\n\tmovvc %[v], #0\n\tmovvs %[v], #1"	\
		      : "+r" (a0), "+r" (a1), "+r" (a2), "+r" (a3), "+r" (a4), "+r" (a5), "+r" (a6), [v] "=r" (v_) \
		      : [n] "i" ((num) | 0x20000) : "r12", "lr", "cc", "memory"); \
    out[0] = a0, out[1] = a1, out[2] = a2, out[3] = a3, out[4] = a4, out[5] = a5, out[6] = a6, out[7] = v_; \
  } while (0)

static uint32_t pix[64 * 64] __attribute__ ((aligned (4096)));

static void
show_caps (const char *what, int e, const struct r3d_gpu_caps *c, uint32_t filled)
{
  printf ("%s: %d, %u bytes", what, e, filled);
  if (e == 0 && filled >= 36)
    printf (": layouts &%X formats &%X present_flags &%X align %ux%u src_rows %u pitch_align %u page %u features &%X",
	    c->layouts, c->formats, c->present_flags, c->align_x, c->align_y,
	    c->src_rows, c->src_pitch_align, c->page, c->features);
  if (e == 0 && filled >= 40)
    printf (" max_rects %u", c->max_rects);
  printf ("%s\n", e == -R3D_ENOTTY ? " (-ENOTTY: not offered)" : "");
}

int
main (int argc, char **argv)
{
  unsigned o[8];
  int bad = 0, draw = argc > 1 && !strcmp (argv[1], "draw");
  _Static_assert (sizeof (struct r3d_gpu_caps) == 40, "caps block");
  _Static_assert (sizeof (struct r3d_present) == 64, "present block");
  SWI (0x5AF80, 0, 0, 0, o);		/* RISC3D_Info */
  if (o[7])
    {
      printf ("RISC3D isn't loaded: %s\n", (char *) o[0] + 4);
      return 1;
    }
  printf ("RISC3D %u.%02u; driver %s, ioctl SWI &%X\n",
	  o[0] / 100, o[0] % 100, o[3] ? (char *) o[3] : "(none)", o[5]);
  SWI (0x5AF82, 0, 0, 0, o);		/* RISC3D_Open */
  if (o[7])
    {
      printf ("RISC3D_Open: %s\n", (char *) o[0] + 4);
      return 1;
    }
  unsigned ctx = o[0];
  printf ("context %u, file %u\n", ctx, o[1]);

  struct r3d_present p;
  memset (&p, 0, sizeof p);
  p.size = sizeof p;
  p.format = 0x34324241;		/* ABGR8888 ('AB24') */
  p.layout = R3D_LAYOUT_LINEAR;
  int e = r3d_present (ctx, &p);
  printf ("present, check only (no rectangles): %d%s\n", e,
	  e == 0 ? " (a present would be taken)" : e == -25 ? " (-ENOTTY: not offered)" : "");
  uint32_t kb = 12345;
  e = r3d_reserve (ctx, 0, 0, &kb);
  printf ("reserve 0 bytes: %d, KB claimed ahead now %u\n", e, e == 0 ? kb : 0);
  uint32_t h = 0, a = 0;
  e = r3d_import (ctx, (void *) 0x8001, 4096, 0, &h, &a);	/* not page-aligned: expected -EINVAL or -ENOTTY */
  printf ("import of an unaligned address: %d (expected -22 or -25)\n", e);
  if (e == 0)
    bad++;
  e = r3d_present (999, &p);
  printf ("present on a bad context: %d (expected -9)\n", e);
  if (e != -9)
    bad++;

  /* 0.17 */
  memset (&p, 0, sizeof p);
  p.size = sizeof p;
  e = r3d_present (ctx, &p);
  printf ("probe with every source field 0: %d%s\n", e,
	  e == 0 ? "" : e == -25 ? " (-ENOTTY: not offered)" : " (0.17 drivers give 0)");
  struct r3d_gpu_caps c;
  uint32_t filled = 0, caps_ok;
  memset (&c, 0xEE, sizeof c);
  e = r3d_gpu_caps (ctx, &c, sizeof c, &filled);
  show_caps ("caps", e, &c, filled);
  caps_ok = e == 0;
  if (e == 0 && (filled < 36 || filled > 40 || filled & 3 || c.size != filled))
    printf ("  bad: size word %u, filled %u\n", c.size, filled), bad++;
  if (e != 0 && e != -R3D_ENOTTY)
    bad++;
  struct r3d_gpu_caps c0;
  memset (&c0, 0, sizeof c0);
  e = r3d_gpu_caps (0, &c0, sizeof c0, &filled);
  show_caps ("caps, no context", e, &c0, filled);
  if (caps_ok && (e != 0 || memcmp (&c0.layouts, &c.layouts, 32)))
    printf ("  bad: differs from the context's\n"), bad++;
  uint32_t shortbuf[3] = { 0xEEEEEEEE, 0xEEEEEEEE, 0xEEEEEEEE };
  e = r3d_gpu_caps (ctx, (struct r3d_gpu_caps *) shortbuf, 10, &filled);
  printf ("caps into 10 bytes: %d, %u bytes, size word %u, the third word %s\n",
	  e, filled, shortbuf[0], shortbuf[2] == 0xEEEEEEEE ? "untouched" : "WRITTEN");
  if (caps_ok && (e != 0 || filled != 8 || shortbuf[0] != 8 || shortbuf[2] != 0xEEEEEEEE))
    bad++;
  e = r3d_wait (ctx, 0, 0);
  printf ("wait on fence 0: %d (expected 0, or -25)\n", e);
  if (e != 0 && e != -R3D_ENOTTY)
    bad++;
  e = r3d_release (ctx, 0xDEAD);
  printf ("release of a handle that isn't one: %d (expected -22 or -25)\n", e);
  if (e == 0)
    bad++;
  e = r3d_wait (999, 0, 0);
  printf ("wait on a bad context: %d (expected -9)\n", e);
  if (e != -R3D_EBADF)
    bad++;

  if (draw && caps_ok && (c.features & (R3D_CAPS_IMPORT | R3D_CAPS_FENCE_WAIT)) == (R3D_CAPS_IMPORT | R3D_CAPS_FENCE_WAIT)
      && (c.layouts & 1) && (c.formats & R3D_CAPS_FMT_XBGR8888))
    {
      e = r3d_import (ctx, pix, sizeof pix, 0, &h, &a);
      printf ("import 64x64 (cached, CPU writes): %d, handle %u\n", e, h);
      if (e)
	bad++;
      for (int round = 0; e == 0 && round < 3; round++)
	{
	  for (int y = 0; y < 64; y++)
	    for (int x = 0; x < 64; x++)
	      pix[y * 64 + x] = round == 0 ? (x * 4) | (y * 4) << 8
				: round == 1 ? 0x00FF00 : 0xFF00FF;
	  struct r3d_present_rect r = { 0, 0, 64, 64, 0, 0 };
	  memset (&p, 0, sizeof p);
	  p.size = sizeof p;
	  p.handle = h;
	  p.format = 0x34324258;	/* XBGR8888 ('XB24') */
	  p.layout = R3D_LAYOUT_LINEAR;
	  p.pitch = 64 * 4;
	  p.width = p.height = 64;
	  p.flags = R3D_PRESENT_CPU_WROTE | R3D_PRESENT_FENCE;
	  p.rect_count = 1;
	  p.rects = &r;
	  int pe = r3d_present (ctx, &p);
	  int we = pe == 0 ? r3d_wait (ctx, p.fence, 100) : 0;
	  printf ("present %d (CPU_WROTE | FENCE): %d, fence &%X, wait %d\n", round, pe, p.fence, we);
	  if ((pe && pe != -R3D_EBUSY && pe != -R3D_ESTALE) || we)
	    bad++;
	}
      if (e == 0)
	{
	  e = r3d_release (ctx, h);
	  printf ("release: %d\n", e);
	  if (e)
	    bad++;
	  e = r3d_release (ctx, h);
	  printf ("release again: %d (expected an error)\n", e);
	  if (e == 0)
	    bad++;
	}
      /* The square went straight to the screen, behind the Wimp's back:
	 have the desktop redrawn so it doesn't stay there. */
      {
	register int r0 __asm__ ("r0") = -1;
	register int r1 __asm__ ("r1") = 0;
	register int r2 __asm__ ("r2") = 0;
	register int r3 __asm__ ("r3") = 16384;
	register int r4 __asm__ ("r4") = 16384;
	__asm__ volatile ("swi %[n]" : "+r" (r0), "+r" (r1), "+r" (r2), "+r" (r3), "+r" (r4)
			  : [n] "i" (0x400D1 | 0x20000) : "lr", "cc", "memory");	/* XWimp_ForceRedraw */
	printf ("asked the Wimp to redraw the screen\n");
      }
    }
  else if (draw)
    printf ("draw: the driver doesn't offer Import, FENCE and Wait with linear XBGR8888\n");

  SWI (0x5AF83, ctx, 0, 0, o);		/* RISC3D_Close */
  printf ("%s\n", bad ? "FAILED" : "done");
  return bad;
}
