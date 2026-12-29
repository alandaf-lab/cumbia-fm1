/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Patrick F. Kellogg (the glue, from his Big Screen builds of Felucca-based firmwares);
 * CUMBIA's hookup by Alan Daf.
 *
 * FM-1 Big Screen en CUMBIA: mientras una app lo pide (F0 7D 'F' 'S' 00/01 F7, más o menos una vez por segundo:
 * FM-1 Big Screen, FM-1 Live), cada rectángulo que va a la pantalla (lcd.c lcd_blit / lcd_fill) sale también por
 * USB MIDI SysEx (screen_mirror.c hace los mensajes). Sin nadie pidiéndolo no hace nada.
 * El saludo llega por editor.c ed_service; se manda por el anillo SysEx de usb.c sin esperar nunca.
 */
#define SM_BUFFER 6144u                          /* 6 KB de mensajes en cola */
#include "screen_mirror.c"

static uint16_t mirror_row[240];                 /* un renglón, de vuelta en orden RGB565 (la pantalla los lleva volteados) */
static uint8_t mirror_lost;                      /* renglones tirados: toda la pantalla otra vez cuando haya lugar */
static uint32_t mirror_full_at;

static int mirror_send(const uint8_t *m, unsigned n)
{
    if (!usb.config)
        return -1;
    if (SXQ - (so_w - so_r) < (n + 2u) / 3u + 1u)
        return -2;
    return ota_wire_send(m, n) ? -1 : 0;
}

static void mirror_lcd(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px, uint32_t stride, uint16_t c)
{
    uint32_t r, i, start = fm1_ms;
    if (!sm_on() || mirror_lost)
        return;
    for (r = 0; r < h; r++) {
        uint32_t t0 = fm1_ms;
        if (fm1_ms - start > 400u) {             /* la compu no alcanza: nunca detener la pantalla más */
            mirror_lost = 1;
            return;
        }
        for (i = 0; i < w; i++)
            mirror_row[i] = px ? (uint16_t)((px[r * stride + i] >> 8) | (px[r * stride + i] << 8)) : c;
        while (!sm_rows(mirror_row, x, y + r, w, 1)) {
            sm_poll(fm1_ms, mirror_send);
            if (fm1_ms - t0 > 60u) {
                mirror_lost = 1;
                return;
            }
        }
    }
}

/* el saludo de la app (editor.c: un cuadro SysEx que no es del editor, sin F0/F7) */
static int mirror_hello(const uint8_t *p, uint32_t n)
{
    uint8_t m[6];
    if (n != 4u || p[0] != 0x7Du || p[1] != 'F' || p[2] != 'S')
        return 0;
    m[0] = 0xF0; m[1] = p[0]; m[2] = p[1]; m[3] = p[2]; m[4] = p[3]; m[5] = 0xF7;
    return sm_sysex(m, 6u);
}

/* el ciclo principal: manda lo que está en cola; un espectador nuevo (o renglones tirados) recibe la pantalla
 * completa; el nombre del sonido para quien lo pida */
static void mirror_service(void)
{
    sm_poll(fm1_ms, mirror_send);
    sm_name("CUMBIA", fm1_ms, mirror_send);
    if (sm_take_full_request() || (mirror_lost && sm_on() && fm1_ms - mirror_full_at >= 500u)) {
        mirror_lost = 0;
        mirror_full_at = fm1_ms;
        cbu.dirty = 7;                           /* cumbia_ui.c: todo se vuelve a dibujar */
        ui.force = 1;
    }
}
