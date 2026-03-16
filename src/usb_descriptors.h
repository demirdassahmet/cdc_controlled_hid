/*
 * usb_descriptors.h
 */

#ifndef _USB_DESCRIPTORS_H_
#define _USB_DESCRIPTORS_H_

/* ---------- Interface numbering ---------- */
enum {
    ITF_NUM_CDC_CTRL = 0,
    ITF_NUM_CDC_DATA,
    ITF_NUM_HID_MOUSE,
    ITF_NUM_HID_KEYBOARD,
    ITF_NUM_TOTAL
};

/* ---------- HID instance indices (match order in descriptor) ---------- */
enum {
    HID_INST_MOUSE    = 0,   /* first HID interface  → tud_hid_n_report(0,...) */
    HID_INST_KEYBOARD = 1,   /* second HID interface → tud_hid_n_report(1,...) */
};

/* We use single-report per interface, so report ID = 0 (implicit). */

#endif /* _USB_DESCRIPTORS_H_ */
