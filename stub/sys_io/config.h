/* SPDX-License-Identifier: GPL-2.0-only */
/* Import record for the pad library's export library "sys_io": the same
   LIBRARY_NAME and header words as PSL1GHT's ppu/sprx/libio/config.h.
   LIBRARY_SYMBOL must be unique in the link (PSL1GHT's libio uses `sys_io'). */
#define LIBRARY_NAME		"sys_io"
#define LIBRARY_SYMBOL		__gippad_sys_io_fnids

#define LIBRARY_HEADER_1	0x2c000001
#define LIBRARY_HEADER_2	0x0009
