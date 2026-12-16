#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
build=$(mktemp -d "${TMPDIR:-/tmp}/marker-tests.XXXXXX")
trap 'rm -f "$build/logic" "$build/basic" "$build/audio"; rmdir "$build"' EXIT
cxx="${CXX:-c++}"
"$cxx" -std=c++17 -Wall -Wextra -Werror tests/logic.cpp -o "$build/logic"
"$build/logic"
for name in basic audio; do
  mode=0
  if [ "$name" = audio ]; then mode=1; fi
  "$cxx" -std=c++17 -Wall -Wextra -Werror -Itests/sim -DENABLE_DFPLAYER="$mode" tests/firmware.cpp -o "$build/$name"
  "$build/$name"
done
