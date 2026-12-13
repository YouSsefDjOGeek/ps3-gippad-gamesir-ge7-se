# GameSir G7 SE — USB identities and what makes the pad pick one

Web research, 2026-12-13. Facts over prose; confidence per item: **High** (primary source or
two independent sources), **Medium** (one credible source), **Low**/**UNVERIFIED** (hearsay or
not found). Firmware is the `bcdDevice` field of the device descriptor (6.30 = `0x0630`).

## 1. The identities a G7 SE presents (vendor 0x3537)

| PID | What it is | Interfaces | Seen on | Source |
|---|---|---|---|---|
| `10a0` | **XInput** ("Xbox 360 Controller for Windows"): if0 `FF/5D/01` + if1 HID `03/00/00` with vendor pages `0xfff0/0xff00`, report IDs `0x10 0x12 0x0f` (keyboard/mouse + config channel). Input-only on 6.64 — declares the channel but answers no reads. **First identity on every plug-in** on 6.64. | 2 | Windows; Linux 6.64 for ~1 ms before it drops | [#41](https://github.com/broroeror/gamesir-linux-tools/issues/41), [quirk v1](https://patchew.org/linux/20260927-master-v1-1-96ff85291b25@gmail.com/) — High |
| `1010` | **GIP** ("Xbox Gaming Device", `FF/47/D0`). `xpad` lists it `{ 0x3537, 0x1010, "GameSir G7 SE", 0, XTYPE_XBOXONE }` since Linux 6.14. Firmware 6.30 pads present it directly on Linux. | 2–3 (if0 GIP int `02/82`; g7se.md: bulk `01/81` on if2 alt1, diagnostic-only) | PS3, Linux 6.30; Linux 6.64 only with the 255-byte quirk | [xpad.c](https://raw.githubusercontent.com/torvalds/linux/master/drivers/input/joystick/xpad.c), [commit 36e093c8](https://github.com/torvalds/linux/commit/36e093c8dcc585d0a9e79a005f721f01f3365eba), [g7se.md](https://github.com/broroeror/gamesir-linux-tools/blob/main/docs/g7se.md) — High |
| `1069` | GIP, configurable (Nexus-style register channel answers). Only reached when "the PC firmware enumerates it first" (plug in at the BIOS boot menu, then boot Linux). | 2 | Linux 6.64 via boot-menu trick | g7se.md — Medium |
| `108f` | GIP on both interfaces, no HID interface. One owner's pad, plugged in at the motherboard logo, or after `usbcore.quirks=3537:10a0:gn`. | 2 | Linux 6.64 | #41 — Medium |
| `1082` | **DirectInput/HID fallback** (`hid-generic`, no rumble). Where a 6.64 pad lands after a Linux-style enumeration. Same PID as the K1 Kaleid's HID mode. | 1 | Linux 6.64 hot-plug | quirk v1, [Nobara #536](https://github.com/Nobara-Project/rpm-sources/issues/536) — High |
| `1094` | Android/HID fallback of a *different* GameSir pad that first shows `045e:028e` (XInput). Listed because it is the same fingerprinting behaviour. | 1 | Linux | [linux-usb thread](https://ratatoskr.run/linux-usb/2026/05/17063238/t) — High |

Other GameSir PIDs in `xpad.c`: `1004` T4 Kaleid (X360), `100f` Nova 2 Lite (X360), `1040` Nova
Lite (X360), `109c` G7 Pro (XBOXONE, `MAP_SHARE_BUTTON`). Plus vendor-wide
`XPAD_XBOX360_VENDOR(0x3537)` and `XPAD_XBOXONE_VENDOR(0x3537)`, so any 0x3537 interface of class
`FF/5D/01|81` or `FF/47/D0` binds. Original G7 (not SE) is `3537:1001` ([paroj/xpad #232](https://github.com/paroj/xpad/issues/232)).

## 2. Q1 — What triggers the switch between identities

**The decisive, verified lever is the host's first `GET_DESCRIPTOR(CONFIGURATION)` size.** — High

- Linux: 9-byte config request, then full length, then strings 0/2/1/3 → "the port reports a
  disconnect about 1 ms after the serial number string", `SET_CONFIGURATION` fails `-EPROTO`,
  pad returns as `1082`. With one 255-byte request (what Windows sends) "the only difference",
  the pad "re-enumerates as 3537:1010 on every plug-in". Author's words: the pad
  "re-enumerates in a mode it picks from how the host enumerated it" and "the configuration
  descriptor request size alone decides the mode". Skipping device-qualifier requests changed
  nothing. Tested on 7.2.7/xHCI with runtime `usbcore.quirks=3537:10a0:r`.
  Source: [quirk v1](https://patchew.org/linux/20260927-master-v1-1-96ff85291b25@gmail.com/),
  [v2](https://patchew.org/linux/20261002-master-v2-1-24b05d8792b5@gmail.com/) (v2 only fixes
  the author's name). **Merged**: `drivers/usb/core/quirks.c` in torvalds/master today carries
  `{ USB_DEVICE(0x3537, 0x10a0), .driver_info = USB_QUIRK_WINDOWS_CONFIG_REQ_SIZE }` next to
  Razer BlackShark V3, HyperX Cloud III and ShanWan entries; the flag is `BIT(19)`, letter `r`
  ([quirks.h](https://raw.githubusercontent.com/torvalds/linux/master/include/linux/usb/quirks.h),
  [quirks.c](https://raw.githubusercontent.com/torvalds/linux/master/drivers/usb/core/quirks.c)).
  Release number: UNVERIFIED (posted against 7.3-rc5).
- Same mechanism on another GameSir pad (`045e:028e` → `3537:1094`): Alan Stern's bus-analyzer
  trace shows Windows 11 asks 255 bytes first; wLength 10/16/48 all worked, 9 fails, "probably
  any length larger than 9 will work" ([linux-usb](https://ratatoskr.run/linux-usb/2026/05/17063238/t);
  generic quirk series [v5 1/2](https://lkml.iu.edu/2607.3/08878.html)). — High
- **But the 255-byte read alone does not keep a 6.64 pad on `10a0`.** Patch author (unknown fw):
  `10a0` → `1010`. Issue #41 (fw 6.64, kernel 7.2.11): `10a0` stayed, no error, `xpad` bound
  if0 and `usbhid` if1, pad input-only. — High that results differ; cause UNVERIFIED (firmware,
  or whether a driver starts reading if0 inside the decision window).
- **MS OS string descriptor `0xEE`:** not demonstrated for any GameSir pad — UNVERIFIED. It is
  demonstrated for Beitong/BETOP KP-series Xbox-identity pads, which "stay in that identity only
  if the host completes a handshake that Windows performs during enumeration" and otherwise
  cycle `20bc:5158 → 057e:2069 → 057e:2009` every ~2 s; the firmware waits for the
  `0xEE` request, with `bMS_VendorCode = 0xEE` and compat ID `XUSB10`
  ([xpad-beitong](https://github.com/isncg/xpad-beitong),
  [xpad patch "query MS OS descriptor"](https://ratatoskr.run/linux-input/2026/07/17317990/t),
  [v2](https://ratatoskr.run/linux-input/2026/08/17352225/t) — stale, not in master). The
  G7 SE quirk author did not test `0xEE` (usbcore never sends it). Alan Stern's analyzer showed
  Windows also requests `0xEE` during the same enumeration, so on Windows both signals are
  present. — High for Beitong, UNVERIFIED for GameSir.
- **GIP power-on/auth timing out:** no source describes the pad falling from GIP to XInput on
  a timeout. The reverse exists: a 6.30 pad on `1010` disconnects/reconnects every ~24 s
  (1.8 s gap) "unless Steam is running" ([CachyOS](https://discuss.cachyos.org/t/gamesir-controller-keeps-disconnecting-and-reconnecting/8870),
  [Lemmy](https://lemmy.world/post/23336820)). The thread offers no cause; a reset when nobody
  reads the IN pipe (cf. Beitong `FLAG_KEEPALIVE`) is my inference. — Medium (symptom), Low (cause)
- **Software (Nexus):** the official 1000 Hz flow — fw ≥ 6.40, set 1000 Hz in Nexus Profiles,
  "Fully close GameSir Nexus", LED blinks off/on once = "mode swap from GIP (XBOX Gaming Device)
  to Xinput (XBOX 360)"; next launch prompts "press any key to switch to APP mode"
  ([tutorial](https://gamesir.com/pages/tutorial-how-to-enable-the-1000-hz-polling-rate-setting)).
  The bytes Nexus sends are not published; gamesir-linux-tools only captured the register
  writes (rate codes `00/01/02` = 250/500/1000 Hz at offset `0x0036`, banks 1–4). — High that it
  exists, bytes UNVERIFIED.
- **Physical switch:** none on the G7 SE (manual lists no switch). — High

## 3. Button combos GameSir documents (all from gamesir.com)

| Combo | Effect | Models | Source |
|---|---|---|---|
| Xbox + Share, hold 3 s while connected | "force switching between XInput and GIP modes"; pad disconnects; **two blinks = failed** (try rear motherboard port, other cable, powered hub) | G7 SE/HE, G7 Pro, Kaleid, T7 | [FAQ](https://gamesir.com/support/faq), [manual](https://gamesir.com/support/manuals/gamesir-g7-se) — High |
| Xbox + M, hold 3 s, then unplug/replug | "restore the original PID" when the pad's PID is not recognised | G7 SE/HE, Kaleid, T7 | FAQ — High |
| View + Menu + Xbox held while inserting USB-C | calibration mode (slow white blink) | G7 SE | manual — High |
| Xbox + Menu held while inserting | DFU mode (audio tone) | Xbox-licensed pads | manual FAQ — Medium |
| View + Menu + M, then Xbox 3 s | factory reset of custom functions | G7 SE | manual — High |
| M + Y / B / A / X | load default / profile 1-3 | G7 SE | manual — High |
| **View + Share held while plugging in** | "makes the PS3 treat it as a native pad" (works, but outside the XInput plugin) | G7 SE on PS3HEN | user report, [XPAD-Revolution #5](https://github.com/GabaRSk/XPAD-Revolution/issues/5) — **UNVERIFIED** |
| Xbox + Mode ~4 s (two blinks) / Share + Menu ~4 s | reset PID / toggle HID (Android) mode | G7 Pro only | FAQ — High |
| View + Menu | cycle XInput / Switch / Android | Nova Lite 2, Super Nova, Cyclone 2, Tarantula Pro (not G7 SE) | FAQ — High |
| M + Xbox | cycle `1082` / `1086` / `1012` | Kaleid (not G7 SE) | gamesir-linux-tools README — Medium |

Note the "Xbox+M restores the original PID" entry implies the XInput/GIP choice is **persisted
in the pad** once switched. The user's pad showing `10a0` on Windows and `1010` on PS3 without
any combo shows per-plug host detection is also in play. Which wins is UNVERIFIED.

## 4. Q2 — Forcing XInput (`10a0`) on a non-Windows host

- **Linux, documented:** `usbcore.quirks=3537:10a0:r` (runtime via
  `/sys/module/usbcore/parameters/quirks`, then replug) or a kernel with the merged entry. On
  6.64 this kept the pad on `10a0` (#41); on the patch author's pad it produced `1010`. There is
  **no** udev rule or `usb_modeswitch` recipe for GameSir; the only udev rules found are
  access rules (`70-gamesir.rules`, `TAG+="uaccess"`) and old `new_id` binds for kernels < 6.14
  ([Linux Mint thread](https://forums.linuxmint.com/viewtopic.php?t=456679); MiSTer thread
  403 to fetch). — High
- **xone** ([medusalix/xone](https://github.com/medusalix/xone)): wired table has
  `{ XONE_WIRED_VENDOR(0x3537) }, /* GameSir */` (commit
  [2467407](https://github.com/medusalix/xone/commit/2467407), Jan 2023), matching
  `FF/47/D0` only, i.e. GIP mode; no mode-forcing. xpadneo (Bluetooth) lists `3537:1082` as
  unsupported. — High
- **No host-side way to request XInput was found other than fingerprint mimicry**
  (255-byte config read ± `0xEE`), and that only acts during initial enumeration. — High

## 5. Q3 — GIP-mode init and quirks for the G7 SE

- `xpad.c` sends the G7 SE only the three wildcard packets, in order:
  `05 20 00 01 00` (POWER on), `0a 20 00 03 00 01 14` (LED on, brightness 0x14),
  `06 20 00 02 01 00` (AUTHENTICATE "done"). No `0x3537` entry in `xboxone_init_packets[]`;
  the vendor-specific ones are Hori/PDP ack-id (`0e6f:0165`, `0f0d:0067`), MS Elite 2
  (`045e:02ea/0b00`), PowerA rumble (`24c6:541a/542a/543a`). Patch author: with these,
  "xpad binds as GameSir G7 SE and rumble works". — High
- `xone` has no 3537-specific code (checked `transport/wired.c`, `driver/gamepad.c`,
  `bus/bus.c`). Generic probe: `usb_reset_device()`, then `SET_INTERFACE(1, alt 0)` on the audio
  interface ("mandatory for certain third party devices"), then a stop-rumble packet "required
  for some exotic gamepads to start input", then real GIP auth (`auth/auth.c`). — High
- gamesir-linux-tools (Deadband) does a **real** version-1 GIP auth (fresh nonces, RSA PKCS#1,
  SHA256 transcript, HMAC) before using the config channel on `1010`/`1069`, but that is for
  configuration, not input; input works with xpad's fake auth-done. — High
- Pre-init traffic on `1010`: the pad emits GIP packets with command bytes `0x06`, `0x20`
  (ANNOUNCE), `0x24` before any host packet ([XPAD-Revolution #5](https://github.com/GabaRSk/XPAD-Revolution/issues/5)). — Medium
- Idle reset: see §2 (24 s disconnect cycle on 6.30 when nothing reads the IN pipe). Keep the
  interrupt-IN pipe armed continuously. — Medium

## 6. Q4 — Does firmware matter? Yes, a lot.

- 6.30: presents `1010` straight away on Linux (g7se.md, CachyOS dmesg `bcdDevice 6.30`). — High
- 6.64: presents `10a0` first on every plug, then drops to `1082` (Linux) / stays `10a0` (255-byte
  quirk) / `1069`-`108f` (enumerated by PC firmware first). — High
- GameSir: XInput/1000 Hz needs **≥ 6.40**; **6.33, 6.38, 6.5.6** "cause connection-related
  issues" ([FAQ](https://gamesir.com/support/faq)). Older third-party doc: ≥ 6.30 + Nexus ≥ 1.2.9
  ([xiaoji](https://doc.xiaoji.com/en/gamesir/detail/1400.html)). — High
- Updates only via GameSir Nexus (Microsoft Store, Windows). — High
- Read `bcdDevice` from the device descriptor on the PS3 before trying anything else.

## 7. MS OS string descriptor — exact bytes

Setup packet Windows sends, as given and consistent with Linux's
`usb_get_descriptor(udev, USB_DT_STRING, 0xee, buf, 18)`:

```
bmRequestType 0x80  bRequest 0x06 (GET_DESCRIPTOR)  wValue 0x03EE  wIndex 0x0000  wLength 0x0012
on the wire: 80 06 EE 03 00 00 12 00
```

A device that supports it answers 18 bytes
([libwdi WCID](https://github.com/pbatard/libwdi/wiki/WCID-Devices),
[Microsoft](https://learn.microsoft.com/en-us/windows-hardware/drivers/usbcon/microsoft-defined-usb-descriptors)):

```
12 03  4D 00 53 00 46 00 54 00 31 00 30 00 30 00  VV 00
^bLength=0x12  ^bDescriptorType=0x03 (STRING)  "MSFT100" UTF-16LE  bMS_VendorCode=VV  bPad=0x00
```

Windows then issues `bmRequestType 0xC0, bRequest = VV, wValue 0x0000, wIndex 0x0004,
wLength 0x0028` (Extended Compat ID; 40-byte header, compat IDs `XUSB10` for XInput, `XUSB20`
listed by Microsoft as "XNACC (Krypton)", `XGIP10` for GIP per
[lore](https://lore.kernel.org/all/dd40fcf9-582f-d5fd-4eec-ef06a8ecdf3b@gmail.com/t/)).
A device without the string must STALL. Windows asks `0xEE` "when a new device is attached to a
computer for the first time", caches the answer in
`HKLM\SYSTEM\CurrentControlSet\Control\UsbFlags\vvvvpppprrrr\osvc`, and "makes no further
requests" if the first answer was invalid. Beitong firmware answers only the `0xC0/0xEE/0/4/40`
vendor request (the string request times out) — so try both. — High (format), UNVERIFIED
(whether a G7 SE answers either).

## 8. Other brands, briefly

Beitong/BETOP KP20D/KP50B/C: documented `0xEE`-gated cycling (above); Antheas: the firmware
"abuses some HID descriptor logic to cycle the mode depending on the OS" ([lkml](https://lkml.iu.edu/hypermail/linux/kernel/2602.0/10344.html)).
ShanWan `2563:0575`, Razer BlackShark V3, HyperX Cloud III: same 255-byte config quirk in
mainline. 8BitDo wired pads pick XInput/D-input by a held button at power-on (X / B), not host
detection (model-specific, UNVERIFIED for any given model). PowerA/PDP: no source found. Arch
wiki Gamepad page: blocked by bot protection, not read.

## 9. Recommendation

The pad's identity is chosen *during* enumeration, before any driver runs, from how the host
asks for the configuration descriptor (and, on Windows, with the `0xEE` request in the same
window); on the PS3 that first exchange belongs to lv2/cellUsbd, not to the plugin, so by the
time `gippad` is probed on `3537:1010` the decision has been taken, and no source shows a pad
leaving `1010` on a later request. Try, in this order, and log `bcdDevice` first: (1) the
cheap experiment already in the plan — right after attach send `GET_DESCRIPTOR(CONFIG, 255)`,
then `80 06 EE 03 00 00 12 00`, and if it returns `MSFT100` the `C0 VV 00 00 04 00 28 00`
compat-ID read, and watch for a detach/re-attach as `10a0` (expect it to fail; it costs one
afternoon and settles the question); (2) on Windows, put the pad in XInput mode the official way
(fw ≥ 6.40, Nexus 1000 Hz, close Nexus, LED blinks once) and *then* plug it into the PS3 — if
the mode is sticky it will arrive as `10a0` and the existing XInput plugin drives it with no
code; (3) the user-reported View+Share-while-plugging trick. If none yields `10a0`, stop chasing
it: the kernel's three generic GIP packets are proven to give input and rumble on `1010`, so
speaking GIP in the plugin (which `src/gip.c` already starts) is the path with evidence behind
it. Likelihood of forcing `10a0` from the plugin: **low**; of (2) working: **medium**.
