#!/bin/bash
# build.sh: builds everything into out/.
#   out/gen/            both ends of the command stream (proto/gen.py)
#   out/modules/        RISC3D,ffa and Linux3D,ffa
#   out/libRISC3D.a     the GLES 2 front end for RISC OS programs
#   out/r3dtest,ff8     the command-line test
#   out/r3dcube,ff8     the same cube in a desktop window
#   out/gl1test,ff8     OpenGL 1.x/2.1 through RISC3D (prints, writes a picture)
#   out/gl1test-linux   the same drawn by Linux's Mesa directly (64-bit ARM),
#                       to compare with
#   out/rol-3d          the Linux helper (64-bit ARM)
#   out/rol-3d-host, out/r3dtest-host   the same two for the build machine
#   out/rol-2d          Linux2D's helper (prototype; 64-bit ARM)
# RISCOS_TOOLCHAIN: riscos-crossdev's toolchain/env, 1.14 or later (its
#   UnixLib 5.0.3.12 has word-aligned data; from release 0.25). Releases
#   from !RISC3D 0.17-1 are built with 1.16 (UnixLib 5.0.3.14).
#
# Copyright (c) 2026 Andrew Youll. MIT licence (see LICENSE).
set -euo pipefail
cd "$(dirname "$0")"
T=${RISCOS_TOOLCHAIN:?set RISCOS_TOOLCHAIN}/bin/arm-riscos-gnueabihf-
tcv=$(sed -n '1s/^riscos-crossdev toolchain \([0-9]*\.[0-9]*\).*/\1/p' "$RISCOS_TOOLCHAIN/BUILDINFO.txt" 2>/dev/null || true)
case "$tcv" in
  1.1[4-9]|1.[2-9]*|[2-9].*) ;;
  *) echo "build.sh: needs riscos-crossdev's toolchain 1.14 or later (found '${tcv:-none}')" >&2; exit 1 ;;
esac
mkdir -p out/gen out/modules out/obj
python3 proto/gen.py out/gen
I="-Iinclude -Ilib -Iout/gen -Iproto"

MC="-O2 -marm -march=armv7-a -mno-unaligned-access -fpie -fvisibility=hidden -mgeneral-regs-only -ffreestanding -fno-common -fno-stack-protector -fno-asynchronous-unwind-tables -fno-unwind-tables -nostdinc -isystem $(${T}gcc -print-file-name=include) -Wall -Wextra -Werror -Icommon"
ML="-nostdlib -static -Wl,--no-dynamic-linker -Wl,-T,common/module.ld -Wl,--build-id=none -Wl,-z,norelro"
${T}gcc $MC -c -o out/obj/cmodule.o common/cmodule.c
for m in RISC3D:risc3d Linux3D:linux3d Linux2D:linux2d; do
  n=${m%%:*}; c=${m##*:}
  ${T}as -I common -o out/obj/$n-header.o modules/$n/header.s
  ${T}gcc $MC -c -o out/obj/$n.o modules/$n/$c.c
  objs="out/obj/$n-header.o out/obj/$n.o out/obj/cmodule.o"
  ${T}gcc $MC $ML -o out/obj/$n.elf $objs -lgcc
  # (the second link 64 KB up: a copy of module.ld that says so. The
  # --defsym this used wasn't seen by module.ld's DEFINED(), so both links
  # were at 0 and the check below compared an image with itself; found by
  # EtnaRender, 29 Nov 2026)
  sed 's/^  \. = DEFINED(__link_base) ? __link_base : 0;$/  . = 0x10000;/' common/module.ld > out/obj/module-64k.ld
  grep -q '^  \. = 0x10000;$' out/obj/module-64k.ld
  ${T}gcc $MC $(echo "$ML" | sed 's#common/module.ld#out/obj/module-64k.ld#') -o out/obj/$n-64k.elf $objs -lgcc
  ${T}objcopy -O binary out/obj/$n.elf out/obj/$n-0.bin
  ${T}objcopy -O binary out/obj/$n-64k.elf out/obj/$n-1.bin
  python3 -B common/check-pic.py out/obj/$n-0.bin out/obj/$n-1.bin 0x10000 \
    0x$(${T}nm out/obj/$n.elf | awk '$3=="__got_start"{print $1}') \
    0x$(${T}nm out/obj/$n.elf | awk '$3=="__got_end"{print $1}')
  cp out/obj/$n-0.bin "out/modules/$n,ffa"
done

# (0.20) the built module run in an ARM emulator, with made-up drivers
if python3 -c 'import unicorn' 2>/dev/null; then python3 -B test/module/moduletest.py "out/modules/RISC3D,ffa"
  # (0.20-6) and Linux3D, on a model of RISC OS on Linux's dynamic areas
  python3 -B test/module/l3darea.py "out/modules/Linux3D,ffa"
else echo "build.sh: moduletest not run (pip install unicorn)"; fi

AC="-O2 -mfpu=vfpv3 -mfloat-abi=hard -Wall -Wextra -Werror"
${T}gcc $AC $I -c -o out/obj/r3d_gl.o lib/r3d_gl.c
# (release 0.33 on) the stats panel drawn into programs' frames (lib/r3d_hud.h)
${T}gcc $AC $I -c -o out/obj/r3d_hud.o lib/r3d_hud.c
rm -f out/libRISC3D.a; ${T}ar rcs out/libRISC3D.a out/obj/r3d_gl.o out/obj/r3d_hud.o
${T}gcc $AC $I -static -o out/obj/hudrun.elf demo/hud/hudrun.c out/libRISC3D.a -lm
${T}strip out/obj/hudrun.elf
"${RISCOS_TOOLCHAIN}/bin/elf2aif" -e out/obj/hudrun.elf "out/hudrun,ff8" >/dev/null
# (0.16) gputest: RISC3D's GPU calls (present, reserve, import) on the Pi
${T}gcc $AC $I -static -o out/obj/gputest.elf test/gpu/gputest.c
${T}strip out/obj/gputest.elf
"${RISCOS_TOOLCHAIN}/bin/elf2aif" -e out/obj/gputest.elf "out/gputest,ff8" >/dev/null
${T}gcc $AC $I -Idemo/test -static -o out/obj/r3dtest.elf demo/test/r3dtest.c out/libRISC3D.a -lm
${T}strip out/obj/r3dtest.elf
"${RISCOS_TOOLCHAIN}/bin/elf2aif" -e out/obj/r3dtest.elf "out/r3dtest,ff8" >/dev/null
${T}gcc $AC $I -Idemo/test -static -o out/obj/cube.elf demo/cube/cube.c out/libRISC3D.a -lm
${T}strip out/obj/cube.elf
"${RISCOS_TOOLCHAIN}/bin/elf2aif" -e out/obj/cube.elf "out/r3dcube,ff8" >/dev/null
${T}gcc $AC $I -static -o out/obj/gl1test.elf demo/gl1/gl1test.c out/libRISC3D.a -lm
${T}strip out/obj/gl1test.elf
"${RISCOS_TOOLCHAIN}/bin/elf2aif" -e out/obj/gl1test.elf "out/gl1test,ff8" >/dev/null
# gl1test track with 0.8's library, to compare (its sources from tag v0.8)
rm -rf out/v08 && mkdir -p out/v08 && git archive v0.8 lib proto include docs/surface | tar -x -C out/v08
mkdir -p out/v08/gen && python3 out/v08/proto/gen.py out/v08/gen >/dev/null
${T}gcc $AC -DR3D_08 -Iout/v08/include -Iout/v08/lib -Iout/v08/gen -Iout/v08/proto -static -o out/obj/gl1test08.elf demo/gl1/gl1test.c out/v08/lib/r3d_gl.c -lm
${T}strip out/obj/gl1test08.elf
"${RISCOS_TOOLCHAIN}/bin/elf2aif" -e out/obj/gl1test08.elf "out/gl1test08,ff8" >/dev/null
${T}gcc $AC $I -static -o out/obj/estest.elf demo/es/estest.c out/libRISC3D.a -lm
${T}strip out/obj/estest.elf
"${RISCOS_TOOLCHAIN}/bin/elf2aif" -e out/obj/estest.elf "out/estest,ff8" >/dev/null
${T}gcc $AC $I -static -o out/obj/r3dinfo.elf demo/info/r3dinfo.c out/libRISC3D.a -lm
${T}strip out/obj/r3dinfo.elf
"${RISCOS_TOOLCHAIN}/bin/elf2aif" -e out/obj/r3dinfo.elf "out/r3dinfo,ff8" >/dev/null
${T}gcc $AC $I -static -o out/obj/targettest.elf demo/target/targettest.c out/libRISC3D.a -lm
${T}strip out/obj/targettest.elf
"${RISCOS_TOOLCHAIN}/bin/elf2aif" -e out/obj/targettest.elf "out/targettest,ff8" >/dev/null
${T}gcc $AC $I -static -o out/obj/gl3test.elf demo/gl3/gl3test.c out/libRISC3D.a -lm
${T}strip out/obj/gl3test.elf
"${RISCOS_TOOLCHAIN}/bin/elf2aif" -e out/obj/gl3test.elf "out/gl3test,ff8" >/dev/null
${T}gcc $AC $I -static -o out/obj/sharetest.elf demo/share/sharetest.c out/libRISC3D.a -lm
${T}strip out/obj/sharetest.elf
"${RISCOS_TOOLCHAIN}/bin/elf2aif" -e out/obj/sharetest.elf "out/sharetest,ff8" >/dev/null

# (0.20: threads, for contexts that share objects)
aarch64-linux-gnu-gcc -O2 -Wall -Wextra $I -o out/rol-3d linux/rol-3d.c -ldl -lpthread
gcc -O2 -Wall -Wextra $I -o out/rol-3d-host linux/rol-3d.c -ldl -lpthread
aarch64-linux-gnu-gcc -O2 -Wall -Wextra -Werror -o out/rol-2d linux/rol-2d.c
gcc -O2 -Wall -Wextra -Werror -o out/rol-2d-host linux/rol-2d.c
gcc -O2 -Wall -DR3D_HOST -Itest/host $I -Idemo/test -o out/r3dtest-host demo/test/r3dtest.c lib/r3d_gl.c -lm -lpthread
gcc -O2 -Wall -DR3D_HOST -Itest/host $I -o out/gl1test-host demo/gl1/gl1test.c lib/r3d_gl.c -lm -lpthread
gcc -O2 -Wall -DR3D_HOST -Itest/host $I -o out/estest-host demo/es/estest.c lib/r3d_gl.c -lm -lpthread
gcc -O2 -Wall -DR3D_HOST -Itest/host $I -o out/gl3test-host demo/gl3/gl3test.c lib/r3d_gl.c -lm -lpthread
gcc -O2 -Wall -DR3D_HOST -Itest/host $I -o out/targettest-host demo/target/targettest.c lib/r3d_gl.c -lm -lpthread
gcc -O2 -Wall -DR3D_HOST -Itest/host $I -o out/fbtest-host test/rol/fbtest.c lib/r3d_gl.c -lm -lpthread	# (run: test/rol/fbtest.sh)
gcc -O2 -Wall -Wextra -DR3D_HOST -Itest/host $I -o out/sharetest-host demo/share/sharetest.c lib/r3d_gl.c -lm -lpthread
# (0.24-1) rol-3d's GPU figures against fake /proc and /sys trees, and
# Linux3D's reason 6 against canned answers
gcc -O2 -Wall -Wextra -Werror -fsanitize=address,undefined -o out/statstest-host test/rol/statstest.c
./out/statstest-host
gcc -O1 -Wall -Wextra -Werror -no-pie -fno-pie -Wno-pointer-to-int-cast -Wno-int-to-pointer-cast -Icommon -o out/l3dtest-host test/rol/l3dtest.c
./out/l3dtest-host
# the stats panel (lib/r3d_hud.c), with a fake clock, key and statistics
gcc -O2 -Wall -Wextra -Werror -fsanitize=address,undefined -Ilib -o out/hudtest-host test/hud/hudtest.c lib/r3d_hud.c
./out/hudtest-host
# (client 0.14-1) the panel's frame rate on a centisecond clock: David Sharp's test
gcc -O2 -Wall -Wextra -Werror -fsanitize=address,undefined -Ilib -o out/fpstest-host test/hud/fpstest.c -lm
./out/fpstest-host
# the direct builds: Linux's libGL and libEGL, linked through stand-ins
# with their names (no -dev packages, nor 64-bit ARM libraries, needed)
direct () {				# compiler, output
  local cc=$1 o=$2 d=out/obj/stub-$(basename "$2")
  mkdir -p "$d"
  $cc -O2 -Wall -DDIRECT $I -c -o "$d/gl1test.o" demo/gl1/gl1test.c
  for lib in GL EGL; do
    $cc -shared -fPIC -Wl,-soname,lib$lib.so.1 -o "$d/lib$lib.so" -x c - <<<"$(nm -u "$d/gl1test.o" | awk -v p="${lib,,}" '$2 ~ "^"p"[A-Z]" {print "void " $2 " (void) {}"}')"
  done
  $cc -o "$o" "$d/gl1test.o" -L"$d" -lGL -lEGL
}
direct gcc out/gl1test-direct
direct aarch64-linux-gnu-gcc out/gl1test-linux
# estest and gl3test find Mesa's functions through eglGetProcAddress: only EGL
direct_es () {				# compiler, output, source
  local cc=$1 o=$2 src=${3:-demo/es/estest.c} d=out/obj/stub-$(basename "$2")
  mkdir -p "$d"
  $cc -O2 -Wall -DDIRECT $I -c -o "$d/test.o" "$src"
  $cc -shared -fPIC -Wl,-soname,libEGL.so.1 -o "$d/libEGL.so" -x c - <<<"$(nm -u "$d/test.o" | awk '$2 ~ "^egl[A-Z]" {print "void " $2 " (void) {}"}')"
  $cc -o "$o" "$d/test.o" -L"$d" -lEGL
}
direct_es gcc out/estest-direct
direct_es aarch64-linux-gnu-gcc out/estest-linux
direct_es gcc out/gl3test-direct demo/gl3/gl3test.c
direct_es aarch64-linux-gnu-gcc out/gl3test-linux demo/gl3/gl3test.c
ls -la out/modules out/libRISC3D.a "out/r3dtest,ff8" "out/gl1test,ff8" out/rol-3d

# the package (the kit carries it; a delivered version is kept)
tools/mkdeb.sh >/dev/null

# kits and releases: one already made is delivered and kept, never made
# again (a change gets a new version)
# kit ZIP FOLDER FILES...: only the current release's zip (RELEASE_ZIP) is
# made. Earlier kits are listed below as a record of what each held; they
# are kept if out/ still has them, and never remade, since their inputs
# (the module, V3DRender) have moved on since.
RELEASE_ZIP=${RELEASE_ZIP:-out/RISC3D-0.20-6.zip}
kit ()
{
  if [ -e "$1" ]; then echo "kept $1"; return; fi
  if [ "$1" != "$RELEASE_ZIP" ]; then echo "not remade: $1 (an earlier release's)"; return; fi
  python3 tools/mkkit.py "$@"
}

# the Pi test kit: a zip for RISC OS, with file types
# (the package as delivered, if there is a copy: KIT_DEB)
kit out/RISC3DTest-34.zip RISC3DTest "kit/!ReadMe,fff" kit/Cube,feb kit/Test,feb \
  kit/GL,feb kit/ES,feb kit/GL3,feb kit/Target,feb kit/TargetExpected,fff kit/Info,feb kit/Overlay,feb \
  kit/linux-tests,fff kit/Track,feb kit/Textures,feb kit/uploads,fff kit/check,fff kit/record,fff kit/replay,fff kit/Lit,feb kit/litlinux,fff kit/litx,fff kit/litx2,fff kit/newmesa,fff kit/verify,fff "out/gl1test08,ff8" "out/r3dcube,ff8" "out/r3dtest,ff8" "out/gl1test,ff8" "out/estest,ff8" \
  "out/gl3test,ff8" "out/targettest,ff8" "out/r3dinfo,ff8" out/gl1test-linux out/estest-linux \
  out/gl3test-linux out/riscos-risc3d_0.19-1_arm64.deb

# kit 35: the same programs for the Windows Dev Kit 2023 test image (ROL's
# WDK2023-GPU-test1, which has 0.19-1 and Mesa 26.1.6 installed): its own
# !ReadMe and the devkit script; no Pi-only scripts (newmesa, verify)
mkdir -p out/kit35 && cp "kit/ReadMe-devkit,fff" "out/kit35/!ReadMe,fff"
kit out/RISC3DTest-35.zip RISC3DTest "out/kit35/!ReadMe,fff" kit/devkit,fff kit/Info,feb \
  kit/Test,feb kit/Cube,feb kit/Overlay,feb kit/GL,feb kit/ES,feb kit/GL3,feb kit/Lit,feb kit/Target,feb \
  kit/TargetExpected,fff kit/Track,feb kit/Textures,feb kit/linux-tests,fff kit/litlinux,fff kit/litx2,fff \
  kit/check,fff kit/record,fff kit/replay,fff kit/uploads,fff "out/gl1test08,ff8" "out/r3dcube,ff8" \
  "out/r3dtest,ff8" "out/gl1test,ff8" "out/estest,ff8" "out/gl3test,ff8" "out/targettest,ff8" \
  "out/r3dinfo,ff8" out/gl1test-linux out/estest-linux out/gl3test-linux out/riscos-risc3d_0.19-1_arm64.deb


# kit 36: RISC3D 0.04 loads its own driver from !RISC3D.GPU; riscos-risc3d
# 0.20-1 installs !RISC3D in !Boot.Resources. The kit also carries a bare
# !RISC3D (GPU empty) for native RISC OS.
mkdir -p out/kit36 && cp "kit/ReadMe-36,fff" "out/kit36/!ReadMe,fff"
kit out/RISC3DTest-36.zip RISC3DTest "out/kit36/!ReadMe,fff" kit/Auto,feb kit/Test,feb \
  kit/Cube,feb kit/Info,feb kit/Lit,feb "out/r3dtest,ff8" "out/r3dcube,ff8" "out/r3dinfo,ff8" "out/gl1test,ff8" \
  out/riscos-risc3d_0.20-1_arm64.deb \
  "dist/!RISC3D/!Boot,feb=!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb=!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff=!RISC3D/!Help,fff" "out/modules/RISC3D,ffa=!RISC3D/RISC3D,ffa" \
  "dist/!RISC3D/GPU/ReadMe,fff=!RISC3D/GPU/ReadMe,fff"
# the !RISC3D release (for PackMan: the Packages project builds the package)
kit out/RISC3D-0.04.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "out/modules/RISC3D,ffa" "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff"

# kit 37 and !RISC3D 0.04-2: !RISC3D's !Boot loads RISC3D itself
mkdir -p out/kit37 && cp "kit/ReadMe-37,fff" "out/kit37/!ReadMe,fff"
kit out/RISC3DTest-37.zip RISC3DTest "out/kit37/!ReadMe,fff" kit/Test,feb \
  "out/r3dtest,ff8" out/riscos-risc3d_0.21-1_arm64.deb \
  "dist/!RISC3D/!Boot,feb=!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb=!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff=!RISC3D/!Help,fff" "out/modules/RISC3D,ffa=!RISC3D/RISC3D,ffa" \
  "dist/!RISC3D/GPU/ReadMe,fff=!RISC3D/GPU/ReadMe,fff"
kit out/RISC3D-0.04-2.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "out/modules/RISC3D,ffa" "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff"

# !RISC3D 0.04-3: one package for every system: RISC3D 0.04, the icon, and
# every driver RISC3D has (each refuses to start where it doesn't belong):
# GPU.Linux3D 0.03 (RISC OS on Linux only). V3DRender to follow.
kit out/RISC3D-0.04-3.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa"

# !RISC3D 0.04-4: Linux3D 0.04 (starts only where rol-3d is installed)
kit out/RISC3D-0.04-4.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa"

# !RISC3D 0.04-5: !Boot and !Run give the Filer its icon (IconSprites)
kit out/RISC3D-0.04-5.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa"

# !RISC3D 0.04-6: V3DRender 0.13 (from V3DRender's release; refuses to start
# but on a Pi 4/400/CM4) joins Linux3D in GPU, with its licence
kit out/RISC3D-0.04-6.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff"

# !RISC3D 0.04-7: V3DRender 0.15 (the latest) in GPU
kit out/RISC3D-0.04-7.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff"

# !RISC3D 0.05-1 (release 0.11): RISC3D 0.05, Linux3D 0.05, V3DRender 0.16 (allocated numbers)
kit out/RISC3D-0.05-1.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff"

# !RISC3D 0.06-1 (release 0.12): RISC3D 0.06 and Linux3D 0.06, contexts that
# share objects; V3DRender 0.16 as in 0.05-1
kit out/RISC3D-0.06-1.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff"

# kit 38: shared contexts in two threads (sharetest), with !RISC3D 0.06-1
# and riscos-risc3d 0.23-1
mkdir -p out/kit38 && cp "kit/ReadMe-38,fff" "out/kit38/!ReadMe,fff"
kit out/RISC3DTest-38.zip RISC3DTest "out/kit38/!ReadMe,fff" kit/Share,feb kit/Test,feb kit/Info,feb \
  "out/sharetest,ff8" "out/r3dtest,ff8" "out/r3dinfo,ff8" out/riscos-risc3d_0.23-1_arm64.deb \
  "dist/!RISC3D/!Boot,feb=!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb=!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff=!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9=!RISC3D/!Sprites,ff9" \
  "dist/!RISC3D/!Sprites11,ff9=!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa=!RISC3D/RISC3D,ffa" \
  "dist/!RISC3D/GPU/ReadMe,fff=!RISC3D/GPU/ReadMe,fff" "out/modules/Linux3D,ffa=!RISC3D/GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=!RISC3D/GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=!RISC3D/GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=!RISC3D/GPU/GPL-2,fff"

# the client release for riscos-mesa (kept if made)
tools/mkclient.sh 0.12
tools/mkclient.sh 0.13
tools/mkclient.sh 0.13-2
tools/mkclient.sh 0.13-3
tools/mkclient.sh 0.13-4
tools/mkclient.sh 0.13-5
tools/mkclient.sh 0.14
tools/mkclient.sh 0.14-1
tools/mkclient.sh 0.15
tools/mkclient.sh 0.15-1
tools/mkclient.sh 0.16
tools/mkclient.sh 0.17
tools/mkclient.sh 0.17-1
tools/mkclient.sh 0.18
tools/mkclient.sh 0.19

# Configure's plug-in, !RISC3DSetup (release 0.13 on)
# (1.12 on) linked with crossdev 1.14's UnixLib (5.0.3.12)
${T}gcc $AC -Wno-format-truncation $I -static -o out/obj/risc3dsetup.elf config/RISC3DSetup/risc3dsetup.c out/libRISC3D.a -lm
${T}strip out/obj/risc3dsetup.elf
"${RISCOS_TOOLCHAIN}/bin/elf2aif" -e out/obj/risc3dsetup.elf "out/RISC3DSetup-RunImage,ff8" >/dev/null

# !RISC3DStats (was !GPUTop; release 0.27 on): what the driver's GPU is
# doing (RISC3D_Statistics)
${T}gcc $AC -Wno-format-truncation -Ilib -static -o out/obj/risc3dstats.elf apps/RISC3DStats/risc3dstats.c
${T}strip out/obj/risc3dstats.elf
"${RISCOS_TOOLCHAIN}/bin/elf2aif" -e out/obj/risc3dstats.elf "out/RISC3DStats-RunImage,ff8" >/dev/null

# !RISC3D 0.07-1 (release 0.13): RISC3D 0.07; with !RISC3DSetup, for
# !Boot.Resources.Configure
P=config/RISC3DSetup
kit out/RISC3D-0.07-1.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8"

# !RISC3D 0.08-1 (release 0.14): RISC3D 0.08 (RISC3D$Off), !Boot runs
# Choices:RISC3D.Settings; !RISC3DSetup 1.02 (Configure's RISC3D window:
# laid out in groups, turns driver loading on and off)
kit out/RISC3D-0.08-1.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8"

# !RISC3D 0.08-2 (release 0.15): as 0.08-1, with !RISC3DSetup 1.03 (Set
# stays open; only the choice is a tick box)
kit out/RISC3D-0.08-2.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8"

# !RISC3D 0.08-3 (release 0.16): as 0.08-2, with !RISC3DSetup 1.04 (the
# last row says what draws: the driver in use, or Software3D)
kit out/RISC3D-0.08-3.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8"

# RISC3D-0.09-test1 (22 Nov 2026), a test for Chris Hughes's CM4 (R-Comp
# Ne.X.T): RISC3D 0.09, Linux3D 0.06, V3DRender 0.23 (powers the V3D on
# before reading it: 0.20's likely fix for the CM4 start-up abort), and
# !RISC3DSetup 1.05. Not a release.
kit out/RISC3D-0.09-test1.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8"

# RISC3D-0.09-test2 (22 Nov 2026): as test1, with V3DRender 0.24 (records
# how far its start-up got in V3DRender$Step; no interrupt work until it's
# ready; a part-failed start-up no longer runs the full teardown)
kit out/RISC3D-0.09-test2.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8"

# RISC3D-0.09-test3 (22 Nov 2026): as test2, with V3DRender 0.25 (0.24's
# start-up changes, plus a pool of freed buffer pages)
kit out/RISC3D-0.09-test3.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8"

# RISC3D-0.09-test4 (22 Nov 2026): as test3, with V3DRender 0.26 (no memory
# claimed or freed inside GraphicsV; the GFXH-1897 L2T flush wait)
kit out/RISC3D-0.09-test4.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8"

# !RISC3D 0.09-1 (release 0.17, 22 Nov 2026): RISC3D 0.09, Linux3D 0.06,
# V3DRender 0.26, !RISC3DSetup 1.05 (test4's contents)
kit out/RISC3D-0.09-1.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8"

# !RISC3D 0.09-2 (release 0.18, 23 Nov 2026): 0.09-1 with !RISC3DSetup 1.06
# (its !Run loads SharedUnixLibrary and ARMEABISupport)
kit out/RISC3D-0.09-2.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8"

# RISC3D-0.10-test1 (23 Nov 2026): RISC3D 0.10 (desktop 2D switch),
# !RISC3DSetup 1.08 (2D and z-layer tick boxes), DAClamp run from !Boot,
# V3DRender 0.30 (growing handle tables, its own clamp lift)
kit out/RISC3D-0.10-test1.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8"

# RISC3D-0.10-test2 (23 Nov 2026): as test1, with V3DRender 0.31
# (DRM_IOCTL_RISCOS_PRESENT, for riscos-mesa's EGL)
kit out/RISC3D-0.10-test2.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8"

# !RISC3D 0.10-1 (release 0.19, 23 Nov 2026): RISC3D 0.10, !RISC3DSetup
# 1.08, DAClamp, V3DRender 0.33 (PRESENT, growing tables, boot log)
kit out/RISC3D-0.10-1.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8"

# !RISC3D 0.10-2 (release 0.20, 24 Nov 2026): as 0.10-1 with V3DRender
# 0.35 (memory and interrupt taken on first use; 0.34's IRQ-mode SWI fix)
kit out/RISC3D-0.10-2.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8"

# !RISC3D 0.11-1 (release 0.21, 25 Nov 2026): RISC3D 0.11 (contexts close
# only when a task ends), V3DRender 0.37 (one-pass UIF present; 0.36's
# Service_WimpCloseDown fix)
kit out/RISC3D-0.11-1.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8"

# !RISC3D 0.11-2 (release 0.22, 25 Nov 2026): !RISC3DSetup 1.09 (no
# z-layer tick box; shows the driver's version)
kit out/RISC3D-0.11-2.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8"

# !RISC3D 0.11-3 (release 0.23, 26 Nov 2026): V3DRender 0.38 (scaled
# present), !RISC3DSetup 1.10 (relinked with UnixLib 5.0.3.11)
kit out/RISC3D-0.11-3.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8"

# !RISC3D 0.11-4 (release 0.24, 26 Nov 2026): !RISC3DSetup 1.11 (relinked
# with UnixLib 5.0.3.12)
kit out/RISC3D-0.11-4.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8"

# !RISC3D 0.11-5 (release 0.25, 26 Nov 2026): V3DRender 0.39 (buffer area
# grows to 1 GB, less fragmentation), !RISC3DSetup 1.12 (crossdev 1.14)
kit out/RISC3D-0.11-5.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8"

# !RISC3D 0.12-1 (release 0.26, 27 Nov 2026): RISC3D 0.12
# (RISC3D_Statistics), V3DRender 0.43 (0 A.D. full screen: the second
# 128 MB piece made at first use). !GPUTop waits for V3DRender's reason 6.
kit out/RISC3D-0.12-1.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8"

# !RISC3D 0.12-2 (release 0.27, 27 Nov 2026): V3DRender 0.44 (gives
# statistics, reason 6), and !GPUTop 0.03 in the zip. (Kept as delivered;
# its sources have since been renamed !RISC3DStats, so a rebuild would differ.)
kit out/RISC3D-0.12-2.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!GPUTop/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!GPUTop/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!GPUTop/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!GPUTop/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!GPUTop/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!GPUTop/!RunImage,ff8"

# !RISC3D 0.12-3 (release 0.28, 27 Nov 2026): as 0.12-2, with !GPUTop
# renamed !RISC3DStats (0.04)
kit out/RISC3D-0.12-3.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"

# !RISC3D 0.12-4 (release 0.29, 27 Nov 2026): as 0.12-3, with
# !RISC3DStats 0.05's icon from the RISC3D logo
kit out/RISC3D-0.12-4.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"

# !RISC3D 0.13-1 (release 0.30, 27 Nov 2026): RISC3D 0.13
# (RISC3D_Counters), V3DRender 0.45 (reason 7), !RISC3DStats 0.06 (the
# performance counters card)
kit out/RISC3D-0.13-1.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"

# !RISC3D 0.13-2 (release 0.31, 28 Nov 2026): !RISC3DStats 0.07, drawn as
# RISC OS draws its own windows
kit out/RISC3D-0.13-2.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"

# !RISC3D 0.13-3 (release 0.32, 28 Nov 2026): !RISC3DStats 0.09, its labels
# inside their boxes
kit out/RISC3D-0.13-3.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"

# !RISC3D 0.13-4 (release 0.33, 28 Nov 2026): V3DRender 0.46, !RISC3DStats 0.11
# (QPU shares of 2 x GPU cycles), !RISC3DSetup 1.13 (the Stats button)
kit out/RISC3D-0.13-4.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"

# !RISC3D 0.13-5 (release 0.34, 28 Nov 2026): V3DRender 0.47
kit out/RISC3D-0.13-5.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "out/modules/Linux3D,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"

# !RISC3D 0.13-6 (release 0.35, 29 Nov 2026): V3DRender 0.50. Linux3D stays
# 0.06 (as 0.34's) until 0.07 has been tested on RISC OS on Linux
kit out/RISC3D-0.13-6.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"

# !RISC3D 0.14-1 (release 0.36, 1 Dec 2026): RISC3D 0.14 (driver settings),
# V3DRender 0.51, !RISC3DSetup 1.14. Linux3D stays 0.06 until ROL's test
kit out/RISC3D-0.14-1.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"


# !RISC3D 0.15-1 (release 0.37, 2 Dec 2026): RISC3D 0.15 (*RISC3D names each
# DRM device and its ioctl SWI), V3DRender 0.54. Linux3D stays 0.06 until ROL's test
kit out/RISC3D-0.15-1.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"


# !RISC3D 0.15-2 (release 0.38, 5 Dec 2026): V3DRender 0.59 (published fences);
# RISC3D 0.15 unchanged. Linux3D stays 0.06 until ROL's test
kit out/RISC3D-0.15-2.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"


# !RISC3D 0.15-3 (release 0.39, 11 Dec 2026, the first published since 0.34):
# RISC3D 0.15, V3DRender 0.60. (0.13-6 to 0.15-2 above were test builds.) Linux3D stays 0.06 until ROL's test
kit out/RISC3D-0.15-3.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"

# !RISC3D 0.16-1 (a test build, 13 Dec 2026, not published): RISC3D 0.16, the GPU calls present,
# reserve and import (reasons 9-11); V3DRender 0.61 (answers them); !RISC3DStats 0.12. Linux3D stays 0.06 until ROL's test
kit out/RISC3D-0.16-1.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"

# !RISC3D 0.16-2 (a test build, 13 Dec 2026, not published): EtnaRender 0.12 in GPU. Linux3D stays 0.06 until ROL's test
kit out/RISC3D-0.16-2.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/EtnaRender/EtnaRender,ffa=GPU/EtnaRender,ffa" "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"

# !RISC3D 0.16-3 (a test build, 14 Dec 2026, not published): EtnaRender 0.14. Linux3D stays 0.06 until ROL's test
kit out/RISC3D-0.16-3.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/EtnaRender/EtnaRender,ffa=GPU/EtnaRender,ffa" "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"

# !RISC3D 0.16-4 (release 0.43, 14 Dec 2026): EtnaRender 0.17 (as on the owner's
# ARMX6). 0.16-1 to 0.16-3 were never published. Linux3D stays 0.06 until ROL's test
kit out/RISC3D-0.16-4.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/EtnaRender/EtnaRender,ffa=GPU/EtnaRender,ffa" "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"

# !RISC3D 0.16-5 (a test build, 17 Dec 2026, not published): EtnaRender 0.20.
kit out/RISC3D-0.16-5.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/EtnaRender/EtnaRender,ffa=GPU/EtnaRender,ffa" "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"

# !RISC3D 0.16-6 (release 0.45, 17 Dec 2026): EtnaRender 0.22 (allocated numbers;
# cleaning by address; claimclean, gpuclock). 0.16-5 (0.44) was never published.
kit out/RISC3D-0.16-6.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/EtnaRender/EtnaRender,ffa=GPU/EtnaRender,ffa" "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"

# !RISC3D 0.17-1 (20 Dec 2026): RISC3D 0.17 (Wait, GPUCaps, Release; flags bit 9),
# EtnaRender 0.23 (CLEAN_SRC; 0.17's reasons 12-14).
kit out/RISC3D-0.17-1.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/EtnaRender/EtnaRender,ffa=GPU/EtnaRender,ffa" "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"


# !RISC3D 0.17-2 (20 Dec 2026): V3DRender 0.62 and EtnaRender 0.24, both answering
# RISC3D 0.17's reasons 12-14.
kit out/RISC3D-0.17-2.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/EtnaRender/EtnaRender,ffa=GPU/EtnaRender,ffa" "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"


# !RISC3D 0.18-1 (20 Dec 2026): RISC3D 0.18 (CPURead, flags bit 10), EtnaRender 0.25
# (IN_FENCE, reason 15).
kit out/RISC3D-0.18-1.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/EtnaRender/EtnaRender,ffa=GPU/EtnaRender,ffa" "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"


# !RISC3D 0.18-2 (21 Dec 2026): V3DRender 0.63 (IN_FENCE, reason 15, GPU-wide
# fences; RISC3D_Wait invalidates before it returns).
kit out/RISC3D-0.18-2.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/EtnaRender/EtnaRender,ffa=GPU/EtnaRender,ffa" "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"


# !RISC3D 0.18-3 (21 Dec 2026): EtnaRender 0.28 (the GC320: YUV presents, its own
# queue, GPU-wide fences across both cores; setting video2d, off by default).
kit out/RISC3D-0.18-3.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/EtnaRender/EtnaRender,ffa=GPU/EtnaRender,ffa" "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"


# !RISC3D 0.18-4 (21 Dec 2026): V3DRender 0.64 (NV12 presents through the TFU;
# CPURead -EFAULT).
kit out/RISC3D-0.18-4.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/EtnaRender/EtnaRender,ffa=GPU/EtnaRender,ffa" "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"


# !RISC3D 0.19-1 (21 Dec 2026): RISC3D 0.19 (RISC3D_Convert, flags bit 11),
# EtnaRender 0.30 (reason 16; no CPU waits between its two cores).
kit out/RISC3D-0.19-1.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/EtnaRender/EtnaRender,ffa=GPU/EtnaRender,ffa" "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"


# !RISC3D 0.20-1 (22 Dec 2026): RISC3D 0.20 (context numbers never given
# twice, and the review's other fixes), !RISC3DSetup 1.16, V3DRender 0.65,
# EtnaRender 0.35.
kit out/RISC3D-0.20-1.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/EtnaRender/EtnaRender,ffa=GPU/EtnaRender,ffa" "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"


# !RISC3D 0.20-2 (22 Dec 2026): 0.20-1 with V3DRender 0.66 and EtnaRender 0.37
# (0.20-1 was a test kit, not released).
kit out/RISC3D-0.20-2.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/EtnaRender/EtnaRender,ffa=GPU/EtnaRender,ffa" "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"


# !RISC3D 0.20-3 (24 Dec 2026): 0.20-2 with EtnaRender 0.38.
kit out/RISC3D-0.20-3.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/EtnaRender/EtnaRender,ffa=GPU/EtnaRender,ffa" "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"


# !RISC3D 0.20-4 (24 Dec 2026): 0.20-3 with EtnaRender 0.39.
kit out/RISC3D-0.20-4.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/EtnaRender/EtnaRender,ffa=GPU/EtnaRender,ffa" "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"


# !RISC3D 0.20-5 (28 Dec 2026): 0.20-4 with V3DRender 0.69 and EtnaRender 0.40.
kit out/RISC3D-0.20-5.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.06,ffa=GPU/Linux3D,ffa" \
  "third/EtnaRender/EtnaRender,ffa=GPU/EtnaRender,ffa" "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"


# !RISC3D 0.20-6 (31 Dec 2026): 0.20-5 with Linux3D 0.09 (a context's memory
# is a dynamic area, so MWC's worker cores have it on RISC OS on Linux).
kit out/RISC3D-0.20-6.zip '!RISC3D' "dist/!RISC3D/!Boot,feb" "dist/!RISC3D/!Run,feb" \
  "dist/!RISC3D/!Help,fff" "dist/!RISC3D/!Sprites,ff9" "dist/!RISC3D/!Sprites11,ff9" "out/modules/RISC3D,ffa" "dist/!RISC3D/DAClamp,ffc" \
  "dist/!RISC3D/GPU/ReadMe,fff=GPU/ReadMe,fff" "third/Linux3D/Linux3D-0.09,ffa=GPU/Linux3D,ffa" \
  "third/EtnaRender/EtnaRender,ffa=GPU/EtnaRender,ffa" "third/V3DRender/V3DRender,ffa=GPU/V3DRender,ffa" "dist/!RISC3D/GPU/Licences,fff=GPU/Licences,fff" \
  "dist/!RISC3D/GPU/GPL-2,fff=GPU/GPL-2,fff" \
  "$P/!Boot,feb=/!RISC3DSetup/!Boot,feb" "$P/!Run,feb=/!RISC3DSetup/!Run,feb" "$P/!Help,fff=/!RISC3DSetup/!Help,fff" \
  "$P/Messages,fff=/!RISC3DSetup/Messages,fff" "$P/!Sprites,ff9=/!RISC3DSetup/!Sprites,ff9" \
  "$P/!Sprites11,ff9=/!RISC3DSetup/!Sprites11,ff9" "$P/CoSprite,ff9=/!RISC3DSetup/CoSprite,ff9" \
  "$P/CoSprite11,ff9=/!RISC3DSetup/CoSprite11,ff9" "$P/CoSprite22,ff9=/!RISC3DSetup/CoSprite22,ff9" \
  "out/RISC3DSetup-RunImage,ff8=/!RISC3DSetup/!RunImage,ff8" \
  "apps/RISC3DStats/!Boot,feb=/!RISC3DStats/!Boot,feb" "apps/RISC3DStats/!Run,feb=/!RISC3DStats/!Run,feb" \
  "apps/RISC3DStats/!Help,fff=/!RISC3DStats/!Help,fff" "apps/RISC3DStats/!Sprites,ff9=/!RISC3DStats/!Sprites,ff9" \
  "apps/RISC3DStats/!Sprites11,ff9=/!RISC3DStats/!Sprites11,ff9" "out/RISC3DStats-RunImage,ff8=/!RISC3DStats/!RunImage,ff8"


[ -e "$RELEASE_ZIP" ] || { echo "build.sh: $RELEASE_ZIP wasn't made" >&2; exit 1; }
