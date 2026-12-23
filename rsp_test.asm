.rsp
.create "build/rsp_test_code.bin", 0

MAX_CMD_COUNT equ 24
CMD_BYTE_SIZE equ 8
CMD_BUF_SLICE_SIZE_IN_BYTES equ (MAX_CMD_COUNT * CMD_BYTE_SIZE)
MAX_VERTEX_COUNT equ 64
VERT_BUF_SIZE_IN_BYTES equ (MAX_VERTEX_COUNT * 4 * 4)
MATRIX_SIZE_IN_BYTES equ (4*4 * 2 * 2)

nextCmdPtr equ s0
nextCmdDRAMAddr equ s1
cmdBufferRemainingBytes equ s2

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
	lw nextCmdDRAMAddr, g_CmdBufferDRAMAddr(r0)
	lw cmdBufferRemainingBytes, g_CmdBufferTotalSizeInBytes(r0)

	xor s3, s3, s3  // DEBUG: count number of transfer
	xor s4, s4, s4  // DEBUG: count number of command processed

while_command_in_command_buffer:
	// DMARead(g_CmdBufferSlice, nextCmdDRAMAddr, size - 1)
	// FIXME: compute actual size instead of transfering full slice each time. cmdBufferRemainingBytes > CMD_BUF_SLICE_SIZE_IN_BYTES ? CMD_BUF_SLICE_SIZE_IN_BYTES : cmdBufferRemainingBytes
	la a0, g_CmdBufferSlice
	move a1, nextCmdDRAMAddr
	jal DMARead
		ori a2, r0, CMD_BUF_SLICE_SIZE_IN_BYTES - 1

	addiu s3, s3, 1
	addiu nextCmdDRAMAddr, nextCmdDRAMAddr, CMD_BUF_SLICE_SIZE_IN_BYTES // nextCmdDRAMAddr += size

	move nextCmdPtr, a0 // nextCmdPtr = g_CmdBufferSlice
while_command_in_slice:
	blez cmdBufferRemainingBytes, done_processing_commands

	lb t0, 0(nextCmdPtr) // load cmd op (upper byte), sign extend (RSP commands are 0x80->0xff)
	bltz t0, handle_rsp_command
		nop

	nop // TODO RDP passthrough

	j process_command_loop_end
	nop

handle_rsp_command:
	addiu t0, t0, 0x80
	sll t0, t0, 1 // each LUT entry is a short so shift

	lhu t1, RSPCommandHandlers(t0)
	jalr t1
		move a0, nextCmdPtr

process_command_loop_end:
	addiu s4, s4, 1
	addiu nextCmdPtr, nextCmdPtr, 8 // nextCmdPtr += 8

	bltu nextCmdPtr, g_CmdBufferSliceEnd, while_command_in_slice // if nextCmdPtr < g_CmdBufferSliceEnd: goto while_command_in_slice
		addiu cmdBufferRemainingBytes, cmdBufferRemainingBytes, -8 // cmdBufferRemainingBytes -= 8

	b while_command_in_command_buffer
		nop

done_processing_commands:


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
	ori s5, r0, 0x7331
	jr ra
	nop

RSP_SetMatrixHandler: // (a0: nextCmdPtr)
	addiu a0, a0, 4 // read lower 32 bits of the cmd word = matrix address in DRAM
	lw a1, 0(a0)

	// TODO: encode in matrix cmd where to store the matrix (m, vp, mvp)
	// also add mul flag
	la a0, g_MVPMatrix_i

	move v0, ra

	jal DMARead
		ori a2, r0, MATRIX_SIZE_IN_BYTES - 1

	jr v0
	nop

RSP_SetVertexBufferHandler: // (a0: nextCmdPtr)
	// retrieve numVert (remember: we encode numVert-1)
	lw a2, 0(a0)
	andi a2, a2, 0x3f
	addi a2, a2, 1
	sll a2, a2, 3 // get size in byte. (we pass uint16_t, so numVerts * 4 * 2)
	addiu a2, a2, -1 // DMA expect size - 1

	addiu a0, a0, 4
	lw a1, 0(a0)

	// since we transform in place, we store vertices from the middle of the buffer
	// (we pass vertex as short (16 bits), upon transformation we have s15.16 (32 bits))
	la a0, g_VertexBuffer + VERT_BUF_SIZE_IN_BYTES/2

	move v0, ra

	// TODO: non-wait version, so we can setup matrix in the meantime
	jal DMARead
		nop

	// TODO: here: transform all vertices in place.

	jr v0
	nop

// DRAM->SP_MEM
DMARead: // (a0: dest, a1: src, a2: nb)
	WhileDMAFull

	mtc0 a0, sp_mem_addr
	mtc0 a1, sp_dram_addr
	mtc0 a2, sp_rd_len

	WhileDMABusy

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
g_VertexBuffer: // this is only positions for now... need to settle for interleaved or not...
/*
	RSP DMA: dst, src, and nb should be multiple of 8 bytes.
	this affects how we can store vertices in DRAM...
	in the transform, we don't need to read v.w for M[3] * v.w
	we can just load 1 into a spare vector. eg, load v31.x=1, then with [0] broadcast (v30[0]) we broadcast the 1
	that means we can send only 3 u16 for positions.
	semi-interleaved:
	struct VertexA {
		// first DMA batch
		int16_t positions[3]; // 6
		uint16_t rgb555;      // 2 // store away while we are transforming(dual issue)
	};
	struct VertexB {
		// second DMA batch, while we are transforming vertices
		int8_t normal[3];     // 3
		uint8_t alpha;        // 1
		int16_t st[2];        // 4
	};

	// dual issue: so we can store rgb555 somewhere while transforming the positions
	// + M[3] * v.w(1)
	vmadn v16, v7, v31[0] // VU
	ssv v8[6], 0(t0) // SU
	vmadh v16, v3, v31[0] // VU
	ssv v8[14], 2(t0) // SU
*/
	.skip VERT_BUF_SIZE_IN_BYTES
g_VertexBufferEnd:

vector16:
	.dh 0xFFF3, 0x0025, 0xFFE4, 0x005C

.close
