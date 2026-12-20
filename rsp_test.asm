.rsp
.create "build/rsp_test_code.bin", 0

.org 0

// load vector
ldv v8[0], vector1_i(r0) // hi
	ldv v8[8], vector2_i(r0) // hi
ldv v9[0], vector1_f(r0) // lo
	ldv v9[8], vector2_f(r0) // lo

// load matrix
// (since a register is 16 bytes wide a nice trick is to load the matrix side by side so we can transform two vectors at once)
// eg, a matrix row is duplicated in both lane 0..3 and lane 4..7
// FIXME: pre-duplicate the matrix in memory so we can use lqv
ldv v0[0], matrix_1i(r0)
	ldv v0[8], matrix_1i(r0) // [8] is byte offset here, so 4th lane (a lane is 2 bytes)
ldv v1[0], matrix_1i+8(r0)
	ldv v1[8], matrix_1i+8(r0)
ldv v2[0], matrix_1i+16(r0)
	ldv v2[8], matrix_1i+16(r0)
ldv v3[0], matrix_1i+24(r0)
	ldv v3[8], matrix_1i+24(r0)

ldv v4[0], matrix_1f(r0)
	ldv v4[8], matrix_1f(r0)
ldv v5[0], matrix_1f+8(r0)
	ldv v5[8], matrix_1f+8(r0)
ldv v6[0], matrix_1f+16(r0)
	ldv v6[8], matrix_1f+16(r0)
ldv v7[0], matrix_1f+24(r0)
	ldv v7[8], matrix_1f+24(r0)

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
ldv v8[0], vector16(r0) // hi
	ldv v8[8], vector16(r0) // hi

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

break
nop

.close


.create "build/rsp_test_data.bin", 0
.org 0
.align 16
// matrix are transposed (column major) so matvec is easily vectorized
matrix_1i:
.dh 0x11, 0x12, 0x13, 0x14
.dh 0x15, 0x16, 0x17, 0x18
.dh 0x19, 0x20, 0x21, 0x22
.dh 0x23, 0x24, 0x25, 0x26
matrix_1f:
.dh 0x201, 0x202, 0x203, 0x204
.dh 0x205, 0x206, 0x207, 0x208
.dh 0x209, 0x210, 0x211, 0x212
.dh 0x213, 0x214, 0x215, 0x216
matrix_2i:
.dh 0x31, 0x32, 0x33, 0x34
.dh 0x35, 0x36, 0x37, 0x38
.dh 0x39, 0x40, 0x41, 0x42
.dh 0x43, 0x44, 0x45, 0x46
matrix_2f:
.dh 0x401, 0x402, 0x403, 0x404
.dh 0x405, 0x406, 0x407, 0x408
.dh 0x409, 0x410, 0x411, 0x412
.dh 0x413, 0x414, 0x415, 0x416

vector1_i:
.dh 0x51, 0x52, 0x53, 0x54
vector1_f:
.dh 0x601, 0x602, 0x603, 0x604

vector2_i:
.dh 0xfac6, 0x07c8, 0xf833, 0x07ea
vector2_f:
.dh 0xa148, 0x47dc, 0xfaa0, 0x0cda

vector16:
.dh 0xFFF3, 0x0025, 0xFFE4, 0x005C

.close
