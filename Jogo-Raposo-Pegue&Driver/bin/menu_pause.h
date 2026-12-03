/* ============================================================================
 * menu_pause.h - Menu de pause: "PAUSE" / VOLTAR AO JOGO / MENU INICIAL
 *
 * Controles:
 *   W / S                         : alterna a opcao
 *   ESPACO / J / clique esquerdo  : confirma
 *   P                             : volta direto ao jogo
 *   Q / ESC                       : encerra o programa
 * ============================================================================ */
#ifndef MENU_PAUSE_H
#define MENU_PAUSE_H

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#include "entrada.h"
#include "mapa.h"       /* shadow_valido */
#include "graficos.h"

#define MENU_PAUSE_VOLTAR 0
#define MENU_PAUSE_INICIO 1
#define MENU_PAUSE_SAIR   2

/* ---------------- Tiles (mesmos IDs do menu.h) ---------------- */
enum {
    MPAU_TILE_AZUL    = 145,
    MPAU_TILE_BORDA_0 = 146     /* borda0..borda8 -> 146..154 */
};

static const int mpau_borda_pos[3][3] = {
    {1, 6, 4},
    {7, 0, 5},
    {2, 8, 3}
};

/* ---------------- Letras ---------------- */
typedef struct { char c; int arquivo; } MpauLetra;

static const MpauLetra mpau_letras[] = {
    {'A',  0}, {'C',  3}, {'E',  6}, {'G',  8},
    {'I', 10}, {'J', 11}, {'L', 13}, {'M', 14},
    {'N', 15}, {'O', 16}, {'P', 17}, {'R', 19},
    {'S', 20}, {'T', 21}, {'U', 22}, {'V', 23}
};
#define MPAU_N_LETRAS      ((int)(sizeof(mpau_letras) / sizeof(mpau_letras[0])))
#define MPAU_SPR_LETRA_0   32   /* slots 32..47 da ROM de sprites */

/* ---------------- Layout (em tiles de 8 px; tela = 40 x 30) ---------------- */
#define MPAU_CAIXA_COL      5   /* 30 tiles (240 px) comportam "VOLTAR AO JOGO" */
#define MPAU_CAIXA_LARG    30
#define MPAU_CAIXA_ALT      5
#define MPAU_LINHA_VOLTAR  12
#define MPAU_LINHA_INICIO  19

#define MPAU_TITULO_Y      34
#define MPAU_AVANCO_TITULO 18
#define MPAU_AVANCO_OPCAO  16

/* Camadas de sprite */
#define MPAU_CAM_TITULO     0   /* 0..4   : "PAUSE" */
#define MPAU_CAM_VOLTAR     5   /* 5..16  : "VOLTAR AO JOGO" */
#define MPAU_CAM_INICIO    17   /* 17..27 : "MENU INICIAL" */

/* Camada de poligono para a seta seletora */
#define MPAU_POL_SETA       2
#define MPAU_COR_AMARELO 0xFC

/* ---------------- Carga de recursos ---------------- */

static int mpau_carregar_recursos(void) {
    char caminho[256];
    char arq[40];
    int i;

    snprintf(caminho, sizeof(caminho), "%s/azul.png", DIR_TILES);
    if (carregar_tile_8x8_no_alpha(MPAU_TILE_AZUL, caminho) != 0) {
        fprintf(stderr, "ERRO: tile %s nao encontrado.\n", caminho);
        return -1;
    }
    for (i = 0; i < 9; i++) {
        snprintf(caminho, sizeof(caminho), "%s/borda%d.png", DIR_TILES, i);
        if (carregar_tile_8x8_no_alpha((uint32_t)(MPAU_TILE_BORDA_0 + i), caminho) != 0) {
            fprintf(stderr, "ERRO: tile %s nao encontrado.\n", caminho);
            return -1;
        }
    }
    for (i = 0; i < MPAU_N_LETRAS; i++) {
        snprintf(arq, sizeof(arq), "alfabetoBranco_%02d.png", mpau_letras[i].arquivo);
        if (carregar_sprite_seguro((uint32_t)(MPAU_SPR_LETRA_0 + i), arq, NULL) != 0)
            return -1;
    }
    return 0;
}

/* ---------------- Fundo, caixas e texto ---------------- */

static void mpau_desenhar_fundo(void) {
    int r, c;
    for (r = 0; r < VIEW_ROWS; r++)
        for (c = 0; c < VIEW_COLS; c++)
            enviar_tile_hardware(r, c, MPAU_TILE_AZUL);
}

static void mpau_desenhar_caixa(int col0, int lin0, int larg, int alt) {
    int r, c;
    for (r = 0; r < alt; r++) {
        int pr = (r == 0) ? 0 : ((r == alt - 1) ? 2 : 1);
        for (c = 0; c < larg; c++) {
            int pc = (c == 0) ? 0 : ((c == larg - 1) ? 2 : 1);
            enviar_tile_hardware(lin0 + r, col0 + c,
                                 (uint8_t)(MPAU_TILE_BORDA_0 + mpau_borda_pos[pr][pc]));
        }
    }
}

static int mpau_slot_letra(char c) {
    int i;
    for (i = 0; i < MPAU_N_LETRAS; i++)
        if (mpau_letras[i].c == c) return MPAU_SPR_LETRA_0 + i;
    return -1;
}

static int mpau_texto(uint32_t camada, const char *txt, int x, int y, int avanco) {
    int n = 0;
    for (; *txt; txt++, x += avanco) {
        int slot = mpau_slot_letra(*txt);
        if (slot < 0) continue;
        desenhar_sprite_tela(camada + (uint32_t)n, (uint32_t)slot, x, y);
        n++;
    }
    return n;
}

static int mpau_x_centrado(const char *txt, int avanco) {
    int len = (int)strlen(txt);
    return (TELA_W - len * avanco) / 2;
}

static void mpau_trapezio(uint32_t camada,
                          int xa0, int xa1, int ya,
                          int xb0, int xb1, int yb,
                          uint32_t cor) {
    Ponto p[4];
    p[0].x = xa0; p[0].y = ya;
    p[1].x = xa1; p[1].y = ya;
    p[2].x = xb1; p[2].y = yb;
    p[3].x = xb0; p[3].y = yb;
    enviar_poligono(camada, p, 1, cor);
}

static void mpau_desenhar_seta(int x, int cy) {
    mpau_trapezio(MPAU_POL_SETA + 0, x, x + 1,  cy - 7, x, x + 10, cy,     MPAU_COR_AMARELO);
    mpau_trapezio(MPAU_POL_SETA + 1, x, x + 10, cy,     x, x + 1,  cy + 7, MPAU_COR_AMARELO);
}

/* ---------------- Montagem da tela ---------------- */

static void mpau_desenhar_opcoes(void) {
    int y_voltar = MPAU_LINHA_VOLTAR * TILE_SIZE + (MPAU_CAIXA_ALT * TILE_SIZE - TAM_SPRITE) / 2;
    int y_inicio = MPAU_LINHA_INICIO * TILE_SIZE + (MPAU_CAIXA_ALT * TILE_SIZE - TAM_SPRITE) / 2;

    mpau_desenhar_caixa(MPAU_CAIXA_COL, MPAU_LINHA_VOLTAR, MPAU_CAIXA_LARG, MPAU_CAIXA_ALT);
    mpau_desenhar_caixa(MPAU_CAIXA_COL, MPAU_LINHA_INICIO, MPAU_CAIXA_LARG, MPAU_CAIXA_ALT);

    mpau_texto(MPAU_CAM_VOLTAR, "VOLTAR AO JOGO",
               mpau_x_centrado("VOLTAR AO JOGO", MPAU_AVANCO_OPCAO),
               y_voltar, MPAU_AVANCO_OPCAO);

    mpau_texto(MPAU_CAM_INICIO, "MENU INICIAL",
               mpau_x_centrado("MENU INICIAL", MPAU_AVANCO_OPCAO),
               y_inicio, MPAU_AVANCO_OPCAO);
}

static void mpau_posicionar_seta(int sel) {
    int linha = (sel == MENU_PAUSE_VOLTAR) ? MPAU_LINHA_VOLTAR : MPAU_LINHA_INICIO;
    int cy = linha * TILE_SIZE + (MPAU_CAIXA_ALT * TILE_SIZE) / 2;
    int x  = MPAU_CAIXA_COL * TILE_SIZE - 20;
    mpau_desenhar_seta(x, cy);
}

/* ---------------- Laco do menu de pause ---------------- */
static int executar_menu_pause(Entrada *in) {
    Snapshot s;
    int sel = MENU_PAUSE_VOLTAR;
    int ant_w = 0, ant_s = 0, ant_j = 0;
    int resultado;
    struct timespec req = {0, 16000000L};

    if (mpau_carregar_recursos() != 0) return MENU_PAUSE_VOLTAR;

    limpar_sprites_dinamicos();
    esconder_espada3d();
    mpau_desenhar_fundo();
    mpau_texto(MPAU_CAM_TITULO, "PAUSE",
               mpau_x_centrado("PAUSE", MPAU_AVANCO_TITULO),
               MPAU_TITULO_Y, MPAU_AVANCO_TITULO);
    mpau_desenhar_opcoes();
    mpau_posicionar_seta(sel);

    entrada_ler(in, &s);     /* descarta cliques acumulados antes do pause */
    ant_w = s.w; ant_s = s.s; ant_j = s.j;

    for (;;) {
        int mudou = 0;
        entrada_ler(in, &s);

        if (s.sair) { resultado = MENU_PAUSE_SAIR; break; }

        if (s.clicks_p > 0) {
            resultado = MENU_PAUSE_VOLTAR;
            break;
        }

        if (s.w && !ant_w && sel != MENU_PAUSE_VOLTAR) { sel = MENU_PAUSE_VOLTAR; mudou = 1; }
        if (s.s && !ant_s && sel != MENU_PAUSE_INICIO) { sel = MENU_PAUSE_INICIO; mudou = 1; }
        if (mudou) mpau_posicionar_seta(sel);

        if (s.clicks_espaco > 0 || (s.j && !ant_j)) {
            resultado = sel;
            break;
        }

        ant_w = s.w; ant_s = s.s; ant_j = s.j;
        nanosleep(&req, NULL);
    }

    limpar_sprites_dinamicos();
    esconder_espada3d();
    shadow_valido = 0;
    return resultado;
}

#endif /* MENU_PAUSE_H */