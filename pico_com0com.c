#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "pico/bootrom.h"
#include "pico/stdlib.h"
#include "tusb.h"

#include "com0com_config.h"

#define ROUTE_BUFFER_SIZE 512u
#define ROUTE_CHUNK_SIZE 64u

typedef struct {
    uint8_t data[ROUTE_BUFFER_SIZE];
    uint16_t head;
    uint16_t tail;
    uint16_t count;
} ring_buffer_t;

static const uint8_t route_map[COM0COM_CDC_COUNT] = COM0COM_ROUTE_MAP;
static ring_buffer_t tx_queue[COM0COM_CDC_COUNT];

static uint16_t ring_space(const ring_buffer_t *ring) {
    return (uint16_t)(ROUTE_BUFFER_SIZE - ring->count);
}

static uint16_t ring_write(ring_buffer_t *ring, const uint8_t *data, uint16_t length) {
    uint16_t written = 0;

    while (written < length && ring->count < ROUTE_BUFFER_SIZE) {
        ring->data[ring->head] = data[written++];
        ring->head = (uint16_t)((ring->head + 1u) % ROUTE_BUFFER_SIZE);
        ring->count++;
    }

    return written;
}

static uint16_t ring_read(ring_buffer_t *ring, uint8_t *data, uint16_t length) {
    uint16_t read = 0;

    while (read < length && ring->count > 0u) {
        data[read++] = ring->data[ring->tail];
        ring->tail = (uint16_t)((ring->tail + 1u) % ROUTE_BUFFER_SIZE);
        ring->count--;
    }

    return read;
}

static void ring_unread_front(ring_buffer_t *ring, const uint8_t *data, uint16_t length) {
    for (uint16_t i = 0; i < length; i++) {
        ring->tail = (ring->tail == 0u) ? (ROUTE_BUFFER_SIZE - 1u) : (uint16_t)(ring->tail - 1u);
        ring->data[ring->tail] = data[length - 1u - i];
        ring->count++;
    }
}

static void drain_tx_queue(uint8_t itf) {
    uint8_t buf[ROUTE_CHUNK_SIZE];
    ring_buffer_t *queue = &tx_queue[itf];

    while (queue->count > 0u) {
        uint32_t available = tud_cdc_n_write_available(itf);
        if (available == 0u) {
            break;
        }

        uint16_t count = queue->count;
        if (count > available) {
            count = (uint16_t)available;
        }
        if (count > sizeof(buf)) {
            count = sizeof(buf);
        }

        count = ring_read(queue, buf, count);
        if (count == 0u) {
            break;
        }

        uint32_t written = tud_cdc_n_write(itf, buf, count);
        if (written != count) {
            if (written < count) {
                ring_unread_front(queue, &buf[written], (uint16_t)(count - written));
            }
            break;
        }
    }

    tud_cdc_n_write_flush(itf);
}

static void route_cdc_rx(uint8_t source_itf) {
    const uint8_t dest_itf = route_map[source_itf];
    ring_buffer_t *dest_queue = &tx_queue[dest_itf];
    uint8_t buf[ROUTE_CHUNK_SIZE];

    while (tud_cdc_n_available(source_itf) > 0u && ring_space(dest_queue) > 0u) {
        uint32_t count = tud_cdc_n_available(source_itf);
        uint16_t space = ring_space(dest_queue);

        if (count > space) {
            count = space;
        }
        if (count > sizeof(buf)) {
            count = sizeof(buf);
        }

        count = tud_cdc_n_read(source_itf, buf, count);
        if (count == 0u) {
            break;
        }

        ring_write(dest_queue, buf, (uint16_t)count);
    }
}

static void cdc_router_task(void) {
    for (uint8_t itf = 0; itf < COM0COM_CDC_COUNT; itf++) {
        drain_tx_queue(itf);
    }

    for (uint8_t itf = 0; itf < COM0COM_CDC_COUNT; itf++) {
        route_cdc_rx(itf);
    }

    for (uint8_t itf = 0; itf < COM0COM_CDC_COUNT; itf++) {
        drain_tx_queue(itf);
    }
}

void tud_cdc_line_state_cb(uint8_t instance, bool dtr, bool rts) {
    (void)rts;

    if (instance == 0u && !dtr) {
        cdc_line_coding_t coding;
        tud_cdc_n_get_line_coding(instance, &coding);
        if (coding.bit_rate == 1200u) {
            reset_usb_boot(0, 0);
        }
    }
}

int main(void) {
    stdio_init_all();
    tusb_init();

    while (true) {
        tud_task();
        cdc_router_task();
    }
}
