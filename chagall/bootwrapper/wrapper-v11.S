.syntax unified
.arch armv7-a
.arm

.section .text
.global _start

_start:
    .rept 8
    mov r0, r0
    .endr

    b bootcheck

    .word 0x016f2818
    .word 0
    .word image_end - _start

bootcheck:
    /* Verify MMU and D-cache are enabled */
    mrc p15, 0, r3, c1, c0, 0
    and r3, r3, #5
    cmp r3, #5
    bne halt

    /* First page: log header */
    ldr r3, =0x25fff000

    /* End of log buffer (exclusive) */
    ldr r5, =0x26200000

check_page:
    /* ATS1CPW: privileged write translation */
    mcr p15, 0, r3, c7, c8, 1
    isb

    /* Read PAR */
    mrc p15, 0, r4, c7, c4, 0

    /* Reject translation faults */
    tst r4, #1
    bne halt

    /* Reject long-descriptor format */
    tst r4, #0x800
    bne halt

    /* Reject supersection format */
    tst r4, #2
    bne halt

    /* Extract physical page address */
    lsr r4, r4, #12
    lsl r4, r4, #12

    /* Require identity mapping */
    cmp r3, r4
    bne halt

    /* Next 4 KiB page */
    add r3, r3, #4096
    cmp r3, r5
    blo check_page

    /* Verify Samsung log magic */
    ldr r3, =0x25fffff8
    ldr r4, [r3]
    ldr r5, =0x4d474f4c
    cmp r4, r5
    beq boottrace

halt:
    b halt


boottrace:
    /* Preserve boot parameters in r0-r2.
     * No stack required.
     * r8  = log base
     * r9  = log write pointer
     * r10 = ring mask
     */

    ldr r8, =0x26000000
    ldr r9, [r8, #-4]
    ldr r10, =0x001fffff

    adrl r3, msg_start
    bl put_string

    adrl r3, msg_sctlr
    mrc p15, 0, r4, c1, c0, 0
    bl put_register

    adrl r3, msg_cpsr
    mrs r4, cpsr
    bl put_register

    adrl r3, msg_ttbr0
    mrc p15, 0, r4, c2, c0, 0
    bl put_register

    adrl r3, msg_ttbr1
    mrc p15, 0, r4, c2, c0, 1
    bl put_register

    adrl r3, msg_ttbcr
    mrc p15, 0, r4, c2, c0, 2
    bl put_register

    adrl r3, msg_dacr
    mrc p15, 0, r4, c3, c0, 0
    bl put_register

    adrl r3, msg_midr
    mrc p15, 0, r4, c0, c0, 0
    bl put_register

    adrl r3, msg_mpidr
    mrc p15, 0, r4, c0, c0, 5
    bl put_register

    adrl r3, msg_actlr
    mrc p15, 0, r4, c1, c0, 1
    bl put_register

    adrl r3, msg_pc
    adrl r4, _start
    bl put_register

    adrl r3, msg_r0
    mov r4, r0
    bl put_register

    adrl r3, msg_r1
    mov r4, r1
    bl put_register

    adrl r3, msg_r2
    mov r4, r2
    bl put_register

    adrl r3, msg_logptr
    ldr r4, [r8, #-4]
    bl put_register

    adrl r3, msg_end
    bl put_string

    b normalize_boot

commit_log:
    /* Commit log contents before updating pointer */
    dsb sy
    str r9, [r8, #-4]

    /* Clean log header to point of coherency */
    sub r3, r8, #4
    mcr p15, 0, r3, c7, c10, 1

    dsb sy
    isb

    b original_kernel

/* Write one character.
 * Input: r5
 * Clobbers: r6, r7
 */
put_char:
    and r6, r9, r10
    add r7, r8, r6
    strb r5, [r7]

    /* Clean written cache line by virtual address */
    mcr p15, 0, r7, c7, c10, 1

    add r9, r9, #1
    bx lr

/* Write zero-terminated string.
 * Input: r3
 */
put_string:
    mov r11, lr
1:
    ldrb r5, [r3], #1
    cmp r5, #0
    beq 2f
    bl put_char
    b 1b
2:
    bx r11

/* Write register name and hexadecimal value.
 * Input: r3 = label, r4 = value
 */
put_register:
    mov r12, lr
    bl put_string

    mov r3, #28
3:
    mov r5, r4, lsr r3
    and r5, r5, #15
    cmp r5, #9
    addls r5, r5, #48
    addhi r5, r5, #55
    bl put_char

    subs r3, r3, #4
    bpl 3b

    mov r5, #10
    bl put_char

    bx r12

msg_start:  .asciz "\nCHAGALL_BOOTTRACE_V11_BEGIN\n"
msg_sctlr:  .asciz "SCTLR  = 0x"
msg_cpsr:   .asciz "CPSR   = 0x"
msg_ttbr0:  .asciz "TTBR0  = 0x"
msg_ttbr1:  .asciz "TTBR1  = 0x"
msg_ttbcr:  .asciz "TTBCR  = 0x"
msg_dacr:   .asciz "DACR   = 0x"
msg_midr:   .asciz "MIDR   = 0x"
msg_mpidr:  .asciz "MPIDR  = 0x"
msg_actlr:  .asciz "ACTLR  = 0x"
msg_pc:     .asciz "PC     = 0x"
msg_r0:     .asciz "R0     = 0x"
msg_r1:     .asciz "R1     = 0x"
msg_r2:     .asciz "R2     = 0x"
msg_logptr: .asciz "LOGPTR = 0x"
msg_end:    .asciz "CHAGALL_BOOTTRACE_V11_END\n"

    .balign 4



    .balign 4

normalize_boot:
    cpsid if

    adrl r3, msg_normalize_begin
    bl put_string

    /* Require SVC mode. */
    mrs r4, cpsr
    and r4, r4, #0x1f
    cmp r4, #0x13
    bne normalize_skip

    /* Require expected wrapper load address. */
    adrl r3, _start
    ldr r4, =0x20008000
    cmp r3, r4
    bne normalize_skip

    /* Check wrapper and original kernel entry pages. */
    adrl r3, _start
    adrl r5, original_kernel
    add r5, r5, #4096

normalize_check_page:
    mcr p15, 0, r3, c7, c8, 0
    isb
    mrc p15, 0, r4, c7, c4, 0

    tst r4, #1
    bne normalize_skip
    tst r4, #0x800
    bne normalize_skip
    tst r4, #2
    bne normalize_skip

    lsr r4, r4, #12
    lsl r4, r4, #12

    cmp r3, r4
    bne normalize_skip

    add r3, r3, #4096
    cmp r3, r5
    blo normalize_check_page

    /* Check cache hierarchy information. */
    adrl r3, msg_clidr
    mrc p15, 1, r4, c0, c0, 1
    bl put_register

    adrl r3, msg_ctr
    mrc p15, 0, r4, c0, c0, 1
    bl put_register

    adrl r3, msg_mmfr1
    mrc p15, 0, r4, c0, c1, 5
    bl put_register

    adrl r3, msg_before
    mrc p15, 0, r4, c1, c0, 0
    bl put_register

    /* Save boot parameters and log cursor. */
    adrl r3, saved_state
    stmia r3, {r0-r2, r8-r10}

    /* Clean saved state to point of coherency. */
    mcr p15, 0, r3, c7, c10, 1
    add r3, r3, #20
    mcr p15, 0, r3, c7, c10, 1
    dsb sy

    /* Commit diagnostic log before changing CPU state. */
    str r9, [r8, #-4]
    sub r3, r8, #4
    mcr p15, 0, r3, c7, c10, 1
    dsb sy

    /* Clean and invalidate all data/unified cache levels. */
    bl flush_all_dcache

    /*
     * No stack or data writes between cache flush
     * and SCTLR modification.
     */
    dsb sy
    mrc p15, 0, r3, c1, c0, 0
    bic r3, r3, #5
    bic r3, r3, #0x1000
    mcr p15, 0, r3, c1, c0, 0
    isb

    /* Invalidate TLB, instruction cache and predictor. */
    mov r3, #0
    mcr p15, 0, r3, c8, c7, 0
    mcr p15, 0, r3, c7, c5, 0
    mcr p15, 0, r3, c7, c5, 6
    dsb sy
    isb

    /* Restore boot parameters and log cursor. */
    adrl r3, saved_state
    ldmia r3, {r0-r2, r8-r10}

    /* Log SCTLR after disabling MMU and caches. */
    adrl r3, msg_after
    mrc p15, 0, r4, c1, c0, 0
    bl put_register

    adrl r3, msg_normalize_end
    bl put_string

    b commit_log

normalize_skip:
    adrl r3, msg_normalize_skip
    bl put_string
    b commit_log


/*
 * Stackless ARMv7 set/way cache maintenance.
 * Based on Samsung's hierarchical cache flush algorithm.
 * Clobbers r0-r12. Preserves lr.
 */
flush_all_dcache:
    dsb sy

    mrc p15, 1, r0, c0, c0, 1
    and r3, r0, #0x07000000
    lsr r3, r3, #23
    cmp r3, #0
    beq flush_finished

    mov r10, #0

flush_level:
    add r2, r10, r10, lsr #1
    mov r1, r0, lsr r2
    and r1, r1, #7
    cmp r1, #2
    blo flush_next_level

    mcr p15, 2, r10, c0, c0, 0
    isb

    mrc p15, 1, r1, c0, c0, 0

    and r2, r1, #7
    add r2, r2, #4

    ubfx r4, r1, #3, #10
    clz r5, r4

    ubfx r7, r1, #13, #15

flush_set:
    mov r9, r4

flush_way:
    orr r11, r10, r9, lsl r5
    orr r11, r11, r7, lsl r2

    mcr p15, 0, r11, c7, c14, 2

    subs r9, r9, #1
    bpl flush_way

    subs r7, r7, #1
    bpl flush_set

    dsb sy

flush_next_level:
    add r10, r10, #2
    cmp r10, r3
    blo flush_level

flush_finished:
    mov r10, #0
    mcr p15, 2, r10, c0, c0, 0
    dsb sy
    isb
    bx lr


msg_normalize_begin:
    .asciz "\nCHAGALL_NORMALIZE_V11_BEGIN\n"

msg_clidr:
    .asciz "CLIDR        = 0x"

msg_ctr:
    .asciz "CTR          = 0x"

msg_mmfr1:
    .asciz "ID_MMFR1     = 0x"

msg_before:
    .asciz "SCTLR_BEFORE = 0x"

msg_after:
    .asciz "SCTLR_AFTER  = 0x"

msg_normalize_end:
    .asciz "CHAGALL_NORMALIZE_V11_END\n"

msg_normalize_skip:
    .asciz "CHAGALL_NORMALIZE_V11_SKIPPED\n"

    .balign 64, 0
saved_state:
    .space 64, 0

    .balign 4

    .ltorg
    .balign 4096, 0

original_kernel:
    .incbin "/opt/chagall/backup/twrp-original/recovery-unpacked/zImage"

image_end:
