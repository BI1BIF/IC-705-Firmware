/* Early, stack-bounded loader for the private shared-resource experiment.
 * It runs before the OEM scatter routines and MMU setup. No flash writes.
 */
#include "native_boot.h"
.syntax unified
.cpu cortex-a9
.thumb
.text
.thumb_func
.global sat_boot
sat_boot:
 ldr r0,=0x2081ef00
 mov r1,sp
 mov sp,r0
 push {r1,r6-r11,lr}
 ldr r6,=SAT_STREAM0
 ldr r7,=SAT_BOUNDARY
 ldr r8,=0x20800000
 mov r10,r8
 ldr r9,=SAT_IMAGE_END
 movs r5,#0
next:
 cmp r8,r9
 bhs zero
 cmp r5,#0
 bne token
 bl getbyte
 mov r4,r0
 movs r5,#8
token:
 tst r4,#1
 beq match
 bl getbyte
 strb r0,[r8],#1
 b advance
match:
 bl getbyte
 mov r1,r0
 bl getbyte
 and r2,r0,#15
 adds r2,#3
 and r0,r0,#240
 orr r1,r1,r0,lsl #4
 sub r3,r8,r10
 addw r3,r3,#0xfee
 subs r3,r3,r1
 ubfx r3,r3,#0,#12
 cmp r3,#0
 it eq
 moveq r3,#4096
 sub r3,r8,r3
copy:
 ldrb r0,[r3],#1
 strb r0,[r8],#1
 subs r2,#1
 bne copy
advance:
 lsrs r4,#1
 subs r5,#1
 b next
zero:
 ldr r2,=SAT_MEMORY_END
 movs r3,#0
zero_loop:
 cmp r8,r2
 bhs flush
 str r3,[r8],#4
 b zero_loop
flush:
 mov r1,r10
 ldr r2,=SAT_IMAGE_END
flush_loop:
 mcr p15,0,r1,c7,c11,1
 add r1,#32
 cmp r1,r2
 blo flush_loop
 dsb sy
 movs r1,#0
 mcr p15,0,r1,c7,c5,0
 dsb sy
 isb
 pop {r1,r6-r11,lr}
 mov sp,r1
 ldr r4,=SAT_SCATTER_PREVIOUS
 ldr r5,=SAT_SCATTER_END
 bx lr
getbyte:
 cmp r6,r7
 bne readbyte
 ldr r6,=SAT_STREAM1
 movs r7,#0
readbyte:
 ldrb r0,[r6],#1
 bx lr
