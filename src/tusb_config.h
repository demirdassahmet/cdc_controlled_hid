/*
 * tusb_config.h
 *
 * TinyUSB configuration for USB Composite Device:
 *   Interface 0,1 : CDC     (control + data) — receives mouse coordinates as text
 *   Interface 2   : HID #0  — Boot-protocol Mouse
 *   Interface 3   : HID #1  — Boot-protocol Keyboard
 */

#ifndef _TUSB_CONFIG_H_
#define _TUSB_CONFIG_H_

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  COMMON                                                             */
/* ------------------------------------------------------------------ */
#define CFG_TUSB_MCU            OPT_MCU_RP2040
#define CFG_TUSB_RHPORT0_MODE   OPT_MODE_DEVICE
#define CFG_TUSB_OS             OPT_OS_NONE
#define CFG_TUSB_MEM_SECTION
#define CFG_TUSB_MEM_ALIGN      __attribute__((aligned(4)))

/* ------------------------------------------------------------------ */
/*  DEVICE                                                             */
/* ------------------------------------------------------------------ */
#define CFG_TUD_ENDPOINT0_SIZE  64

/* Class counts */
#define CFG_TUD_CDC             1
#define CFG_TUD_HID             2   /* mouse + keyboard */
#define CFG_TUD_MSC             0
#define CFG_TUD_MIDI            0
#define CFG_TUD_VENDOR          0

/* CDC FIFO sizes */
#define CFG_TUD_CDC_RX_BUFSIZE  256
#define CFG_TUD_CDC_TX_BUFSIZE  256

/* HID EP buffer size (big enough for boot reports) */
#define CFG_TUD_HID_EP_BUFSIZE  16

#ifdef __cplusplus
}
#endif

#endif /* _TUSB_CONFIG_H_ */
