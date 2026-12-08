.syntax unified
.cpu cortex-a9
.fpu neon
.arm
.text
.macro save
 push {r0-r3,ip,lr}
 mrs r0,cpsr
 push {r0,r1}
 vpush {d0-d7}
 vpush {d16-d31}
 vmrs r0,fpscr
 push {r0,r1}
.endm
.macro restore
 pop {r0,r1}
 vmsr fpscr,r0
 vpop {d16-d31}
 vpop {d0-d7}
 pop {r0,r1}
 msr APSR_nzcvqg,r0
 pop {r0-r3,ip,lr}
.endm
.global sat_frame_bridge,sat_input_bridge,sat_touch_bridge,sat_quick_bridge,sat_prepare_bridge
sat_quick_bridge:
 ldr ip,=sat_quick
 bx ip
sat_frame_bridge:
 /* These are inline branch hooks: chain with B, never call a continuation. */
 save
 bl sat_frame
 restore
 b previous_frame
sat_input_bridge:
 save
 bl sat_input
 restore
 b previous_input
sat_prepare_bridge:
 save
 bl sat_prepare
 restore
 b previous_prepare
sat_touch_bridge:
 save
 bl sat_touch
 cmp r0,#0
 beq 1f
 restore
 mov r0,#0
 ldr pc,=touch_consumed
1:
 restore
 b previous_touch
