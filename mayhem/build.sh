#!/usr/bin/env bash
# mayhem/build.sh — build Onion's fuzz harnesses (sanitized) and its test programs (normal flags).
# Onion's apps build per-app with make for the Miyoo Mini; here the shared host sources (PLATFORM_LINUX)
# are compiled directly, as upstream's test/Makefile does. Vendored code: include/cjson, include/sqlite3
# (third-party, left uninstrumented), include/SDL/SDL_rotozoom.c (on the image path, instrumented).
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${STANDALONE_FUZZ_MAIN:=/opt/mayhem/StandaloneFuzzTargetMain.c}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
H="$SRC/mayhem/harnesses"
B="$SRC/mayhem/build-fuzz"
T="$SRC/mayhem/build-test"
mkdir -p "$B" "$T"

DEFS="-DPLATFORM_LINUX -DONION_VERSION=\"4.x.x-fuzz\""
INC="-I$SRC/include -I$SRC/src/common -I$SRC/src -I$H"
SDL_CFLAGS="$(sdl-config --cflags | sed 's#-I/usr/include/SDL##')"
SDL_LIBS="-lSDL_image $(sdl-config --libs)"
UTILS="src/common/utils/str.c src/common/utils/log.c src/common/utils/file.c"

# --- 1) sanitized fuzz build -------------------------------------------------------------------
FZ="$SANITIZER_FLAGS $DEBUG_FLAGS -O1 -fsanitize=fuzzer-no-link"
# cJSON is the parser the JSON targets exercise, so it is instrumented with the project.
$CC $FZ -c include/cjson/cJSON.c -o "$B/cJSON.o"
# Vendored sqlite: debug info, no sanitizers/coverage (third-party, not the target).
[ -f "$B/sqlite3.o" ] && [ "$B/sqlite3.o" -nt include/sqlite3/sqlite3.c ] || \
  $CC -O1 $DEBUG_FLAGS -DSQLITE_THREADSAFE=0 -c include/sqlite3/sqlite3.c -o "$B/sqlite3.o"
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$B/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$B/standalone_main.o"
UOBJ=""
for f in $UTILS; do
  o="$B/$(basename "${f%.c}").o"
  $CC $FZ $DEFS $INC -c "$f" -o "$o"; UOBJ="$UOBJ $o"
done
$CC $FZ $DEFS $INC $SDL_CFLAGS -c include/SDL/SDL_rotozoom.c -o "$B/SDL_rotozoom.o"
$CC $FZ $DEFS $INC $SDL_CFLAGS -c src/infoPanel/imagesCache.c -o "$B/imagesCache.o"

link_c() { # name harness extra-objs... ; extra libs in $LIBS
  local name="$1" src="$2"; shift 2
  $CC $FZ $DEFS $INC $SDL_CFLAGS -c "$H/$src" -o "$B/$name.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$B/$name.o" "$@" "$B/lsan_off.o" $LIBS -lm -lpthread -ldl -o "$SRC/mayhem/$name"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$B/standalone_main.o" "$B/$name.o" "$@" "$B/lsan_off.o" $LIBS -lm -lpthread -ldl -o "$SRC/mayhem/$name-standalone"
}
LIBS="$SDL_LIBS"  link_c fuzz_infopanel_image   fuzz_infopanel_image.c   "$B/imagesCache.o" "$B/SDL_rotozoom.o" $UOBJ
LIBS=""           link_c fuzz_json_game_entry   fuzz_json_game_entry.c   "$B/cJSON.o" $UOBJ
LIBS=""           link_c fuzz_file_keyvalue     fuzz_file_keyvalue.c     $UOBJ
LIBS="-lSDL_ttf $SDL_LIBS" link_c fuzz_theme_config fuzz_theme_config.c "$B/cJSON.o" $UOBJ
LIBS=""           link_c fuzz_playactivity_rompath fuzz_playactivity_rompath.c "$B/sqlite3.o" $UOBJ

# --- 2) test programs, normal flags ----------------------------------------------------------
# Upstream's gtest suite (test/Makefile's sources), plus known-answer checks of the fuzzed parsers.
NF="-O2 $COVERAGE_FLAGS"
$CXX $NF $DEFS -I"$SRC/include" -I"$SRC/src/common" $SDL_CFLAGS -x c++ -std=c++17 -c test/test_infoPanel.cpp -o "$T/test_infoPanel.o"
$CC $NF $DEFS -I"$SRC/include" -I"$SRC/src/common" $SDL_CFLAGS -c src/infoPanel/imagesCache.c -o "$T/imagesCache.o"
$CC $NF $DEFS -I"$SRC/include" $SDL_CFLAGS -c include/SDL/SDL_rotozoom.c -o "$T/SDL_rotozoom.o"
TOBJ=""
for f in $UTILS; do o="$T/$(basename "${f%.c}").o"; $CC $NF $DEFS $INC -c "$f" -o "$o"; TOBJ="$TOBJ $o"; done
$CC $NF -c include/cjson/cJSON.c -o "$T/cJSON.o"
$CXX $NF "$T/test_infoPanel.o" "$T/imagesCache.o" "$T/SDL_rotozoom.o" $TOBJ $SDL_LIBS -lgtest -lgtest_main -lpthread -lm -o "$T/test_infoPanel"
$CC $NF $DEFS $INC -c "$H/selftest.c" -o "$T/selftest.o"
$CC $NF "$T/selftest.o" "$T/cJSON.o" $TOBJ -lm -o "$T/selftest"
echo "build.sh: done"
