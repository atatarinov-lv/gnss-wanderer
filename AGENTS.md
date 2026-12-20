# AGENTS.md

Guidance for AI coding agents working in this repository.

## Project overview

`gnss-wanderer` is a C library + CLI that reads GNSS data from u-blox 8 series USB receivers on Linux and macOS. Pipeline: `ublox_ingress` (serial read) → `gnss_pump` (NMEA parse into `_Atomic GNSS_Data`) → `mixer` (validate + output), with loops driven by `trunner` pthread wrappers. See README.md for the full picture.

## Commands

```sh
make              # release build (build/*.a, build/*.so, bin/gnss-wanderer, bin/cmdfmt)
make dev          # debug build
make tests        # build + run unit tests (via tests/runtests.sh)
make build_tests  # compile test binaries only
make clean        # remove build/bin artifacts
make check        # grep sources for dangerous functions (strcpy, sprintf, strtok, ...)
make install      # install static lib to $(PREFIX)/lib
```

- After any change, run `make && make tests` to verify. CI does the same on PRs to `main` (plus `make check`) and `make` on pushes to other branches.
- Dependencies: Linux needs `libudev-dev` + `libatomic1`; macOS needs Homebrew `libatomic_ops` and links IOKit/CoreFoundation.
- Extra flags go through `OPTFLAGS` (e.g. `make dev OPTFLAGS="-fsanitize=address"`).

## Code conventions

- **Language/style:** C, tab indentation, Allman braces, `char *p` pointer style; no linter or formatter is configured. Refactored modules also carry module- and function-level doc comments — follow the same pattern.
- **Module pattern:** each module is `src/<name>.h` + `src/<name>.c` with:
  - `typedef struct Xxx { XxxConfig cfg; ... } Xxx;` where `XxxConfig` holds injected callbacks/parameters (dependency injection via function pointers is the norm everywhere)
  - `int Xxx_init(XxxConfig cfg, Xxx **out)` returning 0 on success / 1 on failure, `Xxx_destroy(Xxx *)`
  - long-running loop functions with signature `void* loop(void *data)` (e.g. `GNSSPump_pump`, `Mixer_mix`) are passed to `TRunnerConfig.func`
  - public functions named `Xxx_action` (e.g. `UBloxIngress_read`, `NMEA_parse`)
- **Error handling:** use the `src/dbg.h` macros — `check(cond, "msg")`, `check_mem(ptr)`, `sentinel("msg")`. They log and `goto error`; every function using them must have an `error:` label that cleans up (frees/unreferences, destroys what was already initialized) and returns non-zero. Don't mix other error styles inside a module.
- **Logging:** `log_info`/`log_warn`/`log_err`/`debug`/`debugV`/`debugVV` from `src/dbg.h`. Note `debug()` is always compiled in; `debugVV` is stripped in release builds via `-DNDEBUGVV`.
- **Threading:** long-running loops go on `TRunner` threads; cross-thread state uses C11 `_Atomic` with relaxed ordering (the Makefile already links `-latomic` on Linux / `-latomic_ops` on macOS). Shutdown currently relies on `pthread_cancel` — be careful adding cleanup-sensitive logic to thread loops.
- **Platform code:** the Makefile defines `_LINUX` or `_MACOS` plus `_UBLOX8`. Gate OS-specific code with these macros (see the two `find_gnss_device()` implementations in `cmd/main.c`). Only Linux and macOS are supported; anything else fails the build.
- **`_UBLOX8` matters:** `src/ublox_msg.h` only exists under `#ifdef _UBLOX8`, and `ublox_ingress.c`/`cmdfmt.c` depend on it. Don't remove the define from the Makefile.
- **Makefile:** sources are globbed (`src/**/*c src/*.c`) and tests (`tests/*_tests.c`), so new files are picked up automatically — but the globbing is GNU-make-specific. `build/` and `bin/` are generated and gitignored; never commit their contents.

## Testing

- Test framework: `tests/minunit.h` (`mu_suite_start`, `mu_assert`, `mu_run_test`, `RUN_TESTS`). It `#undef`s NDEBUG.
- Add a new test file as `tests/NN_name_tests.c` (NN = next free number, e.g. `06_...`) so the Makefile picks it up; run via `make tests`.
- Existing coverage: models, nmea, trunner, gnss_pump, mixer. `ublox_ingress` has no tests (hardware-dependent). Mock thread/parse/pump behavior the way tests 03–05 do when testing loop modules.

## CI expectations

- PRs to `main`: `make check` (reports dangerous function usage — avoid `strcpy`, `strcat`, `sprintf`, `strtok`, etc. in `src/`) and `make tests` must pass. `make check` is informational (it only greps, never fails the build); `src/ublox_ingress.c` already trips it with `sprintf` — pre-existing, don't treat as a new violation.
- Pushes to non-main branches: `make` must pass.
- Keep both green; don't add dependencies CI doesn't install (`libatomic1`, `libudev-dev` on ubuntu-latest).

## Gotchas

- Serial port is hardcoded to 9600 baud raw mode; `UBloxIngress_init` also writes all `PUBX,40` disable commands on startup.
- NMEA speed is converted knots → km/h (`src/nmea.c`, `KM_PER_KNOT` = 1.852); stdout format is `System|Lat|Long|Speed|Course`.
- `GNSS_Data` uses `float` fields; `UTCTime` is seconds since midnight UTC and its fractional part holds hundredths of a second (`.47` = 470 ms, resolution 0.01 s; see `get_unix_seconds_without_date`). Validation error codes (`E_DATA_*`) live in `src/models.h`.
- No destroy function stops threads: `TRunner_destroy` does not cancel a running thread, and `GNSSPump_destroy`/`Mixer_destroy` only free memory. Stop the runner (`TRunner_stop`) before destroying the module it runs, as `cmd/main.c` does; threads are never joined.
