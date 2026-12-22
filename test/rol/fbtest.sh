#!/bin/sh
# test/rol/fbtest.sh [rol-3d]: fbtest and the other host tests' helper, run
# with this machine's Mesa (drawing in software will do).
# Copyright (c) 2026 Andrew Youll. MIT licence (see LICENSE).
cd "$(dirname "$0")/../.."
"${1:-out/rol-3d-host}" >out/fbtest-server.log 2>&1 &
p=$!
sleep 1
out/fbtest-host && out/fbtest-host es
r=$?
kill $p
exit $r
