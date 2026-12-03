/* ============================================================================
 * menu.h - Menu inicial: "RAPOSO, PEGUE" / JOGAR / SAIR
 *
 * Recursos (colocar os PNGs 8x8 em DIR_TILES = ../imagens_bg):
 *   azul.png, borda0.png .. borda8.png
 * Letras: sprites alfabetoBranco_NN.png ja existentes em DIR_SPRITES.
 *
 * Uso no jogo.c (depois de entrada_iniciar e ANTES de reiniciar_jogo):
 *     if (executar_menu(&in) == MENU_SAIR) { ...encerrar...; return 0; }
 * ============================================================================ */
#ifndef MENU_H
#define MENU_H

#include <stdio.h>
#include <stdint.h>
#include <time.h>

#include "entrada.h"
#include "mapa.h"       /* shadow_valido */
#include "graficos.h"

#define MENU_JOGAR 0
#define MENU_SAIR  1

/* ---------------- Tiles novos (IDs livres: o TSX vai de 0 a 144) ---------- */
enum {
    MENU_TILE_AZUL    = 145,
    MENU_TILE_BORDA_0 = 146     /* borda0..borda8 -> 146..154 */
};

/* Qual borda vai em cada posicao da caixa 3x3 (linha, coluna):
 *   1 6 4   (canto sup. esq., topo, canto sup. dir.)
 *   7 0 5   (esquerda, miolo, direita)
 *   2 8 3   (canto inf. esq., base, canto inf. dir.)                         */
static const int menu_borda_pos[3][3] = {
    {1, 6, 4},
    {7, 0, 5},
    {2, 8, 3}
};

/* ---------------- Letras ----------------
 * arquivo = indice N de alfabetoBranco_NN.png.
 * A, E, G, I, J nao mudam entre as tabelas do projeto. O, R, S e U foram
 * deduzidos do fato de o seu 'P' ser o arquivo 17: se alguma letra sair
 * trocada na tela, corrija so o numero dela aqui.                           */
typedef struct { char c; int arquivo; } MenuLetra;

static const MenuLetra menu_letras[] = {
    {'A',  0}, {'E',  6}, {'G',  8}, {'I', 10}, {'J', 11},
    {'O', 16}, {'P', 17}, {'R', 19}, {'S', 20}, {'U', 22}
};
#define MENU_N_LETRAS      ((int)(sizeof(menu_letras) / sizeof(menu_letras[0])))
#define MENU_SPR_LETRA_0   32   /* slots 32..41 da ROM de sprites (livres) */

/* ---------------- Layout (em tiles de 8 px; tela = 40 x 30) ---------------- */
#define MENU_CAIXA_COL      13
#define MENU_CAIXA_LARG     14
#define MENU_CAIXA_ALT       6
#define MENU_LINHA_JOGAR    14
#define MENU_LINHA_SAIR     21

#define MENU_TITULO_Y       40
#define MENU_AVANCO_TITULO  18
#define MENU_AVANCO_OPCAO   16

/* Camadas de sprite do menu (o jogo limpa todas ao comecar) */
#define MENU_CAM_TITULO      0   /* 0..10  : "RAPOSO" + "PEGUE" */
#define MENU_CAM_JOGAR      11   /* 11..15 */
#define MENU_CAM_SAIR       16   /* 16..19 */

/* Camadas de poligono: 0,1 = virgula; 2,3 = triangulo seletor */
#define MENU_POL_VIRGULA     0
#define MENU_POL_SETA        2

#define MENU_COR_BRANCO   0xFF
#define MENU_COR_AMARELO  0xFC

/* ---------------- Carga de recursos ---------------- */

static int menu_carregar_recursos(void) {
    char caminho[256];
    char arq[40];
    int i;

    snprintf(caminho, sizeof(caminho), "%s/azul.png", DIR_TILES);
    if (carregar_tile_8x8_no_alpha(MENU_TILE_AZUL, caminho) != 0) {
        fprintf(stderr, "ERRO: tile %s nao encontrado.\n", caminho);
        return -1;
    }
    for (i = 0; i < 9; i++) {
        snprintf(caminho, sizeof(caminho), "%s/borda%d.png", DIR_TILES, i);
        if (carregar_tile_8x8_no_alpha((uint32_t)(MENU_TILE_BORDA_0 + i), caminho) != 0) {
            fprintf(stderr, "ERRO: tile %s nao encontrado.\n", caminho);
            return -1;
        }
    }
    for (i = 0; i < MENU_N_LETRAS; i++) {
        snprintf(arq, sizeof(arq), "alfabetoBranco_%02d.png", menu_letras[i].arquivo);
        if (carregar_sprite_seguro((uint32_t)(MENU_SPR_LETRA_0 + i), arq, NULL) != 0)
            return -1;
    }
    return 0;
}

/* ---------------- Fundo e caixas (tilemap) ---------------- */

static void menu_desenhar_fundo(void) {
    int r, c;
    for (r = 0; r < VIEW_ROWS; r++)
        for (c = 0; c < VIEW_COLS; c++)
            enviar_tile_hardware(r, c, MENU_TILE_AZUL);
}

static void menu_desenhar_caixa(int col0, int lin0, int larg, int alt) {
    int r, c;
    for (r = 0; r < alt; r++) {
        int pr = (r == 0) ? 0 : ((r == alt - 1) ? 2 : 1);
        for (c = 0; c < larg; c++) {
            int pc = (c == 0) ? 0 : ((c == larg - 1) ? 2 : 1);
            enviar_tile_hardware(lin0 + r, col0 + c,
                                 (uint8_t)(MENU_TILE_BORDA_0 + menu_borda_pos[pr][pc]));
        }
    }
}

/* ---------------- Texto (sprites 16x16) ---------------- */

static int menu_slot_letra(char c) {
    int i;
    for (i = 0; i < MENU_N_LETRAS; i++)
        if (menu_letras[i].c == c) return MENU_SPR_LETRA_0 + i;
    return -1;
}

/* Escreve txt a partir da camada dada; retorna quantas camadas usou.
 * Caracteres sem glifo (espaco) so avancam o cursor. */
static int menu_texto(uint32_t camada, const char *txt, int x, int y, int avanco) {
    int n = 0;
    for (; *txt; txt++, x += avanco) {
        int slot = menu_slot_letra(*txt);
        if (slot < 0) continue;
        desenhar_sprite_tela(camada + (uint32_t)n, (uint32_t)slot, x, y);
        n++;
    }
    return n;
}

/* ---------------- Poligonos: virgula e triangulo ----------------
 * O motor desenha trapezios com lados de cima e de baixo horizontais, entao
 * cada forma e montada com esse tipo de quadrilatero.                      */

static void menu_trapezio(uint32_t camada,
                          int xa0, int xa1, int ya,     /* aresta de cima  */
                          int xb0, int xb1, int yb,     /* aresta de baixo */
                          uint32_t cor) {
    Ponto p[4];
    p[0].x = xa0; p[0].y = ya;
    p[1].x = xa1; p[1].y = ya;
    p[2].x = xb1; p[2].y = yb;
    p[3].x = xb0; p[3].y = yb;
    enviar_poligono(camada, p, 1, cor);
}

/* Virgula: cabeca quadrada + cauda inclinada para a esquerda.
 * (x, y) = canto superior esquerdo do glifo ao lado. */
static void menu_desenhar_virgula(int x, int y) {
    menu_trapezio(MENU_POL_VIRGULA + 0, x, x + 5, y + 9,  x,     x + 5, y + 14, MENU_COR_BRANCO);
    menu_trapezio(MENU_POL_VIRGULA + 1, x, x + 5, y + 14, x - 3, x + 2, y + 20, MENU_COR_BRANCO);
}

/* Triangulo apontando para a direita, formado por duas metades
 * (cima e baixo), centrado verticalmente em cy. */
static void menu_desenhar_seta(int x, int cy) {
    menu_trapezio(MENU_POL_SETA + 0, x, x + 1,  cy - 7, x, x + 10, cy,     MENU_COR_AMARELO);
    menu_trapezio(MENU_POL_SETA + 1, x, x + 10, cy,     x, x + 1,  cy + 7, MENU_COR_AMARELO);
}

/* ---------------- Montagem da tela ---------------- */

static int menu_x_centrado(int n_glifos, int avanco) {
    return (TELA_W - n_glifos * avanco) / 2;
}

static void menu_desenhar_titulo(void) {
    /* "RAPOSO" + virgula + "PEGUE", centralizado como um bloco so */
    const int larg_virgula = 8, larg_espaco = 14;
    const int n1 = 6, n2 = 5;
    int total = n1 * MENU_AVANCO_TITULO + larg_virgula + larg_espaco
              + n2 * MENU_AVANCO_TITULO;
    int x0 = (TELA_W - total) / 2;
    int x_virg = x0 + n1 * MENU_AVANCO_TITULO;
    int x2 = x_virg + larg_virgula + larg_espaco;

    int usados = menu_texto(MENU_CAM_TITULO, "RAPOSO", x0, MENU_TITULO_Y, MENU_AVANCO_TITULO);
    menu_texto((uint32_t)(MENU_CAM_TITULO + usados), "PEGUE", x2, MENU_TITULO_Y, MENU_AVANCO_TITULO);
    menu_desenhar_virgula(x_virg, MENU_TITULO_Y);
}

static void menu_desenhar_opcoes(void) {
    int y_jogar = MENU_LINHA_JOGAR * TILE_SIZE + (MENU_CAIXA_ALT * TILE_SIZE - TAM_SPRITE) / 2;
    int y_sair  = MENU_LINHA_SAIR  * TILE_SIZE + (MENU_CAIXA_ALT * TILE_SIZE - TAM_SPRITE) / 2;

    menu_desenhar_caixa(MENU_CAIXA_COL, MENU_LINHA_JOGAR, MENU_CAIXA_LARG, MENU_CAIXA_ALT);
    menu_desenhar_caixa(MENU_CAIXA_COL, MENU_LINHA_SAIR,  MENU_CAIXA_LARG, MENU_CAIXA_ALT);

    menu_texto(MENU_CAM_JOGAR, "JOGAR", menu_x_centrado(5, MENU_AVANCO_OPCAO),
               y_jogar, MENU_AVANCO_OPCAO);
    menu_texto(MENU_CAM_SAIR,  "SAIR",  menu_x_centrado(4, MENU_AVANCO_OPCAO),
               y_sair,  MENU_AVANCO_OPCAO);
}

static void menu_posicionar_seta(int sel) {
    int linha = (sel == MENU_JOGAR) ? MENU_LINHA_JOGAR : MENU_LINHA_SAIR;
    int cy = linha * TILE_SIZE + (MENU_CAIXA_ALT * TILE_SIZE) / 2;
    int x  = MENU_CAIXA_COL * TILE_SIZE - 20;          /* a esquerda da caixa */
    menu_desenhar_seta(x, cy);
}

/* ---------------- Laco do menu ----------------
 * W / S         : move o triangulo
 * ESPACO / J / clique esquerdo : confirma
 * Q / ESC       : sai do programa
 * Retorna MENU_JOGAR ou MENU_SAIR. */
static int executar_menu(Entrada *in) {
    Snapshot s;
    int sel = MENU_JOGAR;
    int ant_w = 0, ant_s = 0, ant_j = 0;
    int resultado;
    struct timespec req = {0, 16000000L};

    if (menu_carregar_recursos() != 0) return MENU_SAIR;

    limpar_sprites_dinamicos();
    esconder_espada3d();                 /* apaga poligonos 0..9 */
    menu_desenhar_fundo();
    menu_desenhar_titulo();
    menu_desenhar_opcoes();
    menu_posicionar_seta(sel);

    entrada_ler(in, &s);                 /* descarta cliques antigos */
    ant_w = s.w; ant_s = s.s; ant_j = s.j;

    for (;;) {
        int mudou = 0;
        entrada_ler(in, &s);

        if (s.sair) { resultado = MENU_SAIR; break; }

        if (s.w && !ant_w && sel != MENU_JOGAR) { sel = MENU_JOGAR; mudou = 1; }
        if (s.s && !ant_s && sel != MENU_SAIR)  { sel = MENU_SAIR;  mudou = 1; }
        if (mudou) menu_posicionar_seta(sel);

        if (s.clicks_espaco > 0 || (s.j && !ant_j)) {
            resultado = sel;
            break;
        }

        ant_w = s.w; ant_s = s.s; ant_j = s.j;
        nanosleep(&req, NULL);
    }

    /* Limpa o menu; o tilemap sera redesenhado por inteiro pelo jogo */
    limpar_sprites_dinamicos();
    esconder_espada3d();
    shadow_valido = 0;
    return resultado;
}

#endif /* MENU_H */
