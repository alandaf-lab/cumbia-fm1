/* SPDX-License-Identifier: GPL-3.0-only */
/* 1.2: REC y OCT- como modificadores, volver a tirar una parte, guardar y cargar, grabar tu acordeón.
 * tests/cumbia_v12_test.sh lo compila (como cumbia_ui_render.c: ui_test.c sin su main) */
#include "ui_test_nomain.c"
#include "../firmware/src/cumbia_ui.c"
static int fails, checks;
static void ok(const char *w, int c)
{
    checks++;
    if (!c)
        fails++;
    printf("cumbia 1.2: %-60s %s\n", w, c ? "ok" : "FALLA");
}
static void run_ms(uint32_t ms)
{
    int32_t o[2 * CTL];
    static uint32_t base;
    uint32_t t, acc = 0;
    for (t = 0; t < ms * 441u / 10u; t += CTL) {
        mix_block(o, CTL);
        acc += CTL;
        fm1_ms = base + t / 44u;
        if (acc >= 661u) {
            acc = 0;
            cb_ui_input();
            cb_ui_draw();
        }
    }
    base = fm1_ms;
}
static void bdown(uint32_t b) { fm1_in.buttons |= 1u << panel.btn[b]; host_pressed |= 1u << panel.btn[b]; }
static void bup(uint32_t b) { fm1_in.buttons &= ~(1u << panel.btn[b]); }
static uint32_t white_key(uint32_t d)
{
    uint32_t k;
    for (k = 0; k < 27u; k++)
        if (CB_KB_WHITE[k] == d)
            return k;
    return 0;
}
static void tap_white(uint32_t d, uint32_t ms)
{
    fm1_in.notes |= 1u << white_key(d);
    run_ms(ms);
    fm1_in.notes &= ~(1u << white_key(d));
}
static int same_id(cb_id_t a, cb_id_t b) { return a.seed == b.seed && a.acc == b.acc && a.bajo == b.bajo && a.perc == b.perc; }
static uint32_t ev_sum(void)
{
    uint32_t k, h = 0;
    for (k = 0; k < cb_nev; k++)
        h = h * 31u + cb_ev[k].st * 7u + (uint32_t)(uint8_t)cb_ev[k].p + cb_ev[k].len;
    return h;
}
int main(void)
{
    uint32_t i, seed0, h0, songs;
    cb_id_t id;
    host_tracks_init();
    panel = PANEL_DEFAULT;
    for (i = 0; i < NPART; i++)
        host_preset(&trk[i], TRK_DEF[i][0], TRK_DEF[i][1]);
    cumbia_tracks();
    cb_ui_boot();
    bdown(B_PLAY);
    run_ms(100);
    bup(B_PLAY);
    run_ms(1000);
    ok("PLAY: suena", song.playing != 0);

    /* REC solo: el dado al soltar */
    seed0 = cb.seed;
    bdown(B_REC);
    run_ms(300);
    ok("REC mantenido: todavía no tira el dado", cb.seed == seed0);
    bup(B_REC);
    run_ms(100);
    ok("REC suelto: canción nueva", cb.seed != seed0);
    ok("  y sigue sonando", song.playing != 0);

    /* REC + FX: otro acordeón; misma estructura */
    id = cb_id;
    h0 = ev_sum();
    {
        uint32_t st = cb.start[cb.nsec], bpm = cb.bpm;
        bdown(B_REC);
        run_ms(50);
        bdown(B_FX);
        run_ms(80);
        ok("REC + FX: no prende la cinta para atrás", !cbc.cinta);
        bup(B_FX);
        bup(B_REC);
        run_ms(100);
        ok("REC + FX: acordeón nuevo", cb_id.acc != 0 && ev_sum() != h0);
        ok("  misma canción (semilla, largo, tempo)", cb.seed == id.seed && cb.start[cb.nsec] == st && cb.bpm == bpm);
        ok("  y no tiró el dado al soltar REC", cb.seed == id.seed);
    }
    bdown(B_REC);
    run_ms(50);
    bdown(B_SCL);
    run_ms(50);
    bup(B_SCL);
    bdown(B_ENV);
    run_ms(50);
    bup(B_ENV);
    bup(B_REC);
    run_ms(100);
    ok("REC + SCL / ENV: bajo y percusión nuevos", cb_id.bajo && cb_id.perc && cb.sec[1].bp);
    ok("  ninguna push quedó prendida", !cbu.push[0] && !cbu.push[1] && !cbu.push[2]);

    /* guardar en la 3 */
    id = cb_id;
    cbc.key = 4;
    cbc.bpm = 7;
    bdown(B_REC);
    run_ms(50);
    tap_white(2, 60);
    bup(B_REC);
    run_ms(100);
    ok("REC + blanca 3: guardada", cb_saves.s[2].used && same_id(cb_saves.s[2].id, id) && cb_saves.s[2].key == 4);
    ok("  la blanca no sonó", !cb_kb_lit);
    ok("  no tiró el dado", same_id(cb_id, id));
    /* otra canción, cambiar perillas, cargar la 3 */
    bdown(B_REC);
    run_ms(30);
    bup(B_REC);
    run_ms(100);
    cbc.key = 0;
    cbc.bpm = 0;
    ok("canción distinta", !same_id(cb_id, id));
    songs = cbu.songs;
    bdown(B_OCTDN);
    run_ms(50);
    tap_white(2, 60);
    bup(B_OCTDN);
    run_ms(100);
    ok("OCT- + blanca 3: la guardada (semillas y perillas)", same_id(cb_id, id) && cbc.key == 4 && cbc.bpm == 7);
    ok("  la misma melodía", ev_sum() != 0 && cb.seed == id.seed);
    ok("  OCT- suelto no regresó a la anterior", same_id(cb_id, id) && cbu.songs == songs + 1u);
    bdown(B_OCTDN);
    run_ms(30);
    tap_white(5, 40);
    bup(B_OCTDN);
    run_ms(100);
    ok("OCT- + blanca 6 vacía: nada cambia", same_id(cb_id, id));
    bdown(B_OCTDN);
    run_ms(30);
    bup(B_OCTDN);
    run_ms(100);
    ok("OCT- solo: la anterior", !same_id(cb_id, id));

    /* tu acordeón: REC + PLAY, cuatro compases */
    bdown(B_REC);
    run_ms(30);
    bdown(B_PLAY);
    run_ms(30);
    bup(B_PLAY);
    bup(B_REC);
    run_ms(30);
    ok("REC + PLAY: no paró la música", song.playing != 0);
    {
        uint32_t t;
        for (t = 0; t < 8000u && cb_rec_st != 2u; t += 20u)
            run_ms(20);
        ok("empieza en un compás", cb_rec_st == 2u && (cb_nsteps - cb_rec_g0) < 16u);
        for (i = 0; i < 6u; i++) {
            tap_white(3 + i % 3u, 300);
            run_ms(400);
        }
        for (t = 0; t < 20000u && cb_rec_st; t += 50u)
            run_ms(50);
    }
    ok("termina sola", cb_rec_st == 0);
    ok("quedó tu acordeón", cb_rec.n >= 5u && cb_rec.n <= 6u);
    {
        int good = 1;
        for (i = 0; i < cb_rec.n; i++)
            good &= cb_rec.e[i].st < CB_RECLEN && cb_rec.e[i].len >= 1u && cb_rec.e[i].len <= 16u;
        ok("  notas en su lugar, largo de 1 a 16", good);
        for (i = 0; i < cb_rec.n; i++)
            printf("   nota %u: paso %u, %d, largo %u\n", i, cb_rec.e[i].st, cb_rec.e[i].p, cb_rec.e[i].len);
        printf("   16avo: %u muestras\n", cb_len16);
    }
    /* guardarlo y que regrese */
    bdown(B_REC);
    run_ms(30);
    tap_white(0, 40);
    bup(B_REC);
    run_ms(60);
    ok("guardada con tu acordeón", cb_saves.s[0].n == cb_rec.n);
    id = cb_id;
    bdown(B_REC);
    run_ms(30);
    bup(B_REC);
    run_ms(60);
    ok("el dado borra tu acordeón de la que suena", cb_rec.n == 0);
    bdown(B_OCTDN);
    run_ms(30);
    tap_white(0, 40);
    bup(B_OCTDN);
    run_ms(60);
    ok("cargar la 1: regresa tu acordeón", same_id(cb_id, id) && cb_rec.n == cb_saves.s[0].n);
    bdown(B_REC);
    run_ms(30);
    bdown(B_FX);
    run_ms(30);
    bup(B_FX);
    bup(B_REC);
    run_ms(60);
    ok("REC + FX lo borra (otro acordeón)", cb_rec.n == 0 && cb_id.acc != id.acc);
    /* cancelar */
    bdown(B_REC);
    run_ms(30);
    bdown(B_PLAY);
    run_ms(30);
    bup(B_PLAY);
    bdown(B_PLAY);
    run_ms(30);
    bup(B_PLAY);
    bup(B_REC);
    run_ms(200);
    ok("REC + PLAY dos veces: cancelada", cb_rec_st == 0 && song.playing);
    printf("cumbia 1.2: %d de %d\n", checks - fails, checks);
    return fails != 0;
}
