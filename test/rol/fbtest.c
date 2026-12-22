/* fbtest: rol-3d and the program's framebuffers, against what OpenGL
   says: only one side bound to 0, a swap between, the bound one deleted,
   a read buffer of GL_NONE; and overlapped frames when the size changes.
   Run by test/rol/fbtest.sh with rol-3d-host. "es": OpenGL ES 3.
   Copyright (c) 2026 Andrew Youll. MIT licence (see LICENSE). */
#include <stdio.h>
#include <string.h>
#include "r3d_gl.h"
#define R3D_DIRECT
#include "r3d.h"
#define W 64
#define H 48
static unsigned char px[W * H * 4];
static int fails;
static void
check (int ok, const char *what)
{
  printf ("%s  %s\n", ok ? "ok  " : "FAIL", what);
  fails += !ok;
}
static GLint
geti (GLenum p)
{
  GLint v = -1;
  glGetIntegerv (p, &v);
  return v;
}
static int
all (int w, int h, int r, int g, int b)
{
  for (int i = 0; i < w * h; i++)
    if (px[i * 4] != r || px[i * 4 + 1] != g || px[i * 4 + 2] != b)
      return 0;
  return 1;
}
static void
clear (int r, int g, int b)
{
  glClearColor ((float) r, (float) g, (float) b, 1);
  glClear (GL_COLOR_BUFFER_BIT);
}
static GLuint
make_fb (void)
{
  GLuint f, t[2];
  glGenFramebuffers (1, &f);
  glGenTextures (2, t);
  glBindFramebuffer (GL_FRAMEBUFFER, f);
  for (int i = 0; i < 2; i++)
    {
      glBindTexture (GL_TEXTURE_2D, t[i]);
      glTexImage2D (GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
      glFramebufferTexture2D (GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + (GLenum) i, GL_TEXTURE_2D, t[i], 0);
    }
  return f;
}
int
main (int argc, char **argv)
{
  int es = argc > 1 && !strcmp (argv[1], "es");
  struct r3d_context *c = r3d_create_version (es ? R3D_API_GLES2 : R3D_API_GL, 3, 0);
  if (!c)
    {
      printf ("%s\n", r3d_error ());
      return 1;
    }
  r3d_make_current (c);
  r3d_surface (W, H);
  printf ("%s\n", (const char *) glGetString (GL_VERSION));
  GLuint f = make_fb ();
  static const GLenum two[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
  glDrawBuffers (2, two);
  glReadBuffer (GL_COLOR_ATTACHMENT1);
  glBindFramebuffer (GL_READ_FRAMEBUFFER, 0);
  check (geti (GL_DRAW_BUFFER1) == GL_COLOR_ATTACHMENT1, "READ bound to 0 leaves the other's draw buffers");
  check (geti (GL_READ_BUFFER) == GL_BACK, "framebuffer 0 reads from GL_BACK");
  glBindFramebuffer (GL_FRAMEBUFFER, 0);
  glBindFramebuffer (GL_READ_FRAMEBUFFER, f);
  check (geti (GL_READ_BUFFER) == GL_COLOR_ATTACHMENT1, "DRAW bound to 0 leaves the other's read buffer");
  clear (0, 1, 0);
  r3d_swap (px, sizeof px);
  check (all (W, H, 0, 255, 0), "a frame is ours while another is bound to read");
  check (geti (GL_READ_FRAMEBUFFER_BINDING) == (GLint) f && geti (GL_FRAMEBUFFER_BINDING) == 0, "a swap keeps both bindings");
  r3d_surface (W, H);
  check (geti (GL_READ_FRAMEBUFFER_BINDING) == (GLint) f && geti (GL_READ_BUFFER) == GL_COLOR_ATTACHMENT1, "so does a new surface");
  glDeleteFramebuffers (1, &f);
  check (geti (GL_READ_FRAMEBUFFER_BINDING) == 0, "deleted while bound to read: 0 again");
  f = make_fb ();
  GLuint other = make_fb ();
  glBindFramebuffer (GL_FRAMEBUFFER, f);
  glDeleteFramebuffers (1, &other);
  check (geti (GL_FRAMEBUFFER_BINDING) == (GLint) f, "another deleted: nothing changes");
  glDeleteFramebuffers (1, &f);
  while (glGetError ())
    ;
  clear (1, 0, 0);
  check (!glGetError (), "drawing after the bound one is deleted: no error");
  r3d_swap (px, sizeof px);
  check (all (W, H, 255, 0, 0), "and it's in the frame");
  if (!es)
    {
      glReadBuffer (GL_NONE);
      clear (0, 0, 1);
      r3d_swap (px, sizeof px);
      check (all (W, H, 0, 0, 255), "a read buffer of GL_NONE doesn't lose the frame");
      check (geti (GL_READ_BUFFER) == GL_NONE, "and it's kept");
      glReadBuffer (GL_BACK);
    }
  check (!glGetError (), "no errors");
  /* overlapped: the frame back is the one before, or this one when the
     size has changed */
  clear (1, 0, 0), r3d_swap_overlapped (px, sizeof px);
  clear (0, 1, 0), r3d_swap_overlapped (px, sizeof px);
  check (all (W, H, 255, 0, 0), "overlapped: the frame before");
  r3d_surface (W / 2, H / 2);
  clear (0, 0, 1);
  int n = r3d_swap_overlapped (px, sizeof px);
  check (n == W / 2 * (H / 2) * 4 && all (W / 2, H / 2, 0, 0, 255), "overlapped at a new size: the new frame");
  clear (1, 0, 0), r3d_swap_overlapped (px, sizeof px);
  check (all (W / 2, H / 2, 0, 0, 255), "then the frame before again");
  r3d_destroy (c);
  printf ("fbtest: %d failed\n", fails);
  return fails != 0;
}
