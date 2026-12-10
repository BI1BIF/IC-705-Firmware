.syntax unified
.arm
.text

/* Preserve the original handler entry when the full map does not consume a turn. */
.macro panel_encoder name, id, stock_prologue, resume
.global \name
\name:
    push {r0-r3,r12,lr}
    mrs r1,apsr
    push {r0,r1}
    mov r0,#\id
    bl map_host_encoder
    cmp r0,#0
    pop {r0,r1}
    bne 1f
    msr APSR_nzcvqg,r1
    pop {r0-r3,r12,lr}
    .word \stock_prologue
    ldr pc,=\resume
1:
    msr APSR_nzcvqg,r1
    pop {r0-r3,r12,lr}
    bx lr
.endm

panel_encoder map_pbt_gate,   0, 0xe92d41f0, map_stock_pbt
panel_encoder map_sql_gate,   1, 0xe92d5ff0, map_stock_sql
panel_encoder map_multi_gate, 2, 0xe92d4ff8, map_stock_multi
