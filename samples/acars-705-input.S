.syntax unified
.arm
.text

.macro dispatch handler, fallback
    push {r0-r3,ip,lr}
    bl \handler
    cmp r0,#0
    pop {r0-r3,ip,lr}
    movne r0,#4
    bxne lr
    \fallback
.endm

.macro stock_touch
    ldr pc,=acars_stock_touch
.endm

.macro stock_key
    push {r3-r11,lr}
    ldr pc,=acars_stock_key_resume
.endm

.global acars_705_touch_hook
acars_705_touch_hook:
    dispatch acars_705_touch_input,stock_touch

.global acars_705_key_hook
acars_705_key_hook:
    dispatch acars_705_key_input,stock_key

#ifndef ACARS_RESIDENT
.global acars_test_function_action
acars_test_function_action:
    push {r0,lr}
    bl acars_705_function_action
    cmp r0,#0
    pop {r3,lr}
    bxne lr
    mov r0,r3
    ldr pc,=acars_stock_function_action

.global acars_test_function_draw
acars_test_function_draw:
    push {r0,r1,r4,lr}
    bl acars_stock_function_draw
    pop {r0,r1,r4,lr}
    b acars_705_function_draw
#endif

.section .note.GNU-stack,"",%progbits
