//--------------------------------------------------------------------------------------------------
// File		: c6230_reg.h
// Desc		: SOUNDBOX レジスタ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6230_REG_H__
#define	__C62EMU_C6230_REG_H__

#include "common/types.h"

// レジスタ 
#define	C6230_REG_PSG_CHSEL		(0x00)		// PSG Channel選択 
#define	C6230_REG_PSG_MAL		(0x01)		// PSG メインアンプレベル 
#define	C6230_REG_PSG_FRQL		(0x02)		// PSG チャンネル周波数（下位） 
#define	C6230_REG_PSG_FRQH		(0x03)		// PSG チャンネル周波数（上位） 
#define	C6230_REG_PSG_AL		(0x04)		// PSG チャンネルアンプレベル 
#define	C6230_REG_PSG_PAN		(0x05)		// PSG チャンネル左右音量 
#define	C6230_REG_PSG_WAVE		(0x06)		// PSG チャンネル波形 
#define	C6230_REG_PSG_NOISE		(0x07)		// PSG チャンネルノイズ 
#define	C6230_REG_PSG_LFOFRQ	(0x08)		// PSG LFO周波数 
#define	C6230_REG_PSG_LFOCR		(0x09)		// PSG LFO制御 
#define	C6230_REG_ADP_CR		(0x10)		// ADPCM 制御 
#define	C6230_REG_ADP_VOLL0		(0x11)		// ADPCM 左ボリューム#1
#define	C6230_REG_ADP_VOLR0		(0x12)		// ADPCM 右ボリューム#1
#define	C6230_REG_ADP_VOLL1		(0x13)		// ADPCM 左ボリューム#2
#define	C6230_REG_ADP_VOLR1		(0x14)		// ADPCM 右ボリューム#2
#define	C6230_REG_PCM_VOLL		(0x15)		// PCM 左ボリューム 
#define	C6230_REG_PCM_VOLR		(0x16)		// PCM 右ボリューム 

// ADPCM CR
#define	C6230_ADP_CR_DIV_MASK	(0x03)		// D1:D0=DIV。サンプリング周波数=31.47kHz/2^DIV
#define	C6230_ADP_CR_LINEAR0	(1 << 2)	// 直線補間#1（1=あり。31.47kHzでは無効）
#define	C6230_ADP_CR_LINEAR1	(1 << 3)	// 直線補間#2（1=あり。31.47kHzでは無効）
#define	C6230_ADP_CR_RESET0		(1 << 4)	// RST ADP#1（1=リセット状態、0=無効）
#define	C6230_ADP_CR_RESET1		(1 << 5)	// RST ADP#2（1=リセット状態、0=無効）

// ボリュームマスク（ADPCM、PCMとも6bit）
#define	C6230_ADP_VOL_MASK		(0x3f)		// 6bit
#define	C6230_PCM_VOL_MASK		(0x3f)		// 6bit

namespace c62emu {
namespace c6230 {

class Register {
public:
	Register() { }
	virtual ~Register() { }

	inline void setReg(u8 no, u8 value) {
		mReg[no] = value;
	}
	inline u8 getReg(u8 no) {
		return (mReg[no]);
	}

private:
	u8	mReg[0x17];
};

}	// c6230
}	// c62emu

#endif	// __C62EMU_C6230_REG_H__

