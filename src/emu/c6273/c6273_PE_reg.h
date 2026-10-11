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
#define	C6273_PE_CR_ZCAT			(1 << 9)	// Z Compare Always True
 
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

