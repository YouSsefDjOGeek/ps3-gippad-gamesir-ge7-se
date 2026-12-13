/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * gip.c - the Xbox One wire protocol ("GIP"), as the Linux xpad driver speaks
 * it (reference/linux/xpad.c).  Bytes and offsets are copied from there, not
 * reconstructed.
 *
 * Every packet starts with a 4-byte header: command, options, sequence number,
 * payload length.  We send three init packets (power on, LED on, auth done) and
 * the ack a Guide-button report asks for; we read input (0x20), the Guide
 * button (0x07) and the announce (0x02) the pad sends ~11 s after attach on
 * this console.
 */
#include <string.h>
#include "gippad.h"

/* xpad.c: GIP command bytes and option flags */
#define GIP_CMD_ACK          0x01
#define GIP_CMD_ANNOUNCE     0x02
#define GIP_CMD_POWER        0x05
#define GIP_CMD_AUTHENTICATE 0x06
#define GIP_CMD_VIRTUAL_KEY  0x07   /* the Guide (Xbox) button */
#define GIP_CMD_LED          0x0a
#define GIP_CMD_INPUT        0x20
#define GIP_SEQ0             0x00   /* placeholder; byte [2] is set when sent */
#define GIP_OPT_ACK          0x10
#define GIP_OPT_INTERNAL     0x20
#define GIP_PWR_ON           0x00
#define GIP_LED_ON           0x01

/* xpad.c xboxone_power_on: the one packet every Xbox One pad gets */
static const u8 xboxone_power_on[] = {
	GIP_CMD_POWER, GIP_OPT_INTERNAL, GIP_SEQ0, 1, GIP_PWR_ON
};
/* xpad.c xboxone_led_on: "sent by default on Windows, and is required for
   some pads to start sending input reports" */
static const u8 xboxone_led_on[] = {
	GIP_CMD_LED, GIP_OPT_INTERNAL, GIP_SEQ0, 3, 0x00, GIP_LED_ON, 0x14
};
/* xpad.c xboxone_auth_done: "required for most (all?) of the PDP pads to
   start sending input reports" */
static const u8 xboxone_auth_done[] = {
	GIP_CMD_AUTHENTICATE, GIP_OPT_INTERNAL, GIP_SEQ0, 2, 0x01, 0x00
};
/* xpad.c xpadone_ack_mode_report: without this ack a pad "continues sending
   them forever and won't report further mode button events"; byte [2] is the
   sequence number of the report being acknowledged, not ours. */
static const u8 mode_report_ack[] = {
	GIP_CMD_ACK, GIP_OPT_INTERNAL, GIP_SEQ0, 9,
	0x00, GIP_CMD_VIRTUAL_KEY, GIP_OPT_INTERNAL, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00
};

#define INPUT_PKT_MIN 18     /* header + the 14 bytes xpad.c reads (offsets 4..17) */
#define UNKNOWN_LOG_CAP 8

static u8 seq;               /* xpad.c odata_serial: incremented per packet sent */
static pad_state state;
static s32 first_input_logged;
static u32 announces, unknown_logged, short_logged;

static u16 le16(const u8 *p)
{
	return (u16)(p[0] | (p[1] << 8));
}

static void send_with_seq(const u8 *tmpl, u32 len)
{
	u8 pkt[16];

	memcpy(pkt, tmpl, len);
	pkt[2] = seq++;          /* xpad.c: odata[2] = odata_serial++ */
	usb_send(pkt, len);
}

void gip_reset(void)
{
	seq = 0;
	memset(&state, 0, sizeof(state));
	first_input_logged = 0;
	announces = unknown_logged = short_logged = 0;
}

/* The init sequence xpad.c sends to a pad with no quirk flags: the G7 SE is
   { 0x3537, 0x1010, "GameSir G7 SE", 0, XTYPE_XBOXONE }, so exactly these
   three, in this order. */
void gip_on_attach(void)
{
	log_printf("gip: sending init sequence (seq %u)", seq);
	send_with_seq(xboxone_power_on, sizeof(xboxone_power_on));
	send_with_seq(xboxone_led_on, sizeof(xboxone_led_on));
	send_with_seq(xboxone_auth_done, sizeof(xboxone_auth_done));
}

/* xpad.c xpadone_process_packet, GIP_CMD_INPUT branch. */
static void parse_input(const u8 *d)
{
	u32 b = state.buttons & PAD_BTN_GUIDE;   /* the Guide bit lives in its own packet */

	if (d[4] & (1 << 2)) b |= PAD_BTN_MENU;    /* BTN_START */
	if (d[4] & (1 << 3)) b |= PAD_BTN_VIEW;    /* BTN_SELECT */
	if (d[4] & (1 << 4)) b |= PAD_BTN_A;
	if (d[4] & (1 << 5)) b |= PAD_BTN_B;
	if (d[4] & (1 << 6)) b |= PAD_BTN_X;
	if (d[4] & (1 << 7)) b |= PAD_BTN_Y;
	if (d[5] & (1 << 0)) b |= PAD_BTN_UP;
	if (d[5] & (1 << 1)) b |= PAD_BTN_DOWN;
	if (d[5] & (1 << 2)) b |= PAD_BTN_LEFT;
	if (d[5] & (1 << 3)) b |= PAD_BTN_RIGHT;
	if (d[5] & (1 << 4)) b |= PAD_BTN_LB;      /* BTN_TL */
	if (d[5] & (1 << 5)) b |= PAD_BTN_RB;      /* BTN_TR */
	if (d[5] & (1 << 6)) b |= PAD_BTN_LS;      /* BTN_THUMBL */
	if (d[5] & (1 << 7)) b |= PAD_BTN_RS;      /* BTN_THUMBR */
	state.buttons = b;

	state.lt = le16(d + 6);                    /* ABS_Z,  0..1023 */
	state.rt = le16(d + 8);                    /* ABS_RZ, 0..1023 */
	state.lx = (s16)le16(d + 10);              /* ABS_X */
	state.ly = (s16)le16(d + 12);              /* ABS_Y (xpad.c inverts for Linux; vpad.c inverts for the PS3) */
	state.rx = (s16)le16(d + 14);              /* ABS_RX */
	state.ry = (s16)le16(d + 16);              /* ABS_RY */
}

void gip_handle_packet(const u8 *d, u32 len)
{
	if (len < 4) {
		if (short_logged++ < UNKNOWN_LOG_CAP)
			log_hex("gip: short packet", d, len);
		return;
	}

	switch (d[0]) {
	case GIP_CMD_INPUT:
		if (len < INPUT_PKT_MIN) {
			if (short_logged++ < UNKNOWN_LOG_CAP)
				log_hex("gip: short input packet", d, len);
			return;
		}
		if (!first_input_logged) {
			first_input_logged = 1;
			log_hex("gip: first input packet", d, len);
		}
		parse_input(d);
		vpad_update(&state);
		break;

	case GIP_CMD_VIRTUAL_KEY:
		/* Guide button.  xpad.c: ack when options say so, state is bits 0-1
		   of byte 4.  Rare, so logging it is fine. */
		if (len < 5)
			return;
		if (d[1] == (GIP_OPT_ACK | GIP_OPT_INTERNAL)) {
			u8 ack[sizeof(mode_report_ack)];

			memcpy(ack, mode_report_ack, sizeof(ack));
			ack[2] = d[2];
			usb_send(ack, sizeof(ack));
		}
		if (d[4] & 0x03)
			state.buttons |= PAD_BTN_GUIDE;
		else
			state.buttons &= ~PAD_BTN_GUIDE;
		log_printf("gip: guide %s (seq %u)", (d[4] & 0x03) ? "pressed" : "released", d[2]);
		vpad_update(&state);
		break;

	case GIP_CMD_ANNOUNCE:
		/* The pad (re)announced itself: measured ~11 s after attach on this
		   console.  Send the init sequence again; the power-on packet is
		   harmless to repeat (xpad.c sends it again on resume). */
		announces++;
		log_printf("gip: announce #%u", announces);
		log_hex("gip: announce", d, len);
		gip_on_attach();
		break;

	default:
		if (unknown_logged++ < UNKNOWN_LOG_CAP)
			log_hex("gip: unhandled packet", d, len);
		break;
	}
}
