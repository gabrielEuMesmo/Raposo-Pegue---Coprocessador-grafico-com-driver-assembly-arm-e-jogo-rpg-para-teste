#ifndef SPRITE_LOADER_H
#define SPRITE_LOADER_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "stb_image.h"

/* ---- Tipos e declaracoes usados pela espada 3D ---- */
typedef struct {
    int32_t x;
    int32_t y;
} Ponto;
extern void enviar_pol_config(uint32_t camada, uint32_t visivel, uint32_t trapezio, uint32_t cor);
extern void enviar_bg_info(uint32_t funcao, uint32_t roll, uint32_t x, uint32_t y, uint32_t cor);

/* Definidas depois, no aplicacao.c */
static int  seno_fx(int a);
static void cr_proj(int cx, int cy, int zs, int c, int s,
                    int x, int y, int z, Ponto *p);
static void enviar_poligono(uint32_t camada, const Ponto entrada[4],
                            uint32_t trapezio, uint32_t cor);

// Assinatura extraída do aplicacao.c
extern void enviar_escrita_mem(uint32_t data, uint32_t address, uint32_t mem);

// Função atualizada: recebe RGBA. O cálculo de transparência é feito no laço principal.
static uint8_t converter_para_8bits(uint8_t r, uint8_t g, uint8_t b) {
    // Conversão para RGB332 (3 bits R, 3 bits G, 2 bits B)
    uint8_t cor_8bits = (r & 0xE0) | ((g & 0xE0) >> 3) | ((b & 0xC0) >> 6);

    // Proteção: Se a conversão gerar 0 (Preto puro), mudamos para 1 para evitar 
    // que o seu hardware o interprete acidentalmente como transparente.
    if (cor_8bits == 0x00) {
        return 0x01; 
    }

    return cor_8bits;
}

static void desenhar_espada3d(int cx, int cy, int zs, int ang) {
    enum { N = 5, T = 4 };   /* partes: ponta, lamina, guarda, cabo, pomo */

    static const int face[N][4][2] = {
        {{ -4,-14},{  4,-14},{  1,-23},{ -1,-23}},
        {{ -4,-14},{  4,-14},{  4,  6},{ -4,  6}},
        {{-13,  6},{ 13,  6},{ 13, 10},{-13, 10}},
        {{ -2, 10},{  2, 10},{  2, 20},{ -2, 20}},
        {{ -3, 20},{  3, 20},{  5, 25},{ -5, 25}}
    };
    /* aresta externa esquerda (xa,ya,xb,yb); a direita e o espelho */
    static const int aresta[N][4] = {
        { -4,-14, -1,-23}, { -4,-14, -4,  6}, {-13,  6,-13, 10},
        { -2, 10, -2, 20}, { -3, 20, -5, 25}
    };
    static const uint32_t cor_face[N] = {0xDB, 0xDB, 0xFC, 0x88, 0xFC};
    static const uint32_t cor_lado[N] = {0x6D, 0x6D, 0xB0, 0x48, 0xB0};

    int c = seno_fx(ang + 18);   /* cos */
    int s = seno_fx(ang);        /* sen */
    int i, k;
    Ponto p[4];

    /* frente (c > 0) ou verso (c < 0); de lado (c == 0) some */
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

    /* parede lateral: esquerda se s > 0, direita (espelho) se s < 0 */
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

// Função de carregamento adaptada para PNG/Alpha com offset de memória fixo em 0
static int carregar_sprite_png(uint32_t id_sprite, char* caminho_arquivo) {
    
    if (id_sprite > 63) {
        printf(" Erro: A ROM suporta apenas os sprites 0 a 63.\n");
        return -1;
    }

    int largura, altura, canais;
    
    // O '4' no último parâmetro força a biblioteca a ler RGBA (Red, Green, Blue, Alpha)
    unsigned char *imagem = stbi_load(caminho_arquivo, &largura, &altura, &canais, 4);

    if (!imagem) {
        printf(" Erro: Nao foi possivel carregar o ficheiro %s.\n", caminho_arquivo);
        return -1;
    }

    if (largura != 16 || altura != 16) {
        printf(" Erro: O ficheiro %s tem %dx%d (Exigido: 16x16).\n", caminho_arquivo, largura, altura);
        stbi_image_free(imagem);
        return -1;
    }

    uint32_t offset_do_sprite = id_sprite * 256;
    printf(" A carregar Sprite %u no endereco 0x%08X (Usando Alpha)...\n", id_sprite, offset_do_sprite);


    int i = 0;
    // Iterar sobre os 256 píxeis da imagem (16x16)
    for (i = 0; i < 256; i++) {
        // Como pedimos 4 canais, cada pixel ocupa 4 bytes no vetor
        uint8_t r = imagem[(i * 4) + 0];
        uint8_t g = imagem[(i * 4) + 1];
        uint8_t b = imagem[(i * 4) + 2];
        uint8_t a = imagem[(i * 4) + 3]; // Canal Alpha

        uint8_t pixel_8b;

        // Se o Alpha for menor que 128 (mais transparente do que opaco)
        if (a < 128) {
            pixel_8b = 0x00; // Transparência absoluta para a sua FPGA
        } else {
            // Se for opaco, converte as cores normais
            pixel_8b = converter_para_8bits(r, g, b);
        }

        // Envia o byte para o hardware
        enviar_escrita_mem((uint32_t)pixel_8b, offset_do_sprite + i, 1);
    }

    stbi_image_free(imagem);
    printf(" Sprite %u carregado com sucesso!\n", id_sprite);
    return 0;
}

// Função para carregar imagem 8x8, ignorando Alpha, com mem = 1
// Função para carregar imagem 8x8 (Tile), ignorando Alpha, com mem = 1
static int carregar_tile_8x8_no_alpha(uint32_t id_sprite, const char* caminho_arquivo) {
    
    // Atualizado para suportar 256 tiles (IDs de 0 a 255)
    if (id_sprite > 255) {
        printf(" Erro: ID do tile fora dos limites (suportado 0 a 255).\n");
        return -1;
    }

    int largura, altura, canais;
    
    // O '3' força a leitura apenas de RGB, ignorando o canal Alpha
    unsigned char *imagem = stbi_load(caminho_arquivo, &largura, &altura, &canais, 3);

    if (!imagem) {
        printf(" Erro: Nao foi possivel carregar o ficheiro %s.\n", caminho_arquivo);
        return -1;
    }

    // Validação de dimensão para 8x8
    if (largura != 8 || altura != 8) {
        printf(" Erro: O ficheiro %s tem %dx%d (Exigido: 8x8).\n", caminho_arquivo, largura, altura);
        stbi_image_free(imagem);
        return -1;
    }

    // Offset para 8x8: cada tile ocupa 64 pixels (8*8 = 64 bytes)
    uint32_t offset_do_sprite = id_sprite * 64; 
    
    printf(" A carregar Tile 8x8 %u no endereco 0x%08X (Ignorando Alpha)...\n", id_sprite, offset_do_sprite);

    int i = 0;
    // Iterar sobre os 64 pixels da imagem (8x8)
    for (i = 0; i < 64; i++) {
        // Como pedimos 3 canais (RGB), cada pixel ocupa 3 bytes no vetor
        uint8_t r = imagem[(i * 3) + 0];
        uint8_t g = imagem[(i * 3) + 1];
        uint8_t b = imagem[(i * 3) + 2];

        // Ignoramos a transparência, convertendo a cor diretamente para 8 bits
        uint8_t pixel_8b = converter_para_8bits(r, g, b);

        // Envia o byte para o hardware: mem = 1 (passado como o terceiro parâmetro)
        enviar_escrita_mem((uint32_t)pixel_8b, offset_do_sprite + i, 0);
    }

    stbi_image_free(imagem);
    printf(" Tile %u carregado com sucesso!\n", id_sprite);
    return 0;
}


/* Carrega um tilemap 30x40 direto de um arquivo CSV e envia como background */
#include <stdint.h>
#include <stdio.h>

#define MAPA_LINHAS 30
#define MAPA_COLUNAS 40

/* Etapa 1: Lê o CSV do disco para a matriz na RAM (retorna 0 se ok, -1 se falhar) */
#include <stdint.h>
#include <stdio.h>

#define MAPA_LINHAS 30
#define MAPA_COLUNAS 40

static uint8_t mapa_tiles[MAPA_LINHAS][MAPA_COLUNAS];

/* Mantém a assinatura original (void), mas carrega tudo na matriz antes de enviar */
static void carregar_tilemap_csv(const char *nome_arquivo) {
    FILE *f = fopen(nome_arquivo, "r");
    if (!f) {
        printf("  ERRO: Nao foi possivel abrir o arquivo %s\n", nome_arquivo);
        return;
    }

    int tile_id;
    uint32_t y ;
    /* 1. Carrega todo o CSV para a matriz na RAM (30 linhas x 40 colunas) */
    for (y= 0; y < MAPA_LINHAS; y++) {
        uint32_t x;
        for (x = 0; x < MAPA_COLUNAS; x++) {
            if (fscanf(f, "%d", &tile_id) == 1) {
                fscanf(f, "%*[ \t,]");
                uint32_t id_limpo = (tile_id > 0) ? ((uint32_t)tile_id & 0x0FFFFFFF) : 0;
                mapa_tiles[y][x] = (uint8_t)id_limpo;
            } else {
                printf("  AVISO: O arquivo CSV acabou antes do esperado (faltam tiles em x=%u, y=%u).\n", x, y);
                fclose(f);
                return;
            }
        }
    }

    fclose(f);
    
    /* 2. Envia os 1.200 tiles da matriz em rajada para o coprocessador */
    for (y = 0; y < MAPA_LINHAS; y++) {
        uint32_t x;
        for (x = 0; x < MAPA_COLUNAS; x++) {
            enviar_bg_info(0, 0, x, y, (uint32_t)mapa_tiles[y][x]);
        }
    }

    printf("  Tilemap '%s' carregado com sucesso!\n", nome_arquivo);
}

static void op_carregar_mapa(void) {
    printf("  Iniciando leitura do mapa...\n");
    carregar_tilemap_csv("../tile_maps/mapa_teste_2.csv");
}


#define CR_N_FACES   4
#define CR_N_PAREDES 3
#define CR_T         8          /* meia espessura */
#define CR_COR_FACE  0xE0       /* vermelho */
#define CR_COR_LADO  0xA0       /* vinho (sombra) */
#define PX_POR_PASSO 3          /* pixels de mouse por 5 graus */
#define ZOOM_MIN     128        /* 0.5x  (256 = 1.0x) */
#define ZOOM_MAX     640        /* 2.5x */

/* seno de 0..90 graus, passo de 5 graus, escala 256 */
static const int tab_seno[19] = {
    0, 22, 44, 66, 88, 108, 128, 147, 165, 181,
    196, 210, 222, 232, 241, 247, 252, 255, 256
};

/* ang em unidades de 5 graus (72 = volta completa) */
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

/* Faces do coracao (x,y no modelo, sem rotacao) */
static const int cr_face[CR_N_FACES][4][2] = {
    {{-14,-18},{ -5,-18},{  0,-12},{-20,-12}},   /* lobulo esquerdo */
    {{  5,-18},{ 14,-18},{ 20,-12},{  0,-12}},   /* lobulo direito  */
    {{-20,-12},{ 20,-12},{ 16,  2},{-16,  2}},   /* corpo           */
    {{-16,  2},{ 16,  2},{  2, 20},{ -2, 20}}    /* ponta           */
};

/* Arestas externas do lado esquerdo (xa,ya,xb,yb). O lado direito
 * e o espelho (x negado). */
static const int cr_aresta[CR_N_PAREDES][4] = {
    {-14,-18,-20,-12},
    {-20,-12,-16,  2},
    {-16,  2, -2, 20}
};

/* Rotaciona em Y (c = cos, s = sen, escala 256), aplica zoom e translada. */
static void cr_proj(int cx, int cy, int zs, int c, int s,
                    int x, int y, int z, Ponto *p) {
    int32_t xr = (x * c + z * s) / 256;
    p->x = cx + (xr * zs) / 256;
    p->y = cy + (y * zs) / 256;
}

static void desenhar_coracao3d(int cx, int cy, int zs, int ang) {
    int c = seno_fx(ang + 18);   /* cos */
    int s = seno_fx(ang);        /* sen */
    int i, k;
    Ponto p[4];

    /* frente (c > 0) ou verso (c < 0); de lado (c == 0) some */
    for (i = 0; i < CR_N_FACES; i++) {
        if (c == 0) {
            enviar_pol_config((uint32_t)i, 0, 0, 0);
            continue;
        }
        int z = (c > 0) ? CR_T : -CR_T;
        for (k = 0; k < 4; k++)
            cr_proj(cx, cy, zs, c, s, cr_face[i][k][0], cr_face[i][k][1], z, &p[k]);
        enviar_poligono((uint32_t)i, p, 1, CR_COR_FACE);
    }

    /* parede lateral: esquerda se s > 0, direita se s < 0 */
    for (i = 0; i < CR_N_PAREDES; i++) {
        if (s == 0) {
            enviar_pol_config((uint32_t)(4 + i), 0, 0, 0);
            continue;
        }
        int sg = (s > 0) ? -1 : 1;
        int xa = sg * -cr_aresta[i][0] * -1;   /* = sg*xa_esq com sinal tratado abaixo */
        int ya = cr_aresta[i][1];
        int xb = sg * -cr_aresta[i][2] * -1;
        int yb = cr_aresta[i][3];

        /* lado esquerdo usa x original (negativo); direito usa o espelho */
        xa = (sg < 0) ? cr_aresta[i][0] : -cr_aresta[i][0];
        xb = (sg < 0) ? cr_aresta[i][2] : -cr_aresta[i][2];

        cr_proj(cx, cy, zs, c, s, xa, ya,  CR_T, &p[0]);
        cr_proj(cx, cy, zs, c, s, xa, ya, -CR_T, &p[1]);
        cr_proj(cx, cy, zs, c, s, xb, yb, -CR_T, &p[2]);
        cr_proj(cx, cy, zs, c, s, xb, yb,  CR_T, &p[3]);
        enviar_poligono((uint32_t)(4 + i), p, 1, CR_COR_LADO);
    }
}

static void esconder_coracao3d(void) {
    int i;
    for (i = 0; i < CR_N_FACES + CR_N_PAREDES; i++)
        enviar_pol_config((uint32_t)i, 0, 0, 0);
}

/* Opcao para ser chamada pelo menu */
#endif // SPRITE_LOADER_H