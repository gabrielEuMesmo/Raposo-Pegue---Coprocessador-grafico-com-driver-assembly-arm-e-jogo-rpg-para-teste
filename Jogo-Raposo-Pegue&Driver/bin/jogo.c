/* ============================================================================
 * jogo.c - Ponto de entrada, inicializacao do hardware e loop principal (~60 FPS)
 * ============================================================================ */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "jogo_tipos.h"
#include "entrada.h"
#include "mapa.h"
#include "graficos.h"
#include "entidades.h"
#include "menu.h"
#include "menu_final.h"
#include "menu_pause.h"

static long long agora_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000000000LL + (long long)ts.tv_nsec;
}

int main(void) {

    setvbuf(stdout, NULL, _IONBF, 0);
    srand((unsigned int)time(NULL));

    if (inicializar_hardware_graficos() != 0) {
        fprintf(stderr, "Erro ao inicializar coprocessador grafico.\n");
        return 1;
    }

    enviar_toggle_layer(0);

    Entrada in;
    if (entrada_iniciar(&in) != 0) {
        fprintf(stderr, "Erro ao iniciar captura de entrada.\n");
        encerrar_hardware_graficos();
        return 1;
    }

    if (executar_menu(&in) == MENU_SAIR) {
        entrada_parar(&in);
        encerrar_hardware_graficos();
        return 0;
    }

    ContextoJogo ctx;
    memset(&ctx, 0, sizeof(ctx));
    reiniciar_jogo(&ctx);

    const long long alvo_frame_ns = 16666667LL; /* ~60 FPS */
    long long t_fps_ini = agora_ns();
    int frames_cont = 0;

    while (1) {
        long long t_ini = agora_ns();

        Snapshot snap;
        entrada_ler(&in, &snap);
        if (snap.sair) break;

        if (snap.clicks_p > 0) {
            int acao = executar_menu_pause(&in);

            if (acao == MENU_PAUSE_SAIR) {
                break;
            }
            if (acao == MENU_PAUSE_INICIO) {
                if (executar_menu(&in) == MENU_SAIR) {
                    break;
                }
                if (reiniciar_jogo(&ctx) != 0) {
                    break;
                }
                entrada_ler(&in, &snap);
                t_fps_ini = agora_ns();
                frames_cont = 0;
                continue;
            }

            /* MENU_PAUSE_VOLTAR: restaura o mapa atual e continua de onde parou */
            atualizar_viewport_hardware(&ctx.mapas[ctx.mapa_atual_id],
                                        ctx.cam_x, ctx.cam_y, 1);
            renderizar_frame_jogo(&ctx);
            entrada_ler(&in, &snap);
            t_fps_ini = agora_ns();
            frames_cont = 0;
            continue;
        }

        atualizar_frame_jogo(&ctx, &in, &snap);
        renderizar_frame_jogo(&ctx);

        if (ctx.motivo_fim != FIM_NENHUM) {
            if (executar_menu_final(&in, ctx.pontuacao, ctx.motivo_fim) == MENU_FINAL_SAIR) {
                break;
            }
            if (executar_menu(&in) == MENU_SAIR) {
                break;
            }
            if (reiniciar_jogo(&ctx) != 0) {
                break;
            }
            entrada_ler(&in, &snap);
            t_fps_ini = agora_ns();
            frames_cont = 0;
            continue;
        }

        frames_cont++;
        long long agora = agora_ns();
        if (agora - t_fps_ini >= 5000000LL) {
            ctx.fps_atual = (int)((frames_cont * 1000000000LL) / (agora - t_fps_ini));
            frames_cont = 0;
            t_fps_ini = agora;

            printf("\rFPS: %3d   \nc", ctx.fps_atual);
            fflush(stdout);
        }

        long long gasto = agora_ns() - t_ini;
        if (gasto < alvo_frame_ns) {
            struct timespec req;
            req.tv_sec  = 0;
            req.tv_nsec = (long)(alvo_frame_ns - gasto);
            nanosleep(&req, NULL);
        }
    }

    limpar_sprites_dinamicos();
    entrada_parar(&in);
    encerrar_hardware_graficos();
    return 0;
}