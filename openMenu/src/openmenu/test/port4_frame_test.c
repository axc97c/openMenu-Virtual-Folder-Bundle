/* Host test for port4_frame.h. From openMenu/src/openmenu: cc -I src -o /tmp/t test/port4_frame_test.c && /tmp/t */
#include <stdio.h>
#include <string.h>

#include "port4_frame.h"

static int failures, checks;

static void
check(int ok, const char* what) {
    checks++;
    if (!ok) {
        failures++;
        printf("FAIL: %s\n", what);
    }
}

/* Feeds the same frame n times, returns the last result. */
static int
feed_n(port4_decoder* d, int n, int magic, int toggle, int payload, int crc_delta, int* game) {
    uint8_t xy[2] = {(uint8_t)(payload & 0xFF), (uint8_t)(payload >> 8)};
    uint8_t crc = (uint8_t)(port4_crc8(xy, 2) + crc_delta);
    int r = 0;
    for (int i = 0; i < n; i++) r = port4_feed(d, magic, toggle, xy[0], xy[1], crc, game);
    return r;
}

int
main(void) {
    /* README §6 vectors */
    const uint8_t check_str[] = "123456789";
    check(port4_crc8(check_str, 9) == 0xF4, "CRC check value 0xF4");
    uint8_t v1[] = {0x25, 0x10}, v2[] = {0x00, 0x20}, v3[] = {0xFF, 0x1F};
    check(port4_crc8(v1, 2) == 0x9F, "launch 37 CRC 0x9F");
    check(port4_crc8(v2, 2) == 0xE0, "ping CRC 0xE0");
    check(port4_crc8(v3, 2) == 0x8A, "launch 4095 CRC 0x8A");

    port4_decoder d = PORT4_DECODER_INIT;
    int game = -1;

    /* Launch 37 acts on the third poll only */
    check(feed_n(&d, 2, 1, 0, 0x1025, 0, &game) == 0, "two polls: nothing yet");
    check(port4_feed(&d, 1, 0, 0x25, 0x10, 0x9F, &game) == PORT4_CMD_LAUNCH && game == 37, "third poll launches 37");
    check(feed_n(&d, 10, 1, 0, 0x1025, 0, &game) == 0, "held frame doesn't fire again");

    /* Same toggle after a gap is a retry: ignored */
    feed_n(&d, 1, 0, 0, 0, 0, &game);
    check(feed_n(&d, 3, 1, 0, 0x1025, 0, &game) == 0, "retry with same toggle ignored");

    /* New command, flipped toggle: ping acts */
    game = -1;
    check(feed_n(&d, 3, 1, 1, 0x2000, 0, &game) == PORT4_CMD_PING && game == 0, "ping with new toggle acts");

    /* Bad CRC, no magic, reserved command */
    d = (port4_decoder)PORT4_DECODER_INIT;
    check(feed_n(&d, 5, 1, 0, 0x1025, 1, &game) == 0, "bad CRC ignored");
    check(feed_n(&d, 5, 0, 0, 0x1025, 0, &game) == 0, "no magic ignored");
    check(feed_n(&d, 5, 1, 0, 0x3005, 0, &game) == 0, "reserved command 3 ignored");
    check(feed_n(&d, 5, 1, 0, 0x0005, 0, &game) == 0, "reserved command 0 ignored");
    check(feed_n(&d, 3, 1, 0, 0x1FFF, 0, &game) == PORT4_CMD_LAUNCH && game == 4095,
          "reserved commands don't use up the toggle; launch 4095");

    /* A bad poll in the middle restarts the count */
    d = (port4_decoder)PORT4_DECODER_INIT;
    feed_n(&d, 2, 1, 0, 0x1002, 0, &game);
    feed_n(&d, 1, 1, 0, 0x1002, 1, &game);
    check(feed_n(&d, 2, 1, 0, 0x1002, 0, &game) == 0, "count restarts after a bad poll");
    check(feed_n(&d, 1, 1, 0, 0x1002, 0, &game) == PORT4_CMD_LAUNCH && game == 2, "then 3 good polls launch");

    /* A changed frame restarts the count */
    d = (port4_decoder)PORT4_DECODER_INIT;
    feed_n(&d, 2, 1, 0, 0x1002, 0, &game);
    check(feed_n(&d, 2, 1, 0, 0x1003, 0, &game) == 0, "changed frame restarts the count");
    check(feed_n(&d, 1, 1, 0, 0x1003, 0, &game) == PORT4_CMD_LAUNCH && game == 3, "new frame launches on its third");

    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
