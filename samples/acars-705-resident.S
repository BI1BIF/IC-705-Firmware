.syntax unified
.arm
.fpu neon
.text

/* Preserve the original PCM and frame tail-hook contracts. */
.macro bridge name, state, entry, prior, pcm
.global \name
\name:
    push {r0-r3,ip,lr}
    mrs r0,cpsr
    push {r0,r1}
    ldr r0,=\state
    .if \pcm
        ldrb r0,[r0]
        cmp r0,#2
        bne 1f
    .else
        ldr r0,[r0]
        cmp r0,#0
        beq 1f
    .endif
    add r0,sp,#40
    vpush {d0-d7}
    vpush {d16-d31}
    vmrs r1,fpscr
    push {r1,r2}
    bl \entry
    pop {r1,r2}
    vmsr fpscr,r1
    vpop {d16-d31}
    vpop {d0-d7}
1:  pop {r0,r1}
    msr APSR_nzcvqg,r0
    pop {r0-r3,ip,lr}
    b \prior
.endm

bridge acars_pcm_hook, acars_owner, acars_gate_pcm, acars_stock_pcm, 1
bridge acars_frame_hook, acars_image, acars_gate_frame, acars_stock_frame, 0

.section .note.GNU-stack,"",%progbits
