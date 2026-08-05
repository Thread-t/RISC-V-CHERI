.globl _start
.globl init
.globl main
.globl trap_handler

_start:
la t0, trap_handler
csrw mtvec, t0
jal init
jal main

loop:
j loop

trap_handler:
    csrr t0, mepc
    addi t0, t0, 4
    csrw mepc, t0
    mret
