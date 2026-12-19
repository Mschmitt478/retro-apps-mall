#!/bin/sh
set -eu
cd "$(dirname "$0")"
CC=${CC:-i686-w64-mingw32-gcc}
WINDRES=${WINDRES:-i686-w64-mingw32-windres}
"$WINDRES" --preprocessor="$CC" --preprocessor-arg=-E --preprocessor-arg=-xc-header --preprocessor-arg=-DRC_INVOKED -O coff mall.rc -o mall.res
"$CC" -Wall -Wextra -Werror -O2 -static -DWINVER=0x0501 -D_WIN32_WINNT=0x0501 \
  -mwindows -Wl,--major-subsystem-version,5,--minor-subsystem-version,1 \
  -Wl,--major-os-version,5,--minor-os-version,1 -Wl,--nxcompat,--dynamicbase \
  -o RetroAppsMall.exe mall.c catalog.c mall.res -lcomctl32 -lwininet -lshell32 -lgdi32
