/* RISC3D: RISC OS's 3D driver interface.

   Programs draw with Mesa's EGL and GLES. Mesa's front end opens a
   context here and gets memory it shares with a 3D driver; it writes its
   commands there itself, with no SWI, and calls RISC3D_Sync only to wake
   a driver that has gone idle or to wait for an answer. RISC3D doesn't
   look at the commands: it keeps the drivers that have registered and the
   contexts that are open, and closes a task's contexts when the task
   goes.

   Drivers: on RISC OS on Linux, Linux3D (Linux's graphics driver draws).
   On other machines, a driver for the machine's GPU. With none, Mesa
   draws in software as before.

   SWIs (chunk &5AF80, allocated; errors &823D00 on):
     RISC3D_Info      -> r0 = version * 100 (20 for 0.20), r1 = drivers registered,
			 r2 = contexts open, r3 -> the name of the driver a
			 new context would get (0: none), r4 = its flags
			 (bit 2, 0.06 on: it can share objects now),
			 r5 = its ioctl SWI and r6 -> its DRM driver name
			 (DRM devices; else 0)
     RISC3D_Register  r0 = 0 add / 1 remove, r1 = entry, r2 = its r12,
			 r3 -> name (add), r4 = flags (add), r5 = ioctl SWI
			 and r6 -> DRM driver name (DRM devices)
     RISC3D_Open      r0 = flags, r1 = (flags bit 0) the context to share
			 with -> r0 = context, r1 -> shared memory, r2 = its
			 size; or, for a DRM device, r1 = the driver's file
			 and r2 = 0
			 Flags bit 0 (0.06 on): the new context shares the
			 objects (textures, buffers, programs, sync
			 objects...) of context r1, as EGL's share_context
			 does: one context per thread drawing with one set of
			 objects (a web browser's painting threads). The driver must be the
			 other context's and able to (registered with flags
			 bit 2); else error &823D03. Other bits: 0.

   Driver flags (0.03 on: bit 1 too):
     bit 1 = the driver may draw in software (Linux3D: as Linux's Mesa
     does where there is no GPU driver): RISC3D asks it (reason 3) at each
     RISC3D_Info, and Info's r4 bit 1 is set if it does now. Mesa can then
     keep its own software renderer, which is faster than a software
     renderer's frames copied back.
   Bit 2 (0.06 on) = the driver can make contexts that share objects
   (RISC3D_Open's flag bit 0). If it also has bit 1, RISC3D asks it at
   each RISC3D_Info whether it can now (reason 3's r1 bit 0: Linux3D needs
   a rol-3d of 0.20 on); Info's r4 bit 2 is set if it can.
   Bit 3 (0.09 on) = the driver describes its hardware (reason 4), for
   RISC3D_Describe.
   Bit 4 (0.10 on) = the driver can do the desktop's 2D on the GPU, and
   turn it on and off (reason 5), for RISC3D_Desktop2D.
   Bit 0 = a DRM device. Such a driver (V3DRender, for the
   Pi 4's GPU) takes no command stream: the program's own Mesa drives the
   GPU through the driver's ioctl SWI (r5), with the file from
   RISC3D_Open, as Mesa's DRM drivers do on Linux. RISC3D_Sync isn't used
   with it. Without bit 0 the driver is a command-stream driver
   (Linux3D) as before.
			 The context is a number to give back as it is: from
			 0.20 it isn't 1 to 32 and isn't used again, so one
			 kept after its context has gone (its driver was
			 reloaded, say) is an error, not another program's.
     RISC3D_Close     r0 = context
     RISC3D_Sync      r0 = context, r1 = 0 wake the driver / 1 wait until
			 it has done everything written so far

   A driver's entry (r12 as registered; V set and r0 -> error to fail):
     r0 = 0 open           r1 = flags (bit 0: share with r2, the
			      driver's handle of the context to share
			      with; 0.06 on, drivers with flags bit 2)
			      -> r0 = its handle, r1 -> memory, r2 = size
			      (a DRM device: r0 = its file, r1 = r2 = 0)
     r0 = 1 close          r1 = its handle
     r0 = 2 sync           r1 = its handle, r2 = 0 wake / 1 wait
     r0 = 3 describe       -> r0 = 1 if it draws in software now, 0 on a
			      GPU, 2 not known; r1 bit 0 = it can share
			      objects between contexts now (drivers
			      registered with flags bit 1 only; r1 from
			      0.06, for those with bit 2 too)
     r0 = 4 hardware       r1 -> buffer, r2 = its size -> r2 = the size
			      the text needs, with its terminator (0.09 on,
			      drivers registered with flags bit 3). The text:
			      lines of "label TAB value", each ended by LF,
			      then a 0, as RISC3D_Describe gives it. What the
			      hardware is, as only the driver knows (the GPU
			      and its revision, clock, memory, limits); not
			      what Mesa offers on it. The driver fills as much
			      as fits, always ending it with a 0 when r2 > 0.

   RISC3D_Desktop2D (0.10 on) r0 = -1 read, 0 off, 1 on, 2 on without
			 waiting -> r0 = the state now (0, 1, 2), r1 -> the
			 driver's name. Error &823D04 if the driver doesn't
			 offer it (flags bit 4). RISC3D$2D (on, async, off),
			 if set, is given to such a driver when it registers.
     r0 = 5 desktop 2D     r1 = -1 read, 0 off, 1 on, 2 on without waiting
			      -> r0 = the state now (0.10 on, drivers
			      registered with flags bit 4)

   Bit 5 (0.12 on) = the driver gives statistics (reason 6), for
   RISC3D_Statistics.
     r0 = 6 statistics     r1 -> buffer (zeroed by RISC3D), r2 = its size
			      -> r2 = the size needed: struct r3d_stats
			      (lib/r3d_stats.h), as much as fits.
   Bit 6 (0.13 on) = the driver gives performance counters (reason 7),
   for RISC3D_Counters: r0 = 7, r1 = 0 list / 1 select / 2 read, r2, r3
   as RISC3D_Counters (lib/r3d_stats.h); r0-r3 are passed back.
   Bits 8 to 11 (0.16 to 0.19 on) = the GPU calls, reasons 9 to 16:
   present, reserve, import (8), wait, caps, release (9), CPU read (10)
   and convert (11). See docs/DRIVER-GUIDE.md and lib/r3d_gpu.h.
   Bit 7 (0.14 on) = the driver has settings (reason 8), for
   RISC3D_Settings and Configure's page: r0 = 8, r1 = 0 describe setting
   r2 -> r0 -> key (lower-case letters and digits, fixed for ever) or 0
   past the last, r1 -> label, r2 -> unit ("" with 0..1 is a tick box),
   r3 minimum, r4 maximum, r5 value set (-1 not set), r6 value in use
   (-1 not known yet); r1 = 1 set: r2 -> key, r3 = value (-1: the
   driver's default) -> r0 = the value in use. Values are whole numbers.
   RISC3D_Settings (0.14 on) r0 = flags (0), r1 = 0 describe setting
   r2 (-> r0 key or 0 past the last, r1 label, r2 unit, r3 minimum, r4
   maximum, r5 value set or -1, r6 value in use or -1) / 1 set (r2 ->
   key, r3 = value or -1 for the driver's default -> r0 value in use).
   For the driver in use (flags bit 7, entry reason 8, r0-r6 passed
   back). Error &823D07 if it gives no settings. (0.14) At a driver's
   registration RISC3D sets each of its settings that has a variable
   RISC3D$<driver>$<key> (driver: the first word of its name), as
   Configure's page saves them in Choices:RISC3D.Settings.
   RISC3D_Counters (0.13 on) r0 = flags (0), r1 = 0 list (r2 = event ->
			 r0 -> name, r1 -> description), 1 select (r2 ->
			 r3 event numbers, up to 32; 0 stops), 2 read (r2 ->
			 buffer, r3 = size -> r3 = written: struct
			 r3d_counters). Error &823D06 if the driver doesn't
			 give them (flags bit 6). !RISC3DStats's counters.
   RISC3D_Statistics (0.12 on) r0 = flags (0), r1 -> buffer (word
			 aligned), r2 = its size -> r2 = the size needed,
			 r3 -> the driver's name. What the best driver has
			 done: its engines' jobs and time, memory, clock,
			 its programs (lib/r3d_stats.h). Error &823D05 if
			 the driver doesn't give them (flags bit 5).
			 !RISC3DStats shows them.

   RISC3D_Describe (0.09 on) r0 = flags (0), r1 -> buffer, r2 = its size
			 -> r2 = the size needed (1: the driver has nothing
			 to say; the buffer holds ""), r3 -> the driver's
			 name or 0 if none. The best driver's reason 4 text
			 (above). Configure's RISC3D window shows it under
			 Hardware.

   Finding the driver (0.04 on). RISC3D is installed as !RISC3D in
   !Boot.Resources: its !Boot sets RISC3D$Dir and RISC3D$Path, and it
   holds this module and a folder GPU with the driver module for that
   machine (Linux3D on RISC OS on Linux; V3DRender on a Pi 4; ...). A
   program's !Run then only needs
     RMEnsure RISC3D 0.05 RMLoad RISC3D:RISC3D
   and RISC3D loads the driver itself, just after it starts (a callback),
   or at the first Info, Open or *RISC3D if that comes first. It tries each
   module in GPU, in the order the filing system gives them, until one
   registers; a driver whose hardware isn't there refuses to start, so
   RISC OS doesn't keep it and the next is tried. Nothing is loaded if a
   driver has already registered (loaded by hand or at start). The folder
   is <RISC3D$Drivers> if that is set (for testing), else
   <RISC3D$Dir>.GPU.

   Copyright (c) 2026 Andrew Youll. MIT licence (see LICENSE). */

#include "cmodule.h"

#define OS_GBPB			0x0C
#define OS_ReadVarVal		0x23
#define OS_ReadMonotonicTime	0x42
#define OS_AddCallBack		0x54
#define OS_RemoveCallBack	0x5F
#define MAXTRIED		6

void drivers_callback (void);		/* header.s: saves everything, calls find_driver */
static void *private_word;
static int callback_pending, looked;
static char folder[200];
static int turned_off;			/* (0.08) RISC3D$Off is set: no driver loaded */
static struct { char name[32]; char why[80]; } tried[MAXTRIED];
static int ntried;

#define Wimp_ReadSysInfo 0x400F2
#define MAXDRV 4
#define MAXCTX 32

oserror *call_driver (unsigned entry, unsigned r12, regs *r);

static struct { unsigned entry, r12, flags, ioctl, drm_name, order; char name[48]; } drv[MAXDRV];
static unsigned next_order;		/* (0.20) counts registrations: the last is the best */

/* used: free, open, or (0.20) being opened or closed, which only its own
   call may touch: a driver that lets others run then can't give one slot
   to two programs. number: what the program has. waiting: calls of
   RISC3D_Wait inside the driver now, which may let other programs run */
enum { CTX_FREE, CTX_OPEN, CTX_BUSY };
static struct { int used, driver; unsigned number, handle, task, area, bytes, syncs, shares, waiting; } ctx[MAXCTX];

/* (0.20) A context's number: its slot + 1 in the low 6 bits, and above
   them a count that goes up with every open, so a number isn't given
   twice. It starts from the clock, so that a RISC3D loaded again doesn't
   repeat the last one's. Always positive. */
#define SLOT_BITS 6
static unsigned serial;

ERROR_BLOCK (err_swi, 0x1E6, "SWI value out of range for module RISC3D");
ERROR_BLOCK (err_nodriver, 0x823D00, "There is no 3D driver (RISC3D has none registered)");
ERROR_BLOCK (err_full, 0x823D01, "Too many 3D contexts or drivers");
ERROR_BLOCK (err_handle, 0x823D02, "Not a RISC3D context");
ERROR_BLOCK (err_noshare, 0x823D03, "This 3D driver can't share objects between contexts");
ERROR_BLOCK (err_no2d, 0x823D04, "This 3D driver doesn't do the desktop's 2D on the GPU");
ERROR_BLOCK (err_nostats, 0x823D05, "This 3D driver doesn't give statistics");
ERROR_BLOCK (err_nocounters, 0x823D06, "This 3D driver doesn't give performance counters");
ERROR_BLOCK (err_waiting, 0x823D08, "A program is waiting for the GPU through RISC3D: try again");
ERROR_BLOCK (err_nosettings, 0x823D07, "This 3D driver has no settings");

static unsigned
this_task (void)
{
  regs r = {{ 5 }};
  return swix_regs (Wimp_ReadSysInfo, &r) ? 0 : r.r[0];
}

static void
ctx_close (int i)
{
  regs r = {{ 1, ctx[i].handle }};
  ctx[i].used = CTX_BUSY;
  if (drv[ctx[i].driver].entry)
    call_driver (drv[ctx[i].driver].entry, drv[ctx[i].driver].r12, &r);
  ctx[i].used = CTX_FREE;
}

/* the slot of the open context a program's number names, or -1 */
static int
ctx_find (unsigned number)
{
  unsigned i = (number & ((1u << SLOT_BITS) - 1)) - 1;
  if (i >= MAXCTX || ctx[i].used != CTX_OPEN || ctx[i].number != number)
    return -1;
  /* (0.20) opened before the program was a Wimp task: it's its task's
     once it is one, so that it goes when the task does */
  if (!ctx[i].task)
    ctx[i].task = this_task ();
  return (int) i;
}

static void
copy (char *d, const char *s, size_t n)
{
  size_t l = 0;
  while (s && s[l] >= ' ' && l < n - 1)
    {
      d[l] = s[l];
      l++;
    }
  d[l] = 0;
}

static int best_driver (void);

/* Loads the first module in the drivers folder that starts (see the top). */
void
find_driver (void)
{
  if (looked)
    return;
  looked = 1;
  ntried = 0;
  folder[0] = 0;
  turned_off = 0;
  if (best_driver () >= 0)
    return;
  /* (0.08) turned off (Configure's RISC3D window keeps the choice in
     Choices:RISC3D.Settings, which !RISC3D's !Boot runs): no driver is
     loaded, so programs draw in software. A driver that registers itself
     is still taken */
  {
    char off[8];
    regs o = {{ (unsigned) "RISC3D$Off", (unsigned) off, sizeof off - 1, 0, 0 }};
    if (swix_regs (OS_ReadVarVal, &o) == 0 && o.r[2] > 0)
      {
	turned_off = 1;
	return;
      }
  }
  regs v = {{ (unsigned) "RISC3D$Drivers", (unsigned) folder, sizeof folder - 1, 0, 0 }};
  int set = swix_regs (OS_ReadVarVal, &v) == 0 && v.r[2] > 0;
  folder[set ? v.r[2] : 0] = 0;
  /* (0.07) a path ends at its first space or control character: a value
     set with a space after it ("*Set RISC3D$Drivers <path> ") was taken
     whole, and the folder was never found */
  for (int i = 0; set && folder[i]; i++)
    if ((unsigned char) folder[i] <= ' ')
      {
	folder[i] = 0;
	break;
      }
  set = set && folder[0];
  if (!set)
    {
      regs d = {{ (unsigned) "RISC3D$Dir", (unsigned) folder, sizeof folder - 5, 0, 0 }};
      if (swix_regs (OS_ReadVarVal, &d) || d.r[2] == 0)
	{
	  folder[0] = 0;
	  return;			/* !RISC3D hasn't been seen */
	}
      memcpy (folder + d.r[2], ".GPU", 5);
    }
  /* OS_GBPB 10: name, type and so on for each object in the folder */
  static unsigned buf[64];
  int next = 0;
  while (next != -1 && best_driver () < 0)
    {
      regs g = {{ 10, (unsigned) folder, (unsigned) buf, 1, (unsigned) next, sizeof buf, 0 }};
      if (swix_regs (OS_GBPB, &g))
	return;				/* no such folder: no driver */
      int same_place = (int) g.r[4] == next;
      next = (int) g.r[4];
      if (g.r[3] == 0)
	{
	  /* (0.20) nothing read and no further on (a name too long for the
	     buffer?): it would be asked for ever */
	  if (same_place)
	    return;
	  continue;
	}
      /* load, exec, length, attributes, object type, then the name */
      unsigned load = buf[0], type = buf[4];
      const char *name = (const char *) &buf[5];
      if (type != 1 || (load & 0xFFF00000) != 0xFFF00000 || ((load >> 8) & 0xFFF) != 0xFFA)
	continue;			/* only files of type Module */
      char path[260];
      size_t a = strlen (folder);
      memcpy (path, folder, a);
      path[a] = '.';
      copy (path + a + 1, name, sizeof path - a - 1);
      regs m = {{ 1, (unsigned) path }};
      oserror *e = swix_regs (OS_Module, &m);
      if (ntried < MAXTRIED)
	{
	  copy (tried[ntried].name, name, sizeof tried[ntried].name);
	  copy (tried[ntried].why, e ? e->errmess : best_driver () >= 0 ? "registered" : "started, but didn't register",
		sizeof tried[ntried].why);
	  ntried++;
	}
    }
}

/* (0.10) the desktop's 2D on the GPU, for drivers registered with flags
   bit 4: RISC3D$2D (on, async or off; Configure's RISC3D window keeps it
   in Choices:RISC3D.Settings, which !RISC3D's !Boot runs) is given to
   the driver when it has registered, from a callback; unset, the driver
   keeps its own default */
static int
same (const char *a, const char *b)
{
  while (*a && *a == *b)
    a++, b++;
  return *a == *b;
}

static int
want_2d (void)
{
  char v[12];
  regs r = {{ (unsigned) "RISC3D$2D", (unsigned) v, sizeof v - 1, 0, 0 }};
  if (swix_regs (OS_ReadVarVal, &r) || (int) r.r[2] <= 0)
    return -1;
  v[r.r[2]] = 0;
  for (char *c = v; *c; c++)
    *c |= 32;
  if (same (v, "on") || same (v, "1"))
    return 1;
  if (same (v, "async"))
    return 2;
  if (same (v, "off") || same (v, "0"))
    return 0;
  return -1;
}

static int best_driver (void);
static int applied_2d;		/* the driver given RISC3D$2D (entry), 0 none */
static int applied_settings;	/* (0.14) the driver given its saved settings (entry), 0 none */

static void
apply_2d (void)
{
  int b = best_driver ();
  if (b < 0 || !(drv[b].flags & 16) || applied_2d == (int) drv[b].entry)
    return;
  applied_2d = (int) drv[b].entry;
  int w = want_2d ();
  if (w < 0)
    return;
  regs q = {{ 5, (unsigned) w }};
  call_driver (drv[b].entry, drv[b].r12, &q);
}

static void
look_now (void)
{
  if (!looked)
    {
      if (callback_pending)
	{
	  regs r = {{ (unsigned) drivers_callback, (unsigned) private_word }};
	  swix_regs (OS_RemoveCallBack, &r);
	  callback_pending = 0;
	}
      find_driver ();
    }
}

/* (0.14) The driver's saved settings: RISC3D$<driver>$<key>, a whole
   number (-1: its default), for each setting it lists (reason 8) */

static int
parse_int (const char *v, int *out)
{
  int neg = 0, n = 0, any = 0;
  while (*v == ' ')
    v++;
  if (*v == '-')
    neg = 1, v++;
  for (; *v >= '0' && *v <= '9'; v++)
    n = n * 10 + (*v - '0'), any = 1;
  while (*v == ' ')
    v++;
  if (!any || *v)
    return 0;
  *out = neg ? -n : n;
  return 1;
}

static void
apply_settings (void)
{
  int b = best_driver ();
  if (b < 0 || !(drv[b].flags & 128) || applied_settings == (int) drv[b].entry)
    return;
  applied_settings = (int) drv[b].entry;
  for (unsigned i = 0; i < 64; i++)
    {
      regs q = {{ 8, 0, i }};
      if (call_driver (drv[b].entry, drv[b].r12, &q) || !q.r[0])
	return;
      const char *key = (const char *) q.r[0];
      char name[80], v[24];
      unsigned n = 0;
      static const char pre[] = "RISC3D$";
      for (unsigned k = 0; pre[k]; k++)
	name[n++] = pre[k];
      for (unsigned k = 0; drv[b].name[k] > ' ' && n < 40; k++)
	name[n++] = drv[b].name[k];
      name[n++] = '$';
      for (unsigned k = 0; key[k] > ' ' && n < sizeof name - 1; k++)
	name[n++] = key[k];
      name[n] = 0;
      regs r = {{ (unsigned) name, (unsigned) v, sizeof v - 1, 0, 0 }};
      if (swix_regs (OS_ReadVarVal, &r) || (int) r.r[2] <= 0)
	continue;
      v[r.r[2]] = 0;
      int val;
      if (!parse_int (v, &val))
	continue;
      regs set = {{ 8, 1, (unsigned) key, (unsigned) val }};
      call_driver (drv[b].entry, drv[b].r12, &set);	/* (its error, if any, is dropped: the default stands) */
    }
}

/* header.s's callback veneer calls this */
void
drivers_callback_c (void)
{
  callback_pending = 0;
  find_driver ();
  apply_2d ();
  apply_settings ();
}

static int
best_driver (void)
{
  /* the last registered (0.20: before, the one in the highest slot) */
  int b = -1;
  for (int i = 0; i < MAXDRV; i++)
    if (drv[i].entry && (b < 0 || drv[i].order > drv[b].order))
      b = i;
  return b;
}

oserror *
mod_swi (unsigned number, regs *r)
{
  switch (number)
    {
    case 0:
      {
	look_now ();
	int n = 0, c = 0, b = best_driver ();
	for (int i = 0; i < MAXDRV; i++)
	  n += drv[i].entry != 0;
	for (int i = 0; i < MAXCTX; i++)
	  c += ctx[i].used == CTX_OPEN;
	r->r[0] = 20;
	r->r[1] = (unsigned) n;
	r->r[2] = (unsigned) c;
	r->r[3] = b < 0 ? 0 : (unsigned) drv[b].name;
	r->r[4] = b < 0 ? 0 : drv[b].flags & 1;
	if (b >= 0 && (drv[b].flags & 2))
	  {
	    regs q = {{ 3, 0 }};
	    if (!call_driver (drv[b].entry, drv[b].r12, &q))
	      {
		if (q.r[0] == 1)
		  r->r[4] |= 2;
		if ((drv[b].flags & 4) && (q.r[1] & 1))
		  r->r[4] |= 4;
	      }
	  }
	else if (b >= 0 && (drv[b].flags & 4))
	  r->r[4] |= 4;
	r->r[5] = b < 0 ? 0 : drv[b].ioctl;
	r->r[6] = b < 0 ? 0 : drv[b].drm_name;
	return 0;
      }
    case 1:
      if (r->r[0] == 0)
	{
	  /* (0.20) registered already, with this entry and r12: that one
	     again, not a second */
	  int at = -1;
	  for (int i = 0; i < MAXDRV; i++)
	    if (drv[i].entry && drv[i].entry == r->r[1] && drv[i].r12 == r->r[2])
	      at = i;
	  for (int i = 0; i < MAXDRV; i++)
	    if (at < 0 ? !drv[i].entry : i == at)
	      {
		const char *s = (const char *) r->r[3];
		size_t l = 0;
		while (s && s[l] >= ' ' && l < sizeof drv[i].name - 1)
		  l++;
		memset (drv[i].name, 0, sizeof drv[i].name);
		memcpy (drv[i].name, s, l);
		drv[i].r12 = r->r[2];
		drv[i].flags = r->r[4] & 4095;	/* (0.09: bit 3; 0.10: bit 4; 0.12: bit 5; 0.13: bit 6; 0.14: bit 7; 0.16: bit 8; 0.17: bit 9; 0.18: bit 10; 0.19: bit 11) */
		drv[i].ioctl = drv[i].flags & 1 ? r->r[5] : 0;
		drv[i].drm_name = drv[i].flags & 1 ? r->r[6] : 0;
		drv[i].entry = r->r[1];
		drv[i].order = ++next_order;
		/* (0.10) its desktop 2D setting, (0.14) and its saved
		   settings, soon after (not inside its own initialisation) */
		if ((drv[i].flags & (16 | 128)) && !callback_pending)
		  {
		    regs c = {{ (unsigned) drivers_callback, (unsigned) private_word }};
		    if (!swix_regs (OS_AddCallBack, &c))
		      callback_pending = 1;
		  }
		return 0;
	      }
	  return ERR (err_full);
	}
      for (int i = 0; i < MAXDRV; i++)
	if (drv[i].entry == r->r[1] && drv[i].r12 == r->r[2])
	  {
	    /* its contexts go first (their programs get errors from now) */
	    for (int k = 0; k < MAXCTX; k++)
	      if (ctx[k].used == CTX_OPEN && ctx[k].driver == i)
		ctx_close (k);
	    if (applied_2d == (int) drv[i].entry)
	      applied_2d = 0;
	    if (applied_settings == (int) drv[i].entry)
	      applied_settings = 0;	/* (0.14: a driver reloaded at the same address gets them again) */
	    drv[i].entry = 0;
	  }
      return 0;
    case 2:
      {
	look_now ();
	int d = best_driver (), i;
	unsigned share = 0;
	if (r->r[0] & 1)
	  {
	    /* (0.06) sharing context r1's objects: its driver's */
	    int k = ctx_find (r->r[1]);
	    if (k < 0)
	      return ERR (err_handle);
	    d = ctx[k].driver;
	    if (!drv[d].entry || !(drv[d].flags & 4))
	      return ERR (err_noshare);
	    share = ctx[k].handle;
	  }
	if (d < 0)
	  return ERR (err_nodriver);
	for (i = 0; i < MAXCTX && ctx[i].used; i++)
	  ;
	if (i == MAXCTX)
	  return ERR (err_full);
	/* (0.20) the slot is taken before the driver is called, not after */
	ctx[i].used = CTX_BUSY;
	unsigned entry = drv[d].entry;
	regs c = {{ 0, r->r[0] & 1, share }};
	oserror *e = call_driver (entry, drv[d].r12, &c);
	if (!e && drv[d].entry != entry)
	  e = ERR (err_nodriver);	/* (it went meanwhile, and the context with it) */
	if (e)
	  {
	    ctx[i].used = CTX_FREE;
	    return e;
	  }
	serial = (serial + 1) & (0x7FFFFFFFu >> SLOT_BITS);
	ctx[i].number = serial << SLOT_BITS | (unsigned) (i + 1);
	ctx[i].waiting = 0;
	ctx[i].driver = d;
	ctx[i].handle = c.r[0];
	ctx[i].area = c.r[1];
	ctx[i].bytes = c.r[2];
	ctx[i].task = this_task ();
	ctx[i].syncs = 0;
	ctx[i].shares = r->r[0] & 1 ? r->r[1] & ((1u << SLOT_BITS) - 1) : 0;	/* (its slot + 1) */
	ctx[i].used = CTX_OPEN;
	r->r[0] = ctx[i].number;
	r->r[1] = drv[d].flags & 1 ? c.r[0] : c.r[1];
	r->r[2] = drv[d].flags & 1 ? 0 : c.r[2];
	return 0;
      }
    case 3:
    case 4:
      {
	int i = ctx_find (r->r[0]);
	if (i < 0)
	  return ERR (err_handle);
	if (number == 3)
	  {
	    ctx_close (i);
	    return 0;
	  }
	regs c = {{ 2, ctx[i].handle, r->r[1] }};
	ctx[i].syncs++;
	return call_driver (drv[ctx[i].driver].entry, drv[ctx[i].driver].r12, &c);
      }
    case 5:
      {
	look_now ();
	int b = best_driver ();
	char *buf = (char *) r->r[1];
	unsigned size = r->r[2];
	if (r->r[0])
	  return ERR (err_swi);
	if (size)
	  buf[0] = 0;
	r->r[3] = b < 0 ? 0 : (unsigned) drv[b].name;
	r->r[2] = 1;
	if (b < 0 || !(drv[b].flags & 8))
	  return 0;
	regs q = {{ 4, (unsigned) buf, size }};
	oserror *e = call_driver (drv[b].entry, drv[b].r12, &q);
	if (e)
	  return e;
	if (size)
	  buf[size - 1] = 0;		/* (a driver that forgot) */
	r->r[2] = q.r[2] ? q.r[2] : 1;
	return 0;
      }
    case 6:				/* (0.10) Desktop2D */
      {
	look_now ();
	int b = best_driver ();
	if (b < 0)
	  return ERR (err_nodriver);
	if (!(drv[b].flags & 16))
	  return ERR (err_no2d);
	if ((int) r->r[0] < -1 || (int) r->r[0] > 2)
	  return ERR (err_swi);
	regs q = {{ 5, r->r[0] }};
	oserror *e = call_driver (drv[b].entry, drv[b].r12, &q);
	if (e)
	  return e;
	r->r[0] = q.r[0];
	r->r[1] = (unsigned) drv[b].name;
	return 0;
      }
    case 7:				/* (0.12) Statistics */
      {
	look_now ();
	int b = best_driver ();
	if (r->r[0] || (r->r[1] & 3))
	  return ERR (err_swi);
	if (b < 0)
	  return ERR (err_nodriver);
	if (!(drv[b].flags & 32))
	  return ERR (err_nostats);
	unsigned size = r->r[2] & ~3u;
	unsigned *buf = (unsigned *) r->r[1];
	for (unsigned k = 0; k < size / 4; k++)
	  buf[k] = 0;
	regs q = {{ 6, r->r[1], size }};
	oserror *e = call_driver (drv[b].entry, drv[b].r12, &q);
	if (e)
	  return e;
	r->r[2] = q.r[2];
	r->r[3] = (unsigned) drv[b].name;
	return 0;
      }
    case 8:				/* (0.13) Counters */
      {
	look_now ();
	int b = best_driver ();
	if (r->r[0] || r->r[1] > 2)
	  return ERR (err_swi);
	if (b < 0)
	  return ERR (err_nodriver);
	if (!(drv[b].flags & 64))
	  return ERR (err_nocounters);
	regs q = {{ 7, r->r[1], r->r[2], r->r[3] }};
	oserror *e = call_driver (drv[b].entry, drv[b].r12, &q);
	if (e)
	  return e;
	r->r[0] = q.r[0], r->r[1] = q.r[1], r->r[2] = q.r[2], r->r[3] = q.r[3];
	return 0;
      }
    case 9:				/* (0.14) Settings */
      {
	look_now ();
	int b = best_driver ();
	if (r->r[0] || r->r[1] > 1)
	  return ERR (err_swi);
	if (b < 0)
	  return ERR (err_nodriver);
	if (!(drv[b].flags & 128))
	  return ERR (err_nosettings);
	regs q = {{ 8, r->r[1], r->r[2], r->r[3] }};
	oserror *e = call_driver (drv[b].entry, drv[b].r12, &q);
	if (e)
	  return e;
	for (int k = 0; k < 7; k++)
	  r->r[k] = q.r[k];
	return 0;
      }
    case 10:				/* (0.16) Present: r0 = context, r1 -> struct r3d_present */
    case 11:				/* (0.16) Reserve: r0 = context, r1 = bytes, r2 = flags */
    case 12:				/* (0.16) Import: r0 = context, r1 = address, r2 = size, r3 = flags */
      {
	/* The program's RISC3D context names the driver and its file; the
	   driver answers reason 9, 10 or 11 with 0 or a negative errno in
	   r0 (V clear), as its own 'R' ioctls do. A driver without flags
	   bit 8, or one that isn't a DRM device, doesn't offer them:
	   -ENOTTY, so a program can always try and fall back. */
	int i = ctx_find (r->r[0]);
	if (i < 0)
	  return ERR (err_handle);
	int d = ctx[i].driver;
	if (!drv[d].entry || (drv[d].flags & (1 | 256)) != (1 | 256))
	  {
	    r->r[0] = (unsigned) -25;	/* -ENOTTY */
	    return 0;
	  }
	regs q = {{ number - 1, ctx[i].handle, r->r[1], r->r[2], r->r[3] }};
	oserror *e = call_driver (drv[d].entry, drv[d].r12, &q);
	if (e)
	  return e;
	r->r[0] = q.r[0];
	if (number == 11)
	  r->r[1] = q.r[1];
	else if (number == 12)
	  r->r[1] = q.r[1], r->r[2] = q.r[2];
	return 0;
      }
    case 13:				/* (0.17) Wait: r0 = context, r1 = fence, r2 = timeout (cs; 0 polls, -1 for ever) */
    case 15:				/* (0.17) Release: r0 = context, r1 = handle from Import */
      {
	/* Driver reasons 12 and 14 (flags bit 9): r1 = the driver's file,
	   r2 = fence or handle, r3 = timeout. 0 or a negative Linux errno
	   in r0, V clear. -EINTR: ended early, ask again (Escape, or a
	   wait inside another wait's UpCall). */
	int i = ctx_find (r->r[0]);
	if (i < 0)
	  return ERR (err_handle);
	int d = ctx[i].driver;
	if (!drv[d].entry || (drv[d].flags & (1 | 512)) != (1 | 512))
	  {
	    r->r[0] = (unsigned) -25;	/* -ENOTTY */
	    return 0;
	  }
	regs q = {{ number == 13 ? 12 : 14, ctx[i].handle, r->r[1], r->r[2] }};
	unsigned me = ctx[i].number;
	ctx[i].waiting++;		/* (0.20: see mod_final) */
	oserror *e = call_driver (drv[d].entry, drv[d].r12, &q);
	if (ctx[i].number == me)
	  ctx[i].waiting--;
	if (e)
	  return e;
	r->r[0] = q.r[0];
	return 0;
      }
    case 17:				/* (0.19) Convert: r0 = context, r1 -> struct r3d_convert -> r0 = 0 or -errno, r1 = fence */
      {
	/* Driver reason 16 (flags bit 11): r1 = file, r2 -> the block (in
	   the caller's context) -> r0, r1 = the fence. A YUV frame to RGB
	   in another buffer, by driver-written GPU work only. */
	int i = ctx_find (r->r[0]);
	if (i < 0)
	  return ERR (err_handle);
	int d = ctx[i].driver;
	if (!drv[d].entry || (drv[d].flags & (1 | 2048)) != (1 | 2048))
	  {
	    r->r[0] = (unsigned) -25;	/* -ENOTTY */
	    r->r[1] = 0;
	    return 0;
	  }
	regs q = {{ 16, ctx[i].handle, r->r[1] }};
	oserror *e = call_driver (drv[d].entry, drv[d].r12, &q);
	if (e)
	  return e;
	r->r[0] = q.r[0];
	r->r[1] = (int) q.r[0] < 0 ? 0 : q.r[1];
	return 0;
      }
    case 16:				/* (0.18) CPURead: r0 = context, r1 = address, r2 = length */
      {
	/* Driver reason 15 (flags bit 10): r1 = file, r2 = address, r3 =
	   length, in the caller's context. The CPU is about to read bytes
	   the GPU wrote (after a wait has seen the fence pass): the driver
	   makes them visible to it. 0 or a negative Linux errno, V clear. */
	int i = ctx_find (r->r[0]);
	if (i < 0)
	  return ERR (err_handle);
	int d = ctx[i].driver;
	if (!drv[d].entry || (drv[d].flags & (1 | 1024)) != (1 | 1024))
	  {
	    r->r[0] = (unsigned) -25;	/* -ENOTTY */
	    return 0;
	  }
	regs q = {{ 15, ctx[i].handle, r->r[1], r->r[2] }};
	oserror *e = call_driver (drv[d].entry, drv[d].r12, &q);
	if (e)
	  return e;
	r->r[0] = q.r[0];
	return 0;
      }
    case 14:				/* (0.17) GPUCaps: r0 = context or 0, r1 -> buffer, r2 = size -> r0 = 0 or -errno, r2 = bytes filled */
      {
	/* Driver reason 13: r1 = file (0 for r0 = 0: the driver new
	   contexts get, which needs no file), r2 -> buffer, r3 = size ->
	   r2 = bytes filled, whole words, with the block's size word
	   (offset 0) set to the same. */
	int d;
	unsigned file = 0;
	if (r->r[0])
	  {
	    int i = ctx_find (r->r[0]);
	    if (i < 0)
	      return ERR (err_handle);
	    d = ctx[i].driver;
	    file = ctx[i].handle;
	  }
	else
	  {
	    look_now ();
	    d = best_driver ();
	  }
	unsigned size = r->r[2] & ~3u;
	r->r[2] = 0;
	if ((r->r[1] & 3) || (size && !r->r[1]))
	  {
	    r->r[0] = (unsigned) -22;	/* -EINVAL */
	    return 0;
	  }
	if (d < 0 || !drv[d].entry || !(drv[d].flags & 512))
	  {
	    r->r[0] = (unsigned) -25;	/* -ENOTTY: 0.16's rules, probe and see */
	    return 0;
	  }
	unsigned *buf = (unsigned *) r->r[1];
	for (unsigned k = 0; k < size / 4; k++)
	  buf[k] = 0;
	regs q = {{ 13, file, r->r[1], size }};
	oserror *e = call_driver (drv[d].entry, drv[d].r12, &q);
	if (e)
	  return e;
	if ((int) q.r[0] < 0)
	  {
	    r->r[0] = q.r[0];
	    return 0;
	  }
	unsigned got = q.r[2] & ~3u;
	if (got > size)			/* (a driver that overstated it) */
	  got = size;
	if (got >= 4)
	  buf[0] = got;
	r->r[0] = 0;
	r->r[2] = got;
	return 0;
      }
    }
  return ERR (err_swi);
}

/* Service_WimpCloseDown: r0 = 0 when the task is ending (Wimp_CloseDown),
   non-zero when it's starting another program within itself (*Run from
   a task, system(), the Filer booting an application) and carries on
   afterwards; r2 = the task. (0.11) Contexts go only when it's ending:
   before, a GL program that ran a *command lost its contexts. */
void
mod_service (regs *r)
{
  if (r->r[0] != 0)
    return;
  for (int i = 0; i < MAXCTX; i++)
    if (ctx[i].used == CTX_OPEN && ctx[i].task && ctx[i].task == r->r[2])
      ctx_close (i);
}

oserror *
mod_init (const char *tail, int instance, void *pw)
{
  (void) tail; (void) instance;
  private_word = pw;
  /* (0.08) *RMReInit runs this again in the same copy of the module, so
     everything starts afresh: before, a reinitialised RISC3D kept its
     old drivers and "looked" and never loaded a driver again */
  looked = 0;
  ntried = 0;
  turned_off = 0;
  applied_2d = 0;
  applied_settings = 0;
  folder[0] = 0;
  memset (drv, 0, sizeof drv);
  memset (ctx, 0, sizeof ctx);
  next_order = 0;
  regs t = {{ 0 }};
  if (!swix_regs (OS_ReadMonotonicTime, &t))
    serial = t.r[0];
  /* find the driver once RISC OS has finished starting this module */
  regs r = {{ (unsigned) drivers_callback, (unsigned) pw }};
  if (!swix_regs (OS_AddCallBack, &r))
    callback_pending = 1;
  return 0;
}

oserror *
mod_final (int fatal)
{
  (void) fatal;
  /* (0.20) a program is waiting for the GPU through RISC3D_Wait, which
     may let this one run: it would come back to memory that has gone.
     (A program that dies waiting takes its context with it, so this
     doesn't last.) */
  for (int i = 0; i < MAXCTX; i++)
    if (ctx[i].used == CTX_OPEN && ctx[i].waiting)
      return ERR (err_waiting);
  if (callback_pending)
    {
      regs r = {{ (unsigned) drivers_callback, (unsigned) private_word }};
      swix_regs (OS_RemoveCallBack, &r);
      callback_pending = 0;
    }
  for (int i = 0; i < MAXCTX; i++)
    if (ctx[i].used == CTX_OPEN)
      ctx_close (i);
  return 0;
}

/* (0.15) hex without leading zeros */
static void
write_hex (unsigned v)
{
  char b[9];
  int n = 0;
  do
    {
      unsigned d = v & 15;
      b[n++] = (char) (d < 10 ? '0' + d : 'A' + d - 10);
      v >>= 4;
    }
  while (v && n < 8);
  char o[2] = { 0, 0 };
  while (n)
    {
      o[0] = b[--n];
      write0 (o);
    }
}

oserror *
mod_command (int index, const char *tail, int argc)
{
  (void) index; (void) tail; (void) argc;
  look_now ();
  int n = 0;
  for (int i = 0; i < MAXDRV; i++)
    if (drv[i].entry)
      {
	write0 ("Driver: ");
	write0 (drv[i].name);
	if (drv[i].flags & 2)
	  {
	    /* (0.03: one that may draw in software says which now) */
	    regs q = {{ 3, 0 }};
	    oserror *e = call_driver (drv[i].entry, drv[i].r12, &q);
	    write0 (e || q.r[0] > 1 ? ", not known yet whether on a GPU" : q.r[0] ? ", drawing in software" : ", drawing on a GPU");
	    if (!e && (drv[i].flags & 4) && (q.r[1] & 1))
	      write0 (", contexts can share objects");
	  }
	else if (drv[i].flags & 4)
	  write0 (", contexts can share objects");
	newline ();
	if (drv[i].flags & 1)
	  {
	    /* (0.15) what RISC3D_Info gives programs for a DRM device */
	    write0 ("  DRM device: ");
	    write0 (drv[i].drm_name ? (const char *) drv[i].drm_name : "(no name given)");
	    write0 (", ioctl SWI &");
	    write_hex (drv[i].ioctl);
	    newline ();
	  }
	n++;
      }
  if (!n)
    {
      write0 ("No 3D driver is registered");
      newline ();
    }
  else
    {
      /* (0.15) the driver RISC3D_Info names to programs now */
      int b = best_driver ();
      write0 ("Programs are given: ");
      write0 (b < 0 ? "none" : drv[b].name);
      newline ();
    }
  if (turned_off)
    {
      write0 ("Loading a driver is turned off (RISC3D$Off is set: Configure's RISC3D window turns it on)");
      newline ();
    }
  if (folder[0])
    {
      write0 ("Drivers folder: ");
      write0 (folder);
      if (!ntried)
	write0 (" (no driver modules tried)");
      newline ();
      for (int i = 0; i < ntried; i++)
	{
	  write0 ("  ");
	  write0 (tried[i].name);
	  write0 (": ");
	  write0 (tried[i].why);
	  newline ();
	}
    }
  for (int i = 0; i < MAXCTX; i++)
    if (ctx[i].used == CTX_OPEN)
      {
	write0 ("Context ");
	write_dec ((unsigned) i + 1);
	write0 (": ");
	write0 (drv[ctx[i].driver].name);
	write0 (", task &");
	write_hex8 (ctx[i].task);
	if (drv[ctx[i].driver].flags & 1)
	  {
	    write0 (", the driver's file ");
	    write_dec (ctx[i].handle);
	  }
	else
	  {
	    write0 (", shared memory at &");
	    write_hex8 (ctx[i].area);
	  }
	if (ctx[i].shares)
	  {
	    write0 (", sharing context ");
	    write_dec (ctx[i].shares);
	    write0 ("'s objects");
	  }
	write0 (", ");
	write_dec (ctx[i].syncs);
	write0 (" calls to the driver");
	newline ();
      }
  return 0;
}
