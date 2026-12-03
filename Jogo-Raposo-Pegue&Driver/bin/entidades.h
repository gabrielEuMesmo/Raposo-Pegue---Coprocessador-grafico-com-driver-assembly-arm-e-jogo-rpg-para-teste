/* ============================================================================
 * entidades.h - Logica de jogo, combate, IA, itens, falas e renderizacao
 * ============================================================================ */
#ifndef ENTIDADES_H
#define ENTIDADES_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "jogo_tipos.h"
#include "entrada.h"
#include "mapa.h"
#include "graficos.h"

#define CAM_MARGEM_X 64
#define CAM_MARGEM_Y 48

enum {
    FIM_NENHUM  = 0,
    FIM_MORTE   = 1,
    FIM_VITORIA = 2
};

typedef struct {
    EstadoMapa mapas[TOTAL_MAPAS];
    MapaID     mapa_atual_id;
    Jogador    jog;
    Projetil   projs[MAX_PROJETEIS];

    int cam_x;
    int cam_y;

    int fps_atual;
    int pontuacao;
    int motivo_fim;

    

    int mira_sx;
    int mira_sy;

    int      golpe_timer;
    int      golpe_recarga;
    int      golpe_wx;
    int      golpe_wy;
    uint32_t golpe_fx;
    uint32_t golpe_fy;

    int disparo_recarga;
    int anim_aranha_frame;
    int anim_aranha_cont;
} ContextoJogo;



static void spawn_aranha(EstadoMapa *m, int idx, int x, int y,
                         int hp, int tipo_vis, TipoItem drop) {
    if (idx < 0 || idx >= MAX_ARANHAS) return;
    m->aranhas[idx].ativo       = 1;
    m->aranhas[idx].x           = x;
    m->aranhas[idx].y           = y;
    m->aranhas[idx].hp          = hp;
    m->aranhas[idx].tipo_visual = tipo_vis;
    m->aranhas[idx].dir_x       = (idx % 2 == 0) ? 1 : -1;
    m->aranhas[idx].dir_y       = 0;
    m->aranhas[idx].timer_ia    = 20 + (idx * 7);
    m->aranhas[idx].stun_timer  = 0;
    m->aranhas[idx].drop_item   = drop;
}

static void spawn_bau(EstadoMapa *m, int idx, int x, int y, TipoBau conteudo) {
    if (idx < 0 || idx >= MAX_BAUS) return;
    m->baus[idx].ativo    = 1;
    m->baus[idx].aberto   = 0;
    m->baus[idx].x        = x;
    m->baus[idx].y        = y;
    m->baus[idx].conteudo = conteudo;
}

static void dropar_item(EstadoMapa *m, int x, int y, TipoItem tipo) {
    int i;
    if (tipo == ITEM_NENHUM) return;
    for (i = 0; i < MAX_ITENS; i++) {
        if (!m->itens[i].ativo) {
            m->itens[i].ativo = 1;
            m->itens[i].x     = x;
            m->itens[i].y     = y;
            m->itens[i].tipo  = tipo;
            return;
        }
    }
}

static int contar_aranhas_vivas(const EstadoMapa *m) {
    int i, vivos = 0;
    for (i = 0; i < MAX_ARANHAS; i++) {
        if (m->aranhas[i].ativo) vivos++;
    }
    return vivos;
}

static void calcular_camera(ContextoJogo *ctx, int *cam_x, int *cam_y) {
    const EstadoMapa *m = &ctx->mapas[ctx->mapa_atual_id];
    int max_x = m->cols * TILE_SIZE - TELA_W;
    int max_y = m->rows * TILE_SIZE - TELA_H;
    if (max_x < 0) max_x = 0;
    if (max_y < 0) max_y = 0;

    int cx = ctx->cam_x;
    int cy = ctx->cam_y;

    int sx = ctx->jog.x - cx;
    int sy = ctx->jog.y - cy;

    if (sx < CAM_MARGEM_X) {
        cx = ctx->jog.x - CAM_MARGEM_X;
    } else if (sx + TAM_SPRITE > TELA_W - CAM_MARGEM_X) {
        cx = ctx->jog.x + TAM_SPRITE - (TELA_W - CAM_MARGEM_X);
    }

    if (sy < CAM_MARGEM_Y) {
        cy = ctx->jog.y - CAM_MARGEM_Y;
    } else if (sy + TAM_SPRITE > TELA_H - CAM_MARGEM_Y) {
        cy = ctx->jog.y + TAM_SPRITE - (TELA_H - CAM_MARGEM_Y);
    }

    cx = clamp_int(cx, 0, max_x);
    cy = clamp_int(cy, 0, max_y);

    cx = (cx / TILE_SIZE) * TILE_SIZE;
    cy = (cy / TILE_SIZE) * TILE_SIZE;

    ctx->cam_x = cx;
    ctx->cam_y = cy;
    *cam_x = cx;
    *cam_y = cy;
}

static int preparar_todos_mapas(ContextoJogo *ctx) {
    int i;
    memset(ctx->mapas, 0, sizeof(ctx->mapas));

    if (ler_csv_mapa(&ctx->mapas[MAPA_LOBBY], "lobby.csv", 30, 120) != 0) return -1;
    {
        EstadoMapa *m = &ctx->mapas[MAPA_LOBBY];
        int qtd = 6;
        int aranha_chave = rand() % qtd;
        int coords[6][2] = {
            {220, 72}, {340, 88}, {540, 64},
            {660, 152}, {780, 96}, {410, 168}
        };
        for (i = 0; i < qtd; i++) {
            TipoItem drop = (i == aranha_chave) ? ITEM_CHAVE : ITEM_NENHUM;
            spawn_aranha(m, i, coords[i][0], coords[i][1], 2, 0, drop); /* <-- tem que ser 0 */
        }
        m->inicializado = 1;
    }

    /* Caso tenha salvo o arquivo como "fase1_2.csv" na placa, troque o nome abaixo */
if (ler_csv_mapa(&ctx->mapas[MAPA_FASE1], "fase1.csv", 40, 50) != 0) return -1;
    {
        EstadoMapa *m = &ctx->mapas[MAPA_FASE1];
        int qtd = 6;
        int aranha_diamante = rand() % qtd;
        int coords[6][2] = {
            {112, 128}, {248, 80},  {296, 176},
            {112, 150}, {200, 136}, {328, 96}
        };
        for (i = 0; i < qtd; i++) {
            TipoItem drop = (i == aranha_diamante) ? ITEM_DIAMANTE : ITEM_NENHUM;
            spawn_aranha(m, i, coords[i][0], coords[i][1], 3, 1, drop);
        }
        spawn_bau(m, 0, 136, 96,  BAU_ESPADA);
        spawn_bau(m, 1, 280, 128, BAU_VIDA);

        /* Portao inferior da Fase 1 (linhas 35..39, colunas 23..26) */
        preencher_retangulo_tiles(m, 35, 39, 23, 26, 52);
        m->inicializado = 1;
    }

    /* Portao da ESQUERDA do Lobby -> fase2.csv (40x50, sem portao magico) */
    if (ler_csv_mapa(&ctx->mapas[MAPA_FASE3], "fase2.csv", 40, 50) != 0) return -1;
    {
        EstadoMapa *m = &ctx->mapas[MAPA_FASE3];
        int coords[6][2] = {
            {112, 96},  {232, 72},  {104, 184},
            {272, 168}, {176, 232}, {312, 232}
        };
        for (i = 0; i < 6; i++) {
            spawn_aranha(m, i, coords[i][0], coords[i][1], 2, 1, ITEM_NENHUM);
        }
        spawn_bau(m, 0, 120, 64,  BAU_VIDA);
        spawn_bau(m, 1, 224, 248, BAU_VIDA);
        m->inicializado = 1;
    }

    /* Portao da DIREITA do Lobby -> fase3.csv (60x80, com portao magico) */
    /* Portao da DIREITA do Lobby -> fase3.csv (60x80, com portao magico) */
    if (ler_csv_mapa(&ctx->mapas[MAPA_FASE2], "fase3.csv", 60, 80) != 0) return -1;
    {
        EstadoMapa *m = &ctx->mapas[MAPA_FASE2];
        int qtd = 14; /* <-- aumente para o novo total de aranhas */
        int coords[14][2] = {
            {160, 136}, {240, 180}, {360, 120},
            {472, 160}, {536, 232}, {420, 320},
            {280, 340}, {120, 400}, {496, 400},
            /* Novas aranhas: */
            {200, 260}, {420, 220}, {440, 240},
            {180, 463}, {320, 400}
        };
        int sorteados[3] = {-1, -1, -1};
        int s_cnt = 0;
        while (s_cnt < 3) {
            int cand = rand() % qtd;
            if (cand != sorteados[0] && cand != sorteados[1] && cand != sorteados[2]) {
                sorteados[s_cnt++] = cand;
            }
        }
        for (i = 0; i < qtd; i++) {
            TipoItem drop = (i == sorteados[0] || i == sorteados[1] || i == sorteados[2])
                            ? ITEM_MOEDA : ITEM_NENHUM;
            spawn_aranha(m, i, coords[i][0], coords[i][1], 3, 1, drop);
        }
        m->inicializado = 1;
        /* Porta magica de entrada (linhas 21..24, colunas 0..4): sempre aberta */
        preencher_retangulo_tiles(m, 21, 24, 0, 4, 52);
    }

    if (ler_csv_mapa(&ctx->mapas[MAPA_FINAL], "final.csv", 30, 40) != 0) return -1;
    ctx->mapas[MAPA_FINAL].inicializado = 1;

    return 0;
}

static void entrar_no_mapa(ContextoJogo *ctx, MapaID destino, int spawn_x, int spawn_y) {
    int i, cam_x, cam_y;

    ctx->mapa_atual_id = destino;
    ctx->jog.x         = spawn_x;
    ctx->jog.y         = spawn_y;

    ctx->cam_x = spawn_x - TELA_W / 2;
    ctx->cam_y = spawn_y - TELA_H / 2;

    for (i = 0; i < MAX_PROJETEIS; i++)
        ctx->projs[i].ativo = 0;

    limpar_sprites_dinamicos();

    if (destino == MAPA_FINAL) {
        carregar_sprite_seguro(SPR_MESA, "mesa.png", NULL);
    }

    calcular_camera(ctx, &cam_x, &cam_y);
    atualizar_viewport_hardware(&ctx->mapas[ctx->mapa_atual_id], cam_x, cam_y, 1);
}

static int reiniciar_jogo(ContextoJogo *ctx) {
    int fps_salvo = ctx->fps_atual;
    memset(ctx, 0, sizeof(*ctx));
    ctx->fps_atual = (fps_salvo > 0) ? fps_salvo : 60;
    ctx->jog.vidas = VIDAS_INICIAIS;
    ctx->mira_sx   = TELA_W / 2 + 32;
    ctx->mira_sy   = TELA_H / 2;

    if (preparar_todos_mapas(ctx) != 0) return -1;

    entrar_no_mapa(ctx, MAPA_LOBBY, 480, 120);
    return 0;
}

static void atualizar_movimento_e_mira(ContextoJogo *ctx, const Snapshot *snap,
                                       int *cam_x, int *cam_y) {
    EstadoMapa *m = &ctx->mapas[ctx->mapa_atual_id];
    Jogador *jog  = &ctx->jog;


    if (snap->j && jog->tem_espada) jog->usando_cajado_visual = 0;
    if (snap->k && jog->tem_cajado) jog->usando_cajado_visual = 1;

    int dx = 0, dy = 0;
    if (snap->a) dx -= VEL_JOGADOR;
    if (snap->d) dx += VEL_JOGADOR;
    if (snap->w) dy -= VEL_JOGADOR;
    if (snap->s) dy += VEL_JOGADOR;

    if (dx < 0)      jog->flipx = 1;
    else if (dx > 0) jog->flipx = 0;

    if (dx != 0 && !posicao_bloqueada(m, jog, ctx->mapa_atual_id,
                                      jog->x + dx, jog->y, TAM_SPRITE, TAM_SPRITE))
        jog->x += dx;

    if (dy != 0 && !posicao_bloqueada(m, jog, ctx->mapa_atual_id,
                                      jog->x, jog->y + dy, TAM_SPRITE, TAM_SPRITE))
        jog->y += dy;

    if (dx != 0 || dy != 0) {
        if (++jog->anim_cont >= 8) {
            jog->anim_cont = 0;
            jog->anim_passo ^= 1;
        }
    } else {
        jog->anim_passo = 0;
    }

    calcular_camera(ctx, cam_x, cam_y);
    atualizar_viewport_hardware(m, *cam_x, *cam_y, 0);

    ctx->mira_sx = clamp_int(ctx->mira_sx + snap->dx, 0, TELA_W - TAM_SPRITE);
    ctx->mira_sy = clamp_int(ctx->mira_sy + snap->dy, 0, TELA_H - TAM_SPRITE);
}

static void atualizar_ataque_espada(ContextoJogo *ctx, const Snapshot *snap,
                                    int mira_wx, int mira_wy) {
    EstadoMapa *m = &ctx->mapas[ctx->mapa_atual_id];
    Jogador *jog  = &ctx->jog;
    int i;

    if (ctx->golpe_recarga > 0) ctx->golpe_recarga--;

    int usando_cajado = (jog->tem_cajado && jog->usando_cajado_visual);
    if (!usando_cajado && (snap->clicks_esq > 0 || snap->esq) && ctx->golpe_recarga == 0) {
        int vx  = mira_wx - jog->x;
        int vy  = mira_wy - jog->y;
        int len = raiz_int(vx * vx + vy * vy);
        if (len == 0) { vx = 1; vy = 0; len = 1; }

        int alcance        = jog->tem_espada ? 16 : 12;
        ctx->golpe_wx      = jog->x + (vx * alcance) / len;
        ctx->golpe_wy      = jog->y + (vy * alcance) / len;
        ctx->golpe_fx      = (vx < 0) ? 1 : 0;
        ctx->golpe_fy      = (vy < 0) ? 1 : 0;
        ctx->golpe_timer   = 8;
        ctx->golpe_recarga = 18;
    }

    if (ctx->golpe_timer > 0) {
        int tam_hb     = jog->tem_espada ? 20 : 14;
        Caixa hb_golpe = {ctx->golpe_wx - 2, ctx->golpe_wy - 2, tam_hb, tam_hb};

        int dano_espada = 1;
        if (jog->tem_espada &&
            (ctx->mapa_atual_id == MAPA_LOBBY || ctx->mapa_atual_id == MAPA_FASE1)) {
            dano_espada = 3;
        }

        for (i = 0; i < MAX_ARANHAS; i++) {
            if (!m->aranhas[i].ativo || m->aranhas[i].stun_timer > 0) continue;
            Caixa hb_ar = {m->aranhas[i].x, m->aranhas[i].y, TAM_SPRITE, TAM_SPRITE};
            if (colide_aabb(hb_golpe, hb_ar)) {
                m->aranhas[i].hp        -= dano_espada;
                m->aranhas[i].stun_timer = 14;
                if (m->aranhas[i].hp <= 0) {
                    m->aranhas[i].ativo = 0;
                    ctx->pontuacao += 100;
                    dropar_item(m, m->aranhas[i].x, m->aranhas[i].y, m->aranhas[i].drop_item);
                    

                    if (ctx->mapa_atual_id == MAPA_FASE3 &&
                        contar_aranhas_vivas(m) == 0 && !jog->cajado_aprimorado) {
                        jog->cajado_aprimorado = 1;
                        ctx->pontuacao += 500;
                        
                    }
                }
            }
        }
        ctx->golpe_timer--;
    }
}

static void atualizar_cajado_e_projeteis(ContextoJogo *ctx, const Snapshot *snap,
                                         int mira_wx, int mira_wy, int cam_x, int cam_y) {
    EstadoMapa *m = &ctx->mapas[ctx->mapa_atual_id];
    Jogador *jog  = &ctx->jog;
    int i, j;

    if (ctx->disparo_recarga > 0) ctx->disparo_recarga--;

    int usando_cajado = (jog->tem_cajado && jog->usando_cajado_visual);
    int quer_disparar = (snap->clicks_esq > 0 || snap->esq);

    if (usando_cajado && quer_disparar && ctx->disparo_recarga == 0) {
        for (i = 0; i < MAX_PROJETEIS; i++) {
            if (!ctx->projs[i].ativo) {
                int vx  = mira_wx - jog->x;
                int vy  = mira_wy - jog->y;
                int len = raiz_int(vx * vx + vy * vy);
                if (len == 0) { vx = 1; vy = 0; len = 1; }

                ctx->projs[i].ativo      = 1;
                ctx->projs[i].x          = jog->x * 16;
                ctx->projs[i].y          = jog->y * 16;
                ctx->projs[i].vx         = (vx * 64) / len;
                ctx->projs[i].vy         = (vy * 64) / len;
                ctx->projs[i].aprimorado = jog->cajado_aprimorado;
                ctx->projs[i].anim_tick  = 0;

                ctx->disparo_recarga     = 16;
                break;
            }
        }
    }

    for (i = 0; i < MAX_PROJETEIS; i++) {
        if (!ctx->projs[i].ativo) continue;

        ctx->projs[i].x += ctx->projs[i].vx;
        ctx->projs[i].y += ctx->projs[i].vy;
        ctx->projs[i].anim_tick++;

        if (ctx->projs[i].anim_tick > PROJ_VIDA_FRAMES) {
            ctx->projs[i].ativo = 0;
            continue;
        }

        int px = ctx->projs[i].x / 16;
        int py = ctx->projs[i].y / 16;
        Caixa hb_proj = {px + 3, py + 3, 10, 10};

        if (ctx->mapa_atual_id == MAPA_LOBBY &&
            ctx->projs[i].aprimorado && !jog->portao_dir_aberto) {
            Caixa portao_dir = {115 * TILE_SIZE, 13 * TILE_SIZE, 5 * TILE_SIZE, 3 * TILE_SIZE};
            if (colide_aabb(hb_proj, portao_dir)) {
                jog->portao_dir_aberto = 1;
                ctx->pontuacao += 500;
                preencher_retangulo_tiles(m, 12, 15, 115, 119, 52);
                atualizar_viewport_hardware(m, cam_x, cam_y, 1);
                ctx->projs[i].ativo = 0;
                continue;
            }
        }

        if (px < 0 || py < 0 || px >= m->cols * TILE_SIZE || py >= m->rows * TILE_SIZE ||
            tile_solido(m->tiles[py / TILE_SIZE][px / TILE_SIZE])) {
            ctx->projs[i].ativo = 0;
            continue;
        }

        int dano_cajado = ctx->projs[i].aprimorado ? 3 : 1;
        for (j = 0; j < MAX_ARANHAS; j++) {
            if (!m->aranhas[j].ativo) continue;
            Caixa hb_ar = {m->aranhas[j].x, m->aranhas[j].y, TAM_SPRITE, TAM_SPRITE};
            if (colide_aabb(hb_proj, hb_ar)) {
                m->aranhas[j].hp        -= dano_cajado;
                m->aranhas[j].stun_timer = 10;
                ctx->projs[i].ativo      = 0;

                if (m->aranhas[j].hp <= 0) {
                    m->aranhas[j].ativo = 0;
                    ctx->pontuacao += 150;
                    dropar_item(m, m->aranhas[j].x, m->aranhas[j].y, m->aranhas[j].drop_item);
                    printf("  Aranha eliminada com magia! Restam %d.\n", contar_aranhas_vivas(m));

                    if (ctx->mapa_atual_id == MAPA_FASE3 &&
                        contar_aranhas_vivas(m) == 0 && !jog->cajado_aprimorado) {
                        jog->cajado_aprimorado = 1;
                        ctx->pontuacao += 500;

                    }
                }
                break;
            }
        }
    }
}

static void atualizar_baus_e_itens(ContextoJogo *ctx, Entrada *in, const Snapshot *snap,
                                   int cam_x, int cam_y) {
    EstadoMapa *m = &ctx->mapas[ctx->mapa_atual_id];
    Jogador *jog  = &ctx->jog;
    Caixa hb_jog  = {jog->x, jog->y, TAM_SPRITE, TAM_SPRITE};
    Snapshot descartar;
    int i;

    for (i = 0; i < MAX_BAUS; i++) {
        if (!m->baus[i].ativo || m->baus[i].aberto) continue;
        Caixa hb_bau = {m->baus[i].x - 2, m->baus[i].y - 2,
                        TAM_SPRITE + 4, TAM_SPRITE + 4};
        if (colide_aabb(hb_jog, hb_bau)) {
            
            if (snap->clicks_dir > 0) {
                m->baus[i].aberto = 1;
                ctx->pontuacao += 250;
                desenhar_sprite_mundo(CAM_BAU_0 + (uint32_t)i, SPR_BAU_ABERTO,
                                      m->baus[i].x, m->baus[i].y, cam_x, cam_y, 0, 0);

                if (m->baus[i].conteudo == BAU_ESPADA) {
                    jog->tem_espada           = 1;
                    jog->usando_cajado_visual = 0;
                    animar_espada_3d_rapida();
                    entrada_ler(in, &descartar);
                } else if (m->baus[i].conteudo == BAU_VIDA) {
                    if (jog->vidas < MAX_VIDAS) jog->vidas++;   /* <-- faltava isto */
                    animar_coracao_3d();
                    entrada_ler(in, &descartar);
                }
                break;
            }
        }
    }

    for (i = 0; i < MAX_ITENS; i++) {
        if (!m->itens[i].ativo) continue;
        Caixa hb_item = {m->itens[i].x, m->itens[i].y, TAM_SPRITE, TAM_SPRITE};
        if (colide_aabb(hb_jog, hb_item)) {
            m->itens[i].ativo = 0;
            if (m->itens[i].tipo == ITEM_CHAVE) {
                jog->tem_chave = 1;
                ctx->pontuacao += 200;
            } else if (m->itens[i].tipo == ITEM_DIAMANTE) {
                jog->tem_diamante = 1;
                ctx->pontuacao += 300;
                        } else if (m->itens[i].tipo == ITEM_MOEDA) {
                jog->moedas_coletadas++;
                ctx->pontuacao += 300;
                if (jog->moedas_coletadas >= 3 && !jog->portao_final_aberto) {
                    jog->portao_final_aberto = 1;
                    ctx->pontuacao += 600;
                    /* abre o muro de pedra de baixo do lobby */
                    preencher_retangulo_tiles(&ctx->mapas[MAPA_LOBBY], 25, 29, 75, 82, 52);
                }
            }
        }
    }
}

static void atualizar_aranhas(ContextoJogo *ctx) {
    EstadoMapa *m = &ctx->mapas[ctx->mapa_atual_id];
    Jogador *jog  = &ctx->jog;
    Caixa hb_jog  = {jog->x, jog->y, TAM_SPRITE, TAM_SPRITE};
    int i;

    if (jog->invuln > 0) jog->invuln--;
    if (++ctx->anim_aranha_cont >= 12) {
        ctx->anim_aranha_cont = 0;
        ctx->anim_aranha_frame ^= 1;
    }

    for (i = 0; i < MAX_ARANHAS; i++) {
        if (!m->aranhas[i].ativo) continue;

        if (m->aranhas[i].stun_timer > 0) {
            m->aranhas[i].stun_timer--;
        } else {
            if (--m->aranhas[i].timer_ia <= 0) {
                m->aranhas[i].timer_ia = 25 + (rand() % 25);
                int diff_x = jog->x - m->aranhas[i].x;
                int diff_y = jog->y - m->aranhas[i].y;

                if (diff_x * diff_x + diff_y * diff_y < 140 * 140) {
                    m->aranhas[i].dir_x = (diff_x > 4) ? 1 : ((diff_x < -4) ? -1 : 0);
                    m->aranhas[i].dir_y = (diff_y > 4) ? 1 : ((diff_y < -4) ? -1 : 0);
                } else {
                    int d = rand() % 4;
                    m->aranhas[i].dir_x = (d == 0) ? 1 : ((d == 1) ? -1 : 0);
                    m->aranhas[i].dir_y = (d == 2) ? 1 : ((d == 3) ? -1 : 0);
                }
            }

            int nx = m->aranhas[i].x + m->aranhas[i].dir_x;
            int ny = m->aranhas[i].y + m->aranhas[i].dir_y;

            if (!posicao_bloqueada(m, jog, ctx->mapa_atual_id,
                                   nx, m->aranhas[i].y, TAM_SPRITE, TAM_SPRITE))
                m->aranhas[i].x = nx;
            else
                m->aranhas[i].dir_x = -m->aranhas[i].dir_x;

            if (!posicao_bloqueada(m, jog, ctx->mapa_atual_id,
                                   m->aranhas[i].x, ny, TAM_SPRITE, TAM_SPRITE))
                m->aranhas[i].y = ny;
            else
                m->aranhas[i].dir_y = -m->aranhas[i].dir_y;
        }

        Caixa hb_ar = {m->aranhas[i].x + 2, m->aranhas[i].y + 2,
                       TAM_SPRITE - 4, TAM_SPRITE - 4};
        if (jog->invuln == 0 && colide_aabb(hb_jog, hb_ar)) {
            jog->vidas--;
            jog->invuln = INVULN_FRAMES;
            if (jog->vidas <= 0) {
                ctx->motivo_fim = FIM_MORTE;
                return;
            }
        }
    }
}

static void verificar_transicoes_e_portoes(ContextoJogo *ctx, Entrada *in,
                                           int cam_x, int cam_y) {
    EstadoMapa *m = &ctx->mapas[ctx->mapa_atual_id];
    Jogador *jog  = &ctx->jog;
    Caixa hb_jog  = {jog->x, jog->y, TAM_SPRITE, TAM_SPRITE};

    if (ctx->mapa_atual_id == MAPA_LOBBY) {
        Caixa zona_cima = {37 * TILE_SIZE, 0, 4 * TILE_SIZE, 6 * TILE_SIZE};
        if (colide_aabb(hb_jog, zona_cima)) {
            if (!jog->portao_cima_aberto && jog->tem_chave) {
                jog->portao_cima_aberto = 1;
                ctx->pontuacao += 400;
                preencher_retangulo_tiles(m, 0, 4, 37, 40, 52);
                atualizar_viewport_hardware(m, cam_x, cam_y, 1);
            }
            if (jog->portao_cima_aberto && jog->y <= 36) {
                entrar_no_mapa(ctx, MAPA_FASE1, 192, 256);
                return;
            }
        }

       Caixa zona_esq = {0, 13 * TILE_SIZE, 6 * TILE_SIZE, 3 * TILE_SIZE};
        if (colide_aabb(hb_jog, zona_esq)) {
            if (!jog->portao_esq_aberto && jog->tem_diamante) {
                jog->portao_esq_aberto    = 1;
                jog->tem_cajado           = 1;
                jog->usando_cajado_visual = 1;
                ctx->pontuacao += 500;
                preencher_retangulo_tiles(m, 13, 15, 0, 4, 52);
                atualizar_viewport_hardware(m, cam_x, cam_y, 1);
                printf("  [LOBBY] Diamante usado! Voce ganhou o CAJADO!\n");
            }
            if (jog->portao_esq_aberto && jog->x <= 16) {
                printf("  Entrando na Fase 3...\n");
                entrar_no_mapa(ctx, MAPA_FASE3, 344, 152);
                return;
            }
        }

        Caixa zona_dir = {115 * TILE_SIZE, 13 * TILE_SIZE, 5 * TILE_SIZE, 3 * TILE_SIZE};
        if (jog->portao_dir_aberto && colide_aabb(hb_jog, zona_dir) && jog->x >= 116 * TILE_SIZE) {
            entrar_no_mapa(ctx, MAPA_FASE2, 48, 176);
            return;
        }
        Caixa zona_baixo = {75 * TILE_SIZE, 26 * TILE_SIZE, 8 * TILE_SIZE, 4 * TILE_SIZE};
        if (jog->portao_final_aberto && colide_aabb(hb_jog, zona_baixo)
            && jog->y >= 27 * TILE_SIZE) {
            Snapshot descartar;
            ctx->pontuacao += 1000;
            entrar_no_mapa(ctx, MAPA_FINAL, 152, 0);
            animar_coracao_3d();
            entrada_ler(in, &descartar);
            return;
        }
    }
    else if (ctx->mapa_atual_id == MAPA_FASE1) {
        Caixa zona_baixo = {23 * TILE_SIZE, 35 * TILE_SIZE, 4 * TILE_SIZE, 5 * TILE_SIZE};
        if (colide_aabb(hb_jog, zona_baixo) && jog->y >= 35 * TILE_SIZE) {
            entrar_no_mapa(ctx, MAPA_LOBBY, 304, 48);
            return;
        }

        preencher_retangulo_tiles(&ctx->mapas[MAPA_FASE1], 35, 39, 23, 26, 52);
    }
    else if (ctx->mapa_atual_id == MAPA_FASE3) {
    /* Abre a grade quando todas as aranhas morrerem */
    if (m->tiles[19][47] != 52 && contar_aranhas_vivas(m) == 0) {
        preencher_retangulo_tiles(m, 18, 22, 45, 49, 52);
        atualizar_viewport_hardware(m, cam_x, cam_y, 1);
    }

    Caixa zona_saida = {46 * TILE_SIZE, 18 * TILE_SIZE, 4 * TILE_SIZE, 5 * TILE_SIZE};
    if (m->tiles[19][47] == 52 && colide_aabb(hb_jog, zona_saida)
        && jog->x >= 46 * TILE_SIZE) {
        entrar_no_mapa(ctx, MAPA_LOBBY, 80, 112);   /* ajuste o spawn ao seu lobby */
        return;
    }
}
    else if (ctx->mapa_atual_id == MAPA_FASE2) {
    Caixa zona_volta = {0, 21 * TILE_SIZE, 5 * TILE_SIZE, 4 * TILE_SIZE};
    if (colide_aabb(hb_jog, zona_volta) && jog->x <= 16) {
        entrar_no_mapa(ctx, MAPA_LOBBY, 112 * TILE_SIZE, 14 * TILE_SIZE);
        return;
    }
}
    else if (ctx->mapa_atual_id == MAPA_FINAL) {
        if (jog->y >= 104) {
            ctx->motivo_fim = FIM_VITORIA;
            return;
        }
    }
}

static void atualizar_frame_jogo(ContextoJogo *ctx, Entrada *in, const Snapshot *snap) {
    int cam_x, cam_y;

    atualizar_movimento_e_mira(ctx, snap, &cam_x, &cam_y);

    int mira_wx = cam_x + ctx->mira_sx;
    int mira_wy = cam_y + ctx->mira_sy;

    atualizar_ataque_espada(ctx, snap, mira_wx, mira_wy);
    atualizar_cajado_e_projeteis(ctx, snap, mira_wx, mira_wy, cam_x, cam_y);
    atualizar_baus_e_itens(ctx, in, snap, cam_x, cam_y);
    atualizar_aranhas(ctx);
    verificar_transicoes_e_portoes(ctx, in, cam_x, cam_y);
}

static void renderizar_frame_jogo(const ContextoJogo *ctx) {
    const EstadoMapa *m = &ctx->mapas[ctx->mapa_atual_id];
    const Jogador *jog  = &ctx->jog;
    int cam_x = ctx->cam_x;
    int cam_y = ctx->cam_y;
    int i;

    if (ctx->golpe_timer > 0)
        desenhar_sprite_mundo(CAM_GOLPE, SPR_GOLPE_ESPADA,
                              ctx->golpe_wx, ctx->golpe_wy,
                              cam_x, cam_y, ctx->golpe_fx, ctx->golpe_fy);
    else
        esconder_sprite(CAM_GOLPE);

    for (i = 0; i < MAX_PROJETEIS; i++) {
        if (ctx->projs[i].ativo) {
            uint32_t spr_mag = ctx->projs[i].aprimorado ? SPR_MAGICA_1 : SPR_MAGICA_0;
            desenhar_sprite_mundo(CAM_PROJ_0 + (uint32_t)i, spr_mag,
                                  ctx->projs[i].x / 16, ctx->projs[i].y / 16,
                                  cam_x, cam_y, 0, 0);
        } else {
            esconder_sprite(CAM_PROJ_0 + (uint32_t)i);
        }
    }

    for (i = 0; i < MAX_BAUS; i++) {
        if (m->baus[i].ativo) {
            uint32_t spr_bau = m->baus[i].aberto ? SPR_BAU_ABERTO : SPR_BAU_FECHADO;
            desenhar_sprite_mundo(CAM_BAU_0 + (uint32_t)i, spr_bau,
                                  m->baus[i].x, m->baus[i].y, cam_x, cam_y, 0, 0);
        } else {
            esconder_sprite(CAM_BAU_0 + (uint32_t)i);
        }
    }

    for (i = 0; i < MAX_ITENS; i++) {
        if (m->itens[i].ativo) {
            uint32_t spr_it = SPR_CHAVE;
            if (m->itens[i].tipo == ITEM_DIAMANTE)   spr_it = SPR_DIAMANTE;
            else if (m->itens[i].tipo == ITEM_MOEDA) spr_it = SPR_MOEDA;

            desenhar_sprite_mundo(CAM_ITEM_0 + (uint32_t)i, spr_it,
                                  m->itens[i].x, m->itens[i].y, cam_x, cam_y, 0, 0);
        } else {
            esconder_sprite(CAM_ITEM_0 + (uint32_t)i);
        }
    }

    for (i = 0; i < MAX_ARANHAS; i++) {
        if (m->aranhas[i].ativo) {
            uint32_t spr_ar;
            uint32_t flipx = 0;

            if (ctx->mapa_atual_id == MAPA_FASE2) {
                if (m->aranhas[i].dir_x > 0) {
                    spr_ar = ctx->anim_aranha_frame ? SPR_ESQ_LADO_1 : SPR_ESQ_LADO_0;
                    flipx  = 1;
                } else if (m->aranhas[i].dir_x < 0) {
                    spr_ar = ctx->anim_aranha_frame ? SPR_ESQ_LADO_1 : SPR_ESQ_LADO_0;
                } else if (m->aranhas[i].dir_y < 0) {
                    spr_ar = ctx->anim_aranha_frame ? SPR_ESQ_CIMA_1 : SPR_ESQ_CIMA_0;
                } else {
                    spr_ar = ctx->anim_aranha_frame ? SPR_ESQ_BAIXO_1 : SPR_ESQ_BAIXO_0;
                }
            } else if (ctx->mapa_atual_id == MAPA_FASE3) {
                if (m->aranhas[i].dir_x > 0) {
                    spr_ar = ctx->anim_aranha_frame ? SPR_ABO_DIR_1 : SPR_ABO_DIR_0;
                } else if (m->aranhas[i].dir_x < 0) {
                    spr_ar = ctx->anim_aranha_frame ? SPR_ABO_ESQ_1 : SPR_ABO_ESQ_0;
                } else if (m->aranhas[i].dir_y < 0) {
                    spr_ar = ctx->anim_aranha_frame ? SPR_ABO_CIMA_1 : SPR_ABO_CIMA_0;
                } else {
                    spr_ar = ctx->anim_aranha_frame ? SPR_ABO_BAIXO_1 : SPR_ABO_BAIXO_0;
                }
            } else if (m->aranhas[i].tipo_visual == 0) {
                spr_ar = ctx->anim_aranha_frame ? SPR_ARANHA1_1 : SPR_ARANHA1_0;
            } else {
                spr_ar = ctx->anim_aranha_frame ? SPR_ARANHA2_1 : SPR_ARANHA2_0;
            }

            desenhar_sprite_mundo(CAM_ARANHA_0 + (uint32_t)i, spr_ar,
                                  m->aranhas[i].x, m->aranhas[i].y, cam_x, cam_y, flipx, 0);
        } else {
            esconder_sprite(CAM_ARANHA_0 + (uint32_t)i);
        }
    }


    uint32_t spr_jog;
    if (jog->tem_cajado && jog->usando_cajado_visual)
        spr_jog = jog->anim_passo ? SPR_CAJ_ANDANDO : SPR_CAJ_PARADO;
    else if (jog->tem_espada)
        spr_jog = jog->anim_passo ? SPR_ESP_ANDANDO : SPR_ESP_PARADO;
    else
        spr_jog = jog->anim_passo ? SPR_JOG_ANDANDO : SPR_JOG_PARADO;

    if (jog->invuln > 0 && (jog->invuln % 4 < 2))
        esconder_sprite(CAM_JOGADOR);
    else
        desenhar_sprite_mundo(CAM_JOGADOR, spr_jog,
                              jog->x, jog->y, cam_x, cam_y, (uint32_t)jog->flipx, 0);
    if (ctx->mapa_atual_id == MAPA_FINAL) {
        int mesa_x   = 240;
        int mesa_y   = 152;
        int coco_x   = mesa_x;        /* centralizado na largura da mesa */
        int coco_y   = mesa_y - 13;    /* apoiado sobre o tampo da mesa */
        int guarda_x = mesa_x - 18;   /* guarda-sol posicionado ao lado esquerdo */
        int guarda_y = mesa_y - 6;

        desenhar_sprite_mundo(CAM_FINAL_COCO,      SPR_COCO,       coco_x,   coco_y,   cam_x, cam_y, 0, 0);
        desenhar_sprite_mundo(CAM_FINAL_MESA,      SPR_MESA,       mesa_x,   mesa_y,   cam_x, cam_y, 0, 0);
        desenhar_sprite_mundo(CAM_FINAL_GUARDASOL, SPR_GUARDA_SOL, guarda_x, guarda_y, cam_x, cam_y, 0, 0);
    } else {
        esconder_sprite(CAM_FINAL_COCO);
        esconder_sprite(CAM_FINAL_MESA);
        esconder_sprite(CAM_FINAL_GUARDASOL);
    }
    desenhar_sprite_tela(CAM_MIRA, SPR_MIRA, ctx->mira_sx, ctx->mira_sy);

    for (i = 0; i < MAX_VIDAS; i++) {
        if (i < jog->vidas) {
            int hx = TELA_W - (i + 1) * 18 - 4;
            desenhar_sprite_tela(CAM_HUD_VIDA_0 + (uint32_t)i, SPR_CORACAO_HUD, hx, 4);
        } else {
            esconder_sprite(CAM_HUD_VIDA_0 + (uint32_t)i);
        }
    }
    desenhar_pontuacao_hud(ctx->pontuacao);

    {
        char buf_fps[16];
        char buf_pts[16];
        int cam_txt = 0;

        snprintf(buf_fps, sizeof(buf_fps), "FPS %d", ctx->fps_atual);
        snprintf(buf_pts, sizeof(buf_pts), "P %d",   ctx->pontuacao);

  



    }
}

#endif /* ENTIDADES_H */