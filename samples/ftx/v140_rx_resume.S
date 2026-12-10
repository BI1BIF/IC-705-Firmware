/* Resume a freshly opened FT receiver during the silent start of a slot. */
.syntax unified
.cpu cortex-a9
.thumb

.equ phase,       0x20827e80
.equ read_count,  0x20827ed0
.equ slot_gaps,   0x20827e84
.equ slot_id,     0x20827e78
.equ aligned,     0x20827edc
.equ receiving,  0x20827ee4
.equ filled,     0x20827e70
.equ ftx_memory, 0x20827f30
.equ max_prefix, 2400              /* 300 ms at 8 kHz, including worker wake latency. */
.equ native_slot_begin,    0x20372763
.equ native_slot_continue, 0x203727b5
.equ stock_slot_gate,      0x20820081
.equ operating_rx_allowed,0x2081fa15
.equ divmod,               0x2037fb4d
.equ fill_bytes,           0x20373c8b

.section .text.resume,"ax"
.thumb_func
resume_begin:
    ldr     r4,=phase
    ldr     r4,[r4]
    cbz     r4,old_gate
    cmp     r4,#max_prefix
    bhi     old_gate
    ldr     r0,=read_count
    ldr     r0,[r0]
    cmp     r0,#1
    bne     old_gate
    ldr     r0,=slot_gaps
    ldr     r0,[r0]
    cbnz    r0,old_gate
    ldr     r5,=aligned
    ldr     r0,[r5]
    cbnz    r0,old_gate
    ldr     r0,=slot_id
    ldr     r0,[r0]
    ldr     ip,=operating_rx_allowed
    blx     ip
    cbz     r0,old_gate
    movs    r4,#0                 /* Original monitor reset takes zero in r4. */
    ldr.w   pc,=native_slot_begin
old_gate:
    ldr.w   pc,=stock_slot_gate

.thumb_func
resume_finish:
    ldr     r4,=phase
    ldr     r4,[r4]
    cbz     r4,1f
    ldr     r0,=receiving
    ldr     r0,[r0]
    cbz     r0,1f
    push    {r4-r6,lr}
    /* Pre-fill silence with the equivalent zero-energy FFT bins and the
       remaining PCM prefix. This preserves the UTC phase and slot deadline. */
    ldr     r6,=ftx_memory
    ldr     r6,[r6]
    add.w   r6,r6,#0xa000
    mov     r0,r4
    ldr.w   r1,[r6,#0x368]        /* plan.block_size */
    ldr     ip,=divmod
    blx     ip
    ldr     r2,=filled
    str     r1,[r2]
    str.w   r0,[r6,#0x384]        /* plan.wf.num_blocks */
    ldr.w   r2,[r6,#0x398]        /* plan.wf.block_stride */
    muls    r2,r0,r2
    mov     r5,r1
    ldr.w   r0,[r6,#0x394]        /* plan.wf.mag */
    movs    r1,#0
    ldr     ip,=fill_bytes
    blx     ip
    ldr.w   r0,[r6,#0x358]        /* PCM block buffer */
    movs    r1,#0
    lsls    r2,r5,#2
    ldr     ip,=fill_bytes
    blx     ip
    pop.w   {r4-r6,lr}
1:  movs    r3,#1
    str     r3,[r5,#0]
    ldr.w   pc,=native_slot_continue
.ltorg

.section .hook.begin,"ax"
    b.w resume_begin

.section .hook.finish,"ax"
    b.w resume_finish
