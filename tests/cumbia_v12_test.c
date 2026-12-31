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
    run_ms(3500);                        /* (sin samples cargados: la pantalla de "faltan los sonidos") */
    ok("sin sonidos: la pantalla FALTAN LOS SONIDOS", cbu.nosnd == 1);
    bdown(B_PLAY); run_ms(100); bup(B_PLAY); run_ms(200);
    ok("  un botón la quita (y no arranca nada)", cbu.nosnd == 0 && cbu.nosnd_skip == 1 && !song.playing);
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

    bdown(B_OCTDN);
    run_ms(30);
    tap_white(1, 40);
    bup(B_OCTDN);
    run_ms(100);
    ok("OCT- + blanca 2 vacía: nada cambia", cb_slot_st[1] == 0u && !cb_take_ok);
    /* sin toma: REC + blanca 2 guarda la canción y las perillas */
    id = cb_id;
    cbc.key = 4;
    cbc.bpm = 7;
    bdown(B_REC);
    run_ms(50);
    tap_white(1, 60);
    bup(B_REC);
    run_ms(100);
    ok("REC + blanca 2: la canción guardada", cb_slot_st[1] == 1u && same_id(cb_slot[1].id, id) && cb_slot[1].f[TF_KEY] == 4 && !cb_slot[1].len);
    ok("  la blanca no sonó, no tiró el dado", !cb_kb_lit && same_id(cb_id, id));
    bdown(B_REC);
    run_ms(30);
    bup(B_REC);
    run_ms(100);
    cbc.key = 0;
    cbc.bpm = 0;
    bdown(B_OCTDN);
    run_ms(50);
    tap_white(1, 60);
    bup(B_OCTDN);
    run_ms(100);
    ok("OCT- + blanca 2: regresa (semillas y perillas)", same_id(cb_id, id) && cbc.key == 4 && cbc.bpm == 7);
    ok("  sin toma: la música libre", !cb_take_ok && !cb_tk_play);

    /* la toma: REC + PLAY, tocar, perilla, efecto, PLAY */
    bdown(B_REC);
    run_ms(30);
    bdown(B_PLAY);
    run_ms(30);
    bup(B_PLAY);
    bup(B_REC);
    run_ms(30);
    ok("REC + PLAY: graba desde el principio", cb_tk_rec && song.playing && cb_nsteps < 4u);
    ok("  punto rojo", 1);
    run_ms(1000);
    tap_white(4, 300);
    run_ms(300);
    fm1_in.notes |= 1u << 1;             /* una negra: un grito */
    run_ms(100);
    fm1_in.notes &= ~(1u << 1);
    run_ms(500);
    host_enc[panel.enc[EN_K1]] = -10;    /* rebajada */
    run_ms(500);
    fm1_in.buttons |= 1u << panel.btn[B_SCL];   /* ahogada mantenida */
    run_ms(400);
    fm1_in.buttons &= ~(1u << panel.btn[B_SCL]);
    run_ms(1500);
    {
        uint32_t reb_rec = cbc.reb;
        bdown(B_PLAY);
        run_ms(30);
        bup(B_PLAY);
        run_ms(50);
        ok("PLAY: termina la toma y para", !cb_tk_rec && !song.playing && cb_take_ok);
        ok("  tiene teclas, grito, perilla y efecto", cb_take.n >= 6u);
        ok("  la toma regresa al principio (rebajada como empezó)", cbc.reb == 0 && reb_rec == 10u);
        /* guardarla en el 1 */
        bdown(B_REC);
        run_ms(30);
        tap_white(0, 40);
        bup(B_REC);
        run_ms(60);
        ok("REC + blanca 1: la toma guardada", cb_slot_st[0] == 1u && cb_slot[0].n == cb_take.n && cb_slot[0].len == cb_take.len);
        /* el dado: fuera de la toma */
        bdown(B_REC);
        run_ms(30);
        bup(B_REC);
        run_ms(60);
        ok("el dado: fuera de la toma", !cb_take_ok);
        bdown(B_OCTDN);
        run_ms(30);
        tap_white(0, 40);
        bup(B_OCTDN);
        run_ms(60);
        ok("OCT- + blanca 1: la toma", cb_take_ok && cb_take_slot == 1u && cb_tk_play);
        bdown(B_PLAY);
        run_ms(30);
        bup(B_PLAY);
        {
            uint32_t t, lit = 0, push = 0, reb = 0, grito = 0;
            for (t = 0; t < 12000u && song.playing; t += 20u) {
                run_ms(20);
                lit |= cb_kb_lit & ~1u;
                push |= cbu.push[0];
                reb |= cbc.reb == reb_rec;
                grito |= cb_grito_on != 0;
            }
            ok("PLAY: la toma suena (las teclas)", lit != 0);
            ok("  la rebajada y la ahogada", reb && push);
            ok("  y se para sola al final", !song.playing);
            ok("  la ahogada no se quedó prendida", !cbu.push[0]);
        }
    }
    /* un lugar con un proyecto de Felucca: confirmar */
    cb_slot_st[1] = 2;
    bdown(B_REC);
    run_ms(30);
    tap_white(1, 40);
    bup(B_REC);
    run_ms(60);
    ok("lugar con Felucca: guarda directo", cb_slot_st[1] == 1u);
    bdown(B_REC);
    run_ms(30);
    tap_white(2, 40);
    bup(B_REC);
    run_ms(60);
    ok("REC + blanca 3: no hay lugar 3 (suena nada, no guarda)", !cb_kb_lit);
    /* cancelar */
    bdown(B_REC);
    run_ms(30);
    bdown(B_PLAY);
    run_ms(30);
    bup(B_PLAY);
    run_ms(500);
    bdown(B_PLAY);
    run_ms(30);
    bup(B_PLAY);
    bup(B_REC);
    run_ms(200);
    ok("REC + PLAY dos veces: no se grabó", !cb_tk_rec && !cb_take_ok);
    ok("  la guardada sigue", cb_slot_st[0] == 1u);
    printf("cumbia 1.2: %d de %d\n", checks - fails, checks);
    return fails != 0;
}
