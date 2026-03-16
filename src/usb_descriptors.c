/*
 * usb_descriptors.c
 *
 * Composite device:  CDC (itf 0+1)  |  HID Mouse boot (itf 2)  |  HID Keyboard boot (itf 3)
 *
 * Endpoint allocation (RP2040 has 16 EP pairs):
 *   EP 0x81 — CDC notification
 *   EP 0x02 — CDC data OUT
 *   EP 0x82 — CDC data IN
 *   EP 0x83 — HID Mouse IN
 *   EP 0x84 — HID Keyboard IN
 */

#include "tusb.h"
#include "usb_descriptors.h"

/* ====================================================================== */
/*  Device Descriptor                                                      */
/* ====================================================================== */
tusb_desc_device_t const desc_device = {
    .bLength            = sizeof(tusb_desc_device_t),
    .bDescriptorType    = TUSB_DESC_DEVICE,
    .bcdUSB             = 0x0200,
    .bDeviceClass       = TUSB_CLASS_MISC,            /* composite via IAD */
    .bDeviceSubClass    = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol    = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0    = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor           = 0xCafe,                     /* test VID */
    .idProduct          = 0x4004,                     /* test PID */
    .bcdDevice          = 0x0100,
    .iManufacturer      = 1,
    .iProduct           = 2,
    .iSerialNumber      = 3,
    .bNumConfigurations = 1
};

uint8_t const *tud_descriptor_device_cb(void) {
    return (uint8_t const *)&desc_device;
}

/* ====================================================================== */
/*  HID Report Descriptors                                                 */
/* ====================================================================== */

/* Boot-protocol mouse (3-button, X, Y) */
uint8_t const desc_hid_report_mouse[] = {
    TUD_HID_REPORT_DESC_MOUSE()
};

/* Boot-protocol keyboard */
uint8_t const desc_hid_report_keyboard[] = {
    TUD_HID_REPORT_DESC_KEYBOARD()
};

/*
 * Invoked when host requests the HID report descriptor.
 * instance maps to the order of HID interfaces in the config descriptor.
 */
uint8_t const *tud_hid_descriptor_report_cb(uint8_t instance) {
    switch (instance) {
        case HID_INST_MOUSE:    return desc_hid_report_mouse;
        case HID_INST_KEYBOARD: return desc_hid_report_keyboard;
        default:                return NULL;
    }
}

/* ====================================================================== */
/*  Configuration Descriptor                                               */
/* ====================================================================== */

#define EPNUM_CDC_NOTIF   0x81
#define EPNUM_CDC_OUT     0x02
#define EPNUM_CDC_IN      0x82
#define EPNUM_HID_MOUSE   0x83
#define EPNUM_HID_KBD     0x84

#define CONFIG_TOTAL_LEN  (TUD_CONFIG_DESC_LEN          \
                           + TUD_CDC_DESC_LEN            \
                           + TUD_HID_DESC_LEN            \
                           + TUD_HID_DESC_LEN)

uint8_t const desc_configuration[] = {
    /* Config descriptor */
    TUD_CONFIG_DESCRIPTOR(1, ITF_NUM_TOTAL, 0, CONFIG_TOTAL_LEN,
                          0x00, 200),

    /* CDC: Control (itf 0) + Data (itf 1) */
    TUD_CDC_DESCRIPTOR(ITF_NUM_CDC_CTRL, 4,               /* string index 4 */
                       EPNUM_CDC_NOTIF, 8,                 /* notification EP */
                       EPNUM_CDC_OUT, EPNUM_CDC_IN, 64),   /* bulk EPs */

    /* HID Mouse (itf 2) — boot protocol, subclass 1, protocol 2 (mouse) */
    TUD_HID_DESCRIPTOR(ITF_NUM_HID_MOUSE, 5,              /* string index 5 */
                       HID_ITF_PROTOCOL_MOUSE,
                       sizeof(desc_hid_report_mouse),
                       EPNUM_HID_MOUSE, CFG_TUD_HID_EP_BUFSIZE, 1),

    /* HID Keyboard (itf 3) — boot protocol, subclass 1, protocol 1 (keyboard) */
    TUD_HID_DESCRIPTOR(ITF_NUM_HID_KEYBOARD, 6,           /* string index 6 */
                       HID_ITF_PROTOCOL_KEYBOARD,
                       sizeof(desc_hid_report_keyboard),
                       EPNUM_HID_KBD, CFG_TUD_HID_EP_BUFSIZE, 10),
};

uint8_t const *tud_descriptor_configuration_cb(uint8_t index) {
    (void)index;
    return desc_configuration;
}

/* ====================================================================== */
/*  String Descriptors                                                     */
/* ====================================================================== */

static char const *string_desc_arr[] = {
    [0] = (const char[]){0x09, 0x04},   /* English (0x0409) */
    [1] = "RP2040 HID+CDC",             /* Manufacturer */
    [2] = "Composite Mouse/Kbd/CDC",    /* Product */
    [3] = "123456789012",               /* Serial */
    [4] = "CDC Serial Port",            /* CDC interface */
    [5] = "Boot Mouse",                 /* HID Mouse interface */
    [6] = "Boot Keyboard",              /* HID Keyboard interface */
};

#define STRING_DESC_ARR_COUNT (sizeof(string_desc_arr) / sizeof(string_desc_arr[0]))

/*
 * Invoked when host requests a string descriptor.
 * We build a UTF-16 descriptor on the fly.
 */
static uint16_t _desc_str[33];          /* max 32 chars + header */

uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void)langid;

    uint8_t chr_count;

    if (index == 0) {
        memcpy(&_desc_str[1], string_desc_arr[0], 2);
        chr_count = 1;
    } else {
        if (index >= STRING_DESC_ARR_COUNT) return NULL;

        const char *str = string_desc_arr[index];
        chr_count = (uint8_t)strlen(str);
        if (chr_count > 31) chr_count = 31;

        for (uint8_t i = 0; i < chr_count; i++) {
            _desc_str[1 + i] = str[i];
        }
    }

    /* first word: length + type */
    _desc_str[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2 * chr_count + 2));

    return _desc_str;
}
