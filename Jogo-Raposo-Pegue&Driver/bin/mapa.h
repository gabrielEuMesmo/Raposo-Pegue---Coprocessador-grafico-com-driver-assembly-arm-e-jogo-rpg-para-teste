/* ============================================================================
 * mapa.h - Leitura de CSVs do Tiled, colisoes AABB e shadow buffer do tilemap
 * ============================================================================ */
#ifndef MAPA_H
#define MAPA_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "jogo_tipos.h"
#include "graficos.h"

#define DIR_MAPAS   "../tile_maps"
#define TILE_SIZE   8
#define VIEW_ROWS   30
#define VIEW_COLS   40

static uint8_t shadow_tilemap[VIEW_ROWS][VIEW_COLS];
static int     shadow_valido = 0;

static inline int clamp_int(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static inline int raiz_int(int n) {
    if (n <= 0) return 0;
    int r = 0;
    while ((r + 1) * (r + 1) <= n) r++;
    return r;
}

static inline int colide_aabb(Caixa a, Caixa b) {
    return (a.x < b.x + b.w) && (a.x + a.w > b.x) &&
           (a.y < b.y + b.h) && (a.y + a.h > b.y);
}

static int ler_csv_mapa(EstadoMapa *m, const char *nome, int rows, int cols) {
    char caminho[256];
    snprintf(caminho, sizeof(caminho), "%s/%s", DIR_MAPAS, nome);
    FILE *fp = fopen(caminho, "r");
    if (!fp) fp = fopen(nome, "r");

    m->rows = rows;
    m->cols = cols;
    memset(m->tiles, 0, sizeof(m->tiles));
    if (!fp) {
        fprintf(stderr, "ERRO FATAL: Nao foi possivel abrir %s nem %s\n", caminho, nome);
        return -1;
    }

    char linha[4096];
    int r = 0;
    while (r < rows && fgets(linha, sizeof(linha), fp)) {
        char *tok = strtok(linha, ",\r\n");
        int c = 0;
        while (tok && c < cols) {
            unsigned long val = strtoul(tok, NULL, 10);
            uint32_t gid = ((uint32_t)val) & 0x0FFFFFFFU;
            m->tiles[r][c] = (uint8_t)(gid & 0xFFU);
            tok = strtok(NULL, ",\r\n");
            c++;
        }
        r++;
    }
    fclose(fp);

    if (r == 0) {
        fprintf(stderr, "ERRO FATAL: O arquivo de mapa %s esta vazio.\n", nome);
        return -1;
    }
    return 0;
}

static void preencher_retangulo_tiles(EstadoMapa *m, int r0, int r1, int c0, int c1, uint8_t tile_id) {
    int r, c;
    if (r0 < 0) r0 = 0;
    if (c0 < 0) c0 = 0;
    if (r1 >= m->rows) r1 = m->rows - 1;
    if (c1 >= m->cols) c1 = m->cols - 1;
    for (r = r0; r <= r1; r++) {
        for (c = c0; c <= c1; c++) {
            m->tiles[r][c] = tile_id;
        }
    }
}

static inline int tile_solido(uint8_t id) {

    if (id < 10) return 1;
    /* Grama de borda */
    if (id == 50 || id == 51 || id == 56 || id == 57) return 1;

    /* Grade */
    if (id >= 35 && id <= 43) return 1;

    /* Pedra (muroPedra, MuroPedra, pedraInvertida) */
    if (id >= 58 && id <= 63) return 1;

    /* Portoes (normal, corrompido e magico) */
    if (id >= 65 && id <= 128) return 1;

    /* Terra (129 a 138) */
    if (id >= 129 && id <= 138) return 1;

    return 0;
}

static int posicao_bloqueada(const EstadoMapa *m, const Jogador *jog, MapaID mapa_id,
                             int x, int y, int w, int h) {
    int x0 = x + 2;
    int y0 = y + 2;
    int x1 = x + w - 3;
    int y1 = y + h - 3;
    int r, c;

    if (x0 < 0 || y0 < 0 || x1 >= m->cols * TILE_SIZE || y1 >= m->rows * TILE_SIZE)
        return 1;

    int c0 = x0 / TILE_SIZE;
    int c1 = x1 / TILE_SIZE;
    int r0 = y0 / TILE_SIZE;
    int r1 = y1 / TILE_SIZE;

    for (r = r0; r <= r1; r++) {
        for (c = c0; c <= c1; c++) {
            if (tile_solido(m->tiles[r][c])) return 1;
        }
    }

    Caixa hb = {x0, y0, x1 - x0 + 1, y1 - y0 + 1};
    if (mapa_id == MAPA_LOBBY && !jog->portao_dir_aberto) {
        Caixa portao_dir = {117 * TILE_SIZE, 13 * TILE_SIZE, 2 * TILE_SIZE, 4 * TILE_SIZE};
        if (colide_aabb(hb, portao_dir)) return 1;
    }
    

    return 0;
}

static void atualizar_viewport_hardware(const EstadoMapa *m, int cam_x, int cam_y, int forcar) {
    int base_c = cam_x / TILE_SIZE;
    int base_r = cam_y / TILE_SIZE;
    int vr, vc;

    if (forcar) shadow_valido = 0;

    for (vr = 0; vr < VIEW_ROWS; vr++) {
        int mr = base_r + vr;
        for (vc = 0; vc < VIEW_COLS; vc++) {
            int mc = base_c + vc;
            uint8_t tid = (mr >= 0 && mr < m->rows && mc >= 0 && mc < m->cols)
                          ? m->tiles[mr][mc] : 0;
            if (!shadow_valido || shadow_tilemap[vr][vc] != tid) {
                enviar_tile_hardware(vr, vc, tid);
                shadow_tilemap[vr][vc] = tid;
            }
        }
    }
    shadow_valido = 1;
}

#endif /* MAPA_H */