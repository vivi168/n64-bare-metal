.set noat
.set noreorder

.section .ivt, "ax", @progbits
    .org 0x0   /* TLB refill, 32 bits task */
    j inthandler

    .org 0x80   /* XTLB refill, 64 bits task */
    j inthandler

    .org 0x100   /* Cache exceptions */
    j inthandler

    .org 0x180   /* All other exceptions */
    j inthandler

    .balign 16

#define CP0_STATUS $12
#define CP0_CAUSE $13
#define CP0_EPC $14 /* where the exception occured */

.section .text, "ax", @progbits

.global init_interrupts
.type init_interrupts, @function

/* doesn't enable interrupt, must call enable_interrupts */
init_interrupts:
    mfc0 $t0, CP0_STATUS
    ori $t0, $t0, 0x0400 /* set C0_INTERRUPT_RCP */
    ori $t0, $t0, 0x1000 /* set C0_INTERRUPT_PRENMI (PRENMI is triggered when pressing RESET) */
    jr $ra
    mtc0 $t0, CP0_STATUS /* delay slot */

.global enable_interrupts
.type enable_interrupts, @function

enable_interrupts:
    mfc0 $t0, CP0_STATUS
    ori $t0, $t0, 1 /* set C0_STATUS_IE */
    jr $ra
    mtc0 $t0, CP0_STATUS /* delay slot */

.global disable_interrupts
.type disable_interrupts, @function

disable_interrupts:
    mfc0 $t0, CP0_STATUS
    srl $t0, 1
    sll $t0, 1 /* unset C0_STATUS_IE */
    jr $ra
    mtc0 $t0, CP0_STATUS /* delay slot */

.global inthandler
.type inthandler, @function

inthandler:
    /*
	TODO: should first save all registers, make room on the stack so we can call C code

	CP0_CAUSE
		10th bit set -> RCP interrupt
	MI_INTR register
		0th bit -> SP
		3th bit -> VI
		5th bit -> DP
    */
    mfc0 $k0, CP0_CAUSE
    andi $k1, $k0, (1<<10)
    bnez $k1, rcp_interrupt
    nop

    /* other interrupts are not handled for now... :rienvu: */
not_handled_yet:
    li $k0, 0xdeadc0de
infinite:
	b infinite
	nop

rcp_interrupt:
	lui $k1, 0xa430
	lw $k0, 0x8($k1) /* MI_INTR 0xa430_0008 */

	andi $k1, $k0, (1<<0)
	bnez $k1, sp_isr
	nop

	andi $k1, $k0, (1<<1)
	bnez $k1, si_isr
	nop

	andi $k1, $k0, (1<<3)
	bnez $k1, vi_isr
	nop

	andi $k1, $k0, (1<<5)
	bnez $k1, dp_isr
	nop

	b not_handled_yet
	nop

sp_isr:
	/* acknowledge */
	lui $k1, 0xa404
	li $k0, (1<<3) /* 3rd bit is clear SP interrupt */
	sw $k0, 0x10($k1) /* 0xa404_0010 SP_STATUS */

	lui $k1, %hi(sp_count)
	lw $k0, %lo(sp_count)($k1)
	addiu $k0, $k0, 1
	sw $k0, %lo(sp_count)($k1)

	b end_inthandler
	nop
vi_isr:
	/* acknowledge */
	lui $k1, 0xa440
	sw $zero, 0x10($k1) /* 0xa440_0010 VI_V_CURRENT_LINE */

	lui $k1, %hi(vi_count)
	lw $k0, %lo(vi_count)($k1)
	addiu $k0, $k0, 1
	sw $k0, %lo(vi_count)($k1)

	b end_inthandler
	nop
dp_isr:
	/* acknowledge */
	lui $k1, 0xa430
	li $k0, (1<<11)
	sw $k0, 0x0($k1) /* 0x0430_0000 MI_MODE */

	lui $k1, %hi(dp_count)
	lw $k0, %lo(dp_count)($k1)
	addiu $k0, $k0, 1
	sw $k0, %lo(dp_count)($k1)

	b end_inthandler
	nop

si_isr:
	/* acknowledge */
	lui $k1, 0xa480
	sw $zero, 0x18($k1) /* 0xa480_0018 SI_STATUS */

	lui $k1, %hi(si_count)
	lw $k0, %lo(si_count)($k1)
	addiu $k0, $k0, 1
	sw $k0, %lo(si_count)($k1)

	/*
	   mark si_done flag, safe to read joypad
	   ideally we would track the type of the DMA transfer so we can
	   infer what is actually done (aka, not necessarily only joypad status read)
	*/
	la $k1, si_done
	li $k0, 1
	sw $k0, 0($k1)


end_inthandler:
	eret
	nop

.section .data
sp_count:
    .word 0xffffffff
vi_count:
    .word 0xffffffff
dp_count:
    .word 0xffffffff
si_count:
    .word 0xffffffff
.global si_done
si_done:
    .word 0
