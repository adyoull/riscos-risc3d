# Changelog

## Release 0.51 (31 Dec 2026): !RISC3D 0.20-6: RISC3D 0.20, Linux3D 0.09, V3DRender 0.69, EtnaRender 0.40, !RISC3DSetup 1.16, client 0.19

Only Linux3D changes from 0.50, so nothing changes on native RISC OS.

- **Linux3D 0.09** (RISC OS on Linux), in place of 0.06: the memory a context shares with rol-3d is a dynamic area ("Linux3D context N") backed by rol-3d's file (OS_DynamicArea 29), and the file stays open.
  - **Why:** it was mapped with Linux's mmap alone and its file closed. MWC's worker cores are another Linux process, which finds RISC OS's memory through its maps and open files, so they never had it. A web browser that drew from a worker core aborted at its first page (31 Dec, on a Pi 4).
  - **Closing** puts the area's own file back before removing it. Removing it with rol-3d's would have truncated memory the renderer was using, and counted free pages RISC OS never took.
  - **ROMs before 5.31-34** (areas without files): mapped as before. `*Linux3D` says so.
  - It also has 0.07's and 0.08's GPU figures for !RISC3DStats, with rol-3d 0.21 or later.
- **New test:** `test/module/l3darea.py`, the built module on a model of the ROM's areas, files, free memory and map changes (28 checks), in build.sh.
- **DRIVER-GUIDE:** VC4Render 0.10's row.
- **sharetest:** `sharetest mwc` puts its second thread on an MWC worker core.
- **Tested on a Pi 4 with RISC OS on Linux (31 Dec, 11:16; ROM 5.31-62, MWC 1.35), in memory:**
  - `sharetest mwc` with the installed 0.06: the worker's thread aborts at once ("no dynamic area found").
  - With 0.09: passes, 7 runs of it, 4 of them side by side. No faults, and no more of MWC's "private memory refused". `sharetest` on core 0 and r3dtest pass too.
  - !RISC3DStats shows the clock, temperature, memory limit and a program's name. Its engines and a program's memory read 0, but the programs ran for under a second. To be looked at with a longer one.
  - The installed 0.06 was put back.

## Release 0.50 (28 Dec 2026): !RISC3D 0.20-5: RISC3D 0.20, V3DRender 0.69, EtnaRender 0.40, !RISC3DSetup 1.16, client 0.19

RISC3D 0.20, !RISC3DSetup 1.16 and client 0.19 are as in 0.49. Only the drivers change.

- **V3DRender 0.69** (md5 433b0faa…), in place of 0.66:
  - the driver could be left thinking it was inside a desktop drawing call, and then refused every new buffer and stopped the desktop's 2D until it was reloaded (0.56 to 0.66; fixed in 0.67);
  - a page move RISC OS never finishes no longer holds the GPU (0.68);
  - big buffers get 1 MB page table entries again: about 4% off a 2048 x 2048 filled frame where they were missing (0.69).
- **EtnaRender 0.40** (md5 cee259a0…), in place of 0.39:
  - memory programs give the GPU to draw in (RISC3D_Import) no longer counts against the 256 MB for buffers; a web browser with several tabs ran out and showed black pages;
  - a page move RISC OS never finishes no longer holds the GPU;
  - closing an import waits for both GPU cores' work on it.
- **Tested (28 Dec), with MWC 1.27 and riscos-mesa 20.3.5-38 (Mesa 26.1.8):** `gputest draw` and GPUProbe passed on the Pi 4 (13:21, V3DRender 0.69) and the ARMX6 (13:29, EtnaRender 0.40). No timeouts, resets or faults. Both machines have 0.20-5's drivers and licence note installed.

## Release 0.49 (24 Dec 2026): !RISC3D 0.20-4: RISC3D 0.20, V3DRender 0.66, EtnaRender 0.39, !RISC3DSetup 1.16, client 0.19

- **EtnaRender 0.39** (md5 ca14042f…), in place of 0.37:
  - large cached buffers drawn or read on MWC's worker cores are right; 0.37 showed wrong pixels (0.38);
  - with MWC 1.18 or 1.19, presenting a whole 1920 x 1080 cached frame costs about 7 ms more for that. With MWC 1.20 it takes 4.3 ms, as before (0.39);
  - `*EtnaRender hang` keeps a hung job for study (0.38);
  - caps features bit 11: YUV presents take VSYNC (0.38).
- **Client 0.19:** `R3D_CAPS_YUV_VSYNC` (features bit 11). Nothing else has changed.
- **DRIVER-GUIDE:** features bits 9 to 11 in the table.
- **gputest:** a YUV present with VSYNC, where bit 11 is set.
- RISC3D itself is 0.20, unchanged from 0.48, and so is everything a Pi uses.
- **Tested on the ARMX6 (24 Dec, 22:04), with MWC 1.20:** `gputest draw` passed: features &B8C, I420 and NV12 presents with VSYNC, convert with a worst error of 1. GPUProbe got OpenGL 2.1, OpenGL ES 2.0 and 1.1. No timeouts, resets or faults. 0.20-4 is installed there.
- **Test build 0.20-3** (not published) had EtnaRender 0.38. It passed the same tests with MWC 1.18 (24 Dec, 16:16).

## Release 0.48 (22 Dec 2026): !RISC3D 0.20-2: RISC3D 0.20, V3DRender 0.66, EtnaRender 0.37, !RISC3DSetup 1.16, client 0.18, riscos-risc3d 0.25-1 (rol-3d 0.22)

The fixes from the code and performance review of 22 December (B1 to B12, B14, B15 and P1; B13 and P2 to P5 are left).

- **RISC3D 0.20:**
  - **Context numbers are never given twice** (B4): the slot in the low 6 bits, a count above, started from the clock. An old number after a driver or RISC3D is reloaded gives "Not a RISC3D context". Before, it could be another program's. `*RISC3D` still lists 1 to 32.
  - **A context opened before Wimp_Initialise** (B5) becomes its task's at its next call, and goes with it. Command-line programs that crash outside the desktop still leave theirs.
  - **The slot is taken before the driver is called** (B7), so an open inside an open can't share it. A driver that goes during an open gives an error.
  - **The last driver registered is the one given** (B8), as the guide says. Before, it was the one in the highest slot. The same driver registering twice is one driver.
  - **The drivers folder scan stops** if it gets no further (B9).
  - **RISC3D refuses to go** while a program is inside RISC3D_Wait (B11): error &823D08.
  - Comments put right (B15).
  - A call of a frame costs RISC3D 95 to 112 instructions, from 71 to 85.
- **rol-3d 0.22** (riscos-risc3d 0.25-1):
  - deleting the bound framebuffer goes back to the window's (B1);
  - binding one side to 0 leaves the other's draw and read buffers (B2);
  - a swap, a new surface and an overlay frame keep the read binding (B3);
  - a read buffer of GL_NONE on framebuffer 0 no longer loses the frame (found by the new test);
  - a frame's memory isn't cleared before it's read into (P1): 1.4 to 2 ms a frame at 1080p on the build machine.
- **Client 0.18:**
  - all 32 contexts are closed at exit, not 16 (B6);
  - the first overlapped frame after a change of size is the new one (B12);
  - `r3d_gpu.h`: a driver's RISC OS error is `-R3D_EIO`, not `-R3D_ENOTTY` (B14).
- **!RISC3DSetup 1.16:** no longer closes contexts after GPUProbe (B10). Mesa's GPU library has closed its own at exit since 20.3.5-23.
- **V3DRender 0.66** (md5 41e07112…), in place of 0.64: NV12 pictures narrower than their pitch (0.65); frames drawn on another MWC core reach the screen whole; presents clean only what they show; its own review's fixes.
- **EtnaRender 0.37** (md5 2f4aee6d…), in place of 0.30: YUV presents right at any x, prompt waits, VSYNC on YUV presents, -EIO for lost pictures (0.35); YUV rows the GC320 can't read are refused with -EINVAL, where they came out as garbage; 3D 40 to 60% faster than 0.30 in gpu-glbench.
- **DRIVER-GUIDE:** the i.MX6's rule for a YUV picture's rows.
- **Test kit 0.20-1** (not published) had V3DRender 0.65 and EtnaRender 0.35. 0.20-2 differs only in the drivers and Licences.
- **New tests:** `test/module/moduletest.py` runs the built module in an ARM emulator with made-up drivers (in build.sh, if Python has unicorn); `test/rol/fbtest.sh` checks rol-3d's framebuffers and overlapped frames in OpenGL and OpenGL ES.
- **Tested:**
  - **Build machine:** both new tests pass, and fail on the old code. r3dtest, gl1test, estest, gl3test, targettest and sharetest give the same output as with 0.47's code.
  - **Configure's page on the Pi 4** with 0.20: right in every group, 0 contexts open afterwards.
  - **Pi 4 (22 Dec, 12:02), kit 0.20-1, RISC3D 0.20 + V3DRender 0.65, in memory:** every `gputest draw` check passed (caps &5F / &FE / &1BE, NV12, IN_FENCE, CPU read). GPUProbe got OpenGL 2.1, OpenGL ES 3.1 and 1.1, and left no context open. The installed 0.19 and 0.64 were put back: 2D on, 0 MMU errors.
  - **Pi 4 (22 Dec, 13:10), kit 0.20-2's RISC3D 0.20 + V3DRender 0.66:** `gputest draw` and GPUProbe passed as before; no resets, timeouts or MMU errors, 2D on.
  - **ARMX6 (22 Dec, 13:27), RISC3D 0.20 + EtnaRender 0.37:** `gputest draw` passed: caps 44 bytes, formats &7F, features &38C; I420 and NV12 presents; IN_FENCE; convert with a worst error of 1. GPUProbe got OpenGL 2.1, OpenGL ES 2.0 and 1.1. No resets, timeouts or faults.
  - **Installed from 0.20-2 on both machines.** The old copies are in `$.Test.R048bak` on each.
  - **Not run on RISC OS on Linux yet:** rol-3d 0.22.

## Release 0.47 (21 Dec 2026): !RISC3D 0.19-1: RISC3D 0.19 (no-wait presents, CPU read, YUV video, convert), V3DRender 0.64, EtnaRender 0.30, client 0.17-1

The first release published since 0.46. It includes the test builds 0.18-1 to 0.19-1, which were never published. The kit, RISC3D-0.19-1.zip, is 0.19-1's as tested (md5 7d7b2079…).

- **What's in it:**
  - **No-wait presents:** a present can wait on the GPU for another task's drawing (IN_FENCE), and `RISC3D_CPURead` makes GPU-written frames safe for the CPU to read.
  - **YUV video:** decoders' I420/NV12 frames can be presented straight to the screen, converted and scaled by the GPU. That's the GC320 on the ARMX6, and the TFU on the Pi 4 (NV12).
  - **Convert:** `RISC3D_Convert` converts a frame into an RGB buffer for GL.
- **Settled by handoff** with EtnaRender, V3DRender, riscos-mesa, riscos-ffmpeg, ReelHWAccel and the web browser project.
- **On the ARMX6,** the 2D core is used only when Configure's driver setting "Use the 2D core for video" is on. It's off by default.
- **Installed from the kit on both machines (21 Dec):**
  - **Pi 4 (15:27), RISC3D 0.19 + V3DRender 0.64:** `gputest draw` passed: caps &5F / &FE / &1BE, NV12 present, IN_FENCE, CPU read. Desktop 2D stayed on, with 0 MMU errors.
  - **ARMX6 (14:08), RISC3D 0.19 + EtnaRender 0.30:** `gputest draw` passed: caps 44 bytes, features &38C; I420 and NV12 presents; convert with a worst error of 1; full range and a tiled destination refused.
  - **The old `!RISC3D` folders** are kept in `$.Test.R047bak` on each machine.


### Test build !RISC3D 0.19-1 (21 Dec 2026, not published): RISC3D 0.19 (RISC3D_Convert), EtnaRender 0.30, client 0.17-1

- **RISC3D 0.19:** `RISC3D_Convert` (&5AF91: r0 context, r1 → `struct r3d_convert` → r0 = 0 or -errno, r1 = fence), driver reason 16, flags bit 11 (RISC3D keeps bits 0-11). `RISC3D_Info` r0 = 19. A YUV frame is converted and scaled into an RGB buffer, for GL to sample, by GPU work the driver writes itself. This is the last RISC3D step of the agreed YUV design.
- **EtnaRender 0.30** (md5 c62caee7…), in place of 0.28:
  - reason 16 on the GC320: linear destinations; parts of a frame; always queued; `in_fence`;
  - no CPU waits between its two cores: work from either core waits in the other's queue and is released from its interrupt.
  - Its kit 31 passed on the ARMX6, the real 1080p VPU frame included.
- **Client 0.17-1:** `r3d_convert` also takes the fence from r1.
- **gputest:** with caps CONVERT, `draw` converts the 64 x 64 I420 ramp into a linear XRGB8888 buffer, waits, CPU-reads it, and checks the pixels (within 4). It also has a layout outside `convert_layouts` refused.
- **README and DRIVER-GUIDE:** RISC3D_Convert and reason 16.

### Test build !RISC3D 0.18-4 (21 Dec 2026, not published): V3DRender 0.64, gputest with NV12

- **gputest:** the YUV present check uses whichever of I420 and NV12 the caps offer, or both. V3DRender 0.64 takes NV12 only, because the Pi 4's TFU can't read I420.
- **DRIVER-GUIDE:**
  - a driver may take NV12 without I420, so programs check each format bit, and decoders on the Pi should be asked for NV12;
  - who-answers rows for V3DRender 0.64 (formats &5F, present flags &FE) and EtnaRender 0.28 (formats &7F, present flags &7E).
- **Tested on the Pi 4 (21 Dec, 13:08), RISC3D 0.18 + V3DRender 0.64:** every `gputest draw` check passed.
  - Caps: formats &5F, present flags &FE.
  - NV12 at BT.601: fence &20000006, waited to 0. BT.709 scaled to 96 x 48, bilinear: 0.
  - IN_FENCE across contexts and CPURead: as before.
  - Release 0.46's RISC3D 0.17 and V3DRender 0.62 were loaded back, with 2D on and 0 MMU errors.
- **V3DRender 0.64** (md5 8ee41bad…) passed its own YUVTest on the Pi with RISC3D 0.17: a 1080p NV12 frame within 1 of the CPU's conversion, at 6 ms a frame. CPURead now gives -EFAULT. It's in GPU in place of 0.63.

### Test build !RISC3D 0.18-3 (21 Dec 2026, not published): EtnaRender 0.28, client 0.17 (YUV video)

- **EtnaRender 0.28** (md5 b650b06c…), in place of 0.25. It brings the i.MX6's GC320 2D core into play for YUV video, as settled by handoff with EtnaRender, V3DRender, riscos-mesa, riscos-ffmpeg and ReelHWAccel (`2026-12-21-risc3d-yuv-video-gpu-design-proposal.md` and its amendments). The owner gave the go.
  - **RISC3D_Present with an I420 or NV12 source** converts and scales it straight onto the screen. BT.601 or BT.709, video range only, bilinear scaling.
  - **The GC320 has its own queue and interrupt (42),** with one fence sequence across both cores and in-fences either way.
  - **It gives way to Turbo Graphics.**
  - **Setting `video2d`,** "Use the 2D core for video", is off by default. It's shown in Configure's RISC3D page under the driver's settings.
  - **EtnaRender's kit 28** passed on the ARMX6: a 720p conversion takes 6.4 ms.
- **Client 0.17:**
  - `struct r3d_present_yuv` (72 bytes); `R3D_FMT_I420`, `R3D_FMT_NV12` and the other fourccs; `R3D_PRESENT_BT709`, `R3D_PRESENT_FULL_RANGE`;
  - `struct r3d_gpu_caps` grows to 44 bytes (`convert_layouts`); `R3D_CAPS_FMT_I420`/`NV12`, `R3D_CAPS_CONVERT`, `R3D_CAPS_2D_GONE`; `R3D_ENODEV`;
  - `struct r3d_convert` (92 bytes, with `in_fence` and `dst_padded_height`) and `r3d_convert()`, for RISC3D 0.19's `RISC3D_Convert` (&5AF91). Until then it gives -ENOTTY.
  - `R3D_LAYOUT_SAND128` (10) is reserved.
- **DRIVER-GUIDE:** YUV sources, and reason 16, convert (RISC3D 0.19, flags bit 11).
- **gputest:** with caps formats bit 5, `draw` also presents a 64 x 64 I420 frame (BT.601, then BT.709 scaled to 96 x 48) and checks full range is refused where it isn't offered.
- **RISC3D module:** unchanged (0.18).

### Test build !RISC3D 0.18-2 (21 Dec 2026, not published): V3DRender 0.63

- **V3DRender 0.63** (md5 555f4ba4…), in place of 0.62:
  - IN_FENCE, with every job of the present depending on the fence on the GPU;
  - fences GPU-wide; a fence from the future gives -EINVAL;
  - reason 15 by address, reaching every core;
  - caps: present flags &3E, features &1BE.
  - **A fix:** RISC3D_Wait now leaves GPU-written cached buffers fresh for the CPU when it returns (0.62 did that only at the file's next request).
- **On the Pi 4, RISC3D 0.18 + V3DRender 0.63 (21 Dec, 04:25):** `gputest draw` passed every check.
  - IN_FENCE: &20000004 presented from the second context gave 0, and its fence waited to 0.
  - The cross-context wait gave 0; a future fence gave -22.
  - CPURead gave 0.
  - Release 0.46's RISC3D 0.17 and V3DRender 0.62 were loaded back afterwards, with 2D on.
- **DRIVER-GUIDE:**
  - reason 15 can't lean on end-of-job invalidation;
  - reason 12 must leave cached buffers fresh;
  - V3DRender 0.63's row in the who-answers table.

### Test build !RISC3D 0.18-1 (20 Dec 2026, not published): RISC3D 0.18 (CPURead), EtnaRender 0.25 (IN_FENCE), client 0.16

- **What it's for:** a program can present a frame that another task's GPU work drew without waiting for that work first, and the CPU can read GPU-written frames safely afterwards. The web browser project's handoff on BBC News scrolling found its compositor waiting about 60 ms a frame for the GPU before sending each frame on. Settled with EtnaRender in `2026-12-20-risc3d-in-fence-settled-cpuread-0.18.md`.
- **RISC3D 0.18:** `RISC3D_CPURead` (&5AF90: r0 context, r1 address, r2 length), driver reason 15, flags bit 10. RISC3D keeps bits 0-10. `RISC3D_Info` r0 = 18. The call makes bytes the GPU wrote visible to the CPU, after a wait has seen the job finish. It's a new SWI, not a Wait flag, because RISC3D 0.17 would drop a flag silently: a program would then believe it had invalidated when it hadn't.
- **Client 0.16:**
  - `R3D_PRESENT_IN_FENCE` (32): `in_sync` carries a fence of this GPU, from any context, and the copy reads the source only after it has passed. The block stays 64 bytes, so RISC3D 0.17 passes it through too.
  - `R3D_CAPS_IN_FENCE` (bit 7) and `R3D_CAPS_CPU_READ` (bit 8);
  - `r3d_cpu_read`; `R3D_EFAULT`;
  - a note not to set CPU_WROTE on frames the GPU drew.
- **EtnaRender 0.25** (md5 0aa19a7a…), in place of 0.24: IN_FENCE (on the GPU path by queue order alone), reason 15, caps features &18C. Its kit 25 passed on the ARMX6, including an in-fence test modelled on the browser's flow.
- **DRIVER-GUIDE:** IN_FENCE, reason 15, caps bits 7 and 8, and EtnaRender 0.25's row.
- **gputest:**
  - CPURead: 16 KB, 0 bytes, a bad context;
  - with caps bit 7, `draw` also presents from a second context with the first context's fence as its in-fence and no wait between, waits on the first context's fence from the second, and has a fence not yet issued refused.
- **Tested (20 Dec, 23:50):**
  - **ARMX6, RISC3D 0.18 + EtnaRender 0.25:** every check passed.
    - Caps: present flags &38, features &18C.
    - CPURead: 0.
    - IN_FENCE across contexts: fence &36E presented from the second context gave 0, and its own fence waited to 0.
    - The cross-context wait: 0. A future fence: -22.
  - **Pi 4, RISC3D 0.18 + V3DRender 0.62 (no bit 10):** CPURead gave -25, the IN_FENCE part was skipped, and everything else passed.
  - **On both machines,** RISC3D 0.17 from `!RISC3D` was loaded back afterwards.

## Release 0.46 (20 Dec 2026): !RISC3D 0.17-2: RISC3D 0.17 (wait, GPU caps, release), V3DRender 0.62, EtnaRender 0.24, client 0.15-1

The first release published since 0.45. It includes the test builds 0.17-1 and 0.17-2, which were never published. The kit, RISC3D-0.17-2.zip, is 0.17-2's as tested (md5 6a61db87…).

- **What it's for:** a program can now show its frames on the screen through RISC3D alone, on either GPU. It uses Import, Present (`CPU_WROTE | FENCE`), Wait and Release, and chooses its path from GPUCaps, with no DRM ioctl and no code for a particular GPU.
  - The web browser project's present passed through these calls on the ARMX6: 52 fps, with 0 busy, stale or lost frames.
  - GDK (riscos-gtk) and riscos-mesa have built against client 0.15/0.15-1.
- **gputest:** `draw` asks the Wimp to redraw the screen when it finishes, so the square it presents straight to the screen doesn't stay there (seen on both machines after the 0.17 tests). gputest isn't in the kit.
- **Not in the kit:** Linux3D 0.08 (source only below; the kit keeps 0.06 until ROL has run it).
- **Installed and tested from the kit (20 Dec, 21:05–21:08):**
  - **ARMX6, with EtnaRender 0.24:** `gputest draw` passed every check, the fences waited to 0, and the screen was redrawn after.
  - **Pi 4, with V3DRender 0.62:** the same, with caps &7 / &1E / 1 x 1 / features &3E / max_rects 256. Desktop 2D stayed on.
  - **The machines now run 0.46.** The old !RISC3D folders are kept in `$.Test.R046bak`.

### Test build !RISC3D 0.17-2 (20 Dec 2026, not published): V3DRender 0.62 and EtnaRender 0.24, client 0.15-1

- **V3DRender 0.62** (md5 012ea57a…), in place of 0.61. It answers RISC3D 0.17's reasons 12-14 (flags 1017). Caps: layouts &7, present flags &1E, 1 x 1, features &3E, max_rects 256.
  - **On the Pi 4, with RISC3D 0.17 (V3DRender's run, 20 Dec):** every `gputest` check passed. `gputest draw` gave fences &2000000D-&2000000F, each waited to 0, with the square on the screen; then release gave 0, and release again -22.
  - **V3DRender's kit 64** passed with RISC3D 0.16.
- **EtnaRender 0.24** (md5 2631514f…), in place of 0.23:
  - RISC3D_Wait gives -EIO for a job lost in a reset (tested in its simulator and emulator, not yet on the hardware);
  - a present's clean is planned from costs measured at load (rows, a span or the whole cache), with one DSB for the lot. That's the web browser's measurement: 0.23's row-by-row clean of big rectangles cost 6.3 ms a frame, against 2.7 ms for the whole cache.
  - RISC3D's ARMX6 run of 0.17 (below) was made with 0.24 in RAM. Its kit 24 passed: Check 22, PClean 19, Extras 23.
- **DRIVER-GUIDE:**
  - -EINTR from a wait also covers a nested wait the driver can't block in (inside another wait's OS_UpCall 6, where MWC serves a forwarded SWI; V3DRender 0.62), so to programs it means "ask again";
  - after a reset, 0 is allowed for an earlier lost job that a later one hides;
  - the who-answers table has V3DRender 0.62's values.
- **Client 0.15-1:** comments only. R3D_EINTR's note is as above. `lib/r3d_gl.c` and other public text no longer name particular browsers or their drawing libraries (riscos-mesa's reminder); README, !Help, DRIVER-GUIDE, the kits' notes, rol-3d and CHANGELOG are reworded the same way.

### Test build !RISC3D 0.17-1 (20 Dec 2026, not published): RISC3D 0.17, client 0.15, EtnaRender 0.23

- **RISC3D 0.17: a program presents through RISC3D alone,** with no DRM ioctl and no knowledge of the GPU (the web browser project's handoff of 20 Dec; the spec agreed with it, riscos-mesa, GTK, V3DRender, EtnaRender and PanRender in `2026-12-20-risc3d-0.17-unified-spec.md`).
  - **Three SWIs:**
    - `RISC3D_Wait` &5AF8D (r0 context, r1 fence, r2 timeout in cs);
    - `RISC3D_GPUCaps` &5AF8E (r0 context or 0, r1 → buffer, r2 size → r2 bytes filled);
    - `RISC3D_Release` &5AF8F (r0 context, r1 handle from Import).
  - **Driver reasons** 12, 13 and 14, for drivers registered with flags bit 9 (RISC3D keeps bits 0-9 now). Without bit 9 the three SWIs give -ENOTTY. GPUCaps zeroes the buffer, keeps to whole words, and sets the block's size word itself.
  - `RISC3D_Info` r0 = 17.
- **Client 0.15** (`RISC3D-client-0.15.tgz`):
  - **`lib/r3d_gpu.h`:**
    - `r3d_wait`, `r3d_gpu_caps` and `r3d_release`;
    - `struct r3d_gpu_caps` (40 bytes) and its `R3D_CAPS_*` bits;
    - present flags `R3D_PRESENT_CPU_WROTE` (8) and `R3D_PRESENT_FENCE` (16).
  - **Error numbers:** Linux's, named `R3D_EINTR` … `R3D_ESTALE`. The wrappers return them, so programs needn't compare against UnixLib's `<errno.h>`, whose ETIMEDOUT, ESTALE and EOPNOTSUPP differ (riscos-mesa's point).
  - **`libRISC3D.a`** is built with riscos-crossdev 1.16.
- **DRIVER-GUIDE:** reasons 12-14, and:
  - CPU_WROTE: the writer can be any task, through any mapping, on any core;
  - FENCE; the screen-only probe; -ESTALE once, for drawing presents only; queued vsync;
  - EINTR retried inside the driver; -EIO for a job lost in a reset;
  - the caps block, and who answers what.
- **EtnaRender 0.23** (md5 181ca00f…), in place of 0.22. It does 0.17's reasons 12-14 and CPU_WROTE/FENCE, and 'R' 4 CLEAN_SRC for the web browser. Kit 23 passed on the ARMX6: Check 22/22, PClean 16/16, Extras 23/23.
- **Rebuilt with riscos-crossdev 1.16 (UnixLib 5.0.3.14),** so bumped: !RISC3DSetup 1.15 and !RISC3DStats 0.14, with no source change. !RISC3D's !Boot and !Run ensure RISC3D 0.17.
- **gputest:** the new calls, a short caps buffer, a bad handle and a bad context. `gputest draw` imports a 64 x 64 buffer, presents it three times with CPU_WROTE | FENCE (changing it in between), waits on each fence, and releases it twice.
- **Tested (20 Dec):**
  - **ARMX6, RISC3D 0.17 with EtnaRender 0.24 in RAM:** every check passed.
    - Caps: 40 bytes, layouts &1E1, flags &18, 16 x 4, features &0C, max_rects 256. The same with no context; 8 bytes into a 10-byte buffer, with the next word untouched.
    - Wait on fence 0: 0.
    - The three presents gave fences &421-&423; each wait returned 0, and the last colour (magenta) was on the screen.
    - Release: 0. Again: -22.
  - **Pi 4, RISC3D 0.17 with V3DRender 0.61 (no bit 9):** the 0.16 calls gave 0, the new ones -ENOTTY, and a bad context -9. `draw` was skipped, as it should be.
  - **On both machines,** RISC3D 0.16 was put back afterwards.
- **Waiting for:** V3DRender 0.62, to test the new calls on the Pi.

- **RISC OS Allocations (17 Dec 2026):** EtnaRender &5B040 / &824000, PanRender &5B080 / &824100, VC4Render &5B0C0 / &824200. Also reserved: their module names and *commands, RISC3D's AppNames RISC3DSetup and RISC3DStats, and its ScrapDirs RISC3DPrbO, RISC3DProb and RISC3DSet. DRIVER-GUIDE's section 7 lists them. The drivers have been asked to move to the allocated numbers; README's "provisional" note for EtnaRender goes when its version that does arrives.

- **Linux3D 0.08** (15 Dec 2026), from ROL's first GPU test of 0.07 on the owner's Pi 4 under RISC OS on Linux.
  - **What passed:** rol-3d 0.21 and Linux3D 0.07 gave real figures (500 MHz, 37–41 °C, 1840 MB).
  - **The fault:** as soon as ClassiCube had a context, `RISC3D_Statistics` aborted inside Linux3D. The program names came from SWI &42681, which is TaskManager_EnumerateTasks, not TaskNameFromHandle (&42680). Its next-entry value was copied as a name.
  - **The fix:** the number is now &42680, and l3dtest checks it. Its stub had answered whatever number the module used, so it couldn't see the mistake (22 checks now).
  - ROL also saw the desktop stop afterwards. Nothing in Linux3D or RISC3D keeps state across reason 6 (the socket is closed before the reply is read), so that's to be looked at again once 0.08 runs.
- **!RISC3DStats 0.13:** the driver's name has room for 63 characters. Before, 32 cut "Linux3D (Linux's graphics driver)" short in the title and the driver box.

- **Linux3D 0.07 and rol-3d 0.21 (riscos-risc3d 0.24-1): GPU figures on RISC OS on Linux,** at the owner's request, so !RISC3DStats and the stats panel in games work there too. Linux3D registers for statistics (flags bit 5) and answers reason 6 from rol-3d's new "rol-3d-stats" socket. rol-3d's main process (root) reads each context process's DRM fdinfo (engine time, memory; render-node files only, each DRM client once), the GPU's clock (devfreq, i915, amdgpu, or the Pi 5's firmware), temperature (hwmon, else thermal zone 0) and memory limit (VRAM, else MemTotal). Ended contexts' time stays in the totals, which never go backwards. Each process is a client, named by the RISC OS task that opened its first context. In software Linux3D returns error &823C08 (the panel says "Drawn in software"); an older rol-3d gives &823C09.
- **Tests:** `test/rol/statstest.c` (25 checks: v3d, Intel, AMD and devfreq trees; an ended process; a restarted count; a long engine name; a stranger's pid) and `test/rol/l3dtest.c` (21 checks: Linux3D's reason 6 against canned answers, sizes, errors). Not yet run on ROL.
- **Linux3D:** rol-3d's error text was copied from 3 bytes past the end of its buffer (found by the host build).
- Counters (reason 7) on ROL would need Mesa's performance-monitor extension in each context: not done.

## After 0.43 (14 Dec 2026): screenshots of the ARMX6 (documents only)

- **Two pictures** in `docs/images/`, taken on the owner's ARMX6 at 21:51:
  - ClassiCube drawn by the GC2000, with Configure's RISC3D page and RISC3D Stats (`risc3d-armx6-classicube-gc2000-1280.jpg`);
  - SolveSpace, whose Property Browser gives the renderer as Vivante GC2000 rev 5108 (`risc3d-armx6-solvespace-gc2000-1280.jpg`).
- **Where they're used:** README's "Where it runs" shows the first. The 0.43 release notes show both, for the GitHub release's text (`gh release edit`), and they also list SolveSpace among the programs that run.
- **No change to any program or package,** and no new tag.

## Release 0.45 (17 Dec 2026): !RISC3D 0.16-6: EtnaRender 0.22 on its allocated numbers, !RISC3DStats 0.13

The first release published since 0.43. It includes the test build 0.16-5 (prepared as 0.44), which was never published.

- **EtnaRender 0.22** (md5 23934215…), in place of 0.20:
  - new pages are cleaned by address only (no whole-cache cleans);
  - `*EtnaRender claimclean on|off`;
  - `*EtnaRender gpuclock 1|2|4|8` (full by default; 2 halves the GPU's clock, for an ARMX6 whose supply browns out under GPU-heavy work).
  - The SWIs (&5B040) and errors (&824000) are as 0.20's.
  - **Kit 21 passed on the owner's ARMX6** (22:49–22:53): Check 22/22; Coherence 12/12 (1,533 MB checked, 0 words wrong); Extras 23/23; 0 timeouts, resets, MMU faults or bus errors.

### Test build !RISC3D 0.16-5 (17 Dec 2026, not published): EtnaRender 0.20 on its allocated numbers, !RISC3DStats 0.13

- **EtnaRender 0.20** (md5 5c0bedbf…) is on the SWI chunk &5B040 and error block &824000 that RISC OS Allocations gave on 17 Dec. Its ioctl SWI, which programs get from RISC3D_Info, is now &5B043.
  - Each error keeps its place in the block. The two settings errors now have numbers of their own (&824010, &824011).
  - The rest is as 0.19 (cache errata fixes).
  - Kit 19 passed on the owner's ARMX6 (13:33–13:36): Check 22/22, Extras 23/23. `*RISC3D` gave "ioctl SWI &5B043".
  - Programs see no change: they take the SWI from RISC3D_Info.
- **README** no longer calls EtnaRender's numbers provisional.
- **!RISC3DStats 0.13:** room for a 63-character driver name. "Linux3D (Linux's graphics driver)" was cut short at 32; ROL's test on the Pi 4 found it, and it was checked there on 15 Dec.
- **Unchanged:**
  - RISC3D 0.16, V3DRender 0.61, !RISC3DSetup 1.14 and client 0.14-1;
  - **Linux3D stays 0.06.** 0.08 no longer aborts, but gives no GPU figures yet on the Pi 4 under RISC OS on Linux (ROL is looking at the Linux side).
- **Not in it:**
  - **PanRender 0.03:** allocated, and its kit passed on a Pinebook Pro and a Rock Pi 4. It waits for two things:
    - a refusal under RISC OS on Linux. Under ROL, Linux3D can refuse when rol-3d isn't installed, and RISC3D would then try PanRender. On a non-Pi A72/A53 with no platform name, its checks would let it touch the hardware.
    - its source repository being public.
  - **VC4Render 0.08:** allocated, but not yet run on a Pi 2 or 3.

## Release 0.43 (14 Dec 2026): !RISC3D 0.16-4: RISC3D 0.16 (the GPU calls), EtnaRender 0.17 (the i.MX6), V3DRender 0.61, !RISC3DStats 0.12, client 0.14-1

The first release published since 0.39. It includes the test builds 0.16-1 to 0.16-3 (13 and 14 Dec, prepared as 0.40 to 0.42), which were never published and so have no tags of their own.

- **EtnaRender 0.17** (md5 2697a461…), as the owner had installed on his ARMX6 (19:56). It passed all of kit 16 there: Check 22, Speed 22, Extras 23 (24 in a TaskWindow), Present 72, Split 47, HangTest 14.
  - **On the owner's Pi 4** (21:45), `*RMLoad` of 0.17 gave "EtnaRender needs an i.MX6 computer (ARMX6, Wandboard)". It left nothing behind (`*Help EtnaRender`: none), and V3DRender stayed the driver with 0 files and 0 MMU errors.
  - **0.15:** it answers reasons 8, 10 and 11 (settings `keep`, `ahead` and `sleep`; reserve; import), with flags &1E9.
    - Sleeping waits use V3DRender's UpCall 6 mark.
    - Published fences ('R' 6) and GEM_USERPTR.
  - **0.16:** each step of a submit is timed.
  - **0.17:** up to 2 MB of command memory, and the stream is checked in place and copied once.
  - **Configure's RISC3D page** shows its three settings, as for V3DRender. DRIVER-GUIDE's table now says reserve and import are answered.
- **Client 0.14-1: the stats panel counts every frame, also two in one clock tick** (David Sharp, riscos-mesa pull request #8, sent on by riscos-mesa).
  - **The fault:** with a clock in centiseconds (UnixLib before 5.0.3.13, or a C library that reads OS_ReadMonotonicTime), a frame in the same tick as the last wasn't counted. The panel stopped at 100 fps, and read low when frames came in pairs: 40 fps for 60.
  - **Checked:** his test is taken in as `test/hud/fpstest.c` and run by `build.sh`. Before the fix, 6 of its 19 cases fail; after it, all pass. The nanosecond clock is unchanged.

- **EtnaRender 0.14** (md5 40356771…), in the 0.16-3 test build, in place of 0.12:
  - presents no longer wait for the GPU (the ragged edges are staged by the present's own job), so reason 9 returns once the job is queued, and the fence means the whole frame is on the screen;
  - a split 4x4 source (layout 7, 32 bpp) is resolved straight to the screen;
  - no interface change. EtnaRender's kit 13 passed on the ARMX6: Check 22/22, Present 72/72, Split 47/47.
  - **The machine check is 0.12's,** unchanged in 0.13 and 0.14 (compared in its source). 0.12's refusal was checked on the Pi on 13 Dec. A check of 0.14 itself on the Pi on 14 Dec couldn't run, because TestAgent couldn't reach the Pi.


- **EtnaRender in `GPU`** (0.12 in the 0.16-2 test build, 0.14 in this release), the owner's call on 13 Dec. It drives the Vivante GC2000/GC880 in the i.MX6 (R-Comp's ARMX6, the Wandboard), after Linux's etnaviv.
  - **Status:** it runs on the owner's ARMX6 with RISC3D 0.16 and riscos-mesa's etnaviv: ClassiCube, YSFlight, glestest, ioquake3 (with the QVM interpreter).
  - **Since 0.10:** no GPU hangs (the i.MX6's PL310 store buffer: barriers now drain it).
  - **0.12:** a 4x4 tiled frame goes straight to the screen.
  - **What it offers RISC3D:** reasons 4, 6, 7 and 9 (counters for !RISC3DStats; present through `RISC3D_Present`), flags &169.
  - **Earlier versions (0.05–0.09) hang on real programs,** as EtnaRender says, and aren't shipped.
- **Its SWI chunk (&C3D80) and errors (&81D380) are still provisional.** RISC OS Allocations were asked on 12 Dec. When they reply, EtnaRender moves to the numbers given (finding RISC3D_Register by name, as V3DRender did), and programs see no change.
- **It refuses on anything that isn't an i.MX6:** on the owner's Pi 4, `*RMLoad` gave "EtnaRender needs an i.MX6 computer (ARMX6, Wandboard)" and left nothing behind. V3DRender stayed the driver, with 0 files and 0 MMU errors.
  - The other way round, V3DRender has been in the ARMX6's `GPU` folder since 0.39 and refuses there.
  - RISC3D tries the folder in order (EtnaRender, Linux3D, V3DRender) and keeps the first that starts.
- **Licences:** EtnaRender is GPL-2.0-only, as Linux's etnaviv is. Its notice is in `GPU.Licences`, the GPL text in `GPU.GPL-2`, and its source at github.com/adyoull/riscos-etnarender.
- **Also updated:** `!RISC3D.!Help`, `GPU.ReadMe` (which driver is for which machine), and README's "Where it runs".
- **Unchanged:** RISC3D 0.16, V3DRender 0.61, !RISC3DSetup 1.14, !RISC3DStats 0.12 and client 0.14.
- **Not in it:** VC4Render and PanRender (never run on their hardware).

### Test build !RISC3D 0.16-1 (13 Dec 2026, not published): RISC3D 0.16 (the GPU calls), V3DRender 0.61, !RISC3DStats 0.12, client 0.14

- **V3DRender 0.61** (md5 8018077d…) answers reasons 9–11 and registers with flags 505. Its own kit passed on the Pi.
- **!RISC3DStats 0.12:**
  - **Counter sets for the GPU in use,** chosen by RISC3D_Info's DRM name. V3D keeps its four. Vivante (EtnaRender) gets six, as EtnaRender suggested: Load, Pixels, Shaders, Textures, Memory and Geometry. They come with friendly names, and the 8-byte units are shown as bytes.
  - **HI-IDLE_CYCLES is left out:** on the GC2000 it isn't idle time. SH-SHADER_CYCLES says "reads 0 so far" while it does.
  - **The driver is looked at every sample,** so one loaded after the window opened is picked up. That was EtnaRender's report: the window kept 0.05's "no counters" after 0.08 was loaded.
  - **After a driver restart** it says "Counting stopped (the driver was restarted)", not "Another program has chosen the counters", and the buttons are redrawn.
  - **The set buttons wrap** onto a second row if they don't fit.
- **Checked on the owner's Pi** (13 Dec, 18:40; nothing using the GPU; V3DRender 0.61 from `$.Test.V61` and RISC3D 0.16 from `$.Test.R016`, both RMLoaded):
  - gputest in a TaskWindow gave:
    - present, check only: 0;
    - reserve of 0 bytes: 0, with 1024 KB claimed ahead;
    - an unaligned import: -22;
    - a bad context: -9.
  - !RISC3DStats 0.12 showed V3D's sets and counted Shaders. When the installed modules were loaded back, it said counting had stopped because the driver restarted.
  - The installed RISC3D 0.15 and V3DRender 0.59 were loaded back afterwards. Desktop 2D is on (`RISC3D$2D`).
- **Not tried on hardware:**
  - EtnaRender 0.06–0.09 and VC4Render 0.07 answering the reasons through RISC3D 0.16 (their emulators and the ARMX6 checked their side);
  - !RISC3DStats's Vivante sets (no i.MX6 on TestAgent).
- **Unchanged:** EtnaRender and VC4Render stay out of `!RISC3D.GPU` until their SWI chunks are allocated (EtnaRender has now run on the owner's ARMX6; VC4Render hasn't run on a Pi 2 or 3).

#### RISC3D 0.16, the GPU calls

- **RISC3D 0.16: `RISC3D_Present` (&5AF8A), `RISC3D_Reserve` (&5AF8B) and `RISC3D_Import` (&5AF8C).** These are the owner's choice: the RISC OS extras that aren't part of any GPU's own Linux interface become RISC3D's.
  - A program calls them with its RISC3D context, and RISC3D calls the driver behind that context with reasons 9, 10 and 11 and the driver's file.
  - Each driver does them its own way: V3DRender's TFU and render jobs, EtnaRender's resolve engine, VC4Render's own. So EGL needn't know which GPU it's on.
  - **Results** are 0 or a negative errno, as the drivers' 'R' ioctls give them, with V clear.
  - **-ENOTTY** comes from RISC3D itself when the driver isn't a DRM device or didn't register with flags bit 8. RISC3D now keeps flags bits 0–8.
  - **&823D02** if r0 isn't a context.
  - Agreed by handoff on 13 Dec with EtnaRender (who proposed it), V3DRender, VC4Render and riscos-mesa:
    - the 64-byte `struct r3d_present`, word 60 `fence` for drivers without sync objects;
    - layouts 0–8 (linear, V3D UIF and its XOR form, VC4 T and LT, Vivante tiled, supertiled and split), 9 kept for PanRender.
  - RISC3D_Info r0 = 16. !RISC3D's !Boot and !Run RMEnsure RISC3D 0.16.
- **Client library 0.14:** `lib/r3d_gpu.h` (header only): the block, the layouts and flags, and `r3d_present`, `r3d_reserve` and `r3d_import`. On a RISC3D older than 0.16 they give -ENOTTY, from its "SWI not known", so EGL can always try them.
- **DRIVER-GUIDE:**
  - flags bit 8;
  - reasons 9–11 in the table, and a section with the layouts and who answers what (V3DRender 0.61, EtnaRender 0.06, VC4Render 0.07);
  - the checklist line.
- **README:** the three SWIs.
- **gputest** (`test/gpu/gputest.c`), for the Pi: opens a context and tries each call in its harmless form. With V3DRender 0.61 the present check gives 0; with 0.60, -ENOTTY. A bad context gives -EBADF.
- **build.sh in a fresh clone:**
  - only the current release's zip (`RELEASE_ZIP`) is made. Earlier kits stay listed as a record, kept if `out/` has them, and never remade from today's files.
  - It stops if `RELEASE_ZIP` wasn't made.
  - A build from a fresh clone of v0.39 gave the released module byte for byte (md5 93bd605f…).

## Release 0.39 (11 Dec 2026): !RISC3D 0.15-3: RISC3D 0.15, V3DRender 0.60, driver settings, client 0.13-5

The first release published since 0.34. It gathers everything below: the builds 0.13-6 to 0.15-2 were tested on the owner's Pi and given to other projects, but never published, so they have no tags of their own.

- **In the zip:** RISC3D **0.15**, V3DRender **0.60**, !RISC3DSetup **1.14** and !RISC3DStats 0.11, with Linux3D 0.06. Client library **0.13-5**.
- **RISC3D 0.14 and 0.15:**
  - driver settings (`RISC3D_Settings`, &5AF89), shown in Configure's RISC3D page;
  - `*RISC3D` names the DRM device, its ioctl SWI and the driver programs are given.
- **V3DRender 0.50 to 0.60:**
  - memory kept and claimed ahead;
  - sleeping waits, off by default;
  - the page table made even in fragmented memory;
  - 64 MB of address space;
  - published fences;
  - imported memory held until the GPU is done with it.
- **Client 0.13-5:** the stats panel names a driver that gives no figures instead of saying "Drawn in software".
- **The build's position check** now really checks.
- **V3DRender 0.60** (md5 ae3ac513…), at V3DRender's handoff of 5 Dec:
  - closing a file or a GEM_CLOSE of imported memory waits for the GPU jobs still using it (up to 2 s);
  - no RMA claims inside Service_PagesUnsafe;
  - that wait is timed by the CPU's counter, not RISC OS's clock.
  - Its own Pi test (kit 62) passed.
- **"Let other threads run during GPU waits" stays off by default** in this release. Both its conditions are now met (!MesaLibs 20.3.5-27 on 2 Dec, UnixLib 5.0.3.13 on 11 Dec), so a default of on is the owner's decision for a later release.

### Test build !RISC3D 0.15-2 (5 Dec 2026, not published): V3DRender 0.59

- **V3DRender 0.59** (md5 b105dcff…), replacing 0.54. V3DRender asked for each of 0.55 to 0.59 in turn:
  - 0.55: keeps 64 MB of address space, not 256 MB, taken at first use (desktop 2D counts);
  - 0.56: its GPU waits' OS_UpCall 6 is marked (r2 "V3DR") even with `sleep` off; `*V3DRender requests` counts requests by kind;
  - 0.57: how busy the GPU was;
  - 0.58: bin and render overlap counters; a wait inside a wait no longer blocks;
  - 0.59: published fences (`DRM_IOCTL_RISCOS_FENCES`), so a program can see a finished GPU job without a SWI (riscos-mesa's `V3DM$Fences 1`, 28test16). Also a cache fix for imported memory in the application slot, which makes Multicore's `*MWCProbe` safe for every program.
- **`sleep` stays off by default:** !MesaLibs 20.3.5-27 is released, but UnixLib's UpCall 6 handler isn't yet. With it on, a program's GPU waits need !MesaLibs 20.3.5-27 or later.
- **Unchanged:** RISC3D 0.15, !RISC3DSetup 1.14 and !RISC3DStats 0.11. Linux3D stays 0.06 in the zip.
- **Checked on the owner's Pi** (with his OK; nothing using the GPU; 0.58 kept in `$.Test.Before038`):
  - 0.59 loaded from `!RISC3D.GPU` and registered again;
  - desktop 2D came back on (`RISC3D$2D` is set);
  - Configure's page shows V3D 4.2.14.0 on the GPU and "RISC3D 0.15, V3DRender 0.59";
  - 0 MMU errors, timeouts and resets.
- **V3DRender's own Pi test of 0.59** (kit 61) passed, including fences read in user mode for plain and CPU-cached targets.

### Test build !RISC3D 0.15-1 (2 Dec 2026, not published): V3DRender 0.54, `*RISC3D` names the DRM device

- **V3DRender 0.54** (md5 e558b5cb…), at V3DRender's request:
  - 0.52: sleeping waits (OS_UpCall 6, for UnixLib's threads), off by default;
  - 0.53: a poll word per wait (the web browser's GPU-painted scrolling with `sleep on`: 23.9 to 56.9 fps), and reason 8 key `sleep`, which Configure's page 1.14 shows as the tick box "Let other threads run during GPU waits";
  - 0.54: the GPU's page table is made even when no free 4 MB is left, by letting RISC OS move pages in use once, rather than failing. On 2 Dec, after many reloads, that failure sent every program to software for 50 minutes.
- **`sleep` stays off by default,** as V3DRender asks, until a UnixLib with the UpCall 6 handler and !MesaLibs 20.3.5-27 (libdrm asking again after EINTR) are both released. RISC3D sets nothing for it unless the owner ticks the box.
- **RISC3D 0.15: `*RISC3D` shows what `RISC3D_Info` gives programs,** at riscos-mesa's and V3DRender's request: for a DRM device a line "DRM device: v3d, ioctl SWI &5AFC3", and after the drivers "Programs are given: <driver>". It would have ruled out the "stale Info" theory on 2 Dec at a glance. RISC3D_Info r0 = 15. No other change.
- `!RISC3D`'s !Boot and !Run RMEnsure RISC3D 0.15. Linux3D stays 0.06 in the zip. !RISC3DSetup 1.14 and !RISC3DStats 0.11 unchanged.
- **Checked on the owner's Pi** (nothing using the GPU; 0.14's files kept in `$.Test.Before037`): RISC3D 0.15 loaded under V3DRender 0.54, which registered again; `*RISC3D` printed "DRM device: v3d, ioctl SWI &5AFC3" and "Programs are given: V3DRender (the Pi 4's GPU)"; Configure's page showed V3D 4.2.14.0, the three driver settings with "Let other threads run during GPU waits" unticked, and "RISC3D 0.15, V3DRender 0.54".

### Test build !RISC3D 0.14-1 (1 Dec 2026, not published): RISC3D 0.14 (driver settings), V3DRender 0.51, client 0.13-5

- **Checked on the owner's Pi** (RISC3D 0.14 and V3DRender 0.51 loaded from Test, nothing else using the GPU): Configure's page 1.14 shows V3DRender's two settings with their defaults; a saved `RISC3D$V3DRender$keep 48` reached V3DRender when it registered; Set with 16 in "claimed ahead" set it at once and wrote both lines to Choices:RISC3D.Settings; an empty field took it back to the default and out of the file. Afterwards RISC3D 0.13 and V3DRender 0.50 were loaded again and the file deleted.
- **Two fixes found by that test:** RISC3D forgot a driver had been given its settings only at a full restart, so a driver reloaded at the same address (`*RMReInit V3DRender`) didn't get them: now forgotten when it deregisters, as for 2D. And RISC3D_Info still gave version 13 (the page said "RISC3D 0.13").
- **V3DRender 0.51** (md5 a8a7b48b…): reason 8 (`keep`, `ahead`), flags 249; a program's freed memory kept up to its own peak; RESERVE's keep-only flag; free-page claims carry on from the last run.
- `!RISC3D`'s !Boot and !Run RMEnsure RISC3D 0.14. Linux3D stays 0.06 in the zip (0.07 waits for ROL's test).
- **Client library 0.13-5: the stats panel's false "Drawn in software".** It said so whenever RISC3D_Statistics failed, so with a driver that draws on a GPU but gives no figures (Linux3D 0.06, in every released zip; V3DRender before 0.44) it claimed software wrongly: on RISC OS on Linux, and on David Sharp's RoMac. Now "Drawn in software" only with no driver (&823D00, or no RISC3D), a driver drawing in software (RISC3D_Info r4 bit 1; Linux3D 0.07's &823C08) or `r3d_hud_software (1)`; otherwise the driver's name and "driver gives no figures". `hudtest` 29 checks.
- **RISC3D 0.14: driver settings** (`RISC3D_Settings`, &5AF89; driver flags bit 7, entry reason 8), at V3DRender's proposal and the owner's direction that settings belong to RISC3D, not to `*` commands in programs' launchers (dhewm3's launcher was setting `*V3DRender pool 256`, which does nothing with any other driver). A general list of named whole-number settings, not a memory-only call, so each driver can offer its own and RISC3D needn't change. At a driver's registration RISC3D sets each of its settings that has a variable `RISC3D$<driver>$<key>`. RISC3D now keeps flag bits 0-7 (0.13: 0-6). New error &823D07.
- **Configure's RISC3D page 1.14:** a **Driver settings** group with a field (or tick box) for each setting the driver lists, showing its default when not set; Set uses them at once and saves them in Choices:RISC3D.Settings. Checked on the owner's Pi with V3DRender 0.51 (above).
- **The build's position check was checking nothing** (found by EtnaRender, whose framework came from the same place). The second link's `--defsym=__link_base=0x10000` wasn't seen by `module.ld`'s `DEFINED()`, so both links were at 0 and `check-pic.py` compared each image with itself. The second link now uses a copy of `module.ld` that says `. = 0x10000;`, and `check-pic.py` fails if the images are identical or no GOT word moved. Run for real: RISC3D (34 GOT words moved), Linux3D (25) and Linux2D (22) have no absolute addresses outside the GOT, so the modules shipped so far were sound. The modules themselves are unchanged (RISC3D,ffa is byte for byte 0.13-5's).

### Test build !RISC3D 0.13-6 (29 Nov 2026, not published): V3DRender 0.50

- **V3DRender 0.50** (md5 795d1445…): memory claimed ahead and kept between programs (0.48), DRM_IOCTL_RISCOS_RESERVE (0.49), only free pages claimed (0.50). Measured on the owner's Pi by V3DRender. Only V3DRender and its Licences line differ from 0.13-5.
- **Linux3D stays 0.06 in the zip** (`third/Linux3D/Linux3D-0.06,ffa`, 0.34's) until 0.07 has passed ROL's test; 0.07 and riscos-risc3d 0.24-1 below are in the repository, not in this release.

## Release 0.34 (28 Nov 2026): !RISC3D 0.13-5: V3DRender 0.47, client 0.13-4

- **V3DRender 0.47** (md5 a7670c5f…): its INTERFACE notes give the QPU counters' ceiling as 2 × cycle-count; new measuring tools (a test-only triangle grid for `*V3DRender scale draw`, kit modes `V3DJob quads` and `csd` with no-ops). No interface change. Only V3DRender and its Licences line differ from 0.13-4.
- **Client library 0.13-4:** `r3d_hud_software (on)`, at riscos-mesa's request. Their Pi run found the panel naming V3DRender at 0% for a program they'd put in software (`LIBGL_ALWAYS_SOFTWARE`); EGL now tells the panel, and it says "Drawn in software". `test/hud/hudtest.c` 27 checks.
- **riscos-mesa 20.3.5-26test1 calls the panel** in EGL's swap, on the GPU (copied with `pipe->blit`) and in software (drawn, with what was under it put back after). Checked on the owner's Pi: 58 frames a second with and without it.

## Release 0.33 (28 Nov 2026): !RISC3D 0.13-4: V3DRender 0.46, the Stats button, the stats panel in games

- **Configure's RISC3D page 1.13:** the **Stats** button opens !RISC3DStats (shaded until the Filer has seen it), and **Show the stats panel in games** with a corner. Checked on the owner's Pi: the button first opened !RISC3DStats as a folder, because the Filer was given `<RISC3DStats$Dir>` unexpanded; it now passes the path written out, and RISC3D Stats starts.
- **Checked on the owner's Pi** (RISC3D 0.13 and V3DRender 0.46 loaded, nothing else using the GPU): RISC3D Stats 0.11's Shaders set counts GPU cycles (250 M a second idle), shows the line about what the QPUs can issue, and marks the tile-buffer event "not counted" (`docs/images/risc3dstats-0.11-pi4.png`); the panel's test program `hudrun` drew it at 60 frames a second.

- **V3DRender 0.46** (md5 60706d8c…): `*V3DRender counters` takes 32 events (0.45 took 6). Reason 7 unchanged.
- **!RISC3DStats 0.11:** V3DRender corrected its advice: a QPU issues at most once every 4 cycles, so all 8 together issue at most **2 × GPU cycles**, not 8 ×. The Shaders shares now use that, and the line reads "Shares are of what all 8 QPUs can issue (2 x GPU cycles)." (0.10 showed them four times too small: 0 A.D.'s fragment shading is about 52%, not 13%.) On V3DRender, the two events in its sets that read 0 on the Pi 4 (waiting for the scoreboard; zero-coverage quads) say "not counted".
- **!RISC3DStats 0.10:** the Shaders set's QPU figures are shares of 8 QPUs × GPU cycles, with a line saying so. V3DRender measured that the QPU counters are totals over all 8 QPUs, and that much of their time is in no counter, so shares of their own sum overstated them. Without cycle-count (VC4Render has none), they stay shares of the QPU time counted, and the line says that. "Texture reads (quads)" is now "Texture accesses": the counter counts something smaller than quads. `RISC3DStats$Demo` makes up counter figures too.
- **The stats panel (HUD), drawn into programs' own frames** (`lib/r3d_hud.h`, `docs/HUD.md`), at the owner's request: like Reel's stats on the picture, so it shows over full-screen games and never takes a click. Frames a second, frame time, GPU busy and this program's share, memory, clock and temperature, and a 48-second frame-time graph. Turned on in **Configure's RISC3D page** (1.13: *Show the stats panel in games* and a corner, kept in Choices:RISC3D.Settings), or `*Set RISC3D$HUD on` (or a corner), or Ctrl+Shift+H at any time; `off` stops it. Client **0.13-3** shows average frame times where the clock counts centiseconds (UnixLib before 5.0.3.13), as 0.13-2 showed a steady 60 fps as amber. In the client kit **0.13-2** (then 0.13-3), for riscos-mesa's EGL to call before each frame is shown (handoff sent). Tested on the build machine (`test/hud/hudtest.c`, 21 checks); `out/hudrun,ff8` checks it on RISC OS without a game. Its font is DejaVu Sans Mono Bold (`third/dejavu/LICENSE`).
- **DRIVER-GUIDE:** what the QPU counters count, and that a driver may give fewer events and a lower limit a select (VC4Render: 30 and 16). !RISC3DStats already leaves out events a driver doesn't list.
- **!RISC3DSetup 1.13: a Stats button** in Configure's RISC3D page (at the owner's request), beside Refresh, Close and Set. It opens !RISC3DStats with Filer_Run. It's shaded, with help saying why, when `RISC3DStats$Dir` isn't set (the Filer hasn't seen !RISC3DStats). The four buttons are 160 wide with 16 between, so RISC3D's version line keeps its room. Not yet checked on the Pi: the web browser was using the GPU.

## Release 0.32 (28 Nov 2026): !RISC3D 0.13-3, !RISC3DStats's labels inside their boxes

- **!RISC3DStats 0.08:** the graphs' scale labels sit inside their boxes. "64 MB" was over the Memory box's border (the owner's report).
- **!RISC3DStats 0.09:** the Engines key is spread across its box in fixed slots, so it stays inside the border ("cache 1%" ran over it) and doesn't shift as the figures change. Found when checking 0.08 on the owner's Pi.
- **Checked on the owner's Pi** in demo mode (`RISC3DStats$Demo`), which loads no module (`docs/images/risc3dstats-0.09-pi4.png`).
- **Unchanged:** RISC3D 0.13, V3DRender 0.45 and !RISC3DSetup 1.12. 0.13-2 (release 0.31) wasn't published: use 0.13-3.
- **Testing lesson:** an earlier scripted check reloaded the RISC3D module while the web browser was using the GPU, and it stopped. Tests now check for programs using the GPU, and look at the screen, before loading any driver module.

## Release 0.31 (28 Nov 2026): !RISC3D 0.13-2, !RISC3DStats looks like RISC OS

- **!RISC3DStats 0.07,** at the owner's request ("look less AI"). It's drawn as RISC OS draws its own windows, in place of the dark dashboard:
  - the Wimp's grey, and the desktop font (Wimp_TextOp);
  - grooved boxes with their titles in the border, as in Configure: the GPU, Engines, Memory, Counters, Programs;
  - label: value lines in place of large-number tiles;
  - plain line graphs on white in a sunken slab;
  - radio buttons for the counter sets, drawn as the Wimp's (its `radiooff`/`radioon` sprites came out as slivers when plotted into the 32 bpp sprite);
  - Task Manager-style bars;
  - shorter wording ("Not counting.", "None.").
- **`RISC3DStats$Counters`** set to Shaders, Textures, Pixels or Geometry starts counting that set at once.
- **Checked on the owner's Pi** with YSFlight running, scripted through TestAgent (`docs/images/risc3dstats-pi4.png`). Shaders: pixels 81%, vertices 3%, idle 13% of shader time, YSFlight 58% of the GPU.
- **Unchanged:** RISC3D 0.13 and V3DRender 0.45 (the Pi's `!RISC3D.GPU` has 0.45 now, put there by V3DRender). !RISC3DSetup is byte-identical. 0.13-1 (release 0.30) wasn't published.

## Release 0.30 (27 Nov 2026): !RISC3D 0.13-1, the GPU's performance counters

- **RISC3D module 0.13: `RISC3D_Counters` (&5AF88)** and driver reason 7 (flags bit 6).
  - r0 = 0, then r1 = 0 list / 1 select / 2 read, with r2 and r3 passed to the driver and r0-r3 passed back. Error &823D06.
  - `struct r3d_counters` (400 bytes) is in `lib/r3d_stats.h`. Info r0 = 13, and !Boot, !Run and !RISC3DStats's !Run RMEnsure 0.13.
- **V3DRender 0.45** (md5 5ed336e730868bc17982a7a2199a9626):
  - It answers reason 7 with V3D 4.2's 87 events (Linux's names).
  - There's one selection for everyone; the read gives the selecting task, and counting stops when that task ends.
  - It keeps 64-bit totals across the 32-bit counters' wraps.
- **!RISC3DStats 0.06: a performance counters card,** with Off / Shaders / Textures / Pixels / Geometry buttons (the work area takes clicks now). It shows each event a second, with shares:
  - the QPUs' time as a share of all QPU time counted. The QPU counters run only while the QPUs are working, so GPU cycles aren't a fair base: 8.7 M fragment-shading cycles came against 1.6 G GPU cycles in 3.2 s;
  - texture misses of texture reads;
  - L2 hits and misses of L2 reads;
  - pixel quads' fates of the quads in.

  If another program takes the counters, it says so. `*Set RISC3DStats$Log <file>` logs clicks and selections.
- **Tested on the owner's Pi 4** with YSFlight running. RISC3D 0.13 and V3DRender 0.45 were RMLoaded from `$.Test.RISC3DStats`.
  - Shaders: pixels 46%, vertices 1%, idle 53% of shader time, GPU cycles 507 M a second.
  - Textures: 2.9 M quads a second, 7% misses, L2 12% hits and 88% misses.
  - `*V3DRender counters` agreed.
  - Pictures: `docs/images/risc3dstats-counters-*.png`.
  - The Pi was put back to V3DRender 0.43 from `!RISC3D.GPU` afterwards. Two RISC3D Stats windows were left open when the machine went to 0 A.D.'s session; a queued TestAgent request closes them when it's free.
- **Unchanged:** !RISC3DSetup 1.12 (byte-identical), Linux3D 0.06, DAClamp and client 0.13.

## Release 0.29 (27 Nov 2026): !RISC3D 0.12-4, !RISC3DStats's icon from the RISC3D logo

- **!RISC3DStats 0.05: a new icon,** at the owner's request ("based on the RISC3D logo").
  - It's the RISC3D cube, drawn by `draw.py`'s `cube()`, up and to the left, with a small dark monitor in front of its lower right. The monitor shows a green graph line and three orange bars.
  - `art/risc3dstats_icon.py` draws it, and `art/RISC3DStats-icon-512.png` and `-68.png` are kept. The sprites are `!risc3dstats` at 34 (90 dpi) and 68 (180 dpi).
  - **Checked in the Filer on the owner's Pi** (`$.Test.RISC3DStats`).
- **!RISC3D 0.12-4:** as 0.12-3 apart from that. 0.12-3 (release 0.28) was delivered but not published, so it isn't rebuilt.

## Release 0.28 (27 Nov 2026): !RISC3D 0.12-3, !GPUTop renamed !RISC3DStats

- **!GPUTop is now !RISC3DStats 0.04,** at the owner's request.
  - Its folder is `apps/RISC3DStats` and its source `risc3dstats.c`.
  - The task and the window's title are "RISC3D Stats".
  - The system variables are `RISC3DStats$Dir` and `RISC3DStats$Demo`.
  - **The icon's sprite is `!risc3dstats`.** There's no `sm!` sprite: that name would be 14 characters, past the 12 a sprite name can have, so the Wimp scales the large one.
  - The pictures are `docs/images/risc3dstats-*.png`, and the icon script is `art/risc3dstats_icon.py`.
  - **Checked on the owner's Pi** (`$.Test.RISC3DStats`, demo mode): the Filer shows the icon, and the task and title are "RISC3D Stats".
- **!RISC3D 0.12-3:** as 0.12-2 apart from the app's name. 0.12-2 (release 0.27) was delivered but not published, so it isn't rebuilt. Its build.sh entry now names the renamed sources, and is kept.
- The entries below keep the name !GPUTop as it was then.

## Release 0.27 (27 Nov 2026): !RISC3D 0.12-2, with !GPUTop

- **V3DRender 0.44** (md5 fa6ca89f74321bcbda83ef3d49c5f3d9):
  - It answers reason 6, registering with flags 1 | 8 | 16 | 32.
  - It fills `struct r3d_stats` with flags &FF: five engines, the clocks, temperature, memory, presents and 2D, and one client per program file.
- **!GPUTop 0.03 is in the zip** (`!GPUTop`).
  - 0.03 draws each sample into a sprite in the screen's depth, then plots it, so it no longer flickers. Below 16 bpp it draws straight to the screen. WimpSlot 6144k.
  - **Run on the owner's Pi 4** with V3DRender 0.44 and RISC3D 0.12, with YSFlight running (`docs/images/gputop-pi4-ysflight.png`). YSFlight was listed with 4% of the GPU, 63-64 jobs a second and 31 MB. Memory was 36 MB of 1024, the GPU clock 500 MHz and the temperature 33-37 °C.
- **Correction to 0.26's notes:** 0 A.D. at full screen is about 12 fps at 1920x1200 with the scene drawn, not 31-32. V3DRender's first figure was taken with a black view. 0.26 wasn't published; 0.27 replaces it.
- **Unchanged:** RISC3D 0.12, !RISC3DSetup 1.12, Linux3D 0.06, DAClamp and client 0.13.

## Release 0.26 (27 Nov 2026): !RISC3D 0.12-1

- **V3DRender 0.43** (md5 12213949297376d92878baa4d317ccb9):
  - **The second 128 MB piece is made at first use** (256 MB of address space, as 0.38). Pieces down to 16 MB are tried when 128 MB won't fit, and `*V3DRender` says when RISC OS gives no more.
  - **Fixes 0 A.D. at full screen:** 1.4-1.7 fps, now 31-32 on the owner's Pi.
  - **From 0.40-0.42:** import promises, `*V3DRender scale draw|compute`, `presents`, and the ARM clock and temperature. 0.40 itself was withdrawn.
- **RISC3D module 0.12:** RISC3D_Statistics and driver reason 6 (below).
- **Not in the zip yet:** !GPUTop, until V3DRender answers reason 6.
- **Unchanged:** !RISC3DSetup 1.12 (byte-identical to 0.11-5's), Linux3D 0.06, DAClamp and client 0.13.
- **ROL** staged 0.11.0.5-1 in riscos-harddisc 1.0.0081-1 and built images 1.0.0092 with it. Their DFAR/DFSR fix for David Sharp is in NativeSupport 0.50.

## Unreleased: !GPUTop and RISC3D_Statistics, 27 Nov 2026

The owner asked for a GPU monitor like gputop (github.com/rib/gputop). This is stage 1: what the driver can already count, shown live. Stage 2, the GPU's hardware counters, waits for V3DRender.

- **RISC3D module 0.12: `RISC3D_Statistics` (&5AF87)** and driver reason 6 (flags bit 5).
  - **The block:** a driver-neutral `struct r3d_stats` (`lib/r3d_stats.h`, MIT) with:
    - up to 8 engines (name, jobs, busy ns);
    - the driver's clock in ns;
    - memory in use and its limit;
    - the GPU's and the ARM's clocks, and the temperature;
    - resets and timeouts;
    - presents and desktop 2D operations;
    - each client (task handle, name, jobs, busy ns, memory).
  - **Calling:** RISC3D zeroes the caller's buffer, then calls the best driver. Error &823D05 if that driver doesn't offer it.
  - Info r0 = 12. !RISC3D's !Boot and !Run RMEnsure 0.12.
- **!GPUTop 0.02:** a dark dashboard, at the owner's request ("make it look nicer"):
  - rounded cards, with five figure tiles in large Homerton Bold: GPU busy, memory, clock, temperature, frames a second;
  - filled graphs, with render filled and the other engines as lines over it;
  - a share bar for each program;
  - the outline fonts throughout (the desktop font if Homerton isn't there);
  - the window's height follows the programs listed (Wimp_SetExtent).

  Checked on the owner's Pi in demo mode (`docs/images/gputop-demo.png`).
- **!GPUTop 0.01** (`apps/GPUTop`): a Wimp window that samples RISC3D_Statistics twice a second and shows:
  - a 75-second graph of each engine's busy %, and one of GPU memory against its limit;
  - the clocks and temperature;
  - frames shown and desktop 2D a second;
  - a table of programs with their GPU share, jobs a second and memory.

  Only through RISC3D, never the driver's own SWIs. `*Set GPUTop$Demo 1` shows made-up figures, to try the window without a driver that gives statistics. Its icon is `art/gputop_icon.py`.
- **Tested on the owner's Pi 4** (TestAgent, from `$.Test.GPUTop`):
  - RISC3D 0.12 loaded over 0.10, and V3DRender 0.39 registered.
  - !GPUTop said "The 3D driver here doesn't give statistics yet", as V3DRender has no reason 6 yet.
  - In demo mode, the graphs, legend and program table drew as intended (`docs/images/gputop-demo.png`).
- **Waiting for:**
  - V3DRender to answer reason 6 (`V3DRender/handoffs/2026-11-27-risc3d-statistics-reason-6-and-perfmon.md`);
  - then a release with !GPUTop in the zip.
- **Later:** Linux3D could answer reason 6 on ROL from the kernel's per-process GPU statistics, through rol-3d.

## Release 0.25 (26 Nov 2026): !RISC3D 0.11-5

- **V3DRender 0.39** (md5 b075c396e5a562f338984a0493eb81a8), answering David Sharp's Doom 3 full-game findings (`V3DRender/handoffs/2026-11-26-risc3d-david-sharp-doom3-full-game-buffers.md`):
  - **The buffer area grows on demand,** in 128 MB pieces (separate dynamic areas), up to `V3DRender$Size`, now 1 GB by default. It's read at load and again at first use. Empty pieces other than the first go back when no program has the GPU open. One buffer can be at most 128 MB.
  - **Alignment:** a buffer is aligned to 256 or 16 pages only where the gap is at most 1/16 of its size. Host BOFrag: 93% (1 MB + 4 KB) and 94% (mixed), against 50% and 81%. Kit 41's BOFrag passed on the owner's Pi.
  - **Binner overflow pool:** topped up from a callback, up to 8 MB a job.
  - **`*V3DRender`:** lines end CR LF, and buffers are listed per file with the task's name.
  - **RISC3D needs nothing new.** A size choice in Configure isn't needed now.
- **Built with riscos-crossdev 1.14** (UnixLib 5.0.3.12 inside).
  - build.sh checks BUILDINFO.txt for 1.14 or later.
  - The separate `UNIXLIB_DIR` link of 1.11 is gone.
  - The RISC3D, Linux3D and Linux2D modules and the client's `r3d_gl.o` are byte-identical to 1.11's builds (same GCC 10.2.0).
- **!RISC3DSetup 1.12:** built with 1.14. Run on the owner's Pi from `$.Test.Setup112`: "GPU memory: 2176 KB in use, all above 1 GB, of up to 1024 MB", "RISC3D 0.11, V3DRender 0.39".
- **Not published:** 0.11-3 (release 0.23) and 0.11-4 (release 0.24) were delivered but not published, and aren't rebuilt.
- **README:** Doom 3's row covers the full game; building needs crossdev 1.14.

## Release 0.24 (26 Nov 2026): !RISC3D 0.11-4

- **!RISC3DSetup 1.11:** relinked with **riscos-unixlib 5.0.3.12** (libunixlib.a sha256 f8e76d36…), with no source change.
  - **Why:** 5.0.3.12 adds `.balign 4` after UnixLib's bare `.data` sections. 5.0.3.11 left `.data` byte-aligned in `_exist.o`, `_riscosify.o`, `_profile.o`, `_signal.o` and crt0. On a Pi with alignment exceptions on, a program whose link put `__riscosify_control_internal` off a word boundary aborted before main.
  - **1.10 wasn't caught by it:** its link put that symbol at &C4398, word-aligned, the same in both links. It was fine by luck.
  - **Now:** the program's `.data` section has 4-byte alignment.
  - **Tested on the owner's Pi** from `$.Test.Setup111`: "RISC3D 0.11, V3DRender 0.38".
- **!RISC3D 0.11-4:** as 0.11-3 apart from !RISC3DSetup. 0.11-3 (release 0.23) was delivered but not pushed or published, and isn't rebuilt.
- **Client library 0.13:** unchanged. It's an archive, and programs link their own UnixLib.

## Release 0.23 (26 Nov 2026): !RISC3D 0.11-3

- **V3DRender 0.38** (md5 58ea558b91725ec788e9117b4cf3fe34):
  - PRESENT can scale (`DRM_RISCOS_PRESENT_SCALE` / `LINEAR`; a 56-byte struct, and the 48-byte one is still taken).
  - No SWI, reason or flag changes for RISC3D.
  - riscos-mesa took it up in EGL (14e57b7) and measured it on the owner's Pi in C16M and C64K: a 1600x1000 window went 148 → 240 fps from 800x500, and 144 → 204 from 1024x640. All checks passed, with 0 MMU errors.
- **!RISC3DSetup 1.10:** relinked with **riscos-unixlib 5.0.3.11** (libunixlib.a sha256 4d1b3cc6…), with no source change.
  - build.sh links it from `$UNIXLIB_DIR`, ahead of the toolchain's, and checks the sha256 first.
  - The link trace shows `pthread_getspecific` coming from 5.0.3.11's `key.o`.
  - Run on the owner's Pi from `$.Test.Setup110`: the window shows "RISC3D 0.11, V3DRender 0.38".
- **Client library:** unchanged at 0.13.
  - It's an archive, so programs (riscos-mesa) link their own UnixLib.
  - 5.0.3.11's header changes (pthread.h, stdlib.h, unistd.h) don't touch anything it uses: no struct or constant it depends on changed.
- **Unchanged:** the RISC3D module 0.11, Linux3D 0.06 and DAClamp.

## Release 0.22 (25 Nov 2026): !RISC3D 0.11-2

- **!RISC3DSetup 1.09:**
  - **The z-layer tick box is gone,** at the owner's request, with its code (config.txt and saved-mode editing). The driver's "Z-layer complex overlays" hardware line isn't shown either. PRESENT layers 3D windows under menus per program, with no alpha mode.
  - **The driver's version is shown,** from its module's help string (OS_Module 18): in Drivers ("V3DRender 0.37") and at the foot ("RISC3D 0.11, V3DRender 0.37"). It's for Chris Hughes's case, where the version couldn't be told without `*Help`.
  - **Tested on the owner's Pi 4**, run from `$.Test.Setup109`: no z-layer box or line, "V3DRender 0.35" shown (the module in memory then). New screenshot `docs/images/risc3dsetup-pi4-native-1.09.png`.
- **!RISC3D 0.11-2:** as 0.11-1 apart from !RISC3DSetup. 0.11-1 (release 0.21) was delivered but not published, and isn't rebuilt.

## Release 0.21 (25 Nov 2026): !RISC3D 0.11-1

- **RISC3D module 0.11: a task's contexts close only when it ends.**
  - **The bug:** RISC3D closed a task's contexts on any Service_WimpCloseDown. That service also comes, with r0 non-zero, when a task starts another program within itself (`*Run` from a task, `system()`, the Filer booting an application) and carries on afterwards. So a GL program that ran a `*command` lost its contexts.
  - **The fix:** contexts now close only when r0 = 0, as V3DRender 0.36 does for its GPU files. Spotted by V3DRender while reading !DigitalCD's start-up for Chris Hughes's CM4.
  - Info r0 = 11. !RISC3D's !Boot and !Run RMEnsure 0.11.
  - **Tested on the owner's Pi 4:** loaded over 0.10 with V3DRender running, V3DRender registered with it. The fix itself (a GL program running a `*command`) hasn't been run there.
- **V3DRender 0.37** (md5 e5205b396837e0b0d1ca30287a5a1ac4):
  - 0.36: its GPU files close only when a task ends (Service_WimpCloseDown r0 = 0).
  - 0.37: PRESENT copies Mesa's 32 bpp UIF frame to the screen in one pass, not two, about half the GPU time. riscos-mesa measured it on the Pi: unscaled 1600x1000 presents went from 149 to 251 fps, now ahead of the CPU plot. Every check passed, 0 MMU errors.
- **Unchanged:** !RISC3DSetup 1.08, DAClamp, Linux3D 0.06, client 0.13.
- **ROL** staged 0.10.0.2-1 in riscos-harddisc 1.0.0073-1, with MesaLibs 20.3.5.0.23-1.

## Release 0.20 (24 Nov 2026): !RISC3D 0.10-2

- **What changed:** release 0.19 (!RISC3D 0.10-1, V3DRender 0.33) was built and tagged but not published. 0.20 replaces it, with **V3DRender 0.35** (md5 be828bf7049e5092667ad872dd540f98). Otherwise it's unchanged: the RISC3D module, !RISC3DSetup, DAClamp, Linux3D and the client library are as in 0.19.
- **V3DRender 0.34:** its interrupt handler made SWIs in IRQ mode from 0.27 (the start-up log's first-interrupt line, and a time fallback). That could overwrite the SVC return address of interrupted code. Found from Chris Hughes's CM4 log.
- **V3DRender 0.35:**
  - The memory and interrupt are taken on first use (a program opening the GPU, or reason 5 turning the desktop's 2D on), not at load. `Early` keeps the old way.
  - `FreeOnly` takes only free-pool pages.
  - Tested on the owner's Pi 4 by V3DRender through TestAgent, including presenttest.
- **Notes:** `docs/releases/0.20.md` (0.19's, with these and thanks to Chris Hughes).

## Release 0.19 (23 Nov 2026): !RISC3D 0.10-1

- **The package:** **RISC3D-0.10-1.zip** (also PackMan's RISC3D). It brings together the test kits and unreleased work below:
  - RISC3D module 0.10;
  - !RISC3DSetup 1.08;
  - DAClamp in !RISC3D;
  - GPU: Linux3D 0.06 and **V3DRender 0.33** (md5 61556bb76b936eb1d5b06f7f8cc9811d).
  - The client library 0.13 is `RISC3D-client-0.13.tgz`.
- **V3DRender 0.32 and 0.33** after the test kits:
  - 0.32 fixes PRESENT's red and blue in 64K-colour modes. riscos-mesa checked it on the owner's Pi 4 in C64K, C32K, C16M LTRGB and C64K LTRGB.
  - 0.33 adds `V3DRender$Options` and a longer start-up log, for machines that stop at boot with V3DRender loading (Chris Hughes's CM4).
- **PRESENT needs riscos-mesa 20.3.5-24.** Its EGL calls it: in riscos-mesa's Pi tests, a 640x400 window ran at about 565 frames a second, against 66 with the CPU plot, with menus and windows layered over it. With older !MesaLibs nothing changes.
- **Credit:** David Sharp's port reports (ioquake3, Mupen64Plus, dhewm3) found the 128 MB limit, the 4,096 handle limit and the `RISC3D$Disable` fault. They also led to the README's notes for programs. He's thanked in the release notes.
- **Known:** Configure's RISC3D window opens only once the GPU probe has finished. That can take up to 20 s after Set or a driver reload, so it can look as if nothing happened.

## Unreleased: test kit RISC3D-0.10-test2 with V3DRender 0.31, 23 Nov 2026

- **What it is:** test1 with **V3DRender 0.31** (md5 cb45b2609e363bf5887e453a92aa3211), which adds `DRM_IOCTL_RISCOS_PRESENT`: the GPU copies EGL's finished frame into a window's visible rectangles. It's for riscos-mesa's EGL (20.3.5-24 onwards); nothing changes in RISC3D.
- **On ROL:** there's no ioctl to call. Linux3D isn't a DRM device, so `RISC3D_Info` gives R5 = 0 there, and EGL keeps its present by Linux3D. MESA has been told to try PRESENT only where Info's R4 bit 0 is set (the same test libMesaGPU uses), and to treat a SWI error as "not offered".
- **GPU/Licences** names V3DRender 0.31.

## Unreleased: test kit RISC3D-0.10-test1 with V3DRender 0.30, 23 Nov 2026

- **What's in it:** RISC3D 0.10, !RISC3DSetup 1.08, !RISC3D's DAClamp, client library 0.13 (`out/RISC3D-client-0.13.tgz`), and **V3DRender 0.30** (md5 718df7ca43081530e9597dcae5cb2000).
- **V3DRender 0.30 fixes David Sharp's two V3DRender items:**
  - It lifts RISC OS's 128 MB clamp while making its area, puts the old value back, and uses the size it really got.
  - Its handle and BO tables grow up to 65,535, so Doom 3 no longer runs out.
  - Refused CREATE_BOs are counted by reason in `*V3DRender`.
- **GPU/Licences** names V3DRender 0.30; the README's Doom 3 row says it needs 0.30.
- **V3DRender proposes `DRM_IOCTL_RISCOS_PRESENT`:** EGL frames shown by a GPU copy into the window's visible rectangles. RISC3D said yes and passed it to MESA, who owns the caller.

## Unreleased: from David Sharp's ports (Quake 3, Mupen64Plus, Doom 3), 23 Nov 2026

David Sharp's reports on RISC3D 0.17 (riscos-quake3, riscos-mupen64plus, riscos-dhewm3; summary "RISC3D-for-Andy.md"). What's RISC3D's own is done here; the rest went to V3DRender and riscos-mesa by handoff.

- **Client library 0.13: `RISC3D$Disable` works** (his item 10).
  - **The bug:** `r3d_available` asked OS_ReadVarVal with R2 = -1 and treated "no error" as "set". RISC OS returns an error exactly when the variable exists (R2 = NOT its length), so the variable was never seen.
  - **The fix:** it now reads into a buffer. Set to anything, or too long for the buffer, means disabled; "not found" (&124) means not.
  - **The host stand-in** (`test/host/swis.h`) now behaves as RISC OS: not found → error &124; R2 < 0 and found → error, R2 = NOT length; a value too long → error &1E4. Its old "no error" is why the host tests missed it.
  - **Tested** on the host: unset → available; "1", a long value → not; an empty value → available.
- **!RISC3D runs its own DAClamp before RISC3D loads the driver** (his item 1, in part).
  - **The problem:** V3DRender's 256 MB buffer area was stopped at 128 MB unless !MesaLibs, whose !Boot runs DAClamp, happened to boot first. A user with only !RISC3D got "Failed to allocate device memory for BO" and crashes.
  - **The fix:** `tools/daclamp/daclamp.s`, written fresh, MIT: OS_DynamicArea 8 with R2 = -1, R1 = R3 = 0, as !MesaLibs' DAClamp. It's now in `dist/!RISC3D` as `DAClamp`, run from !Boot and !Run after the Settings file. V3DRender has also been asked to lift the clamp itself, and to show the area's real maximum.
- **README, For programs:**
  - `RISC3D_Info` is a supported way for a program to choose its defaults before making a context (his item 11): R3 the driver's name or 0, R4 bit 1 software, bit 0 a DRM device.
  - Program authors' !Run should load SharedUnixLibrary and ARMEABISupport.
  - Quake 3, Mupen64Plus and Doom 3 added to "Programs seen on the GPU".

## Unreleased: turning the desktop's 2D on and off from Configure (23 Nov 2026)

- **The owner asked** for a way to turn 2D acceleration on or off in Configure's RISC3D window, where a driver says it supports it, so no `*V3DRender 2D on|off` command is needed.
- **RISC3D module 0.10:**
  - New driver flag **bit 4**: the driver can do the desktop's 2D on the GPU and switch it while running.
  - New driver reason **5, "desktop 2D"**: r1 = -1 read, 0 off, 1 on, 2 on without waiting → r0 = the state.
  - New SWI **`RISC3D_Desktop2D`** (&5AF86): r0 = -1, 0, 1 or 2 → r0 = the state, r1 → the driver's name. Error &823D04 if the driver doesn't offer it.
  - **`RISC3D$2D`** (on, async or off), if set, is given to such a driver on a callback after it registers.
  - Register keeps flag bits 0–4. Info r0 = 10. !RISC3D's !Boot and !Run RMEnsure 0.10.
  - **Tested** in the Mac's VM with a fake driver registered from BASIC:
    - `RISC3D$2D on` was applied after registering (state 1);
    - read, off and async worked;
    - a bad value gave an error;
    - a driver without bit 4 gave &823D04.
- **!RISC3DSetup 1.07:** where the driver offers it, the Use group has a second tick box, "Draw the desktop's copies and fills on the GPU (2D)". Set applies it at once through RISC3D_Desktop2D and keeps it as `RISC3D$2D` in `Choices:RISC3D.Settings`, beside `RISC3D$Off`. With no such driver the box isn't shown.
- **!RISC3DSetup 1.08: "Enable z-layer complex overlays"** (V3DRender's request for the owner, `handoffs/2026-11-23-v3drender-0.29-z-layer-complex-overlays.md`).
  - **What it does:** on a Pi, VideoOverlay's overlays (BCMVideo, firmware display layers) go behind the desktop, under its windows and menus, when the desktop is in an alpha mode. The firmware allows alpha modes only with `framebuffer_ignore_alpha=0` in config.txt.
  - **Where it appears:** where the driver's hardware lines include "Z-layer complex overlays" (V3DRender 0.29), the Use group gets a third tick box.
  - **Set, ticked:**
    1. copies config.txt (`<Boot$Dir>.Loader.CONFIG/TXT`) to `CONFIG/BAK`;
    2. adds `framebuffer_ignore_alpha=0` before the first `[section]`, so it holds on every model, or changes the value where the line already is, keeping the file's line endings;
    3. saves the desktop mode (`Choices:Boot.PreDesk.Configure.Monitor`'s WimpMode line) with `LABGR` after `C16M`, or `LARGB` for an RGB-order screen;
    4. tries the mode now. If the firmware refuses, the page says it takes effect at the next start.
  - **Set, unticked:** sets the value to 1 and removes the alpha word.
  - **Refuses** if the saved mode isn't C16M.
  - Files are read and written with OS_File, so the FAT names aren't translated.
  - **Tested on the host** with the owner's original config.txt (CRLF): on, off and on again; no section; no final newline. Also with his saved WimpMode line: on, twice, off, RGB order, and a 256-colour mode refused.
  - **Tested on the owner's Pi 4**, both ways, with V3DRender 0.29.
- **The "no window" seen this morning** after Set, refresh and a driver reload was the page waiting up to 20 s for the GPU probe. Its window opens only after that (see Release 0.19, Known).
- **V3DRender 0.28** registers with flag bit 4 and answers reason 5. It was tested on the owner's Pi: the setting stayed through a restart and a reload.

## Release 0.18 (23 Nov 2026): !RISC3D 0.09-2

- **!RISC3DSetup 1.06:** its `!Run` now loads SharedUnixLibrary 1.16 and ARMEABISupport from `System:Modules`, or stops with an error saying which to install with PackMan.
  - **Why:** Chris Hughes (CM4, R-Comp Ne.X.T) got "SWI &59D01 not known" opening the page. &59D01 is ARMEABISupport_AbortOp, which UnixLib calls as it starts.
  - The program is unchanged (same !RunImage), so its Messages say 1.06.
- **The package:** **RISC3D-0.09-2.zip** replaces 0.09-1, which was delivered and isn't rebuilt. `!RISC3D` is unchanged.
- **Chris's start-up errors** with RISC3D-0.09-test2 (V3DRender 0.24) are unchanged: "abort on instruction fetch at &0", trap in the trap handler. Passed on to V3DRender.

## Release 0.17 (22 Nov 2026): !RISC3D 0.09-1

- **The package:** **RISC3D-0.09-1.zip**, also the PackMan package RISC3D. It holds:
  - RISC3D 0.09, Linux3D 0.06 and **V3DRender 0.26**, the latest (`handoffs/2026-11-22-v3drender-0.26-no-memory-calls-in-graphicsv.md`);
  - !RISC3DSetup 1.05.

  It has the same contents as RISC3D-0.09-test4 (`docs/releases/0.17.md`).
- **What's new since 0.16:** everything under "Unreleased" and the test builds below: RISC3D_Describe, the GPUProbe figures and the Hardware section, and V3DRender 0.16 → 0.26.
- **Version:** the owner asked for the release to increase the version number, so it's 0.17, with package 0.09-1.

## Docs (22 Nov 2026)

- **Release notes:** the screenshots in `docs/releases/*.md` now use full `raw.githubusercontent.com` links, so they show on GitHub release pages. The relative `../images/` links only worked when browsing the repository.
- **New screenshot:** `docs/images/risc3dsetup-pi4-native.png`, Configure's RISC3D window on the owner's native Pi 4. It shows RISC3D 0.09, V3DRender 0.23, !MesaLibs 20.3.5-23test3's GPUProbe figures and the Hardware group. It's in the README beside the RISC OS on Linux one.

## Test build RISC3D-0.09-test4 (22 Nov 2026)

- **As test3,** with V3DRender **0.26** in place of 0.25 (`handoffs/2026-11-22-v3drender-0.26-no-memory-calls-in-graphicsv.md`).
- **What 0.26 adds:**
  - No RISC OS memory is claimed or freed inside a GraphicsV call. The desktop's GPU copies and fills do that work afterwards, from a callback. Doing it inside the call froze Rob Heaton's V3DDriver with the Task Manager open.
  - Cleaning the GPU's caches waits for a pending L2T flush first (Broadcom erratum GFXH-1897).
- The driver interface is unchanged. The GPU Licences file names 0.26.

## Test build RISC3D-0.09-test3 (22 Nov 2026)

- **As test2,** with V3DRender **0.25** in place of 0.24 (`handoffs/2026-11-22-v3drender-0.25-page-pool.md`).
- **What 0.25 adds:** a pool of freed buffer pages, up to 16 MB, kept while a program has the GPU open (`*V3DRender pool <MB>`). The driver interface is unchanged, and reason 4's GPU memory line can add "N KB kept for reuse".
- **For Chris's start-up problem,** 0.24 and 0.25 are the same.
- The GPU Licences file names 0.25.

## Test build RISC3D-0.09-test2 (22 Nov 2026), for Chris Hughes's CM4

- **As test1,** with V3DRender **0.24** in place of 0.23 (V3DRender's reply, `handoffs/2026-11-22-v3drender-0.24-cm4-next.md`).
- **What 0.24 adds:**
  - It records how far its start-up got in `V3DRender$Step`.
  - It does no interrupt work until it's fully set up.
  - It refuses to start if there's no HAL_IRQClear routine.
  - A start-up that fails part way no longer runs the full teardown on a device that was never set up. That's a real fault, which could crash on CM4s whose memory claims fail differently.
- The GPU Licences file names 0.24.
- test1 is superseded.

## Test build RISC3D-0.09-test1 (22 Nov 2026), for Chris Hughes's CM4

- **Chris's report:** at start-up on a CM4 (R-Comp Ne.X.T, RISC OS 5.31 of 13 Jun 2026), with !RISC3D in `!Boot.Resources`, he gets "Internal error, trap while in trap handler: Internal error: abort on instruction fetch at &00000000, pc = 00000000: registers at 0000B2B0". He sent two photos, both of the same error. Without !RISC3D there are no errors.
  - He most likely has PackMan's !RISC3D, with V3DRender 0.15 or 0.16. That's older than 0.20's fix for powering the V3D on before reading it.
- **The zip:**
  - !RISC3D with RISC3D 0.09, Linux3D 0.06 and **V3DRender 0.23** (`third/V3DRender` updated from 0.16; the GPU Licences file now names 0.23);
  - !RISC3DSetup 1.05, for `!Boot.Resources.Configure`.
- Not a release. Reported to V3DRender with the error.

## Unreleased: Configure's window says what a DRM device offers (21 Nov 2026)

- **Why.** On the owner's native Pi 4 (V3DRender 0.19), Configure's RISC3D window showed "As Mesa's v3d driver gives" for OpenGL and OpenGL ES, and nothing for the largest texture or the extensions. Owner: "It should report what it actually supports and shouldn't need an app to run for it to do so." V3DRender's handoff (`handoffs/2026-11-21-v3drender-risc3dsetup-should-report-v3d-support.md`) proposed a probe from riscos-mesa, plus hardware facts from the driver.
- **RISC3D module 0.09:**
  - New SWI **`RISC3D_Describe`** (&5AF85): r0 = 0, r1 → buffer, r2 = size → r2 = size needed, r3 → the driver's name. It returns the driver's own text about its GPU, as lines of "label TAB value".
  - New driver reason **4, hardware**, for drivers that register with flags **bit 3**. Register now keeps flag bit 3: it used to keep only bits 0–2.
  - Info r0 = 9. !RISC3D's !Boot and !Run now RMEnsure 0.09.
  - Tested headless in the Mac's VM (ROL 5.31, qemu-user) with a fake driver registered from BASIC: the whole text, a 4-byte buffer (cut, ended with a 0, full size returned), and no driver (size 1, no name).
- **!RISC3DSetup 1.05:**
  - For a DRM device, it runs riscos-mesa's **GPUProbe**: `<MesaLibs$Dir>.GPUProbe -o <file>`, from !MesaLibs 20.3.5-23, through Wimp_StartTask. That's riscos-mesa's answer to V3DRender (`MESA/handoffs/2026-11-21-mesa-gpuprobe-for-risc3dsetup.md`). It is one probe for every driver, kept in !MesaLibs, so the `Probes` folder first planned in !RISC3D isn't used.
  - The window shows what the probe wrote: renderer, OpenGL and GLSL, OpenGL ES and GLSL ES, OpenGL ES 1.1 yes or no, largest texture, and extension counts. If the probe's route was software, the window says programs draw in software.
  - With an older !MesaLibs it says "Not known: needs !MesaLibs 20.3.5-23 or later".
  - A **Hardware** group shows the driver's RISC3D_Describe lines, for any driver that gives them.
  - The reader was tested on the host with GPUProbe's output from the owner's Pi 4 (V3DRender 0.19). It reads: OpenGL 2.1 with GLSL 1.20; OpenGL ES 3.1 with GLSL ES 3.10; ES 1.1; 4096; 231 and 127 extensions. **Run on the owner's native Pi 4 the same day**, through TestAgent, with !MesaLibs 20.3.5-23test3 installed in `!Boot.Resources`; the old !MesaLibs and RISC3D files are kept in `$.Test.R3D09`. The web browser was running, with 4 contexts open. The window showed: Renderer V3D 4.2.14.0; OpenGL 2.1, compatibility profile, GLSL 1.20; OpenGL ES 3.1, GLSL ES 3.10; largest texture 4096 × 4096; 231 OpenGL and 127 OpenGL ES extensions; ES 1.1 Yes. RISC3D 0.08 was still the loaded module (0.09 loads at the next start), so there was no Hardware group.
- **A context left behind by every GPUProbe run** (the owner: "context count keeps going up on every refresh"):
  - GPUProbe in riscos-mesa 20.3.5-23test3 leaves one RISC3D context open each time it runs. On the Pi, with RISC3D 0.09 and V3DRender 0.20 loaded and no other program, two runs left contexts 1 and 2. They are owned by no Wimp task, so RISC3D can't close them when the program ends, and RISC3D has room for 32.
  - The window now notes the task-less contexts before it runs the probe and closes any new ones afterwards: nothing else runs while it does. This hasn't been tried on the Pi yet.
  - Reported to riscos-mesa.
- **GPUProbe crashed about one time in four when the window started it** (the owner: "an EMT abort when refreshing sometimes", and "pressing Set lists a load of Mesa libs"). The list was the probe's UnixLib backtrace, in libMesaGPU, called from libEGL, in a box waiting for a key. Tested on the owner's Pi through TestAgent:

  | How the probe was started | Crashes |
  |---|---|
  | by the window (Wimp_StartTask from RISC3DSetup, a UnixLib program), V3DRender 0.20 | 7 in 23 |
  | the same, V3DRender 0.20 built without reason 4 | 2 in 10 |
  | the same, V3DRender 0.19 | 3 in 12 |
  | by the Filer (an Obey file, Filer_Run) | 0 in 22 |
  | **by the window through the Filer (the fix)**, V3DRender 0.19, then 0.20 | **0 in 12, 0 in 12** |

  - It isn't V3DRender: an earlier "0.19 never crashes" result was wrong, because the clicks missed Refresh in the shorter window.
  - It is the probe running as a child of a UnixLib program. **Fix:** the window writes a small Obey file that runs GPUProbe and then sets `RISC3D$ProbeDone`. It starts that file with `*Filer_Run` and polls (Wimp_PollIdle, so the desktop carries on) until the variable is set, or for 20 s.
  - The context the probe leaves is still closed afterwards. After the 24 runs, no contexts were left open.
  - The owner's Pi runs this window, with RISC3D 0.09 and V3DRender 0.20 in `!RISC3D`.
- **Waiting for:** riscos-mesa 20.3.5-23 (GPUProbe); V3DRender's reason 4, if it wants a Hardware group.
- Nothing is packaged yet.

## Unreleased: Linux2D, a prototype of 2D acceleration on ROL (20 Nov 2026)

- **Not in a kit yet.** The owner asked whether GraphicsV could be accelerated through Linux for 2D, then "Let's prototype it".
- **Linux2D 0.01** (`modules/Linux2D`, MIT) and its helper **rol-2d 0.01** (`linux/rol-2d.c`, MIT). Both are written fresh: nothing comes from V3DRender's GPL code.
  - RISC OS's kernel offers the screen's rectangle copies and solid fills to the display driver as GraphicsV 13, ops 1 and 2. On ROL, SocketKVM doesn't take them, so the kernel's own ARM code does the work, which under QEMU is emulated.
  - Linux2D claims GraphicsV and sends copies and solid fills of 64 KB or more to rol-2d. It leaves everything else to RISC OS.
  - The screen is dynamic area 2, which ROL keeps in a file. OS_DynamicArea 29 gives Linux2D the file's descriptor, and Linux2D passes it to rol-2d (SCM_RIGHTS on the abstract socket `rol-2d`). rol-2d maps the same file and does the copy or fill natively while Linux2D waits for its answer.
  - Mode and bank changes (GraphicsV 2 and 6) make Linux2D read the screen's geometry again. Without rol-2d, Linux2D passes everything on and looks for it again every 5 seconds.
  - `*Linux2D` shows counts. It also takes `on`, `off`, and `limits <copy bytes> <fill bytes>`.
- **Tested in the Mac's VM** (ROL 5.31 under qemu-user, headless) with `test/rol/t2d.bas`, in 1920x1080 at 32, 16 and 8 bits a pixel:
  - The test does overlapping copies in every direction, odd sizes and positions, and fills.
  - The screen checksums are the same with and without Linux2D. They also match with `*Linux2D limits 1 1`, which sends all 9,603 fills and 324 copies to rol-2d.
  - Copy of 1900x1000 (ms, RISC OS → Linux2D): 1.0 → 0.2 at 32 bpp, 0.6 → 0.1 at 16 bpp, 0.3 → 0.1 at 8 bpp.
  - Fill of 1900x1050: 0.7 → 0.5–0.6, 0.3 → 0.2, 0.2 → 0.1. Fills are bound by memory, so they gain less.
  - Sending small operations too made the test's mixed drawing slower (3 cs → 9 cs), hence the 64 KB threshold.
- **Not tried yet:**
  - the desktop (the Wimp's own redraws), and patterned (ECF) fills;
  - ROL running natively on AArch32, where RISC OS's code isn't emulated and the gain will be smaller;
  - folding Linux2D into Linux3D and rol-2d into rol-3d, so there is one module and one helper.

## 0.16: the Drivers row says what draws (20 Nov 2026)

- **!RISC3D 0.08-3** (`out/RISC3D-0.08-3.zip`): as 0.08-2, with !RISC3DSetup 1.04.
- **!RISC3DSetup 1.04.** The owner asked for this: "the bottom text box shouldn't say Linux3D when turned off, should be Software3D, and when it's a Native Pi it should be V3DRender".
  - The Drivers group's last row is now what draws for programs. It names the driver in use (Linux3D on RISC OS on Linux, V3DRender on a native Pi 4), or **Software3D** when none is:
    - "RISC3D is turned off; Mesa draws in software";
    - "no driver starts here; Mesa draws in software".
  - It no longer lists every driver `*RISC3D` tried.
  - Tested from Configure on the Pi 4 under ROL, turned off and on again.

## 0.15: Configure's RISC3D window, clearer (20 Nov 2026)

- **!RISC3D 0.08-2** (`out/RISC3D-0.08-2.zip`): as 0.08-1, with !RISC3DSetup 1.03.
- **!RISC3DSetup 1.03.** The owner asked that the window not close on Set, and that it be clear what is clickable:
  - **Set** applies the choice and the window stays open, showing the result. Cancel is now **Close**.
  - **Load a 3D driver** is the only tick box. It is in a group of its own, **Use**, at the top.
  - **Features** are labelled display fields saying Yes or No (On the GPU, OpenGL ES 1.1, Shared contexts), like the other values. Each driver in the folder is a labelled field with its state.
  - Tested on the Pi 4 under ROL, opened from inside Configure: Set turned RISC3D off and on again, the window stayed open, and the Settings file was written each time.
- The owner's ROL Pi has !RISC3DSetup installed in `!Boot.Resources.Configure` (1.03).

## 0.14: turn RISC3D off from Configure; the window laid out afresh (20 Nov 2026)

- **!RISC3D 0.08-1** (`out/RISC3D-0.08-1.zip`): RISC3D 0.08, Linux3D 0.06,
  V3DRender 0.16, and !RISC3DSetup 1.02.
- **RISC3D module 0.08:**
  - **`RISC3D$Off`:** while it is set, RISC3D loads no driver from its
    folder, so programs draw in software. A driver that registers itself is
    still taken. `*RISC3D` says when loading is turned off. Info r0 = 8.
  - **`*RMReInit RISC3D` starts afresh.** Its initialisation now clears what
    it kept (drivers, contexts, the folder, "looked"), because RMReInit runs
    it again in the same copy of the module. Before this, a reinitialised
    RISC3D never loaded a driver again.
- **!RISC3D's !Boot and !Run** run `Choices:RISC3D.Settings` (if it exists)
  before loading RISC3D, and RMEnsure 0.08.
- **!RISC3DSetup 1.02**, Configure's **RISC3D** window (the owner: "the
  plugin should be RISC3D its name"; "make the UI better looking"; "turn it
  off"):
  - Configure's icon and the window's title are now "RISC3D".
  - The window is laid out in groups: Graphics, Features and Drivers.
    - At the top are the RISC3D icon, the driver's name in Homerton Bold
      14pt, and a line saying what draws.
    - Features (GPU, OpenGL ES 1.1, shared contexts) and each driver in the
      folder have ticks, from the Wimp's option sprites. A driver that isn't
      drawing is in grey, with why.
    - The renderer is shown without " (RISC3D, Linux GPU)", and the largest
      texture reads "4096 × 4096".
    - Each icon has its own interactive help.
  - **Load a 3D driver**, with Set and Cancel:
    - Set keeps the choice in `Choices:RISC3D.Settings` (`Set` or `Unset`
      `RISC3D$Off`).
    - With no 3D context open, it also takes effect at once. Off kills the
      driver's module; on runs `*RMReInit RISC3D`, which loads the driver
      again. Otherwise it says the change waits for the next start.
  - Fixed during this work:
    - An indirected sprite-only icon takes the sprite's name, its area (1:
      the Wimp's) and the length, not validation. With validation there, the
      first build crashed at start with an EMT trap.
    - `!Run` loads CoSprite too.
- **Tested on the Pi 4 under ROL, through TestAgent:**
  - The window was right with the driver loaded and when turned off.
  - Turning off removed Linux3D, wrote the Settings file and showed "RISC3D
    is turned off". Turning on again reloaded Linux3D 0.06, sharing
    included.
  - `*RMReInit RISC3D` now reloads the driver.
  - Not yet opened from inside Configure, and not yet tested at start-up
    with the Settings file.
- !RISC3D 0.07-1 (release 0.13, delivered earlier today) is superseded.

## 0.13: Configure's 3D plug-in; RISC3D 0.07 (20 Nov 2026)

- **!RISC3DSetup 1.00**, Configure's plug-in (for `!Boot.Resources.Configure`;
  Configure shows it as "3D"). It shows:
  - the driver RISC3D loaded, and whether it draws on a GPU or in software;
  - the renderer;
  - the newest OpenGL (compatibility profile) and OpenGL ES, with their
    shading languages, and whether OpenGL ES 1.1 is there;
  - the largest texture and the extension counts;
  - whether contexts can share objects, and the contexts open;
  - RISC3D's version, and the drivers folder with what each driver there did.

  On a command-stream driver (Linux3D) it opens an OpenGL, an OpenGL ES and
  an OpenGL ES 1.1 context for a moment to ask. On a DRM device (V3DRender)
  it says Mesa's own driver draws, in each program. It has Refresh,
  interactive help, `-openat x y` and `Message_OpenConfigWindow` (&50D83).
  It is plain C with Wimp calls, linked with the client library
  (`config/RISC3DSetup/`).
- **RISC3D module 0.07:** the drivers folder from `RISC3D$Drivers` ends at its
  first space. A value set with a space after it used to be taken whole, so
  no driver was found (seen through TestAgent's `*Set`). Info r0 = 7.
- **!RISC3D 0.07-1** (`out/RISC3D-0.07-1.zip`): RISC3D 0.07, Linux3D 0.06,
  V3DRender 0.16, and `!RISC3DSetup` beside `!RISC3D` at the top of the zip.
  !Boot and !Run RMEnsure 0.07.
- `tools/mkkit.py`: `SRC=/TOP/NAME` puts a file beside the zip's folder.
- **Tested on the Pi 4 under ROL, through TestAgent (20 Nov):**
  - !RISC3DSetup run from `HardDisc4.Test`: every row right on V3D, with
    Mesa 26.1.6. It shows OpenGL 3.1 compatibility (GLSL 1.40), OpenGL ES
    3.1 and 1.1 (GLSL ES 3.10), textures up to 4096, and 186 and 94
    extensions. Refresh works. Screenshot: `docs/images/risc3dsetup.png`.
    Not yet opened from Configure itself.
  - RISC3D 0.07 found the drivers in a folder set with a trailing space.
  - **Kit 38 passed on the GPU** with riscos-risc3d 0.23-1: `sharetest ok`,
    with every check right. The fence made in one thread and waited for in
    the other worked; 200 frames each at once came out with none wrong; the
    first context was destroyed and a new one shared with the second. r3dtest
    ran at 140.2 and 147.8 fps, unchanged.

## 0.12: contexts that share objects, a current context per thread (19 Nov 2026)

For web browsers (riscos-mesa's handoff of 19 November): their drawing library draws with
OpenGL ES in several threads at once, a context each, all sharing one set
of textures and buffers. riscos-mesa does that natively through its own
GPU driver; on RISC OS on Linux it needs RISC3D.

- **!RISC3D 0.06-1** (`out/RISC3D-0.06-1.zip`, md5 b393a9e6…): RISC3D 0.06,
  Linux3D 0.06; V3DRender 0.16 unchanged. !Boot and !Run RMEnsure 0.06.
- **RISC3D module 0.06:**
  - `RISC3D_Open` r0 bit 0: share the objects of context r1. Sent to that
    context's driver (open's r1 bit 0, r2 = its handle), which must have
    registered with flags bit 2; else error &823D03.
  - Register flags bit 2: the driver can share. Info's r4 bit 2: it can
    now (for drivers with bit 1 too, reason 3's r1 bit 0 says). Info r0 = 6.
  - `*RISC3D` says "contexts can share objects", and which contexts share.
- **Linux3D 0.06:** registers with flags 2 | 4. Takes the pid from rol-3d's
  "OK bytes pid" and opens a sharing context on "rol-3d-<pid>". Reason 3
  reads the whole "rol-3d-info" answer (";share" = r1 bit 0). New error
  &823C07 (rol-3d too old). `*Linux3D` shows each context's Linux process
  and what it shares.
- **rol-3d 0.20** (riscos-risc3d 0.23-1, md5 17867493…):
  - Everything a context keeps is thread-local; what a share group has in
    common (EGL, the function table, sync objects) is not.
  - Each context process listens on "rol-3d-<pid>"; a context opened there
    is a thread with an EGL context in the group's share group, made as the
    first one was (its API, config and version). A different API is refused.
  - The helper's own textures and buffers: 128 names per context of a
    group (by slot).
  - Sync objects: one table per group, under a lock. A wait for a fence not
    yet made (its context's thread hasn't reached it) waits up to 2 s.
  - A context of a group that others outlive deletes its own objects and
    EGL context and ends its thread; the process ends with its last.
  - "rol-3d-info" answers end ";share". ROL3D_LEVEL 8.
- **Client 0.12** (`RISC3D-client-0.12.tgz`, md5 3a6ec013…, from
  `tools/mkclient.sh`):
  - `r3d_create_shared (api, major, minor, share)` and `r3d_can_share ()`;
    `R3D_DRIVER_SHARE` (4).
  - A current context per thread: a plain variable while one thread has
    made contexts current (no cost to one thread), a pthread key for every
    other thread once a second one does.
  - Names (textures, buffers, lists) and sync numbers are one set for a
    share group, taken atomically; display lists' records are the group's,
    under its lock.
  - New C library imports: UnixLib's pthread functions (nine).
- **Tests:** `demo/share/sharetest.c` (sharetest, sharetest-host): two
  threads, viewports per thread, 4000 names at once, a texture and a fence
  from one context used in the other (the fence wait path hit every run),
  200 frames each at once, the first context destroyed while the second
  draws, a third sharing the second, an unshared context, an API mismatch
  refused, an OpenGL display list across contexts. Passed on the build
  machine (llvmpipe) ten times; every earlier host test gives the same
  output and pictures as 0.11, with old and new helpers mixed both ways.
  Not yet run on the Pi: kit 38 (`RISC3DTest-38.zip`, md5 35e2ba56…).
- **build.sh** keeps every delivered zip, kit, package and client tarball
  instead of making them again (it used to remake older kits with the
  newest modules).

## 0.11: the allocated SWI chunk and error blocks (18 Nov 2026)

- **Released as !RISC3D 0.05-1** (`out/RISC3D-0.05-1.zip`): RISC3D 0.05,
  Linux3D 0.05, and V3DRender 0.16 (md5 1fb093ae…, at &5AFC0/&823E00; it
  registers by looking up RISC3D_Register by name), with GPU.Licences naming
  0.16. riscos-mesa pinned 0.11 in 20.3.5-22. Notes: docs/releases/0.11.md.

RISC OS Allocations allocated (18 November 2026):
- **RISC3D:** SWI chunk &5AF80, error block &823D00.
- **Linux3D:** error block &823C00.
- **V3DRender:** SWI chunk &5AFC0, error block &823E00.
- **Names:** RISC3D, Linux3D and V3DRender (module and *command), the
  application !RISC3D, and V3DRender's *V3DClock, *V3DDump, *V3DPower and
  *V3DReset.

The owner chose a clean break: no answering the old numbers. Only riscos-mesa's
!MesaLibs needs rebuilding (pin 0.11).

- **RISC3D module 0.05:**
  - RISC3D_Info &5AF80, _Register &5AF81, _Open &5AF82, _Close &5AF83,
    _Sync &5AF84 (were &C3D00-&C3D04);
  - errors &823D00-&823D02 (were &81D300-&81D302);
  - Info r0 = 5.
- **Linux3D 0.05:** registers at &5AF81; errors &823C00-&823C06 (were
  &81D310-&81D316, in the same order).
- **Client library 0.11** (`RISC3D-client-0.11.tgz`): lib/r3d.h's SWI
  numbers. Nothing else changed.
- **!RISC3D's !Boot and !Run** RMEnsure RISC3D 0.05. A program that checks
  should use `RMEnsure RISC3D 0.05`.
- **Docs:** README, the driver guide (section 7 lists the allocations) and
  !Help.
- **V3DRender** must move to &5AFC0 / &823E00 and register at &5AF81
  before the next !RISC3D package (asked of V3DRender).

## Release 0.10 (16 Nov 2026): !RISC3D 0.04-7 with V3DRender 0.15

- The owner: V3DRender should be the latest: 0.15 (md5 229b10e6…; cache
  work that no longer costs YSFlight its frames) replaces 0.13 in GPU.
  `out/RISC3D-0.04-7.zip`. Release 0.10 is 0.04-7 (0.04-6 never published).

## !RISC3D 0.04-6 with V3DRender 0.13

- V3DRender 0.13 (passed on the owner's Pi 4; refuses to start anywhere but
  a Pi 4/400/CM4, before touching hardware) joins Linux3D in !RISC3D.GPU,
  from V3DRender's release (md5 0d13cc21…), kept in `third/V3DRender`. Its
  licence (GPL-2.0-or-later) and notice are in GPU.Licences and GPU.GPL-2;
  !Help says so. `out/RISC3D-0.04-6.zip`: the one package for every system.
- (Superseded before publishing by 0.04-7.) !RISC3D 0.04-6 (RISC3D module 0.04, Linux3D
  0.04, V3DRender 0.13), riscos-risc3d 0.22-1 (rol-3d 0.19), client library
  0.9 (unchanged; RISC3D-client-0.9.tgz).

## !RISC3D 0.04-5: its icon shown (16 Nov 2026)

- The owner: no sprite was given to the Filer. !Boot and !Run now do
  `IconSprites <RISC3D$Dir>.!Sprites` (the Wimp picks !Sprites11 itself on
  high-resolution screens). `out/RISC3D-0.04-5.zip`.

## RISC OS's side by PackMan on ROL too (riscos-risc3d 0.22-1, Linux3D 0.04, !RISC3D 0.04-4; 16 Nov 2026)

- ROL staged RISC3D 0.04-3 in riscos-harddisc 1.0.0058-1 (installed as
  PackMan would, with an adopt list for 0.19-1..0.21-1's unrecorded copy).
- **riscos-risc3d 0.22-1:** Linux's side only (rol-3d, the Mesa pin);
  Depends riscos-harddisc (>= 1.0.0058-1). Its postinst puts back any of
  !RISC3D's files that dpkg removed on the upgrade from 0.21-1 (same paths
  as PackMan's copy), from the staged copy, when PackMan's Status has
  RISC3D installed; never over a file there under either name. Removes the
  PreDesk.RISC3D file it made (Resources boot loads !RISC3D).
- **Linux3D 0.04:** refuses to start where /opt/riscos/rol-3d isn't
  installed (&81D316), as ROL asked: every ROL image now has !RISC3D, and
  without riscos-risc3d programs would be sent to a helper that never comes
  instead of drawing in software.
- **`out/RISC3D-0.04-4.zip`**: !RISC3D with Linux3D 0.04.
- V3DRender 0.12 is NOT added yet: it must first refuse to start without
  V3D (other machines would load it otherwise).

## One RISC3D package for every system (!RISC3D 0.04-3, Linux3D 0.03; 16 Nov 2026)

- The owner: RISC3D managed by PackMan everywhere, ROL included; ROL's
  distribution packages carry it for updates, and the user can update it
  with PackMan; one package for all systems.
- **Linux3D 0.03** refuses to start where IXSupport_LinuxSyscall isn't
  there (error &81D315 "Linux3D is the 3D driver for RISC OS on Linux
  only"), so RISC3D moves on to the next module in GPU.
- **`out/RISC3D-0.04-3.zip`**: !RISC3D with the icon and GPU.Linux3D; the
  same on every system. V3DRender to be added to GPU (asked of V3DRender).
  !Help and GPU.ReadMe say so.

## !RISC3D's icon and the RISC3D logo (16 Nov 2026)

- `art/`: draw.py draws the icon (an isometric cube with a triangle mesh,
  blues) and the logo; mksprites.py writes RISC OS sprite files: 32bpp
  sprites with 8-bit alpha masks (RISC OS 5.21 on). `dist/!RISC3D/!Sprites`
  (!risc3d 34x34 and sm!risc3d 18x18 at 90 dpi) and `!Sprites11` (68x68 and
  36x36 at 180 dpi). Logo: art/RISC3D-logo.png (1200x400), icon at 512 px.
  Not yet in a release: the next !RISC3D zip and riscos-risc3d carry them.

## !RISC3D loads RISC3D at start-up (riscos-risc3d 0.21-1, !RISC3D 0.04-2, kit 37; 16 Nov 2026)

- Kit 36 worked. The owner asked for programs not to need a path to load
  RISC3D: !RISC3D's !Boot (and !Run) now also do
  `RMEnsure RISC3D 0.04 RMLoad <RISC3D$Dir>.RISC3D`, so RISC3D (and through
  it the GPU driver) is there from start-up and programs need nothing in
  their !Run. Module unchanged (0.04).

## !RISC3D: RISC3D finds its own driver (module 0.04, riscos-risc3d 0.20-1, kit 36; 15 Nov 2026)

- The owner: programs' !Run files shouldn't have to name the driver. RISC3D
  is now installed as **!RISC3D in !Boot.Resources**: !Boot/!Run set
  RISC3D$Dir and RISC3D$Path, and it holds the RISC3D module and a folder
  **GPU** with the driver for that machine (each GPU's own package puts it
  there; PackMan allows several packages' files in one folder). A program
  needs only `RMEnsure RISC3D 0.04 RMLoad RISC3D:RISC3D`.
- **RISC3D module 0.04:** after starting (OS_AddCallBack), or at the first
  Info/Open/*RISC3D if that comes first, it loads driver modules from
  `<RISC3D$Dir>.GPU` (or `<RISC3D$Drivers>`, for testing), one at a time
  in directory order, until one registers. A driver whose GPU isn't there
  refuses to start, so RISC3D needs no table of machines. Nothing is loaded
  if a driver has already registered. *RISC3D lists the folder and what
  was tried. Info r0 = 4.
- Reloading RISC3D now reloads Linux3D from GPU, which fixes "Linux3D left
  unregistered after RISC3D is reloaded".
- **riscos-risc3d 0.20-1:** !RISC3D in HardDisc4.!Boot.Resources with
  GPU.Linux3D (TestBed.RISC3D goes); PreDesk.RISC3D runs !RISC3D's !Boot
  and loads RISC3D:RISC3D only (rewritten if it is 0.19-1's or older).
  rol-3d unchanged (0.19).
- `dist/!RISC3D` (the app without a driver) and `out/RISC3D-0.04.zip`, the
  release for a PackMan package. tools/mkkit.py takes SRC=SUB/NAME for
  nested folders.
- Kit 36: Auto (start-up, reload with RMLoad RISC3D:RISC3D only, a draw)
  and a bare !RISC3D for native RISC OS with V3DRender.

## Kit 35: for the Windows Dev Kit 2023 (15 Nov 2026)

- ROL built a Dev Kit test image with riscos-risc3d 0.19-1 and Mesa
  26.1.6 installed (Adreno 690 through freedreno). Kit 35 has kit 34's
  programs with a Dev Kit !ReadMe (nothing to install) and a `devkit`
  script: machine, DRM devices and drivers, GPU/display kernel messages,
  Mesa packages, `rol-3d --check`, linux-tests, lit and litx2 on the GPU
  and in software, and rol-3d's log, into DevKitLog and DevKit-*.png.
  No Pi-only scripts (newmesa, verify, litx). No code changed.

## 0.9: released (15 Nov 2026)

- **Kit 34 on the Pi:** riscos-risc3d 0.19-1 installed, then apt update
  and full-upgrade. apt-cache policy shows libgl1-mesa-dri and
  mesa-libgallium 26.1.6-1~bpo13+1 installed (pin 500; trixie's
  25.0.7 is also 500, and the higher version wins). With Mesa 26.1.6:
  - lit: all six parts right, including the normal not in an array;
  - litx2: all twelve cells right;
  - the TORCS replay: right (livery, cockpit, trees, grass), with no
    texture-matrix line, as 0.19 leaves it off.
- **Earlier in the day (still Mesa 25.0.7, client 0.8 in !MesaLibs):**
  TORCS ran about 24-30 fps by its trace, with 6,000-8,000 GL calls and
  2-4 waits a frame. It then aborted at &691D5CEC (in the !MesaLibs
  libraries) on going back to the menus after the race. The likely
  cause is the closed-context crash fixed in this client (287b6cc).
  It's confirmed once !MesaLibs carries 0.9.
- **Client 0.9 (RISC3D-client-0.9.tgz, tag v0.9):**
  - Arrays from the program's memory are sent from the lowest index
    used (TORCS's strips; with rol-3d 0.8 on, given to Mesa as memory).
  - Closed contexts drop later calls (the exit abort).
  - New r3d_uploads().
  - C library imports are the same as 0.8's.
- **Package:** riscos-risc3d 0.19-1, carrying rol-3d 0.19 and the Mesa
  pin.

## 0.9, continued: Mesa from trixie-backports, pinned; rol-3d 0.19; kit 34 (15 Nov 2026)

- **ROL's answer (RISC3D/handoffs/2026-11-15-rol-mesa-from-backports-pinned.md):**
  - Debian's Mesa from trixie-backports, pinned, carried by
    riscos-risc3d; ROL's images and packages are unchanged.
  - Backports has Mesa 26.1.6-1~bpo13+1 now, not 25.2, so kit 33's
    newmesa fetched 26.1.6 this morning. Its dependencies are all in
    trixie main.
  - riscos-support 1.0.0055-1's /var/lib/riscos/apt-again hook makes
    Updates run apt update and full-upgrade a second time.
- **riscos-risc3d 0.19-1:**
  - Conffiles /etc/apt/sources.list.d/debian-backports.sources and
    /etc/apt/preferences.d/riscos-risc3d-mesa (src:mesa,
    n=trixie-backports, 500).
  - postinst touches apt-again once (marker
    /var/lib/riscos/risc3d-backports) and says how to upgrade by hand.
  - postrm removes both files on remove or purge, and the marker on
    purge. Mesa stays Recommends without a version (apt can't see
    backports at first install).
- **rol-3d 0.19:** mesa_version() reads GL_VERSION. The V3D
  texture-matrix workaround now applies only when V3D runs Mesa below
  25.2, and in that case it logs how to upgrade. Host: the TORCS replay
  is unchanged.
- **Kit 34:**
  - Install, apt update, full-upgrade, then remove /opt/riscos/gl-test.
  - The `verify` script (`check` is kit 21's GL-error logging) prints apt-cache policy and draws lit, litx2 and
    the TORCS replay with the system Mesa. Then TORCS.

## 0.9, continued: Mesa 25.2 draws everything right (kit 33, 15 Nov 2026)

- **Kit 33 on the Pi:** with Debian's Mesa 25.2 from trixie-backports,
  unpacked in /opt/riscos/gl-test (Linux directly):
  - lit: all six parts right, including the normal not in an array.
  - litx and litx2: all cells right.
  - The TORCS replay is right with rol-3d's V3D fix off and with it on.

  So both V3D faults (lit texture coordinates with an identity texture
  matrix or with fog, and the lit colour with a lone normal) are fixed
  between 25.0.7 and 25.2. The way forward is a newer Mesa, not more
  workarounds; how to ship it is the owner's choice.

## 0.9, continued: fog is V3D's second trigger; trying Mesa 25.2 (kit 33, 15 Nov 2026)

- **Kit 32 on the Pi:**
  - ReplayNoFog (0.18's fix, fog dropped) is RIGHT: livery, cockpit,
    trees, grass.
  - litx2 on the GPU is right for: nudged alone; fog from GL_FOG_COORD;
    a colour array; fog with GL_LIGHT0 off; unlit with fog.
  - It's wrong for every lit, nudged FRAGMENT_DEPTH fog (linear,
    NICEST, EXP) and for not nudged with fog.
  - Normal not in an array: plain colour with MODULATE but right with
    REPLACE, so the lit colour is wrong there, not the texture
    coordinates. Software: all right.
- **Mesa release notes:**
  - 25.0.0 switched the fixed-function vertex program to IO intrinsics.
  - 25.1.0: "v3d/compiler: Fixup output types for all 8 outputs".
  - 25.2.3: fog scale clamp.
  - 25.3.0: "st/glsl: fix packed uniform handling in
    st_nir_lower_fog()".

  Debian has mesa 25.2.x in trixie-backports.
- **Kit 33:** `newmesa` script (no package):
  - Downloads mesa-libgallium, libegl-mesa0, libgbm1 and
    libgl1-mesa-dri from trixie-backports, plus any dependency the Pi
    lacks (LLVM), without installing them.
  - Unpacks them into /opt/riscos/gl-test and removes the backports
    source again.
  - Runs gl1test-linux lit/litx/litx2 and the TORCS replay (with
    ROL3D_TEXMAT=0, then default) with LD_LIBRARY_PATH,
    __EGL_VENDOR_LIBRARY_DIRS, LIBGL_DRIVERS_PATH and GBM_BACKENDS_PATH
    pointing at it.
  - Writes NewMesa-*.png and NewMesaLog.

  If 25.2 is right, rol-3d can carry it in /opt/riscos/gl (its private
  Mesa path).

## 0.9, continued: 0.18 fixes the lit test but not TORCS; gl1test litx2; kit 32 (15 Nov 2026)

- **Kit 31 on the Pi (rol-3d 0.18, "texture matrices kept off the
  identity ..., 8 units"):** lit parts 1-5 now draw right through RISC3D.
  Part 6 (normal not in an array) is still one plain colour. The TORCS
  replay and TORCS itself are unchanged.
- **The TORCS recording's draws:** 500,401 glDrawElements, lit and
  textured, with normal, texture and vertex arrays (lit part 2's case);
  the rest unlit, or glDrawArrays with T V. Current colour from
  glColor4fv (colour material). Fog linear is on, which lit/litx don't
  have.
- **gl1test litx2 (new):** twelve lit cells with the 0.18 nudge applied
  by the test itself (the direct build doesn't go through rol-3d):
  - nudged, then with linear fog, fog with GL_NICEST, GL_EXP fog, and
    fog from GL_FOG_COORD;
  - normal not in an array (also with REPLACE), a colour array, and fog
    with normal not in an array;
  - not nudged with fog, nudged with fog and GL_LIGHT0 off, unlit with
    fog.

  Host: through RISC3D = direct (8befd9f3).
- **Kit 32:**
  - `litx2` script: gl1test-linux litx2 on the GPU and in software.
  - `replay`: the TORCS recording with 0.18, as normal and with
    ROL3D_REPLAY=nofog.
  - No package (0.18-1 stays).

## 0.9, continued: V3D's lit-texture bug worked round in rol-3d 0.18; kit 31 (15 Nov 2026)

- **Kit 30 on the Pi** (Linux's Mesa directly, 3.1 compat; the same
  with MESA_GL_VERSION_OVERRIDE=2.1):
  - Right on the GPU: unlit, GL_LIGHT0 off, a texture matrix scaled by
    1.0001, and GL_OBJECT_LINEAR texgen.
  - Wrong: glBegin/glEnd, VBO, 4-component texture coordinates, local
    viewer, two-sided and flat shading. Separate specular is worse
    still: one plain colour.
  - Software: all right.

  So Mesa 25.0.7 on V3D loses fixed-function texture coordinates when
  lighting is on, a light is enabled, and the texture matrix is the
  identity (the pass-through case).
- **rol-3d 0.18 (riscos-risc3d 0.18-1):** on V3D only (GL_RENDERER
  contains "V3D"; `ROL3D_TEXMAT=0` off, `=1` on anywhere), on desktop
  compat contexts (and ES1, which runs on one), every texture matrix left
  at the identity goes to Mesa as diag(1, 1, 1.00000012, 1). For 1D/2D
  textures the coordinates are the same; for 3D and cube ones, r
  changes by 1 part in 8 million.
  - Set for every unit (GL_MAX_TEXTURE_COORDS) when the context is
    made.
  - Checked again after texture-mode matrix ops (load, mult, translate,
    rotate, scale, frustum, ortho, pop).
  - All units checked again after glPopAttrib, glCallList(s) and the
    EXT_dsa glMatrix*EXT ops.

  The library keeps the program's own matrices, so reads still give the
  identity. A wrapper around dispatch (dispatch_main) does it; the
  replay uses it too.
- **Host, with ROL3D_TEXMAT=1 forced:** gl1test scene and answers, lit
  (3ab4b9dc), litx (68955b26), multi (8e153fe7), estest all, gl3test
  all, targettest and the TORCS replay are all identical to off.
- **Kit 31:** install 0.18-1. `Lit` (through RISC3D) and `replay` (the
  TORCS recording on the GPU, as normal) should both now be right; then
  TORCS itself.

## 0.9, continued: a bug in the Pi's Mesa; gl1test litx; kit 30 (15 Nov 2026)

- **Kit 29 on the Pi:** LitLinuxPicture (Linux's own Mesa, no RISC OS)
  = LitPicture (through RISC3D). Unlit is right; all five lit parts lose
  their texture coordinates: horizontal stripes, and a plain colour
  with the normal not in an array. ReplayNoSpec and ReplayNoEmis are
  still wrong. So it's a bug in Debian's Mesa 25.0.7 on V3D with
  GL_LIGHTING, not RISC3D's. No matching report or fix found in Mesa's
  release notes.
- **gl1test litx (new):** twelve variations of lit part 2, to find one
  V3D gets right:
  - as lit part 2, and unlit;
  - glBegin/glEnd, VBO arrays, 4-component texture coordinates;
  - GL_LIGHT0 off, local viewer, two-sided, separate specular;
  - texture matrix scaled by 1.0001, GL_OBJECT_LINEAR texgen, flat
    shading.

  Host: through RISC3D = Mesa directly (68955b26).
- **Kit 30:** `litx` script runs gl1test-linux litx on the GPU, on the
  GPU with MESA_GL_VERSION_OVERRIDE=2.1, and in software. No new package
  (still 0.17-1, not carried).

## 0.9, continued: it's lighting; rol-3d 0.17 and gl1test lit narrow it down; kit 29 (14 Nov 2026)

- **Kit 28 on the Pi:** ReplayNoLight and ReplayNoFogLight are right (car
  livery, cockpit, trees). ReplayNoFog and ReplayNoColMat are as wrong as
  before. So the fault needs GL_LIGHTING on: V3D (Mesa 25.0.7) draws
  TORCS's textures wrongly when lit.
- **TORCS's lighting (from the recording):**
  - GL_LIGHT0 directional at (0, -15000, 10000, 0), set before the
    camera; ambient 0.2, diffuse 1, specular 0.1.
  - Colour material front-and-back, ambient-and-diffuse.
  - Car material: ambient 0.8, specular 0.5, shininess 50, emission
    0.4/0.2. Another material: specular 1, shininess 0, emission 0.
  - Two-sided off, single colour; normals in client arrays.
- **gl1test lit (new):** draws a plane as TORCS draws it (client arrays,
  Push/PopClientAttrib, strips, a 128x128 mipmapped texture with every
  level, MODULATE), with TORCS's light. Six parts: unlit, car material,
  specular 1 with shininess 0, no specular, no colour material, normal
  not in an array. Writes a PNG (gl1test's own writer). Host: through
  RISC3D = Mesa directly, byte for byte (3ab4b9dc).
- **rol-3d 0.17 (riscos-risc3d 0.17-1):** ROL3D_REPLAY nospec and noemis
  (glMaterialfv/glLightfv GL_SPECULAR or GL_EMISSION given as black).
  Host: the unchanged replay is identical; both variants differ.
- **Kit 29:**
  - `Lit` obey file (RISC3D).
  - `litlinux` script (Linux's Mesa directly). It's not called `lit`,
    because RISC OS names ignore case and it would clash with `Lit`.
  - `replay` writes ReplayNoSpec and ReplayNoEmis.

## 0.9, continued: textures right on the GPU; rol-3d 0.16 tries fog and lighting; kit 28 (14 Nov 2026)

- **Kit 27 on the Pi (recording ctx-477, 3,359,686 commands):** texcheck
  on V3D: 909 levels read back the same and 9 differ, all texture 156,
  just as in software and on the host. Both GPU test cards (mipmapped
  and level 0) match the software ones. So V3D stores and samples every
  texture right in a plain state. The fault comes from state that TORCS
  has on while drawing: the cards had lighting, fog, alpha, blend,
  culling, colour material and so on off, REPLACE, and identity
  matrices.
- **What TORCS has on:** linear fog (start 300, end 600, glFogi mode
  GL_LINEAR, colour), lighting with GL_LIGHT0 and GL_COLOR_MATERIAL
  (front-and-back, ambient-and-diffuse), single colour, smooth shading.
  The prime suspect is fog: a fog value per vertex next to the texture
  coordinates, and the stripes look like t read from something that
  barely changes. gl1test's Track (right on the Pi) has no fog.
- **rol-3d 0.16 (riscos-risc3d 0.16-1):** ROL3D_REPLAY nofog, nolight and
  nocolmat (that glEnable dropped). Host: the unchanged replay is
  identical to 0.15's; the variants differ as expected.
- **Kit 28:** `replay` writes ReplayNoFog, ReplayNoLight, ReplayNoColMat
  and ReplayNoFogLight (GPU).

## 0.9, continued: rol-3d 0.15 checks textures on the GPU; kit 27 (14 Nov 2026)

- **Kit 26 on the Pi:** only ReplaySoft is right. Imm, NoPush, Clamp,
  Sized, NoAlpha and All are all as wrong as ReplayGPU, so vertex
  arrays, Push/PopClientAttrib, GL_CLAMP, unsized formats and alpha test
  are ruled out. (The machine rebooted once around the run; cause
  unknown.)
- **The pattern:** each texture looks like one row stretched across the
  surface (trees in vertical stripes, grass in streaks, the car the
  colour of one yellow row). The HUD text and dials are right in every
  GPU picture, and they're textures without mipmaps. The car's texture
  (171 in the build machine's recording) is an ordinary 512x512 RGBA
  with levels 0-9, LINEAR_MIPMAP_LINEAR and REPEAT, and every upload
  carries exactly the bytes its size needs.
- **rol-3d 0.15 (riscos-risc3d 0.15-1):** `ROL3D_REPLAY=texcheck` keeps
  every 2D level uploaded. At the first frame written, it reads each
  level back (glGetTexImage, at the upload's alignment) and logs any
  difference or size mismatch. It then writes `-cardmip` (every texture
  in a 48-pixel grid, sampled as the program set it, with lighting, fog
  and so on off) and `-cardbase` (level 0 only).

  Host: 909 levels the same, 9 differ (all texture 156, TORCS's
  GL_COMPRESSED_RGBA test texture in GL_BYTE, expected). Card right. The
  frame picture is unchanged.
- **Kit 27:** `replay` runs texcheck on the GPU and in software.

## 0.9, continued: rol-3d 0.14 replays with one thing changed at a time; kit 26 (14 Nov 2026)

- **Kit 25 withdrawn** (never run). It replayed with arrays in buffers,
  but the owner had already run TORCS that way in kits 20 and 21, and it
  was just as wrong. So the memory path isn't the cause.
- **rol-3d 0.14 (riscos-risc3d 0.14-1):** `--replay` writes PNG
  (uncompressed, no zlib needed). The owner's PPM uploads had every
  byte above 127 replaced, so the PNGs avoid that.
  `ROL3D_REPLAY=` takes a list of changes:
  - `imm`: glDrawElements from arrays in memory drawn as glBegin/glEnd
    (unit 0, float arrays).
  - `nopush`: glPush/PopClientAttrib's array enables kept by rol-3d.
  - `clamp`: GL_CLAMP as GL_CLAMP_TO_EDGE.
  - `sized`: internal formats 1-4 and GL_RGB(A)/GL_COMPRESSED_RGB(A) as
    sized formats.
  - `noalpha`: alpha test never enabled.
  - `nomip`, `nohint`: as 0.13.

  Host (llvmpipe): the unchanged replay's PNG is identical to 0.13's
  picture. `imm` is identical too (500,401 draws done as glBegin/glEnd,
  none left). `all` differs only where alpha test matters.
- **Kit 26:** `replay` writes ReplayGPU, Imm, NoPush, Clamp, Sized,
  NoAlpha, All and Soft.

## 0.9, continued: kit 25 tests arrays in buffers on the GPU (14 Nov 2026; withdrawn, see above)

- **Kit 24 on the Pi:** ReplayNoHint-240 is identical to ReplayGPU-240
  byte for byte, so TORCS's GL_FASTEST hint isn't the cause.
  ReplayNoMip-240 has sharper scenery, but the car is still plain yellow
  and the trees are still striped, so mipmaps aren't the main cause either.
- **What the recording holds:** TORCS draws with client arrays (vertex
  3 floats, normal 3 floats, texture coordinates 2 floats, stride 8),
  about 500,000 glDrawElements calls each inside glPushClientAttrib /
  glPopClientAttrib. The picture looks like texture coordinates read
  wrongly on V3D. Since 0.9, rol-3d gives these arrays to Mesa as memory.
  llvmpipe takes them directly, but V3D has Mesa copy them into buffers
  (u_vbuf), so this is where the two drivers differ.
- **Kit 25:** riscos-risc3d 0.13-1 unchanged. `replay` writes ReplayGPU,
  ReplayBuffers (/riscos/3d/uploads = buffers, as 0.8),
  ReplayBufNoMip and ReplaySoft.

## 0.9, continued: TORCS drawn wrongly only by the Pi's GPU; kit 24 (14 Nov 2026)

- **TORCS recorded on the Pi (ctx-477.r3d, 3,462,636 commands, 250
  frames, 335 MB):** replayed on the build machine (llvmpipe), frame 240
  is right: the car's livery, number and cockpit. Replayed on the Pi in
  software (ROL3D_SOFTWARE + LIBGL_ALWAYS_SOFTWARE): the same picture (22
  pixels differ). Replayed on the Pi's GPU (the owner's PNG of it): the plain yellow car
  and smeared scenery, as TORCS showed. (The PPMs as uploaded here were
  altered in transit, so looked garbled; the owner's own PNG is right.)
  So the commands
  RISC3D passes on are right, and the Pi's GPU driver (V3D, Mesa 25.0.7)
  draws something in them differently.
- **rol-3d 0.13:** replay reads back every frame (as the program's
  frames were; before, only the saved ones, so V3D could gather many
  frames into one job). It can also
  leave out mipmaps (`ROL3D_REPLAY_NOMIP`: mipmapped min filters become
  GL_LINEAR) or glHint (`ROL3D_REPLAY_NOHINT`: TORCS sets
  GL_PERSPECTIVE_CORRECTION_HINT to GL_FASTEST), to find what V3D gets
  wrong. Host: replay unchanged byte for byte.
- **Kit 24:** riscos-risc3d 0.13-1; `replay` writes ReplayGPU, ReplayNoMip,
  ReplayNoHint and ReplaySoft.

## 0.9, continued: kit 23 records TORCS (14 Nov 2026)

- **Kit 22 on the Pi (14 Nov):** riscos-mesa's texture-load and
  multitexture tests pass on the GPU (all builds), and TORCS's own trace
  shows every texture uploaded with all levels and no error. rol-3d's
  log: 208 textures in all contexts, every mipmapped one complete, all on
  unit 0. So the yellow car is not textures arriving incomplete.
- **rol-3d 0.12 (riscos-risc3d 0.12-1):** `/riscos/3d/rec/` (a directory
  anyone can write to) makes each new context record every command it
  gets (opcode, count, argument words; data that came ahead included) to
  `ctx-<pid>.r3d`, up to `/riscos/3d/rec/frames` frames (default 200) or
  1 GB; flushed at each frame and glFinish. `rol-3d --replay file prefix
  [frames|/n]` draws a recording again (a context in memory, no display)
  and writes frames as PPM. Host: gl1test multi recorded and replayed =
  its own picture byte for byte.
- **Kit 23:** `record on|off|list` and `replay` scripts (the GPU, then
  LIBGL_ALWAYS_SOFTWARE).

## 0.9, continued: exit fix, kit 22 logs TORCS's textures (14 Nov 2026)

- **Kit 21 on the Pi (14 Nov):** TexResults = TexLinuxResults exactly.
  TORCS's check log (60 frames): no GL errors, and no glActiveTexture or
  glClientActiveTexture. I told riscos-mesa those calls were being lost;
  they checked (`MESA/handoffs/2026-11-14-mesa-risc3d-arb-names-ok-exit-abort.md`)
  and the ARB names do reach RISC3D (their multitex test under QEMU).
  TORCS on RISC OS runs with one texture unit unless -M, so the missing
  calls are probably just TORCS not making them. Not the cause, then.
- **Fixed: the abort at exit** riscos-mesa found. `close_all` (the
  client's atexit handler) closed each context but left its handle and
  `cur`; freeglut's own handler, run after it, released its context and
  flushed into the unmapped ring (r3d_put_slow -> publish). Now a closed
  context's handle is -1 and `cur` goes back to none, so later calls are
  dropped; kick, publish and the debug delivery also check. This is
  probably TORCS's abort when leaving the race too. Host: a program
  whose earlier atexit handler draws after close_all ends cleanly.
- **rol-3d 0.11 (riscos-risc3d 0.11-1):** with `/riscos/3d/check`, each
  glTexImage2D (unit, texture, level, internal format, size, format,
  type) and min filter / base / max level / generate-mipmap parameter is
  logged (at most 4,000 lines), to see which textures are incomplete.
- **Kit 22:** `RISC3DTest-22.zip` with riscos-risc3d 0.11-1.

## 0.9, continued: kit 21, rol-3d checks what TORCS sends (14 Nov 2026)

- **Kit 20 on the Pi (14 Nov):** Track's parts through RISC3D = Linux's
  own for untextured strips (90365d90) and lines (f4f9c53d); textured
  strips differ (520c3f2d vs 3dee8687), but only in 18 of 76,800 pixels
  by up to 42 (texture filtering at edges): the same in all three ways
  (0.8's library, buffers, memory). Track is drawn right. Memory way:
  18.9 fps (Linux 31.4). So TORCS's missing details and textures come
  from something Track doesn't do.
- **rol-3d 0.10 (riscos-risc3d 0.10-1):** `/riscos/3d/check` makes each
  new context log GL's errors after each command (not between glBegin
  and glEnd; at most 400), the functions Linux's GL hasn't got, and how
  many of each command came (at frame 60, then every 600), to the log
  only. The program's glGetError then sees no errors.
- **The owner's screenshots (14 Nov):** through Linux3D the car is plain
  yellow (no livery, no cockpit) and the scenery's textures are smeared;
  in software all is right. That looks like textures not applied
  (incomplete, or the wrong texture coordinates).
- **gl1test multi:** TORCS's grVtxTable multitexture drawing (the car in
  immediate mode with glMultiTexCoord2fv for units 0, 2, 1 and texture
  matrices on units 1 and 2; the track's arrays for units 0-2 under
  glPushClientAttrib with glDrawElements strips; unit 0 alone after).
  **gl1test bigtex:** 1024/512/256 RGBA and RGB textures with every
  mipmap level given, drawn at four sizes. Both = Mesa directly on the
  build machine.
- **Kit 21:** `RISC3DTest-21.zip`, with the `check` script and a Textures
  test (TexResults vs TexLinuxResults).

## 0.9, continued: kit 20 to find what TORCS draws wrongly (14 Nov 2026)

- **Kit 19 on the Pi (14 Nov):** Track 2.4 fps with 0.7's way (buffers),
  18.9 with 0.8's (memory), Linux directly 26.4; 0.8's library 8.6.
  TORCS 10-13 fps through RISC3D (software 7-10), but drawn wrongly:
  details missing and textures not applied (riscos-mesa's software draws
  it right). Track's picture also differs from Linux's own (5f2b9680
  against 4b0dddda) in all three ways, so not only the new path.
- **rol-3d 0.9 (riscos-risc3d 0.9-1):** `/riscos/3d/uploads` saying
  "buffers" goes back to 0.7's way, read by each new context, so a real
  program can be compared both ways without a restart. An update's
  postinst says not to reload the modules (unchanged); reloading RISC3D
  alone had left Linux3D unregistered on the Pi.
- **gl1test track** writes a hash for each part (strips untextured,
  strips textured, lines from a first vertex) and saves the picture
  (TrackPic8/B/M, TrackLinuxPic).
- **Kit 20:** `RISC3DTest-20.zip` with riscos-risc3d 0.9-1, the `uploads`
  script; `watch` dropped (the loading was UnixLib's).

## 0.9: arrays from a program's memory sent once, not once a strip; kit 19 (13 Nov 2026, in testing)

The ROL conversation reported (`RISC3D/handoffs/2026-11-13-rol-torcs-slow-through-risc3d-pi4.md`)
that TORCS on the owner's Pi 4 ran at 7.9 fps through RISC3D, at 100% of
the processor and slower than in software, and took 460 s to load the
track, slower and slower as it went.

- **The race: every strip sent its object's arrays again.** TORCS (plib's
  ssg, `grVtxTable::draw_geometry_array`) draws each object as many
  triangle strips with glDrawElements, indices in its memory, all from
  one set of arrays in its memory. The library sent each draw all the
  arrays from vertex 0 up to its highest index, so an object of S strips
  sent about S/2 times its arrays. With gl1test's track (60 objects of 39
  strips of 2400 vertices), that's 94 MB a frame.
  - **The library (0.9)** now sends only the vertices from the lowest to
    the highest index. The indices are moved down to match (in the copy
    it sends). glDrawArrays and glDrawArraysInstanced from a first vertex
    are moved to vertex 0 the same way.
  - It does this only when every enabled array is in the program's
    memory (none in a buffer object), no shader is in use (gl_VertexID
    would change: glUseProgram and glBindProgramPipeline are now
    tracked), and no primitive restart at a chosen index. Arrays with a
    divisor are sent as before.
  - The build machine (llvmpipe): track 16.0 fps before, 30.7 after
    (Mesa directly 21.9). Pictures identical.
- **rol-3d 0.8 (riscos-risc3d 0.8-1):** arrays and indices from the
  program's memory are given to Linux's Mesa as memory, as a Linux
  program gives them. Mesa streams them into one buffer of its own. 0.7
  made a fresh buffer object (glBufferData) for every array of every
  draw.
  - It doesn't do this with a vertex array object bound, in a context
    without the compatibility profile, or for GLES 1.1's point size array
    (es1.c reads that from a buffer).
  - New own op OP_UPLOADS (0x7F04) and `r3d_uploads(0|1)` choose the way,
    for comparing. ROL3D_LEVEL 7.
  - On llvmpipe the two ways are about equal; the Pi's driver is what
    matters (kit 19 measures both).
- **The proxy query** in the report ("proxy width 0" for 2048x512) is
  TORCS's own: grtexture.cpp sets the width to 0 without asking when a
  size is over its own limit (512). Not RISC3D's.
- **Loading:** TORCS's loader makes few GL calls (a proxy query, a
  glTexImage2D a mipmap level, the RISC OS port's two
  glGetTexParameteriv). gl1test track's texture part does the same 200
  times: no slowing on the build machine. Kit 19's `watch` script logs
  Linux's memory, swap and busiest processes every 5 s while TORCS loads.
- **gl1test track:** the TORCS pattern, plus a row of each object drawn
  with glDrawArrays from a first vertex. It runs the frames with 0.8's
  library (`gl1test08`, built from tag v0.8), then 0.9's both ways. On
  the build machine every combination of library 0.8/0.9 and helper
  0.7/0.8 gives the same answers and pictures in estest, gl3test,
  targettest and gl1test.
- **Kit 19:** `RISC3DTest-19.zip` with riscos-risc3d 0.8-1. Adds Track,
  `watch`, and the track in linux-tests (TrackLinuxResults).

## 0.8: RISC3D_Info says when Linux draws in software; kit 18 (13 Nov 2026)

- **Kit 18 on the owner's Pi 4 (13 Nov):** InfoResults says "driver flags:
  0", r3d_available 1, and *RISC3D "Driver: Linux3D (Linux's graphics
  driver), drawing on a GPU". A first run without the ", drawing ..." was
  before the new modules were loaded. Released: tag v0.8,
  `RISC3D-client-0.8.tgz`, riscos-risc3d 0.7-1 (the kit's).


riscos-mesa asked (`MESA/handoffs/2026-11-13-mesa-risc3d-0.7-osmesa-routed.md`).
In QEMU, and on any Linux machine without a GPU driver, RISC3D's
renderer is Linux's Mesa in software. Through RISC3D that is far slower
than riscos-mesa's own renderer, because every frame is copied back:
osmesatest's lit cube ran at 23.8 fps against 500.

- **rol-3d 0.7:** a second abstract socket, "rol-3d-info", answers with
  "GPU <renderer>" or "software <renderer>".
  - It's found once per helper by a child that makes a context as a
    renderer would (as RISC OS's user).
  - It counts as software with no render node, or with llvmpipe,
    softpipe or swrast as the renderer.
  - It's logged as "draws with: ...". The first answer takes about
    0.3 s on the build machine; later ones are immediate.
- **Linux3D 0.02** registers with flags bit 1, "may draw in software:
  ask". Entry reason 3, "describe", reads rol-3d-info and returns 1 for
  software, 0 for GPU, or 2 if it's not known (no helper, or rol-3d older
  than 0.7).
- **RISC3D module 0.03:**
  - RISC3D_Info's r4 bit 1 is set when the driver a new context would
    get says software now. It asks at each Info; r0 is 3.
  - *RISC3D says "drawing in software", "drawing on a GPU" or "not
    known yet".
  - A driver without bit 1 is never asked, so V3DRender needs no change.
- **The library:** `r3d_driver_flags ()` returns RISC3D_Info's flags for
  the driver a new context would get, or -1 if there is none.
  `R3D_DRIVER_SOFTWARE` is 2 and `R3D_DRIVER_DRM` is 1. `r3d_available`
  is unchanged: whether to keep software is riscos-mesa's decision. No
  new C library functions.
- **r3dinfo** (`demo/info`): prints the flags. On the build machine,
  against llvmpipe, it says "draws in software".
- Package riscos-risc3d 0.7-1 (rol-3d 0.7, the two modules); kit 18
  (`RISC3DTest-18.zip`, Info obey).

## 0.7: drawing into the program's own buffer (OSMesa's way); kit 17 (13 Nov 2026)

- **Kit 17 on the owner's Pi 4 (13 Nov):** TargetResults = TargetExpected
  (riscos-mesa's OSMesa) in all 24 lines, with no copy warnings. estest's
  es2 picture is 379eda74 through RISC3D and from Linux's Mesa directly.
  GL3 unchanged from kit 16. Released: tag v0.7, `RISC3D-client-0.7.tgz`
  (riscos-risc3d stays 0.6-1).


The owner: programs should use RISC3D automatically wherever it is
there, programs calling OSMesa directly too. That routing is riscos-mesa's
(its libOSMesa); this is what it needs from RISC3D.

- **`r3d_target (ctx, buffer, width, height, format, row_length, y_up)`**
  makes the program's buffer the context's framebuffer 0, as
  OSMesaMakeCurrent does. The frame is copied into it at glFinish and
  glFlush when anything was sent since the last copy, and at
  `r3d_target_copy`. The renderer keeps its own framebuffer, so nothing is
  lost between copies, as with OSMesa's single buffer.
  - It takes OSMesa's formats and its values: RGBA (no conversion when
    top row first and no row length), BGRA, ARGB, RGB, BGR and RGB_565,
    with a row length and either row order.
  - RGB and BGR follow riscos-mesa's OSMesa (Mesa 20.3.5) as it is:
    OSMESA_RGB is blue, green, red in memory, and OSMESA_BGR is red
    first. 565 is rounded as Mesa rounds.
  - glFinish and glFlush are noted (TRACK) for it. A glFinish with nothing
    new sent copies nothing.
- **targettest** (`demo/target`): the same scene in all six formats, both
  row orders, with and without a row length (24 cases), first after
  glFinish, then redrawn and after glFlush. Built with -DOSMESA it runs
  riscos-mesa's own OSMesa (20.3.5 and its patches, built on the host).
  On the build machine every sum is the same as OSMesa's. Kit 17 carries
  OSMesa's answers as TargetExpected.
- **No new C library functions in the library** (riscos-mesa's request:
  a mixed program exports only what it was linked with). The split for
  glGetStringi no longer uses strtok, and glGetInteger64v no longer needs
  libgcc's __fixdfdi. `nm -u` of the library is 0.4's list again.
- **estest:** GL_ARRAY_BUFFER is unbound before the instancing part's
  arrays in the program's memory. Without that, `v + 4` was an offset
  into the earlier buffer, out of range (found by riscos-mesa). The es2
  picture changes on both sides.
- rol-3d unchanged (0.6), so the package stays riscos-risc3d 0.6-1. Kit 17
  (`RISC3DTest-17.zip`) carries kit 16's copy.

## 0.6: GL_EXT_direct_state_access; kit 16 (13 Nov 2026)

- **Kit 16 on the owner's Pi 4 (13 Nov):** gl3test all through RISC3D =
  Linux's Mesa directly, every line after the versions, all three parts:
  es3 79116525, gl3 320569a2, dsa 310251cb. The Pi's Mesa has
  GL_EXT_direct_state_access with OpenGL 3.1 compatibility. Released:
  tag v0.6, `RISC3D-client-0.6.tgz`, riscos-risc3d 0.6-1 (the kit's).


Step 3 of 3 of full coverage: with it RISC3D carries every function
riscos-mesa's Mesa 20.3.5 offers (`docs/surface/missing-now.txt`: none
missing in GL 2.1, GLES 1.1 or GLES 2.0).

- **gen.py:** GL_EXT_direct_state_access's 255 functions. Those gl.xml or
  the suffix makes another name for a function carried already travel as
  it (glProgramUniform4fEXT as glProgramUniform4f, glEnableIndexedEXT as
  glEnablei...); the rest travel as themselves, not as OpenGL 4.5's
  (glNamedBufferData and the like differ, and a 3.1 renderer may not have
  them). 1189 functions (218 by hand), 484 other names.
- **Sent as they are** (rol-3d calls Mesa's own, compatibility profile):
  texture and unit parameters, environments and generation, storage,
  copies, buffers' parameters and copies, programs (ARB and GLSL),
  renderbuffers, framebuffers, the vertex attribute formats and bindings.
- **Done here as the bound object's function, the object bound for the
  call**, where state is kept here or the program's memory is read:
  - images by texture name (glTextureImage2DEXT...) and their gets:
    OP_TEMP_BIND (texture or buffer, target, name) .. OP_TEMP_END, new
    commands: rol-3d binds it and puts the old binding back after. So
    the unpack and pack settings and pixel buffers work as for
    glTexImage2D.
  - a unit's images and the like (glMultiTexImage2DEXT...): that unit
    made active and back.
  - matrices by stack (glMatrixLoadfEXT...): the kept stacks, through
    glMatrixMode and back (GL_TEXTUREi: that unit's).
  - buffers by name (data, sub data, gets, mapping, flushing, clearing):
    bound as GL_COPY_WRITE_BUFFER for the call; a mapping is kept under
    the buffer's own key.
  - vertex array objects' arrays by name (glVertexArrayVertexOffsetEXT,
    enabling, divisors, pointer gets): the object bound, and the buffer.
  - the client's arrays by unit (glMultiTexCoordPointerEXT,
    glEnableClientStateIndexedEXT...), glClientAttribDefaultEXT (the kept
    state reset too) and glPushClientAttribDefaultEXT.
- **Framebuffer 0 by name** (glFramebufferDrawBufferEXT (0, GL_BACK),
  glGetFramebufferParameterivEXT (0, ...), the attachments): rol-3d's own
  framebuffer, with its buffer names.
- **Arrays' state kept here answered here:** GL_VERTEX_ARRAY_SIZE and the
  other fixed-function arrays' sizes, types and strides (an array in the
  program's memory reaches the renderer only with each draw, so the
  renderer's answer was the last one drawn). The arrays start with
  OpenGL's defaults.
- **Levels:** OP_CONTEXT's reply says what rol-3d takes (word 3: 6 from
  0.6). With rol-3d 0.5 the library offers 0.5's extensions
  (`r3d_exts_gl_05`), with 0.4 0.4's.
- **gl3test dsa** (and `all`, which the kit runs): matrices by name with
  another stack current, a texture by name from the program's memory with
  a row length and read back, a unit's texture and environment, texture
  coordinates in the program's memory by unit, buffers by name with a
  mapped range flushed, a vertex array object's arrays by name and drawn,
  client defaults pushed and popped, framebuffers by name and
  framebuffer 0's draw buffer. On the build machine: every line and the
  picture as Mesa directly. 0.6's library with rol-3d 0.5 says "direct
  state access: no" and the rest unchanged; 0.5's library with rol-3d
  0.6, and 0.6's with 0.4, as before.
- rol-3d 0.6. Kit 16 (`RISC3DTest-16.zip`) with riscos-risc3d 0.6-1.

## 0.5: OpenGL 3.0/3.1 and GLES 3.0/3.1; kit 15 (13 Nov 2026)

- **Kit 15 on the owner's Pi 4 (13 Nov):** gl3test through RISC3D = Linux's
  Mesa directly, every line after the versions: es3 picture 79116525, gl3
  picture 320569a2 both ways. The Pi gives OpenGL ES 3.1 and OpenGL 3.1
  with the compatibility profile (Mesa 25.0.7, V3D 4.2.14.0); compute,
  transform feedback, sync objects, indirect draws on the GPU. estest's
  GLES 2 part on Linux unchanged (f6971244); ES, Cube, Test, GL and
  Overlay on RISC OS as with kit 13 (the owner). Released: tag v0.5,
  `RISC3D-client-0.5.tgz`, riscos-risc3d 0.5-1 (the kit's).


Step 2 of 3 of full coverage (`claude/risc3d-full-coverage-plan.md`).

- **gen.py:** OpenGL 3.0 and 3.1's functions, GLES 3.0 and 3.1's, and
  those of every extension in riscos-mesa's GL 2.1 list but
  EXT_direct_state_access (step 3), after the earlier ones (opcodes
  unchanged). 989 functions (134 by hand), 467 other names.
  - A new way to travel, "mixed": arrays in and out together, answers
    of any length (names, logs, resource queries). Strings arrays go as
    a count then each string (`r3d_strs`, `unpack_strs`); GLintptr and
    GLsizeiptr arrays as words, widened at the other end; 64-bit
    arguments as two words. Lengths gl.xml gives as COMPSIZE of
    something other than pname are in its `LEN` table; a GLchar name's
    is its length.
  - Parameters named like the generated code's own variables (`a`,
    `r`...) get a `_`.
  - r3d_exts.h also has 0.4's lists (`r3d_exts_gl_04`,
    `r3d_exts_gles2_04`): the library offers those when rol-3d is older
    than 0.5, whose functions stop there.
- **Versions.** OP_CONTEXT carries the version asked for (word 1);
  rol-3d answers with its context's (word 2). The library gives the lower
  of that and what the stream carries: OpenGL up to 3.1, GLES up to 3.1
  (2.0 where GLES runs on desktop OpenGL), GLES 1.1. GL_VERSION, the GLSL
  version (1.40, "OpenGL ES GLSL ES 3.10"...), GL_MAJOR_VERSION and
  GL_MINOR_VERSION follow it. `r3d_create_version (api, major, minor)`
  fails, with the renderer's version in r3d_error, if that is lower.
- **OpenGL 3.1 without the compatibility profile,** for drivers whose
  compatibility profile is older than what is asked for. rol-3d makes the compatibility context first,
  and a 3.1 one (EGL_CONTEXT_MAJOR/MINOR_VERSION) if that is too old for
  what was asked. In such a context:
  - glGenBuffers and glGenTextures ask the renderer for its names (one
    wait), as it takes no others; rol-3d's own buffers and its frame's
    texture are names it was given too (`priv_name`).
  - glGetString (GL_EXTENSIONS) gives none (as Mesa); rol-3d joins
    glGetStringi's for the library's own use.
- **glGetStringi, GL_NUM_EXTENSIONS:** the library's own list (the
  carried ones), split.
- **Sync objects:** a number in the program, rol-3d's GLsync in a table
  (a RISC OS address can't hold Linux's pointer). glFenceSync needs no
  wait. glObjectPtrLabel/glGetObjectPtrLabel label them (glObjectLabel's
  command, identifier R3D_SYNC_LABEL).
- **Arrays in the program's memory:** glVertexAttribIPointer (integer
  attributes: OP_CLIENT_ARRAY's word 3 bit 1), glVertexAttribDivisor
  (an instanced array has one value per that many instances: instanced
  draws send that many), primitive restart (its index isn't counted when
  finding the last vertex: glEnable/glDisable and glPrimitiveRestartIndex
  are noted). Indices in a buffer object are read back on GLES too
  (OP_READ_BUFFER_RANGE), so arrays in the program's memory are sent
  there as well.
- **Indirect draws (GLES 3.1):** from a buffer object, by rol-3d; with
  arrays in the program's memory, the command is read (back) and drawn
  as the direct call. GL_DRAW_INDIRECT_BUFFER_BINDING kept.
- **glGetInteger64v:** the kept state as glGetIntegerv's, the rest asked.
  Indexed gets (glGetIntegeri_v...) generated.
- **Pixel formats:** GL_RG, the _INTEGER formats, 10F_11F_11F, 5_9_9_9,
  FLOAT_32_UNSIGNED_INT_24_8_REV.
- **glInvalidateFramebuffer/glInvalidateSubFramebuffer** on the
  program's framebuffer 0 (ours, with other attachment names): not
  passed on (a hint).
- **In the library only:** the robustness extension's sized gets
  (glReadnPixels... as the unsized ones), EXT_vertex_array's pointer
  functions, IBM_multimode_draw_arrays, glGetProgramStringARB (its
  length asked first).
- **gl3test** (`demo/gl3`): GLES 3.0/3.1 (uniform block queries and
  drawing, transform feedback captured and read back, instanced arrays and
  integer attributes from the program's memory, primitive restart, sync
  objects with a label, a sampler object and an RG texture, indirect
  draws, a compute shader with a storage buffer and its resource queries,
  a blit) and OpenGL 3.0/3.1 (fixed function where there is the
  compatibility profile, GLSL 1.40 with a texture buffer, an output's
  location, an unsigned uniform, primitive restart with the program's
  index, per-buffer masks, conditional rendering, a fence). On the build
  machine: every line as Mesa directly, both pictures; also with rol-3d
  forced to 3.1 without the compatibility profile (as the Pi), against Mesa
  directly with a 3.1 context.
- **Old and new together (build machine):** 0.4's library with rol-3d
  0.5, and 0.5's library with rol-3d 0.4: r3dtest, gl1test and estest as
  0.4's, pictures included (0.5's library with 0.4's helper offers 0.4's
  extensions and versions).
- rol-3d 0.5. Kit 15 (`RISC3DTest-15.zip`) with riscos-risc3d 0.5-1:
  GL3 (gl3test both) and linux-tests running gl3test-linux. (Kit 14 was
  the same with a wrong line in its !ReadMe: that the Pi's Mesa gives
  3.1 only without the compatibility profile. Kit 2 showed 3.1 with it.)

## 0.4: OpenGL ES 1.1, and GLES 2's extensions; kit 13 (12-13 Nov 2026)

- **Kit 13 on the owner's Pi 4 (13 Nov):** GLES 2 part through RISC3D =
  Linux's Mesa directly, every line, picture f6971244 both. GLES 1.1: every
  number as riscos-mesa's renderer gives on the host (matrices in fixed
  point, glQueryMatrixxOES, light, texture environment, clip plane), the
  ETC1 texture, the point size array and vertex array objects without
  error; 40 extensions. The debug callback brings the program's message
  on the Pi. Released: tag v0.4, `RISC3D-client-0.4.tgz`, riscos-risc3d
  0.4-1 (the kit's).


The owner: everything riscos-mesa supports, and all the hardware can do.
Step 1 of 3 (`claude/risc3d-full-coverage-plan.md` in the project).

- **What riscos-mesa supports, measured:** its Mesa 20.3.5 with all 31 of
  its patches, built on the host: GL 2.1 (165 extensions), GLES 1.1 (44),
  GLES 2.0 (56). The lists are in `docs/surface/`; `tools/surface.py` says
  what RISC3D lacks.
- **gen.py:** GLES 1.1's functions, and those of every extension in
  riscos-mesa's GLES 1.1 and 2.0 lists, after the earlier ones (their
  opcodes unchanged). A function an extension promoted travels as the
  core one, the extension's name another name for it (gl.xml's alias, or
  the name without the vendor's suffix and the same parameters). 704
  functions, 400 other names. r3d_gl.h has the other names' prototypes
  and the types they need (GLfixed, GLsync, GLDEBUGPROC...).
  GL_EXTENSIONS for GLES 1.1: riscos-mesa's own list, those carried.
- **GLES 1.1** (`r3d_create_es1`, `r3d_open_es1`; OP_CONTEXT 2). Debian's
  Mesa has no GLES 1 contexts (`-Dgles1=disabled`; since Mesa 23.1 that
  leaves none), so rol-3d makes a desktop compatibility context and:
  - `linux/es1_conversion.c`: Mesa 20.3.5's own es1_conversion.c (the
    fixed-point and float functions in desktop terms, riscos-mesa's exact
    rules), made by `tools/port-es1.py`, in place of the driver's.
  - `linux/es1.c`: GL_FIXED arrays in buffer objects made floats before
    each draw; the point size array (OES_point_size_array) drawn a point
    at a time; ETC1 textures decoded (Mesa's own decoder's rules: the
    same pixels as riscos-mesa, even for odd blocks).
  - The library keeps GLES 1.1's matrices as OpenGL's (glOrthof,
    glFrustumf, the x functions), answers glGetFixedv (Mesa's
    FLOAT_TO_FIXED, cut) and glQueryMatrixxOES itself, and sends GL_FIXED
    arrays from the program's memory as floats.
- **Extensions' hand-written functions:**
  - vertex array objects: the library keeps each one's arrays (its half
    of their state) and switches them at glBindVertexArray;
  - glMapBufferRange and glFlushMappedBufferRange (read through
    OP_READ_BUFFER_RANGE; written at flush or unmap);
  - draws with instances or a base vertex, arrays and indices in the
    program's memory or in buffers (OP_DRAW_ELEMENTS_EX);
  - glCreateShaderProgramv, glGetProgramPipelineInfoLog,
    glGetProgramBinary;
  - KHR_debug: labels, groups, inserted messages, the log, and the
    callback: rol-3d keeps the driver's messages and the library gives
    them to the program's function at its next wait (`debug_pending` in
    the shared area). Labels on sync objects wait for sync objects (step 2).
- `r3d_available` reads RISC3D$Disable with OS_ReadVarVal, not getenv
  (riscos-mesa's request: UnixLib's getenv of a $ name remakes a buffer).
- **Host tests:** demo/es/estest finds every function by name, as
  riscos-mesa's EGL does. GLES 2 part: through RISC3D = Mesa directly,
  every line and the picture. GLES 1.1 part against riscos-mesa's own
  renderer (OSMesa 20.3.5 with its patches, built here): every number the
  same (matrices in fixed point, light, texture environment, clip plane),
  the lit colour the same with GL_NORMALIZE (riscos-mesa lights in
  object space when it can), the ETC1 texture the same pixel for pixel.
  Two things riscos-mesa does wrong there, not RISC3D: its GLES 1.1
  vertex array objects give GL_INVALID_OPERATION, and drawing with a
  program pipeline (EXT_separate_shader_objects) crashes it (run_vp).
  r3dtest and gl1test unchanged.
- rol-3d 0.4. **riscos-risc3d 0.4-1** (the kit carries it). Kit 13: ES,
  linux-tests; the kits' obey files expect the package's modules.

## 0.3: a package for RISC OS on Linux (12 Nov 2026)

- **riscos-risc3d 0.3-1** (`tools/mkdeb.sh`, `packaging/riscos-risc3d/`,
  into out/): `/opt/riscos/rol-3d`, the modules in
  `HardDisc4.TestBed.RISC3D`, and a start-up file
  `!Boot.Choices.Boot.PreDesk.RISC3D` made once (each line guarded with
  IfThere, so removing the package leaves no boot error). Depends on
  riscos-support and riscos-harddisc; Debian's Mesa recommended (as agreed
  with ROL). postinst starts the new rol-3d at once; init starts it at
  start-up from riscos-support 1.0.0049-1, and postinst says so if the
  installed init doesn't. Purge removes the start-up file and the log.
- rol-3d 0.3, for being started by init (before rol-fb, output to
  /dev/null), as ROL asked:
  - drops master on any display card it opens (else rol-fb, started
    after it, couldn't set a mode);
  - looks for the display card at the first connection, not at start-up;
  - with its output on /dev/null, logs to /riscos/3d/log.txt (the one
    before kept as log.prev.txt);
  - says its version ("rol-3d 0.3: started"; `--check`).
- Client library and modules unchanged (0.2's; RISC3D 0.02, Linux3D 0.01).

## 0.2 (12 Nov 2026)

- Release of the client library for riscos-mesa (`RISC3D-client-0.2.tgz`):
  zero-copy frames (`r3d_overlay`, `r3d_swap_overlay`), RISC3D's own
  version strings, GL_EXTENSIONS trimmed to the stream (new generated
  file `gen/r3d_exts.h`). Needs the rol-3d of this tag for zero-copy; an
  older one answers "no overlay" and frames are read back.
- Kit 12 on the Pi 4, the rest: a menu over an overlay, dragging the
  window, and a mode change while running all behaved (the owner: "works
  fine").
- Modules unchanged: RISC3D 0.02, Linux3D 0.01.

## Kit 12 on the Pi 4 (12 Nov 2026)

- **Zero-copy works:** Overlay at 59.0 frames a second (the display's 60
  Hz, 1920 x 1200, 16M colours), the right way up, the right colours, in
  place. ROL's PlaneTest rol-fb; dumb buffers from card0 (vc4) imported
  by v3d. helper-log: "overlay open (formats 15, under the desktop 1,
  screen 1920x1200)" for each, no failures.
- Three Overlays at once, all zero-copy: 19.2, 19.2, 19.4 frames a
  second: rol-fb sets one plane per display frame, so they share the 60.
  Asked of ROL: all planes in one atomic commit per frame.
- Read-back for comparison: Cube 196 frames a second alone, 117 each for
  two.
- Version strings on the Pi: "OpenGL ES 2.0 RISC3D (Mesa
  25.0.7-2+deb13u1)" / GLSL ES 1.00; "2.1 RISC3D (...)" / GLSL 1.20, 130
  extensions. Test ok (145.6 / 147.1); GL's picture 04ecca57 as kit 11,
  bench 240 / 250 as kit 11.

## Zero-copy frames and RISC3D's own version strings; kit 12 (12 Nov 2026)

- **Version strings (riscos-mesa's request):** `glGetString` answers for
  what the stream carries, not what Linux made. OpenGL: "2.1 RISC3D
  (Mesa x.y.z)", GLSL "1.20"; GLES 2: "OpenGL ES 2.0 RISC3D (Mesa
  x.y.z)", "OpenGL ES GLSL ES 1.00". The renderer's own version stays in
  the brackets.
- **GL_EXTENSIONS trimmed** to the extensions whose functions the stream
  carries (by name or another name), from gl.xml (`r3d_exts.h`, made by
  gen.py). Extensions with no functions (formats, tokens, shader
  features) are the renderer's to say. GL_OES_EGL_image(_external) is
  kept, as riscos-mesa's EGL gives its function. On the build machine:
  181 of llvmpipe's 310.
- **Zero-copy frames, through rol-fb's overlays** (RISC OS on Linux's
  test build: several overlays, RGB buffers, SHOW answered at the
  display's frame):
  - `r3d_overlay (x, y, w, h, &key)` places the frame on the screen (the
    window's visible area, RISC OS pixels from the top left; width 0
    hides it). 1: frames go to the screen, and the program paints its
    work area in the key colour (&080008); 0: stay with read-back.
  - `r3d_swap_overlay ()` ends a frame. rol-3d copies it with the GPU
    (upside down: GL's rows are bottom first) into one of two dumb
    buffers of the display's card, shared with the GPU as dma-bufs, and
    shows it. The program waits only for the frame before (the
    display's rate). -1: the overlay stopped (a mode change): back to
    read-back.
  - New commands OP_OVERLAY (13) and OP_PRESENT_OVERLAY (14);
    `overlay_error` in the shared area (from the spare words). An older
    rol-3d answers nothing to OP_OVERLAY: no overlay.
  - rol-3d's main process now stays root, to open the display's card for
    each connection (so each context's buffers go with it); each
    context's process still runs as uid 1000 with the render group.
    `rol-3d --check` says which card zero-copy uses.
  - Not tried on a Pi yet: rol-fb's plane side itself is unproven
    (ROL's PlaneTest kit).
- r3dcube `-overlay` (the kit's Overlay) uses it, and says in its title
  which way frames go. gl1test prints the version, GLSL and the number
  of extensions.
- Kit 12.

## Kit 11 on the Pi 4 (12 Nov 2026)

- The leaked contexts were the cause: after a restart, kit 11's GL ran to
  the end. Picture identical to Linux's (04ecca57, the files byte for
  byte), every answer the same.
- Overlapped frames: each frame came back a frame later ("ok"). The
  bench 250.0 frames a second overlapped against 240.0 with r3d_swap
  (Linux directly 341.1); the calls alone 16.4 million a second
  overlapped, more than Linux's own 11.1.
- What limits a frame now is the renderer reading it back (about 2 ms a
  frame on the Pi: the GPU finishing, the read from the GPU's memory,
  the copies): overlapping hides the program's wait but not that work.
  Zero-copy presentation (handed to the RISC OS on Linux conversation)
  is what removes it.

## Contexts closed when a program ends (12 Nov 2026)

- Kits 9 and 10 on the Pi 4: GL stopped after its first bench, at the
  overlapped-frames check, and `*RISC3D` showed 8 contexts still open,
  task &00000000, each with 36 MB mapped (from &F547C000 down to
  &E5875000) and a Linux helper process. `gl1test bench` ended without
  closing its context, and a program run from an Obey file isn't a Wimp
  task, so RISC3D's Service_WimpCloseDown never closed them. Each run
  left one more, mapped lower; the stop is probably the address space,
  not the overlapped frames themselves.
- The library now keeps a list of its open contexts and closes them
  with atexit, so they go however a program ends. gl1test closes its
  context after the bench, and its output is a line at a time (with a
  line per overlapped frame), so a stop part way shows where.
- Kit 11 (`out/RISC3DTest-11.zip`). Modules unchanged from kit 10.

## 0.02: drivers of a second kind, for the native GPU driver (12 Nov 2026)

- RISC3D 0.02. `RISC3D_Register` takes flags in r4: bit 0 = a DRM
  device, with its ioctl SWI in r5 and its DRM driver name in r6 ("v3d").
  `RISC3D_Info` returns the chosen driver's r4-r6; `RISC3D_Open` returns
  a DRM device's file in r1 (r2 = 0). Command-stream drivers (Linux3D)
  pass r4 = 0 and work as before.
- Why: on native RISC OS (the Pi 4) the driver is V3DRender, which
  follows Linux's v3d kernel driver. The program's own Mesa runs Mesa's
  v3d GPU driver and sends its requests straight to V3DRender, so there
  is no command stream and no second process to switch to.
- `r3d_available` is 0 when the driver is a DRM device (the command
  stream is for command-stream drivers).
- From the V3DRender conversation's patch (its handoff
  `handoffs/2026-11-12-v3drender-drm-device-kind.md`), made on c3181c0
  and applied on 134b17b (v0.1); only this changelog needed merging.
- Kit 10 (`out/RISC3DTest-10.zip`): kit 9 with the RISC3D module 0.02.

## Overlapped frames (12 Nov 2026)

- `r3d_swap_overlapped (pixels, bytes)`: the renderer finishes and reads
  back this frame into one half of the reply area (OP_PRESENT_SLOT, and
  `frame_done` in the shared area, from a spare word) while the program
  goes on with the next; what comes back is the frame before (the first
  time, this one). The program no longer waits for the GPU at the end of
  a frame; a frame of latency. Frames up to half the reply area (16 MB,
  2048 x 2048); larger ones fall back to r3d_swap. Not to be mixed with
  r3d_swap in one context.
- r3dcube uses it. `gl1test bench` checks that each frame comes back a
  frame later, then runs the bench both ways.
- Build machine: the bench 466 frames a second overlapped, 316 with
  r3d_swap, 276 for Mesa directly.
- Kit 9 (`out/RISC3DTest-9.zip`). Modules unchanged.

## Kit 8 on the Pi 4 (12 Nov 2026)

- Picture identical to Linux's (04ecca57, the files byte for byte), every
  answer the same, including the long triangle list and strip.
- Immediate-mode bench 230.8 frames a second (115 with kit 2, 171 with
  kit 7), against 345.3 for Linux's Mesa directly: two thirds of it. The
  renderer worked 0.23 s of the 0.26, 0.12 s of that reading frames
  back: what is left is a frame's end (waiting for the GPU, the copy
  back, the copy into the program and the round trip: an empty frame
  1.50 ms against 1.01 directly), which zero-copy presentation and
  overlapping frames address, not the calls.
- "The calls alone" (60 frames' calls, no frame between) is no longer a
  fair measure: with nothing presented the GPU's queue grows and the
  renderer waits on it (4.0 million calls a second; issued in 0.40 s).

## Collected straight into the ring (12 Nov 2026)

- Kit 7 on the Pi 4: picture and answers the same as Linux's (files byte
  for byte). The processor loop: 0.56 s as a RISC OS program, 0.39 s as
  a Linux one (1.44 times: 32-bit code, VFP and no NEON; not a fault).
  The bench 171.4 frames a second (from 117.6), the renderer working
  0.21 s of 0.35 and woken 998 times; the calls alone took 0.33 s to
  issue, about 180 ns a call: the library copied every collected vertex
  twice (into its own buffer, then into the ring; 3.6 MB a frame).
- Now the vertices are written straight into the ring: the first vertex
  makes room for a draw (OP_IMMEDIATE) of up to 1024 vertices (whole
  primitives), filled in place and finished when full or at glEnd. A
  long strip, fan, loop or polygon (which can't be cut) moves to the
  library's own memory when the room is full. The usual case of each
  collected call is inlined into it (kind, unit and size known there).
- The renderer stays awake 0.2 ms (by the clock) after the last batch
  before sleeping, so the program seldom has to wake it; and the program
  marks in the shared memory (`asking`, from a spare word: the layout is
  unchanged) when it is about to wait for an answer, so an awake
  renderer goes to the socket at once.
- gl1test: a 3000-vertex triangle list (cut into draws) and a 3000-vertex
  strip (gathered whole). Build machine: picture identical to Mesa
  directly, answers the same; bench 347-448 frames a second through
  RISC3D against 330 directly; empty frames 0.19-0.23 ms.
- Kit 8 (`out/RISC3DTest-8.zip`). Modules unchanged.

## Collected immediate mode in pieces; the processor measured (12 Nov 2026)

- Kit 6 on the Pi 4: picture identical to Linux's (7cc6caa0 both, the
  files byte for byte), every answer the same, including the current
  colour and normal after collected and fallen-back primitives. But the
  bench fell to 117.6 frames a second: the renderer now idle half the
  time (worked 0.27 s of 0.51). Collecting a whole 20000-vertex
  glBegin/glEnd before sending it took away the overlap: the program
  called (about 4.3 ms a frame), then the renderer drew (2.7 ms), then
  read the frame back (1.8 ms), one after another.
- Now a long primitive of points, lines, triangles or quads goes as a
  draw every 1024 vertices (whole primitives), published at once, so
  the renderer draws while the program is still calling. Build machine:
  the bench 470 frames a second through RISC3D against 314 for Mesa
  directly (the two sides on two cores); pictures and answers the same.
- The RISC OS side took about 140 ns a call on the Pi in kits 5 and 6,
  slow for the code (the usual case is a few dozen instructions). `gl1test
  bench` first times a plain processor loop, the same in the RISC OS and
  Linux builds, to tell whether RISC OS programs simply run slower there.
- Kit 7 (`out/RISC3DTest-7.zip`). Modules unchanged.

## Immediate mode collected (12 Nov 2026)

- Kit 5 on the Pi 4: immediate mode 181.8 frames a second (5.5 million
  calls a second), from 142.9; the calls alone 7.2 million against
  Linux's 11.7; the renderer still busy throughout, about 128 ns a
  command against 85 ns a call directly. Pictures identical.
- So immediate mode no longer goes a command a call: between glBegin and
  glEnd the library collects glVertex, glColor (float and unsigned byte),
  glNormal and glTexCoord/glMultiTexCoord (units 0-3) into an array, and
  glEnd sends it as one draw (OP_IMMEDIATE), as Mesa does itself; then
  the current colour, normal and texture coordinates are set to the last
  given. The renderer draws it from a buffer of its own, saving and
  restoring the program's arrays only if any are on or in a buffer
  object. Anything else between glBegin and glEnd (glMaterial, an edge
  flag, other types), an attribute first given after the first vertex,
  a display list being made, or fewer than 8 vertices: what was collected
  goes as the calls themselves, as before. Very long primitives are cut
  into draws where whole primitives allow it.
- gl1test has three more cases: a collected strip and the current
  colour it leaves, a primitive that falls back (a normal first given
  after a vertex), one with glMaterial inside. Build machine: picture
  identical to Mesa directly, every answer the same. The bench's 1.8
  million commands are now 541.
- Kit 6 (`out/RISC3DTest-6.zip`). Modules unchanged.

## The renderer's side cheaper (12 Nov 2026)

- Kit 4 on the Pi 4 said where the time went: the renderer was busy 0.38
  s of the bench's 0.43 (reading frames back 0.11); the calls alone, 5.1
  million a second against Linux's own 11.5, with the renderer busy
  throughout: about 180 ns a command, against 87 ns a call for Mesa
  directly. Empty frames 1.33 ms against 0.91 (the copy-back and the
  round trip: zero-copy presentation's job). Pictures still identical.
- The cause, the same as on the RISC OS side before: the renderer moved
  the shared tail after every command with a full barrier, and read the
  head with one before each. Now it reads the head once per batch
  (acquire) and moves the tail every 16K words and at the end (release);
  the common command goes straight to dispatch, the two buffer
  translations (glDrawBuffer/glReadBuffer) cost a compare.
- Build machine: immediate mode through RISC3D now level with Mesa
  directly (310-340 frames a second against 331; the calls alone 11.0-
  11.7 million a second against 10.2: two cores). Same pictures and
  answers; r3dtest ok both ways.
- Kit 5 (`out/RISC3DTest-5.zip`). Modules unchanged.

## Where the time goes (12 Nov 2026)

- Kit 3 on the Pi 4: immediate mode 142.9 frames a second (4.3 million
  calls a second), from 115; Linux's Mesa directly 342.5 (10.3). The
  cube 183. Pictures still identical to Linux's (GLPicture =
  LinuxPicture), answers unchanged.
- The renderer counts its time (OP_STATS; `r3d_stats ()` in r3d.h, for
  measuring): working through commands, of that reading frames back,
  times it slept, commands. `gl1test bench` prints it, and two more
  lines: empty frames (what a frame costs on its own) and the calls
  alone (60 frames' calls, one frame at the end).
- Build machine: the renderer is busy for the whole run (server-bound),
  about a third more time a call than Mesa directly; empty frames 0.23 ms
  through RISC3D against 0.12 directly.
- Kit 4 (`out/RISC3DTest-4.zip`): that bench. Modules unchanged.

## Kit 2 on the Pi 4, and cheaper calls (12 Nov 2026)

- Kit 2 on the owner's Pi 4 (V3D 4.2, Debian Mesa 25.0.7; desktop
  OpenGL there is 3.1, compatibility profile): gl1test through RISC3D drew
  **the same picture, pixel for pixel,** as Linux's Mesa drawing directly
  (GLPicture = LinuxPicture), and gave the same answers, bar list names
  and one matrix entry outside [-1, 1] read as an integer (C leaves that
  conversion undefined: Mesa itself gives -2147483648 on x86 and
  -2147483645 on the Pi). r3dtest ok at 147.1 and 148.5; r3dcube 179.
- But immediate mode was 2.7 times slower than Linux's own (bench: 115
  frames a second, 3.5 million calls a second, against 306 and 9.2):
  each call read the shared head and tail with full barriers (cheap on
  x86, where the two were level, not on ARM). Now the library keeps the
  head it has published and the tail it last saw, reads the tail only
  when the ring looks full and publishes a batch at a time; the usual
  case of each call is inlined (glVertex2f: about 25 instructions, no
  barrier, no call). Build machine unchanged (same pictures and answers;
  bench 288 frames a second).
- Kit 3 (`out/RISC3DTest-3.zip`): the library and tests rebuilt with it;
  the modules are unchanged (byte for byte).

## Desktop OpenGL (12 Nov 2026)

- **OpenGL 1.0 to 2.1 (the compatibility profile) in the command stream,**
  as well as GLES 2: what riscos-mesa's ports use (riscos-mesa's survey).
  `proto/gen.py` now reads Khronos's registry (`proto/khronos/gl.xml`):
  576 functions (GL 1.0-2.1, GLES 2.0, ARB_framebuffer_object), 78 of
  them by hand at both ends, and 222 ARB/EXT names of the same functions
  in `r3d_gl_functions[]` (glActiveTextureARB, glBindFramebufferEXT and
  so on) for Mesa's EGL to fill its table by name. Arrays a function reads
  travel from gl.xml's `len=` attributes; small fixed ones (glVertex3fv,
  glLoadMatrixf) go straight into the ring. It also writes `r3d_gl.h`
  (types, enums, prototypes). Protocol 2.
- **Contexts say which API:** `r3d_create_gl ()` (and `r3d_open_gl ()`)
  for OpenGL's compatibility profile; `r3d_create ()` stays GLES 2. The
  renderer makes the context when it is created (OP_CONTEXT), so a
  failure is seen at once (for Mesa's EGL to fall back to software).
- **Kept on the RISC OS side, so these queries need no wait:** the
  matrix stacks (modelview, projection, texture per unit; computed as
  Mesa does, in floats), the matrix mode, the viewport, the list base,
  the active texture unit, buffer bindings, pixel store settings and
  stack depths. glGetFloatv/Doublev/Integerv/Booleanv answer them at
  once (integers from a matrix as Mesa gives them). Display lists record
  the state they change and calling one replays that record here, so
  glCallList and a "font" drawn with glListBase and glCallLists keep the
  matrices known (riscos-mesa: Warzone and YSFlight read
  GL_MODELVIEW_MATRIX per object, YSFlight GL_LIST_BASE per string).
- **Object names given here:** glGenTextures, glGenBuffers and glGenLists
  answer at once (names above any the program has used itself); the
  renderer binds them (compatibility profile and GLES both allow it). The
  helper's own textures and buffers moved to names the program can't
  reach.
- **By hand:** fixed-function vertex arrays in the program's memory
  (sent with each draw, as attribute arrays were), glInterleavedArrays,
  glArrayElement (as immediate-mode calls), glDrawRangeElements,
  glMultiDraw*; 1D, 2D and 3D images and glDrawPixels, glBitmap and
  glPolygonStipple under all the unpack settings, and pixel unpack and
  pack buffers; glReadPixels and glGetTexImage laid out under the pack
  settings; glCallLists; evaluators (glMap1/2); feedback and selection
  (glRenderMode copies the renderer's buffer back); glMapBuffer (a copy
  here); glPushClientAttrib; answers whose length only the driver knows
  (glGetUniform*, glGetMap*, glGetPixelMap*).
- rol-3d: the context is made when the program says which API; desktop
  functions from Linux's libOpenGL (or libGL), else eglGetProcAddress;
  a missing function is skipped, not fatal. Framebuffer 0 is still our
  framebuffer object, so glDrawBuffer/glReadBuffer(GL_BACK) mean its
  colour. `rol-3d --check` also says what desktop OpenGL there is.
- New test: `demo/gl1/gl1test` (immediate mode, lighting, a texture
  under unusual unpack settings, display lists, vertex arrays in memory
  and in a buffer object, glInterleavedArrays, glArrayElement, glBitmap,
  glDrawPixels, selection, glMapBuffer, glPushAttrib, and the queries).
  Built with DIRECT it draws with Linux's Mesa directly, to compare.
  On the build machine (Mesa 25.2 llvmpipe): the picture is byte for
  byte the same through RISC3D as drawn directly, and every answer is
  the same (bar list names, which are the implementation's to choose).
  `gl1test bench` (20000 immediate-mode vertices a frame, and 100 reads
  of the modelview matrix): 276 frames a second through RISC3D, 279
  directly. r3dtest still passes both ways (GLES 3.2 context, names given
  here).
- Kit 2 (`out/RISC3DTest.zip`, made by `tools/mkkit.py` with file types):
  adds GL (gl1test, and its bench, into GLResults and GLPicture) and
  gl1test-linux, which the install step runs to draw the same with
  Linux's Mesa directly (LinuxResults); installs libgl1 and libopengl0
  too. The install command fix and Test's redirection are in it.

## The Pi 4 test (12 Nov 2026)

- The kit's ReadMe and install script said to run `install,fff`. Copied
  by RISC OS onto HardDisc4 the file is plain `install` to Linux (the
  file type isn't part of its Linux name), so the command is
  `sh /riscos/HardDisc4/RISC3DTest/install` (found by the owner).
- On the owner's Pi 4 with riscos-kernel-pi 6.6.78-9 and Debian's Mesa
  25.0.7, `rol-3d --check` says: GPU; V3D 4.2.14.0; OpenGL ES 3.1.
- First run on a real GPU (the owner's Pi 4, 16 million colours, Debian
  Mesa 25.0.7, V3D 4.2): r3dcube 179 frames a second; r3dtest ok both
  ways, 140.8 a second with arrays from the program's memory and 149.3
  with buffer objects (300 frames each). With r3dcube running beside it:
  r3dtest 145.6 and 147.8, the cube 169, and the cube's context showed
  636 calls, 636 waits, 0 wakes (one wait a frame, as designed).
- The kit's Test wrote Results with *Spool, which also caught the
  screen's control codes (the command window being opened), so Results
  began with a few lines of unreadable bytes. It now redirects each
  command's output into Results ({ > } then { >> }) instead.
- rol-3d: Mesa couldn't make its shader cache ("Failed to create
  /root/.cache", twice per context in the Pi 4's helper-log): after
  giving up root the helper still had root's HOME, so every shader was
  compiled again for every program. HOME is now RISC OS's Linux user's
  home (or /tmp if it has none it can write to).

## After riscos-mesa's reply (12 Nov 2026)

- The forwarding functions are `r3d_glXxx`, listed by GL name in
  `r3d_gl_functions[]` for Mesa's EGL to build a dispatch table from; the
  library defines no `gl*` symbol (a program that links Mesa has Mesa's).
- Contexts: `r3d_create`, `r3d_make_current`, `r3d_destroy`.
  `r3d_available` (a driver is registered and `RISC3D$Disable` isn't
  set). Test programs define `R3D_DIRECT`.
- Tested: build machine, and the kit's Test under QEMU (both runs ok).

## Prototype (12 Nov 2026)

- The owner's design: RISC3D is a driver interface, a pass-through for
  Mesa, with drivers below it (Linux3D on RISC OS on Linux; a native GPU
  driver elsewhere), and as few context switches as possible.
- The command stream and its generator (GLES 2, 142 functions from
  gl2.h), the shared-memory ring, the RISC3D and Linux3D modules, the
  Linux helper rol-3d, the GLES 2 library, r3dtest and r3dcube.
- Tested on the build machine (x86, Mesa 25.2 llvmpipe): r3dtest passes
  with arrays from the program's memory and in buffer objects.
- Tested under QEMU (RISC OS 5.31-28 on Linux, emulated Cortex-A76; Mesa
  26.3 llvmpipe from conda-forge in /opt/riscos/gl as a stand-in for a
  GPU driver, desktop OpenGL as that build has no GLES): r3dtest passes;
  r3dcube shows the cube in a desktop window at about 10 frames a second
  (480 by 360, everything emulated); two copies run at once, each with
  its own context and shared memory.
- Commands are shown to the renderer in batches: shown one at a time, the
  renderer slept between them and was woken about 8 times a frame
  (3,033 wakes in 388 frames). Batched: 688 frames, 688 waits, no wakes:
  one call into RISC3D a frame. r3dcube alone then ran at about 13
  frames a second.
- Not tested: any real GPU.
- **Test kit for a Raspberry Pi 4** (`kit/`: !ReadMe, Cube, Test, and
  `install`, which installs Debian's Mesa on the Linux side, places and
  starts rol-3d and says what will draw). Its Test file ran under QEMU:
  both r3dtest runs ok. The install script's apt-get step could not be
  run here (no Debian mirror). The Pi's GPU needs riscos-kernel-pi
  6.6.78-9 (Linux's v3d driver was not in the kernel before).
