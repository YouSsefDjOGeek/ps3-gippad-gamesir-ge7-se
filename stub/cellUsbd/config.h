/* SPDX-License-Identifier: GPL-2.0-only */
/* Import record for libusbd.sprx's export library "cellUsbd": the same
   LIBRARY_NAME and header words as PSL1GHT's ppu/sprx/libusb/config.h, which
   imports the same library under PSL1GHT's function names.

   LIBRARY_SYMBOL names this record's NID table in the link and must be unique
   among all import records (PSL1GHT's libusb uses `cellUsbd', libvsh uses
   `__vsh_<lib>_fnids'); the __gippad_ prefix keeps it clear of both. */
#define LIBRARY_NAME		"cellUsbd"
#define LIBRARY_SYMBOL		__gippad_cellUsbd_fnids

#define LIBRARY_HEADER_1	0x2c000001
#define LIBRARY_HEADER_2	0x0009
