# gnss-wanderer

A small C library and CLI tooling for reading GNSS data from **u-blox 8 series** USB receivers on **Linux** and **macOS**. It auto-detects the receiver, reads NMEA-0183 sentences from its serial port, parses them into a position/speed/course record, and prints them periodically to stdout.

## How it works

Two worker threads (managed by `TRunner`) form a producer/consumer pipeline connected by a single atomic slot — no locks:

```
serial port ──► UBloxIngress ──► GNSSPump ──► (_Atomic GNSS_Data) ──► Mixer ──► stdout
                 (read lines)     (parse NMEA,        (validate, emit
                                  store every ≥500ms)  every ≥500ms)
```

| Module | Role |
|---|---|
| `src/ublox_ingress` | Opens the serial port (raw mode, 9600 baud), reads NMEA lines, writes u-blox commands. On init it disables all extra NMEA sentences via `PUBX,40` commands |
| `src/gnss_pump` | Pump loop: reads a sentence at a fixed interval, parses it through an injected `parse` callback, stores the latest result in an `_Atomic GNSS_Data` |
| `src/mixer` | Consumer loop: fetches current data, validates it, warns on stale fixes, and hands it to an `outputHandler` |
| `src/trunner` | Thin pthread wrapper (`init`/`start`/`stop`/`destroy`) |
| `src/nmea` | Sentence splitting, field parsing (GLL/GGA/RMC), checksum calculation |
| `src/models` | `GNSS_Data` struct, `GNSS_System` enum, `validate_gnss_data` |
| `src/ublox_msg` | `PUBX,40,...` command templates for disabling NMEA sentences |
| `src/dbg` | Logging macros + `check`/`check_mem`/`sentinel` error-handling macros |

## Building

Requirements:

- C compiler (gcc/clang) and GNU make (the Makefile uses GNU-only features)
- **Linux:** `libudev-dev` and `libatomic1` — e.g. `sudo apt-get install libudev-dev libatomic1`
- **macOS:** IOKit/CoreFoundation frameworks (system) plus `libatomic_ops` — `brew install libatomic_ops`

```sh
make          # release build
make dev      # debug build (no -O2, debug logging compiled in)
make tests    # build and run unit tests
make clean    # remove build artifacts
make install  # install static lib to $(PREFIX)/lib (default /usr/local)
```

`make` produces:

- `build/libgnss-wanderer.a` — static library (the integration artifact)
- `build/libgnss-wanderer.so` — shared library
- `bin/gnss-wanderer` — data streaming CLI
- `bin/cmdfmt` — u-blox command formatter CLI

Extra compiler flags can be passed via `OPTFLAGS`, e.g. `make dev OPTFLAGS="-fsanitize=address"`.

The Makefile defines `-D_UBLOX8` plus `-D_LINUX` or `-D_MACOS` based on `uname -s`; any other OS is rejected.

## CLI tools

### `bin/gnss-wanderer`

No flags. It:

1. Detects the first u-blox USB serial device (vendor ID `0x1546`) via libudev (Linux) or IOKit (macOS)
2. Opens it and disables redundant NMEA sentences
3. Runs the pump and mixer threads and prints one line per mix interval:

```
System|Lat|Long|Speed|Course
1|55.755826|37.617650|42.135000|187.420000
```

- `System`: `1` = GPS+GLONASS combination, `2` = GPS, `3` = GLONASS
- `Lat`/`Long`: decimal degrees
- `Speed`: km/h (converted from NMEA knots)
- `Course`: degrees

Press `Ctrl+C` to stop.

### `bin/cmdfmt`

Prints u-blox command strings with a valid NMEA checksum, ready to be written to the receiver (useful for custom configuration):

```sh
bin/cmdfmt -gsv -gsa -vtg -zda         # shorthand for PUBX,40 disable commands
bin/cmdfmt "PUBX,40,TXT,0,0,0,0,0,0"   # any command passes through verbatim
# → $PUBX,40,GSV,0,0,0,0,0,0*59
```

Shorthand flags: `-gsv`, `-gsa`, `-vtg`, `-zda` map to the corresponding `PUBX,40,...` disable commands.

## Testing

Tests use a minimal framework ([`tests/minunit.h`](tests/minunit.h): `mu_assert`, `mu_run_test`, `RUN_TESTS`). Each test file `tests/NN_name_tests.c` compiles into its own binary; `tests/runtests.sh` runs them all and logs failures to `tests/tests.log`.

```sh
make build_tests   # compile test binaries only
make tests         # build + run
VALGRIND="valgrind --error-exitcode=1" make tests   # run under valgrind
```

Current coverage: models (validation, time conversion), nmea (splitting, all field parsers, GLL/GGA/RMC, checksum), trunner, gnss_pump, mixer. `ublox_ingress` has no unit tests (it needs real hardware).

## CI

- `.github/workflows/branch.yml` — on push to non-main branches: full build (`make`)
- `.github/workflows/pr.yml` — on pull requests to `main`: `make check` (reports use of potentially dangerous functions like `strcpy`/`sprintf`) and `make tests`

## Project layout

```
cmd/     CLI entry points (main.c, cmdfmt.c)
src/     library modules
tests/   minunit tests + runner script
build/   generated libraries (gitignored)
bin/     generated binaries (gitignored)
```