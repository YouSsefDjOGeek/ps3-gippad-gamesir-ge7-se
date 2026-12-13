/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * vpad.c - the PS3 side: a virtual ("LDD") controller that the XMB and games
 * read like any pad.  Register it, convert a decoded GIP state into CellPadData
 * and insert it.
 *
 * Follows reference/ps3xpad-alpha/src/main.c (register_ldd_controller,
 * xpad_read_report) and reference/webman/vpad.h (register_ldd_controller,
 * the CELL_PAD_CTRL_LDD_PS bit).  Button offsets and bits are PSL1GHT's
 * <io/pad.h> names, which match Sony's CELL_PAD_BTN_OFFSET_* / CELL_PAD_CTRL_*.
 *
 * Button map (spec): A->Cross, B->Circle, X->Square, Y->Triangle, LB->L1,
 * RB->R1, LT->L2 (analog), RT->R2 (analog), LS->L3, RS->R3, View->Select,
 * Menu->Start, Guide->PS, d-pad->d-pad, sticks->sticks with Y inverted.
 */
#include <string.h>
#include <ppu-lv2.h>
#include <sys/systime.h>
#include "gippad.h"

/* lv2 syscalls both references use instead of the plain library call: 574
   registers the pad with a capability word (PS3 conformity, pressure, high
   precision sticks, actuator), 573 turns on "insert data into game" so games,
   not only the XMB, see the pad.  Numbers from reference/webman/vpad.h. */
#define SC_PAD_SET_DATA_INSERT_MODE 573
#define SC_PAD_REGISTER_CONTROLLER  574
#define PAD_DEV_TYPE_LDD            5       /* padInfo2.device_type 5 = LDD (io/pad.h) */
#define PAD_LDD_INSERT_DATA_INTO_GAME_MODE_ON 1   /* "= (1)" in ps3xpad's comment */
#define PAD_REG_DATA_LEN            0x114   /* buffer the syscall fills; size from webMAN and ps3xpad */

static inline s32 sys_pad_dbg_ldd_register_controller(void *data, s32 *handle, u8 type, u32 capability)
{
	lv2syscall4(SC_PAD_REGISTER_CONTROLLER, (u64)(uintptr_t)data, (u64)(uintptr_t)handle, type, capability);
	return_to_user_prog(s32);
}

/* UNCERTAIN: ps3xpad passes the address of `mode' here (and 4 = its size as
   the last argument, which fits a pointer+size pair); webMAN's copy of the
   same helper passes *mode, the value.  The pointer form is used, as in the
   plugin proven on this console.  Either way the call only matters in games;
   the XMB reads an LDD pad without it. */
static inline s32 sys_pad_dbg_ldd_set_data_insert_mode(s32 handle, u16 addr, u32 *mode, u8 addr2)
{
	lv2syscall4(SC_PAD_SET_DATA_INSERT_MODE, (u64)(u32)handle, addr, (u64)(uintptr_t)mode, addr2);
	return_to_user_prog(s32);
}

static s32 vpad_handle = -1;
static s32 vpad_port = -1;
static u32 insert_errors;
static u8 reg_data[PAD_REG_DATA_LEN];

s32 vpad_connect(void)
{
	u32 capability = 0xFFFF;   /* every capability bit (ps3xpad, webMAN: "<< 1" below is theirs too) */
	u32 mode = PAD_LDD_INSERT_DATA_INTO_GAME_MODE_ON;
	s32 r, h = -1;

	if (vpad_handle >= 0)
		return 0;

	memset(reg_data, 0, sizeof(reg_data));
	r = sys_pad_dbg_ldd_register_controller(reg_data, &h, PAD_DEV_TYPE_LDD, capability << 1);
	/* The handle is written behind the call: ps3xpad waits 10 ms ("allow some
	   time for ps3 to register ldd controller"), webMAN 500 ms. */
	sysUsleep(50 * 1000);
	log_printf("vpad: sys_pad_dbg_ldd_register_controller -> 0x%08x, handle %d", (u32)r, h);
	if (h < 0) {
		/* Plain library registration, without the capability word. */
		h = cellPadLddRegisterController();
		log_printf("vpad: cellPadLddRegisterController -> %d (0x%08x)", h, (u32)h);
		if (h < 0)
			return h;
	}
	vpad_handle = h;
	insert_errors = 0;

	r = sys_pad_dbg_ldd_set_data_insert_mode(vpad_handle, 0x100, &mode, 4);
	log_printf("vpad: sys_pad_dbg_ldd_set_data_insert_mode -> 0x%08x", (u32)r);

	vpad_port = cellPadLddGetPortNo(vpad_handle);
	log_printf("vpad: registered: handle %d, port %d", vpad_handle, vpad_port);
	if (vpad_port >= 0) {
		r = cellPadSetPortSetting((u32)vpad_port, PAD_SETTINGS_PRESS_ON | PAD_SETTINGS_SENSOR_ON);
		log_printf("vpad: cellPadSetPortSetting(press|sensor) -> 0x%08x", (u32)r);
	}
	return 0;
}

void vpad_disconnect(void)
{
	s32 r;

	if (vpad_handle < 0)
		return;
	r = cellPadLddUnregisterController(vpad_handle);
	log_printf("vpad: unregister handle %d -> 0x%08x", vpad_handle, (u32)r);
	vpad_handle = -1;
	vpad_port = -1;
}

/* GIP stick axis: s16, right and up positive.  PS3: u8, 0x80 centre, right
   is 0xff and DOWN is 0xff (spec: "GIP up is positive, PS3 up is 0x00"). */
static u8 axis_x(s16 v)
{
	return (u8)((v >> 8) + 0x80);          /* -32768..32767 -> 0..255, 0 -> 0x80 */
}

static u8 axis_y(s16 v)
{
	s32 t = 0x80 - (v >> 8);               /* +32767 (up) -> 1, -32768 (down) -> 256 */

	return (u8)(t > 0xff ? 0xff : t);
}

/* GIP trigger 0..1023 -> PS3 pressure 0..255; past 25 % it is also the button. */
#define TRIGGER_DIGITAL_THRESHOLD 256

static u8 trigger(u16 v)
{
	return (u8)(v >> 2);
}

void vpad_update(const pad_state *s)
{
	padData d;
	u16 d1 = 0, d2 = 0;
	u32 b = s->buttons;
	s32 r;

	if (vpad_handle < 0)
		return;

	memset(&d, 0, sizeof(d));
	d.len = PAD_DATA_LEN;

	/* button[0]: the PS button, an LDD-only bit (webMAN "psbtn", ps3xpad btnXbox) */
	if (b & PAD_BTN_GUIDE) d.button[0] |= PAD_CTRL_LDD_PS;

	/* DIGITAL1: d-pad, Start, Select, L3, R3 */
	if (b & PAD_BTN_LEFT)  d1 |= PAD_CTRL_LEFT;
	if (b & PAD_BTN_DOWN)  d1 |= PAD_CTRL_DOWN;
	if (b & PAD_BTN_RIGHT) d1 |= PAD_CTRL_RIGHT;
	if (b & PAD_BTN_UP)    d1 |= PAD_CTRL_UP;
	if (b & PAD_BTN_MENU)  d1 |= PAD_CTRL_START;
	if (b & PAD_BTN_VIEW)  d1 |= PAD_CTRL_SELECT;
	if (b & PAD_BTN_LS)    d1 |= PAD_CTRL_L3;
	if (b & PAD_BTN_RS)    d1 |= PAD_CTRL_R3;

	/* DIGITAL2: face buttons, shoulders, triggers as buttons */
	if (b & PAD_BTN_X)     d2 |= PAD_CTRL_SQUARE;
	if (b & PAD_BTN_A)     d2 |= PAD_CTRL_CROSS;
	if (b & PAD_BTN_B)     d2 |= PAD_CTRL_CIRCLE;
	if (b & PAD_BTN_Y)     d2 |= PAD_CTRL_TRIANGLE;
	if (b & PAD_BTN_LB)    d2 |= PAD_CTRL_L1;
	if (b & PAD_BTN_RB)    d2 |= PAD_CTRL_R1;
	if (s->lt > TRIGGER_DIGITAL_THRESHOLD) d2 |= PAD_CTRL_L2;
	if (s->rt > TRIGGER_DIGITAL_THRESHOLD) d2 |= PAD_CTRL_R2;

	d.button[PAD_BUTTON_OFFSET_DIGITAL1] = d1;
	d.button[PAD_BUTTON_OFFSET_DIGITAL2] = d2;

	/* sticks */
	d.button[PAD_BUTTON_OFFSET_ANALOG_RIGHT_X] = axis_x(s->rx);
	d.button[PAD_BUTTON_OFFSET_ANALOG_RIGHT_Y] = axis_y(s->ry);
	d.button[PAD_BUTTON_OFFSET_ANALOG_LEFT_X]  = axis_x(s->lx);
	d.button[PAD_BUTTON_OFFSET_ANALOG_LEFT_Y]  = axis_y(s->ly);

	/* pressures: a pressed digital button reads 0xff (ps3xpad); the triggers
	   carry their own analog value */
	d.button[PAD_BUTTON_OFFSET_PRESS_RIGHT]    = (b & PAD_BTN_RIGHT) ? 0xff : 0;
	d.button[PAD_BUTTON_OFFSET_PRESS_LEFT]     = (b & PAD_BTN_LEFT)  ? 0xff : 0;
	d.button[PAD_BUTTON_OFFSET_PRESS_UP]       = (b & PAD_BTN_UP)    ? 0xff : 0;
	d.button[PAD_BUTTON_OFFSET_PRESS_DOWN]     = (b & PAD_BTN_DOWN)  ? 0xff : 0;
	d.button[PAD_BUTTON_OFFSET_PRESS_TRIANGLE] = (b & PAD_BTN_Y)     ? 0xff : 0;
	d.button[PAD_BUTTON_OFFSET_PRESS_CIRCLE]   = (b & PAD_BTN_B)     ? 0xff : 0;
	d.button[PAD_BUTTON_OFFSET_PRESS_CROSS]    = (b & PAD_BTN_A)     ? 0xff : 0;
	d.button[PAD_BUTTON_OFFSET_PRESS_SQUARE]   = (b & PAD_BTN_X)     ? 0xff : 0;
	d.button[PAD_BUTTON_OFFSET_PRESS_L1]       = (b & PAD_BTN_LB)    ? 0xff : 0;
	d.button[PAD_BUTTON_OFFSET_PRESS_R1]       = (b & PAD_BTN_RB)    ? 0xff : 0;
	d.button[PAD_BUTTON_OFFSET_PRESS_L2]       = trigger(s->lt);
	d.button[PAD_BUTTON_OFFSET_PRESS_R2]       = trigger(s->rt);

	/* sixaxis at rest (ps3xpad, webMAN) */
	d.button[PAD_BUTTON_OFFSET_SENSOR_X] = 0x0200;
	d.button[PAD_BUTTON_OFFSET_SENSOR_Y] = 0x0200;
	d.button[PAD_BUTTON_OFFSET_SENSOR_Z] = 0x0200;
	d.button[PAD_BUTTON_OFFSET_SENSOR_G] = 0x0200;

	r = cellPadLddDataInsert(vpad_handle, &d);
	if (r != 0 && insert_errors < 5) {
		insert_errors++;
		log_printf("vpad: cellPadLddDataInsert -> 0x%08x", (u32)r);
	}
}
