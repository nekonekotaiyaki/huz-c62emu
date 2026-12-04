//--------------------------------------------------------------------------------------------------
// File		: c6273_spctrl.h
// Desc		: AURORA スプライトコントローラー 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_SPCTRL_H__
#define	__C62EMU_C6273_SPCTRL_H__

#include "common/types.h"
#include "interface/idevice.h"
#include "interface/iaurrasterizer.h"
#include "c6273_reg.h"
#include "c6273_memctrl.h"
#include <vector>

namespace c62emu {
namespace c6273 {

class SpriteController : public IDevice {
public:
	SpriteController(Register *r, MemoryController *mc, IAurRasterizer *rasterizer);
	virtual ~SpriteController();

	// IDevice
	virtual void reset() override;
	virtual void process() override;

	// 使える時間を受け取る。動作中でなければ、貯めない 
	void onReceiveClock(u32 cycles);

	// Sprite control registerへの書き込み。スプライト描画を起動する 
	void kick();

	// 動作を中断する。割り込み（SPDONE）は立てない 
	void abort();

	// 動作中か（MSTAT: SBSY）
	inline bool isBusy() {
		return (mBusy);
	}

private:
	bool ReadWord(u32 address, u16 *word);
	bool ReadSct(u32 address, u32 words, u16 *sct);

	Register			*mReg;
	MemoryController	*mMemCtrl;
	IAurRasterizer		*mRasterizer;

	bool	mBusy;
	u32		mCdResult;	// 衝突判定の結果（フィールドiが bit4i+3:4i）。動作の終わりに、CD result registerへORする 
	u32		mRemain;	// 動作の残り時間（クロック）
	s32		mCycles;	// 使える時間（クロック）。動作中でなければ、貯めない 

	// 起動1回分の作業用 
	std::vector<IAurRasterizer::SPRITE>		mSprites;
	std::vector<IAurRasterizer::SPRITE_ROW>	mRows;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_SPCTRL_H__

