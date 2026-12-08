//--------------------------------------------------------------------------------------------------
// File		: c6272_bg.h
// Desc		: KING BG面処理部 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6272_BG_H__
#define	__C62EMU_C6272_BG_H__

#include "common/types.h"
#include "interface/ivideodevice.h"
#include "interface/ikingrasterizer.h"
#include "c6272_reg.h"

namespace c62emu {
namespace c6272 {

class Bg : public IVideoDevice {
public:
	Bg(Register *r, IKingRasterizer *rasterizer);
	virtual ~Bg();

	// IDevice
	virtual void reset() override;
	virtual void process() override { }

	// IVideoDevice
	// kickVideo は、使うようになったら Core から呼ぶ 
	virtual void onDotClock(u32 cycles) override;
	virtual void onHsync() override;
	virtual void onVsync() override;
	virtual void kickVideo() override { }

	// CPUからの書き込み（Registerへ書き込んだあとに呼ぶ）
	void onWriteMicroData(u16 data);

	// A側（BGの処理に使う値）
	// Hレジスタは、次のHSYNCで有効になった値 
	inline u16 getRegA(u8 no) {
		return (mHReg[no]);
	}
	// マイクロプログラムは、次のラスターから有効になった値 
	inline u16 getMicro(u8 index) {
		return (mMpA[index & 0xf]);
	}
	inline u8 getMpsw() {
		return (mMpsw);
	}

private:
	Register		*mReg;
	IKingRasterizer	*mRasterizer;
	s32				mRaster;		// VSYNCからのラスター数 
	IKingRasterizer::BGLINE	mLine;	// ラスタライザへ渡す1ライン分 

	// Hレジスタ（レジスタ番号で引く。使うのは REG.12, 20-2B, 30-3D）
	u16	mHReg[C6272_REG_BG_AFINY0 + 1];

	// マイクロプログラム RAM（9bit × 16）。W側はCPUが書く側、A側はBGが実行する側 
	u16	mMpW[16];
	u16	mMpA[16];
	u8	mMpsw;
};

}	// c6272
}	// c62emu

#endif	// __C62EMU_C6272_BG_H__

