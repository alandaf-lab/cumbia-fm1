/* Big Screen con el guion del video: el código real (cumbia_mirror.c) y un cable USB simulado de N bytes por ms;
 * la pantalla que arma la app se compara con la del FM-1 en cada cuadro de video.
 *   sed (ver tests/cumbia_v12_test.sh) y build/host/big_screen_sim SEMILLA SEGUNDOS OUT.wav BYTES_POR_MS */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define SXQ 512u
static uint16_t remote[240 * 240];
static uint8_t msg[256]; static uint32_t msg_n, sent_bytes;
static void decode(const uint8_t *m, uint32_t n)
{
    if (m[4] != 1) return;
    unsigned y = m[5] | m[6] << 7, x = m[7] | m[8] << 7, k = 9;
    while (k + 4 <= n - 1) {
        unsigned run = m[k], c = m[k + 1] | m[k + 2] << 7 | m[k + 3] << 14;
        for (unsigned r = 0; r < run && x < 240; r++) remote[y * 240 + x++] = (uint16_t)c;
        k += 4;
    }
}
static uint32_t link_rate;                                 /* paquetes USB-MIDI de 4 bytes por ms */
static void mirror_lcd(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px, uint32_t stride, uint16_t c);
#define UI_MIRROR_HOOK(x, y, w, h, p, c) mirror_lcd(x, y, w, h, p, w, c)
#include "cumbia_video_sim.c"
static uint32_t sx_out_q[SXQ]; static volatile uint32_t so_w, so_r;   /* (el host va sin OTA: el anillo de usb.c) */
static int ota_wire_send(const uint8_t *p, uint32_t n)
{
    uint32_t i = 0;
    while (i < n) {
        uint32_t k = n - i >= 3u ? 3u : n - i;
        uint32_t cin = k == 3u && i + 3u < n ? 4u : k == 3u ? 7u : 4u + k;
        if (so_w - so_r >= SXQ) return -1;
        sx_out_q[so_w++ % SXQ] = cin | (uint32_t)p[i] << 8 | (k > 1u ? (uint32_t)p[i + 1] << 16 : 0u) | (k > 2u ? (uint32_t)p[i + 2] << 24 : 0u);
        i += k;
    }
    return 0;
}
#include "../firmware/src/cumbia_mirror.c"
static void link_ms(void)
{
    uint32_t pk = link_rate;
    while (pk-- && so_r != so_w) {
        uint32_t p = sx_out_q[so_r % SXQ], cin = p & 15u, k = cin == 4u || cin == 7u ? 3u : cin - 4u, i;
        so_r++;
        for (i = 0; i < k; i++) { uint8_t b = (uint8_t)(p >> (8u * (i + 1u)));
            if (b == 0xF0) msg_n = 0; if (msg_n < sizeof msg) msg[msg_n++] = b; sent_bytes++;
            if (b == 0xF7) decode(msg, msg_n); }
    }
}
static uint32_t last_ms, frames_sent, vf, worst; static double mism;
static void sim_tick(void)                                  /* cada bloque de audio: el cable y el ciclo principal */
{
    while (last_ms < fm1_ms) { last_ms++; link_ms(); mirror_service();
        if (last_ms % 900u == 0) { const uint8_t hello[4] = {0x7D, 'F', 'S', 0}; mirror_hello(hello, 4); } }
}
static void sim_frame(void) { mirror_frame(); frames_sent += mirror_take; }
static void sim_video(void)
{
    uint32_t i, d = 0;
    if (fm1_ms < 2000) return;
    for (i = 0; i < 240u * 240u; i++) d += remote[i] != (uint16_t)((host_screen[i] >> 8) | (host_screen[i] << 8));
    mism += d; vf++; if (d > worst) worst = d;
}
int main(int argc, char **argv)
{
    const uint8_t hello[4] = {0x7D, 'F', 'S', 0};
    usb.config = 1;
    link_rate = argc > 4 ? (uint32_t)atoi(argv[4]) / 4u : 16u;
    mirror_hello(hello, 4);
    int r = video_main(argc, argv);
    double t = fm1_ms / 1000.0;
    fprintf(stderr, "cable %u B/ms: cuadros mandados %.1f por segundo; pantalla distinta en promedio %.2f%%, peor %.1f%%; KB mandados %.0f/s\n",
            link_rate * 4u, frames_sent / t, 100.0 * mism / vf / 57600.0, 100.0 * worst / 57600.0, sent_bytes / t / 1024.0);
    return r;
}
