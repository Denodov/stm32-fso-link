#include "chat.h"
#include "../firmware/drivers/uart.h"
#include "../firmware/drivers/time.h"
#include "framing.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define PAYLOAD_MAX 100u
#define LINK_TIMEOUT_MS 2000u
#define STATS_INTERVAL_MS 5000u

static uint32_t beacons_sent = 0;
static uint32_t beacons_received = 0;
static uint32_t acks_received = 0;
static uint32_t acks_unmatched = 0;
static uint32_t beacons_missed = 0;
static uint32_t frames_received = 0;
static uint32_t link_up_count = 0;
static uint32_t link_down_count = 0;
static uint32_t last_rtt_ms = 0;
static uint32_t next_sequence = 0;
static uint32_t pending_sequence = 0;
static uint32_t pending_since_ms = 0;
static uint32_t last_stats_ms = 0;
static bool beacon_pending = false;
static bool have_rtt = false;

static uint32_t read_sequence(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static void write_sequence(uint8_t *p, uint32_t sequence) {
    p[0] = (uint8_t)(sequence >> 24);
    p[1] = (uint8_t)(sequence >> 16);
    p[2] = (uint8_t)(sequence >> 8);
    p[3] = (uint8_t)sequence;
}

static void send_control(const uint8_t *data, size_t len) {
    uint8_t wire[16];
    size_t wire_len = 0;

    if (frame_encode(data, len, wire, sizeof(wire), &wire_len) == 0) {
        for (size_t i = 0; i < wire_len; i++) {
            uart1_write_byte(wire[i]);
        }
    }
}

void chat_send_beacon(void) {
    uint8_t beacon[10] = {'B', 'E', 'A', 'C', 'O', 'N'};

    if (beacon_pending) {
        beacons_missed++;
    }

    pending_sequence = next_sequence++;
    write_sequence(&beacon[6], pending_sequence);
    pending_since_ms = millis();
    beacon_pending = true;
    beacons_sent++;
    send_control(beacon, sizeof(beacon));
}

/* --------------- USB -> laser --------------- */

static uint8_t tx_payload[PAYLOAD_MAX];
static size_t tx_len = 0;

static void flush_to_laser(void) {
    uint8_t wire[PAYLOAD_MAX + 4];
    size_t wire_len = 0;

    if (tx_len == 0) {
        return;
    }

    if (frame_encode(tx_payload, tx_len,
                     wire, sizeof(wire), &wire_len) == 0) {
        for (size_t i = 0; i < wire_len; i++) {
            uart1_write_byte(wire[i]);
        }
    }

    tx_len = 0;
}

static void pump_usb(void) {
    uint8_t b;

    while (uart_usb_read(&b) == 0) {
        // convert the enter key to a newline
        if (b == '\r') {
            b = '\n';
        }

        tx_payload[tx_len++] = b;

        // send when enter is pressed or the buffer fills
        if (b == '\n' || tx_len == PAYLOAD_MAX) {
            flush_to_laser();
        }
    }
}

/* --------------- Laser -> USB --------------- */

static uint8_t rx_frame[256];
static size_t rx_len = 0;
static bool rx_overflow = false;

volatile uint32_t bad_frames = 0;

static bool link_established = false;
static uint32_t last_ack_ms = 0;

/* Send a distinct USB record, hex keeps chat data separate
from statistics and link status even when it contains newlines or NULs */
static void deliver(const uint8_t *data, size_t len) {
    static const char hex[] = "0123456789ABCDEF";
    uart_printstr("CHAT ");
    for (size_t i = 0; i < len; i++) {
        uart2_write_byte((uint8_t)hex[data[i] >> 4]);
        uart2_write_byte((uint8_t)hex[data[i] & 0x0f]);
    }
    uart_printstr("\r\n");
}

// acknowledge received beacon 
static void send_ack(uint32_t sequence) {
    uint8_t ack[7] = {'A', 'C', 'K'};
    write_sequence(&ack[3], sequence);
    send_control(ack, sizeof(ack));
}

// return true if this was an ACK rather than a chat message.
static bool handle_beacon(const uint8_t *data, size_t len) {
    if (len == 10 && memcmp(data, "BEACON", 6) == 0) {
        beacons_received++;
        send_ack(read_sequence(&data[6]));
        return true;
    }

    if (len == 7 && memcmp(data, "ACK", 3) == 0) {
        if (!beacon_pending || read_sequence(&data[3]) != pending_sequence) {
            acks_unmatched++;
            return true;
        }

        beacon_pending = false;
        acks_received++;
        last_ack_ms = millis();
        last_rtt_ms = (uint32_t)(last_ack_ms - pending_since_ms);
        have_rtt = true;

        if (!link_established) {
            link_established = true;
            link_up_count++;
            uart_printstr("Signal established\r\n");
        }

        return true;
    }

    return false;
}

static void pump_fso(void) {
    uint8_t b;

    while (uart_fso_read(&b) == 0) {
        if (b != 0x00) {
            // Collect bytes until the COBS frame delimiter.
            if (rx_len < sizeof(rx_frame)) {
                rx_frame[rx_len++] = b;
            } else {
                rx_overflow = true;
            }

            continue;
        }

        // A zero byte marks the end of the frame.
        if (rx_overflow) {
            bad_frames++;
        } else if (rx_len > 0) {
            uint8_t out[PAYLOAD_MAX + 4];
            size_t out_len = 0;

            if (frame_decode(rx_frame, rx_len,
                             out, sizeof(out), &out_len) == 0) {
                frames_received++;
                if (!handle_beacon(out, out_len)) {
                    deliver(out, out_len);
                }
            } else {
                bad_frames++;
            }
        }

        // Start collecting the next frame.
        rx_len = 0;
        rx_overflow = false;
    }
}

void chat_poll(void) {
    pump_usb();
    pump_fso();

    if (link_established &&
        (uint32_t)(millis() - last_ack_ms) >= LINK_TIMEOUT_MS) {
        link_established = false;
        link_down_count++;
        uart_printstr("Signal lost\r\n");
    }

    if ((uint32_t)(millis() - last_stats_ms) >= STATS_INTERVAL_MS) {
        last_stats_ms = millis();
        uart_printf("STATS ms=%lu link=%u sent=%lu beacon_rx=%lu ack=%lu missed=%lu unmatched=%lu frames=%lu bad=%lu up=%lu down=%lu rtt_valid=%u rtt_ms=%lu\r\n",
                    (unsigned long)last_stats_ms, (unsigned)link_established,
                    (unsigned long)beacons_sent, (unsigned long)beacons_received,
                    (unsigned long)acks_received, (unsigned long)beacons_missed,
                    (unsigned long)acks_unmatched, (unsigned long)frames_received,
                    (unsigned long)bad_frames, (unsigned long)link_up_count,
                    (unsigned long)link_down_count, (unsigned)have_rtt,
                    (unsigned long)last_rtt_ms);
    }
}
