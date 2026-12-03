/* ============================================================================
 * jogo_tipos.h - Tipos de dados, constantes de jogabilidade e estruturas
 * ============================================================================ */
#ifndef JOGO_TIPOS_H
#define JOGO_TIPOS_H

#include <stdint.h>

#define MAX_MAPA_ROWS    64
#define MAX_MAPA_COLS    128

#define MAX_ARANHAS      20
#define MAX_BAUS         4
#define MAX_ITENS        6
#define MAX_PROJETEIS    8
#define PROJ_VIDA_FRAMES 45

#define MAX_VIDAS        6
#define VIDAS_INICIAIS   3
#define VEL_JOGADOR      2
#define INVULN_FRAMES    45

typedef enum {
    MAPA_LOBBY  = 0,
    MAPA_FASE1  = 1,
    MAPA_FASE3  = 2,
    MAPA_FASE2  = 3,
    MAPA_FINAL  = 4,
    TOTAL_MAPAS = 5
} MapaID;

typedef enum {
    ITEM_NENHUM   = 0,
    ITEM_CHAVE    = 1,
    ITEM_DIAMANTE = 2,
    ITEM_MOEDA    = 3
} TipoItem;

typedef enum {
    BAU_ESPADA = 1,
    BAU_VIDA   = 2
} TipoBau;

typedef struct {
    int x, y, w, h;
} Caixa;

typedef struct {
    int      ativo;
    int      x, y;
    int      hp;
    int      tipo_visual;
    int      dir_x, dir_y;
    int      timer_ia;
    int      stun_timer;
    TipoItem drop_item;
} Aranha;

typedef struct {
    int     ativo;
    int     aberto;
    int     x, y;
    TipoBau conteudo;
} Bau;

typedef struct {
    int      ativo;
    int      x, y;
    TipoItem tipo;
} ItemDrop;

typedef struct {
    int ativo;
    int x, y;   /* Posicao em subpixels (16 = 1 pixel) */
    int vx, vy; /* Velocidade em subpixels por frame */
    int aprimorado;
    int anim_tick;
} Projetil;

typedef struct {
    int      rows;
    int      cols;
    uint8_t  tiles[MAX_MAPA_ROWS][MAX_MAPA_COLS];
    int      inicializado;
    Aranha   aranhas[MAX_ARANHAS];
    Bau      baus[MAX_BAUS];
    ItemDrop itens[MAX_ITENS];
} EstadoMapa;

typedef struct {
    int x, y;
    int vidas;
    int invuln;

    int tem_chave;
    int tem_espada;
    int tem_diamante;
    int tem_cajado;
    int cajado_aprimorado;
    int moedas_coletadas;

    int portao_cima_aberto;
    int portao_esq_aberto;
    int portao_dir_aberto;
    int portao_final_aberto;

    int usando_cajado_visual;
    int anim_passo;
    int anim_cont;
    int flipx;
} Jogador;

#endif /* JOGO_TIPOS_H */