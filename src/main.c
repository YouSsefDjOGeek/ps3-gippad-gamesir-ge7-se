/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * main.c - module entry points and the worker thread.
 *
 * module_start and module_stop run on the plugin loader's thread: 4 KiB of
 * stack, no TLS, a poisoned return address (PRX.md, "The loader's thread").
 * They therefore only start and stop the worker.  The worker lets the XMB
 * settle, registers the USB driver and then idles: everything else happens in
 * cellUsbd's callbacks (usb.c).  On a stop request the worker tears the device
 * down itself before returning, so module_stop's stack use is just the join.
 *
 * Shape: PSL1GHT templates/vsh-plugin/source/main.c.
 */
#include <sys/moduleexport.h>
#include <sys/systime.h>
#include <vsh/vsh.h>
#include <vsh/plugin.h>
#include "gippad.h"

SYS_MODULE_INFO(gippad, 0, 0, 1);
SYS_MODULE_START(gippad_start);
SYS_MODULE_STOP(gippad_stop);

static vsh_plugin_thread worker;

/* Sleep in short steps so a stop request is seen within 100 ms (template). */
static int pause_ms(vsh_plugin_thread *t, u32 ms)
{
	while (ms > 0 && !vshPluginShouldStop(t)) {
		u32 step = ms < 100 ? ms : 100;

		sysUsleep(step * 1000);
		ms -= step;
	}
	return !vshPluginShouldStop(t);
}

static void run(vsh_plugin_thread *t)
{
	s32 r = 0, attempt;

	log_init();
	log_printf("gippad loaded; waiting 10 s for the XMB to settle");

	/* ps3xpad's lesson: loaded from boot_plugins.txt, cellUsbd may still be
	   coming up (0x80110001) and the notification service may not show
	   messages yet; 10 s is the margin the webMAN-era plugins use.  Loaded
	   by hand through webMAN the wait is unnecessary but harmless. */
	if (!pause_ms(t, 10000))
		goto out;
	log_printf("gippad start");

	/* A bounded retry on "not initialized" only (ps3xpad does the same); any
	   other code is final.  Nothing here can spin. */
	for (attempt = 0;; attempt++) {
		r = usb_register();
		if (r != CELL_USBD_ERROR_NOT_INITIALIZED || attempt >= 3)
			break;
		log_printf("usb: cellUsbd not initialized yet, retrying in 3 s (%d/3)", attempt + 1);
		if (!pause_ms(t, 3000))
			goto out;
	}
	if (r != 0) {
		vshNotify("gippad: USB driver registration failed, see gippad.log");
		goto out;   /* the module stays loaded but inert; unload it with webMAN */
	}
	vshNotify("gippad loaded: plug in the GameSir G7 SE");

	while (pause_ms(t, 1000)) {
		/* nothing to do: input arrives through cellUsbd's callbacks */
	}

out:
	usb_unregister();   /* detaches the pad, closes the pipes, unregisters the LDD */
	log_printf("gippad stop");
	log_shutdown();
}

int gippad_start(size_t args, void *argp)
{
	(void)args;
	(void)argp;
	/* On the loader's thread: start the worker and return at once. */
	vshPluginThreadStart(&worker, run, 1000, 0x4000, "gippad");
	return SYS_PRX_RESIDENT;
}

int gippad_stop(size_t args, void *argp)
{
	(void)args;
	(void)argp;
	/* Asks run() to finish and joins it; the device teardown happens there. */
	vshPluginThreadStop(&worker);
	return SYS_PRX_STOP_OK;
}
