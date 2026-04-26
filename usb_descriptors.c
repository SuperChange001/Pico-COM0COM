#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "pico/unique_id.h"
#include "tusb.h"

#include "com0com_config.h"

#define STRINGIFY_VALUE(value) #value
#define STRINGIFY(value) STRINGIFY_VALUE(value)

#define USB_BCD 0x0200

enum {
    ITF_NUM_CDC0 = 0,
    ITF_NUM_CDC0_DATA,
    ITF_NUM_CDC1,
    ITF_NUM_CDC1_DATA,
#if COM0COM_CDC_COUNT == 4
    ITF_NUM_CDC2,
    ITF_NUM_CDC2_DATA,
    ITF_NUM_CDC3,
    ITF_NUM_CDC3_DATA,
#endif
    ITF_NUM_TOTAL
};

enum {
    STRID_LANGID = 0,
    STRID_MANUFACTURER,
    STRID_PRODUCT,
    STRID_SERIAL,
    STRID_CDC0,
    STRID_CDC1,
    STRID_CDC2,
    STRID_CDC3,
};

#define CONFIG_TOTAL_LEN (TUD_CONFIG_DESC_LEN + (COM0COM_CDC_COUNT * TUD_CDC_DESC_LEN))

#define EPNUM_CDC0_NOTIF 0x81
#define EPNUM_CDC0_OUT   0x02
#define EPNUM_CDC0_IN    0x82

#define EPNUM_CDC1_NOTIF 0x83
#define EPNUM_CDC1_OUT   0x04
#define EPNUM_CDC1_IN    0x84

#define EPNUM_CDC2_NOTIF 0x85
#define EPNUM_CDC2_OUT   0x06
#define EPNUM_CDC2_IN    0x86

#define EPNUM_CDC3_NOTIF 0x87
#define EPNUM_CDC3_OUT   0x08
#define EPNUM_CDC3_IN    0x88

static const tusb_desc_device_t desc_device = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = USB_BCD,
    .bDeviceClass = TUSB_CLASS_MISC,
    .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = COM0COM_USB_VID,
    .idProduct = COM0COM_USB_PID,
    .bcdDevice = 0x0100,
    .iManufacturer = STRID_MANUFACTURER,
    .iProduct = STRID_PRODUCT,
    .iSerialNumber = STRID_SERIAL,
    .bNumConfigurations = 1,
};

uint8_t const *tud_descriptor_device_cb(void) {
    return (uint8_t const *)&desc_device;
}

static const uint8_t desc_configuration[] = {
    TUD_CONFIG_DESCRIPTOR(1, ITF_NUM_TOTAL, 0, CONFIG_TOTAL_LEN, 0, 100),

    TUD_CDC_DESCRIPTOR(ITF_NUM_CDC0, STRID_CDC0, EPNUM_CDC0_NOTIF, 8,
                       EPNUM_CDC0_OUT, EPNUM_CDC0_IN, 64),
    TUD_CDC_DESCRIPTOR(ITF_NUM_CDC1, STRID_CDC1, EPNUM_CDC1_NOTIF, 8,
                       EPNUM_CDC1_OUT, EPNUM_CDC1_IN, 64),
#if COM0COM_CDC_COUNT == 4
    TUD_CDC_DESCRIPTOR(ITF_NUM_CDC2, STRID_CDC2, EPNUM_CDC2_NOTIF, 8,
                       EPNUM_CDC2_OUT, EPNUM_CDC2_IN, 64),
    TUD_CDC_DESCRIPTOR(ITF_NUM_CDC3, STRID_CDC3, EPNUM_CDC3_NOTIF, 8,
                       EPNUM_CDC3_OUT, EPNUM_CDC3_IN, 64),
#endif
};

uint8_t const *tud_descriptor_configuration_cb(uint8_t index) {
    (void)index;
    return desc_configuration;
}

static const char *const string_desc_arr[] = {
    (const char[]){0x09, 0x04},
    "Pico COM0COM",
    "Pico Hardware COM0COM " STRINGIFY(COM0COM_CDC_COUNT) "xCDC",
    NULL,
    "Pico COM0COM CDC0 paired CDC" STRINGIFY(COM0COM_ROUTE_CDC0),
    "Pico COM0COM CDC1 paired CDC" STRINGIFY(COM0COM_ROUTE_CDC1),
    "Pico COM0COM CDC2 paired CDC" STRINGIFY(COM0COM_ROUTE_CDC2),
    "Pico COM0COM CDC3 paired CDC" STRINGIFY(COM0COM_ROUTE_CDC3),
};

static uint16_t desc_str[32 + 1];

uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void)langid;

    size_t chr_count;
    char serial[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];

    if (index == STRID_LANGID) {
        memcpy(&desc_str[1], string_desc_arr[0], 2);
        chr_count = 1;
    } else if (index == STRID_SERIAL) {
        pico_get_unique_board_id_string(serial, sizeof(serial));
        chr_count = strlen(serial);
        for (size_t i = 0; i < chr_count; i++) {
            desc_str[1 + i] = serial[i];
        }
    } else {
        if (index >= (sizeof(string_desc_arr) / sizeof(string_desc_arr[0]))) {
            return NULL;
        }

        const char *str = string_desc_arr[index];
        if (str == NULL) {
            return NULL;
        }

        chr_count = strlen(str);
        const size_t max_count = (sizeof(desc_str) / sizeof(desc_str[0])) - 1u;
        if (chr_count > max_count) {
            chr_count = max_count;
        }

        for (size_t i = 0; i < chr_count; i++) {
            desc_str[1 + i] = str[i];
        }
    }

    desc_str[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2u * chr_count + 2u));
    return desc_str;
}
