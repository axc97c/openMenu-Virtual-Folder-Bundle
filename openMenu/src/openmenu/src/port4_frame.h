/* Retro Automation launch frame decoder (RetroAutomation README §6), kept free of KOS so a host test can run it.
 *
 * The Pico holds one frame on port D: D-pad Up+Down+Left+Right (magic), payload P = command << 12 | game id in
 * the stick bytes (X = P & 0xFF, Y = P >> 8), CRC-8/SMBUS of [X, Y] in the left trigger, a toggle bit on Y, all
 * else released. The menu acts on magic + valid CRC + the same frame on PORT4_FRAMES consecutive polls, and once
 * per toggle value, so a held or retried frame never acts twice. */
#ifndef PORT4_FRAME_H
#define PORT4_FRAME_H

#include <stdint.h>

#define PORT4_FRAMES     3
#define PORT4_CMD_LAUNCH 1
#define PORT4_CMD_PING   2

typedef struct {
    uint32_t key;     /* last good frame: X | Y << 8 | toggle << 16 */
    int count;        /* consecutive polls it has been seen */
    int acted_toggle; /* toggle of the last frame acted on, -1 = none yet */
} port4_decoder;

#define PORT4_DECODER_INIT {0, 0, -1}

/* CRC-8/SMBUS: poly 0x07, init 0, not reflected, no final XOR. */
static inline uint8_t
port4_crc8(const uint8_t* data, int len) {
    uint8_t crc = 0;
    for (int i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++) {
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

/* Feeds one poll. magic = only the four D-pad directions held (besides Y); toggle = Y held; x, y, crc = raw stick
 * X, stick Y and left trigger bytes. Returns PORT4_CMD_LAUNCH or PORT4_CMD_PING (game id in *game) on the poll
 * where the frame is accepted, else 0. Reserved commands are ignored and don't use up the toggle. */
static inline int
port4_feed(port4_decoder* d, int magic, int toggle, uint8_t x, uint8_t y, uint8_t crc, int* game) {
    uint8_t xy[2] = {x, y};
    if (!magic || port4_crc8(xy, 2) != crc) {
        d->count = 0;
        return 0;
    }
    uint32_t key = (uint32_t)x | (uint32_t)y << 8 | (uint32_t)(toggle ? 1 : 0) << 16;
    d->count = (d->count && key == d->key) ? d->count + 1 : 1;
    d->key = key;
    /* == so a frame held longer doesn't fire again */
    if (d->count != PORT4_FRAMES || (toggle ? 1 : 0) == d->acted_toggle) {
        return 0;
    }
    int payload = x | y << 8;
    int cmd = payload >> 12;
    if (cmd != PORT4_CMD_LAUNCH && cmd != PORT4_CMD_PING) {
        return 0;
    }
    d->acted_toggle = toggle ? 1 : 0;
    *game = payload & 0xFFF;
    return cmd;
}

#endif
