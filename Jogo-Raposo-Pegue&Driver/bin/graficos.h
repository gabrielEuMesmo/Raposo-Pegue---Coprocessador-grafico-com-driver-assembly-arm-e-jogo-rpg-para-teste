/* ============================================================================
 * graficos.h - Renderizacao de Sprites 2D, Tiles, Texto HUD e Poligonos 3D
 * ============================================================================ */
#ifndef GRAFICOS_H
#define GRAFICOS_H

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

#include "driver.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

/* Resolucao nativa VGA e dimensao padrao dos sprites */
#define TELA_W            320
#define TELA_H            240
#define TAM_SPRITE        16
#define DIR_SPRITES       "../imagens_sprite"
#define DIR_TILES         "../imagens_bg"
#define ARQ_TSX           "../tile_maps/tiles_sd_30_11.tsx"

/* Sprites de fonte (sprite_00.png = '0' .. sprite_35.png = 'Z') */
/* Sprites de fonte (sprite_00.png .. sprite_33.png) */
#define SPR_TEXTO_BASE        21
#define SPR_LETRA_P           31
#define TEXTO_ESPACO_CHAR     16

/* Camadas de hardware reservadas para texto HUD (45 .. 63 = 19 caracteres) */

#define MAX_SPRITES_PONTUACAO 8

/* IDs dos sprites carregados na ROM de sprites da FPGA (0..63) */
enum {
    SPR_JOG_PARADO   = 0,
    SPR_JOG_ANDANDO  = 1,
    SPR_ESP_PARADO   = 2,
    SPR_ESP_ANDANDO  = 3,
    SPR_CAJ_PARADO   = 4,
    SPR_CAJ_ANDANDO  = 5,
    SPR_GOLPE_ESPADA = 6,
    SPR_MIRA         = 7,
    SPR_MAGICA_0     = 8,
    SPR_MAGICA_1     = 9,
    SPR_ARANHA1_0    = 10,
    SPR_ARANHA1_1    = 11,
    SPR_ARANHA2_0    = 12,
    SPR_ARANHA2_1    = 13,
    SPR_BAU_FECHADO  = 14,
    SPR_BAU_ABERTO   = 15,
    SPR_CHAVE        = 16,
    SPR_DIAMANTE     = 17,
    SPR_MOEDA        = 18,
    SPR_CORACAO_HUD  = 19,
    SPR_ESQ_BAIXO_0  = 20,
    SPR_MESA         = 48,  /* mesa.png */
    SPR_GUARDA_SOL   = 49,  /* guarda sol.png */
    SPR_COCO         = 50,  /* agua de coco(2).png */
    SPR_ABO_BAIXO_0  = 51,  /* abobora0.png (frente frame 0)   */
    SPR_ABO_BAIXO_1  = 52,  /* abobora1.png (frente frame 1)   */
    SPR_ABO_DIR_0    = 53,  /* abobora2.png (direita frame 0)  */
    SPR_ABO_DIR_1    = 54,  /* abobora3.png (direita frame 1)  */
    SPR_ABO_ESQ_0    = 55,  /* abobora4.png (esquerda frame 0) */
    SPR_ABO_ESQ_1    = 56,  /* abobora5.png (esquerda frame 1) */
    SPR_ABO_CIMA_0   = 57,  /* abobora6.png (costas frame 0)   */
    SPR_ABO_CIMA_1   = 58,  /* abobora7.png (costas frame 1)   */
    SPR_ESQ_BAIXO_1  = 59,  /* esqueleto05.png */
    SPR_ESQ_LADO_0   = 60,  /* esqueleto06.png */
    SPR_ESQ_LADO_1   = 61,  /* esqueleto07.png */
    SPR_ESQ_CIMA_0   = 62,  /* esqueleto10.png */
    SPR_ESQ_CIMA_1   = 63   /* esqueleto11.png */
};


/* Alocacao das 64 camadas de hardware de sprites (0..63)
 * Prioridade: camada 0 fica no topo; camadas maiores ficam por baixo. */
enum {
    CAM_MIRA         = 0,   /* 0        (mira sempre no topo) */
    CAM_HUD_VIDA_0   = 1,   /* 1 .. 6   (ate 6 coracoes acima do player) */
    CAM_PONTUACAO_0  = 7,   /* 7 .. 14  (ate 8 caracteres de pontuacao) */
    CAM_GOLPE        = 15,  /* 15       */
    CAM_JOGADOR      = 16,  /* 16       (player abaixo do HUD) */
    CAM_PROJ_0       = 17,  /* 17 .. 24 (8 projeteis) */
    CAM_BAU_0        = 25,  /* 25 .. 28 (4 baus) */
    CAM_ITEM_0       = 29,  /* 29 .. 34 (6 itens) */
    CAM_PORTAO_0     = 35,  /* 35 .. 36 (sem uso) */
    CAM_ARANHA_0     = 37,   /* 37 .. 46 (ate 10 inimigos) */
    CAM_FINAL_COCO      = 61,  /* camada menor: desenha o coco por cima da mesa */
    CAM_FINAL_MESA      = 62,  /* mesa */
    CAM_FINAL_GUARDASOL = 63   /* guarda-sol ao lado da mesa */
};

/* Vertice 2D projetado para o motor de poligonos da FPGA */
typedef struct {
    int32_t x;
    int32_t y;
} Ponto;

/* ---------------- Utilitarios internos ---------------- */

static int clamp_graf(int v, int lo, int hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

/* ---------------- Conversao de cores e carga de ROM ---------------- */

static uint8_t converter_para_8bits(uint8_t r, uint8_t g, uint8_t b) {
    uint8_t cor_8bits = (uint8_t)((r & 0xE0) | ((g & 0xE0) >> 3) | ((b & 0xC0) >> 6));
    if (cor_8bits == 0x00) {
        return 0x01;
    }
    return cor_8bits;
}

static int carregar_sprite_png(uint32_t id_sprite, const char *caminho_arquivo) {
    if (id_sprite > 63) {
        fprintf(stderr, "Erro: A ROM suporta apenas os sprites 0 a 63.\n");
        return -1;
    }

    int largura, altura, canais;
    unsigned char *imagem = stbi_load(caminho_arquivo, &largura, &altura, &canais, 4);
    if (!imagem) {
        return -1;
    }

    if (largura != 16 || altura != 16) {
        fprintf(stderr, "Erro: O ficheiro %s tem %dx%d (Exigido: 16x16).\n",
                caminho_arquivo, largura, altura);
        stbi_image_free(imagem);
        return -1;
    }

    uint32_t offset_do_sprite = id_sprite * 256;
    int i;
    for (i = 0; i < 256; i++) {
        uint8_t r = imagem[(i * 4) + 0];
        uint8_t g = imagem[(i * 4) + 1];
        uint8_t b = imagem[(i * 4) + 2];
        uint8_t a = imagem[(i * 4) + 3];

        uint8_t pixel_8b = (a < 128) ? 0x00 : converter_para_8bits(r, g, b);
        enviar_escrita_mem((uint32_t)pixel_8b, offset_do_sprite + (uint32_t)i, MEM_DEST_SPRITE);
    }

    stbi_image_free(imagem);
    return 0;
}

static int carregar_tile_8x8_no_alpha(uint32_t id_tile, const char *caminho_arquivo) {
    if (id_tile > 255) {
        fprintf(stderr, "Erro: ID do tile fora dos limites (suportado 0 a 255).\n");
        return -1;
    }

    int largura, altura, canais;
    unsigned char *imagem = stbi_load(caminho_arquivo, &largura, &altura, &canais, 3);
    if (!imagem) {
        return -1;
    }

    if (largura != 8 || altura != 8) {
        fprintf(stderr, "Erro: O ficheiro %s tem %dx%d (Exigido: 8x8).\n",
                caminho_arquivo, largura, altura);
        stbi_image_free(imagem);
        return -1;
    }

    uint32_t offset_do_tile = id_tile * 64;
    int i;
    for (i = 0; i < 64; i++) {
        uint8_t r = imagem[(i * 3) + 0];
        uint8_t g = imagem[(i * 3) + 1];
        uint8_t b = imagem[(i * 3) + 2];

        uint8_t pixel_8b = converter_para_8bits(r, g, b);
        enviar_escrita_mem((uint32_t)pixel_8b, offset_do_tile + (uint32_t)i, MEM_DEST_TILE);
    }

    stbi_image_free(imagem);
    return 0;
}

static int carregar_tiles_do_tsx(const char *caminho_tsx) {
    FILE *fp = fopen(caminho_tsx, "r");
    if (!fp) fp = fopen("tiles_sd_27_10.tsx", "r");
    if (!fp) fp = fopen("../imagens_bg/tiles_sd_27_10.tsx", "r");

    if (!fp) {
        fprintf(stderr, "ERRO FATAL: Nao foi possivel encontrar o arquivo TSX (%s).\n", caminho_tsx);
        return -1;
    }

    char linha[512];
    int id_atual = -1;
    int carregados = 0;

    while (fgets(linha, sizeof(linha), fp)) {
        char *p_id = strstr(linha, "<tile id=\"");
        if (p_id) {
            id_atual = atoi(p_id + 10);
        }
        char *p_src = strstr(linha, "source=\"");
        if (p_src && id_atual >= 0) {
            p_src += 8;
            char *fim = strchr(p_src, '"');
            if (fim) {
                char orig[256];
                size_t len = (size_t)(fim - p_src);
                if (len >= sizeof(orig)) len = sizeof(orig) - 1;
                memcpy(orig, p_src, len);
                orig[len] = '\0';

                const char *nome = strrchr(orig, '/');
                nome = nome ? (nome + 1) : orig;

                char destino[256];
                int ok = 0;

                snprintf(destino, sizeof(destino), "%s/%s", DIR_TILES, nome);
                if (carregar_tile_8x8_no_alpha((uint32_t)id_atual, destino) == 0) ok = 1;

                if (!ok) {
                    snprintf(destino, sizeof(destino), "%s/tiles_sd_27_10/%s", DIR_TILES, nome);
                    if (carregar_tile_8x8_no_alpha((uint32_t)id_atual, destino) == 0) ok = 1;
                }

                if (!ok) {
                    snprintf(destino, sizeof(destino), "%s/portaoNew/%s", DIR_TILES, nome);
                    if (carregar_tile_8x8_no_alpha((uint32_t)id_atual, destino) == 0) ok = 1;
                }

                if (!ok) {
                    fprintf(stderr, "ERRO FATAL: Tile ID %d nao encontrado (%s).\n", id_atual, nome);
                    fclose(fp);
                    return -1;
                }
                carregados++;
            }
        }
    }
    fclose(fp);

    if (carregados == 0) {
        fprintf(stderr, "ERRO FATAL: Nenhum tile carregado a partir de %s.\n", caminho_tsx);
        return -1;
    }
    return 0;
}

static int carregar_sprite_seguro(uint32_t id, const char *arq_principal, const char *arq_fallback) {
    char caminho[256];
    snprintf(caminho, sizeof(caminho), "%s/%s", DIR_SPRITES, arq_principal);
    if (carregar_sprite_png(id, caminho) == 0) return 0;

    if (arq_fallback) {
        snprintf(caminho, sizeof(caminho), "%s/%s", DIR_SPRITES, arq_fallback);
        if (carregar_sprite_png(id, caminho) == 0) return 0;
    }

    fprintf(stderr, "ERRO FATAL: Sprite ID %u nao encontrado (%s/%s).\n",
            id, DIR_SPRITES, arq_principal);
    return -1;
}

static int carregar_todos_sprites(void) {
    int g;
    char arq[32];

    if (carregar_sprite_seguro(SPR_JOG_PARADO,   "personagem.png",            "personagem&espada0.png") != 0) return -1;
    if (carregar_sprite_seguro(SPR_JOG_ANDANDO,  "personagemAndando.png",     "personagem&espada1.png") != 0) return -1;
    if (carregar_sprite_seguro(SPR_ESP_PARADO,   "sprite_espadaAndando0.png", "personagem&espada0.png") != 0) return -1;
    if (carregar_sprite_seguro(SPR_ESP_ANDANDO,  "sprite_espadaAndando1.png", "personagem&espada1.png") != 0) return -1;
    if (carregar_sprite_seguro(SPR_CAJ_PARADO,   "sprite_cajado0.png",        "personagem.png") != 0)         return -1;
    if (carregar_sprite_seguro(SPR_CAJ_ANDANDO,  "sprite_cajado1.png",        "personagemAndando.png") != 0)  return -1;
    if (carregar_sprite_seguro(SPR_GOLPE_ESPADA, "bater.png",                 NULL) != 0)                     return -1;
    if (carregar_sprite_seguro(SPR_MIRA,         "mira.png",                  NULL) != 0)                     return -1;
    if (carregar_sprite_seguro(SPR_MAGICA_0,     "sprite_magica0.png",        "mira.png") != 0)               return -1;
    if (carregar_sprite_seguro(SPR_MAGICA_1,     "sprite_magica1.png",        "sprite_magica0.png") != 0)     return -1;
    if (carregar_sprite_seguro(SPR_ARANHA1_0,    "aranha1_0.png",             "aranha1.png") != 0)            return -1;
    if (carregar_sprite_seguro(SPR_ARANHA1_1,    "aranha1_1.png",             "aranha2.png") != 0)            return -1;
    if (carregar_sprite_seguro(SPR_ARANHA2_0,    "aranha2_0.png",             "aranha1_0.png") != 0)          return -1;
    if (carregar_sprite_seguro(SPR_ARANHA2_1,    "aranha2_1.png",             "aranha1_1.png") != 0)          return -1;
    if (carregar_sprite_seguro(SPR_BAU_FECHADO,  "bauFrente.png",             NULL) != 0)                     return -1;
    if (carregar_sprite_seguro(SPR_BAU_ABERTO,   "bauAberto.png",             "bauFrente.png") != 0)          return -1;
    if (carregar_sprite_seguro(SPR_CHAVE,        "chave.png",                 NULL) != 0)                     return -1;
    if (carregar_sprite_seguro(SPR_DIAMANTE,     "diamante.png",              "chave.png") != 0)              return -1;
    if (carregar_sprite_seguro(SPR_MOEDA,        "moeda.png",                 "chave.png") != 0)              return -1;
    if (carregar_sprite_seguro(SPR_CORACAO_HUD,  "coracao.png",               NULL) != 0)                     return -1;
    if (carregar_sprite_seguro(SPR_ESQ_BAIXO_0,  "esqueleto04.png",           NULL) != 0)                     return -1;
    if (carregar_sprite_seguro(SPR_ESQ_BAIXO_1,  "esqueleto05.png",           NULL) != 0)                     return -1;
    if (carregar_sprite_seguro(SPR_ESQ_LADO_0,   "esqueleto06.png",           NULL) != 0)                     return -1;
    if (carregar_sprite_seguro(SPR_ESQ_LADO_1,   "esqueleto07.png",           NULL) != 0)                     return -1;
    if (carregar_sprite_seguro(SPR_ESQ_CIMA_0,   "esqueleto10.png",           NULL) != 0)                     return -1;
    if (carregar_sprite_seguro(SPR_ESQ_CIMA_1,   "esqueleto11.png",           NULL) != 0)                     return -1;
    if (carregar_sprite_seguro(SPR_ABO_BAIXO_0,  "abobora0.png",              NULL) != 0)                     return -1;
    if (carregar_sprite_seguro(SPR_ABO_BAIXO_1,  "abobora1.png",              NULL) != 0)                     return -1;
    if (carregar_sprite_seguro(SPR_ABO_DIR_0,    "abobora2.png",              NULL) != 0)                     return -1;
    if (carregar_sprite_seguro(SPR_ABO_DIR_1,    "abobora3.png",              NULL) != 0)                     return -1;
    if (carregar_sprite_seguro(SPR_ABO_ESQ_0,    "abobora4.png",              NULL) != 0)                     return -1;
    if (carregar_sprite_seguro(SPR_ABO_ESQ_1,    "abobora5.png",              NULL) != 0)                     return -1;
    if (carregar_sprite_seguro(SPR_ABO_CIMA_0,   "abobora6.png",              NULL) != 0)                     return -1;
    if (carregar_sprite_seguro(SPR_ABO_CIMA_1,   "abobora7.png",              NULL) != 0)                     return -1;
    if (carregar_sprite_seguro(SPR_MESA,       "mesa.png",            NULL) != 0)               return -1;
    if (carregar_sprite_seguro(SPR_GUARDA_SOL, "guarda sol.png",      "guarda_sol.png") != 0)   return -1;
    if (carregar_sprite_seguro(SPR_COCO,       "agua de coco(2).png", "agua_de_coco.png") != 0) return -1;

/* Carrega apenas os digitos '0'..'9' nos slots 21..30 */
    for (g = 24; g < 34; g++) {
        snprintf(arq, sizeof(arq), "alfabetoBranco_%02d.png", g);
        if (carregar_sprite_seguro(SPR_TEXTO_BASE + (uint32_t)g - 24, arq, NULL) != 0) return -1;
    }

    /* Carrega apenas a letra 'P' (sprite_25.png) no slot 31 */
    if (carregar_sprite_seguro(SPR_LETRA_P, "alfabetoBranco_17.png", NULL) != 0) return -1;

    return 0;
}

/* ---------------- Controle de sprites 2D e Tilemap ---------------- */

static void esconder_sprite(uint32_t camada) {
    enviar_sprite_config(camada, 0, 0, 0);
}

static void limpar_sprites_dinamicos(void) {
    int i;
    for (i = 0; i < 64; i++) {
        esconder_sprite((uint32_t)i);
    }
}

static void desenhar_sprite_mundo(uint32_t camada, uint32_t id,
                                  int wx, int wy, int cam_x, int cam_y,
                                  uint32_t flipx, uint32_t flipy) {
    int sx = wx - cam_x;
    int sy = wy - cam_y;

    if (sx < -TAM_SPRITE || sx >= TELA_W || sy < -TAM_SPRITE || sy >= TELA_H) {
        esconder_sprite(camada);
        return;
    }

    sx = clamp_graf(sx, 0, TELA_W - TAM_SPRITE);
    sy = clamp_graf(sy, 0, TELA_H - TAM_SPRITE);
    enviar_sprite_info(camada, id, (uint32_t)sx, (uint32_t)sy);
    enviar_sprite_config(camada, 1, flipx, flipy);
}

static void desenhar_sprite_tela(uint32_t camada, uint32_t id, int sx, int sy) {
    sx = clamp_graf(sx, 0, TELA_W - TAM_SPRITE);
    sy = clamp_graf(sy, 0, TELA_H - TAM_SPRITE);
    enviar_sprite_info(camada, id, (uint32_t)sx, (uint32_t)sy);
    enviar_sprite_config(camada, 1, 0, 0);
}

static void enviar_tile_hardware(int vr, int vc, uint8_t tid) {
    enviar_bg_info(0, 0, (uint32_t)vc, (uint32_t)vr, (uint32_t)tid);
}

/* ---------------- Texto HUD (glifos 16x16 em sprites) ---------------- */

static int proximo_glifo_utf8(const char **p) {
    unsigned char c = (unsigned char)**p;
    if (c == 0) return -1;

    /* Caracteres acentuados em UTF-8 (prefixo 0xC3) */
    if (c == 0xC3 && (*p)[1] != '\0') {
        unsigned char c2 = (unsigned char)(*p)[1];
        (*p) += 2;
        if (c2 == 0x83 || c2 == 0xA3) return 1; /* Ã / ã -> sprite_01 */
        if (c2 == 0x87 || c2 == 0xA7) return 4; /* Ç / ç -> sprite_04 */
        return -1;
    }

    (*p) += 1;

    /* Digitos 0..9 -> sprite_24 .. sprite_33 */
    if (c >= '0' && c <= '9') {
        return 24 + (c - '0');
    }

    /* Normaliza minuscula para maiuscula */
    if (c >= 'a' && c <= 'z') {
        c = (unsigned char)(c - 'a' + 'A');
    }

    /* Letras 0..23 (A, [Ã=1], B, C, [Ç=4], D..J, L..V, Z) */
    switch (c) {
        case 'A': return 0;
        /* 1 = Ã */
        case 'B': return 2;
        case 'C': return 3;
        /* 4 = Ç */
        case 'D': return 5;
        case 'E': return 6;
        case 'F': return 7;
        case 'G': return 8;
        case 'H': return 9;
        case 'I': return 10;
        case 'J': return 11;
        case 'L': return 12;
        case 'M': return 13;
        case 'N': return 14;
        case 'O': return 15;
        case 'P': return 16;
        case 'Q': return 17;
        case 'R': return 18;
        case 'S': return 19;
        case 'T': return 20;
        case 'U': return 21;
        case 'V': return 22;
        case 'Z': return 23;
        default:  return -1;
    }
}

static void preparar_glifos_fala(const char *l1, const char *l2) {
    (void)l1;
    (void)l2;
}

static int contar_glifos_texto(const char *txt) {
    int n = 0;
    const char *p = txt;
    if (!p) return 0;
    while (*p) {
        if (proximo_glifo_utf8(&p) >= 0) n++;
    }
    return n;
}

static int escrever_texto_tela(uint32_t camada_ini, int max_camadas,
                               const char *txt, int x, int y, int espaco) {
    int usados = 0;
    int cx = x;
    const char *p = txt;
    if (!p || max_camadas <= 0) return 0;

    while (*p && usados < max_camadas) {
        int idx = proximo_glifo_utf8(&p);
        if (idx >= 0) {
            desenhar_sprite_tela(camada_ini + (uint32_t)usados,
                                 SPR_TEXTO_BASE + (uint32_t)idx, cx, y);
            usados++;
        }
        cx += espaco;
    }
    return usados;
}

/* ---------------- Inicializacao e encerramento do hardware ---------------- */

static int inicializar_hardware_graficos(void) {
    if (abrir_memoria() == NULL) {
        fprintf(stderr, "ERRO FATAL: Falha ao mapear /dev/mem.\n");
        return -1;
    }
    enviar_reset();
    limpar_sprites_dinamicos();

    if (carregar_tiles_do_tsx(ARQ_TSX) != 0) {
        fechar_memoria();
        return -1;
    }
    if (carregar_todos_sprites() != 0) {
        fechar_memoria();
        return -1;
    }
    return 0;
}

static void encerrar_hardware_graficos(void) {
    char caminho[256];
    int r, c, i;

    limpar_sprites_dinamicos();

    /* Esconde todos os poligonos ativos */
    for (i = 0; i < 10; i++) {
        enviar_pol_config((uint32_t)i, 0, 0, 0);
    }

    /* Garante que azul.png esteja no tile 145 e preenche os 30x40 tiles da tela */
    snprintf(caminho, sizeof(caminho), "%s/azul.png", DIR_TILES);
    if (carregar_tile_8x8_no_alpha(145, caminho) == 0) {
        for (r = 0; r < (TELA_H / 8); r++) {
            for (c = 0; c < (TELA_W / 8); c++) {
                enviar_tile_hardware(r, c, 145);
            }
        }
    }

    fechar_memoria();
}

/* ---------------- Motor de poligonos 3D em ponto fixo ---------------- */

static const int tab_seno[19] = {
    0, 22, 44, 66, 88, 108, 128, 147, 165, 181,
    196, 210, 222, 232, 241, 247, 252, 255, 256
};

static int seno_fx(int a) {
    int q, r;
    a %= 72;
    if (a < 0) a += 72;
    q = a / 18;
    r = a % 18;
    switch (q) {
        case 0:  return  tab_seno[r];
        case 1:  return  tab_seno[18 - r];
        case 2:  return -tab_seno[r];
        default: return -tab_seno[18 - r];
    }
}

static int semiplano(int32_t dx, int32_t dy) {
    if (dy < 0)            return 0;
    if (dy == 0 && dx > 0) return 1;
    if (dy > 0)            return 2;
    return 3;
}

static void ordenar_horario(Ponto v[4]) {
    int32_t sx = 0, sy = 0;
    int32_t dx[4], dy[4];
    int i, j;

    for (i = 0; i < 4; i++) { sx += v[i].x; sy += v[i].y; }
    for (i = 0; i < 4; i++) {
        dx[i] = 4 * v[i].x - sx;
        dy[i] = 4 * v[i].y - sy;
    }

    for (i = 1; i < 4; i++) {
        Ponto p = v[i];
        int32_t px = dx[i], py = dy[i];
        int hp = semiplano(px, py);
        j = i - 1;
        while (j >= 0) {
            int hj = semiplano(dx[j], dy[j]);
            int32_t cruz = dx[j] * py - dy[j] * px;
            if (hj > hp || (hj == hp && cruz < 0)) {
                v[j + 1]  = v[j];
                dx[j + 1] = dx[j];
                dy[j + 1] = dy[j];
                j--;
            } else {
                break;
            }
        }
        v[j + 1]  = p;
        dx[j + 1] = px;
        dy[j + 1] = py;
    }
}

static void enviar_poligono(uint32_t camada, const Ponto entrada[4],
                            uint32_t trapezio, uint32_t cor) {
    Ponto v[4];
    int i;
    for (i = 0; i < 4; i++) v[i] = entrada[i];
    ordenar_horario(v);
    for (i = 0; i < 4; i++)
        enviar_pol_info(camada, (uint32_t)i, (uint32_t)v[i].x, (uint32_t)v[i].y);
    enviar_pol_config(camada, 1, trapezio, cor);
}

static void cr_proj(int cx, int cy, int zs, int c, int s,
                    int x, int y, int z, Ponto *p) {
    int32_t xr = (x * c + z * s) / 256;
    p->x = cx + (xr * zs) / 256;
    p->y = cy + (y * zs) / 256;
}

static void desenhar_espada3d(int cx, int cy, int zs, int ang) {
    enum { N = 5, T = 4 };
    static const int face[N][4][2] = {
        {{ -4,-14},{  4,-14},{  1,-23},{ -1,-23}},
        {{ -4,-14},{  4,-14},{  4,  6},{ -4,  6}},
        {{-13,  6},{ 13,  6},{ 13, 10},{-13, 10}},
        {{ -2, 10},{  2, 10},{  2, 20},{ -2, 20}},
        {{ -3, 20},{  3, 20},{  5, 25},{ -5, 25}}
    };
    static const int aresta[N][4] = {
        { -4,-14, -1,-23}, { -4,-14, -4,  6}, {-13,  6,-13, 10},
        { -2, 10, -2, 20}, { -3, 20, -5, 25}
    };
    static const uint32_t cor_face[N] = {0xDB, 0xDB, 0xFC, 0x88, 0xFC};
    static const uint32_t cor_lado[N] = {0x6D, 0x6D, 0xB0, 0x48, 0xB0};

    int c = seno_fx(ang + 18);
    int s = seno_fx(ang);
    int i, k;
    Ponto p[4];

    for (i = 0; i < N; i++) {
        if (c == 0) {
            enviar_pol_config((uint32_t)i, 0, 0, 0);
            continue;
        }
        int z = (c > 0) ? T : -T;
        for (k = 0; k < 4; k++)
            cr_proj(cx, cy, zs, c, s, face[i][k][0], face[i][k][1], z, &p[k]);
        enviar_poligono((uint32_t)i, p, 1, cor_face[i]);
    }

    for (i = 0; i < N; i++) {
        uint32_t camada = (uint32_t)(N + i);
        if (s == 0) {
            enviar_pol_config(camada, 0, 0, 0);
            continue;
        }
        int sg = (s > 0) ? 1 : -1;
        int xa = sg * aresta[i][0], ya = aresta[i][1];
        int xb = sg * aresta[i][2], yb = aresta[i][3];

        cr_proj(cx, cy, zs, c, s, xa, ya,  T, &p[0]);
        cr_proj(cx, cy, zs, c, s, xa, ya, -T, &p[1]);
        cr_proj(cx, cy, zs, c, s, xb, yb, -T, &p[2]);
        cr_proj(cx, cy, zs, c, s, xb, yb,  T, &p[3]);
        enviar_poligono(camada, p, 1, cor_lado[i]);
    }
}

static void esconder_espada3d(void) {
    int i;
    for (i = 0; i < 10; i++)
        enviar_pol_config((uint32_t)i, 0, 0, 0);
}

static void desenhar_coracao3d(int cx, int cy, int zs, int ang) {
    enum { CR_N_FACES = 4, CR_N_PAREDES = 3, CR_T = 8 };
    static const int cr_face[CR_N_FACES][4][2] = {
        {{-14,-18},{ -5,-18},{  0,-12},{-20,-12}},
        {{  5,-18},{ 14,-18},{ 20,-12},{  0,-12}},
        {{-20,-12},{ 20,-12},{ 16,  2},{-16,  2}},
        {{-16,  2},{ 16,  2},{  2, 20},{ -2, 20}}
    };
    static const int cr_aresta[CR_N_PAREDES][4] = {
        {-14,-18,-20,-12},
        {-20,-12,-16,  2},
        {-16,  2, -2, 20}
    };

    int c = seno_fx(ang + 18);
    int s = seno_fx(ang);
    int i, k;
    Ponto p[4];

    for (i = 0; i < CR_N_FACES; i++) {
        if (c == 0) {
            enviar_pol_config((uint32_t)i, 0, 0, 0);
            continue;
        }
        int z = (c > 0) ? CR_T : -CR_T;
        for (k = 0; k < 4; k++)
            cr_proj(cx, cy, zs, c, s, cr_face[i][k][0], cr_face[i][k][1], z, &p[k]);
        enviar_poligono((uint32_t)i, p, 1, 0xE0);
    }

    for (i = 0; i < CR_N_PAREDES; i++) {
        if (s == 0) {
            enviar_pol_config((uint32_t)(4 + i), 0, 0, 0);
            continue;
        }
        int sg = (s > 0) ? -1 : 1;
        int xa = (sg < 0) ? cr_aresta[i][0] : -cr_aresta[i][0];
        int ya = cr_aresta[i][1];
        int xb = (sg < 0) ? cr_aresta[i][2] : -cr_aresta[i][2];
        int yb = cr_aresta[i][3];

        cr_proj(cx, cy, zs, c, s, xa, ya,  CR_T, &p[0]);
        cr_proj(cx, cy, zs, c, s, xa, ya, -CR_T, &p[1]);
        cr_proj(cx, cy, zs, c, s, xb, yb, -CR_T, &p[2]);
        cr_proj(cx, cy, zs, c, s, xb, yb,  CR_T, &p[3]);
        enviar_poligono((uint32_t)(4 + i), p, 1, 0xA0);
    }
}

static void esconder_coracao3d(void) {
    int i;
    for (i = 0; i < 7; i++)
        enviar_pol_config((uint32_t)i, 0, 0, 0);
}

static void dormir_frame_3d(void) {
    struct timespec req;
    req.tv_sec  = 0;
    req.tv_nsec = 16000000L;
    nanosleep(&req, NULL);
}

static void animar_espada_3d_rapida(void) {
    int frame, ang = 0;
    for (frame = 0; frame < 65; frame++) {
        desenhar_espada3d(TELA_W / 2, TELA_H / 2, 320, ang);
        ang = (ang + 2) % 72;
        dormir_frame_3d();
    }
    esconder_espada3d();
}

static void animar_coracao_3d(void) {
    int frame, ang = 0;
    for (frame = 0; frame < 75; frame++) {
        desenhar_coracao3d(TELA_W / 2, TELA_H / 2, 300, ang);
        ang = (ang + 1) % 72;
        dormir_frame_3d();
    }
    esconder_coracao3d();
}
static void desenhar_pontuacao_hud(int pontuacao) {
    char buf[16];
    int i, len;

    if (pontuacao < 0) pontuacao = 0;
    snprintf(buf, sizeof(buf), "P %d", pontuacao);

    len = (int)strlen(buf);
    if (len > MAX_SPRITES_PONTUACAO) {
        len = MAX_SPRITES_PONTUACAO;
    }

    /* Canto superior direito (tela 320px, margem de 4px da borda) */
    /* Canto superior esquerdo (abaixo dos coracoes de vida de 16px) */
    int x = 4;
    int y = 22;

    for (i = 0; i < MAX_SPRITES_PONTUACAO; i++) {
        uint32_t camada = CAM_PONTUACAO_0 + (uint32_t)i;
        if (i < len) {
            char c = buf[i];
            if (c >= '0' && c <= '9') {
                uint32_t spr_id = SPR_TEXTO_BASE + (uint32_t)(c - '0');
                enviar_sprite_info(camada, spr_id, (uint32_t)x, (uint32_t)y);
                enviar_sprite_config(camada, 1, 0, 0);
            } else if (c == 'P' || c == 'p') {
                enviar_sprite_info(camada, SPR_LETRA_P, (uint32_t)x, (uint32_t)y);
                enviar_sprite_config(camada, 1, 0, 0);
            } else {
                /* Para o espaco ' ', esconde a camada e avanca o cursor X */
                esconder_sprite(camada);
            }
            x += TEXTO_ESPACO_CHAR;
        } else {
            esconder_sprite(camada);
        }
    }
}

#endif /* GRAFICOS_H */