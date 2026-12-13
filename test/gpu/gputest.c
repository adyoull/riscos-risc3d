/* gputest: RISC3D 0.16's GPU calls on the machine it runs on. Opens a
   RISC3D context and tries each call in its harmless form: a present
   with no rectangles (a check of the screen), a reserve of 0 bytes
   (withdraws nothing), an import of nothing (expected to be refused).
   With a driver that answers them (V3DRender 0.61 on) the check gives 0;
   with one that doesn't (0.60, or RISC3D 0.15) every call gives -ENOTTY
   (-25). A bad context gives -EBADF (-9).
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

int
main (void)
{
  unsigned o[8];
  int bad = 0;
  SWI (0x5AF80, 0, 0, 0, o);		/* RISC3D_Info */
  if (o[7])
    {
      printf ("RISC3D isn't loaded: %s\n", (char *) o[0] + 4);
      return 1;
    }
  printf ("RISC3D %u.%02u; driver %s, flags %u (bit 8: %s), ioctl SWI &%X\n",
	  o[0] / 100, o[0] % 100, o[3] ? (char *) o[3] : "(none)", o[4],
	  o[4] & 256 ? "offers the GPU calls" : "no", o[5]);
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

  SWI (0x5AF83, ctx, 0, 0, o);		/* RISC3D_Close */
  printf ("%s\n", bad ? "FAILED" : "done");
  return bad;
}
