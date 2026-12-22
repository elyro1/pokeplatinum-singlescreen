# Sanitizer build and warnings

## ASan + UBSan

```sh
make linux-asan
```

This builds the Linux port into `build_linux_asan/` with AddressSanitizer and UndefinedBehaviorSanitizer (meson
option `-Dsanitize=true`). Every target is instrumented: the game, `lib/`, `src/bwbattle` and the SDK subprojects
(libntr, libntrsystem, ...), plus the host tools that run during the build. It compiles at `-O1`, so the game stays
playable at about half speed.

- UBSan's `shift` check is off: the DS code shifts negative values everywhere, which GCC defines.
- `make linux-asan` sets `ASAN_OPTIONS=detect_leaks=0` while building, because the asset tools leak on exit. Set it
  yourself if you call `ninja -C build_linux_asan` directly.
- libntr's `sim_vars.c` keeps its globals out of ASan (`--param=asan-globals=0`) and in source order
  (`-fno-toplevel-reorder`): the SDK treats neighbouring DS registers and memory blocks as one block, as in the DS's
  memory map.

### Running the game under it

Run it from a scratch run dir, like any test run (AGENTS.md, "Running the game for checks"), with a copy of
`build_linux_asan/pokeplatinum/main`. The ROM-extracted assets are the same as `build_linux`'s, so symlink those.

```sh
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=print_stacktrace=1 SDL_AUDIODRIVER=dummy \
    PLATINUM_AUTOPILOT=scene.txt PLATINUM_DEBUG_WILD=25:5 ./main 2> asan.log
```

ASan stops at the first bad access and prints where the memory was allocated or which stack variable it hit.
UBSan reports and goes on. Leak checks are off because GL drivers and SDL leak at exit.

The game takes its heaps from a few big blocks, so ASan doesn't see an overrun or a use after free inside them. Set
`PLATINUM_ASAN_HEAP=1` to allocate every game heap block with `malloc` instead. That also shows harmless reads the DS
game makes just after a free; with `ASAN_OPTIONS=detect_leaks=0:halt_on_error=0` ASan goes on after them, but it quits
without a message at 25 different errors.

`test_link_packets.py` ([scene_runs.md](scene_runs.md)) runs this build with both.

Expected UBSan noise:

- `mi_dma.c` and `timer.h`, "insufficient space": the SDK writes neighbouring registers through one register's
  address, as above.
- `g2d_CellAnimation.c` / `g2d_MultiCellAnimation.c`, misaligned `NNSG2dAnimDataSRT`: animation data read in place
  from ROM files. x86 tolerates unaligned loads.

## Warnings

`src/port`, the bwbattle adapter and `src/bwbattle` build with `-Wall`. The decomp code and the SDK keep their
warnings off (`-w`). The SDK's headers are included as system headers in those targets, so only warnings in our own
files show. `-Dport_werror=true` turns them into errors:

```sh
meson configure build_linux -Dport_werror=true
```

The port files build as the static library `libport`, whose objects are linked into `main`. Their objects are in
`build_linux/libport.a.p/`, not `main.p/`.

libntr's simulator (`subprojects/libntr/libraries/sim`) builds with `-Wall` too; `port_werror` doesn't reach it. Its
vendored code (imgui, ImGuiFileDialog, glad, blip-buf, inih, fireflower) builds as `libsim_vendor` without warnings, so
tests that link those objects find them in `libsim_vendor.a.p/`. `make mingw` compiles C++ with `-Werror`, so a warning
that only Windows raises (`u32` is `unsigned long` there) breaks that build.
