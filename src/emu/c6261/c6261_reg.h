//--------------------------------------------------------------------------------------------------
// File		: c6261_reg.h
// Desc		: New鉄観音 レジスタ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6261_REG_H__
#define	__C62EMU_C6261_REG_H__

#include "common/types.h"

// 内部レジスタ 
#define	C6261_REG_CR			(0x00)	// R00
#define	C6261_REG_CPA			(0x01)	// R01
#define	C6261_REG_CPW			(0x02)	// R02
#define	C6261_REG_CPR			(0x03)	// R03
#define	C6261_REG_CPO1			(0x04)	// R04
#define	C6261_REG_CPO2			(0x05)	// R05
#define	C6261_REG_CPO3			(0x06)	// R06
#define	C6261_REG_CPO4			(0x07)	// R07
#define	C6261_REG_PRI1			(0x08)	// R08
#define	C6261_REG_PRI2			(0x09)	// R09
#define	C6261_REG_CKY			(0x0a)	// R0A
#define	C6261_REG_CKU			(0x0b)	// R0B
#define	C6261_REG_CKV			(0x0c)	// R0C
#define	C6261_REG_CCR			(0x0d)	// R0D
#define	C6261_REG_BLE			(0x0e)	// R0E
#define	C6261_REG_SPBL			(0x0f)	// R0F
#define	C6261_REG_BL1A			(0x10)	// R10
#define	C6261_REG_BL1B			(0x11)	// R11
#define	C6261_REG_BL2A			(0x12)	// R12
#define	C6261_REG_BL2B			(0x13)	// R13
#define	C6261_REG_BL3A			(0x14)	// R14
#define	C6261_REG_BL3B			(0x15)	// R15

// ステータスレジスタマスク 
#define	C6261_SR_MASK_AR		(0x1f  << 0)	// アドレスレジスタの値 
#define	C6261_SR_MASK_RASTER	(0x1ff << 5)	// ラスターカウント 
#define	C6261_SR_MASK_OE		(0x1   << 14)	// ラスターが奇数か偶数か 
#define	C6261_SR_MASK_DISP		(0x1   << 15)	// 表示期間中かV/Hブランク中か 

namespace c62emu {
namespace c6261 {

class Register {
public:
	Register() { }
	virtual ~Register() { }

	inline u16 *get() {
		return (&mReg[0]);
	}

	inline void setReg(u8 no, u16 value) {
		mReg[no] = value;
	}
	inline u16 getReg(u8 no) {
		return (mReg[no]);
	}

	inline void writeAddressReg(u16 addr) {
		mAddressReg = addr & 0x1f;
		SET_SR_AR(addr);
	}
	inline u16 readStatusReg() {
		return (mStatusReg);
	}

	// SR
	inline void SET_SR_AR(u16 ar) {
		mStatusReg = (mStatusReg & ~C6261_SR_MASK_AR) | (ar & 0x1f);
	}
	inline void SET_SR_RASTER(u16 c) {
		mStatusReg = (mStatusReg & ~C6261_SR_MASK_RASTER) | ((c & 0x1ff) << 5);
	}
	inline void SET_SR_OE(u16 oe) {
		mStatusReg = (mStatusReg & ~C6261_SR_MASK_OE) | ((oe & 0x1) << 14);
	}
	inline void SET_SR_DISP(u16 disp) {
		mStatusReg = (mStatusReg & ~C6261_SR_MASK_DISP) | ((disp & 0x1) << 15);
	}

private:
	u16	mReg[0x16];
	u16	mAddressReg;
	u16	mStatusReg;
};

}	// c6261
}	// c62emu

#endif	// __C62EMU_C6261_REG_H__
