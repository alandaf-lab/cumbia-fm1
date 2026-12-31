/* SPDX-License-Identifier: GPL-3.0-only */
/* El lector de pantalla (announce.c / fm1-reader): lo que CUMBIA dice en texto mientras una app lo pide.
 * tests/cumbia_v12_test.sh lo compila (ui_test.c sin su main) */
#define CUMBIA_LECTOR 1
#include "ui_test_nomain.c"
#define ANN_NAME "CUMBIA"
#include "../firmware/src/announce.c"
static char said[64][256]; static uint8_t said_f[64]; static uint32_t nsaid, nhello;
static int ann_wire_send(const uint8_t *p, uint32_t n)
{
    uint32_t i, k = 0;
    if (p[0] != 0xF0 || p[1] != 0x7D || p[2] != 0x53 || p[3] != 0x52 || p[n - 1] != 0xF7) return -1;
    for (i = 1; i < n - 1; i++) if (p[i] & 0x80) return -1;
    if (p[4] == 1) { nhello++; return 0; }
    if (p[4] != 16 || nsaid >= 64) return 0;
    said_f[nsaid] = p[5];
    for (i = 6; i < n - 1 && k < 255; i++) said[nsaid][k++] = (char)p[i];
    said[nsaid][k] = 0; nsaid++;
    return 0;
}
#include "../firmware/src/cumbia_ui.c"
static int fails, checks;
static void ok(const char *w, int c) { checks++; if (!c) fails++; printf("lector: %-62s %s\n", w, c ? "ok" : "FALLA"); }
static void hello(void) { const uint8_t h[5] = {0x7D, 0x53, 0x52, 1, 1}; ann_frame(h, 5, fm1_ms); }
static void run_ms(uint32_t ms)
{
    int32_t o[2 * CTL];
    static uint32_t base;
    uint32_t t, acc = 0;
    for (t = 0; t < ms * 441u / 10u; t += CTL) {
        mix_block(o, CTL);
        acc += CTL;
        fm1_ms = base + t / 44u;
        if (acc >= 661u) { acc = 0; cb_ui_input(); cb_ui_draw(); cb_lector(); }
    }
    base = fm1_ms;
}
static void bdown(uint32_t b) { fm1_in.buttons |= 1u << panel.btn[b]; host_pressed |= 1u << panel.btn[b]; }
static void bup(uint32_t b) { fm1_in.buttons &= ~(1u << panel.btn[b]); }
static int has(const char *s) { uint32_t i; for (i = 0; i < nsaid; i++) if (strstr(said[i], s)) return 1; return 0; }
static uint32_t count(const char *s) { uint32_t i, c = 0; for (i = 0; i < nsaid; i++) c += strstr(said[i], s) != 0; return c; }
static int load_slot(uint32_t i, const char *hdr, const char *bin)   /* (como tests/cumbia_video.c) */
{
    FILE *a = fopen(hdr, "rb"), *b = fopen(bin, "rb");
    uint8_t *d = (uint8_t *)host_slots + i * SMP_USER_SIZE;
    if (!a || !b) { if (a) fclose(a); if (b) fclose(b); return 0; }
    if (!fread(d, 1, 512, a) || !fread(d + 512, 1, SMP_USER_SIZE - 512, b)) {}
    fclose(a); fclose(b);
    smp_user_scan(i);
    return 1;
}
int main(void)
{
    uint32_t i;
    host_tracks_init();
    panel = PANEL_DEFAULT;
    for (i = 0; i < NPART; i++) host_preset(&trk[i], TRK_DEF[i][0], TRK_DEF[i][1]);
    load_slot(1, "build/gritos.hdr", "build/gritos.bin");
    load_slot(2, "build/gritos2.hdr", "build/gritos2.bin");
    cumbia_tracks();
    cb_ui_boot();
    cbu.nosnd_skip = 1;                  /* (sin samples: sin la pantalla de "faltan los sonidos") */
    run_ms(500);
    bdown(B_PLAY); run_ms(100); bup(B_PLAY); run_ms(500);
    ok("sin app: no manda nada", nsaid == 0 && nhello == 0);
    hello(); run_ms(100);
    ok("HELLO: contesta con el nombre", nhello == 1);
    ok("  y dice toda la pantalla", nsaid == 1 && strstr(said[0], "PLAY") && strstr(said[0], "REBAJADA 100%") &&
       strstr(said[0], "TEMPO") && strstr(said[0], "TONO") && strstr(said[0], "COLOR"));
    printf("        \"%s\"\n", said[0]);
    nsaid = 0;
    for (i = 0; i < 10; i++) { host_enc[panel.enc[EN_K1]] -= 1; run_ms(30); }
    run_ms(300);
    ok("perilla girando: un solo mensaje al final", count("REBAJADA") == 1 && has("REBAJADA 90%"));
    printf("        \"%s\"\n", nsaid ? said[nsaid - 1] : "");
    nsaid = 0;
    for (i = 0; i < 40; i++) { host_enc[panel.enc[EN_K3]] += 1; hello(); run_ms(40); }
    run_ms(300);
    ok("perilla girando 1.6 s: dice el valor mientras gira (cada ~500 ms)", count("TEMPO") >= 3 && count("TEMPO") <= 5);
    nsaid = 0;
    bdown(B_PLAY); run_ms(100); bup(B_PLAY); run_ms(300);
    ok("PLAY para: STOP", has("STOP"));
    nsaid = 0;
    bdown(B_REC); run_ms(80); bdown(B_PLAY); run_ms(80); bup(B_PLAY); run_ms(80); bup(B_REC); run_ms(400);
    ok("REC + PLAY: GRABANDO", has("GRABANDO"));
    nsaid = 0;
    { const uint8_t w[4] = {0x7D, 0x53, 0x52, 3}; ann_frame(w, 4, fm1_ms); } run_ms(100);
    ok("WHERE: toda la pantalla otra vez", nsaid == 1 && strstr(said[0], "GRABANDO"));
    printf("        \"%s\"\n", nsaid ? said[0] : "");
    bdown(B_PLAY); run_ms(100); bup(B_PLAY); bdown(B_REC); run_ms(80); bdown(B_PLAY); run_ms(80); bup(B_PLAY); run_ms(80); bup(B_REC); run_ms(400);
    nsaid = 0;
    run_ms(6000);
    ok("sin HELLO 5 s: se calla", !ann_on());
    nsaid = 0;
    bdown(B_PLAY); run_ms(100); bup(B_PLAY); run_ms(500);
    ok("  y ya no manda nada", nsaid == 0);
    {   /* las teclas como notas MIDI, solo con la app */
        uint32_t w0, k = 0, pk;
        usb.config = 1; w0 = mo_w;
        while (CB_KB_WHITE[k] == 0xFF) k++;
        fm1_in.notes |= 1u << k; run_ms(100); fm1_in.notes &= ~(1u << k); run_ms(100);
        ok("sin app: la tecla no sale por MIDI", mo_w == w0);
        hello(); run_ms(100); w0 = mo_w;
        fm1_in.notes |= 1u << k; run_ms(100);
        pk = midi_out_q[w0 % MQ];
        ok("con app: la tecla sale como nota (53 + k)", mo_w > w0 && (pk >> 8 & 0xF0u) == 0x90u && (pk >> 16 & 0x7Fu) == 53u + k);
        fm1_in.notes &= ~(1u << k); run_ms(100);
        pk = midi_out_q[(mo_w - 1u) % MQ];
        ok("  y al soltarla, la nota se apaga", (pk >> 8 & 0xF0u) == 0x80u && (pk >> 16 & 0x7Fu) == 53u + k);
    }
    {   /* la cinta dice su nombre; un grito, el suyo */
        uint32_t k = 0;
        hello(); run_ms(100); nsaid = 0;
        if (!song.playing) { bdown(B_PLAY); run_ms(100); bup(B_PLAY); }
        bdown(B_FX); run_ms(300); bup(B_FX); run_ms(300);
        ok("FX: CINTA PARA ATRAS (en el FM-1 y en la app)", has("CINTA PARA ATRAS") && cbu.msg[0] != 0);
        nsaid = 0;
        while (CB_KB_BLACK[k] != 1u) k++;
        fm1_in.notes |= 1u << k; run_ms(200); fm1_in.notes &= ~(1u << k); run_ms(300);
        ok("grito: su nombre en la app (WEPA)", has("WEPA"));
    }
    printf("lector: %d de %d\n", checks - fails, checks);
    return fails != 0;
}
