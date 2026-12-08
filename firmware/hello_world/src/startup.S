.syntax unified
.cpu cortex-m4
.thumb

.section .isr_vector,"a",%progbits
.balign 512
.global vector_table
vector_table:
    .word _estack, Reset_Handler
    /* NMI, HardFault, MemManage, BusFault, UsageFault */
    .rept 5
    .word Default_Handler
    .endr
    .word 0, 0, 0, 0
    /* SVCall, Debug Monitor, reserved, PendSV, SysTick */
    .word Default_Handler, Default_Handler, 0, Default_Handler, Default_Handler
    /* STM32F407 external IRQs 0..81. This demo uses polling. */
    .rept 82
    .word Default_Handler
    .endr

.section .text.Reset_Handler,"ax",%progbits
.global Reset_Handler
.type Reset_Handler,%function
.thumb_func
Reset_Handler:
    ldr r0, =0xE000ED08
    ldr r1, =vector_table
    str r1, [r0]
    dsb
    isb
    ldr r0, =_sidata
    ldr r1, =_sdata
    ldr r2, =_edata
copy_data:
    cmp r1, r2
    bhs init_bss
    ldr r3, [r0], #4
    str r3, [r1], #4
    b copy_data
init_bss:
    ldr r1, =_sbss
    ldr r2, =_ebss
    movs r3, #0
zero_bss:
    cmp r1, r2
    bhs start_main
    str r3, [r1], #4
    b zero_bss
start_main:
    bl main
    b Default_Handler
.size Reset_Handler, .-Reset_Handler

.section .text.Default_Handler,"ax",%progbits
.type Default_Handler,%function
.thumb_func
Default_Handler:
    b Default_Handler
.size Default_Handler, .-Default_Handler
