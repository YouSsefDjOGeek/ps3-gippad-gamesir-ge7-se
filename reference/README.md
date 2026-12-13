# Reference material (read-only, not built)

- `ps3xpad-alpha/` — source of mrkoelie's PS3xPAD alpha (the code base of the plugin
  installed on the PS3). Authoritative for: cellUsbd LDD registration, the
  `cellPadLdd*` / `sys_pad_dbg_ldd_*` virtual-pad dance, port assignment, the
  0x80110006 / 0x801100FF error handling, and the xpad_devices.txt parser.
  From https://github.com/aldostools/PS3xPAD (ps3xpad_alpha001_by_mrkoelie.zip).
- `ps3xpad-0.8-README.txt` — OsirisX's 0.8 README (feature list, install methods).
- `webman/vpad.h` — webMAN MOD's virtual pad: how it registers an LDD controller
  and inserts CellPadData (PS button bit `CELL_PAD_CTRL_LDD_PS`).
- `linux/xpad.c` — Linux kernel driver. Authoritative for the Xbox One (GIP) wire
  protocol: `xboxone_init_packets`, `xpadone_process_packet`, button/axis layout.
  The GameSir G7 SE is listed as `{ 0x3537, 0x1010, "GameSir G7 SE", 0, XTYPE_XBOXONE }`.
