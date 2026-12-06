//--------------------------------------------------------------------------------------------------
// File		: c6273_core.h
// Desc		: AURORA コア 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_CORE_H__
#define	__C62EMU_C6273_CORE_H__

#include "common/types.h"
#include "interface/ivideodevice.h"
#include "interface/iauroraselect.h"
#include "interface/iclock.h"
#include "interface/iaurrasterizer.h"
#include "c6273_reg.h"
#include "c6273_cmdfifo.h"
#include "c6273_cmdbus.h"
#include "c6273_pixelfifo.h"
#include "c6273_memctrl.h"
#include "c6273_spctrl.h"
#include "c6273_texbuff.h"

namespace c62emu {
namespace c6273 {

class Core : public IVideoDevice, public IAuroraSelect, public IClock {
public:
	Core(IAurRasterizer *r);
	virtual ~Core();

	// IDevice
	virtual void reset() override;
	virtual void process() override { }

	// IClock
	virtual void onClock(u32 cycles) override;

	// IVideoDevice
	virtual void onDotClock(u32 cycles) override;
	virtual void onHsync() override;
	virtual void onVsync() override;
	virtual void kickVideo() override;

	// IVdcSelect
	virtual bool selected() override {
		return ((mReg->getReg(C6273_REG_MSTAT) & C6273_MSTAT_SEL) != 0);
	}

	// CPUバスからのアクセス 
	void writeReg(u8 no, u16 data);
	u16 readReg(u8 no);

	// 割り込みの出力。Interrupt status registerのビットのうち、Interrupt mask registerで許可されたものがあれば真 
	bool isIrqAsserted();
	bool isMemoryBusy();

	// Texture bufferへのCPUダイレクトアクセス。バンクはCMTBKで決まる 
	void writeToTBuff(bool packed, u32 offset, u16 data);
	u16 readFromTBuff(bool packed, u32 offset);

private:
	void UpdateVblank();
	void CompareRasterHit(bool interrupt);
	void OnVblankStart();
	void OnHblank();
	void OnFrameSync();
	u32 BlankStart();

	Register			*mReg;
	CmdFifo				*mCmdFifo;
	PixelFifo			*mPixelFifo;
	CmdBus				*mCmdBus;
	IAurRasterizer		*mRasterizer;
	MemoryController	*mMemCtrl;
	SpriteController	*mSprite;
	TextureBuffer		*mTexBuff;

	// ビデオタイミング 
	u32		mDot;		// 水平カウンタ。HSYNC立ち下がりからのドット数 
	s32		mRaster;	// 垂直カウンタ。VSYNC立ち下がりからのHSYNC数（ラスター）
	bool	mRasterHit;	// Raster hitの比較器の出力。ラスターカウンタとRHCが一致している
	u16		mHtim;		// HSYNCでラッチしたHTIM 
	u16		mVtim;		// VSYNCでラッチしたVTIM 
	u32		mVblRemain;	// Frame syncまでの残りVBlank数 

#ifdef C62EMU_DEBUG
	void SendCommand(const u16 *words, u32 count);
	void PlaceMacro(u16 bank, u32 addr, const u16 *words, u32 count);
	void KickMacro(u16 bank, u32 addr, u32 count);
	void TestTextureInit();
	void TestDrawDirect();
	static const u16 TEST_MACRO_BANK = 1;
	static const u32 TEST_MACRO_STRIDE = 0x400;	// コマンド列を置く間隔（バイト）
	static const u32 TEST_MACRO_WORDS_MAX = TEST_MACRO_STRIDE / 2;	// 1つのコマンド列の最大ワード数 
	u32 mTestMacroWords;
	void TestInit();
	void TestDraw();
	u32 BuildTestLines(u16 *out, u32 capacity);
	u32 BuildTestOverlay(u16 *out, u32 capacity);
	void TestSpriteInit();
	void TestSprite();
	static const u32 TEST_SPRITE_COUNT = 10;	// テスト用SCTの数 
	static const u16 TEST_SPRITE_BANK = 3;	// SCTとパラメータテーブルを置くバンク 
#endif
	
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_CORE_H__

