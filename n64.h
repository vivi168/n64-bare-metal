#pragma once

#define KSEG0_BASE 0x80000000
#define KSEG1_BASE 0xA0000000
#define PHYSADDR(a) ((uint32_t)(a) & 0x1FFFFFFF)
#define KSEG0ADDR(a) (PHYSADDR(a) | KSEG0_BASE)
#define KSEG1ADDR(a) (PHYSADDR(a) | KSEG1_BASE)

#define REG32(a) ((volatile uint32_t *)(a))

#define VI_BASE           0xA4400000
#define VI_STATUS         REG32(VI_BASE)
#define VI_ORIGIN         REG32(VI_BASE + 0x04)
#define VI_WIDTH          REG32(VI_BASE + 0x08)
#define VI_V_INTR         REG32(VI_BASE + 0x0C)
#define VI_V_CURRENT_LINE REG32(VI_BASE + 0x10)
#define VI_TIMING         REG32(VI_BASE + 0x14)
#define VI_V_TOTAL        REG32(VI_BASE + 0x18)
#define VI_H_TOTAL        REG32(VI_BASE + 0x1C)
#define VI_H_TOTAL_LEAP   REG32(VI_BASE + 0x20)
#define VI_H_VIDEO        REG32(VI_BASE + 0x24)
#define VI_V_VIDEO        REG32(VI_BASE + 0x28)
#define VI_V_BURST        REG32(VI_BASE + 0x2C)
#define VI_X_SCALE        REG32(VI_BASE + 0x30)
#define VI_Y_SCALE        REG32(VI_BASE + 0x34)

#define VI_CTL_TYPE_32BPP            (3 << 0)
#define VI_CTL_TYPE_16BPP            (2 << 0)
#define VI_CTL_TYPE_NONE             (0 << 0)
#define VI_CTL_GAMMA_DITHER          (1 << 2)
#define VI_CTL_GAMMA                 (1 << 3)
#define VI_CTL_DIVOT                 (1 << 4)
#define VI_CTL_SERRATE               (1 << 6)
#define VI_CTL_AA_MODE_AA_ALWAYS     (0 << 8)
#define VI_CTL_AA_MODE_AA_NEEDED     (1 << 8)
#define VI_CTL_AA_MODE_RESAMPLE      (2 << 8)
#define VI_CTL_AA_MODE_REPLICATE     (3 << 8)
#define VI_CTL_PIXEL_ADVANCE_DEFAULT (3 << 12)
#define VI_CTL_DEDITHER_ENABLE       (1 << 16)

#define DPC_BASE      0xA4100000
#define DPC_START     REG32(DPC_BASE)
#define DPC_END       REG32(DPC_BASE + 0x04)
#define DPC_CURRENT   REG32(DPC_BASE + 0x08)
#define DPC_STATUS    REG32(DPC_BASE + 0x0C)
#define DPC_CLOCK     REG32(DPC_BASE + 0x10)
#define DPC_BUF_BUSY  REG32(DPC_BASE + 0x14)
#define DPC_PIPE_BUSY REG32(DPC_BASE + 0x18)
#define DPC_TMEM_BUSY REG32(DPC_BASE + 0x1C)

#define SI_BASE 0xA4800000
#define SI_DRAM_ADDR      REG32(SI_BASE)
#define SI_PIF_ADDR_RD64B REG32(SI_BASE + 0x04)
#define SI_PIF_ADDR_WR64B REG32(SI_BASE + 0x10)
#define SI_STATUS         REG32(SI_BASE + 0x18)

#define SI_DMA_BUSY  (1 << 0)
#define SI_IO_BUSY   (1 << 1)
#define SI_DMA_ERROR (1 << 3)

#define SI_CLEAR_INTERRUPT 0

#define PIF_BASE 0xBFC00000
#define PIF_RAM_START (PIF_BASE + 0x7C0)

#define MI_BASE 0xA4300000
#define MI_INTR REG32(MI_BASE + 0x08)
#define MI_MASK REG32(MI_BASE + 0x0C)

// Interrupt bits
#define MI_INTR_SP (1 << 0) // RSP Task done
#define MI_INTR_SI (1 << 1) // controller input available
#define MI_INTR_AI (1 << 2) // audio buffer swap
#define MI_INTR_VI (1 << 3) // vertical retrace
#define MI_INTR_PI (1 << 4) // ROM > RAM DMA done
#define MI_INTR_DP (1 << 5) // RDP done (Full_Sync)

// RSP
#define SP_BASE 0xa4040000
#define SP_DMA_SPADDR  REG32(SP_BASE)
#define SP_DMA_RAMADDR REG32(SP_BASE + 0x04)
#define SP_DMA_RDLEN   REG32(SP_BASE + 0x08)
#define SP_DMA_WRLEN   REG32(SP_BASE + 0x0c)
#define SP_STATUS      REG32(SP_BASE + 0x10)
#define SP_DMA_FULL    REG32(SP_BASE + 0x14)
#define SP_DMA_BUSY    REG32(SP_BASE + 0x18)
#define SP_SEMAPHORE   REG32(SP_BASE + 0x1c)

#define SP_PC_BASE 0xa4080000
#define SP_PC REG32(SP_PC_BASE)

#define SP_MEM_BASE 0xa4000000
#define DMEM_BASE 0x0000
#define IMEM_BASE 0x1000

#define RSP_HLT (1 << 0)
#define RSP_BRK (1 << 1)
#define RSP_BSY (1 << 2)
#define RSP_FUL (1 << 3)
#define RSP_IOF (1 << 4)
#define RSP_STP (1 << 5)
#define RSP_IOB (1 << 6)

#define CLR_HLT (1 << 0)
#define CLR_BRK (1 << 2)
#define CLR_INT (1 << 3)
#define CLR_STP (1 << 5)
#define CLR_IOB (1 << 7)

