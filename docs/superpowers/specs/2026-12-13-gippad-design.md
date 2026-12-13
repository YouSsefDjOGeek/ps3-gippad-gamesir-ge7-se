# gippad — GameSir G7 SE on PS3 (Xbox One protocol VSH plugin)

Date: 2026-12-13. Status: approved in chat (approach A, "G7 SE only", "working first, not perfect").
Outcome 2026-12-13: v0.1 built, loaded and working on the XMB the same day; step 1b dropped
(see `reference/g7se-modes.md`: the identity is decided during lv2 enumeration, before any
plugin runs). Installed in `boot_plugins.txt` at the owner's request before steps 4-5 were tested.

## Goal

A PS3 VSH plugin, `gippad.sprx`, that makes a wired GameSir G7 SE (USB `3537:1010`,
Xbox One / GIP protocol) work as a PS3 controller on the owner's PS3 (CEX 4.93 + PS3HEN
3.6.0, webMAN MOD 1.47.50). Built with the open-source PSL1GHT toolchain, no Sony SDK.

Acceptance: with the plugin loaded through webMAN, plugging the G7 SE in gives a pad that
navigates the XMB (d-pad, left stick, Cross/Circle), and the Xbox button opens the PS3
home menu (PS button). A game test comes after that.

## Non-goals (for now)

Rumble, other controllers, a device-list file, autoload at boot (added by hand once it
works), button remapping, Bluetooth.

## Facts established on the hardware (2026-12-13)

- On the PS3 the G7 SE always enumerates as `3537:1010` (GIP). It becomes `3537:10A0`
  (Xbox 360 class) only for Windows. Xbox+Share does nothing on the PS3. Do not try again.
- When a plugin claims `3537:1010`, attach works with interface 0 alt 0, `ep_in 0x82`,
  `ep_out 0x02`, 64-byte payload; `set_configuration` succeeds; a first 32-byte packet
  arrives ~11 s later (the GIP announce). No freeze.
- webMAN loads a plugin with `GET http://<ps3>/loadprx.ps3?prx=<path>&slot=N` and
  unloads with `/unloadprx.ps3?slot=N`. On HEN an unloaded module keeps its slot entry,
  so a *reload* needs `GET /restart.ps3`; HEN came back enabled by itself after that.
- PS3 address is DHCP and has changed between boots; reserve it on the router. FTP and
  HTTP on the PS3 need no credentials.
- The PS3 drives the owner's DualSense natively; the old `xpad.sprx` is not needed and
  must stay unloaded while testing so it cannot compete for the pad.

## Design

One module, five small source files, one job each:

| File | Job |
|---|---|
| `src/main.c` | `module_start`/`module_stop`, worker thread (10 s settle, then register), clean shutdown. Template: PSL1GHT `templates/vsh-plugin`. |
| `src/usb.c` | `cellUsbdRegisterExtraLdd` for exactly `0x3537:0x1010`; probe/attach/detach callbacks; descriptor scan; open pipes `0x82` in / `0x02` out; `cellUsbdSetConfiguration`; interrupt read loop with resubmit. |
| `src/gip.c` | Xbox One protocol, from `reference/linux/xpad.c`: generic init sequence (`xboxone_power_on`, `xboxone_led_on`, `xboxone_auth_done`, sequence byte incremented per packet); parse type `0x20` input (buttons bytes 4–5, triggers LE16 at 6 and 8, sticks LE16 signed at 10/12/14/16); type `0x07` Guide report with its ack (`xpadone_ack_mode_report`); type `0x02` announce triggers (re)init. |
| `src/vpad.c` | PS3 virtual pad: register via `sys_pad_dbg_ldd_register_controller` / `cellPadLddRegisterController` (follow `reference/ps3xpad-alpha/src/main.c`), fill `CellPadData` (digital1/digital2 bits, pressure bytes, analog 0–255 with centre 0x80), `cellPadLddDataInsert` per report. Layout constants: `reference/webman/vpad.h`, `reference/ps3xpad-alpha/src/ControlStruct.h`. |
| `src/log.c` | Append-only text log `/dev_hdd0/plugins/gippad.log` via `sysLv2Fs*`, `[seconds] message` like the existing plugin. Also `vshtask_notify` for load/attach/detach. |

Button map (Xbox → PS3): A→Cross, B→Circle, X→Square, Y→Triangle, LB→L1, RB→R1,
LT→L2 (analog), RT→R2 (analog), LS click→L3, RS click→R3, View→Select, Menu→Start,
Guide→PS, d-pad→d-pad, sticks→sticks (invert Y: GIP up is positive, PS3 up is 0x00).

Imports the open toolchain does not ship (`cellUsbd*`, `cellPadLdd*`): declared in a
`.nids` stub list by **name**; PSL1GHT's `prxgen nids` computes Sony NIDs from the name.
Verify by linking; a wrong name fails to link, it does not fail on the console.

Known trap (PRX.md): callbacks handed to the XMB's libraries need Sony's 8-byte function
descriptor — wrap every callback with `__get_opd32()` from `<ppu-asm.h>`.

Error handling: every USB/pad call result is logged with the code; attach failure
releases pipes and returns; detach unregisters the pad; `module_stop` detaches, closes
pipes, unregisters the LDD and joins the thread. No retries that could spin.

## Build and test loop

- Toolchain: Docker container `ps3tc` (image `ps3dev-build`), toolchain installed to the
  named volume `ps3dev` at `/usr/local/ps3dev`, `PSL1GHT=/usr/local/ps3dev`. Build the
  plugin in a container with the project mounted at `/src`: `make` → `gippad.sprx`
  (padded, signed by `make_sprx`; never `fself`).
- Smoke test first: build PSL1GHT's stock `templates/vsh-plugin`, load it on the PS3,
  expect its XMB notification. Proves toolchain + signing + loading before any new code.
- Deploy: `curl -T gippad.sprx ftp://<ps3>/dev_hdd0/plugins/gippad.sprx`; load with
  webMAN into a free slot; read `/dev_hdd0/plugins/gippad.log` over FTP. A crash is
  cleared by `/restart.ps3`; the plugin is never in `boot_plugins.txt` during development.
- Tests are on the real console only; the owner plugs the pad in when asked.

## Plan (each step ends with a PS3 test)

0. Toolchain built; template plugin loads and notifies. (gate for everything else)
1. Skeleton: main + log + usb registration; attach logs the descriptor and pipes. No pad.
1b. Mode-switch experiment (unverified hypothesis, cheap, big payoff): Windows gets the pad
   as `3537:10A0` (XInput) while Linux and the PS3 get `3537:1010`, which fits firmware
   that fingerprints the host by the Microsoft OS string descriptor request
   (GET_DESCRIPTOR, type string, index 0xEE, langid 0) that only Windows sends. At
   attach, send that request once over the control pipe and log whether the device
   detaches and re-enumerates as `10A0`. If it does, the existing `xpad.sprx` (already
   configured for `10A0`) drives it and steps 2-4 are unnecessary.
2. gip init + read loop; log the first input packets as hex.
3. vpad: register the pad, map and insert data; XMB cursor moves.
4. Guide→PS with ack; unplug/replug; `module_stop` clean; load twice across a reboot.
5. README with install line for `boot_plugins.txt`; tag v0.1.
