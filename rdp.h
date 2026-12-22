#pragma once

#include <stdint.h>

struct Vec2f {
	float x;
	float y;
};

// Simple arena allocator
// ideally should be private/opaque though... no malloc yet...
struct CommandAllocator {
	union RSPCommand* arena;
	union RSPCommand* next;
	uint8_t* tailNext;
	uint32_t capacity;
	// ensure last command is a syncfull? what if we go over capacity and did not emit sync full? => osef+gitgud
};

// RDP commands share the same layout (64 bits word)
union RSPCommand {
	uint64_t q;

	struct {
		uint32_t w0;
		uint32_t w1;
	};
};

struct RSPTask {
	union RSPCommand* cmdBufferAddr;
	uint32_t cmbBufferSize;

	uint32_t pad[2];
};

#define RSP_NOOP(dramAddr) RDP_W(RDP_V(0x80, 8, 24), 0)
#define RSP_SET_MATRIX(dramAddr) RDP_W(RDP_V(0x81, 8, 24), (dramAddr))
#define RSP_SET_VERTEX_BUFFER(dramAddr, numVert) RDP_W(RDP_V(0x82, 8, 24) | RDP_V(numVert, 6, 0), (dramAddr))

void RSP_Noop(union RSPCommand* cmdListDest);
void RSP_SetMatrix(union RSPCommand* cmdListDest, uint32_t dramAddr);
// 6 bits for numVerts. pass actual numVerts-1 (MAX_VERT is 64)
void RSP_SetVertexBuffer(union RSPCommand* cmdListDest, uint32_t dramAddr, uint8_t numVerts);

void CommandAllocator_Init(struct CommandAllocator* allocator, union RSPCommand* arena, uint32_t capacity);
void CommandAllocator_Reset(struct CommandAllocator* allocator);
union RSPCommand* CommandAllocator_Allocate(struct CommandAllocator* allocator, uint32_t nc);
void* CommandAllocator_AllocTail(struct CommandAllocator* allocator, uint32_t nb, uint32_t align);


// --------

// Helpers

#define RDP_V(v, bits, shift) ((uint32_t)(((uint32_t)(v) & ((1ULL << (bits)) - 1ULL)) << (shift)))
#define RDP_W(hi, lo) {.w0 = (hi), .w1 = (lo)}
#define RDP_3F(a, b, c) RDP_W(RDP_V(a, 16, 16) | RDP_V(b, 16, 0), RDP_V(c, 16, 16))
#define RDP_4F(a, b, c, d) RDP_W(RDP_V(a, 16, 16) | RDP_V(b, 16, 0), RDP_V(c, 16, 16) | RDP_V(d, 16, 0))

#define RDP_RECT_W0(op, x0, y0, tile, x1, y1) \
	RDP_W( \
		RDP_V(op, 8, 24) | RDP_V(x0, 12, 12) | RDP_V(y0, 12, 0), \
		RDP_V(tile, 3, 24) | RDP_V(x1, 12, 12) | RDP_V(y1, 12, 0))

#define RDP_IMG(op, format, size, width, dramAddr) \
	RDP_W( \
		RDP_V(op, 8, 24) | RDP_V(format, 3, 21) | RDP_V(size, 2, 19) | RDP_V(width, 10, 0), \
		(dramAddr))

#define RDP_F_TO_FIXED(x, scale) ((int32_t)((x) * (float)(1 << (scale))))
#define F_TO_Qx_2(x) RDP_F_TO_FIXED(x, 2)
#define F_TO_Qx_16(x) RDP_F_TO_FIXED(x, 16)

#define RDP_RGBA8888(r, g, b, a) (RDP_V(r, 8, 24) | RDP_V(g, 8, 16) | RDP_V(b, 8, 8) | RDP_V(a, 8, 0))
#define RDP_RGBA5551(r, g, b, a) (RDP_V((r) >> 3, 5, 11) | RDP_V((g) >> 3, 5, 6) | RDP_V((b) >> 3, 5, 1)  | RDP_V(a, 1, 0))
#define RDP_C16(color) (RDP_V(color, 16, 16) | RDP_V(color, 16, 0))
#define RDP_C8(color) (RDP_V(color, 8, 24) | RDP_V(color, 8, 16) | RDP_V(color, 8, 8) | RDP_V(color, 8, 0))

// 0x0 No Operation

#define RDP_NO_OP() RDP_W(0, 0)

// 0x08 0x0F Fill Triangle

// yl, ym, yh: s11.2 / xl, xm, xh, dxdy: s15.16
#define RDP_TRI_ZBUF  (1 << 0)
#define RDP_TRI_TEX   (1 << 1)
#define RDP_TRI_SHADE (1 << 2)

#define RDP_FILL_TRIANGLE(opt, lmajor, level, tile, yl, ym, yh, xl, dxldy, xh, dxhdy, xm, dxmdy) \
	RDP_W( \
		RDP_V(0x08 | (opt), 8, 24) | RDP_V(lmajor, 1, 23) | RDP_V(level, 3, 19) | RDP_V(tile, 3, 16) | RDP_V(yl, 16, 0), \
		RDP_V(ym, 16, 16) | RDP_V(yh, 16, 0)), \
	RDP_W((xl), (dxldy)), \
	RDP_W((xh), (dxhdy)), \
	RDP_W((xm), (dxmdy))

// Optional Triangle Shading Properties

#define RDP_TRI_SHADE_PROPS(r_i, g_i, b_i, a_i, drdx_i, dgdx_i, dbdx_i, dadx_i, \
			    r_f, g_f, b_f, a_f, drdx_f, dgdx_f, dbdx_f, dadx_f, \
			    drde_i, dgde_i, dbde_i, dade_i, drdy_i, dgdy_i, dbdy_i, dady_i, \
			    drde_f, dgde_f, dbde_f, dade_f, drdy_f, dgdy_f, dbdy_f, dady_f) \
	RDP_4F(r_i, g_i, b_i, a_i), \
	RDP_4F(drdx_i, dgdx_i, dbdx_i, dadx_i), \
	RDP_4F(r_f, g_f, b_f, a_f), \
	RDP_4F(drdx_f, dgdx_f, dbdx_f, dadx_f), \
	RDP_4F(drde_i, dgde_i, dbde_i, dade_i), \
	RDP_4F(drdy_i, dgdy_i, dbdy_i, dady_i), \
	RDP_4F(drde_f, dgde_f, dbde_f, dade_f), \
	RDP_4F(drdy_f, dgdy_f, dbdy_f, dady_f)

// Optional Triangle Texturing Properties

#define RDP_TRI_TEX_PROPS(s_i, t_i, w_i,  dsdx_i, dtdx_i, dwdx_i, \
			  s_f, t_f, w_f,  dsdx_f, dtdx_f, dwdx_f, \
			  dsde_i, dtde_i, dwde_i,  dsdy_i, dtdy_i, dwdy_i, \
			  dsde_f, dtde_f, dwde_f,  dsdy_f, dtdy_f, dwdy_f) \
	RDP_3F(s_i, t_i, w_i), \
	RDP_3F(dsdx_i, dtdx_i, dwdx_i), \
	RDP_3F(s_f, t_f, w_f), \
	RDP_3F(dsdx_f, dtdx_f, dwdx_f), \
	RDP_3F(dsde_i, dtde_i, dwde_i), \
	RDP_3F(dsdy_i, dtdy_i, dwdy_i), \
	RDP_3F(dsde_f, dtde_f, dwde_f), \
	RDP_3F(dsdy_f, dtdy_f, dwdy_f)

// Optional Triangle Depth Properties

#define RDP_TRI_ZBUF_PROPS(z_i, z_f, dzdx_i, dzdx_f, dzde_i, dzde_f, dzdy_i, dzdy_f) \
	RDP_4F(z_i, z_f, dzdx_i, dzdx_f), RDP_4F(dzde_i, dzde_f, dzdy_i, dzdy_f)

// 0x24, 0x25  Texture Rectangle

// x, y: u10.2 / s, t: s10.5 / dsdx, dtdy: s5.10
#define RDP_TEXTURE_RECTANGLE(x1, y1, x2, y2, tile, s, t, dsdx, dtdy) \
	RDP_RECT_W0(0x24, x2, y2, tile, x1, y1), RDP_4F(s, t, dsdx, dtdy)

#define RDP_TEXTURE_RECTANGLE_FLIP(x1, y1, x2, y2, tile, s, t, dsdx, dtdy) \
	RDP_RECT_W0(0x25, x2, y2, tile, x1, y1), RDP_4F(s, t, dsdx, dtdy)

// 0x26 Sync Load

#define RDP_SYNC_LOAD() RDP_W(RDP_V(0x26, 8, 24), 0)

// 0x27 Sync Pipe

#define RDP_SYNC_PIPE() RDP_W(RDP_V(0x27, 8, 24), 0)

// 0x28 Sync Tile

#define RDP_SYNC_TILE() RDP_W(RDP_V(0x28, 8, 24), 0)

// 0x29 Sync Full

#define RDP_SYNC_FULL() RDP_W(RDP_V(0x29, 8, 24), 0)

// 0x2A Set Key GB

#define RDP_SET_KEY_GB(width_G, center_G, scale_G, width_B, center_B, scale_B) \
	RDP_W( \
		RDP_V(0x2A, 8, 24) | RDP_V(width_G, 12, 12) | RDP_V(width_B, 12, 0), \
		RDP_V(center_G, 8, 24) | RDP_V(scale_G, 8, 16) | RDP_V(center_B, 8, 8) | RDP_V(scale_B, 8, 0))

// 0x2B Set Key R

#define RDP_SET_KEY_R(width_R, center_R, scale_R) \
	RDP_W( \
		RDP_V(0x2B, 8, 24), \
		RDP_V(width_R, 12, 16) | RDP_V(center_R, 8, 8) | RDP_V(scale_R, 8, 0))

// 0x2C Set Convert

#define RDP_SET_CONVERT(k0, k1, k2, k3, k4, k5) \
	RDP_W( \
		RDP_V(0x2C, 8, 24) | RDP_V(k0, 9, 13) | RDP_V(k1, 9, 4) | RDP_V((k2) >> 5, 4, 0), \
		RDP_V(k2, 5, 27) | RDP_V(k3, 9, 18) | RDP_V(k4, 9, 9) | RDP_V(k5, 9, 0))

// 0x2D Set Scissor

// x, y: u10.2
#define RDP_SET_SCISSOR(x1, y1, x2, y2, field, odd) \
	RDP_W( \
		RDP_V(0x2D, 8, 24) | RDP_V(x1, 12, 12) | RDP_V(y1, 12, 0), \
		RDP_V(field, 1, 25) | RDP_V(odd, 1, 24) | RDP_V(x2, 12, 12) | RDP_V(y2, 12, 0))

// 0x2E Set Primitive Depth

#define RDP_SET_PRIM_DEPTH(z, dz) RDP_W(RDP_V(0x2E, 8, 24), RDP_V(z, 16, 16) | RDP_V(dz, 16, 0))

// 0x2F Set Other Modes

#define OTHER_MODES_ALPHA_COMPARE_EN (1ULL<<0)
#define OTHER_MODES_DITHER_ALPHA_EN  (1ULL<<1)
#define OTHER_MODES_Z_SOURCE_SEL     (1ULL<<2)
#define OTHER_MODES_ANTIALIAS_EN     (1ULL<<3)
#define OTHER_MODES_Z_COMPARE_EN     (1ULL<<4)
#define OTHER_MODES_Z_UPDATE_EN      (1ULL<<5)
#define OTHER_MODES_IMAGE_READ_EN    (1ULL<<6)
#define OTHER_MODES_COLOR_ON_CVG     (1ULL<<7)

#define OTHER_MODES_CVG_DEST_CLAMP 0
#define OTHER_MODES_CVG_DEST_WRAP  (1ULL<<8)
#define OTHER_MODES_CVG_DEST_ZAP   (2ULL<<8)
#define OTHER_MODES_CVG_DEST_SAVE  (3ULL<<8)

#define OTHER_MODES_Z_MODE_OPAQUE           0
#define OTHER_MODES_Z_MODE_INTERPENETRATING (1ULL<<10)
#define OTHER_MODES_Z_MODE_TRANSPARENT      (2ULL<<10)
#define OTHER_MODES_Z_MODE_DECAL            (3ULL<<10)

#define OTHER_MODES_CVG_TIMES_ALPHA  (1ULL<<12)
#define OTHER_MODES_ALPHA_CVG_SELECT (1ULL<<13)
#define OTHER_MODES_FORCE_BLEND      (1ULL<<14)

// Blender = P * A + M * B (run after combiner)
// In 1-Cycle mode only the second cycle configuration is used, the first cycle configuration is ignored.

#define OTHER_MODES_BLENDER_B2_ONE_MINUS_ALPHA 0
#define OTHER_MODES_BLENDER_B2_MEMORY_COVERAGE (1ULL<<16)
#define OTHER_MODES_BLENDER_B2_ONE             (2ULL<<16)
#define OTHER_MODES_BLENDER_B2_ZERO            (3ULL<<16)

#define OTHER_MODES_BLENDER_B1_ONE_MINUS_ALPHA 0
#define OTHER_MODES_BLENDER_B1_MEMORY_COVERAGE (1ULL<<18)
#define OTHER_MODES_BLENDER_B1_ONE             (2ULL<<18)
#define OTHER_MODES_BLENDER_B1_ZERO            (3ULL<<18)

#define OTHER_MODES_BLENDER_M2_COMBINER_RGB 0
#define OTHER_MODES_BLENDER_M2_MEMORY_RGB   (1ULL<<20)
#define OTHER_MODES_BLENDER_M2_BLEND_RGB    (2ULL<<20)
#define OTHER_MODES_BLENDER_M2_FOG_RGB      (3ULL<<20)

#define OTHER_MODES_BLENDER_M1_COMBINER_RGB 0
#define OTHER_MODES_BLENDER_M1_MEMORY_RGB   (1ULL<<22)
#define OTHER_MODES_BLENDER_M1_BLEND_RGB    (2ULL<<22)
#define OTHER_MODES_BLENDER_M1_FOG_RGB      (3ULL<<22)

#define OTHER_MODES_BLENDER_A2_COMBINER_ALPHA 0
#define OTHER_MODES_BLENDER_A2_FOG_ALPHA      (1ULL<<24)
#define OTHER_MODES_BLENDER_A2_SHADE_ALPHA    (2ULL<<24)
#define OTHER_MODES_BLENDER_A2_ZERO           (3ULL<<24)

#define OTHER_MODES_BLENDER_A1_COMBINER_ALPHA 0
#define OTHER_MODES_BLENDER_A1_FOG_ALPHA      (1ULL<<26)
#define OTHER_MODES_BLENDER_A1_SHADE_ALPHA    (2ULL<<26)
#define OTHER_MODES_BLENDER_A1_ZERO           (3ULL<<26)

#define OTHER_MODES_BLENDER_P2_COMBINER_RGB 0
#define OTHER_MODES_BLENDER_P2_MEMORY_RGB   (1ULL<<28)
#define OTHER_MODES_BLENDER_P2_BLEND_RGB    (2ULL<<28)
#define OTHER_MODES_BLENDER_P2_FOG_RGB      (3ULL<<28)

#define OTHER_MODES_BLENDER_P1_COMBINER_RGB 0
#define OTHER_MODES_BLENDER_P1_MEMORY_RGB   (1ULL<<30)
#define OTHER_MODES_BLENDER_P1_BLEND_RGB    (2ULL<<30)
#define OTHER_MODES_BLENDER_P1_FOG_RGB      (3ULL<<30)

#define OTHER_MODES_ALPHA_DITHER_SEL_PATTERN     0
#define OTHER_MODES_ALPHA_DITHER_SEL_INV_PATTERN (1ULL<<36)
#define OTHER_MODES_ALPHA_DITHER_SEL_NOISE       (2ULL<<36)
#define OTHER_MODES_ALPHA_DITHER_SEL_NO_DITHER   (3ULL<<36)

#define OTHER_MODES_RGB_DITHER_SEL_MAGIC_SQUARE_MATRIX   0
#define OTHER_MODES_RGB_DITHER_SEL_STANDARD_BAYER_MATRIX (1ULL<<38)
#define OTHER_MODES_RGB_DITHER_SEL_NOISE                 (2ULL<<38)
#define OTHER_MODES_RGB_DITHER_SEL_NO_DITHER             (3ULL<<38)

#define OTHER_MODES_KEY_EN         (1ULL<<40)
#define OTHER_MODES_CONVERT_ONE    (1ULL<<41)
#define OTHER_MODES_BI_LERP_1      (1ULL<<42)
#define OTHER_MODES_BI_LERP_0      (1ULL<<43)
#define OTHER_MODES_MID_TEXEL      (1ULL<<44)
#define OTHER_MODES_SAMPLE_TYPE    (1ULL<<45)
#define OTHER_MODES_TLUT_TYPE      (1ULL<<46)
#define OTHER_MODES_EN_TLUT        (1ULL<<47)
#define OTHER_MODES_TEX_LOD_EN     (1ULL<<48)
#define OTHER_MODES_SHARPEN_TEX_EN (1ULL<<49)
#define OTHER_MODES_DETAIL_TEX_EN  (1ULL<<50)
#define OTHER_MODES_PERSP_TEX_EN   (1ULL<<51)

#define OTHER_MODES_CYCLE_TYPE_1_CYCLE 0
#define OTHER_MODES_CYCLE_TYPE_2_CYCLE (1ULL<<52)
#define OTHER_MODES_CYCLE_TYPE_COPY    (2ULL<<52)
#define OTHER_MODES_CYCLE_TYPE_FILL    (3ULL<<52)

#define OTHER_MODES_ATOMIC_PRIM (1ULL<<55)

#define RDP_SET_OTHER_MODES(flags) \
	RDP_W( \
		RDP_V(0x2F, 8, 24) | RDP_V((uint64_t)(flags) >> 32, 24, 0), \
		((uint32_t)flags))

// 0x30 Load TLUT

// s, t: u10.2
#define RDP_LOAD_TLUT(tile, s1, t1, s2, t2) RDP_RECT_W0(0x30, s1, t1, tile, s2, t2)

// 0x32 Set Tile Size

// s,t: u10.2
#define RDP_SET_TILE_SIZE(tile, s1, t1, s2, t2) RDP_RECT_W0(0x32, s1, t1, tile, s2, t2)

// 0x33 Load Block

// s, t: u12.0 / dxt: u1.11
#define RDP_LOAD_BLOCK(tile, s1, t1, s2, dxt) RDP_RECT_W0(0x33, s1, t1, tile, s2, dxt)

// 0x34 Load Tile

// s, t: u12.0 / dxt: u1.11
#define RDP_LOAD_TILE(tile, s1, t1, s2, t2) RDP_RECT_W0(0x34, s1, t1, tile, s2, t2)

// 0x35 Set Tile

#define RDP_SET_TILE(format, size, line, tmemAddr, tile, palette, \
		     clamp_T, mirror_T, mask_T, shift_T, \
		     clamp_S, mirror_S, mask_S, shift_S) \
	RDP_W( \
		RDP_V(0x35, 8, 24) | RDP_V(format, 3, 21) | RDP_V(size, 2, 19) | RDP_V(line, 9, 9) | RDP_V(tmemAddr, 9, 0), \
		RDP_V(tile, 3, 24) | RDP_V(palette, 4, 20) | \
		RDP_V(clamp_T, 1, 19) | RDP_V(mirror_T, 1, 18) | RDP_V(mask_T, 4, 14) | RDP_V(shift_T, 4, 10) | \
		RDP_V(clamp_S, 1, 9) | RDP_V(mirror_S, 1, 8) | RDP_V(mask_S, 4, 4) | RDP_V(shift_S, 4, 0))

// 0x36 Fill Rectangle

// x, y: u10.2
#define RDP_FILL_RECTANGLE(x1, y1, x2, y2) \
	RDP_W( \
		RDP_V(0x36, 8, 24) | RDP_V(x2, 12, 12) | RDP_V(y2, 12, 0), \
		RDP_V(x1, 12, 12) | RDP_V(y1, 12, 0))

// 0x37 Set Fill Color

#define RDP_SET_FILL_COLOR(color) RDP_W(RDP_V(0x37, 8, 24), (color))

// 0x38 Set Fog Color

#define RDP_SET_FOG_COLOR(rgba) RDP_W(RDP_V(0x38, 8, 24), (rgba))

// 0x39 Set Blend Color

#define RDP_SET_BLEND_COLOR(rgba) RDP_W(RDP_V(0x39, 8, 24), (rgba))

// 0x3A Set Primitive Color

#define RDP_SET_PRIM_COLOR(minLevel, primLODFrac, rgba) \
	RDP_W( \
		RDP_V(0x3A, 8, 24) | RDP_V(minLevel, 5, 8) | RDP_V(primLODFrac, 8, 0), \
		(rgba))

// 0x3B Set Environment Color

#define RDP_SET_ENV_COLOR(rgba) RDP_W(RDP_V(0x3B, 8, 24), (rgba))

// 0x3C Set Combine Mode

// Combiner = (A - B) * C + D

#define COMBINER_RGB_A_COMBINED    0
#define COMBINER_RGB_A_TEX0        1
#define COMBINER_RGB_A_TEX1        2
#define COMBINER_RGB_A_PRIMITIVE   3
#define COMBINER_RGB_A_SHADE       4
#define COMBINER_RGB_A_ENVIRONMENT 5
#define COMBINER_RGB_A_ONE         6
#define COMBINER_RGB_A_NOISE       7
#define COMBINER_RGB_A_ZERO        8

#define COMBINER_RGB_B_COMBINED    0
#define COMBINER_RGB_B_TEX0        1
#define COMBINER_RGB_B_TEX1        2
#define COMBINER_RGB_B_PRIMITIVE   3
#define COMBINER_RGB_B_SHADE       4
#define COMBINER_RGB_B_ENVIRONMENT 5
#define COMBINER_RGB_B_CENTER      6
#define COMBINER_RGB_B_K4          7
#define COMBINER_RGB_B_ZERO        8

#define COMBINER_RGB_C_COMBINED          0
#define COMBINER_RGB_C_TEX0              1
#define COMBINER_RGB_C_TEX1              2
#define COMBINER_RGB_C_PRIMITIVE         3
#define COMBINER_RGB_C_SHADE             4
#define COMBINER_RGB_C_ENVIRONMENT       5
#define COMBINER_RGB_C_SCALE             6
#define COMBINER_RGB_C_COMBINED_ALPHA    7
#define COMBINER_RGB_C_TEX0_ALPHA        8
#define COMBINER_RGB_C_TEX1_ALPHA        9
#define COMBINER_RGB_C_PRIMITIVE_ALPHA   10
#define COMBINER_RGB_C_SHADE_ALPHA       11
#define COMBINER_RGB_C_ENVIRONMENT_ALPHA 12
#define COMBINER_RGB_C_LOD_FRACTION      13
#define COMBINER_RGB_C_PRIM_LOD_FRAC     14
#define COMBINER_RGB_C_K5                15
#define COMBINER_RGB_C_ZERO              16

#define COMBINER_RGB_D_COMBINED    0
#define COMBINER_RGB_D_TEX0        1
#define COMBINER_RGB_D_TEX1        2
#define COMBINER_RGB_D_PRIMITIVE   3
#define COMBINER_RGB_D_SHADE       4
#define COMBINER_RGB_D_ENVIRONMENT 5
#define COMBINER_RGB_D_ONE         6
#define COMBINER_RGB_D_ZERO        7

#define COMBINER_ALPHA_A_COMBINED    0
#define COMBINER_ALPHA_A_TEX0        1
#define COMBINER_ALPHA_A_TEX1        2
#define COMBINER_ALPHA_A_PRIMITIVE   3
#define COMBINER_ALPHA_A_SHADE       4
#define COMBINER_ALPHA_A_ENVIRONMENT 5
#define COMBINER_ALPHA_A_ONE         6
#define COMBINER_ALPHA_A_ZERO        7

#define COMBINER_ALPHA_B_COMBINED    0
#define COMBINER_ALPHA_B_TEX0        1
#define COMBINER_ALPHA_B_TEX1        2
#define COMBINER_ALPHA_B_PRIMITIVE   3
#define COMBINER_ALPHA_B_SHADE       4
#define COMBINER_ALPHA_B_ENVIRONMENT 5
#define COMBINER_ALPHA_B_ONE         6
#define COMBINER_ALPHA_B_ZERO        7

#define COMBINER_ALPHA_C_LOD_FRACTION  0
#define COMBINER_ALPHA_C_TEX0          1
#define COMBINER_ALPHA_C_TEX1          2
#define COMBINER_ALPHA_C_PRIMITIVE     3
#define COMBINER_ALPHA_C_SHADE         4
#define COMBINER_ALPHA_C_ENVIRONMENT   5
#define COMBINER_ALPHA_C_PRIM_LOD_FRAC 6
#define COMBINER_ALPHA_C_ZERO          7

#define COMBINER_ALPHA_D_COMBINED    0
#define COMBINER_ALPHA_D_TEX0        1
#define COMBINER_ALPHA_D_TEX1        2
#define COMBINER_ALPHA_D_PRIMITIVE   3
#define COMBINER_ALPHA_D_SHADE       4
#define COMBINER_ALPHA_D_ENVIRONMENT 5
#define COMBINER_ALPHA_D_ONE         6
#define COMBINER_ALPHA_D_ZERO        7

#define RDP_SET_COMBINE_MODE(rgb_a1, rgb_b1, rgb_c1, rgb_d1, \
			     a_a1, a_b1, a_c1, a_d1, \
			     rgb_a2, rgb_b2, rgb_c2, rgb_d2, \
			     a_a2, a_b2, a_c2, a_d2) \
	RDP_W( \
		RDP_V(0x3C, 8, 24) | \
		RDP_V(rgb_a1, 4, 20) | RDP_V(rgb_c1, 5, 15) | \
		RDP_V(a_a1, 3, 12) | RDP_V(a_c1, 3, 9) | \
		RDP_V(rgb_a2, 4, 5) | RDP_V(rgb_c2, 5, 0), \
		RDP_V(rgb_b1, 4, 28) | RDP_V(rgb_b2, 4, 24) | \
		RDP_V(a_a2, 3, 21) | RDP_V(a_c2, 3, 18) | \
		RDP_V(rgb_d1, 3, 15) | RDP_V(a_b1, 3, 12) | \
		RDP_V(a_d1, 3, 9) | RDP_V(rgb_d2, 3, 6) | \
		RDP_V(a_b2, 3, 3) | RDP_V(a_d2, 3, 0))

// In 1-Cycle mode only the second cycle configuration is used, the first cycle configuration is ignored.
#define RDP_SET_COMBINE_MODE_1CYCLE(rgb_a, rgb_b, rgb_c, rgb_d, a_a, a_b, a_c, a_d) \
	RDP_SET_COMBINE_MODE(rgb_a, rgb_b, rgb_c, rgb_d, \
			     a_a, a_b, a_c, a_d, \
			     rgb_a, rgb_b, rgb_c, rgb_d, \
			     a_a, a_b, a_c, a_d)
// 0x3D Set Texture Image

#define RDP_SET_TEXTURE_IMAGE(format, size, width, dramAddr) RDP_IMG(0x3D, format, size, width, dramAddr)

// 0x3E Set Depth Image

#define RDP_SET_Z_IMAGE(dramAddr) RDP_W(RDP_V(0x3E, 8, 24), (dramAddr))

// 0x3F Set Color Image

#define RDP_SET_COLOR_IMAGE(format, size, width, dramAddr) RDP_IMG(0x3F, format, size, width, dramAddr)

// --------

void RDP_FillTriangle(union RSPCommand* cmdListDest, struct Vec2f v1, struct Vec2f v2, struct Vec2f v3);
void RDP_SyncPipe(union RSPCommand* cmdListDest);
void RDP_SyncFull(union RSPCommand* cmdListDest);
void RDP_SetScissor(union RSPCommand* cmdListDest, float x, float y, float width, float height);
void RDP_SetOtherModes(union RSPCommand* cmdListDest, uint64_t flags);
void RDP_FillRectangle(union RSPCommand* cmdListDest, float x, float y, float width, float height);
void RDP_SetFillColor(union RSPCommand* cmdListDest, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
void RDP_SetPrimColor(union RSPCommand* cmdListDest, uint8_t minLevel, uint8_t primLODFrac, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
void RDP_SetCombineMode(union RSPCommand* cmdListDest, uint8_t rgb_a1, uint8_t rgb_b1, uint8_t rgb_c1, uint8_t rgb_d1, uint8_t a_a1, uint8_t a_b1, uint8_t a_c1, uint8_t a_d1, uint8_t rgb_a2, uint8_t rgb_b2, uint8_t rgb_c2, uint8_t rgb_d2, uint8_t a_a2, uint8_t a_b2, uint8_t a_c2, uint8_t a_d2);
void RDP_SetCombineMode1Cycle(union RSPCommand* cmdListDest, uint8_t rgb_a, uint8_t rgb_b, uint8_t rgb_c, uint8_t rgb_d, uint8_t a_a, uint8_t a_b, uint8_t a_c, uint8_t a_d);
void RDP_SetColorImage(union RSPCommand* cmdListDest, uint8_t format, uint8_t size, uint16_t width, uint32_t dramAddr);
