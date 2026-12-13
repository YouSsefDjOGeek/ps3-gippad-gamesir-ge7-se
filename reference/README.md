# Reference material

The plugin was written against these sources. They are linked, not copied: each has its own
licence and author, and the two notes in this folder cite them by file and line.

- **Linux kernel `drivers/input/joystick/xpad.c`** (GPL-2.0) — the Xbox One (GIP) wire
  protocol: `xboxone_init_packets`, `xpadone_process_packet`, button and axis layout.
  The GameSir G7 SE is listed as `{ 0x3537, 0x1010, "GameSir G7 SE", 0, XTYPE_XBOXONE }`.
  https://github.com/torvalds/linux/blob/master/drivers/input/joystick/xpad.c
- **PS3xPAD** by OsirisX, alpha source by mrkoelie — the plugin that already drove pads on
  this console; how a VSH plugin registers a USB LDD and a virtual pad, and its error codes.
  https://github.com/aldostools/PS3xPAD
- **webMAN MOD `include/vpad.h`** (GPL-3.0) — the virtual pad syscalls and `CellPadData` layout.
  https://github.com/aldostools/webMAN-MOD
- **RPCS3** (GPL-2.0) — open-source reimplementation of the Sony libraries: error codes, the
  lv2 syscall table, `CellPadData`, the NID algorithm. https://github.com/RPCS3/rpcs3
- **PSL1GHT** / **ps3toolchain** — the open toolchain this builds with; `PRX.md` and
  `templates/vsh-plugin` are the starting point. https://github.com/ps3dev

Notes written for this project:

- `api-notes.md` — the exact C shapes of the Sony USB and pad calls, reconstructed from the
  sources above (no Sony SDK headers were used).
- `g7se-modes.md` — what decides the G7 SE's USB identity (Xbox One vs Xbox 360 mode) and
  why it cannot be switched from a plugin.
