# gippad — GameSir G7 SE on a PS3

A PS3 VSH plugin, `gippad.sprx`, that makes a wired **GameSir G7 SE** (USB
`3537:1010`, Xbox One / GIP protocol) work as a PS3 controller. Built with the
open-source [PSL1GHT](https://github.com/ps3dev/PSL1GHT) toolchain, no Sony SDK.
Target: the owner's PS3 (CEX 4.93, PS3HEN 3.6.0, webMAN MOD 1.47.50).

Design, measured hardware facts and the test plan:
[`docs/superpowers/specs/2026-12-13-gippad-design.md`](docs/superpowers/specs/2026-12-13-gippad-design.md).

**Status: written, not yet compiled or run.** The toolchain image is still being
built. Nothing here has been proven on the console; the spec's plan goes step by
step with a PS3 test after each.

## What it does

- Claims exactly VID `0x3537` PID `0x1010` through `cellUsbd` (interface 0,
  interrupt endpoints `0x82` in / `0x02` out, 64-byte packets).
- Speaks GIP as the Linux `xpad` driver does: power-on, LED-on and auth-done
  init packets; input report type `0x20`; the Guide button report `0x07` with
  its ack; re-init on the announce `0x02`.
- Registers a virtual ("LDD") PS3 pad and inserts one `CellPadData` per report:
  A→Cross, B→Circle, X→Square, Y→Triangle, LB→L1, RB→R1, LT→L2, RT→R2,
  LS→L3, RS→R3, View→Select, Menu→Start, Guide→PS, d-pad and sticks as is
  (Y inverted for the PS3).
- Logs every return code to `/dev_hdd0/plugins/gippad.log`.

Not yet: rumble, other controllers, Bluetooth, remapping, autoload at boot.

## Layout

| Path | Job |
|---|---|
| `Makefile` | PSL1GHT `templates/vsh-plugin` shape, plus the import-stub library below |
| `src/main.c` | `module_start`/`module_stop`, worker thread (10 s settle, register, idle, teardown) |
| `src/usb.c` | `cellUsbd` LDD: probe/attach/detach, descriptor walk, pipes, SET_CONFIGURATION, read loop, out queue |
| `src/gip.c` | Xbox One protocol: init packets, input parsing, Guide ack |
| `src/vpad.c` | virtual PS3 pad: register, map, `cellPadLddDataInsert`, unregister |
| `src/log.c` | append-only log, `[sec.mmm] text` |
| `src/gippad.h` | shared types, constants and prototypes |
| `stub/cellUsbd/`, `stub/sys_io/` | `.nids` name lists + `config.h` for the two XMB libraries the toolchain does not ship under Sony's names |
| `reference/` | read-only sources this was written against (ps3xpad, webMAN's vpad.h, Linux xpad.c) |
| `toolchain/PSL1GHT/` | the toolchain checkout (gitignored) |

### How the imports work

PSL1GHT builds its own XMB stubs (`ppu/sprx/libvsh`) from short per-library
lists: `<lib>.nids` with one function name per line, and `config.h` with the
library's import-record header. `prxgen nids` computes Sony's NID for each name
(the first four bytes of SHA-1(name + fixed suffix)), and the result is
assembled with PSL1GHT's stub sources. `stub/` does the same for `cellUsbd`
(libusbd.sprx) and `sys_io` (the pad library). Every NID in those lists was
cross-checked against PSL1GHT's own `libusb`/`libio` tables, which carry the
same functions under PSL1GHT names with NIDs from a firmware dump.

## Build

The short way, from Git Bash or any shell with Docker:

```sh
./build.sh          # -> build/gippad.sprx
./deploy.sh         # upload + load into slot 3 on 192.168.1.4 (args: [ip] [slot])
./log.sh            # print /dev_hdd0/plugins/gippad.log
```

What `build.sh` does by hand: in the `ps3tc` Docker container (image
`ps3dev-build`), with the toolchain on the `ps3dev` volume at
`/usr/local/ps3dev` and this directory mounted at `/src`:

```sh
docker run --rm -v ps3dev:/usr/local/ps3dev -v "$PWD":/src -w /src \
    -e PS3DEV=/usr/local/ps3dev -e PSL1GHT=/usr/local/ps3dev ps3dev-build make
```

or, if the `ps3tc` container is already running with `/src` mounted:

```sh
docker exec -w /src -e PS3DEV=/usr/local/ps3dev -e PSL1GHT=/usr/local/ps3dev ps3tc make
```

Output: `gippad.sprx` (signed by `make_sprx --pad`; never use `fself` on it, a
fake-signed module shuts a HEN console down — PSL1GHT `PRX.md`). `make clean`
removes `build/` and the outputs.

Before the first load of this plugin, build and load PSL1GHT's stock
`templates/vsh-plugin` once: its XMB notification proves toolchain, signing and
loading, so a failure afterwards is in this code.

## Deploy and load (webMAN MOD)

Replace `<ps3>` with the console's address (DHCP; `.4` at the time of writing).
FTP and HTTP need no credentials.

```sh
# copy
curl -T gippad.sprx ftp://<ps3>/dev_hdd0/plugins/gippad.sprx

# load into a free slot (3 here)
curl "http://<ps3>/loadprx.ps3?prx=/dev_hdd0/plugins/gippad.sprx&slot=3"

# read the log
curl ftp://<ps3>/dev_hdd0/plugins/gippad.log

# unload
curl "http://<ps3>/unloadprx.ps3?slot=3"
```

Expect an XMB notification about 10 s after loading, then plug the pad in. On
HEN an unloaded module keeps its slot entry, so to load a *new build* run
`curl "http://<ps3>/restart.ps3"` first; HEN re-enables itself after the
restart. A frozen XMB is cleared the same way.

Keep the old `xpad.sprx` unloaded while testing: it would compete for the pad.

## Warning

**Do not add `gippad.sprx` to `boot_plugins.txt` until it has been proven.** A
plugin in that file starts at every boot (on HEN, every time HEN is enabled); one
that crashes the XMB there locks the console into a crash at every start.
Load it through webMAN into a free slot during development, so a restart clears
any crash.

## References

- `reference/ps3xpad-alpha/src/main.c` — the plugin already driving pads on this
  console: `cellUsbd` LDD registration, descriptor scan, pipes, transfer
  callbacks, the `sys_pad_dbg_ldd_*` virtual-pad registration, `CellPadData`.
- `reference/webman/vpad.h` — webMAN MOD's virtual pad and the LDD PS-button bit.
- `reference/linux/xpad.c` — the GIP protocol: init packets, input layout, Guide ack.
- `toolchain/PSL1GHT/PRX.md` — how VSH plugins are built and the 8-byte
  function-descriptor trap for callbacks.

## Status (2026-12-13)

v0.1 works on the owner's PS3 (CEX 4.93 + PS3HEN 3.6.0): the G7 SE navigates the XMB and
its Xbox button opens the PS menu. Installed permanently: `/dev_hdd0/boot_plugins.txt` lists
`/dev_hdd0/plugins/gippad.sprx` after webMAN. The binary is not in the repository: build it with `./build.sh`.

Also confirmed by the owner on 2026-12-13: button mapping, unplug/replug, and in-game input.

### If the XMB ever misbehaves after boot

The plugin waits 10 s before touching anything, and webMAN's FTP is up by then, so remove the
plugin's line from the boot list over FTP and restart:

    curl ftp://<ps3>/dev_hdd0/boot_plugins.txt -o boot_plugins.txt
    # delete the gippad line, then
    curl -T boot_plugins.txt ftp://<ps3>/dev_hdd0/boot_plugins.txt
    curl http://<ps3>/restart.ps3

## Licence and credits

GPL-2.0-only (see `LICENSE`). The Xbox One protocol handling in `src/gip.c` is written from
the Linux kernel's `xpad.c` driver, which is GPL-2.0, so this project carries the same licence.

Built on the work of: the ps3dev team (PSL1GHT, ps3toolchain), OsirisX and mrkoelie (PS3xPAD),
aldostools (webMAN MOD), the RPCS3 team, and the Linux `xpad` driver's authors. See
`reference/README.md`.

PlayStation and PS3 are trademarks of Sony Interactive Entertainment; Xbox is a trademark of
Microsoft; GameSir is a trademark of its owner. This project is not affiliated with or endorsed
by any of them. It runs only on a console with PS3HEN or a custom firmware and does not itself
modify or circumvent anything.
