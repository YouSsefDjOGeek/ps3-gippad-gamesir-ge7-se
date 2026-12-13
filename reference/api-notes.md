# Sony PS3 API shapes used by gippad, reconstructed from open sources

Purpose: the exact C-level shape of every Sony call and struct the plugin touches, so a
mistake fails in the compiler or linker instead of on the console. The toolchain is PSL1GHT
(no Sony headers), so each shape below is rebuilt from the sources listed here and tagged:

- **CONFIRMED** — identical in at least two independent sources.
- **SINGLE** — one source only; treat as probably right.
- **UNCONFIRMED** — inferred, or the sources disagree. Listed again in §10.

Sources (trust order), paths relative to this repo unless a URL. RPCS3 = master, fetched 2026-12-13.

| Tag | Source |
|---|---|
| XPAD | `reference/ps3xpad-alpha/src/main.c` — plugin built against the real Sony SDK (`-lusbd_stub -lio_stub -lfs_stub`, its `Makefile:31`), running on this console |
| WM | `reference/webman/vpad.h` — webMAN MOD virtual pad |
| P-usb | `toolchain/PSL1GHT/ppu/include/usb/usb.h` — PSL1GHT's port of Sony's `cell/usbd.h` under `usb*` names |
| P-wrap | `toolchain/PSL1GHT/ppu/sprx/libusb/usb_wrapper.c`, `exports.h`, `config.h` — the 32-bit-descriptor "Ex" shapes and NIDs from a firmware dump |
| P-io | `toolchain/PSL1GHT/ppu/include/io/pad.h`, `ppu/sprx/libio/exports.h`, `config.h` |
| P-sys | `toolchain/PSL1GHT/ppu/include/{ppu-asm.h,ppu-types.h,ppu-lv2.h,sys/*.h,vsh/*.h}`, `toolchain/PSL1GHT/PRX.md` |
| R-usbd | https://raw.githubusercontent.com/RPCS3/rpcs3/master/rpcs3/Emu/Cell/Modules/cellUsbd.{h,cpp} and `rpcs3/Emu/Cell/lv2/sys_usbd.{h,cpp}` |
| R-pad | `.../rpcs3/Emu/Cell/Modules/cellPad.{h,cpp}`, `.../rpcs3/Emu/Io/pad_types.h`, `.../rpcs3/Emu/Io/usb_device.h` |
| R-lv2 | `.../rpcs3/Emu/Cell/lv2/lv2.cpp` (syscall table), `.../rpcs3/Emu/Cell/PPUModule.cpp` (NID algorithm) |
| LNX | Linux `include/linux/usb/composite.h`, `drivers/usb/gadget/composite.c`, `include/uapi/linux/usb/ch9.h` (torvalds/linux master) |

What RPCS3 does *not* give: every `cellUsbd*` function in R-usbd `cellUsbd.cpp:70-158` is an
argument-less `UNIMPLEMENTED_FUNC` stub. The HLE knows the error codes (`cellUsbd.h:6-26`) and
the lv2 layer underneath (`sys_usbd.*`), not the library prototypes. Library shapes therefore
come from XPAD + P-usb/P-wrap, with the lv2 layer as a consistency check.

## 1. ABI facts for a VSH plugin (CONFIRMED)

- PPU64 big-endian; Sony's libraries were compiled with **32-bit pointers**. Any struct a Sony
  library reads must hold 32-bit pointer fields: `ATTRIBUTE_PRXPTR` = `__attribute__((mode(SI)))`
  (P-sys `ppu-types.h:124`), as in P-wrap `usb_wrapper.c:5-11`.
- A callback handed to a Sony library is the address of an **8-byte `{u32 func; u32 rtoc}`
  descriptor** (`opd32`, `ppu-types.h:91-95`), never a PSL1GHT 24-byte one. `__get_opd32(fn)` =
  `(intptr_t)fn + 16` (`ppu-asm.h:8`); prxgen fills that word when it builds the module (PRX.md
  "prxgen build"). A plain pointer makes the XMB jump to address 0 (PRX.md:209-215).
  P-wrap wraps every transfer and LDD call exactly this way (`usb_wrapper.c:26-133`).
- Sony library calls return `s32`: `0` = `CELL_OK`; failures are `0x80xxxxxx` (negative as s32).
  Functions that return a handle return it as a non-negative value (pipe id, LDD pad handle).
- lv2 syscalls through PSL1GHT: `lv2syscallN(num, ...)` puts args in r3..r10 and the number in
  r11, result in r3 (`ppu-lv2.h:81-98`, `return_to_user_prog` line 171). Sony's `system_call_N`
  is the same convention (XPAD `main.c:447-473`).

## 2. Import libraries and NIDs

NID = first 4 bytes, little-endian, of SHA-1(name ‖ 16-byte suffix
`67 59 65 99 04 25 04 90 56 64 27 49 94 89 74 1A`) — R-lv2 `PPUModule.cpp:58-75`; PSL1GHT's
`prxgen nid` uses the same rule (PRX.md "prxgen", `tools/prxgen/nid.c`). CONFIRMED by recomputing
every value below and matching it to P-wrap/P-io's firmware-dump tables.

| Export library (`LIBRARY_NAME`) | Module | Header words | Source |
|---|---|---|---|
| `"cellUsbd"` | libusbd.sprx | `0x2c000001`, `0x0009` | P-wrap `config.h` |
| `"sys_io"` (the pad library; **not** "cellPad") | sys_io | `0x2c000001`, `0x0009` | P-io `config.h`; R-pad `cellPad.cpp:1302-1322` registers cellPad* under `sys_io` |

| Function | NID | Matches |
|---|---|---|
| cellUsbdRegisterExtraLdd | 0x7FE92C54 | P-wrap `usbRegisterExtraLddEx` |
| cellUsbdUnregisterExtraLdd | 0x90460081 | P-wrap `usbUnregisterExtraLddEx` |
| cellUsbdRegisterLdd / UnregisterLdd | 0x359BEFBA / 0x64951AC7 | P-wrap `usbRegisterLddEx` / `usbUnregisterLddEx` |
| cellUsbdRegisterExtraLdd2 | 0xBD554BCB | P-wrap `usbRegisterExtraLdd2Ex` |
| cellUsbdScanStaticDescriptor | 0x2FB08E1E | P-wrap `usbScanStaticDescriptor` |
| cellUsbdOpenPipe / ClosePipe | 0x254289AC / 0x9763E962 | P-wrap |
| cellUsbdInterruptTransfer | 0x0F411262 | P-wrap `usbInterruptTransferEx` |
| cellUsbdControlTransfer | 0x97CF128E | P-wrap `usbControlTransferEx` |
| cellUsbdBulkTransfer | 0xAC77EB78 | P-wrap `usbBulkTransferEx` |
| cellUsbdSetPrivateData / GetPrivateData | 0x63BFDB97 / 0x5DE3AF36 | P-wrap |
| cellUsbdSetConfiguration | 0x434A8C2B | **in no export table** — it is a header macro (§4.8) |
| cellUsbdSetInterface | 0x11CC5A7A | **in no export table** — macro (§4.8) |
| cellPadLddRegisterController | 0x20A97BA2 | P-io `ioPadLddRegisterController` |
| cellPadLddUnregisterController | 0xE442FAA8 | P-io |
| cellPadLddGetPortNo | 0x8B8231E5 | P-io |
| cellPadLddDataInsert | 0xBAFD6409 | P-io |
| cellPadSetPortSetting | 0x578E3C98 | P-io |
| cellPadGetInfo2 | 0xA703A51D | P-io (XPAD uses it to notice port reassignment, `main.c:2434-2448`) |

`cellUsbd_11B2155A` etc. in R-usbd are the five exports with unknown names (`cellUsbd.cpp:298-302`
= P-wrap `usbUnknown*`); none is needed.

## 3. cellUsbd: structs

### 3.1 CellUsbdLddOps — CONFIRMED (XPAD `main.c:420-431`; P-usb `usb.h:492-498`; P-wrap `usb_wrapper.c:5-11`)

```c
typedef struct {                       /* 16 bytes, four 32-bit words */
    const char *name   ATTRIBUTE_PRXPTR;  /* +0  C string; lv2 keys the LDD table by it (see §4.1) */
    opd32      *probe  ATTRIBUTE_PRXPTR;  /* +4  s32 probe (s32 dev_id)  — 8-byte descriptor */
    opd32      *attach ATTRIBUTE_PRXPTR;  /* +8  s32 attach(s32 dev_id) */
    opd32      *detach ATTRIBUTE_PRXPTR;  /* +12 s32 detach(s32 dev_id) */
} CellUsbdLddOps;
```
Sony's header declares the three members as plain function pointers (P-usb `usbLddOps`); in Sony's
32-bit-pointer compiler that *is* the layout above. With PSL1GHT, store `(opd32 *)__get_opd32(fn)`
(P-wrap does so for every LDD registration). The struct must stay alive while registered — XPAD
keeps it `static` and only changes `name` before each `RegisterExtraLdd` (`main.c:2480-2481`).

Callback return values (CONFIRMED, XPAD `main.c:1707-1921` by name; P-usb `usb.h:162-167` values):
`CELL_USBD_PROBE_SUCCEEDED = 0`, `CELL_USBD_PROBE_FAILED = -1`; same pair for `ATTACH_*`, `DETACH_*`.
probe/attach/detach run on libusbd's callback thread, not the plugin's.

### 3.2 UsbDeviceRequest (setup packet) — CONFIRMED (P-usb `usb.h:303-310,483`; R-usbd `sys_usbd.h:48-55`; LNX `ch9.h:214-220`)

```c
typedef struct {            /* 8 bytes, no padding */
    u8  bmRequestType;      /* +0 */
    u8  bRequest;           /* +1 */
    u16 wValue;             /* +2  PPU byte order (RPCS3: be_t<u16>) — assign the value as a number */
    u16 wIndex;             /* +4  idem */
    u16 wLength;            /* +6  idem */
} UsbDeviceRequest;
```
The 16-bit fields are **host (big-endian) order** and lv2 serializes them (`sys_usbd.h:52-54` are
`be_t`); do not byte-swap them. Contrast §3.3.

### 3.3 Descriptors returned by cellUsbdScanStaticDescriptor — CONFIRMED (P-usb `usb.h:313-375`; R-pad `usb_device.h:35-78`)

Raw USB wire bytes, so every `u16` is **little-endian** and must be swapped on the PPU
(XPAD `SWAP16`, `main.c:153`; RPCS3 declares them `le_t<u16>`). Packed, no padding.

| UsbDeviceDescriptor (18) | off | | UsbConfigurationDescriptor (9) | off |
|---|---|---|---|---|
| u8 bLength | 0 | | u8 bLength | 0 |
| u8 bDescriptorType (=1) | 1 | | u8 bDescriptorType (=2) | 1 |
| u16 bcdUSB (LE) | 2 | | u16 wTotalLength (LE) | 2 |
| u8 bDeviceClass/SubClass/Protocol | 4,5,6 | | u8 bNumInterfaces | 4 |
| u8 bMaxPacketSize0 | 7 | | u8 bConfigurationValue | 5 |
| u16 idVendor (LE) | 8 | | u8 iConfiguration | 6 |
| u16 idProduct (LE) | 10 | | u8 bmAttributes | 7 |
| u16 bcdDevice (LE) | 12 | | u8 MaxPower | 8 |
| u8 iManufacturer/iProduct/iSerialNumber | 14,15,16 | | | |
| u8 bNumConfigurations | 17 | | | |

| UsbInterfaceDescriptor (9) | off | | UsbEndpointDescriptor (7) | off |
|---|---|---|---|---|
| u8 bLength, bDescriptorType (=4) | 0,1 | | u8 bLength, bDescriptorType (=5) | 0,1 |
| u8 bInterfaceNumber | 2 | | u8 bEndpointAddress (bit7 = IN) | 2 |
| u8 bAlternateSetting | 3 | | u8 bmAttributes (bits1:0 = 3 interrupt) | 3 |
| u8 bNumEndpoints | 4 | | u16 wMaxPacketSize (LE) | 4 |
| u8 bInterfaceClass | 5 | | u8 bInterval | 6 |
| u8 bInterfaceSubClass | 6 | | | |
| u8 bInterfaceProtocol | 7 | | | |
| u8 iInterface | 8 | | | |

Sony's `cell/usbd.h` misspells the subclass as `bInterfaceSublass` in some SDKs — XPAD reads byte
6 instead (`main.c:154-156`). Descriptor type constants (P-usb `usb.h:58-72`, R-pad
`usb_device.h:23-32`): DEVICE 1, CONFIG 2, STRING 3, INTERFACE 4, ENDPOINT 5, HID 0x21.

## 4. cellUsbd: functions

All CONFIRMED by XPAD (call sites) + P-usb/P-wrap (prototypes) unless tagged. `pipe_id`, `dev_id`
are `s32`; a negative pipe id from OpenPipe is an error (XPAD `main.c:1845-1869`).

### 4.1 `s32 cellUsbdRegisterExtraLdd(CellUsbdLddOps *ops, u16 vid, u16 pid)`
P-usb `usb.h:537`, P-wrap `:21,87-101`, XPAD `main.c:2481`. Registers `ops` for exactly one
VID/PID; probe fires for a matching device already plugged in or plugged in later. lv2 underneath:
`sys_usbd_register_extra_ldd(handle, s_product, slen_product, id_vendor, id_product_min,
id_product_max)` — syscall 559 (R-lv2 `lv2.cpp:602`, R-usbd `sys_usbd.h:88`) — so the library
passes `ops->name` as the product string and `pid` as both min and max. lv2 keys its LDD table by
that **name** (`sys_usbd.cpp:797-800` `try_emplace(product)`), which is why two registrations with
the same `name` fail (XPAD `main.c:50-51`, `0x80110006`). `name` must therefore be non-NULL and
unique per registration.
- `cellUsbdRegisterExtraLdd2(ops, vid, pid_min, pid_max)` (P-usb `:538`) exposes the range.
- `cellUsbdRegisterLdd(ops)` (P-usb `:535`) takes **no VID/PID**: lv2 `sys_usbd_register_ldd(handle,
  s_product, slen)` (syscall 535) matches by product name against a built-in table, i.e. Sony's
  own device classes (`sys_usbd.cpp:1333-1356`). Not usable for a third-party pad.
- `s32 cellUsbdUnregisterExtraLdd(CellUsbdLddOps *ops)` (P-usb `:539`, XPAD `main.c:2547`): lv2
  `sys_usbd_unregister_extra_ldd(handle, s_product, slen)` (syscall 558) — again by `ops->name`.
  Unregistering an LDD with devices attached makes lv2 detach them (`sys_usbd.cpp:818-835`).

### 4.2 `void *cellUsbdScanStaticDescriptor(s32 dev_id, void *start, u8 type)`
P-usb `usb.h:523` (`unsigned char type`), XPAD `main.c:1720-1725,1774`. Returns the first
descriptor of `type` after `start` within the device's cached descriptor set, or NULL.
`start = NULL` begins at the device descriptor; `type = 0` returns the next descriptor of any type
(XPAD walks the whole set that way, `main.c:1774-1800`, and switches on `desc[1]`). The returned
memory is libusbd's — XPAD writes into it (`main.c:1863-1865`) but nothing relies on that.

### 4.3 `s32 cellUsbdOpenPipe(s32 dev_id, UsbEndpointDescriptor *ep)` / `s32 cellUsbdClosePipe(s32 pipe_id)`
P-usb `usb.h:517-518`, XPAD `main.c:1845-1869,1135-1141`. `ep = NULL` opens the default control
pipe (lv2 `sys_usbd_open_default_pipe`, syscall 538); otherwise the endpoint named by
`ep->bEndpointAddress` (lv2 `sys_usbd_open_pipe(..., endpoint, attributes)`, syscall 537,
`sys_usbd.cpp:1370-1386`). Returns the pipe id (>= 0) or an error. ClosePipe cancels outstanding
transfers on it; XPAD then waits (bounded) for the completion callbacks before freeing state
(`main.c:1123-1158`, `unit_free`).

### 4.4 `s32 cellUsbdInterruptTransfer(s32 pipe_id, void *buf, s32 len, done_cb, void *arg)`
P-usb `usb.h:543`; the exported symbol takes `opd32 *cb` (P-wrap `:15,40-43`); XPAD
`main.c:1082,1663`. Asynchronous: returns 0 once *submitted*; `buf` must stay valid until the
callback (XPAD `main.c:318-321`). IN or OUT is decided by the pipe's endpoint direction. lv2:
`sys_usbd_transfer_data(handle, pipe, buf, len, request=NULL, type)` (syscall 543,
`sys_usbd.cpp:1515-1600`).

### 4.5 `s32 cellUsbdControlTransfer(s32 pipe_id, UsbDeviceRequest *req, void *buf, done_cb, void *arg)`
P-usb `usb.h:542`, P-wrap `:13,26-33`. Same asynchronous contract; `req` must also outlive the
call (it is read by lv2 after return). `buf` may be NULL when `wLength == 0`; for an IN request
`buf` receives `wLength` bytes (`sys_usbd.cpp:1571-1574` rejects a NULL `buf` on IN). Must be
issued on the control pipe (`sys_usbd.cpp:1544-1549`: request required there).

### 4.6 Completion callback — CONFIRMED
```c
void done(s32 result, s32 count, void *arg);   /* P-usb usb.h:501; XPAD main.c:1631 */
```
`result`: 0 = `HC_CC_NOERR`; non-zero = host-controller completion code
(`EHCI_CC_MISSMF 0x10, _XACT 0x20, _BABBLE 0x30, _DATABUF 0x40, _HALTED 0x50` — R-usbd
`cellUsbd.h:29-36`, P-usb `usb.h:131-152` adds the OHCI codes 0x1-0xf, e.g. `STALL 0x4`).
`count`: bytes actually transferred. `arg`: the pointer given at submit. lv2 delivers the pair via
`sys_usbd_get_transfer_status(..., result, count)` (`sys_usbd.h:80`). The callback runs on
libusbd's callback thread; resubmitting from inside it is what XPAD does (`main.c:1060-1061`).

### 4.7 `s32 cellUsbdSetPrivateData(s32 dev_id, void *p)` / `void *cellUsbdGetPrivateData(s32 dev_id)`
P-usb `usb.h:528-529`, XPAD `main.c:1884,1907`. Per-device slot for the driver's own pointer
(stored as 32 bits). Optional; the plugin has one device.

### 4.8 `cellUsbdSetConfiguration` and `cellUsbdSetInterface` are macros — CONFIRMED
P-usb `usb.h:642-648,705-712`; their computed NIDs (§2) are absent from the firmware export
table; XPAD calls them by name (`main.c:1886,1108`) and links only `-lusbd_stub`. Each builds a
request and calls `cellUsbdControlTransfer(pipe, &req, NULL, cb, arg)`:

| | bmRequestType | bRequest | wValue | wIndex | wLength |
|---|---|---|---|---|---|
| SET_CONFIGURATION(cfg) | 0x00 | 0x09 | cfg (`bConfigurationValue`) | 0 | 0 |
| SET_INTERFACE(if, alt) | 0x01 | 0x0B | alt | if | 0 |

The macro's `req` is a stack temporary that dies before the asynchronous transfer completes — Sony
got away with it; a plugin should keep `req` in static/heap storage (XPAD's own out-buffer lesson,
`main.c:318-321`).

### 4.9 Error codes — CONFIRMED (R-usbd `cellUsbd.h:6-26`; P-usb `usb.h:182-200`; XPAD `:50-58`)

| Value | Name | When seen |
|---|---|---|
| 0x80110001 | CELL_USBD_ERROR_NOT_INITIALIZED | RegisterExtraLdd too early at boot — retry (XPAD `main.c:2597-2608`) |
| 0x80110002 | ALREADY_INITIALIZED | |
| 0x80110003 | NO_MEMORY | |
| 0x80110004 | INVALID_PARAM | |
| 0x80110005 | INVALID_TRANSFER_TYPE | |
| 0x80110006 | LDD_ALREADY_REGISTERED | duplicate `name` or VID/PID (XPAD `:44-51`) |
| 0x80110007-9 | LDD_NOT_ALLOCATED / NOT_RELEASED / NOT_FOUND | |
| 0x8011000a | DEVICE_NOT_FOUND | |
| 0x8011000b-d | PIPE_NOT_ALLOCATED / NOT_RELEASED / NOT_FOUND | |
| 0x8011000e-10 | IOREQ_NOT_ALLOCATED / NOT_RELEASED / NOT_FOUND | |
| 0x80110011 | CANNOT_GET_DESCRIPTOR | |
| 0x801100ff | FATAL | XPAD observed it from RegisterExtraLdd when the LDD table (~22 entries) is full (`:52-58`) — SINGLE for that meaning |

## 5. The Microsoft OS string descriptor request — CONFIRMED

Windows (and only Windows) asks every new device for string descriptor **index 0xEE, language 0**
(Microsoft, "Microsoft-defined USB descriptors",
https://learn.microsoft.com/en-us/windows-hardware/drivers/usbcon/microsoft-defined-usb-descriptors;
LNX `composite.h:437` `OS_STRING_IDX 0xEE`, `composite.c:1298` `language == 0 && id == OS_STRING_IDX`).
As a `UsbDeviceRequest` for `cellUsbdControlTransfer` on the control pipe (P-usb `usbGetDescriptor`
macro `usb.h:588-594` gives the same encoding: `wValue = (type << 8) | index`, `wIndex = lang_id`):

```c
req.bmRequestType = 0x80;   /* device-to-host | standard | device  (LNX ch9.h:48) */
req.bRequest      = 0x06;   /* GET_DESCRIPTOR                      (ch9.h:82, P-usb usb.h:49) */
req.wValue        = 0x03EE; /* (USB_DT_STRING 0x03 << 8) | 0xEE    (ch9.h:243) */
req.wIndex        = 0x0000; /* language id 0 */
req.wLength       = 0x0012; /* 18 bytes */
```
Wire bytes (as lv2 emits them, little-endian): `80 06 EE 03 00 00 12 00`. A device that implements
it answers 18 bytes: `bLength 0x12, bDescriptorType 0x03, qwSignature "MSFT100" as UTF-16LE (14
bytes), bMS_VendorCode, bPad` (LNX `composite.c:1299-1308`, `composite.h:436`). A device without it
STALLs — expect `result` = a non-zero completion code, not a crash. Give `buf` at least 18 bytes.

## 6. cellPad (sys_io): structs and constants

### 6.1 CellPadData — CONFIRMED (R-pad `pad_types.h:354-358`; P-io `pad.h:91-181` `padData`; WM `vpad.h:82-84`)
```c
typedef struct {            /* 132 bytes (0x84) */
    s32 len;                /* +0   number of valid u16 entries; set 24 (CELL_PAD_LEN_CHANGE_SENSOR_ON) when inserting all 24 */
    u16 button[64];         /* +4   CELL_PAD_MAX_CODES = 64; PPU byte order */
} CellPadData;
```
`len` values the firmware uses (R-pad `cellPad.h:27-33`): 0 no change, 8 digital+analog only,
20 with pressure, 24 with sensors. WM inserts with `len = CELL_PAD_MAX_CODES` (64) and the XMB
accepts it (`vpad.h:84`); XPAD inserts `len` from its report size (`main.c:1947-2025`). SINGLE
for which `len` games prefer — 24 is the only value both the enum and the data support.

Button offsets (R-pad `pad_types.h:256-277`; P-io bitfield order `pad.h:96-170` agrees):

| idx | field | idx | field |
|---|---|---|---|
| 0 | reserved; bit0 = **CELL_PAD_CTRL_LDD_PS** (PS button of an LDD pad; R-pad `:131`, WM `:115`, XPAD `:1985`) | 12-15 | PRESS_TRIANGLE, CIRCLE, CROSS, SQUARE (0-255) |
| 1 | reserved (XMB fills `0x7n`/len; P-io `pad.h:97-100`) | 16-19 | PRESS_L1, R1, L2, R2 |
| 2 | DIGITAL1 | 20-23 | SENSOR_X, Y, Z, G (0-1023, centre 0x200) |
| 3 | DIGITAL2 | | |
| 4,5 | ANALOG_RIGHT_X, _Y (0-255, centre 0x80) | | |
| 6,7 | ANALOG_LEFT_X, _Y | | |
| 8-11 | PRESS_RIGHT, LEFT, UP, DOWN | | |

DIGITAL1 bits (`pad_types.h:106-114`, P-io `pad.h:36-43`): SELECT 0x01, L3 0x02, R3 0x04,
START 0x08, UP 0x10, RIGHT 0x20, DOWN 0x40, LEFT 0x80, (PS 0x100 — real pads only).
DIGITAL2 bits (`:119-126`, `pad.h:46-53`): L2 0x01, R2 0x02, L1 0x04, R1 0x08, TRIANGLE 0x10,
CIRCLE 0x20, CROSS 0x40, SQUARE 0x80. Analog Y: 0 = up, 0xFF = down (WM `vpad.h:127-128`).

Other constants (R-pad `pad_types.h`; P-io `pad.h`): `CELL_PAD_MAX_PORT_NUM 7`,
`CELL_MAX_PADS 127`; status `CONNECTED 0x1`, `ASSIGN_CHANGES 0x2`; port setting
`PRESS_ON 0x2`, `SENSOR_ON 0x4` (`LDD 0x1` speculative in RPCS3); capability bits
`PS3_CONFORMITY 0x1, PRESS_MODE 0x2, SENSOR_MODE 0x4, HP_ANALOG_STICK 0x8, ACTUATOR 0x10`
(`:136-140`); device type `LDD = 5` (`:147`, `pad.h:18`).

### 6.2 CellPadInfo2 — CONFIRMED (R-pad `cellPad.h:65-74`; P-io `pad.h:77-86`)
`u32 max_connect, now_connect, system_info; u32 port_status[7], port_setting[7],
device_capability[7], device_type[7]` — 12 + 4*28 = 124 bytes. `cellPadGetInfo2(CellPadInfo2 *)`.

### 6.3 Error codes — CONFIRMED (R-pad `cellPad.h:7-19`; P-io `pad.h:55-59`)
`0x80121101 FATAL, 02 INVALID_PARAMETER, 03 ALREADY_INITIALIZED, 04 UNINITIALIZED,
05 RESOURCE_ALLOCATION_FAILED, 06 DATA_READ_FAILED, 07 NO_DEVICE, 08 UNSUPPORTED_GAMEPAD,
09 TOO_MANY_DEVICES, 0a EBUSY`. `CELL_PAD_OK = 0`.

## 7. cellPad (sys_io): functions — CONFIRMED (R-pad `cellPad.cpp:1171-1269`; XPAD `main.c:1266-1306`; WM `vpad.h:34-73`)

| Prototype | Returns |
|---|---|
| `s32 cellPadLddRegisterController(void)` | handle >= 0 (RPCS3: equals the port), `TOO_MANY_DEVICES`, `UNINITIALIZED`. The library path; XPAD/WM use syscall 574 instead (§8) to pass a capability word |
| `s32 cellPadLddDataInsert(s32 handle, CellPadData *data)` | 0; `INVALID_PARAMETER` (bad handle or NULL), `NO_DEVICE` (handle not an LDD) |
| `s32 cellPadLddGetPortNo(s32 handle)` | port 0..6 (>= 0); `INVALID_PARAMETER`; RPCS3 guesses `FATAL` for a non-LDD handle, possibly `EBUSY` |
| `s32 cellPadLddUnregisterController(s32 handle)` | 0; `INVALID_PARAMETER`, `NO_DEVICE` |
| `s32 cellPadSetPortSetting(u32 port, u32 setting)` | 0; `INVALID_PARAMETER` for port >= 7; never `NO_DEVICE` (`cellPad.cpp:1016-1046`) |
| `s32 cellPadGetInfo2(CellPadInfo2 *info)` | 0; `INVALID_PARAMETER` (NULL) |

Sequence both references use: register → (syscall 573) → `cellPadLddGetPortNo` →
`cellPadSetPortSetting(port, PRESS_ON | SENSOR_ON)` → insert data from then on → unregister on
detach. Both sleep after registering (XPAD 10 ms, WM 500 ms) before reading the port.

## 8. lv2 pad syscalls — numbers CONFIRMED, argument meanings partly UNCONFIRMED

Numbers (R-lv2 `lv2.cpp:613-618`; XPAD `main.c:465-473`; WM `vpad.h:15-16`):

| # | lv2 name (RPCS3) | Used as |
|---|---|---|
| 570 | sys_pad_ldd_register_controller | — (what cellPadLddRegisterController calls; SINGLE) |
| 571 | sys_pad_ldd_unregister_controller | — |
| 572 | sys_pad_ldd_data_insert | — |
| 573 | sys_pad_dbg_ldd_set_data_insert_mode | `(s32 handle, u16 addr = 0x100, u32 *mode, u8 addr2 = 4)` — XPAD `:471-473,1278-1279`; WM `:28-32,50-51` |
| 574 | RPCS3 lists it as `sys_pad_ldd_register_controller` again; XPAD/WM call it `sys_pad_dbg_ldd_register_controller` | `(u8 *data /* 0x114 bytes */, s32 *handle /* out */, u8 type = 5, u32 capability)` — XPAD `:465-468,1266-1268`; WM `:22-26,39-44` |
| 575 | sys_pad_ldd_get_port_no | — |

RPCS3 implements none of them (`NULL_FUNC`), so only XPAD and WM describe the arguments:
- 574: `data` is a caller-provided scratch buffer (`u8 data[0x114]`, WM `:39`); `*handle` receives
  the LDD handle (negative on failure, checked after a sleep); `5` = `CELL_PAD_DEV_TYPE_LDD`
  (UNCONFIRMED that the argument is the device type); `capability` is passed as
  `0xFFFF << 1` by both (UNCONFIRMED why the shift; the low bit may be a flag).
- 573: XPAD passes `&mode` (a pointer) and `4`; WM's wrapper takes `u32 *mode` but passes `*mode`
  (the value) to the syscall (`vpad.h:31`). **UNCONFIRMED which lv2 reads**; both plugins work in
  the XMB because the XMB reads an LDD pad without this call — it only matters for games. `0x100`
  and `4` are unexplained. `CELL_PAD_LDD_INSERT_DATA_INTO_GAME_MODE_ON = 1` is only in Sony's
  `libpad_dbg.h`; the value `1` comes from both plugins' comments (SINGLE in origin).
- Return value: both wrappers discard it (`void`). Use `return_to_user_prog(s32)` and log it.

## 9. PSL1GHT names for the Sony/lv2 calls the plugin needs — CONFIRMED (P-sys headers vs R-lv2 numbers)

| Sony / lv2 | syscall | PSL1GHT |
|---|---|---|
| sys_timer_usleep(u32 us) | 141 | `sysUsleep(u32)` `sys/systime.h:39` |
| sys_timer_sleep(u32 s) | 142 | `sysSleep(u32)` `:33` |
| sys_time_get_current_time(u64 *s, u64 *ns) | 145 | `sysGetCurrentTime(u64*,u64*)` `:21` |
| sys_ppu_thread_create(id, entry, arg, prio, stack, flags, name) | — | `sysThreadCreate(sys_ppu_thread_t*, void(*)(void*), void*, s32 prio, u64 stack, u64 flags, char *name)` `sys/thread.h:39`; `THREAD_JOINABLE 1` |
| sys_ppu_thread_join / _exit | 44 / 41 | `sysThreadJoin(id, u64*)` `:46`; `sysThreadExit(u64)` `lv2/thread.h:17` |
| sys_mutex_create/lock/unlock/destroy | — | `sysMutexCreate(sys_mutex_t*, const sys_mutex_attr_t*)`, `sysMutexLock(m, u64 timeout_us /*0 = forever*/)`, `sysMutexUnlock(m)`, `sysMutexDestroy(m)`, `sysMutexAttrInitialize(attr)` `sys/mutex.h:72-131` |
| cellFsOpen(path, flags, &fd, arg, size) | — | `sysLv2FsOpen(path, s32 oflags, s32 *fd, u32 mode, const void *arg, u64 argsize)` `sys/file.h:15` — one extra `mode` argument |
| cellFsRead/Write(fd, buf, len, &n) | — | `sysLv2FsRead/Write(s32 fd, void*, u64 len, u64 *n)` `:27,33` |
| cellFsClose / Unlink / Rename | — | `sysLv2FsClose(fd)`, `sysLv2FsUnlink(path)`, `sysLv2FsRename(old,new)` `:21,99,81` |
| sys_prx_get_module_id_by_address | 461 | (not wrapped; XPAD `main.c:451-454`) |
| vshtask_notify(0, text) | — | `vshNotify(text)` `vsh/vsh.h:30-33` |
| SYS_MODULE_INFO/START/STOP, SYS_PRX_RESIDENT 0, SYS_PRX_STOP_OK 0 | — | `sys/moduleexport.h:78-106`, `sys/prx.h:16-23`; same names as Sony (XPAD `:443-445,2766,2805`) |
| qsort/bsearch with a callback | — | libvsh's `__vsh_qsort` wrappers pass `__get_opd32(cmp)` (PRX.md:209-215) |

PSL1GHT's `usb/usb.h` names map 1:1 to Sony's: `usbDeviceRequest` = `UsbDeviceRequest`,
`usbLddOps` = `CellUsbdLddOps` (with 64-bit pointers — do not pass it to the library),
`usbConfigDescriptor` = `UsbConfigurationDescriptor`, `USB_DESCRIPTOR_TYPE_CONFIG` =
`USB_DESCRIPTOR_TYPE_CONFIGURATION`, `USB_ERR_*` = `CELL_USBD_ERROR_*`, `USB_PROBE_FAILED` =
`CELL_USBD_PROBE_FAILED`. `io/pad.h`: `padData` = `CellPadData`, `PAD_CTRL_*` =
`CELL_PAD_CTRL_*`, `PAD_SETTINGS_PRESS_ON` = `CELL_PAD_SETTING_PRESS_ON`; it has no
`PAD_BUTTON_OFFSET_*` constants (only the bitfield view) and no `LDD_PS` bit — define them (§6.1).

## 10. UNCONFIRMED / single-source items, collected

1. Syscall 573's third argument: pointer (XPAD) or value (WM). Neither plugin checks the result.
2. Syscall 573's `0x100` and `4`, and 574's `5` and `capability << 1`: meanings inferred only.
3. `0x801100ff` meaning "LDD table full" on RegisterExtraLdd: XPAD field observation only.
4. `cellPadLddGetPortNo` error for a non-LDD handle: RPCS3's own guess (`cellPad.cpp:1239`).
5. `CELL_PAD_SETTING_LDD = 0x1`: marked speculative by RPCS3.
6. `CellPadData.len` a game expects from an LDD pad: 24 inferred from the enum; WM uses 64.
7. cellUsbdScanStaticDescriptor returning libusbd-owned, writable memory: XPAD writes to it once (`main.c:1863-1865`);
   whether that is safe is not established — copy what you need instead.
8. The order and thread of probe/attach/detach relative to ClosePipe-cancelled callbacks: XPAD's
   bounded wait (`main.c:1148-1150`) is a workaround, not documented behaviour.
