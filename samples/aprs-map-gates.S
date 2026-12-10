.syntax unified
.arm
.text

.global map_frame_gate
map_frame_gate:
    push {r0-r4,lr}
    mov r0,#1
    bl net_loader_map_frame
    cmp r0,#0
    pop {r0-r4,lr}
    movne r0,#0
    bxne lr
    push {r4,lr}
    bl map_stock_frame
    push {r0-r3,r12,lr}
    mov r0,#0
    bl net_loader_map_frame
    pop {r0-r3,r12,lr}
    pop {r4,pc}

.macro map_input name, handler, stock, handled
.global \name
\name:
    push {r0-r3,r12,lr}
    mrs r1,apsr
    push {r0,r1}
    bl \handler
    cmp r0,#0
    pop {r0,r1}
    bne 1f
    msr APSR_nzcvqg,r1
    pop {r0-r3,r12,lr}
    ldr pc,=\stock
1:
    msr APSR_nzcvqg,r1
    pop {r0-r3,r12,lr}
    \handled
.endm
.macro consume_touch
    mov r0,#0
    ldr pc,=map_touch_resume
.endm
.macro consume_key
    mov r0,#0
    bx lr
.endm

map_input map_touch_gate, net_loader_map_touch, map_stock_touch, consume_touch
map_input map_key_gate, net_loader_map_key, map_stock_key, consume_key

map_stock_frame:
    ldr pc,=map_previous_frame

