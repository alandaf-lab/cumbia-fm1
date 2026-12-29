/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Patrick F. Kellogg (the glue, from his Big Screen builds of Felucca-based firmwares);
 * CUMBIA's hookup by Alan Daf.
 *
 * FM-1 Big Screen en CUMBIA: mientras una app lo pide (F0 7D 'F' 'S' 00/01 F7, más o menos una vez por segundo:
 * FM-1 Big Screen, FM-1 Live), lo que va a la pantalla (lcd.c lcd_blit / lcd_fill) sale también por USB MIDI
 * SysEx (screen_mirror.c hace los mensajes). Sin nadie pidiéndolo no hace nada.
 *
 * CUMBIA redibuja el panel en cada cuadro (~66 por segundo, ~300 KB/s si se mandara todo) y el USB MIDI da unos
 * 60-90 KB/s. Por eso:
 *  - cada renglón va en pedazos de 30 px con su huella (hash): solo sale el pedazo que cambió desde lo último que
 *    se mandó (el bailarín, un número, la cinta), no el panel entero;
 *  - un cuadro se manda solo si lo anterior ya salió (la cola vacía): la compu ve el cuadro más reciente que el cable
 *    alcanza, sin rezago acumulado; en los cuadros que no se mandan, el pedazo que cambió queda marcado y sale en el
 *    siguiente cuadro que sí (y si no se vuelve a dibujar solo, se pide un redibujo);
 *  - nunca espera al USB: la música y la pantalla del FM-1 no se detienen por la compu.
 * El saludo llega por editor.c ed_service; se manda por el anillo SysEx de usb.c.
 */
#define SM_BUFFER 3072u                          /* la cola: un cuadro de cambios (lo que no quepa, en el siguiente) */
#include "screen_mirror.c"

#define MIRROR_SEG 30u                           /* px por pedazo (8 por renglón) */
static uint16_t mirror_h[240][240u / MIRROR_SEG];   /* huella de lo mandado (3.8 KB) */
static uint16_t mirror_row[MIRROR_SEG];          /* un pedazo, de vuelta en orden RGB565 (la pantalla los lleva volteados) */
static uint8_t mirror_take;                      /* este cuadro se manda */
static uint8_t mirror_stale;                     /* algo cambió sin mandarse: redibujar en el siguiente cuadro que sí */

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
    uint32_t r, s0, s1, i, hs;
    if (!sm_on() || x >= 240u || y >= 240u)
        return;
    if (x + w > 240u)
        w = 240u - x;
    for (r = 0; r < h && y + r < 240u; r++) {
        const uint16_t *row = px ? px + r * stride : 0;
        for (s0 = x; s0 < x + w; s0 = s1) {
            uint16_t *e = &mirror_h[y + r][s0 / MIRROR_SEG], k;
            s1 = (s0 / MIRROR_SEG + 1u) * MIRROR_SEG;
            if (s1 > x + w)
                s1 = x + w;
            hs = 2166136261u ^ s0 ^ (s1 << 8);   /* FNV-1a del pedazo (con dónde empieza y acaba) */
            for (i = s0; i < s1; i++)
                hs = (hs ^ (row ? row[i - x] : c)) * 16777619u;
            k = (uint16_t)((hs ^ (hs >> 16)) | 1u);   /* (0: "no se sabe qué tiene") */
            if (*e == k)
                continue;                        /* igual que lo que ya tiene la compu */
            if (!mirror_take) {
                *e = 0;                          /* cambió en un cuadro que no se manda */
                mirror_stale = 1;
                continue;
            }
            for (i = s0; i < s1; i++)
                mirror_row[i - s0] = row ? (uint16_t)((row[i - x] >> 8) | (row[i - x] << 8)) : c;
            if (sm_rows(mirror_row, s0, y + r, s1 - s0, 1)) {
                *e = k;
            } else {
                *e = 0;                          /* la cola se llenó: en el siguiente */
                mirror_stale = 1;
            }
        }
    }
}

/* antes de dibujar cada cuadro: ¿se manda este? (solo si lo anterior ya salió por el cable) */
static void mirror_frame(void)
{
    mirror_take = sm_on() && !sm_length && so_w - so_r < SXQ / 4u;
    if (mirror_take && mirror_stale) {
        mirror_stale = 0;
        cbu.dirty = 7;                           /* cumbia_ui.c: todo se vuelve a dibujar (lo igual no sale) */
        ui.force = 1;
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

/* el ciclo principal, seguido: manda lo que está en cola; un espectador nuevo recibe la pantalla completa */
static void mirror_service(void)
{
    uint32_t i, j;
    sm_poll(fm1_ms, mirror_send);
    sm_name("CUMBIA", fm1_ms, mirror_send);
    if (sm_take_full_request()) {
        for (j = 0; j < 240u; j++)
            for (i = 0; i < 240u / MIRROR_SEG; i++)
                mirror_h[j][i] = 0;
        mirror_stale = 1;
    }
}
