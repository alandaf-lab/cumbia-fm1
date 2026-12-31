/* SPDX-License-Identifier: GPL-3.0-only */
/* CUMBIA: la interfaz del FM-1 (en lugar de la de Felucca: main.c llama cb_ui_input, cb_ui_leds y cb_ui_draw).
 *
 * Botones (arriba: los efectos push y la mezcla; abajo: lo que se prende y se apaga)
 *   FX     cinta para atrás      SCL  ahogada        ENV  freno        LFO  repetición     EDIT corte
 *   GLO    la mezcla: KNOB 1..4 los niveles; FX, SCL, ENV, LFO callan acordeón, bajo, percusión, gritos;
 *          con GLO mantenido, la dejan sola. HOME o GLO otra vez: la pantalla principal
 *   HOME   la pantalla principal  SAVE eco sí / no (gritos)   ARP eco a todo (mantenido)   SEQ boom bap
 *   PLAY   tocar / parar (la canción se repite hasta que la paras o tiras el dado)   REC el dado
 *   OCT-   la canción anterior    OCT+ medio tono arriba sí / no
 * Perillas: KNOB 1 rebajada, 2 reverb, 3 tempo, 4 tono; SELECT color; ALGORITHM sentimiento (de máquina a
 *   suelto: swing, acentos); PRESETS el bajo (el de la canción, tumbao, dub, caminado, saltado)
 * Teclado: las blancas tocan el acordeón en la escala de la canción, las negras los gritos (cumbia.c cumbia_keys).
 *
 * Pantalla 240 x 240, un solo color sobre negro (el usuario lo elige):
 *   0..76     encabezado (logo, tono y tempo, estado) y las cuatro tarjetas de perilla
 *   76..198   el panel: la tarjeta del acordeón, el bailarín (el DJ con el boom bap), la tarjeta de la percusión
 *   202..240  el dado y el mapa de la canción
 * Todo lo que se mueve avanza con los pasos de la canción, no con un reloj. */
#include "cumbia_gfx.h"

static const uint32_t CB_COLORS[8] = {0xFFFFFF, 0x7CFFB2, 0xFFB000, 0x55E0FF, 0xFF6EC7, 0xFF4A3D, 0x8C9EFF, 0xFFE94D};
static const char *const CB_COLOR_NAMES[9] = {"BLANCO", "VERDE", "AMBAR", "CIAN", "ROSA", "ROJO", "AZUL", "AMARILLO", "REBELDE"};
/* REBELDE: el último color de SELECT. Cada cosa de la pantalla con su color, de la paleta de los carteles sonideros,
 * y el Rebelde del Acordeón por capas (tools/gen_rebelde.py) */
#define CB_NCOL 9u
#define CB_REB 8u
enum { P_ROSA, P_VERDE, P_AMARILLO, P_CIAN, P_NARANJA, P_MORADO, CB_NPAL };
static const uint32_t CB_PAL[CB_NPAL] = {0xFF4FA3, 0x3DFF8B, 0xFFE53D, 0x3DD9FF, 0xFF8A3D, 0xB36BFF};
static struct {
    uint8_t color;
    uint16_t fg, mid, dim, bg;
    uint16_t ramp[16];                   /* el fondo -> el color, para las máscaras */
    uint16_t rdim[16];                   /* el fondo -> el color tenue */
    uint16_t pr[CB_NPAL][16];            /* REBELDE: una rampa por color de la paleta */
    uint8_t rbl, rbl_f;                  /* el Rebelde en el panel (se tocan las blancas) y su cuadro */
    uint32_t rbl_t;                      /* la última vez que sonó una blanca */
    uint8_t dirty;                       /* bits: 1 encabezado, 2 panel, 4 pie */
    uint8_t fresh;                       /* la primera canción aún no suena: el PLAY tira el dado */
    uint8_t dice, dice_t;                /* el dado rodando: cuadros que faltan */
    uint32_t lstep;                      /* el último paso dibujado */
    uint8_t dancer, card_l, card_r, rkind;
    uint32_t hits_seen, grito_t, acc_t;
    int8_t msg_t;
    char msg[24];
    uint8_t page;                        /* 0 la canción, 1 la mezcla (GLO) */
    uint8_t push[5];                     /* los efectos push mantenidos (CB_PUSH) */
    uint16_t songs;                      /* canciones sacadas con el dado */
    uint8_t chola;                       /* HOME (tocar): baila el cholombiano o la cholombiana */
    uint8_t map, home_arm, map_pg;      /* (map_pg: la página del mapa, cambia sola cada 4 s) */
    uint32_t map_t;
    uint8_t map_pad;               /* HOME (mantener): el mapa de los botones mientras se sostiene */
    uint8_t nosnd, nosnd_skip;     /* faltan los sonidos (gritos / percusión): la pantalla que lo dice; skip: ya la quitaron */
    uint32_t home_t;
    uint8_t mrec, moct, mused;           /* 1.2: REC / OCT- mantenidos (los modificadores); se usaron con otra tecla */
    uint8_t rec_blink;                   /* el punto rojo de la grabación: prendido */
} cbu = {0};

static uint16_t cb_rgb(uint32_t c, uint32_t k)   /* el color a k / 15 */
{
    uint32_t r = (c >> 16 & 255u) * k / 15u, g = (c >> 8 & 255u) * k / 15u, b = (c & 255u) * k / 15u;
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}
static void cb_theme(void)
{
    uint32_t k, p, c = cbu.color == CB_REB ? CB_PAL[P_CIAN] : CB_COLORS[cbu.color & 7u];
    for (k = 0; k < 16u; k++) {
        cbu.ramp[k] = cb_rgb(c, k);
        cbu.rdim[k] = cb_rgb(c, k * 6u / 15u);
        for (p = 0; p < CB_NPAL; p++)
            cbu.pr[p][k] = cb_rgb(CB_PAL[p], k);
    }
    cbu.fg = cbu.ramp[15];
    cbu.mid = cb_rgb(c, 10);
    cbu.dim = cb_rgb(c, 5);
    cbu.bg = 0;
    ux.bg = ux.surf = 0;                 /* (los textos de gfx.c se mezclan con el fondo del lienzo) */
    ux.mono = 0;                         /* (el ajuste de Felucca de interfaz en grises, si quedó guardado en el FM-1,
                                          * pintaba los textos en gris y no en el color elegido) */
    cbu.dirty = 7;
}

static int cb_white_on(void)             /* suena una tecla blanca (el acordeón) */
{
    uint32_t k;
    for (k = 0; k < 27u; k++)
        if (CB_KB_WHITE[k] != 0xFF && ((cb_kb_lit >> k) & 1u))
            return 1;
    return 0;
}
/* el color de cada cosa: en REBELDE el suyo de la paleta, en los demás el elegido */
static uint32_t cb_base(uint32_t p) { return cbu.color == CB_REB ? CB_PAL[p] : CB_COLORS[cbu.color & 7u]; }
static const uint16_t *cb_rp(uint32_t p) { return cbu.color == CB_REB ? cbu.pr[p] : cbu.ramp; }

/* una pieza de CB_GFX en el lienzo (x, y: su esquina) */
static uint8_t cb_spr_over;              /* capas: los bordes tenues no tapan lo que ya está pintado */
static void cb_spr(int32_t x, int32_t y, uint32_t id, const uint16_t *ramp)
{
    const cb_spr_t *s = &CB_SPR[id];
    const uint8_t *d = CB_GFX + s->off;
    uint32_t w = s->w, h = s->h ? s->h : 256u, n = w * h, k = 0;
    while (k < n) {
        uint32_t b = *d++, run, v;
        if (b < 0x80u) {
            k += b + 1u;
            continue;
        }
        v = (b >> 3) & 15u;
        run = (b & 7u) + 1u;
        while (run-- && k < n) {
            int32_t px = x + (int32_t)(k % w), py = y + (int32_t)(k / w) + cv_oy;
            if ((uint32_t)px < cv_w && (uint32_t)py < cv_h) {
                uint16_t *q = &cv_px[(uint32_t)py * cv_w + (uint32_t)px];
                if (!cb_spr_over || v >= 8u || !*q)
                    *q = swap16(ramp[v]);
            }
            k++;
        }
    }
}
static void cb_text_c(int32_t cx, int32_t y, const aafont_t *f, const char *s, uint16_t fg)   /* centrado en cx */
{
    cv_text(cx - text_w(f, s) / 2, y, f, s, fg);
}
static void cb_num(char *b, int32_t v, const char *pre)   /* "pre" + v */
{
    char t[8];
    uint32_t n = 0, i = 0;
    int neg = v < 0;
    v = neg ? -v : v;
    do
        t[n++] = (char)('0' + v % 10);
    while ((v /= 10) && n < 7u);
    while (*pre)
        b[i++] = *pre++;
    if (neg)
        b[i++] = '-';
    while (n)
        b[i++] = t[--n];
    b[i] = 0;
}

/* --------------------------------------------------------- arranque --- */
static void cb_splash(void)
{
    cb_theme();
    lcd_fill(0, 0, 240, 240, 0);
    cv_begin(240, 120, 0);
    cb_spr(0, 0, SPR_LOGO_ARRANQUE_240, cbu.ramp);
    cv_blit(0, 0);
    cv_begin(240, 120, 0);
    cv_oy = -120;
    cb_spr(0, 0, SPR_LOGO_ARRANQUE_240, cbu.ramp);
    cv_oy = 0;
    cv_blit(0, 120);
}

/* ------------------------------------------------------------ entrada --- */
#if CUMBIA_LECTOR
/* el lector de pantalla: lo que dice arriba también va en texto. Una perilla que gira manda muchos mensajes con la
 * misma primera palabra ("REBAJADA 79%", "REBAJADA 80%"...): sale el último cuando se queda quieta (~120 ms) o cada
 * ~500 ms mientras gira; un mensaje distinto saca primero el que esperaba. */
static void cb_ann2(const char *m, const char *v)
{
    char t[64];
    uint32_t i = 0, k;
    if (!ann_on())
        return;
    while (*m && i < 40u)
        t[i++] = *m++;
    if (v) {
        t[i++] = ' ';
        while (*v && i < 62u)
            t[i++] = *v++;
    }
    t[i] = 0;
    if (ann.later_set) {
        for (k = 0; t[k] && t[k] != ' ' && t[k] == ann.later[k]; k++)
            ;
        if (!((t[k] == ' ' || !t[k]) && (ann.later[k] == ' ' || !ann.later[k]))) {   /* otra cosa: el que esperaba sale ya */
            ann.later_set = 0;
            ann_send(ANN_SAY, ann.later_flags, ann.later, 0);
        }
    }
    ann_later(t, ANN_NOW, 120u, fm1_ms);
}
#endif
static void cb_say2(const char *m, const char *v)   /* arriba, ~1.5 s: lo que se está moviendo y su valor */
{
#if CUMBIA_LECTOR
    cb_ann2(m, v);
#endif
    uint32_t i = 0;
    while (*m && i < 22u)
        cbu.msg[i++] = *m++;
    if (v) {
        cbu.msg[i++] = ' ';
        while (*v && i < 23u)
            cbu.msg[i++] = *v++;
    }
    cbu.msg[i] = 0;
    cbu.msg_t = 100;
    cbu.dirty |= 1;
}
static void cb_say(const char *m) { cb_say2(m, 0); }
static void cb_say_n(const char *m, int32_t v, const char *unit)
{
    char b[12];
    uint32_t i;
    cb_num(b, v, "");
    for (i = 0; b[i]; i++)
        ;
    while (*unit && i < 11u)
        b[i++] = *unit++;
    b[i] = 0;
    cb_say2(m, b);
}
static const char *const CB_MIX_NAMES[NPART] = {"ACORDEON", "BAJO", "PERCUSION", "GRITOS"};
static void cb_dice(void)
{
    cbu.songs++;
    cbu.dice = 10;
    cbu.dice_t = 0;
    cbu.dirty |= 4;
}
/* efectos push (los de Felucca, perform.c), mientras se mantiene el botón */
#define CB_LPF 0xFFu
#define CB_CUT 0xFEu
#define CB_NPUSH 5u
static const struct { uint8_t btn, pf, icon; const char *name; } CB_PUSH[CB_NPUSH] = {
    {B_SCL, CB_LPF, SPR_FX_AHOGADA, "AHOGADA"},         /* un pasabajos fijo: la música ahogada */
    {B_ENV, PF_TAPE, SPR_FX_FRENO, "FRENO"},            /* la tornamesa se apaga */
    {B_LFO, PF_R16, SPR_FX_REPETICION, "REPETICION"},   /* repite el último 16avo (un octavo no cabe en el búfer abajo de 81 BPM) */
    {B_EDIT, CB_CUT, SPR_FX_CORTE, "CORTE"},            /* bajo y percusión fuera; regresan en el siguiente tiempo */
    {B_ARP, PF_ETHR, SPR_FX_ECO_SONIDERO, "ECO A TODO"},   /* toda la mezcla al eco (sin subir el volumen) */
};
static const char *const CB_BAJO_NAMES[5] = {"DE LA CANCION", "TUMBAO", "DUB", "CAMINADO", "SALTADO"};

/* 1.2: las tomas. REC + PLAY graba desde el principio todo lo que pasa (teclas, gritos, efectos, perillas, la mezcla)
 * hasta PLAY; REC + blanca 1..4 la guarda (sin toma: la canción y las perillas), OCT- + blanca la carga y PLAY la
 * toca tal cual. Dos lugares (blancas 1 y 2); en el flash, cada uno en dos objetos de storage.c (dos de los cuatro lugares
 * de proyecto de Felucca: una toma larga no cabe en uno; guardar reemplaza lo que haya, también un proyecto de Felucca). Se escribe con la música parada (un borrado del flash calla el audio) */
#define CB_NTOMA 2u
#define CB_TK_MAGIC 0x32414D43u          /* "CMA2" */
#define CB_TK_MAGIC2 0x33414D43u         /* "CMA3": la segunda mitad */
enum { TF_KEY, TF_BPM, TF_REB, TF_REV, TF_ECO, TF_BB, TF_SEMI, TF_SENT, TF_BAJO, TF_MIX0, TF_MUTE = TF_MIX0 + NPART, TF_PUSH, TCB_NF };
typedef struct {
    uint32_t magic;
    cb_id_t id;
    uint8_t f[16];                       /* los controles al empezar (TCB_NF) */
    uint32_t n, len;                     /* eventos; el largo en t8 (0: solo la canción) */
    uint32_t ev[CB_TKN];
} cb_take_t;
#define CB_TK_HDR (sizeof(cb_take_t) - sizeof(uint32_t) * CB_TKN)   /* lo de antes de los eventos */
_Static_assert(sizeof(cb_take_t) - sizeof(uint32_t) * CB_TKN == 44u, "la toma: cabecera");
_Static_assert(sizeof(cb_take_t) <= 2u * 3840u - 4u, "la toma cabe en dos objetos de storage.c");
static cb_take_t cb_take __attribute__((section(".pool")));            /* la toma de ahora (grabada o cargada) */
static cb_take_t cb_slot[CB_NTOMA] __attribute__((section(".pool")));  /* los cuatro lugares (lo que hay en el flash) */
static uint8_t cb_slot_st[CB_NTOMA];     /* 0 vacío, 1 una toma, 2 un proyecto de Felucca (se reemplaza al guardar) */
static uint8_t cb_slot_pend;             /* bit d: escribir al parar */
static uint8_t cb_take_ok, cb_take_slot; /* hay toma; su lugar + 1 (0: nueva, sin guardar) */
static uint32_t cb_tk_cf[800] __attribute__((section(".pool")));      /* los controles que se graban */
static uint32_t cb_tk_ncf, cb_tk_fi;     /* .. cuántos; la toma que suena: el siguiente control */
static uint8_t cb_tk_last[16];
static uint8_t cb_tk_push;               /* los efectos push de la toma (bit k: CB_PUSH, bit 5 la cinta) */
static void cb_fields(uint8_t *v)
{
    uint32_t k;
    v[TF_KEY] = cbc.key;
    v[TF_BPM] = (uint8_t)(cbc.bpm + 20);
    v[TF_REB] = cbc.reb;
    v[TF_REV] = cbc.rev;
    v[TF_ECO] = cbc.eco;
    v[TF_BB] = cbc.bb;
    v[TF_SEMI] = cbc.semi;
    v[TF_SENT] = cbc.sent;
    v[TF_BAJO] = cbc.bajo;
    for (k = 0; k < NPART; k++)
        v[TF_MIX0 + k] = cb_mix[k];
    v[TF_MUTE] = (uint8_t)((cb_mute & 15u) | (cb_solo < NPART ? cb_solo : 4u) << 4);
    v[TF_PUSH] = 0;
    for (k = 0; k < CB_NPUSH; k++)
        v[TF_PUSH] |= (uint8_t)(cbu.push[k] << k);
    v[TF_PUSH] |= (uint8_t)(cbc.cinta << 5);
}
static void cb_field_set(uint32_t id, uint32_t v)
{
    switch (id) {
    case TF_KEY: cbc.key = (uint8_t)(v % 6u); cb_tn = CB_KEYS[cbc.key] - 3 + (int32_t)cbc.semi; break;
    case TF_BPM: cbc.bpm = (int8_t)((int32_t)(v > 40u ? 40u : v) - 20); break;
    case TF_REB: cbc.reb = (uint8_t)(v > 35u ? 35u : v); break;
    case TF_REV: cbc.rev = (uint8_t)(v > 20u ? 20u : v); cb_sends(); break;
    case TF_ECO: cbc.eco = (uint8_t)(v & 1u); cb_sends(); break;
    case TF_BB: cbc.bb = (uint8_t)(v & 1u); cb_levels(); break;
    case TF_SEMI: cbc.semi = (uint8_t)(v & 1u); cb_tn = CB_KEYS[cbc.key] - 3 + (int32_t)cbc.semi; break;
    case TF_SENT: cbc.sent = (uint8_t)(v > 10u ? 10u : v); break;
    case TF_BAJO: cbc.bajo = (uint8_t)(v > 4u ? 0u : v); break;
    case TF_MUTE: cb_mute = (uint8_t)(v & 15u); cb_solo = (uint8_t)((v >> 4) < NPART ? v >> 4 : 0xFFu); cb_levels(); break;
    case TF_PUSH: cb_tk_push = (uint8_t)v; break;
    default:
        if (id >= TF_MIX0 && id < TF_MIX0 + NPART) {
            cb_mix[id - TF_MIX0] = (uint8_t)(v > 127u ? 127u : v);
            cb_levels();
        }
    }
    cbu.dirty |= 7;
}
#if FELUCCA_FLASH
static int cb_obj_st(uint32_t obj, uint32_t magic, st_hdr_t *h)   /* -1 vacío, 1 nuestro (en st_buf), 0 otra cosa */
{
    if (st_current(obj, h) < 0)
        return -1;
    return h->len >= 4u && ((const uint32_t *)st_buf)[0] == magic;
}
#endif
static uint32_t cb_tk_bytes(const cb_take_t *t) { return (uint32_t)CB_TK_HDR + t->n * 4u; }
static void cb_slots_boot(void)
{
#if FELUCCA_FLASH
    uint32_t d;
    st_hdr_t h;
    if (!flash_ok)
        return;
    for (d = 0; d < CB_NTOMA; d++) {
        uint32_t o = OBJ_PROJECT0 + 2u * d, tot;
        int a = cb_obj_st(o, CB_TK_MAGIC, &h), b;
        cb_slot_st[d] = 0;
        memset(&cb_slot[d], 0, sizeof cb_slot[d]);
        if (a == 1 && h.len >= CB_TK_HDR)
            memcpy(&cb_slot[d], st_buf, h.len > 3840u ? 3840u : h.len);
        b = cb_obj_st(o + 1u, CB_TK_MAGIC2, &h);
        if (!a || !b) {
            cb_slot_st[d] = 2;                 /* un proyecto de Felucca */
            continue;
        }
        if (a != 1 || cb_slot[d].n > CB_TKN)
            continue;
        tot = cb_tk_bytes(&cb_slot[d]);
        if (tot > 3840u) {                     /* la segunda mitad */
            if (b != 1 || h.len != 4u + tot - 3840u)
                continue;
            memcpy((uint8_t *)&cb_slot[d] + 3840u, st_buf + 4, tot - 3840u);
        }
        cb_slot_st[d] = 1;
    }
#endif
}
static uint32_t cb_half[960] __attribute__((section(".pool")));   /* la segunda mitad, con su marca (al escribir) */
static void cb_slots_poll(void)          /* con la música parada */
{
    uint32_t d;
    if (!cb_slot_pend || song.playing)
        return;
#if FELUCCA_FLASH
    if (transport_busy())
        return;
    for (d = 0; d < CB_NTOMA; d++)
        if ((cb_slot_pend >> d) & 1u) {
            uint32_t tot = cb_tk_bytes(&cb_slot[d]), o = OBJ_PROJECT0 + 2u * d, rest = tot > 3840u ? tot - 3840u : 0u;
            cb_half[0] = CB_TK_MAGIC2;
            memcpy(&cb_half[1], (const uint8_t *)&cb_slot[d] + 3840u, rest);
            if (!flash_ok || st_save(o, &cb_slot[d], tot > 3840u ? 3840u : tot) || st_save(o + 1u, cb_half, 4u + rest))
                cb_say("NO SE PUDO GUARDAR");
        }
#else
    (void)d;
#endif
    cb_slot_pend = 0;
}
static void cb_take_rewind(void)         /* la toma desde el principio: la canción y los controles como empezaron */
{
    uint32_t k;
    if (!cb_take_ok)
        return;
    if (cb_take.id.seed && (cb_take.id.seed != cb_id.seed || cb_take.id.acc != cb_id.acc ||
                            cb_take.id.bajo != cb_id.bajo || cb_take.id.perc != cb_id.perc))
        cb_apply(&cb_take.id);
    for (k = 0; k < TCB_NF; k++)
        cb_field_set(k, cb_take.f[k]);
    cb_tk_fi = 0;
    cb_tk_ev = cb_take.ev;
    cb_tk_n = cb_take.n;
    cb_tk_play = cb_take.len != 0u;
}
static void cb_take_off(void)            /* fuera de la toma: la música libre */
{
    cb_tk_play = 0;
    cb_tk_push = 0;
    cb_take_ok = 0;
    cb_take_slot = 0;
}
static void cb_rec_start(void)           /* REC + PLAY */
{
    if (song.playing)
        seq_stop();
    if (cbu.fresh) {
        cb_next_seed ^= fm1_ticks();
        cb_new_seed();
        cb_dice();
    }
    cbu.fresh = 0;
    cb_take_off();                       /* (la toma de antes se reemplaza; la guardada sigue en su lugar) */
    cb_take.magic = CB_TK_MAGIC;
    cb_take.id = cb_id;
    memset(cb_take.f, 0, sizeof cb_take.f);
    cb_fields(cb_take.f);
    memcpy(cb_tk_last, cb_take.f, sizeof cb_tk_last);
    cb_tk_nkb = 0;
    cb_tk_ncf = 0;
    cb_tk_rec = 1;
    seq_start();
    cb_say("GRABANDO");
}
static void cb_rec_end(int keep)         /* PLAY (keep) o REC + PLAY otra vez (no) */
{
    uint32_t a = 0, b = 0, n = 0, len = cb_t8_now() + 1u;
    cb_tk_rec = 0;
    if (!keep) {
        cb_say("NO SE GRABO");
        return;
    }
    while ((a < cb_tk_nkb || b < cb_tk_ncf) && n < CB_TKN) {   /* las teclas y los controles, en orden */
        if (b >= cb_tk_ncf || (a < cb_tk_nkb && CB_TK_T(cb_tk_kb[a]) <= CB_TK_T(cb_tk_cf[b])))
            cb_take.ev[n++] = cb_tk_kb[a++];
        else
            cb_take.ev[n++] = cb_tk_cf[b++];
    }
    cb_take.n = n;
    cb_take.len = len;
    cb_take_ok = 1;
    cb_take_slot = 0;
    cb_take_rewind();
    cb_say("TOMA LISTA");
}
static void cb_tk_ui(void)               /* cada cuadro: grabar los controles que cambiaron, tocar los de la toma */
{
    uint8_t v[16];
    uint32_t k, now = cb_t8_now(), ph = cb_tk_rec && (fm1_ms / 300u) % 2u == 0u;
    if (ph != cbu.rec_blink) {           /* el punto rojo */
        cbu.rec_blink = (uint8_t)ph;
        cbu.dirty |= 1;
    }
    if (cb_tk_rec && song.playing) {
        cb_fields(v);
        for (k = 0; k < TCB_NF; k++)
            if (v[k] != cb_tk_last[k]) {
                cb_tk_last[k] = v[k];
                if (cb_tk_ncf < 800u && cb_tk_nkb + cb_tk_ncf < CB_TKN)
                    cb_tk_cf[cb_tk_ncf++] = now << 14 | 1u << 13 | k << 8 | v[k];
            }
        if (cb_tk_nkb + cb_tk_ncf >= CB_TKN || cb_tk_ncf >= 800u) {
            cb_rec_end(1);
            cb_say("MEMORIA LLENA");
        }
    }
    if (cb_tk_play && song.playing) {
        while (cb_tk_fi < cb_take.n && CB_TK_T(cb_take.ev[cb_tk_fi]) <= now) {
            uint32_t e = cb_take.ev[cb_tk_fi++];
            if (CB_TK_CTL(e))
                cb_field_set((e >> 8) & 31u, e & 255u);
        }
        if (now >= cb_take.len) {        /* se acabó la toma */
            seq_stop();
            cb_take_rewind();
            cb_say("FIN DE LA TOMA");
            cbu.dirty |= 7;
        }
    }
}
static void cb_save_to(uint32_t d)       /* REC + blanca d */
{
    char b[16];
    if (cb_tk_rec) {
        cb_say("PARA DE GRABAR PRIMERO");
        return;
    }
    if (cbu.fresh || !cb.seed) {
        cb_say("NO HAY CANCION");
        return;
    }
    if (!cb_take_ok) {                   /* sin toma: la canción y los controles como están */
        cb_take.magic = CB_TK_MAGIC;
        cb_take.id = cb_id;
        memset(cb_take.f, 0, sizeof cb_take.f);
        cb_fields(cb_take.f);
        cb_take.f[TF_PUSH] = 0;
        cb_take.n = 0;
        cb_take.len = 0;
    } else
        cb_take.id = cb_id;              /* (las partes que se volvieron a tirar encima) */
    memcpy(&cb_slot[d], &cb_take, cb_tk_bytes(&cb_take));
    cb_slot_st[d] = 1;
    cb_slot_pend |= (uint8_t)(1u << d);
    if (cb_take_ok)
        cb_take_slot = (uint8_t)(d + 1u);
    cb_num(b, (int32_t)d + 1, "EN EL ");
    cb_say2("GUARDADA", b);
}
static void cb_load_from(uint32_t d)     /* OCT- + blanca d */
{
    char b[16];
    uint32_t was = song.playing;
    if (cb_slot_st[d] != 1u) {
        cb_num(b, (int32_t)d + 1, "EL ");
        cb_say2(b, "ESTA VACIO");
        return;
    }
    if (cb_tk_rec)
        cb_rec_end(0);
    if (was)
        seq_stop();
    if (cb.seed) {
        cb_prev_id[cb_nprev % 8u] = cb_id;   /* (OCT- solo: regresa a la de antes) */
        cb_nprev++;
    }
    memcpy(&cb_take, &cb_slot[d], cb_tk_bytes(&cb_slot[d]));
    cb_take_ok = 1;
    cb_take_slot = (uint8_t)(d + 1u);
    cb_apply(&cb_take.id);
    cb_take_rewind();
    if (!cb_take.len) {                  /* solo la canción: queda libre */
        cb_tk_play = 0;
        cb_take_ok = 0;
    }
    cbu.fresh = 0;
    cbu.songs++;
    if (was)
        seq_start();
    cb_num(b, (int32_t)d + 1, cb_take.len ? "TOMA " : "CANCION ");
    cb_say(b);
    cbu.dirty |= 7;
}
static void cb_reroll(uint32_t part)     /* REC + FX / SCL / ENV: 0 acordeón, 1 bajo, 2 percusión */
{
    static const char *const N[3] = {"ACORDEON NUEVO", "BAJO NUEVO", "PERCUSION NUEVA"};
    cb_id_t id = cb_id;
    uint32_t r;
    if (cbu.fresh || !cb.seed || cb_reroll_req)
        return;
    cb_next_seed = cb_next_seed * 1103515245u + 12345u + (uint32_t)fm1_ms;
    r = cb_next_seed | 1u;
    if (part == 0u)
        id.acc = r;
    else if (part == 1u) {
        id.bajo = r;
        cbc.bajo = 0;                    /* (PRESETS fijo taparía el nuevo) */
    } else
        id.perc = r;
    cb_reroll_id = id;
    cb_reroll_req = 1;
    if (cb_take_ok)
        cb_take.id = id;                 /* (la toma sigue, con la parte nueva) */
    cb_say(N[part]);
    cbu.dirty |= 7;
}

static void cb_ui_input(void)
{
    uint32_t pressed = fm1_input_edges(0), held = fm1_in.buttons;
    int32_t e;
    (void)fm1_input_note_edges();        /* (el teclado lo lee seq.c keyboard_block) */
    fx_lowcut = 0;                       /* (SPEAKER EQ plano siempre: cumbia.c cumbia_tracks; una restauración del editor
                                          * vuelve a leer los ajustes de Felucca) */
#define CB_PR(b) ((pressed >> panel.btn[b]) & 1u)
#define CB_HELD(b) ((held >> panel.btn[b]) & 1u)
    if (cb_grito_falta) {
        cb_grito_falta = 0;
        if (!cbu.nosnd)
            cb_say("FALTAN LOS SONIDOS");
    }
    if (cbu.nosnd) {                     /* la pantalla de "faltan los sonidos": cualquier botón la quita (y no hace más) */
        if (pressed) {
            cbu.nosnd = 0;
            cbu.nosnd_skip = 1;
            cbu.dirty = 7;
        }
        return;
    }
    /* REC y OCT- mantenidos son modificadores: suelto sin otra tecla, el dado / la anterior (al soltar) */
    if (CB_PR(B_REC)) {
        cbu.mrec = 1;
        cbu.mused = 0;
    }
    if (CB_PR(B_OCTDN)) {
        cbu.moct = 1;
        cbu.mused = 0;
    }
    cb_kb_mod = (uint8_t)((cbu.mrec && CB_HELD(B_REC)) || (cbu.moct && CB_HELD(B_OCTDN)));
    {
        uint32_t pk = cb_kb_pick, d;
        if (pk)
            cb_kb_pick &= ~pk;
        pk &= 0x03u;                     /* las blancas 1 y 2 */
        for (d = 0; pk && d < CB_NTOMA; d++)
            if ((pk >> d) & 1u) {
                if (cbu.mrec && CB_HELD(B_REC))
                    cb_save_to(d);
                else if (cbu.moct && CB_HELD(B_OCTDN))
                    cb_load_from(d);
                cbu.mused = 1;
            }
    }
    if (cbu.mrec && CB_HELD(B_REC)) {
        static const uint8_t RB[3] = {B_FX, B_SCL, B_ENV};
        uint32_t i;
        for (i = 0; i < 3u; i++)
            if (CB_PR(RB[i])) {
                cb_reroll(i);
                cbu.mused = 1;
            }
        if (CB_PR(B_LFO))
            cbu.mused = 1;               /* (los gritos los tocas tú: no hay qué tirar) */
        if (CB_PR(B_PLAY)) {             /* grabar la toma desde el principio; otra vez, cancelar */
            cbu.mused = 1;
            if (cb_tk_rec) {
                cb_rec_end(0);
                seq_stop();
            } else
                cb_rec_start();
            cbu.dirty |= 7;
        }
    }
    if (cb_kb_mod)
        pressed &= ~((1u << panel.btn[B_PLAY]) | (1u << panel.btn[B_FX]) | (1u << panel.btn[B_SCL]) |
                     (1u << panel.btn[B_ENV]) | (1u << panel.btn[B_LFO]));
    if (CB_PR(B_PLAY)) {
        if (cb_tk_rec) {                 /* termina la toma */
            cb_rec_end(1);
            seq_stop();
        } else if (song.playing) {
            seq_stop();
            if (cb_take_ok)
                cb_take_rewind();        /* (la toma, lista otra vez desde el principio) */
        } else {
            if (cb_take_ok)
                cb_take_rewind();
            if (cbu.fresh) {             /* la primera: una al azar (el momento en que se apretó) */
                cb_next_seed ^= fm1_ticks();
                cb_new_seed();
                cb_dice();
            }
            cbu.fresh = 0;
            seq_start();
        }
        cbu.dirty |= 7;
    }
    {
    uint32_t rel_rec = cbu.mrec && !CB_HELD(B_REC), rel_oct = cbu.moct && !CB_HELD(B_OCTDN);
    if (rel_rec)
        cbu.mrec = 0;
    if (rel_oct)
        cbu.moct = 0;
    if (cbu.mused && (rel_rec || rel_oct)) {
        if (!cbu.mrec && !cbu.moct)
            cbu.mused = 0;
        rel_rec = rel_oct = 0;
    }
    if ((rel_rec || rel_oct) && cb_tk_rec) {
        cb_say("GRABANDO: PLAY TERMINA");
        rel_rec = rel_oct = 0;
    }
    if (rel_rec || rel_oct)
        cb_take_off();                   /* otra canción: fuera de la toma */
    if (rel_rec || rel_oct) {   /* el dado / la anterior: si suena, sigue sonando la nueva */
        if (rel_oct && cbu.songs > 1u)
            cbu.songs--;
        uint32_t was = song.playing;
        if (was)
            seq_stop();
        if (rel_rec) {
            cb_next_seed ^= fm1_ticks();
            cb_new_seed();
            cb_dice();
        } else
            cb_back_seed();
        cbu.fresh = 0;
        if (was)
            seq_start();
        cbu.dirty |= 7;
    }
    }
    perf_latch_on = 0;                   /* (los efectos push solo mientras se mantienen) */
    if (CB_PR(B_GLO)) {                  /* la mezcla; GLO de nuevo (o HOME), la pantalla principal */
        cbu.page ^= 1u;
        cb_say(cbu.page ? "MEZCLA" : "CANCION");
        cbu.dirty |= 3;
    }
    if (!cbu.page) {                     /* HOME: tocar cambia quién baila; mantener enseña qué hace cada botón */
        if (CB_PR(B_HOME)) {
            cbu.home_t = fm1_ms;
            cbu.home_arm = 1;
        }
        if (cbu.home_arm && CB_HELD(B_HOME) && !cbu.map && fm1_ms - cbu.home_t >= 350u) {
            cbu.map = 1;
            cbu.map_t = fm1_ms;
            cbu.map_pg = 0;
            cbu.dirty = 7;
        }
        if (cbu.home_arm && !CB_HELD(B_HOME)) {
            cbu.home_arm = 0;
            if (cbu.map) {
                cbu.map = 0;
                lcd_fill(0, 198, 240, 4, 0);
                cbu.dirty = 7;
            } else if (cbu.color == CB_REB)
                cb_say("EL REBELDE DEL ACORDEON");   /* (en REBELDE no hay cholombianos) */
            else {
                cbu.chola ^= 1u;
                cb_say(cbu.chola ? "LA CHOLOMBIANA" : "EL CHOLOMBIANO");
                cbu.dirty |= 3;
            }
        }
    } else if (CB_PR(B_HOME) && cbu.page) {
        cbu.page = 0;
        cbu.dirty |= 3;
    }
    {
        uint32_t k;
        for (k = 0; k < CB_NPUSH; k++) {
            uint8_t h = (uint8_t)((CB_HELD(CB_PUSH[k].btn) && !cb_kb_mod) || (cb_tk_play && song.playing && ((cb_tk_push >> k) & 1u)));
            if (cbu.page && k < 3u)
                h = 0;                   /* (en la mezcla, SCL ENV LFO callan pistas) */
            if (h == cbu.push[k])
                continue;
            cbu.push[k] = h;
            if (CB_PUSH[k].pf == CB_LPF)
                perf_k[0] = (int8_t)(h ? -80 : 0);
            else if (CB_PUSH[k].pf == CB_CUT) {
                cbc.corte = h ? 1u : (song.playing ? 2u : 0u);   /* al soltar: en el siguiente tiempo (cumbia_tick) */
                cb_levels();
            } else
                perf_press(CB_PUSH[k].pf, h);
            if (CB_PUSH[k].pf == PF_ETHR)        /* eco a todo: la repetición sube, el volumen no */
                song.g[G_DMIX] = (int16_t)(h ? 60 : 90);
            if (h)
                cb_say(CB_PUSH[k].name);
            cbu.dirty |= 2;
        }
    }
    if (cbu.page) {                      /* FX SCL ENV LFO: callar; con GLO mantenido, sola */
        static const uint8_t MB[NPART] = {B_FX, B_SCL, B_ENV, B_LFO};
        uint32_t i;
        for (i = 0; i < NPART; i++)
            if ((pressed >> panel.btn[MB[i]]) & 1u) {
                if (CB_HELD(B_GLO) && !CB_PR(B_GLO)) {
                    cb_solo = cb_solo == i ? 0xFFu : (uint8_t)i;
                    cb_say2(CB_MIX_NAMES[i], cb_solo == i ? "SOLA" : "CON TODAS");
                } else {
                    cb_mute ^= (uint8_t)(1u << i);
                    cb_say2(CB_MIX_NAMES[i], (cb_mute >> i) & 1u ? "CALLADA" : "SUENA");
                }
                cb_levels();
                cbu.dirty |= 1;
            }
    }
    if (!cbu.page && cbc.cinta != ((CB_HELD(B_FX) && !cb_kb_mod) || (cb_tk_play && song.playing && ((cb_tk_push >> 5) & 1u)))) {
        cbc.cinta = (uint8_t)((CB_HELD(B_FX) && !cb_kb_mod) || (cb_tk_play && song.playing && ((cb_tk_push >> 5) & 1u)));
        if (cbc.cinta)
            cb_say("CINTA PARA ATRAS");  /* (como los otros efectos push: su nombre arriba) */
        cbu.dirty |= 3;
    } else if (cbu.page && cbc.cinta) {
        cbc.cinta = 0;
        cbu.dirty |= 3;
    }
    if (CB_PR(B_SEQ)) {
        cbc.bb ^= 1u;
        cb_levels();
        cb_say(cbc.bb ? "BOOM BAP" : "CUMBIA");
        cbu.dirty |= 7;
    }
    if (CB_PR(B_SAVE)) {
        cbc.eco ^= 1u;
        cb_sends();
        cb_say(cbc.eco ? "ECO SI" : "ECO NO");
    }
    if (CB_PR(B_OCTUP)) {                /* medio tono arriba, como el último tramo de muchas cumbias */
        cbc.semi ^= 1u;
        cb_tn = CB_KEYS[cbc.key] - 3 + (int32_t)cbc.semi;
        cb_say(cbc.semi ? "MEDIO TONO ARRIBA" : "TONO NORMAL");
    }
    if (cbu.page) {
        static const uint8_t K[NPART] = {EN_K1, EN_K2, EN_K3, EN_K4};
        uint32_t i;
        for (i = 0; i < NPART; i++)
            if ((e = panel_enc(K[i])) != 0) {
                int32_t v = (int32_t)cb_mix[i] + e * 2;
                cb_mix[i] = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v);
                cb_levels();
                cb_say_n(CB_MIX_NAMES[i], (int32_t)cb_mix[i] * 100 / 127, "");
            }
    } else {
        if ((e = panel_enc(EN_K1)) != 0) {   /* a la izquierda se rebaja: la velocidad baja de 100 % a 65 % */
            int32_t v = (int32_t)cbc.reb - e;
            cbc.reb = (uint8_t)(v < 0 ? 0 : v > 35 ? 35 : v);
            cb_say_n("REBAJADA", 100 - (int32_t)cbc.reb, "%");
        }
        if ((e = panel_enc(EN_K2)) != 0) {
            int32_t v = (int32_t)cbc.rev + e;
            cbc.rev = (uint8_t)(v < 0 ? 0 : v > 20 ? 20 : v);
            cb_sends();
            cb_say_n("REVERB", cbc.rev * 5, "");
        }
        if ((e = panel_enc(EN_K3)) != 0) {
            int32_t v = cbc.bpm + e;
            cbc.bpm = (int8_t)(v < -20 ? -20 : v > 20 ? 20 : v);
            cb_say_n("TEMPO", (int32_t)cb_bpm_now(), " BPM");
        }
        if ((e = panel_enc(EN_K4)) != 0) {
            cbc.key = (uint8_t)(((int32_t)cbc.key + (e > 0 ? 1 : 5)) % 6);
            cb_tn = CB_KEYS[cbc.key] - 3 + (int32_t)cbc.semi;
            cb_say2("TONO", CB_KEY_NAMES[cbc.key]);
        }
    }
    if ((e = panel_enc(EN_ALGO)) != 0) {
        int32_t v = (int32_t)cbc.sent + e;
        cbc.sent = (uint8_t)(v < 0 ? 0 : v > 10 ? 10 : v);
        cb_say_n("SENTIMIENTO", cbc.sent, "");
    }
    if ((e = panel_enc(EN_PRESET)) != 0) {
        int32_t v = (int32_t)cbc.bajo + (e > 0 ? 1 : -1);
        cbc.bajo = (uint8_t)(v < 0 ? 0 : v > 4 ? 4 : v);
        cb_say2("BAJO", CB_BAJO_NAMES[cbc.bajo]);
    }
    if ((e = panel_enc(EN_SELECT)) != 0) {
        cbu.color = (uint8_t)(((int32_t)cbu.color + (e > 0 ? 1 : (int32_t)CB_NCOL - 1)) % (int32_t)CB_NCOL);
        cb_theme();
        if (cbu.color == CB_REB) cb_say("REBELDE"); else cb_say2("COLOR", CB_COLOR_NAMES[cbu.color]);
    }
    if (cb_done) {                       /* la canción terminó */
        cb_done = 0;
        seq_stop();
        cbu.dirty |= 7;
    }
#undef CB_PR
    cb_tk_ui();
    cb_slots_poll();
#undef CB_HELD
}

/* -------------------------------------------------------------- luces --- */
static void cb_ui_leds(void)
{
    uint8_t nl[FM1_NCOL] = {0}, nd[FM1_NCOL] = {0};
    static uint8_t ready;
    uint32_t k, lit = cb_kb_lit;
    if (fm1_led_anim_on())
        return;
    if (!ready) {
        led_pos_init();
        ready = 1;
    }
    for (k = 0; k < NB; k++)
        led_put(nd, panel.btn[k], 1);
    led_put(nl, panel.btn[B_SEQ], cbc.bb);
    led_put(nl, panel.btn[B_SAVE], cbc.eco);
    led_put(nl, panel.btn[B_OCTUP], cbc.semi);
    led_put(nl, panel.btn[B_GLO], cbu.page);
    led_put(nl, panel.btn[B_FX], cbc.cinta);
    for (k = 0; k < CB_NPUSH; k++)
        led_put(nl, panel.btn[CB_PUSH[k].btn], cbu.push[k]);
    if (cbu.page) {                      /* en la mezcla: encendidas las pistas que suenan */
        static const uint8_t MB[NPART] = {B_FX, B_SCL, B_ENV, B_LFO};
        for (k = 0; k < NPART; k++)
            led_put(nl, panel.btn[MB[k]], !((cb_mute >> k) & 1u) && (cb_solo >= NPART || cb_solo == k));
    }
    for (k = 0; k < 27u; k++) {
        led_put(nd, 14u + k, 1);
        if (cb_kb_mod)                   /* REC / OCT- mantenido: encendidas las blancas 1 y 2 con algo guardado */
            led_put(nl, 14u + k, CB_KB_WHITE[k] < CB_NTOMA && cb_slot_st[CB_KB_WHITE[k]] == 1u);
        else
            led_put(nl, 14u + k, (int)((lit >> k) & 1u));
    }
    if (cb_tk_rec && (fm1_ms / 300u) % 2u)   /* grabando: REC parpadea */
        led_put(nl, panel.btn[B_REC], 1);
    if (song.playing) {
        led_clear(nd, panel.btn[B_PLAY]);
        if (cb_step % 4u < 2u)           /* el verde late en cada tiempo */
            nl[LED_PLAY_GREEN >> 3] |= (uint8_t)(1u << (LED_PLAY_GREEN & 7u));
    }
    fm1_led_dim_level(0);
    for (k = 0; k < FM1_NCOL; k++) {
        fm1_led_dim[k] = (uint8_t)(nd[k] & ~nl[k]);
        fm1_led_breath[k] = 0;
        fm1_led_mid[k] = 0;
        fm1_led[k] = nl[k];
    }
}

/* -------------------------------------------------------------- dibujo --- */
static const uint8_t CB_ROLE_ICON[4] = {SPR_PAPEL_ACORDES, SPR_PAPEL_MELODIA, SPR_PAPEL_VOZ, SPR_PAPEL_FINAL};
static uint32_t cb_sec_of(uint32_t g)
{
    uint32_t i = 0;
    while (i + 1u < cb.nsec && cb.start[i + 1u] <= g)
        i++;
    return i;
}
static void cb_card(int32_t x, int32_t y, uint32_t icon, const char *val, int hot, uint32_t p)   /* icon SPR_N: "BPM" */
{
    cv_rrect(x, y, 57, 44, 6, cb_rgb(cb_base(p), hot ? 5u : 2u), 0);
    if (icon < SPR_N)
        cb_spr(x + 16, y + 2, icon, cb_rp(p));
    else
    {                                    /* "BPM" con el peso de los íconos: más grande y en negrita (dos pasadas) */
        cb_text_c(x + 28, y + 4, &AF_M, "BPM", cb_rp(p)[15]);
        cb_text_c(x + 29, y + 4, &AF_M, "BPM", cb_rp(p)[15]);
    }
    cb_text_c(x + 28, y + 26, &AF_S, val, 0xFFFF);        /* los valores en blanco: se leen en todos los colores */
}
static const char *const CB_ROLE_NAME[4] = {"INTRO", "ACORDEON", "PARA LA VOZ", "FINAL"};
static void cb_draw_head(void)
{
    char b[24];
    uint32_t i;
    cv_begin(240, 76, 0);
    cb_spr(6, 2, SPR_LOGO_ENCABEZADO_20PX, cb_rp(P_ROSA));
    if (cbu.msg_t > 0)                   /* lo que se está moviendo */
        cb_text_c(120, 3, &AF_M, cbu.msg, cb_rp(P_AMARILLO)[15]);
    else if (song.playing && cb.nsec)    /* la parte de la canción */
        cb_text_c(120, 3, &AF_M, CB_ROLE_NAME[cb.sec[cb_sec_of(cb_step)].role & 3u], cb_rp(P_AMARILLO)[10]);
    else {
        if (cb_take_ok && cb_take_slot)
            cb_num(b, cb_take_slot, "TOMA ");
        else if (cb_take_ok)
            memcpy(b, "TOMA NUEVA", 11);
        else
            cb_num(b, cbu.songs ? cbu.songs : 1, "CANCION ");
        cb_text_c(120, 3, &AF_M, b, cb_rp(P_AMARILLO)[10]);
    }
    if (cbc.eco)
        cb_spr(196, 2, SPR_GRITOS_16, cb_rp(P_NARANJA));
    if (cb_tk_rec && cbu.rec_blink)      /* grabando: el punto rojo parpadea (rojo en todos los colores) */
        cv_rrect(cbc.eco ? 182 : 198, 5, 11, 11, 5, cb_rgb(0xFF2A2A, 15), 0);
    if (song.playing)                    /* reproducción: un triángulo */
        for (i = 0; i < 12u; i++)
            cv_rect(218 + (int32_t)i, 4 + (int32_t)i / 2, 1, 12 - (int32_t)i, cb_rp(P_VERDE)[15]);
    else
        cv_rect(218, 5, 10, 10, cb_rp(P_VERDE)[5]);
    if (cbu.page) {                      /* la mezcla */
        static const uint8_t IC[NPART] = {SPR_N, SPR_N, SPR_N, SPR_GRITOS_24};
        static const char *const LB[NPART] = {"ACOR", "BAJO", "PERC", "VOZ"};
        for (i = 0; i < NPART; i++) {
            int32_t x = 3 + 59 * (int32_t)i;
            cb_num(b, (int32_t)cb_mix[i] * 100 / 127, "");
            if ((cb_mute >> i) & 1u)
                b[0] = 'M', b[1] = 0;
            else if (cb_solo == i)
                b[0] = 'S', b[1] = 0;
            cv_rrect(x, 28, 57, 44, 6, cb_rgb(cb_base(i), 2), 0);   /* (como las otras tarjetas) */
            (void)IC;
            cb_text_c(x + 28, 31, &AF_S, LB[i], cb_rp(i)[15]);
            cb_text_c(x + 28, 49, &AF_M, b, 0xFFFF);
        }
        cv_blit(0, 0);
        return;
    }
    cb_num(b, 100 - (int32_t)cbc.reb, "");
    for (i = 0; b[i]; i++)
        ;
    b[i++] = '%';
    b[i] = 0;
    cb_card(3, 28, SPR_FX_REBAJADA, b, cbc.reb != 0, P_ROSA);
    cb_num(b, cbc.rev * 5, "");
    cb_card(62, 28, SPR_FX_REVERB, b, 0, P_VERDE);
    cb_num(b, (int32_t)cb_bpm_now(), "");
    cb_card(121, 28, SPR_N, b, cbc.bpm != 0, P_AMARILLO);
    cb_card(180, 28, SPR_FX_TONO, CB_KEY_NAMES[cbc.key], 0, P_CIAN);
    cv_blit(0, 0);
}
static void cb_draw_panel(void)
{
    cv_begin(240, 122, 0);
    cb_spr(4, 33, SPR_ACORDEON_0 + cbu.card_l, cb_rp(P_NARANJA));
    if (cbu.rbl && !(cbc.bb && !cb_white_on())) {   /* el Rebelde del Acordeón: sus 4 capas (con el boom bap, el DJ, salvo si tocas) */
        static const uint8_t L[4] = {SPR_REBELDE_AC_0, SPR_REBELDE_FL_0, SPR_REBELDE_ZA_0, SPR_REBELDE_CU_0};
        static const uint8_t LP[4] = {P_ROSA, P_NARANJA, P_CIAN, P_CIAN};
        uint32_t k;
        cb_spr_over = 1;
        for (k = 0; k < 4u; k++)
            cb_spr(80, 3, L[k] + cbu.rbl_f, cbc.cinta ? cbu.rdim : cb_rp(LP[k]));
        cb_spr_over = 0;
    } else if (cbc.bb)
        cb_spr(78, 19, (cbu.color == CB_REB ? SPR_DJ_RASTAS_0 : SPR_DJ_0) + cbu.dancer % 4u, cb_rp(P_MORADO));   /* (84 x 90; en REBELDE, el de rastas) */
    else
        cb_spr(88, 13, (cbu.chola ? SPR_CHOLA_0 : SPR_BAILARIN_0) + cbu.dancer % 8u, cbc.cinta ? cbu.rdim : cb_rp(P_MORADO));
    cb_spr(164, 33, cbu.rkind + cbu.card_r, cb_rp(P_VERDE));
    {                                    /* los efectos push que suenan: sus íconos arriba a la izquierda */
        int32_t x = 8;
        uint32_t k;
        if (cbc.cinta) {
            cb_spr(x, 2, SPR_FX_CINTA_ATRAS, cbu.ramp);
            x += 28;
        }
        for (k = 0; k < CB_NPUSH; k++)
            if (cbu.push[k]) {
                cb_spr(x, 2, CB_PUSH[k].icon, cbu.ramp);
                x += 28;
            }
    }
    cv_blit(0, 76);
}
static void cb_draw_foot(void)
{
    uint32_t i, len = cb.nsec ? cb.start[cb.nsec] : 1u, x0 = 44, w = 192;
    uint32_t pos = song.playing ? cb_step : 0u;
    cv_begin(240, 38, 0);
    cb_spr(4, 3, SPR_DADO_0 + (cbu.dice ? 10u - cbu.dice : 0u), cb_rp(P_AMARILLO));
    for (i = 0; i < cb.nsec; i++) {
        uint32_t a = x0 + cb.start[i] * w / len, b = x0 + cb.start[i + 1u] * w / len;
        int cur = song.playing && cb_sec_of(pos) == i;
        cv_rect((int32_t)a + 1, 22, (int32_t)(b - a) - 2, 10, cur ? cbu.fg : cbu.dim);
        if (b - a >= 18u)
            cb_spr((int32_t)(a + b) / 2 - 8, 3, CB_ROLE_ICON[cb.sec[i].role & 3u], cur ? cbu.ramp : cbu.rdim);
    }
    if (song.playing)
        cv_rect((int32_t)(x0 + pos * w / len), 18, 2, 18, cbu.fg);
    cv_blit(0, 202);
}

/* lo que cambió con la música (los pasos, los golpes) */
static void cb_follow(void)
{
    uint32_t st = song.playing ? cb_step : 0u, hits = cb_hits, sec;
    uint8_t d, l, r, kind;
    cb_hits = 0;
    if (cbu.msg_t > 0 && !--cbu.msg_t)
        cbu.dirty |= 1;
    if (cbu.dice) {                      /* el dado rueda: un cuadro cada 3 refrescos */
        if (++cbu.dice_t >= 3u) {
            cbu.dice_t = 0;
            cbu.dice--;
            cbu.dirty |= 4;
        }
    }
    if (st != cbu.lstep) {
        if (!(st % 16u) || (st >> 4) != (cbu.lstep >> 4))
            cbu.dirty |= 4;
        if (cb.nsec && cb_sec_of(st) != cb_sec_of(cbu.lstep))
            cbu.dirty |= 1;
        cbu.lstep = st;
    }
    /* el bailarín: un cuadro por 16avo (al revés con la cinta, quieto si para); el DJ: uno por tiempo */
    d = cbu.dancer;
    if (song.playing && !cbu.push[1]) {  /* (con el freno se queda congelado) */
        static uint32_t last;
        if (st != last) {
            if (cbc.bb) {
                if (!(st % 4u))
                    d = (uint8_t)(d + 1u);
            } else
                d = (uint8_t)(cbc.cinta ? d + 7u : d + 1u);
            last = st;
        }
    }
    /* la tarjeta del acordeón: golpe con cada nota, acento en los acordes */
    l = cbu.card_l;
    if (cb_acc_hit) {
        l = cb_acc_hit >= 2u ? 2u : 1u;
        cb_acc_hit = 0;
        cbu.acc_t = 6;
    } else if (cbu.acc_t && !--cbu.acc_t)
        l = 0;
    /* la de la percusión: lo que manda en la sección; el micrófono con un grito */
    sec = cb_sec_of(st);
    if (cb_grito_on) {
        cb_grito_on = 0;
        cbu.grito_t = 90;
    }
    r = cbu.card_r;
    if (cbu.grito_t) {
        cbu.grito_t--;
        kind = SPR_MICRO_0;
        r = cbu.grito_t > 60u ? (cbu.grito_t / 6u % 2u ? 2u : 1u) : 0u;
    } else {
        uint32_t p = cb.nsec ? cb.sec[sec].perc : PC_NADA;
        uint32_t tim = hits & (1u << 11 | 1u << 12 | 1u << 13), gua = hits & (1u << 7 | 1u << 8 | 1u << 5 | 1u << 6),
                 con = hits & 3u, tam = hits & (1u << 9 | 1u << 10);
        kind = !song.playing || p == PC_NADA ? SPR_BAJO_0 : p == PC_GUIRO || p == PC_CAMPANA ? SPR_GUACHARACA_0
                                                                                            : SPR_CONGAS_0;
        if (cbc.bb)
            kind = SPR_CONGAS_0;
        if (tim)
            kind = SPR_TIMBAL_0;
        if (kind != cbu.rkind)
            r = 0;
        if (kind == SPR_GUACHARACA_0) {
            if (gua)
                r = (uint8_t)((r + 1u) % 4u);
        } else if (kind == SPR_BAJO_0)
            r = song.playing ? (uint8_t)(st / 4u % 2u ? 1u : 0u) : 0u;
        else if (con || tam || tim)
            r = tam || tim ? 2u : 1u;
        else if (st % 2u)
            r = 0;
    }
    {                                    /* el Rebelde: mientras suena una blanca, y un rato después de soltar */
        uint32_t white = (uint32_t)cb_white_on(), on, f;
        if (white)
            cbu.rbl_t = fm1_ms;
        on = white || (cbu.rbl && fm1_ms - cbu.rbl_t < 700u) || (cbu.color == CB_REB && !cbc.bb);   /* (en REBELDE, siempre él) */
        f = song.playing ? d % 8u                          /* con la canción, a sus pasos */
            : white || fm1_ms - cbu.rbl_t < 700u ? fm1_ms / 150u % 8u   /* tocando sin canción, a su ritmo */
            : cbu.rbl_f;                                   /* parado: quieto, como los cholombianos */
        if (on != cbu.rbl || (on && f != cbu.rbl_f))
            cbu.dirty |= 2;
        cbu.rbl = (uint8_t)on;
        cbu.rbl_f = (uint8_t)f;
    }
    if (d != cbu.dancer || l != cbu.card_l || r != cbu.card_r || kind != cbu.rkind)
        cbu.dirty |= 2;
    cbu.dancer = d;
    cbu.card_l = l;
    cbu.card_r = r;
    cbu.rkind = kind;
}
static void cb_draw_loading(void)        /* mientras el instalador escribe los samples: toda la pantalla */
{
    static const char *const PARTE[3] = {"PERCUSION", "GRITOS", "MAS GRITOS"};
    uint32_t sl = cb_load_slot < 3u ? cb_load_slot : 2u, f = cb_load_off > 512u ? cb_load_off - 512u : 0u, pct, w;
    char b[24];
    if (f > 81408u)
        f = 81408u;
    pct = (sl * 81408u + f) * 100u / (3u * 81408u);   /* las tres ranuras (~80 KB cada una), de corrido */
    cv_begin(240, 76, 0);
    cb_spr(6, 2, SPR_LOGO_ENCABEZADO_20PX, cb_rp(P_ROSA));
    cb_text_c(120, 30, &AF_M, "CARGANDO SONIDOS", cbu.fg);
    cb_num(b, (int32_t)sl + 1, "");
    {
        uint32_t i = 0, j;
        const char *q = PARTE[sl];
        char t[32];
        while (*q)
            t[i++] = *q++;
        t[i++] = ' ';
        for (j = 0; b[j]; j++)
            t[i++] = b[j];
        memcpy(t + i, " DE 3", 6);
        cb_text_c(120, 54, &AF_S, t, cbu.mid);
    }
    cv_blit(0, 0);
    cv_begin(240, 122, 0);               /* el bailarín baila mientras carga */
    cb_spr(88, 13, SPR_BAILARIN_0 + (fm1_ms / 125u) % 8u, cb_rp(P_MORADO));
    cv_blit(0, 76);
    cv_begin(240, 42, 0);
    w = pct * 172u / 100u;
    cv_rrect(14, 6, 176, 14, 5, cbu.dim, 0);
    cv_rect(16, 8, (int32_t)(w > 172u ? 172u : w), 10, cbu.fg);
    cb_num(b, (int32_t)pct, "");
    {
        uint32_t i = 0;
        while (b[i])
            i++;
        b[i++] = '%';
        b[i] = 0;
    }
    cb_text_c(212, 4, &AF_S, b, cbu.fg);
    cb_text_c(120, 26, &AF_S, "NO DESCONECTES EL FM-1", cbu.mid);
    cv_blit(0, 198);
}
static void cb_draw_nosnd(void)          /* faltan los sonidos: que no crean que CUMBIA suena así (español e inglés) */
{
    cv_begin(240, 76, 0);
    cb_spr(6, 2, SPR_LOGO_ENCABEZADO_20PX, cb_rp(P_ROSA));
    cb_text_c(120, 28, &AF_M, "FALTAN LOS SONIDOS", cbu.fg);
    cb_text_c(120, 52, &AF_S, "SOUNDS ARE MISSING", cbu.mid);
    cv_blit(0, 0);
    cv_begin(240, 122, 0);
    cb_spr(88, 2, SPR_BAILARIN_0 + 3u, cbu.rdim);   /* (el cuadro con los dos pies) */
    cb_text_c(120, 104, &AF_S, "INSTALALOS EN / INSTALL THEM AT", cbu.mid);
    cv_blit(0, 76);
    cv_begin(240, 42, 0);
    cb_text_c(120, 0, &AF_M, "POCKETCUMBIA.COM", cbu.fg);
    cb_text_c(120, 24, &AF_S, "CUALQUIER BOTON / ANY BUTTON", cbu.mid);
    cv_blit(0, 198);
}
/* HOME mantenido: qué hace cada botón, en el orden del panel */
typedef struct { const char *b; uint16_t spr; const char *w; } cb_map_t;
static void cb_map_row(int32_t y, const cb_map_t *m)   /* 6 botones repartidos según lo ancho de sus palabras */
{
    int32_t w[6], tot = 0, gap, x;
    uint32_t i;
    for (i = 0; i < 6u; i++) {
        int32_t a = text_w(&AF_S, m[i].w), c = text_w(&AF_S, m[i].b);
        w[i] = a > c ? a : c;
        if (m[i].spr < SPR_N && (int32_t)CB_SPR[m[i].spr].w > w[i])
            w[i] = CB_SPR[m[i].spr].w;
        tot += w[i];
    }
    gap = (240 - tot) / 7;
    uint32_t stag = gap < 6;             /* si no caben juntas, una sí y una no un renglón abajo */
    if (stag) {
        tot = 0;
        for (i = 0; i < 6u; i++) {
            int32_t c = text_w(&AF_S, m[i].b), s2 = m[i].spr < SPR_N ? (int32_t)CB_SPR[m[i].spr].w : 0;
            w[i] = c > s2 ? c : s2;
            if (w[i] < 24)
                w[i] = 24;
            tot += w[i];
        }
        gap = (240 - tot) / 7;
    }
    x = gap + (240 - tot - gap * 7) / 2;
    for (i = 0; i < 6u; i++) {
        int32_t cx = x + w[i] / 2;
        cb_text_c(cx, y, &AF_S, m[i].b, cbu.mid);
        if (m[i].spr < SPR_N)
            cb_spr(cx - (int32_t)CB_SPR[m[i].spr].w / 2, y + 17 + (24 - (int32_t)CB_SPR[m[i].spr].h) / 2, m[i].spr, cbu.ramp);
        else if (m[i].w[0] == 'T')       /* TOCA: el triángulo */
            for (int32_t k = 0; k < 10; k++)
                cv_rect(cx - 4 + k, y + 24 + k / 2, 1, 10 - k, cbu.fg);
        cb_text_c(cx, y + 44 + (stag && (i & 1u) ? 14 : 0), &AF_S, m[i].w, cbu.fg);
        x += w[i] + gap;
    }
}
/* HOME mantenido: qué hace cada botón, en el orden del panel */
static void cb_map_dots(uint32_t pg);
static void cb_draw_map(void)
{
    static const cb_map_t TOP[6] = {
        {"FX", SPR_FX_CINTA_ATRAS, "CINTA"}, {"SCL", SPR_FX_AHOGADA, "AHOGA"}, {"ENV", SPR_FX_FRENO, "FRENO"},
        {"LFO", SPR_FX_REPETICION, "REPITE"}, {"EDIT", SPR_FX_CORTE, "CORTE"}, {"GLO", SPR_N, "MEZCLA"}};
    static const cb_map_t BOT[6] = {
        {"HOME", SPR_N, "BAILE"}, {"SAVE", SPR_GRITOS_24, "ECO"}, {"ARP", SPR_FX_ECO_SONIDERO, "ECO+"},
        {"SEQ", SPR_FX_BOOM_BAP, "BOOM"}, {"PLAY", SPR_N, "TOCA"}, {"REC", SPR_DADO_0, "DADO"}};
    cv_begin(240, 120, 0);
    cb_text_c(120, 3, &AF_M, "QUE HACE CADA BOTON", cbu.fg);
    cb_text_c(120, 22, &AF_S, "EFECTOS: MANTENER", cbu.dim);
    cb_map_row(40, TOP);
    cv_rect(10, 118, 220, 1, cbu.dim);
    cv_blit(0, 0);
    cv_begin(240, 120, 0);
    cb_map_row(8, BOT);
    cv_rect(10, 76, 220, 1, cbu.dim);
    cb_text_c(120, 82, &AF_S, "OCT-  LA ANTERIOR    OCT+  MEDIO TONO", cbu.mid);
    cb_text_c(120, 98, &AF_S, "TECLAS NEGRAS: GRITOS", cbu.mid);
    cb_map_dots(0);
    cv_blit(0, 120);
}
static void cb_map_dots(uint32_t pg)     /* las dos páginas del mapa: abajo, la que se ve */
{
    cv_rect(112, 113, 6, 3, pg == 0u ? cbu.fg : cbu.dim);
    cv_rect(122, 113, 6, 3, pg == 1u ? cbu.fg : cbu.dim);
}
static void cb_draw_map2(void)           /* 1.2: la segunda página, las combinaciones */
{
    static const char *const L[7][2] = {
        {"REC + FX", "OTRO ACORDEON"}, {"REC + SCL", "OTRO BAJO"}, {"REC + ENV", "OTRA PERCUSION"},
        {"REC + PLAY", "GRABA LA TOMA"}, {"PLAY", "LA TERMINA"},
        {"REC + BLANCA 1-2", "GUARDA"}, {"OCT- + BLANCA 1-2", "CARGA"}};
    uint32_t i;
    cv_begin(240, 120, 0);
    cb_text_c(120, 3, &AF_M, "COMBINACIONES", cbu.fg);
    cb_text_c(120, 22, &AF_S, "MANTENER REC U OCT- Y TOCAR", cbu.dim);
    for (i = 0; i < 4u; i++) {
        cv_text(10, 44 + (int32_t)i * 19, &AF_S, L[i][0], cbu.fg);
        cv_text(134, 44 + (int32_t)i * 19, &AF_S, L[i][1], cbu.mid);
    }
    cv_blit(0, 0);
    cv_begin(240, 120, 0);
    for (i = 4; i < 7u; i++) {
        cv_text(10, (int32_t)(i - 4u) * 19, &AF_S, L[i][0], cbu.fg);
        cv_text(134, (int32_t)(i - 4u) * 19, &AF_S, L[i][1], cbu.mid);
    }
    cv_rect(10, 62, 220, 1, cbu.dim);
    cb_text_c(120, 72, &AF_S, "LA TOMA SE GUARDA AL PARAR", cbu.mid);
    cb_map_dots(1);
    cv_blit(0, 120);
}
#if CUMBIA_LECTOR
/* el lector de pantalla, una vez por cuadro: lo que cambia sin mensaje (tocar / parar, la parte de la canción, la
 * canción nueva) y, cuando la app lo pide, toda la pantalla */
static uint32_t cb_cat(char *b, uint32_t n, uint32_t cap, const char *q)
{
    while (*q && n < cap - 1u)
        b[n++] = *q++;
    return n;
}
static void cb_lector(void)
{
    static uint8_t was_on, playing, sec = 0xFF;
    static uint32_t songs;
    char b[160];
    uint32_t n = 0, s;
    if (!ann_on()) {
        if (cb_keys_out) {               /* la app se fue: las teclas que marcaba, sueltas */
            uint32_t k;
            cb_keys_out = 0;
            for (k = 0; k < 27u; k++)
                if ((cb_kb_lit >> k) & 1u)
                    midi_out_event(0x08u | 0x80u << 8 | (53u + k) << 16);
        }
        was_on = 0;
        ann_tick(fm1_ms);
        return;
    }
    cb_keys_out = 1;
    if (!was_on) {                       /* alguien empieza a leer: lo de ahora es lo que ya hay */
        was_on = 1;
        playing = song.playing;
        songs = cbu.songs;
        sec = 0xFF;
    }
    if (song.playing != playing) {
        playing = song.playing;
        cb_ann2(playing ? "PLAY" : "STOP", 0);   /* (por la cola: no tapa un mensaje que espera, como GRABANDO) */
        sec = 0xFF;
    }
    s = song.playing && cb.nsec ? cb.sec[cb_sec_of(cb_step)].role & 3u : 0xFFu;
    if (s != sec) {
        if (s != 0xFFu && sec != 0xFFu)
            cb_ann2(CB_ROLE_NAME[s], 0);
        sec = (uint8_t)s;
    }
    if (cb_grito_say) {                  /* el grito que tocaste: su nombre (solo en la app; arriba sigue la parte) */
        static const char *const GR[CB_NVOZ] = {"WEPA", "CUMBIA", "OPA", "A BAILAR", "DESDE MONTERREY", "WEWEAA",
                                                "PA GOZAR", "AVE", "ESCUCHEN ESTO", "ES TU MUSICA", "OH OH OH"};
        uint32_t g = cb_grito_say - 1u;
        cb_grito_say = 0;
        if (g < CB_NVOZ)
            cb_ann2(GR[g], 0);
    }
    if (cbu.songs != songs) {
        songs = cbu.songs;
        cb_num(b, songs ? (int32_t)songs : 1, "CANCION ");
        cb_ann2(b, 0);
    }
    if (ann_where()) {                   /* toda la pantalla: lo de arriba, las 4 tarjetas, el modo */
#define CB_ADD(x) (n = cb_cat(b, n, sizeof b, (x)))
        char v[16];
        uint32_t i;
        CB_ADD(song.playing ? "PLAY. " : "STOP. ");
        if (song.playing && cb.nsec)
            CB_ADD(CB_ROLE_NAME[cb.sec[cb_sec_of(cb_step)].role & 3u]);
        else if (cb_take_ok && cb_take_slot)
            cb_num(v, cb_take_slot, "TOMA "), CB_ADD(v);
        else if (cb_take_ok)
            CB_ADD("TOMA NUEVA");
        else
            cb_num(v, cbu.songs ? (int32_t)cbu.songs : 1, "CANCION "), CB_ADD(v);
        if (cbu.page) {
            for (i = 0; i < NPART; i++) {
                CB_ADD(". ");
                CB_ADD(CB_MIX_NAMES[i]);
                CB_ADD(" ");
                if ((cb_mute >> i) & 1u)
                    CB_ADD("CALLADA");
                else if (cb_solo == i)
                    CB_ADD("SOLA");
                else
                    cb_num(v, (int32_t)cb_mix[i] * 100 / 127, ""), CB_ADD(v);
            }
        } else {
            cb_num(v, 100 - (int32_t)cbc.reb, ". REBAJADA "), CB_ADD(v), CB_ADD("%");
            cb_num(v, cbc.rev * 5, ". REVERB "), CB_ADD(v);
            cb_num(v, (int32_t)cb_bpm_now(), ". TEMPO "), CB_ADD(v), CB_ADD(" BPM");
            CB_ADD(". TONO "), CB_ADD(CB_KEY_NAMES[cbc.key]);
        }
        CB_ADD(cbu.color == CB_REB ? ". REBELDE" : ". COLOR "), CB_ADD(cbu.color == CB_REB ? "" : CB_COLOR_NAMES[cbu.color]);
        if (cbc.bb)
            CB_ADD(". BOOM BAP");
        if (cb_tk_rec)
            CB_ADD(". GRABANDO");
#undef CB_ADD
        b[n] = 0;
        if (ann.later_set) {             /* lo que esperaba sale antes */
            ann.later_set = 0;
            ann_send(ANN_SAY, ann.later_flags, ann.later, 0);
        }
        ann_say(b, 0, ANN_NOW);
    }
    ann_tick(fm1_ms);
}
#endif
static void cb_ui_draw(void)
{
    static uint32_t last_off = 0xFFFFFFFFu, last_fr;
    if (cb_loading) {
        if (cb_loading == 2u || fm1_ms - cb_load_ms > 5000u)
            cb_loading = 0, cbu.dirty = 7;
        else {
            if (cb_load_off != last_off || fm1_ms / 125u != last_fr) {   /* el avance, y el bailarín */
                last_off = cb_load_off;
                last_fr = fm1_ms / 125u;
                cb_draw_loading();
            }
            return;
        }
    }
    if (!cbu.nosnd_skip && (!cb_kit || !cb_voz) && fm1_ms > 3000u) {   /* (3 s: el instalador empieza a cargarlos) */
        if (!cbu.nosnd) {
            cbu.nosnd = 1;
            cb_draw_nosnd();
        }
        return;
    }
    if (cbu.nosnd) {                     /* llegaron (el instalador): de vuelta a la pantalla */
        cbu.nosnd = 0;
        cbu.dirty = 7;
    }
    if (cbu.map) {
        uint8_t pg = (uint8_t)((fm1_ms - cbu.map_t) / 4000u % 2u);
        if (pg != cbu.map_pg) {
            cbu.map_pg = pg;
            cbu.dirty = 7;
        }
        if (cbu.dirty) {
            if (cbu.map_pg)
                cb_draw_map2();
            else
                cb_draw_map();
        }
        cbu.dirty = 0;
        return;
    }
    static uint32_t last_reb = 0xFF;
    if (cbc.reb != last_reb) {
        last_reb = cbc.reb;
        cbu.dirty |= 1;
    }
    cb_follow();
    if (cbu.dirty & 1u)
        cb_draw_head();
    if (cbu.dirty & 2u)
        cb_draw_panel();
    if (cbu.dirty & 4u)
        cb_draw_foot();
    cbu.dirty = 0;
}
static void cb_ui_boot(void)             /* main.c, antes del ciclo: la primera canción y la pantalla entera */
{
    cbu.fresh = 1;
    cbu.songs = 0;
    {
        cb_id_t id = {1u + (fm1_ticks() & 0xFFFFu), 0, 0, 0};
        cb_apply(&id);
    }
    cb_slots_boot();
    cb_tn = CB_KEYS[cbc.key] - 3;
    cb_theme();
    lcd_fill(0, 0, 240, 240, 0);
    lcd_fill(0, 198, 240, 4, 0);
    cbu.dirty = 7;
}
