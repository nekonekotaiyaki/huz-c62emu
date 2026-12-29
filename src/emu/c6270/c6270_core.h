//--------------------------------------------------------------------------------------------------
// File		: c6270_core.h
// Desc		: 7UP コア 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6270_CORE_H__
#define	__C62EMU_C6270_CORE_H__

#include "emu/device_test.h"
#include "common/types.h"
#include "interface/ivideodevice.h"
#include "interface/iardrport.h"
#include "interface/iirqline.h"
#include "interface/isuprasterizer.h"
#include "c6270_reg.h"
#include "c6270_bus.h"
#include "c6270_ram.h"

namespace c62emu {
namespace c6270 {

class Core : public IVideoDevice, public IArDrPort {
public:
	Core(ISupRasterizer *r);
	virtual ~Core();

	// IDevice
	virtual void reset() override;
	virtual void process() override { }

	// IVideoDevice
	virtual void onDotClock(u32 cycles) override;
	virtual void onHsync() override;
	virtual void onVsync() override;
	virtual void kickVideo() override;

	// IArDrPort（CPUバス）。16ビット幅なので part は 0 だけを使う。1（+2、+6）は何もしない 
	virtual u16 readSR(u32 part) override;
	virtual void writeAR(u32 part, u16 data) override;
	virtual u16 readDR(u32 part) override;
	virtual void writeDR(u32 part, u16 data) override;

	// 割り込み要求線（INT）。つなぐ先（割り込みコントローラ）は知らない。nullptr で外す 
	void setIrqLine(IIrqLine *irq);

private:
	bool IsIrqActive();
	void UpdateIrq();
	void WriteReg(u16 data);
	u16 ReadReg();
	void ReadVRAM();
	void WriteVRAM();
	void SyncVRAMBusy();
	void OnRaster(u32 lineDots, u32 cycles);
	void OnVblank();
	void DmaCopy();
	void GenerateSpriteLine(s32 ypos, s32 line);
	void GenerateBgLine(s32 ypos, s32 line);
	s32 DisplayLeft(u16 HSR);
	void FetchSprite(u8 *buff, s32 *width, const u16 *sat, s32 ypos);
	void DrawSpriteLine(u16 *lineBuff, s32 num);
	s32 CollectSprites(s32 ypos);
	s32 SearchableSATs();
	s32 CalcFetchSpriteDotBudget();
	s32 FetchSpriteDots(bool cgx);
	s32 CalcCPUToVRAMAccessBudget(bool isDisplayLine);

	ISupRasterizer	*mRasterizer;
	IIrqLine	*mIrq;
	bool		mIrqOut;	// 今出している割り込み要求 
	Register	*mReg;
	Bus			*mBus;
	Ram			*mRam;

	// 内部カウンタ 
	u32		mDot;
	u32		mDotClockCycles;
	s32		mRaster;
	bool	mIsRasterDone;
	bool	mIsDisplayDone;	// 前の垂直同期から後に、表示期間が終わったか 

	// ラインあたりのスプライトキャッシュ構造体 
	struct SPRITE {
		u32 index;		// sat番号 
		u16 sat[4];		// satそのもの 
		u16 dots[32];	// デコード済み  
	} mSpriteCache[16];

	// ラッチ 
	u16	mBxr;
	u16	mByr;
	u16	mVdw;
	u8	mBB;
	u8	mSB;
	u8	mSpriteMode;
	u8	mVramMode;
	u8	mScreen;
	u8	mCGMode;
	bool mIsBurst;

#if C62EMU_DEVICE_TEST
	// テストコード（c6270_core_test.cpp）
	void TestReset();
	void TestVsync();
#endif
};

}	// c6270
}	// c62emu

#endif	// __C62EMU_C6270_CORE_H__

