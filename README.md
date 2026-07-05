# pw_profile

Small command-line tool for listing and switching PipeWire `Audio/Device`
profiles (e.g. switching an audio card between "Analog Stereo" and
"HDMI" output) using `libpipewire` directly - no `wpctl`/`pactl`
subprocess spawning involved.

Built mainly to be called from scripts or from a status bar / shell
like [Quickshell](https://quickshell.org), via `--json` output.

## Why this exists

PipeWire's `Quickshell.Services.Pipewire` module (and similar
higher-level bindings) exposes sinks/sources, but not the underlying
`Device` object's routes/profiles - the level needed to switch outputs
that live on the *same* physical sound card (e.g. built-in speakers vs.
HDMI on a laptop's integrated audio chip). This tool fills that gap.

## Building

Requires PipeWire development headers (`libpipewire-0.3` via
`pkg-config`).

```sh
make
```

This produces a `pw_profile` binary in the project root. Build
artifacts (`.o`/`.d`) go into `build/`, kept separate from `src/`.

```sh
make clean
```

## Installation

```sh
sudo make install
```

Installs the binary to `/usr/local/bin/pw_profile` by default. On
Arch (and most distros), `/usr/local` is the conventional place for
things installed outside the package manager, so this won't conflict
with anything `pacman` owns, and `/usr/local/bin` is on `$PATH` by
default - no extra setup needed.

To remove it again:

```sh
sudo make uninstall
```

Override the install location with `PREFIX` if you need to (not
recommended to use `/usr` directly, since that's pacman's territory):

```sh
sudo make install PREFIX=/usr
```

`DESTDIR` is also supported (staged installs, e.g. for packaging):

```sh
make install DESTDIR=/tmp/pkgroot PREFIX=/usr
```

## Usage

Find your device id first:

```sh
wpctl status
```

Look under `Audio > Devices`, e.g. `47. Built-in Audio [alsa]` → id is
`47`.

```text
Usage:
  ./pw_profile auto [--all] [--json]             # auto-detect device, list profiles
  ./pw_profile auto set <index> [--json]         # auto-detect device, set profile
  ./pw_profile <device_id> [--all] [--json]      # list profiles for a device
  ./pw_profile <device_id> set <index> [--json]  # set profile for a device

  --all   also show profiles marked unavailable (hidden by default)
  --json  print machine-readable JSON on stdout instead of
          human-readable text
```

`auto` mode enumerates every `Audio/Device` on the system: if there's
exactly one, it's used automatically; otherwise you get a list of ids
to pick from.

### Examples

```sh
./pw_profile auto
./pw_profile 47 --all
./pw_profile 47 set 2
./pw_profile auto --json
```

Example JSON output:

```json
{"device_id":47,"profiles":[{"index":0,"description":"Analog Stereo Duplex","available":true},{"index":1,"description":"Off","available":true}]}
```

Error cases also return JSON on stdout, so a caller only needs to
check `stdout` (never `stderr`) when `--json` is passed:

```json
{"error":"device_not_found"}
{"error":"multiple_devices","devices":[{"id":47,"description":"Built-in Audio"},{"id":52,"description":"USB DAC"}]}
{"error":"timeout"}
```

## Project layout

```
include/
  pw_profile_types.h  - shared structs/enums (struct data, etc.)
  pipewire_glue.h      - declarations for pipewire_glue.c
  output.h             - declarations for output.c
src/
  main.c               - CLI parsing, PipeWire connection setup/teardown
  pipewire_glue.c       - registry/device callbacks, binding, syncing
  output.c              - human-readable and JSON formatting
Makefile
```

## Using it from Quickshell

```qml
import Quickshell.Io

Process {
    id: pwProfileProc
    command: ["/path/to/pw_profile", "auto", "--json"]
    stdout: StdioCollector {
        onStreamFinished: {
            const data = JSON.parse(text)
            if (data.error) {
                console.log("error:", data.error)
                return
            }
            for (const p of data.profiles)
                console.log(p.index, p.description, p.available)
        }
    }
}
```

To set a profile, run with `["/path/to/pw_profile", String(deviceId), "set", String(index)]`.

## Caveats

- Only handles `Audio/Device` profiles/routes. Switching between two
  physically distinct sinks (e.g. two separate USB sound cards) is a
  simpler operation (just changing the default sink) and doesn't need
  this tool - `Quickshell.Services.Pipewire`'s
  `preferredDefaultAudioSink` handles that fine on its own.
- No authentication/permission handling beyond whatever your PipeWire
  setup already allows for the calling user.
