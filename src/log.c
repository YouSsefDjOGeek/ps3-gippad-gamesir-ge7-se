/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * log.c - append-only text log at /dev_hdd0/plugins/gippad.log.
 *
 * One line per call, "[sec.mmm] text", seconds since the module started: the
 * format of ps3xpad's xpad.log, so the two logs read alike.  Every line opens,
 * appends and closes the file: a frozen console or a power-off loses nothing
 * already written, and there is no stream to flush (a VSH plugin has no FILE*:
 * PRX.md, "No newlib"; files go through the sysLv2Fs* syscalls).
 *
 * Callers keep this off the hot path.  The read loop logs its first packet and
 * its errors (capped), never every report: a line is a file open on the HDD.
 */
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <sys/file.h>
#include <sys/mutex.h>
#include <sys/systime.h>
#include "gippad.h"

static sys_mutex_t log_mutex;
static s32 log_mutex_ok;
static u64 log_t0_us;

static u64 now_us(void)
{
	u64 sec = 0, nsec = 0;

	sysGetCurrentTime(&sec, &nsec);
	return sec * 1000000ULL + nsec / 1000ULL;
}

void log_init(void)
{
	sys_mutex_attr_t attr;

	sysMutexAttrInitialize(attr);
	log_t0_us = now_us();
	/* Lines come from the worker thread and from cellUsbd's callback threads
	   at the same time; without the lock two lines could interleave. */
	log_mutex_ok = (sysMutexCreate(&log_mutex, &attr) == 0);
}

void log_shutdown(void)
{
	if (log_mutex_ok) {
		sysMutexDestroy(log_mutex);
		log_mutex_ok = 0;
	}
}

static void write_line(const char *buf, u32 len)
{
	s32 fd;
	u64 written = 0;

	/* 0666 is sysLv2FsOpen's mode argument as PSL1GHT's own open() passes it
	   (ppu/librt/open.c).  A failure (no /dev_hdd0/plugins, disk full) just
	   means no log: the plugin must keep working without one. */
	if (sysLv2FsOpen(GIPPAD_LOG_PATH, SYS_O_WRONLY | SYS_O_CREAT | SYS_O_APPEND, &fd, 0666, NULL, 0) != 0)
		return;
	sysLv2FsWrite(fd, buf, len, &written);
	sysLv2FsClose(fd);
}

void log_printf(const char *fmt, ...)
{
	char buf[320];
	va_list ap;
	u64 dt = now_us() - log_t0_us;
	u32 sec = (u32)(dt / 1000000ULL);
	u32 ms = (u32)((dt / 1000ULL) % 1000ULL);
	int n, m;

	/* snprintf/vsnprintf are the XMB's (libvsh stdc); few arguments, no
	   64-bit ones, which keeps clear of the 12-argument/32-bit limits PRX.md
	   describes for the XMB's variadic functions. */
	n = snprintf(buf, sizeof(buf), "[%u.%03u] ", sec, ms);
	if (n < 0 || n > (int)sizeof(buf) - 2)
		n = 0;
	va_start(ap, fmt);
	m = vsnprintf(buf + n, sizeof(buf) - 2 - n, fmt, ap);
	va_end(ap);
	if (m > 0)
		n += m;
	if (n > (int)sizeof(buf) - 2)       /* vsnprintf reports the length it wanted */
		n = (int)sizeof(buf) - 2;
	buf[n++] = '\n';

	if (log_mutex_ok && sysMutexLock(log_mutex, 0) != 0)
		return;
	write_line(buf, (u32)n);
	if (log_mutex_ok)
		sysMutexUnlock(log_mutex);
}

/* "tag (N bytes): 01 02 03 ..." for at most one USB packet. */
void log_hex(const char *tag, const u8 *data, u32 len)
{
	static const char hexd[] = "0123456789abcdef";
	char hex[GIPPAD_PACKET_MAX * 3 + 1];
	u32 i, n = 0;

	if (len > GIPPAD_PACKET_MAX)
		len = GIPPAD_PACKET_MAX;
	for (i = 0; i < len; i++) {
		if (i)
			hex[n++] = ' ';
		hex[n++] = hexd[data[i] >> 4];
		hex[n++] = hexd[data[i] & 0x0f];
	}
	hex[n] = '\0';
	log_printf("%s (%u bytes): %s", tag, len, hex);
}
