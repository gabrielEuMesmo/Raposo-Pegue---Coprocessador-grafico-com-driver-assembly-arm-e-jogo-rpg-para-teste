    .syntax unified
    .arch armv7-a
    .arm
    .text
    .align 2

    #include "hps_0.h"

    .equ SYS_OPEN,      5
    .equ SYS_CLOSE,     6
    .equ SYS_MMAP2,     192
    .equ SYS_MUNMAP,    91

    .equ O_RDWR_SYNC,     0x101002
    .equ PROT_READ_WRITE, 3
    .equ MAP_SHARED,      1

    .equ HW_REGS_BASE,    0xFF200000
    .equ HW_REGS_SPAN,    0x00200000

    .global abrir_memoria
    .type   abrir_memoria, %function
    .global fechar_memoria
    .type   fechar_memoria, %function
    .global enviar_instrucao
    .type   enviar_instrucao, %function

    .global enviar_reset
    .type   enviar_reset, %function
    .global enviar_sprite_info
    .type   enviar_sprite_info, %function
    .global enviar_sprite_config
    .type   enviar_sprite_config, %function
    .global enviar_pol_info
    .type   enviar_pol_info, %function
    .global enviar_pol_config
    .type   enviar_pol_config, %function
    .global enviar_bg_info
    .type   enviar_bg_info, %function
    .global enviar_toggle_layer
    .type   enviar_toggle_layer, %function
    .global enviar_escrita_mem
    .type   enviar_escrita_mem, %function

    .extern puts
    .extern printf
    .extern fflush

abrir_memoria:
    push {r4, r5, r6, r7, r8, lr}

    ldr r0, =dev_mem_path
    ldr r1, =O_RDWR_SYNC
    mov r2, #0
    mov r7, #SYS_OPEN
    svc #0

    cmn r0, #4096
    bcs erro_abrir

    mov r6, r0
    ldr r1, =g_fd
    str r6, [r1]

    mov r0, #0
    ldr r1, =HW_REGS_SPAN
    mov r2, #PROT_READ_WRITE
    mov r3, #MAP_SHARED
    mov r4, r6
    ldr r5, =HW_REGS_BASE
    lsr r5, r5, #12
    mov r7, #SYS_MMAP2
    svc #0

    cmn r0, #4096
    bcs erro_mmap

    ldr r1, =g_virtual_base
    str r0, [r1]
    pop {r4, r5, r6, r7, r8, pc}    @ r0 ja contem o ponteiro

erro_mmap:
    ldr r0, =msg_err_mmap
    bl puts
    mov r0, r6
    mov r7, #SYS_CLOSE
    svc #0
    mvn r0, #0
    ldr r1, =g_fd
    str r0, [r1]
    b erro_retorno

erro_abrir:
    ldr r0, =msg_err_open
    bl puts

erro_retorno:
    mov r0, #-1
    pop {r4, r5, r6, r7, r8, pc}

    .ltorg
@ =============================================================================
@ fechar_memoria
@ Entrada: nenhuma (usa g_virtual_base e g_fd)
@ =============================================================================
fechar_memoria:
    push {r4, r5, r7, lr}

    ldr r5, =g_virtual_base
    ldr r0, [r5]                   @ r0 = virtual_base
    ldr r1, =HW_REGS_SPAN
    mov r7, #SYS_MUNMAP
    svc #0

    mov r0, #0
    str r0, [r5]                   @ g_virtual_base = 0

    ldr r4, =g_fd
    ldr r0, [r4]                   @ r0 = fd
    mov r7, #SYS_CLOSE
    svc #0

    mvn r0, #0
    str r0, [r4]                   @ g_fd = -1

    pop {r4, r5, r7, pc}

@ =============================================================================
@ enviar_instrucao
@ Entrada: r0 -> instrucao, r1 -> virtual_base
@ Usa apenas r2 (scratch). Nao chama funcoes, entao nao precisa de pilha.
@ =============================================================================
enviar_instrucao:
wait_ready:
    ldr r2, [r1, #(PIO_READY_BASE & 0x1FFFFF)]
    cmp r2, #0
    beq wait_ready

    str r0, [r1, #(PIO_INST_BASE & 0x1FFFFF)]
    mov r2, #1
    str r2, [r1, #(PIO_ATIVA_BASE & 0x1FFFFF)]

wait_valid_1:
    ldr r2, [r1, #(PIO_VALID_BASE & 0x1FFFFF)]
    cmp r2, #0
    beq wait_valid_1

    mov r2, #1
    str r2, [r1, #(PIO_CLEAR_BASE & 0x1FFFFF)]
    mov r2, #0
    str r2, [r1, #(PIO_ATIVA_BASE & 0x1FFFFF)]

wait_valid_0:
    ldr r2, [r1, #(PIO_VALID_BASE & 0x1FFFFF)]
    cmp r2, #1
    beq wait_valid_0

    mov r2, #0
    str r2, [r1, #(PIO_CLEAR_BASE & 0x1FFFFF)]
    bx lr

    .ltorg
@ =============================================================================
@ Funcoes de instrucao: montam a palavra de 32 bits e chamam enviar_instrucao
@ (tail call: o lr do chamador e preservado)
@ =============================================================================
@ void enviar_escrita_mem(data, address)
@ opcode 000 (bits 31:29) | tipo_mem (bit 28) | address (bits 21:8) | data (bits 7:0)
enviar_escrita_mem:
    mov r12, #(0 << 29)            @ opcode 000
    bfi r12, r2, #28, #1           @ tipo_mem -> bit 28 (1 = Sprite, 0 = Tile)
    bfi r12, r0, #0, #8            @ data    -> bits 7:0
    bfi r12, r1, #8, #14           @ address -> bits 21:8
    mov r0, r12
    ldr r1, =g_virtual_base
    ldr r1, [r1]
    b   enviar_instrucao
@ void enviar_reset(void)
enviar_reset:
    mov r0, #(1 << 29)
    ldr r1, =g_virtual_base
    ldr r1, [r1]
    b   enviar_instrucao

@ void enviar_sprite_info(camada, id, x, y)
enviar_sprite_info:
    mov r12, #(2 << 29)
    bfi r12, r0, #23, #6
    bfi r12, r1, #17, #6
    bfi r12, r2, #8,  #9
    bfi r12, r3, #0,  #8
    mov r0, r12
    ldr r1, =g_virtual_base
    ldr r1, [r1]
    b   enviar_instrucao

@ void enviar_sprite_config(camada, visivel, flipx, flipy)
enviar_sprite_config:
    mov r12, #(3 << 29)
    bfi r12, r0, #3, #6
    bfi r12, r1, #2, #1
    bfi r12, r2, #1, #1
    bfi r12, r3, #0, #1
    mov r0, r12
    ldr r1, =g_virtual_base
    ldr r1, [r1]
    b   enviar_instrucao

@ void enviar_pol_info(camada, vertice, x, y)
enviar_pol_info:
    mov r12, #(4 << 29)
    bfi r12, r0, #19, #4
    bfi r12, r1, #17, #2
    bfi r12, r2, #8,  #9
    bfi r12, r3, #0,  #8
    mov r0, r12
    ldr r1, =g_virtual_base
    ldr r1, [r1]
    b   enviar_instrucao

@ void enviar_pol_config(camada, visivel, trapezio, cor)
enviar_pol_config:
    mov r12, #(5 << 29)
    bfi r12, r0, #10, #4
    bfi r12, r1, #9,  #1
    bfi r12, r2, #8,  #1
    bfi r12, r3, #0,  #8
    mov r0, r12
    ldr r1, =g_virtual_base
    ldr r1, [r1]
    b   enviar_instrucao

@ void enviar_bg_info(funcao, roll, x, y, cor)   cor = 5o arg, em [sp]
enviar_bg_info:
    mov r12, #(6 << 29)
    bfi r12, r0, #21, #1
    bfi r12, r1, #19, #2
    bfi r12, r2, #13, #6
    bfi r12, r3, #8,  #5
    ldr r0, [sp]                   @ cor (sp ainda e o do chamador)
    bfi r12, r0, #0,  #8
    mov r0, r12
    ldr r1, =g_virtual_base
    ldr r1, [r1]
    b   enviar_instrucao

@ void enviar_toggle_layer(layer)
@ opcode 7 | layer[0]
enviar_toggle_layer:
    mov r12, #(7 << 29)
    bfi r12, r0, #0, #1            @ layer & 1
    mov r0, r12
    ldr r1, =g_virtual_base
    ldr r1, [r1]
    b   enviar_instrucao

    .ltorg

@ =============================================================================
@ Dados
@ =============================================================================
    .data
    .align 2
    .global g_virtual_base
g_virtual_base:
    .word 0
g_fd:
    .word -1
    .section .rodata
dev_mem_path:     .asciz "/dev/mem"


msg_err_open:     .asciz "[ASM abrir_memoria] ERRO na chamada sys_open!"
msg_err_mmap:     .asciz "[ASM abrir_memoria] ERRO na chamada sys_mmap2!"


    .section .note.GNU-stack,"",%progbits
