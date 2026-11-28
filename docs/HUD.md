# RISC3D's stats panel (the HUD)

A small panel of figures drawn into a program's own frames, so it shows over full-screen games and never takes a click or a key. It's like Reel's stats on the picture, or MangoHud on Linux.

![The panel on a GPU, and in software](images/risc3d-hud.png)

## What it shows

- **Title:** the 3D driver (V3DRender, Linux3D, ...), or "Drawn in software" when there's none.
- **FPS:** frames a second, the average frame time, and the longest frame in the last half-second.
- **GPU:** how busy the GPU is (its busiest engine), and this program's share.
- **Memory:** GPU memory in use, of the most it may grow to.
- **Clock:** the GPU's clock and the chip's temperature.
- **Frame time, last 48 s:** a bar for each half-second's longest frame, 0 to 50 ms, with lines at 60 and 30 frames a second. Green up to 20 ms, amber up to 40, red above.

The GPU lines need RISC3D 0.12 or later and a driver that gives statistics (V3DRender 0.44 on). Without them the panel shows the frame figures only. It's redrawn twice a second.

## Turning it on

In **Configure's RISC3D page** (1.13 on): tick *Show the stats panel in games*, choose a corner, and click Set. That's kept for the next start, and applies to programs started afterwards. Or by hand:

| | |
|---|---|
| `*Set RISC3D$HUD on` | shown from the start, top left |
| `*Set RISC3D$HUD top-right` | or `top-left`, `bottom-left`, `bottom-right` |
| unset | hidden; **Ctrl+Shift+H** shows it |
| `*Set RISC3D$HUD off` | never; the key does nothing |

Ctrl+Shift+H shows and hides it at any time, mid-game, unless it's off. Set the variable before starting the program.

## Which programs

Programs whose frames go through riscos-mesa's EGL (the Mesa ports: SDL2 games, 0 A.D., the Doom 3 port and so on), from !MesaLibs 20.3.5-26 (26test1 is the first test build). That's in software and on the GPU alike. Programs that draw straight to the screen don't get it.

## For the code that shows frames

`lib/r3d_hud.h` (in the client kit from 0.13-2). Once a frame, just before it's shown:

```c
if (r3d_hud_frame ())
  {
    /* a frame in memory (software): */
    r3d_hud_draw (pixels, width, height, stride, R3D_HUD_RGBX, y_up);

    /* or a frame on the GPU: */
    const struct r3d_hud_image *im = r3d_hud_image ();
    /* upload im->rgba (premultiplied RGBA, top row first, im->stride bytes
       a row) when im->serial changes; then draw it at */
    int x, y;
    r3d_hud_place (width, height, &x, &y);	/* from the top left */
    /* blended ONE, ONE_MINUS_SRC_ALPHA */
  }
```

- **Formats** for `r3d_hud_draw`: `R3D_HUD_RGBX` (GL_RGBA, RISC OS 32-bit sprites), `R3D_HUD_BGRX`, `R3D_HUD_RGB565` (red at the top), `R3D_HUD_BGR565` (RISC OS 64K colours). It's clipped to the frame.
- **Cost:** a key test a frame (three OS_Byte 129 calls), and twice a second one RISC3D_Statistics call and the panel's redraw (304 × 164 pixels at most).
- **A program in software** (EGL's context isn't RISC3D's, though RISC3D has a driver): call `r3d_hud_software (1)` (client 0.13-4), and the panel says "Drawn in software".
- **Threads:** not thread-safe; call it from the thread that shows frames.
- **Tests:** `test/hud/hudtest.c` runs it on the build machine with a fake clock, key and statistics; `out/hudrun,ff8` runs it on RISC OS without a game and saves the panel as a sprite.

The font is DejaVu Sans Mono Bold at 15 pixels, made into a bitmap by `tools/mkhudfont.py` (Bitstream Vera licence: `third/dejavu/LICENSE`).
