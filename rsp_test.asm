.rsp
.create "build/rsp_test_code.bin", 0

MAX_CMD_COUNT equ 24
CMD_BUF_SLICE_SIZE_IN_BYTES equ (MAX_CMD_COUNT * 8)
MAX_VERTEX_COUNT equ 64
VERT_BUF_SIZE_IN_BYTES equ (MAX_VERTEX_COUNT * 4 * 4)
MATRIX_SIZE_IN_BYTES equ (4*4 * 2 * 2)

// TODO: macro vs function? IMEM is tight... (4kb)
.macro WhileDMAFull
	mfc0 t9, sp_dma_full
	@@loop:
	bnez t9, @@loop
		mfc0 t9, sp_dma_full // delay slot
.endmacro

.macro WhileDMABusy
	mfc0 t9, sp_dma_busy
	@@loop:
	bnez t9, @@loop
		mfc0 t9, sp_dma_busy // delay slot
.endmacro

.org 0

/*
	TODO: need to come up with some rules for register usage...
	v0,v1 : return values
	a0-a3 : function args
	s0-s7 : temp saved accross function call
	t0-t7 : temp not saved accross function call
	t8-t9 : for macro
*/

EntryPoint:
	// we assume DMA is idle when we start RSP execution
	// transfer the command buffer
	la t1, g_CmdBufferSlice
	// reset next cmd
	sw t1, g_NextCmdPtr(r0)
	mtc0 t1, sp_mem_addr
	lw t0, g_CmdBufferDRAMAddr(r0)
	sw t0, g_NextCmdDRAMAddr
	mtc0 t0, sp_dram_addr
	li t0, CMD_BUF_SLICE_SIZE_IN_BYTES - 1
	mtc0 t0, sp_rd_len

	WhileDMABusy


process_command_loop:

	// lw t1, g_NextCmdPtr(r0) // load an address into t1
	lb t2, 0(t1) // load value at address t1+0, sign extend (RSP commands are 0x80->0xff)
	blez t2, handle_rsp_command
	nop
	// TODO RDP passthrough
	j process_command_loop_end
	nop

handle_rsp_command:
	addiu t2, t2, 0x80
	sll t2, t2, 1 // each LUT entry is a short so shift

	lhu t3, RSPCommandHandlers(t2)
	jalr t3
	nop

process_command_loop_end:
	// TODO: in case we didn't fetch 24 commands must also decode cmd code and check if valid or not
	// must also clear the cmd buffer each time? else leftover garbage is left...
	// addiu t0, t0, -1
	// bnez t0, process_command_loop




// ==== TEST IS FROM HERE ====
// load vector
ldv v8[0], vector1_i(r0) :: ldv v8[8], vector2_i(r0) // hi
ldv v9[0], vector1_f(r0) :: ldv v9[8], vector2_f(r0) // lo

// load matrix
// (since a register is 16 bytes wide a nice trick is to load the matrix side by side so we can transform two vectors at once)
// eg, a matrix row is duplicated in both lane 0..3 and lane 4..7
// FIXME: pre-duplicate the matrix in memory so we can use lqv
ldv v0[0], g_MVPMatrix_i(r0)    :: ldv v0[8], g_MVPMatrix_i(r0) // [8] is byte offset here, so 4th lane (a lane is 2 bytes)
ldv v1[0], g_MVPMatrix_i+8(r0)  :: ldv v1[8], g_MVPMatrix_i+8(r0)
ldv v2[0], g_MVPMatrix_i+16(r0) :: ldv v2[8], g_MVPMatrix_i+16(r0)
ldv v3[0], g_MVPMatrix_i+24(r0) :: ldv v3[8], g_MVPMatrix_i+24(r0)

ldv v4[0], g_MVPMatrix_f(r0)    :: ldv v4[8], g_MVPMatrix_f(r0)
ldv v5[0], g_MVPMatrix_f+8(r0)  :: ldv v5[8], g_MVPMatrix_f+8(r0)
ldv v6[0], g_MVPMatrix_f+16(r0) :: ldv v6[8], g_MVPMatrix_f+16(r0)
ldv v7[0], g_MVPMatrix_f+24(r0) :: ldv v7[8], g_MVPMatrix_f+24(r0)

// M[0] * v.x
vmudl v12, v4, v9[0h] // a_lo, b_lo ([0h] = broadcast mode 00004444, so v1.x,v1.x,v1.x,v1.x, v2.x,v2.x,v2.x,v2.x. [0] would broadcast v1.x through all lanes)
vmadm v12, v0, v9[0h] // a_hi, b_lo
vmadn v12, v4, v8[0h] // a_lo, b_hi
vmadh v12, v0, v8[0h] // a_hi, b_hi
// + M[1] * v.y
vmadl v12, v5, v9[1h] // a_lo, b_lo
vmadm v12, v1, v9[1h] // a_hi, b_lo
vmadn v12, v5, v8[1h] // a_lo, b_hi
vmadh v12, v1, v8[1h] // a_hi, b_hi
// + M[2] * v.z
vmadl v12, v6, v9[2h] // a_lo, b_lo
vmadm v12, v2, v9[2h] // a_hi, b_lo
vmadn v12, v6, v8[2h] // a_lo, b_hi
vmadh v12, v2, v8[2h] // a_hi, b_hi
// + M[3] * v.w
vmadl v12, v7, v9[3h] // a_lo, b_lo
vmadm v12, v3, v9[3h] // a_hi, b_lo
vmadn v12, v7, v8[3h] // a_lo, b_hi
vmadh v12, v3, v8[3h] // a_hi, b_hi

// result is 48 bits, 32.16
// acch [0] and accm [1] (integer), accl [2] (fraction)
// result in v12 is integer part (accm) clamped to s16
// shift fractional part into v13
vsar v13, v31, v31[2]


// === integer vertex (only vi part)
// ldv far away value example:
la t0, vector16
ldv v8[0], 0(t0) :: ldv v8[8], 0(t0)

// M[0] * v.x
vmudn v16, v4, v8[0h] // a_lo, b_hi
vmadh v16, v0, v8[0h] // a_hi, b_hi
// + M[1] * v.y
vmadn v16, v5, v8[1h] // a_lo, b_hi
vmadh v16, v1, v8[1h] // a_hi, b_hi
// + M[2] * v.z
vmadn v16, v6, v8[2h] // a_lo, b_hi
vmadh v16, v2, v8[2h] // a_hi, b_hi
// + M[3] * v.w
vmadn v16, v7, v8[3h] // a_lo, b_hi
vmadh v16, v3, v8[3h] // a_hi, b_hi
// ==== TEST IS TO HERE ====

	break
	nop

RSP_NOOPHandler:
	jr ra
	nop

RSP_SetMatrixHandler:

	addiu a1, t1, 4 // get lower 32 bits of cmd = matrix address (g_NextCmdPtr still in t1)
	lw a2, 0(a1)

	WhileDMAFull

	// TODO: encode in matrix cmd where to store the matrix (m, vp, mvp)
	// also add mul flag
	// TODO: function for DMA transfer
	la a1, g_MVPMatrix_i
	mtc0 a1, sp_mem_addr
	mtc0 a2, sp_dram_addr
	li a1, MATRIX_SIZE_IN_BYTES - 1
	mtc0 a1, sp_rd_len

	WhileDMABusy

	jr ra
	nop

RSP_SetVertexBufferHandler:
	jr ra
	nop

.close


// ***
// DMEM STARTS HERE
// ***

.create "build/rsp_test_data.bin", 0
.org 0

g_CmdBufferDRAMAddr:
	.skip 4
g_CmdBufferTotalSizeInBytes:
	.skip 4
pad:
	.skip 8

/*
	TODO: loop command buffer properly.
	we know the total size, in g_CmdBufferTotalSizeInBytes
	we know the pointer to next command (g_NextCmdPtr)
	we know CMD_BUF_SLICE_SIZE_IN_BYTES
	should have an additional command pointer that keeps incrementing (g_NextCmdAddr) (Addr sufix = DRAM, Ptr Sufix = SP_MEM)
	compare g_NextCmdAddr to g_CmdBufferTotalSizeInBytes: if > we are done.
	compare g_NextCmdPtr to g_CmdBufferSliceEnd: if > we need to download the next batch
*/
g_NextCmdPtr: // pointer to next command
	.dw 0
g_NextCmdDRAMAddr: // decrementing counter, MAX_CMD_COUNT -> 0
	.db 0

.align 16
g_CmdBufferSlice: // holds MAX_CMD_COUNT commands
	.skip CMD_BUF_SLICE_SIZE_IN_BYTES
g_CmdBufferSliceEnd:

.align 4
RSPCommandHandlers:
	.dh RSP_NOOPHandler
	.dh RSP_SetMatrixHandler
	.dh RSP_SetVertexBufferHandler


// matrices are transposed (column major, via Mat4x4_TransposeToFixed) so matvec is easily vectorized
// TODO: pre-duplicate it? or load it twice? DMEM is tight...
.align 16

g_MVPMatrix_i:
	.skip 32
g_MVPMatrix_f:
	.skip 32

g_ViewProjMatrix_i:
	.skip 32
g_ViewProjMatrix_f:
	.skip 32

g_ModelMatrix_i:
	.skip 32
g_ModelMatrix_f:
	.skip 32

.align 16

vector1_i:
	.dh 0x51, 0x52, 0x53, 0x54
vector1_f:
	.dh 0x601, 0x602, 0x603, 0x604

vector2_i:
	.dh 0xfac6, 0x07c8, 0xf833, 0x07ea
vector2_f:
	.dh 0xa148, 0x47dc, 0xfaa0, 0x0cda

.align 16
g_VertexBuffer:
	.skip VERT_BUF_SIZE_IN_BYTES
g_VertexBufferEnd:

vector16:
	.dh 0xFFF3, 0x0025, 0xFFE4, 0x005C

.close
