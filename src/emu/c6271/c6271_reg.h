//--------------------------------------------------------------------------------------------------
// File		: c6271_reg.h
// Desc		: RAINBOW レジスタ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6271_REG_H__
#define	__C62EMU_C6271_REG_H__

#include "common/types.h"
#include <string.h>

// 内部レジスタ 
#define	C6271_REG_SCROLL		(0x00)		// R00 水平スクロール 
#define	C6271_REG_CR			(0x01)		// R01 コントロール 
#define	C6271_REG_NRLY			(0x02)		// R02 ヌルラン Y成分 
#define	C6271_REG_NRLU			(0x03)		// R03 ヌルラン U成分 
#define	C6271_REG_NRLV			(0x04)		// R04 ヌルラン V成分 
#define	C6271_REG_HSYNC			(0x05)		// R05 水平同期調整 


// バスでは別のレジスタとして見える 
// CPUバスにだけあるレジスタ番号。R00の上位バイト。
#define	C6271_REG_SCROLLH		(0x06)		

// R01 コントロール 
#define	C6271_CR_SRT			(1 << 0)	// 1=リセット解除、0=ソフトリセット 
#define	C6271_CR_CHR			(1 << 1)	// 1=円筒モード（水平スクロールが256でラップする）
#define	C6271_CR_FTS			(1 << 2)	// 1=ブロックノイズフィルタ有効 

namespace c62emu {
namespace c6271 {

class Register {
public:
	Register() { }
	virtual ~Register() { }

	inline void setReg(u8 no, u16 value) {
		mReg[no] = value;
	}
	inline u16 getReg(u8 no) {
		return (mReg[no]);
	}

	// リセットでクリアされるもの。
	// 逆量子化テーブルはRAMであり、リセットでクリアされる記述はないので変更しない
	inline void clear() {
		memset(mReg, 0, sizeof(mReg));
	}

	// 逆量子化テーブル 
	inline void setInvQt(u8 *t, s32 offset, u32 len) {
		memcpy(mInvQt + offset, t, len);
	}
	inline u8 *getInvQt() {
		return (mInvQt);
	}

	// 量子化係数 
	inline void setQc(u8 qc) {
		mQc = qc;
	}
	inline u8 qc() {
		return (mQc);
	}

private:
	u16	mReg[6];
	u8	mInvQt[64 * 2];		// ダウンロードされたままのテーブル（QCx 乗算前）
	u8	mQc;
};

}	// c6271
}	// c62emu

#endif	// __C62EMU_C6271_REG_H__

