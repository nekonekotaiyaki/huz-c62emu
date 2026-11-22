//--------------------------------------------------------------------------------------------------
// File		: c6273_PE_reg.h
// Desc		: AURORA PEレジスタ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_PE_REG_H__
#define	__C62EMU_C6273_PE_REG_H__

#include "common/types.h"

// レジスタ 
#define	C6273_PE_REG_TEXTURE		(0x0)		// texture select register
#define	C6273_PE_REG_TARGET			(0x1)		// target register
#define	C6273_PE_REG_MASK			(0x2)		// mask register
#define	C6273_PE_REG_CONTROL		(0x3)		// PE control register
#define	C6273_PE_REG_CLEAR_Z		(0x4)		// clear z value register
#define	C6273_PE_REG_FRAME_CONTROL	(0x5)		// frame control register
#define	C6273_PE_REG_CLEAR_COLOR	(0x6)		// clear color value register
#define	C6273_PE_REG_IC_MASK		(0x7)		// I-C mask register
#define	C6273_PE_REG_FLASH_IC		(0x8)		// flash IC value register
#define	C6273_PE_REG_CLEAR_TEXTURE	(0x9)		// clear texture select register
#define	C6273_PE_REG_CLEAR_MASK		(0xa)		// clear mask register
#define	C6273_PE_REG_CWT_X_OFFSET	(0xb)		// CWT x offset register
#define	C6273_PE_REG_CWT_Y_OFFSET	(0xc)		// CWT y offset register

// PE target register (0x1)
#define	C6273_PE_TARGET_WBEN_MASK	(3 << 1)	// D/Z Buffer Write Enable
#define	C6273_PE_TARGET_WBEN_Z		(1 << 2)	// Z Buffer Write Enable（WBEN の上位ビット）
#define	C6273_PE_TARGET_WBEN_D		(1 << 1)	// D Buffer Write Enable
#define	C6273_PE_TARGET_RBSEL_Z		(1 << 0)	// Read from Z Buffer
 
// PE control register (0x3)
#define	C6273_PE_CR_FLSHC			(1 << 0)	// Flash color
#define	C6273_PE_CR_FLSHI			(1 << 1)	// Flash intensity
#define	C6273_PE_CR_RFOG			(1 << 2)	// R-FOG 
#define	C6273_PE_CR_FOG				(1 << 3)	// Fog mode
#define	C6273_PE_CR_TLM				(1 << 4)	// Texture light mode
#define	C6273_PE_CR_TLEN			(1 << 5)	// Texture light enable
#define	C6273_PE_CR_DZD				(1 << 6)	// Dither disable
#define	C6273_PE_CR_PES				(1 << 7)	// PE sync
#define	C6273_PE_CR_OLEN			(1 << 8)	// Overlay enable
#define	C6273_PE_CR_ZCAT			(1 << 9)	// Z Compare Always True
#define	C6273_PE_CR_C12M			(1 << 10)	// Color 12bit mode
#define	C6273_PE_CR_WDM				(1 << 11)	// Wide display mode
#define	C6273_PE_CR_SDW				(1 << 12)	// Shadow mode
#define	C6273_PE_CR_RSDW			(1 << 13)	// Reversed shadow
#define	C6273_PE_CR_FWOZ			(1 << 14)	// Fog without Z
#define	C6273_PE_CR_SSFT			(1 << 15)	// Shadow bit shift

// PE frame control register (0x5)
#define	C6273_PE_FC_SWP				(1 << 0)	// Swap。1を書くとバッファ切替えを行う
#define	C6273_PE_FC_BSL_MASK		(3 << 1)	// Buffer select
#define	C6273_PE_FC_BSL_SHIFT		(1)
#define	C6273_PE_FC_BSL_BUFFER0		(0 << 1)	// Buffer 0をfrontにする
#define	C6273_PE_FC_BSL_BUFFER1		(1 << 1)	// Buffer 1をfrontにする
#define	C6273_PE_FC_BSL_SWAP		(2 << 1)	// frontとbackを入れ替える（通常の使用）
#define	C6273_PE_FC_BSL_NONE		(3 << 1)	// 切替えをしない
#define	C6273_PE_FC_SWV				(1 << 3)	// Swap with Vblank。0=次のHblankで切替え
#define	C6273_PE_FC_RESET			(0x000c)	// 電源投入時、ハードリセット時（SWV=1, BSL=10, SWP=0）


namespace c62emu {
namespace c6273 {

class PERegister {
public:
	PERegister() { }
	virtual ~PERegister() { }

	inline void setReg(u8 addr, u16 value) {
		mReg[addr] = value;
	}
	inline u16 getReg(u8 addr) {
		return (mReg[addr]);
	}


private:
	u16	mReg[0xd];
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_PE_REG_H__

