/* ============================================================================
 * entrada.h - Captura assincrona de teclado (SSH raw + evdev) e mouse USB
 * ============================================================================ */
#ifndef ENTRADA_H
#define ENTRADA_H

#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <termios.h>
#include <poll.h>
#include <time.h>
#include <pthread.h>
#include <linux/input.h>

#define MAX_EVDEV_FDS    16
#define HOLD_TERMINAL_MS 140

typedef struct {
    pthread_t       thread;
    pthread_mutex_t mtx;
    volatile int    rodando;

    struct termios  orig_termios;
    int             termios_ok;

    int             fds_evdev[MAX_EVDEV_FDS];
    int             num_evdev;

    /* Timestamps (ms) para simular tecla segurada via terminal SSH */
    long long       t_w, t_a, t_s, t_d, t_j, t_k, t_espaco;

    /* Estado real das teclas via /dev/input/event* */
    int             k_w, k_a, k_s, k_d, k_j, k_k, k_espaco;

   /* Estado dos botoes e acumuladores de cliques / movimento do mouse */
    int             b_esq, b_dir;
    int             clicks_esq, clicks_dir, clicks_espaco, clicks_p;
    int             dx, dy;
    int             sair;
} Entrada;

typedef struct {
    int w, a, s, d, j, k;
    int esq, dir, espaco;
    int clicks_esq, clicks_dir, clicks_espaco, clicks_p;
    int dx, dy;
    int sair;
} Snapshot;

static long long entrada_agora_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000LL + (long long)(ts.tv_nsec / 1000000LL);
}

static void entrada_abrir_evdev(Entrada *in) {
    DIR *dir = opendir("/dev/input");
    struct dirent *ent;
    in->num_evdev = 0;
    if (!dir) return;

    while ((ent = readdir(dir)) != NULL && in->num_evdev < MAX_EVDEV_FDS) {
        if (strncmp(ent->d_name, "event", 5) != 0) continue;
        char path[300];
        snprintf(path, sizeof(path), "/dev/input/%s", ent->d_name);
        int fd = open(path, O_RDONLY | O_NONBLOCK);
        if (fd >= 0) {
            in->fds_evdev[in->num_evdev++] = fd;
        }
    }
    closedir(dir);
}

static void *entrada_thread_fn(void *arg) {
    Entrada *in = (Entrada *)arg;
    struct pollfd pfds[MAX_EVDEV_FDS + 1];
    int i;
    ssize_t k;

    while (in->rodando) {
        int nfds = 0;
        if (in->termios_ok) {
            pfds[nfds].fd     = STDIN_FILENO;
            pfds[nfds].events = POLLIN;
            nfds++;
        }
        for (i = 0; i < in->num_evdev; i++) {
            pfds[nfds].fd     = in->fds_evdev[i];
            pfds[nfds].events = POLLIN;
            nfds++;
        }

        if (nfds == 0) {
            struct timespec req = {0, 10000000L};
            nanosleep(&req, NULL);
            continue;
        }

        if (poll(pfds, (nfds_t)nfds, 15) <= 0) continue;

        int idx = 0;
        if (in->termios_ok) {
            if (pfds[idx].revents & POLLIN) {
                char buf[32];
                ssize_t n = read(STDIN_FILENO, buf, sizeof(buf));
                if (n > 0) {
                    long long agora = entrada_agora_ms();
                    pthread_mutex_lock(&in->mtx);
                    for (k = 0; k < n; k++) {
                        char c = buf[k];
                        if (c == 'w' || c == 'W') in->t_w = agora;
                        else if (c == 'a' || c == 'A') in->t_a = agora;
                        else if (c == 's' || c == 'S') in->t_s = agora;
                        else if (c == 'd' || c == 'D') in->t_d = agora;
                        else if (c == 'j' || c == 'J') in->t_j = agora;
                        else if (c == 'k' || c == 'K') in->t_k = agora;
                        else if (c == ' ') {
                            in->t_espaco = agora;
                            in->clicks_espaco++;
                        } else if (c == 'p' || c == 'P' || c == 27) {
                            in->clicks_p++;
                        } else if (c == 3) {
                            in->sair = 1;
                        }
                    }
                    pthread_mutex_unlock(&in->mtx);
                }
            }
            idx++;
        }

        for (i = 0; i < in->num_evdev; i++, idx++) {
            if (pfds[idx].revents & (POLLERR | POLLHUP | POLLNVAL)) {
                if (in->fds_evdev[i] >= 0) {
                    close(in->fds_evdev[i]);
                    in->fds_evdev[i] = -1;
                }
                continue;
            }
            if (!(pfds[idx].revents & POLLIN)) continue;
            struct input_event ev;
            while (read(in->fds_evdev[i], &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
                pthread_mutex_lock(&in->mtx);
                if (ev.type == EV_REL) {
                    if (ev.code == REL_X) in->dx += ev.value;
                    else if (ev.code == REL_Y) in->dy += ev.value;
                } else if (ev.type == EV_KEY) {
                    int val = (ev.value != 0);
                    switch (ev.code) {
                        case KEY_W:     in->k_w = val; break;
                        case KEY_A:     in->k_a = val; break;
                        case KEY_S:     in->k_s = val; break;
                        case KEY_D:     in->k_d = val; break;
                        case KEY_J:     in->k_j = val; break;
                        case KEY_K:     in->k_k = val; break;
                        case KEY_SPACE:
                            in->k_espaco = val;
                            if (ev.value == 1) in->clicks_espaco++;
                            break;
                        case BTN_LEFT:
                            in->b_esq = val;
                            if (ev.value == 1) in->clicks_esq++;
                            break;
                        case BTN_RIGHT:
                            in->b_dir = val;
                            if (ev.value == 1) in->clicks_dir++;
                            break;
                        case KEY_P:
                        case KEY_ESC:
                            if (ev.value == 1) in->clicks_p++;
                            break;
                        default:
                            break;
                    }
                }
                pthread_mutex_unlock(&in->mtx);
            }
        }
    }
    return NULL;
}

static int entrada_iniciar(Entrada *in) {
    memset(in, 0, sizeof(*in));
    pthread_mutex_init(&in->mtx, NULL);

    if (isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &in->orig_termios) == 0) {
        struct termios raw = in->orig_termios;
        raw.c_lflag &= (tcflag_t)~(ICANON | ECHO | ISIG);
        raw.c_cc[VMIN]  = 0;
        raw.c_cc[VTIME] = 0;
        if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0) {
            in->termios_ok = 1;
        }
    }

    entrada_abrir_evdev(in);
    in->rodando = 1;
    if (pthread_create(&in->thread, NULL, entrada_thread_fn, in) != 0) {
        in->rodando = 0;
        return -1;
    }
    return 0;
}
static void entrada_ler(Entrada *in, Snapshot *out) {
    long long agora = entrada_agora_ms();
    memset(out, 0, sizeof(*out));
    pthread_mutex_lock(&in->mtx);

    out->w      = in->k_w || ((agora - in->t_w) < HOLD_TERMINAL_MS);
    out->a      = in->k_a || ((agora - in->t_a) < HOLD_TERMINAL_MS);
    out->s      = in->k_s || ((agora - in->t_s) < HOLD_TERMINAL_MS);
    out->d      = in->k_d || ((agora - in->t_d) < HOLD_TERMINAL_MS);
    out->j      = in->k_j || ((agora - in->t_j) < HOLD_TERMINAL_MS);
    out->k      = in->k_k || ((agora - in->t_k) < HOLD_TERMINAL_MS);
    out->espaco = in->k_espaco || ((agora - in->t_espaco) < HOLD_TERMINAL_MS);

    out->esq           = in->b_esq;
    out->dir           = in->b_dir;
    out->clicks_esq    = in->clicks_esq;
    out->clicks_dir    = in->clicks_dir;
    out->clicks_espaco = in->clicks_espaco;
    out->clicks_p      = in->clicks_p;
    out->dx            = in->dx;
    out->dy            = in->dy;
    out->sair          = in->sair;

    in->clicks_esq    = 0;
    in->clicks_dir    = 0;
    in->clicks_espaco = 0;
    in->clicks_p      = 0;
    in->dx            = 0;
    in->dy            = 0;

    pthread_mutex_unlock(&in->mtx);
}

static void entrada_parar(Entrada *in) {
    int i;
    if (in->rodando) {
        in->rodando = 0;
        pthread_join(in->thread, NULL);
    }
    if (in->termios_ok) {
        tcflush(STDIN_FILENO, TCIFLUSH);
        tcsetattr(STDIN_FILENO, TCSANOW, &in->orig_termios);
        in->termios_ok = 0;
    }
    for (i = 0; i < in->num_evdev; i++) {
        if (in->fds_evdev[i] >= 0) close(in->fds_evdev[i]);
    }
    pthread_mutex_destroy(&in->mtx);
}

#endif /* ENTRADA_H */