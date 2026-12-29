/* FM-1 Big Screen: lo que sale por SysEx se decodifica de vuelta a la misma pantalla */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "../firmware/src/screen_mirror.c"
static uint16_t scr[240 * 240], got[240 * 240];
static int nmsg, bad, named;
static int send(const uint8_t *m, unsigned n)
{
    nmsg++;
    if (m[0] != 0xF0 || m[n - 1] != 0xF7 || m[1] != 0x7D || m[2] != 'F' || m[3] != 'S') { bad++; return 0; }
    for (unsigned i = 1; i < n - 1; i++) if (m[i] & 0x80) bad++;
    if (m[4] == 2) { named = !memcmp(m + 5, "CUMBIA", 6) && n == 12; return 0; }
    if (m[4] != 1) { bad++; return 0; }
    unsigned y = m[5] | m[6] << 7, x = m[7] | m[8] << 7, k = 9;
    while (k + 4 <= n - 1) {
        unsigned run = m[k], c = m[k + 1] | m[k + 2] << 7 | m[k + 3] << 14;
        for (unsigned r = 0; r < run; r++) got[y * 240 + x++] = (uint16_t)c;
        k += 4;
    }
    if (k != n - 1) bad++;
    return 0;
}
int main(void)
{
    const uint8_t hello[6] = {0xF0, 0x7D, 'F', 'S', 0, 0xF7};
    int fails = 0;
    for (int i = 0; i < 240 * 240; i++) scr[i] = (uint16_t)((i / 240) % 7 == 0 ? 0xF800 : (i * 2654435761u) >> 20);
    if (sm_on()) { puts("callado sin saludo FAIL"); fails++; }
    sm_sysex(hello, 6); sm_poll(0, send);
    if (!sm_on() || !sm_take_full_request()) { puts("saludo pide pantalla completa FAIL"); fails++; }
    sm_name("CUMBIA", 0, send);
    if (!named) { puts("nombre CUMBIA FAIL"); fails++; }
    for (unsigned y = 0; y < 240; y++)
        while (!sm_rows(scr + y * 240, 0, y, 240, 1)) sm_poll(0, send);
    sm_poll(0, send);
    if (bad || memcmp(scr, got, sizeof scr)) { printf("pantalla completa FAIL (bad %d)\n", bad); fails++; }
    else printf("pantalla completa igual (%d mensajes)                      ok\n", nmsg);
    sm_poll(3001, send);
    if (sm_on()) { puts("se calla 3 s sin saludo FAIL"); fails++; } else puts("se calla 3 s sin saludo                                 ok");
    printf("big screen: %s\n", fails ? "FAIL" : "all ok");
    return fails != 0;
}
