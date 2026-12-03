/* ============================================================================
 * driver.h - Interface C para o driver Assembly (driver.S) do Coprocessador
 *
 * Responsabilidade:
 *   Declarar as funcoes de baixo nivel implementadas em ARMv7 Assembly
 *   (driver.S) que mapeiam a ponte Lightweight HPS-to-FPGA (/dev/mem) e
 *   enviam palavras de instrucao de 32 bits via handshake PIO.
 * ============================================================================ */
#ifndef DRIVER_H
#define DRIVER_H

#include <stdint.h>

/* Tamanho da janela de mapeamento dos perifericos HPS-to-FPGA (2 MB) */
#define HW_REGS_SPAN  0x00200000
#define HW_REGS_MASK  (HW_REGS_SPAN - 1)

/* Tipos de memoria de destino para enviar_escrita_mem (bit 28 da instrucao) */
#define MEM_DEST_TILE    0
#define MEM_DEST_SPRITE  1

/* Ponteiro base virtual mapeado em driver.S */
extern void *g_virtual_base;

/* --- Gerenciamento de memoria fisica (/dev/mem) --- */
void *abrir_memoria(void);
void  fechar_memoria(void);

/* --- Protocolo de envio bruto via PIO --- */
void  enviar_instrucao(uint32_t instrucao, void *virtual_base);

/* --- Instrucoes especificas da ISA do Coprocessador Grafico --- */
void  enviar_escrita_mem(uint32_t data, uint32_t address, uint32_t mem);
void  enviar_reset(void);
void  enviar_sprite_info(uint32_t camada, uint32_t id, uint32_t x, uint32_t y);
void  enviar_sprite_config(uint32_t camada, uint32_t visivel, uint32_t flipx, uint32_t flipy);
void  enviar_pol_info(uint32_t camada, uint32_t vertice, uint32_t x, uint32_t y);
void  enviar_pol_config(uint32_t camada, uint32_t visivel, uint32_t trapezio, uint32_t cor);
void  enviar_bg_info(uint32_t funcao, uint32_t roll, uint32_t x, uint32_t y, uint32_t cor);
void  enviar_toggle_layer(uint32_t layer);

#endif /* DRIVER_H */