# Writing a GPU driver for RISC3D

This guide is for anyone adding a new GPU to RISC3D. RISC3D is the
interface between Mesa (riscos-mesa's !MesaLibs) and a machine's GPU driver.
It says what a driver is, how RISC3D finds and calls it, and what it has to do.

The interface is as in RISC3D module 0.05 (release 0.11). Its SWI chunk
(&5AF80) and error blocks are allocated by RISC OS Allocations.

There are two drivers to learn from:

| Driver | Kind | Machine | Source |
|---|---|---|---|
| **V3DRender** | DRM device | native RISC OS, Raspberry Pi 4/400/CM4 | [riscos-v3drender](https://github.com/adyoull/riscos-v3drender) (`docs/INTERFACE.md`) |
| **Linux3D** | command stream | RISC OS on Linux | this repository (`modules/Linux3D`, `linux/rol-3d.c`) |
| **EtnaRender** | DRM device | native RISC OS, i.MX6 (Vivante GC) | its own project (not yet released or tested on hardware) |

## 1. The two kinds of driver

**A DRM device (recommended for a real GPU).** The program runs Mesa's
own driver for the GPU, the same code Linux uses, inside riscos-mesa's GPU
library. Your module does what Linux's kernel driver does for that GPU:
- the GPU's memory and its MMU;
- job queues and interrupts;
- resets.

Mesa reaches the module through a single "ioctl" SWI, which takes Linux's
request numbers and structures. Most of the work has already been done
twice over: by Linux's kernel driver, which you follow, and by Mesa's
driver, which you don't have to write. V3DRender is this kind.

**A command stream.** The program writes GL calls as commands into memory
it shares with your driver. Your driver plays them back somewhere else.
This suits a GPU that something outside RISC OS drives: Linux3D hands the
commands to Linux, where `rol-3d` replays them with Linux's Mesa. The
commands come from Khronos's registry (`proto/gen.py`), and the player has
to implement every one. So this kind only makes sense where a full OpenGL
already exists on the other side.

The rest of this guide marks what applies to only one kind.

## 2. Where a driver lives and how it's loaded

RISC3D is installed as `!RISC3D` in `!Boot.Resources`:

```
!RISC3D
  !Boot, !Run     set RISC3D$Dir and RISC3D$Path, load RISC3D
  RISC3D          the module
  GPU             the drivers: Linux3D, V3DRender, ... yours
```

At start-up, !RISC3D's !Boot loads RISC3D. Just after it starts, RISC3D
looks for a driver. If that hasn't happened yet, it looks at the first
`RISC3D_Info`, `RISC3D_Open` or `*RISC3D` instead:

1. **A driver already registered?** If so, nothing more is loaded. This
   covers one loaded by hand, or at start-up some other way.
2. **The folder:** `<RISC3D$Drivers>` if that's set (for testing), else
   `<RISC3D$Dir>.GPU`.
3. **Try each module:** RISC3D loads each file of type Module (&FFA) there
   with `OS_Module 1`, in the order the filing system lists them. It stops
   at the first that registers.

So **one !RISC3D, with every driver in GPU, serves every machine**. RISC3D
has no list of machines. Instead:

> **Your module must refuse to start on a machine it isn't for:** return
> an error from its initialisation. RISC OS then doesn't keep it, and RISC3D
> tries the next.

- **Check before you touch any hardware.** V3DRender asks BCMSupport for
  the board's revision, and reads the GPU's identity registers only on a
  BCM2711. Linux3D checks for `IXSupport_LinuxSyscall` and for Linux's
  helper.
- **Make the error say why.** `*RISC3D` lists each module it tried and its
  error, which is what a user sends you.
- **Ship it in GPU.** RISC3D is one PackMan package for every system, with
  every driver in `!RISC3D.GPU`. To ship yours, offer it for that package:
  an issue or pull request on this repository, with the module's version,
  its checksum, its licence and where its source is. Don't make a package
  of your own.

Programs never name a driver and never load one; neither should you
ask them to.

## 3. Registering

Register at the end of a successful initialisation, and remove yourself in
your finalisation.

**`RISC3D_Register` (&5AF81)**, to add a driver:

| In | |
|---|---|
| r0 | 0 (add) |
| r1 | your entry point (section 4) |
| r2 | the value for r12 when it's called (your private word, or 0) |
| r3 | → your name, shown by `*RISC3D` (up to 47 characters) |
| r4 | flags: bit 0 = a DRM device; bit 1 = you may draw in software (section 6); bit 2 = your contexts can share objects (section 6, RISC3D 0.06 on); bit 3 = you describe your hardware (reason 4, RISC3D 0.09 on); bit 4 = you can do the desktop's 2D on the GPU and turn it on and off (reason 5, RISC3D 0.10 on); bit 5 = you give statistics (reason 6, RISC3D 0.12 on); bit 6 = you give performance counters (reason 7, RISC3D 0.13 on); bit 7 = you have settings (reason 8, RISC3D 0.14 on); bit 8 = you answer the GPU calls present, reserve and import (reasons 9-11, DRM devices, RISC3D 0.16 on); bit 9 = you answer wait, GPU caps and release (reasons 12-14, RISC3D 0.17 on); bit 10 = you answer CPU read (reason 15, RISC3D 0.18 on); bit 11 = you answer convert (reason 16, RISC3D 0.19 on) |
| r5 | DRM device: your ioctl SWI's number |
| r6 | DRM device: → the name of Mesa's driver for your GPU ("v3d", "etnaviv", ...) |

To remove one: r0 = 1, with the same r1 and r2. RISC3D first closes every
context that's open on you, through your entry. Its programs get errors
from then on.

Registering again with the same r1 and r2 (0.20 on) updates your entry; it
doesn't make a second. With several drivers registered, new contexts go to
the last one registered.

Errors: "Too many 3D contexts or drivers" (&823D01) if four drivers are
already registered. If RISC3D isn't loaded, the SWI doesn't exist.

- **If RISC3D isn't there:** either refuse to start, as Linux3D does, or
  stay loaded and register when it arrives.
- **Re-registering:** V3DRender watches for `Service_ModulePostInit` (&DA)
  with RISC3D's title and registers again then. That covers RISC3D being
  reloaded. (A reloaded RISC3D also reloads its drivers from GPU, which
  restarts yours.)

**`RISC3D_Info` (&5AF80)** is what Mesa asks. It's useful for checking your
registration:

| Out | |
|---|---|
| r0 | RISC3D's version × 100 (10 for 0.10) |
| r1 | drivers registered |
| r2 | contexts open |
| r3 | → the name of the driver a new context gets (the last registered), or 0 |
| r4 | its flags: bit 0 a DRM device; bit 1 drawing in software now; bit 2 contexts can share objects now (0.06 on) |
| r5, r6 | a DRM device's ioctl SWI and Mesa driver name, else 0 |

## 4. Your entry point

RISC3D calls your entry from inside its SWIs, so the call comes in SVC mode
and from whatever task called it. The registers are:

- **r0:** the reason;
- **r1 to r9:** its arguments;
- **r12:** the value you registered;
- **lr:** where to return.

Return with V clear and the results in r0 to r9. For an error, return with
V set and r0 pointing to an error block. RISC3D passes it on to the
program. You may change r0 to r9. Keep r10, r11 and sp as they were.

| r0 | Reason | In | Out |
|---|---|---|---|
| 0 | **open** a context | r1 = flags: bit 0 = share the objects of the context whose handle is r2 (flags bit 2 only; RISC3D 0.06 on) | command stream: r0 = your handle, r1 → the shared memory, r2 = its size. DRM device: r0 = the file, r1 = r2 = 0 |
| 1 | **close** it | r1 = your handle (or file) | |
| 2 | **sync** (command stream only) | r1 = handle, r2 = 0 wake / 1 wait | |
| 3 | **describe** (flags bit 1 only) | | r0 = 0 on a GPU, 1 in software now, 2 not known yet; r1 bit 0 = contexts can share objects now (flags bit 2 too) |
| 4 | **hardware** (flags bit 3 only; RISC3D 0.09 on) | r1 → a buffer, r2 = its size | r2 = the size your text needs, with its terminating 0 |
| 5 | **desktop 2D** (flags bit 4 only; RISC3D 0.10 on) | r1 = -1 read, 0 off, 1 on, 2 on without waiting | r0 = the state now: 0, 1 or 2 |
| 6-8 | statistics, counters, settings | below | |
| 9 | **present** (DRM device, flags bit 8; RISC3D 0.16 on) | r1 = your file, r2 → `struct r3d_present` | r0 = 0 or a negative errno |
| 10 | **reserve** (likewise) | r1 = file, r2 = bytes, r3 = flags | r0, r1 = KB claimed ahead now |
| 11 | **import** (likewise) | r1 = file, r2 = address, r3 = size, r4 = flags | r0, r1 = handle, r2 = GPU address |
| 12 | **wait** (DRM device, flags bit 9; RISC3D 0.17 on) | r1 = file, r2 = fence, r3 = timeout (cs; 0 polls, -1 for ever) | r0 = 0, -ETIMEDOUT (-110), -EIO (-5) or another negative errno |
| 13 | **GPU caps** (flags bit 9) | r1 = file, or 0 (no context yet), r2 → buffer (zeroed by RISC3D), r3 = its size | r0 = 0 or a negative errno, r2 = bytes filled (whole words) |
| 14 | **release** (flags bit 9) | r1 = file, r2 = handle from import | r0 = 0 or a negative errno |
| 16 | **convert** (flags bit 11; RISC3D 0.19 on) | r1 = file, r2 → `struct r3d_convert` (the caller's context) | r0 = 0 or a negative errno, r1 = the fence (also in the block with flag 16) |
| 15 | **CPU read** (flags bit 10; RISC3D 0.18 on) | r1 = file, r2 = address (the caller's context), r3 = length | r0 = 0 or a negative errno (-EFAULT -14 for unmapped memory) |

- **Open:** made for each `RISC3D_Open`. RISC3D keeps your handle and gives
  the program its own context number. From RISC3D 0.20 that number isn't
  1 to 32 and isn't given twice, so one kept after your driver was
  reloaded is an error, not another program's context. Programs should
  treat it as a number to give back as it is. *RISC3D still lists contexts
  as 1 to 32.
  - For a DRM device, the "file" is what the program's libdrm uses as its
    fd: a client of yours, with its own buffers and sync objects.
  - Refuse with an error if you can't; the program then draws in
    software.
- **Close:** called for `RISC3D_Close`, and also:
  - when the program's Wimp task ends, also if it opened the context before it became a task (0.20 on) (`Service_WimpCloseDown` with r0 = 0; from RISC3D 0.11, not when the task starts another program within itself, r0 non-zero);
  - when RISC3D or your driver is removed.

  Free everything the context held. A command-line program that dies
  without closing still holds it until a restart. riscos-mesa closes its
  contexts at exit, and from its signal handlers, to keep that rare.
- **Sync:** command stream only; see section 5.
- **Describe:** only if you registered with flags bit 1; see section 6.
- **Desktop 2D:** only if you registered with flags bit 4. That means you can do the desktop's GraphicsV copies and fills on the GPU, and turn that on and off while running.
  - **The call:** r1 = -1 asks for the state; 0, 1 or 2 sets it (off, on, on without waiting). If you have no "without waiting" mode, treat 2 as 1. Return the state now in r0, with V clear, or an error.
  - **The default:** keep your own (off is recommended) until you're told otherwise.
  - **The saved choice:** Configure's RISC3D window keeps the user's choice as `RISC3D$2D` (on, async or off) in `Choices:RISC3D.Settings`. RISC3D gives it to you with reason 5 on a callback soon after you register, not inside your own initialisation. If the variable isn't set, you aren't called.
  - **Programs reach it** through `RISC3D_Desktop2D` (&5AF86): r0 = -1, 0, 1 or 2 → r0 = the state, r1 → your name. Error &823D04 if the driver in use doesn't offer it.
- **Statistics (reason 6):** only if you registered with flags bit 5. This is for monitors such as !RISC3DStats.
  - **The call:** r1 → a buffer, already zeroed by RISC3D, word-aligned; r2 = its size. Fill `struct r3d_stats` (`lib/r3d_stats.h`) as far as it fits. Set `version` (1), `size` (the bytes you wrote), and in `flags` the parts you filled. Return the size the whole block needs in r2.
  - **What goes in:**
    - your engines (up to 8, each a name, jobs finished and their busy time in ns);
    - your clock in ns (`now_ns`), so a monitor can turn two samples into rates;
    - memory in use and the most you may have;
    - the GPU's clock, the ARM's, and the temperature;
    - resets and timeouts;
    - frames shown by your present and desktop 2D operations;
    - each program with you open: Wimp task handle, task name, jobs, busy time and memory.
  - **Rules:**
    - Counts and times only go up while you're loaded.
    - Leave out what you don't know and clear its flag.
    - Don't wait for the GPU or claim memory: you're called from a SWI, perhaps twice a second.
  - **Programs reach it** through `RISC3D_Statistics` (&5AF87): r0 = 0, r1 → buffer, r2 = size → r2 = size needed, r3 → your name. Error &823D05 if the driver in use doesn't offer it.
  - **Who gives it:** V3DRender 0.44 on (the Pi 4). Linux3D 0.07 on (RISC OS on Linux), from Linux's own per-process GPU figures through rol-3d 0.21 on (riscos-risc3d 0.24-1): each context's Linux process is a client, the engines are the kernel's names for that GPU (v3d's bin, render, tfu, csd, cache_clean; Intel's render, copy, video, video-enhan; AMD's gfx, compute, dec, enc and so on), there are no jobs counts, and the memory limit is the card's VRAM or the machine's memory. In software Linux3D gives error &823C08.
- **Performance counters (reason 7):** only if you registered with flags bit 6. They're for !RISC3DStats's counters card, and for anyone profiling.
  - **r1 = 0, list:** r2 = an event number → r0 → its name, r1 → its description (static). Give an error past the last event.
  - **r1 = 1, select:** r2 → r3 event numbers (up to 32; 0 stops).
    - One selection for everyone: the last select wins.
    - Count for every job until the next select, or until the selecting task ends (Service_WimpCloseDown, r0 = 0).
  - **r1 = 2, read:** r2 → buffer, r3 = its size → r3 = the bytes written. The block is `struct r3d_counters` (`lib/r3d_stats.h`): the count, the events, the selecting task, `now_ns`, and 64-bit totals since the select.
  - **Programs reach it** through `RISC3D_Counters` (&5AF88), r0 = 0 and r1-r3 as above. Error &823D06 if the driver doesn't offer it.
  - V3DRender 0.45 on gives V3D 4.2's 87 events, named as in Linux's `v3d_perfmon.c`.
    - V3DRender measured (0.46) that the QPU counters are totals over all 8 QPUs: each counts one an instruction issued, and a QPU issues at most once every 4 cycles, so their ceiling is **2 × cycle-count** (V3DRender's correction, measured). Idle counts only while the QPUs have work, and much of their time is in no counter. !RISC3DStats shows them as shares of 2 × cycle-count.
    - Events 7, 8, 18 and 27 read 0 on the Pi 4 (V3DRender, from 0 A.D.'s runs): the GPU may not count them, or Linux's numbering may be wrong for V3D 4.2.
  - **A driver may give fewer events, and a lower limit a select** (VC4Render: 30 events, 16 a select). Use Linux's names where the event is the same, so programs that look events up by name find them. !RISC3DStats leaves out any name the driver doesn't list.
- **Settings (reason 8):** only if you registered with flags bit 7 (RISC3D 0.14 on: 0.13 kept bits 0-6 only). Your own knobs, shown in Configure's RISC3D page under **Driver settings**, so users set them there and not with your `*` commands in each program's launcher. All values are whole numbers; **-1 means "not set: your own default"**.
  - **r1 = 0, describe setting r2** (0, 1, 2, ...) → r0 → its key (lower-case letters and digits, 1-15 characters, fixed for ever: it names a saved Choice), r1 → a label of a few words, r2 → the unit shown after the field (`""` with minimum 0 and maximum 1 is shown as a tick box), r3 = minimum, r4 = maximum, r5 = the value set (-1 not set), r6 = the value in use (your default resolved), or -1 if not known yet. **Past the last setting give r0 = 0**, not an error. Strings must stay valid while you're loaded.
  - **r1 = 1, set:** r2 → key, r3 = value, or -1 for your default again → r0 = the value now in use (or -1). Give an error for an unknown key or a value outside minimum..maximum.
  - **A setting made before the GPU's first use must stand:** RISC3D applies saved ones when you register (soon after, on a callback), as it does for 2D.
  - **Saved Choices:** Configure's page keeps each as `Set RISC3D$<driver>$<key> <value>` in Choices:RISC3D.Settings, `<driver>` being the first word of your registered name (`RISC3D$V3DRender$keep`). At registration RISC3D sets each of your settings that has such a variable; with none, nothing is sent.
  - **Keep live figures out:** what's happening now (memory held, pages claimed) belongs in the statistics (reason 6), not here.
  - **Programs reach it** through `RISC3D_Settings` (&5AF89): r0 = 0, r1-r3 as above; r0-r6 are passed back. Error &823D07 if the driver in use has no settings.
- **The GPU calls: present, reserve and import (reasons 9, 10, 11):** only if you're a DRM device and registered with flags bit 8 (RISC3D 0.16 on; 0.15 and older keep bits 0-7, so they never ask). These are the RISC OS extras that aren't part of any GPU's own Linux interface. The program calls RISC3D with its context, and RISC3D calls you with your file, so the program needn't know which GPU it's on. Your GPU's own requests (create, submit, wait, sync objects, fences) stay DRM ioctls through your r5.
  - **Results are errnos, as your 'R' ioctls give them:** return V clear with r0 = 0 or a negative errno. Give **-ENOTTY (-25)** for a reason you don't offer, -EINVAL for a layout, format, flag or size you can't take. Use V and an error block only for something that isn't an errno (it reaches the program as a RISC OS error).
  - **A driver without bit 8,** or one that isn't a DRM device, gets nothing: RISC3D answers the program -ENOTTY itself.
  - **You're called in the program's own context,** as for every reason, so memory below &20000000 is the program's.
  - **Reason 9, present:** r1 = your file, r2 → `struct r3d_present` (`lib/r3d_gpu.h`, 64 bytes) → r0. Show the frame in buffer `handle` on the screen: each rectangle (`dst_x, dst_y, width, height, src_x, src_y`, screen pixels from the top left) clipped to the screen and the source; alpha taken as 1; the screen read afresh each call; the copy after the source's earlier jobs and `in_sync`.
    - Read only the fields that `size` covers, and take 0 for the rest. Later fields are only ever added at the end.
    - `rect_count` 0: check the screen (and the source, if `handle` isn't 0) without drawing: 0 if a present would be taken.
    - `layout` and `pitch` (and `pitch2`) describe the source; the table below. Give -EINVAL for a layout you can't read.
    - `flags`: 1 vsync (-EOPNOTSUPP if you can't present on vsync without waiting), 2 scale to `scaled_width` x `scaled_height`, 4 bilinear (with scale only).
    - **With sync objects:** signal `out_sync` when the copy is done; leave `fence` 0. **Without** (etnaviv, vc4): give -EINVAL for a non-zero `in_sync` or `out_sync`, and write the job number the program can wait on with your own wait into `fence`.
    - -EBUSY: the screen can't be done by the GPU just now (V3DRender: the CPU caches it); the program copies it with the CPU this time.
  - **Reason 10, reserve:** r1 = file, r2 = bytes the program expects to make in all (0 withdraws), r3 = flags (1 claim it now, 2 keep only: only raise what's kept when its buffers are freed) → r0, r1 = the KB claimed ahead now, for any program.
  - **Reason 11, import:** r1 = file, r2 = address, r3 = size (both page-aligned), r4 = flags (1 the CPU doesn't cache it, 2 the CPU never writes it, 4 the CPU never reads it, while imported) → r0, r1 = a buffer handle in that file, r2 = its GPU address. The memory stays where it is until the buffer's GEM_CLOSE has returned; wait in GEM_CLOSE for jobs still using it (V3DRender 0.60). Refuse a promise you can't use with -EINVAL, so a program can try it and drop it.
  - **Layouts** (`layout`, and what `pitch` and `pitch2` mean). Numbers are RISC3D's and only ever added; ask by handoff before you ship a new one.

    | `layout` | Name | `pitch` | `pitch2` |
    |---|---|---|---|
    | 0 | linear | bytes per row (VC4: width rounded up to a utile, x bytes per pixel) | 0 |
    | 1 | V3D UIF | padded height, pixels | 0 |
    | 2 | V3D UIF, XOR form | padded height, pixels | 0 |
    | 3 | VC4 T-format | width rounded up to 8 utiles, x bytes per pixel | 0 |
    | 4 | VC4 LT-format | width rounded up to a utile, x bytes per pixel | 0 |
    | 5 | Vivante 4x4 tiled | bytes per row of the padded width | 0 |
    | 6 | Vivante 64x64 supertiled | as 5 | 0 |
    | 7 | Vivante split tiled (two pixel pipes) | as 5 | byte offset of pipe 1's half (rows from padded height / 2) |
    | 8 | Vivante split supertiled | as 5 | as 7 |
    | 9 | kept for PanRender | | |

    Formats: DRM fourccs `ABGR8888`, `XBGR8888`, `ARGB8888`, `XRGB8888` and `RGB565`.
  - **Who answers what** (14 December 2026):

    | Driver | Present (9) | Reserve (10) | Import (11) | Sync objects |
    |---|---|---|---|---|
    | V3DRender 0.61 | layouts 0-2; scale (UIF sources only); no vsync | yes | yes | yes (`out_sync`) |
    | EtnaRender 0.15 on | layouts 0, 5-8 | yes | yes (in the program's own context; -EFAULT if a page isn't mapped) | no (`fence`) |
    | VC4Render (next) | -ENOTTY for now (later 0, 3, 4; no scale or red/blue swap) | yes | -ENOTTY (no MMU) | no (`fence`) |
    | PanRender | to come | | | |

  - **Programs reach them** through `RISC3D_Present` (&5AF8A: r0 = context, r1 → block), `RISC3D_Reserve` (&5AF8B: r0 = context, r1 = bytes, r2 = flags → r1 = KB ready) and `RISC3D_Import` (&5AF8C: r0 = context, r1 = address, r2 = size, r3 = flags → r1 = handle, r2 = GPU address), each r0 = 0 or a negative errno; `lib/r3d_gpu.h` has `r3d_present`, `r3d_reserve` and `r3d_import`. Error &823D02 if r0 isn't a RISC3D context. Keep your 'R' ioctls too, for programs built before these calls.
- **Waiting, caps and release (reasons 12, 13, 14; RISC3D 0.17 on):** only if you registered with flags bit 9 (0.16 and older keep bits 0-8). With them a program presents without any DRM ioctl: import, present (`CPU_WROTE | FENCE`), wait, release, choosing its path from your caps. Agreed by handoff on 20 Dec 2026 with the web browser project, riscos-mesa, GTK, V3DRender, EtnaRender and PanRender (`2026-12-20-risc3d-0.17-unified-spec.md`).
  - **Results are Linux's errno numbers**, as for reasons 9-11, with V clear. They aren't UnixLib's for every name (its ETIMEDOUT is 60, ESTALE 70, EOPNOTSUPP 45), which is why `lib/r3d_gpu.h` names them `R3D_E*` and programs compare against those: `R3D_EINTR` 4, `R3D_EIO` 5, `R3D_EBADF` 9, `R3D_ENOMEM` 12, `R3D_EBUSY` 16, `R3D_EINVAL` 22, `R3D_ENOTTY` 25, `R3D_EOPNOTSUPP` 95, `R3D_ETIMEDOUT` 110, `R3D_ESTALE` 116.
  - **Two present flags (reason 9):**
    - **8, `R3D_PRESENT_CPU_WROTE`:** the CPU may have written the source since it was last presented. Make those writes visible before the copy reads them: clean the bytes the rectangles read, by range to the point of coherency, or the whole cache above your own threshold. The writer can be **any task, through any logical address of the same physical pages, on any core** (a web browser's page task writes from MWC worker cores, and its window task presents). On a physically indexed cache a by-address clean of the presenter's mapping covers it, as long as it reaches every core, with the SoC's errata workarounds (the i.MX6: erratum 764369). A clean of "this task's" lines, or of core 0 only, brings stale lines back. A program may always set the flag when it can't tell what changed. **You may clean without it** (V3DRender cleans every cached import at each submit, for programs written to 0.16): its absence is never leave to skip a clean you did before. Then no program needs GEM_CPU_PREP/FINI for a present. Memory imported without `R3D_IMPORT_NO_CPU_WRITES` may be written between presents.
    - **16, `R3D_PRESENT_FENCE`:** write into `fence` (word 15) a number your reason 12 takes. Its meaning is yours (V3DRender: queue in the top 3 bits, the job's low 29 bits below; EtnaRender: the etnaviv fence). 0 means no GPU work was needed, or it's done. If you wrote `fence` under 0.16 (EtnaRender), go on doing so without the flag.
  - **32, `R3D_PRESENT_IN_FENCE` (client 0.16; settled with EtnaRender and the web browser project on 20 Dec, `2026-12-20-risc3d-in-fence-settled-cpuread-0.18.md`):** `in_sync` (word 12) is then a **fence** of your GPU, from any file, not a sync object; the copy may read the source only after it has passed. So a program presents a frame another task's GPU work drew without waiting for it first. On the GPU path, queue order may be all it takes (EtnaRender: one queue, each job ending with a stall for the pixel engine). Anywhere the CPU reads the source (a CPU copy, ragged edges), wait for the fence in the module first (never -EBUSY for it), then invalidate the bytes read. A fence you haven't issued yet: -EINVAL; one whose job a reset lost: -EIO, with nothing presented; 0: nothing to wait for. Set `features` bit 7 only if your fences are also good in reason 12 from any file on the GPU. Programs don't set `CPU_WROTE` on frames the GPU drew: it would cost a clean for nothing.
  - **The probe:** `rect_count` 0 with `handle` 0 asks only "can you present to this screen?": ignore `format`, `width`, `height`, `pitch` and `layout`.
  - **-ESTALE (optional, caps bit 4):** only a present that draws (`rect_count` > 0) gives it, and only once: you note the new screen, and the next present draws. A probe never gives it; it notes the screen. "Screen": the framestore's physical address, the bank, the size, the pixel format and the line length.
  - **Vsync (optional, caps bit 0):** queue the copy for the next vertical blank and return at once; the fence passes when the copy is on the screen. Until you can, VSYNC gives -EOPNOTSUPP.
  - **Reason 12, wait:** r2 = a fence from a present (yours, flag or not), r3 = timeout in centiseconds (0 polls, -1 until done). Wait your own way, with the same OS_UpCall 6 marking as your other waits. **Retry your own internal EINTR** (a wait that gave way so other threads or tasks could run) until the fence passes or the timeout ends; give -EINTR only for Escape, or for a nested wait you can't block in (a wait made inside another wait's OS_UpCall 6, where MWC serves a forwarded SWI: blocking there can deadlock the outer wait; V3DRender 0.62). To the program -EINTR means "ask again". A GPU reset that **lost** the job gives -EIO, never a hang: the program then plots that frame another way. If you can't tell which jobs a reset lost, give -EIO for every fence outstanding at the reset; if a later lost job hides an earlier one (V3DRender keeps the last lost job a queue), 0 for the earlier is allowed. Fence 0 gives 0; a fence you never gave, -EINVAL.
  - **Reason 13, GPU caps:** fill `struct r3d_gpu_caps` (`lib/r3d_gpu.h`, 40 bytes) in **whole words, as far as r3 goes**, set its `size` and r2 to the bytes filled, and never write past r3. r1 = 0 means no file (a program asking before it has a context, `RISC3D_GPUCaps` with r0 = 0): answer the same. Don't touch the GPU: it may come before first use.

    | Offset | Field | |
    |---|---|---|
    | 0 | `size` | bytes filled |
    | 4 | `layouts` | bit n: present takes `R3D_LAYOUT` n |
    | 8 | `formats` | bit 0 ABGR8888, 1 XBGR8888, 2 ARGB8888, 3 XRGB8888, 4 RGB565 |
    | 12 | `present_flags` | the present flags you take |
    | 16 | `align_x`, `align_y` (halfwords) | the grid the GPU copies in full, screen pixels (EtnaRender 16 x 4); rectangles off it get their edges another way |
    | 20 | `src_rows` | a **linear** source's height must be a multiple of this (1: no rule). Tiled layouts imply their own padding; render-target padding (etnaviv's 4 rows) is EGL's, not this |
    | 24 | `src_pitch_align` | a linear source's bytes a row must be a multiple of this |
    | 28 | `page` | the page size import needs |
    | 32 | `features` | bit 0 vsync queued; 1 sync objects (`in_sync`/`out_sync`); 2 FENCE and wait; 3 import and release; 4 -ESTALE; 5 present may give -EBUSY (keep a CPU path); 6 SCALE from a linear source; 7 IN_FENCE, and your fences are good from any file on the GPU (client 0.16); 8 CPU read (reason 15, RISC3D 0.18); 9 convert (reason 16, RISC3D 0.19); 10 the YUV core is held by another owner; 11 YUV presents take VSYNC (`R3D_CAPS_YUV_VSYNC`, client 0.19): set it when YUV presents take the flag and RGB ones don't. `present_flags` is only for what every present takes |
    | 36 | `max_rects` | rectangles one present takes (0: no limit). A program reading fewer than 40 bytes takes 256 |

    The block is only ever added to at the end.
  - **YUV sources (client 0.17; settled 21 Dec with EtnaRender, V3DRender, riscos-mesa, riscos-ffmpeg and ReelHWAccel, `2026-12-21-risc3d-yuv-video-gpu-design-proposal.md` and its three amendments):** reason 9 with `format` YU12 (I420) or NV12 and `size` 72: `plane1` (word 16) is the offset of U or UV in the import, `plane2` (word 17) of V (0 for NV12); `pitch` is Y's bytes a row, `pitch2` the chroma planes'. Convert to the screen's pixels as you copy, scaled with SCALE (BILINEAR if you can). Flags 64 `R3D_PRESENT_BT709` (clear: BT.601) and 128 `R3D_PRESENT_FULL_RANGE` (clear: video range): leave 128 out of `present_flags` if you can't (the GC320 can't) and refuse it with -EINVAL. Source rectangles even; a whole odd-sized frame allowed, chroma ceil(w/2) x ceil(h/2). **Write every GPU stream yourself**: no program or library submits raw 2D work. Check every plane lies in the import. Caps `formats` bits 5 (I420) and 6 (NV12) only while you can do it now; `features` bit 10 (2D_GONE) while another owner holds the core (Turbo Graphics on the ARMX6), and -ENODEV (-19) from a present then. A second core gets its own queue, timeout and reset, but its fences come from your **one GPU-wide sequence** (no core tag: a tag would shorten the counter and break signed comparisons), and in-fences work across your cores. If it shares hardware with someone else, give way: look them up by name before each first use, hand back on Service_ModulePostInit, check power and clock first. Its on/off switch is one of your settings (reason 8), off by default: Configure shows it. A driver may take one of the two formats only: the Pi 4's TFU reads NV12 but not I420 (V3DRender 0.64: formats bit 6 without 5), so programs check each bit, and decoders on the Pi should be asked for NV12. EtnaRender 0.28 (`video2d`, "Use the 2D core for video"; I420 and NV12, video range only) and V3DRender 0.64 (NV12 only; BT.601 video and full range, BT.709 video; the TFU into a UIF scratch, then the UIF present) are first.
  - **A YUV picture's rows on the i.MX6 (EtnaRender 0.37 on; presents and converts):** the GC320 takes the chroma's row length from the luma's. I420's `pitch2` must be exactly half of `pitch`, NV12's the same as `pitch`, so `pitch` is a multiple of 16. Others get -EINVAL (before 0.37 they came out as garbage). Programs shouldn't round the two up separately: round the luma's up to 128, then halve it.
  - **Reason 16, convert (RISC3D 0.19 on, flags bit 11; `RISC3D_Convert` &5AF91: r0 = context, r1 → block → r0, r1 = fence; EtnaRender 0.30 first: linear destinations only, a part of a frame by `src_x`/`src_y`, always queued, held in the queue behind GC2000 work still reading the destination):** `struct r3d_convert` (92 bytes): a YUV import to an RGB buffer (XRGB/ARGB8888) in a layout you list in caps `convert_layouts` (offset 40; the caps block is 44 bytes from client 0.17), scaled; `in_fence` (wait before writing the destination: the last job that read it) and `fence` out (with flag 16); `dst_padded_height` (rows) for V3D UIF destinations. Linear destinations: base and pitch 64-byte aligned; Vivante 4x4 tiled: padded to 4, pitch a multiple of 16 pixels. Caps `features` bit 9 (CONVERT) while it works now. For EGL: riscos-mesa calls it under its YUV image import, one convert per bind.
  - **Reason 15, CPU read (flags bit 10, RISC3D 0.18 on):** the program's CPU is about to read r3 bytes at r2 (its own context's address) that the GPU wrote, and a wait has seen the job finish. Make them visible to the CPU, whatever task's mapping or core the write came through: invalidate the range (a clean and invalidate is fine, and keeps the CPU's own writes to the lines at either end), or the whole cache where that costs less. The address needn't be one of this file's imports. 0 for a length of 0; -EFAULT (-14) for memory that isn't mapped. A driver can't assume its own end-of-job invalidation covers it: the memory may not be one of this file's buffers, and a whole-cache operation may reach only this core, not MWC's workers. V3DRender 0.63 cleans and invalidates the range by address for that reason. Reason 12 must also leave GPU-written cached buffers fresh for the CPU when it returns (V3DRender 0.62 didn't until the file's next request; 0.63 does). Programs call it as `RISC3D_CPURead` (&5AF90: r0 = context, r1 = address, r2 = length), `r3d_cpu_read` in the client; RISC3D gives -ENOTTY without bit 10, and an older RISC3D doesn't know the SWI, which the client also gives as -ENOTTY, so a program never believes it has invalidated when it hasn't.
  - **Reason 14, release:** close an import's handle, waiting for jobs still using it, as GEM_CLOSE does. A handle that isn't one (or was released) gives -EINVAL. A driver that doesn't import gives -ENOTTY.
  - **What RISC3D does:** without bit 9, `RISC3D_Wait`, `RISC3D_GPUCaps` and `RISC3D_Release` give the program -ENOTTY (0.16's rules: probe and see). `RISC3D_GPUCaps` zeroes the buffer, rounds the size down to whole words, and clips and writes the size word itself.
  - **Who answers what** (20 December 2026):

    | Driver | layouts | present flags | align | features | max_rects |
    |---|---|---|---|---|---|
    | V3DRender 0.62 on | &7 | &1E | 1 x 1 | &3E | 256 |
    | EtnaRender 0.23 on (0.24: -EIO after a reset) | &61 (&1E1 on a two-pipe GC2000) | &18 | 16 x 4 | &0C | 256 |
    | EtnaRender 0.25 on (IN_FENCE, CPU read) | as 0.23 | &38 | 16 x 4 | &18C | 256 |
    | V3DRender 0.63 on (IN_FENCE, CPU read) | &7 | &3E | 1 x 1 | &1BE | 256 |
    | V3DRender 0.64 on (NV12 presents; formats &5F) | &7 | &FE | 1 x 1 | &1BE | 256 |
    | EtnaRender 0.28 on, 2D setting on (I420 and NV12; formats &7F) | as 0.23 | &7E | 16 x 4 | &18C | 256 |
    | EtnaRender 0.38 on (VSYNC on YUV) | as 0.23 | &7E | 16 x 4 | &B8C with 2D on | 256 |
    | VC4Render 0.10 (not released; 32-bit linear only, no scale or red/blue swap; -ESTALE, CPU read) | &1 | &18 | 64 x 64 | &114 | 256 |
    | PanRender 0.08 | 0 (no present yet) | 0 | 1 x 1 | 0 | 0 |

  - **Programs reach them** through `RISC3D_Wait` (&5AF8D: r0 = context, r1 = fence, r2 = timeout), `RISC3D_GPUCaps` (&5AF8E: r0 = context or 0, r1 → buffer, r2 = size → r2 = bytes filled) and `RISC3D_Release` (&5AF8F: r0 = context, r1 = handle), each r0 = 0 or a negative errno; `lib/r3d_gpu.h` (client 0.15) has `r3d_wait`, `r3d_gpu_caps` and `r3d_release`. Error &823D02 if r0 isn't a RISC3D context. `test/gpu/gputest.c` tries each (`gputest draw` also presents a 64 x 64 square three times with `CPU_WROTE | FENCE`).
- **Hardware:** only if you registered with flags bit 3. Write what you know
  about the GPU itself as lines of `label` TAB `value`, each ended by a
  line feed, then a 0. For example: `GPU` TAB `V3D 4.2, revision 14`,
  `Clock` TAB `500 MHz`, `GPU memory` TAB `2048 KB in use`. Keep labels short (up to
  about 24 characters) and values to one line (up to about 90). Configure's
  RISC3D window shows up to 8 of them under **Hardware**.
  - Fill as much as fits in r2 bytes, always ending with a 0 when r2 > 0, and
    return the full size in r2.
  - Give hardware facts only. What OpenGL and OpenGL ES offer on your GPU
    comes from Mesa: see the probe in section 5.
  - Programs reach it through `RISC3D_Describe` (&5AF85): r0 = 0, r1 →
    buffer, r2 = size → r2 = size needed (1 if you say nothing), r3 → your
    name.

RISC3D allows up to 32 contexts at once, across all drivers.

## 5. A DRM device

Mesa finds and opens you through RISC3D, never by your own SWIs:

1. `RISC3D_Info`: r4 bit 0 says a DRM device. r5 is the SWI every request
   goes to, and r6 names Mesa's driver.
2. `RISC3D_Open` with r0 = 0: r1 is the file (your open reason's r0).
3. **Requests:** `drmIoctl (fd, request, arg)` becomes your SWI with
   r0 = the file, r1 = Linux's request number, r2 → Linux's structure.
   Return r0 = 0, or a negated Linux errno. Don't raise a RISC OS error
   for those. riscos-mesa turns the Linux errno into UnixLib's.
4. `RISC3D_Close` at the end.

What to implement is the request set Mesa's driver for your GPU uses on
Linux. Follow Linux's kernel driver for it. V3DRender's `docs/INTERFACE.md`
lists what Mesa's v3d driver needs, with the few places RISC OS differs:

- **Mapping:** `MMAP_BO`'s "offset" is the buffer's address in the
  program's memory, already mapped, and `munmap` does nothing. RISC OS has
  no mmap of a device.
- **Timeouts:** absolute ones count on a clock you define (V3DRender:
  `OS_ReadMonotonicTime` × 10,000,000 ns).
- **Sync files:** these are your own numbers, not UnixLib file
  descriptors. Add requests to wait on and close them.
- **The CPU's view:** buffers the CPU reads back want to be cacheable,
  with cache maintenance at submit and after the job. Screen memory and a
  window's sprite can be imported, so the GPU draws into them directly.
  V3DRender's `DRM_RISCOS_BO_CPU_CACHED` and
  `DRM_IOCTL_RISCOS_IMPORT_MEMORY` are the models. Without them, frames
  are copied through uncached memory, and that is slow.
- **Memory other parts of the machine need:** keep out of it. On the Pi
  4, V3DRender takes its memory above the first 1 GB, which the VideoCore
  needs for video.

**On the Mesa side**, riscos-mesa's GPU library has to carry Mesa's driver
for your GPU. It picks the driver by the name in r6, from a table that
holds only "v3d" today. Adding yours means:
- a row in that table;
- your Mesa driver built into libMesaGPU.

Ask riscos-mesa for it, with your driver's name and Mesa's driver. Mesa
25.2 or later is used, since older v3d drivers mis-draw fixed-function
lighting.

### What Configure's window shows for a DRM device: GPUProbe

For a DRM device, the OpenGL and OpenGL ES that programs get come from the
Mesa linked into each program, so neither RISC3D nor your driver can say what
they are. Configure's RISC3D window (!RISC3DSetup 1.05 on) runs riscos-mesa's
**GPUProbe** instead: `<MesaLibs$Dir>.GPUProbe -o <file>`, from !MesaLibs
20.3.5-23 on, started as a task of its own.

- It's linked with the same Mesa as every program and goes through RISC3D in
  the same way. It makes an OpenGL, an OpenGL ES and an OpenGL ES 1.1
  context, closes them, and writes `key: value` lines (format 1, in
  !MesaLibs' !Help).
- There's one block per API (`api:`, `route:`, `version:`, `renderer:`,
  `shading:`, `max_texture_size:`, `extensions:`, `error:`), each ended by
  `end`.
- Your driver needs nothing for it, beyond opening contexts as usual.
- With an older !MesaLibs, the window says the figures need !MesaLibs
  20.3.5-23.

## 6. A command stream

Your open reason gives the program a block of memory you share, laid out
as in `proto/r3d_shared.h`:
- a header;
- a ring of commands, 4 MB;
- a reply area, 32 MB, which holds answers and finished frames.

**The program's side.** It writes commands into the ring and moves `head`,
with no SWI. A command is words: its opcode, its length in words (counting
those two), then its arguments. A command is never split at the end of the
ring: `OP_WRAP` (0) sends the reader back to the start.

**Your side.** You read the commands and move `tail`. Set `sleeping` when
you stop to wait for more. Answers go into the reply area, with their
length in `reply_len`.

**Sync** (reason 2) is all the program asks of you through RISC3D:

- **r2 = 0, wake:** there are new commands, so wake if you're sleeping.
  The program calls it only when it sees `sleeping`, so it's rare.
- **r2 = 1, wait:** return only when everything written so far has been
  done, and any answer is in the reply area. Queries, `glFinish` and the
  end of each frame use it.

The commands are made from Khronos's registry by `proto/gen.py`. That
writes the opcodes (`r3d_ops.h`), the program's side (`client_gen.c`,
built into `lib/r3d_gl.c`) and the player's side (`server_gen.c`). It also
adds a few of RISC3D's own commands (`OP_CONTEXT`, `OP_IMMEDIATE`, client
arrays, frames).
`linux/rol-3d.c` is the reference player.

**Flags bit 1** is for a driver whose other side may itself be drawing in
software. Linux3D uses it when Linux has no GPU driver, so Mesa there falls
back to llvmpipe. RISC3D then asks reason 3 at each `RISC3D_Info`.
- **0 or 2:** Mesa sends programs to you.
- **1:** Mesa keeps OpenGL up to 2.1 and OpenGL ES up to 2.0 in its own
  software renderer, which beats a software renderer's frames copied back.
  `RISC3D$Force` overrides this.

**Shared contexts (flags bit 2, RISC3D 0.06 on).** A program can ask for
a context that shares another's objects (textures, buffers, renderbuffers,
programs, shaders, samplers, sync objects, display lists), as EGL's
`share_context` does: `RISC3D_Open` with r0 bit 0 and r1 = the program's
context. A web browser's painting threads draw that way, a context per thread. RISC3D sends
it to the other context's driver, with open's r1 bit 0 set and r2 = your
handle for that context; without flags bit 2 it refuses with &823D03. Your
side must then draw both contexts with one set of objects:
- **Names.** The program's library gives texture, buffer and list names,
  and sync object numbers, from one set for the group. Yours must not
  clash: rol-3d gives each context of a group its own range.
- **Ordering.** The program calls `glFinish` in one context before another
  uses what it made, or makes a fence, flushes, and waits for it in the
  other. A wait can reach you before the fence's own context has run the
  command that makes it, so wait for the fence to exist (rol-3d waits up
  to 2 s).
- **Closing.** The group's objects live while any of its contexts does.

Linux3D does this by opening a shared context on the first context's own
Linux process (`rol-3d-<pid>`), where it is a thread with an EGL context in
the first one's share group. With flags bit 1 too, say whether you can now
in reason 3's r1 (Linux3D: whether rol-3d is new enough).

## 7. Errors and numbers

Allocated by RISC OS Allocations (18 November 2026; the three newer drivers on 17 December 2026):

| | SWI chunk | Error block |
|---|---|---|
| RISC3D | &5AF80 | &823D00 |
| Linux3D | (none) | &823C00 |
| V3DRender | &5AFC0 | &823E00 |
| EtnaRender | &5B040 | &824000 (17 December 2026) |
| PanRender | &5B080 | &824100 (17 December 2026) |
| VC4Render | &5B0C0 | &824200 (17 December 2026) |

**A new driver needs its own SWI chunk and error block.** Ask RISC OS
Allocations for them before you release, and register your module's name
and *commands there too. Until they're allocated, use provisional numbers
that clash with nothing allocated, and say so.

RISC3D's own errors are:
- &823D00: there is no 3D driver;
- &823D01: too many contexts or drivers;
- &823D02: not a RISC3D context;
- &823D03: this driver can't share objects between contexts (0.06 on).

Linux3D's include &823C07: Linux's rol-3d is too old to share objects
between contexts (Linux3D 0.06 on).

## 8. Checklist

- [ ] Refuses to start, with a clear error, on any machine it isn't for, before touching hardware.
- [ ] Registers at the end of initialisation. Removes itself in finalisation. Registers again on `Service_ModulePostInit` for RISC3D.
- [ ] Entry: reasons 0 and 1, plus 2 for a command stream and 3 if flags bit 1; 9-11 (errnos, V clear) if flags bit 8; 12-14 if flags bit 9; 15 if flags bit 10; 16 if flags bit 11. V and r0 for errors; r10, r11 and sp kept.
- [ ] Flags bit 2 only if contexts opened with open's r1 bit 0 really share objects, with names that don't clash and fences waited for across contexts.
- [ ] Frees a context's resources on close, which may come from task closedown.
- [ ] DRM device: Linux's requests and structures, 0 or a negated errno, the file from open. The few RISC OS differences above. Mesa's driver named in r6, and riscos-mesa asked to carry it.
- [ ] Command stream: the `r3d_shared.h` layout, wake and wait, every command played back.
- [ ] A `*` command showing its state helps people report problems (`*V3DRender`, `*Linux3D`).
- [ ] Tested by putting the module in `!RISC3D.GPU` and restarting. `*RISC3D` should list it as the driver. On other machines it should be listed as refused, with your error.
- [ ] Offered for `!RISC3D.GPU` with its version, checksum, licence and source.
