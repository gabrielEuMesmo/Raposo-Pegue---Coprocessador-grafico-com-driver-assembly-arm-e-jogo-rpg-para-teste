/* ============================================================================
 * menu_final.h - Tela de derrota ("VOCE MORREU") e vitoria ("VOCE VENCEU...")
 * ============================================================================ */
#ifndef MENU_FINAL_H
#define MENU_FINAL_H

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#include "entrada.h"
#include "mapa.h"       /* shadow_valido */
#include "graficos.h"
#include "entidades.h"  /* FIM_MORTE, FIM_VITORIA */
#define MFIM_SPR_DIGITO_0   SPR_TEXTO_BASE  /* reutiliza slots 21..30 */

#define MENU_FINAL_INICIO 0
#define MENU_FINAL_SAIR   1

/* ---------------- Tiles (mesmos IDs do menu.h) ---------------- */
enum {
    MFIM_TILE_AZUL    = 145,
    MFIM_TILE_BORDA_0 = 146     /* borda0..borda8 -> 146..154 */
};

static const int mfim_borda_pos[3][3] = {
    {1, 6, 4},
    {7, 0, 5},
    {2, 8, 3}
};

/* ---------------- Letras e digitos ---------------- */
typedef struct { char c; int arquivo; } MfimGlifo;

static const MfimGlifo mfim_letras[] = {
    {'A',  0}, {'C',  3}, {'D',  5}, {'E',  6}, {'F',  7},
    {'G',  8}, {'I', 10}, {'L', 13}, {'M', 14}, {'N', 15},
    {'O', 16}, {'P', 17}, {'R', 19}, {'S', 20}, {'T', 21},
    {'U', 22}, {'V', 23}
};
#define MFIM_N_LETRAS       ((int)(sizeof(mfim_letras) / sizeof(mfim_letras[0])))
#define MFIM_SPR_LETRA_0    32      /* slots 32..48 */

#define MFIM_ARQ_DIGITO_0   24      /* alfabetoBranco_24.png .. _33.png */

/* ---------------- Layout (em tiles de 8 px; tela = 40 x 30) ---------------- */
#define MFIM_CAIXA_COL       7
#define MFIM_CAIXA_LARG     26
#define MFIM_CAIXA_ALT       5
#define MFIM_LINHA_INICIO   13
#define MFIM_LINHA_SAIR     20

#define MFIM_AVANCO_TITULO  18
#define MFIM_AVANCO_TEXTO   16
#define MFIM_AVANCO_OPCAO   16

#define MFIM_POL_SETA        2
#define MFIM_COR_AMARELO  0xFC

/* Tempo de exibicao da tela de vitoria antes de voltar (~4 segundos a 60 FPS) */
#define MFIM_FRAMES_VITORIA 250

/* ---------------- Carga de recursos ---------------- */

static int mfim_carregar_recursos(void) {
    char caminho[256];
    char arq[48];
    int i;

    snprintf(caminho, sizeof(caminho), "%s/azul.png", DIR_TILES);
    if (carregar_tile_8x8_no_alpha(MFIM_TILE_AZUL, caminho) != 0) {
        fprintf(stderr, "ERRO: tile %s nao encontrado.\n", caminho);
        return -1;
    }

    for (i = 0; i < 9; i++) {
        snprintf(caminho, sizeof(caminho), "%s/borda%d.png", DIR_TILES, i);
        if (carregar_tile_8x8_no_alpha((uint32_t)(MFIM_TILE_BORDA_0 + i), caminho) != 0) {
            fprintf(stderr, "ERRO: tile %s nao encontrado.\n", caminho);
            return -1;
        }
    }

    for (i = 0; i < MFIM_N_LETRAS; i++) {
        snprintf(arq, sizeof(arq), "alfabetoBranco_%02d.png", mfim_letras[i].arquivo);
        if (carregar_sprite_seguro((uint32_t)(MFIM_SPR_LETRA_0 + i), arq, NULL) != 0)
            return -1;
    }

    for (i = 0; i < 10; i++) {
        snprintf(arq, sizeof(arq), "alfabetoBranco_%02d.png", MFIM_ARQ_DIGITO_0 + i);
        if (carregar_sprite_seguro((uint32_t)(MFIM_SPR_DIGITO_0 + i), arq, NULL) != 0)
            return -1;
    }

    return 0;
}

/* ---------------- Fundo, caixas e texto ---------------- */

static void mfim_desenhar_fundo(void) {
    int r, c;
    for (r = 0; r < VIEW_ROWS; r++)
        for (c = 0; c < VIEW_COLS; c++)
            enviar_tile_hardware(r, c, MFIM_TILE_AZUL);
}

static void mfim_desenhar_caixa(int col0, int lin0, int larg, int alt) {
    int r, c;
    for (r = 0; r < alt; r++) {
        int pr = (r == 0) ? 0 : ((r == alt - 1) ? 2 : 1);
        for (c = 0; c < larg; c++) {
            int pc = (c == 0) ? 0 : ((c == larg - 1) ? 2 : 1);
            enviar_tile_hardware(lin0 + r, col0 + c,
                                 (uint8_t)(MFIM_TILE_BORDA_0 + mfim_borda_pos[pr][pc]));
        }
    }
}

static int mfim_slot_glifo(char c) {
    int i;
    if (c >= '0' && c <= '9')
        return MFIM_SPR_DIGITO_0 + (c - '0');
    for (i = 0; i < MFIM_N_LETRAS; i++)
        if (mfim_letras[i].c == c)
            return MFIM_SPR_LETRA_0 + i;
    return -1;
}

static uint32_t mfim_texto(uint32_t camada, const char *txt, int x, int y, int avanco) {
    uint32_t n = 0;
    for (; *txt; txt++, x += avanco) {
        int slot = mfim_slot_glifo(*txt);
        if (slot < 0) continue;
        desenhar_sprite_tela(camada + n, (uint32_t)slot, x, y);
        n++;
    }
    return n;
}

static int mfim_x_centrado(const char *txt, int avanco) {
    int len = (int)strlen(txt);
    return (TELA_W - len * avanco) / 2;
}

static uint32_t mfim_texto_centrado(uint32_t camada, const char *txt, int y, int avanco) {
    return mfim_texto(camada, txt, mfim_x_centrado(txt, avanco), y, avanco);
}

static void mfim_trapezio(uint32_t camada,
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

static void mfim_desenhar_seta(int x, int cy) {
    mfim_trapezio(MFIM_POL_SETA + 0, x, x + 1,  cy - 7, x, x + 10, cy,     MFIM_COR_AMARELO);
    mfim_trapezio(MFIM_POL_SETA + 1, x, x + 10, cy,     x, x + 1,  cy + 7, MFIM_COR_AMARELO);
}

static void mfim_posicionar_seta(int sel) {
    int linha = (sel == MENU_FINAL_INICIO) ? MFIM_LINHA_INICIO : MFIM_LINHA_SAIR;
    int cy = linha * TILE_SIZE + (MFIM_CAIXA_ALT * TILE_SIZE) / 2;
    int x  = MFIM_CAIXA_COL * TILE_SIZE - 20;
    mfim_desenhar_seta(x, cy);
}

/* ---------------- Montagem das telas ---------------- */

static void mfim_montar_derrota(int pontuacao) {
    char buf_pontos[32];
    uint32_t cam = 0;
    int y_inicio = MFIM_LINHA_INICIO * TILE_SIZE + (MFIM_CAIXA_ALT * TILE_SIZE - TAM_SPRITE) / 2;
    int y_sair   = MFIM_LINHA_SAIR   * TILE_SIZE + (MFIM_CAIXA_ALT * TILE_SIZE - TAM_SPRITE) / 2;

    if (pontuacao < 0) pontuacao = 0;
    snprintf(buf_pontos, sizeof(buf_pontos), "PONTOS %d", pontuacao);

    cam += mfim_texto_centrado(cam, "VOCE MORREU", 24, MFIM_AVANCO_TITULO);
    cam += mfim_texto_centrado(cam, buf_pontos,    64, MFIM_AVANCO_TEXTO);

    mfim_desenhar_caixa(MFIM_CAIXA_COL, MFIM_LINHA_INICIO, MFIM_CAIXA_LARG, MFIM_CAIXA_ALT);
    mfim_desenhar_caixa(MFIM_CAIXA_COL, MFIM_LINHA_SAIR,   MFIM_CAIXA_LARG, MFIM_CAIXA_ALT);

    cam += mfim_texto_centrado(cam, "MENU INICIAL", y_inicio, MFIM_AVANCO_OPCAO);
    mfim_texto_centrado(cam, "SAIR", y_sair, MFIM_AVANCO_OPCAO);
}

static void mfim_montar_vitoria(int pontuacao) {
    char buf_pontos[32];
    uint32_t cam = 0;

    if (pontuacao < 0) pontuacao = 0;
    snprintf(buf_pontos, sizeof(buf_pontos), "PONTOS %d", pontuacao);

    cam += mfim_texto_centrado(cam, "VOCE VENCEU",    24, MFIM_AVANCO_TITULO);
    cam += mfim_texto_centrado(cam, "O DESAFIO",      50, MFIM_AVANCO_TITULO);
    cam += mfim_texto_centrado(cam, "PODE DESCANSAR", 94, MFIM_AVANCO_TEXTO);
    cam += mfim_texto_centrado(cam, "AGORA",         120, MFIM_AVANCO_TEXTO);
    mfim_texto_centrado(cam, buf_pontos,             176, MFIM_AVANCO_TEXTO);
}

/* ---------------- Laco do menu final ---------------- */
static int executar_menu_final(Entrada *in, int pontuacao, int motivo) {
    Snapshot s;
    int sel = MENU_FINAL_INICIO;
    int ant_w = 0, ant_s = 0, ant_j = 0;
    int resultado = MENU_FINAL_INICIO;
    int frame = 0;
    struct timespec req = {0, 16000000L};

    if (mfim_carregar_recursos() != 0) return MENU_FINAL_SAIR;

    limpar_sprites_dinamicos();
    esconder_espada3d();
    mfim_desenhar_fundo();

    if (motivo == FIM_VITORIA) {
        mfim_montar_vitoria(pontuacao);
    } else {
        mfim_montar_derrota(pontuacao);
        mfim_posicionar_seta(sel);
    }

    entrada_ler(in, &s);
    ant_w = s.w; ant_s = s.s; ant_j = s.j;

    for (;;) {
        entrada_ler(in, &s);

        if (s.sair) {
            resultado = MENU_FINAL_SAIR;
            break;
        }

        if (motivo == FIM_VITORIA) {
            if (++frame >= MFIM_FRAMES_VITORIA) {
                resultado = MENU_FINAL_INICIO;
                break;
            }
        } else {
            int mudou = 0;
            if (s.w && !ant_w && sel != MENU_FINAL_INICIO) { sel = MENU_FINAL_INICIO; mudou = 1; }
            if (s.s && !ant_s && sel != MENU_FINAL_SAIR)   { sel = MENU_FINAL_SAIR;   mudou = 1; }
            if (mudou) mfim_posicionar_seta(sel);

            if (s.clicks_espaco > 0 || (s.j && !ant_j)) {
                resultado = sel;
                break;
            }
        }

        ant_w = s.w; ant_s = s.s; ant_j = s.j;
        nanosleep(&req, NULL);
    }

    limpar_sprites_dinamicos();
    esconder_espada3d();
    shadow_valido = 0;
    return resultado;
}

#endif /* MENU_FINAL_H */