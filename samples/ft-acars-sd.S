.syntax unified
.cpu cortex-a9
.arm
.global sd_app_outer_input
sd_app_outer_input:
    push {r0-r3,ip,lr}
    blx sd_app_poll
    pop {r0-r3,ip,lr}
    ldr pc,=previous_input

.global sd_app_unmount_hook
sd_app_unmount_hook:
    push {r0-r3,ip,lr}
    mrs r2,cpsr
    push {r2,r3}
    mov r1,r0
    mov r0,r5
    blx sd_app_unmounted
    pop {r2,r3}
    msr cpsr_f,r2
    pop {r0-r3,ip,lr}
    ldr pc,=unmount_next

.thumb
.thumb_func
.global ft_touch_resume
ft_touch_resume:
    ldr r3,=0x203e1f00
    push.w {r4-r8,lr}
    ldr pc,=0x20374343
.ltorg
.section .note.GNU-stack,"",%progbits
