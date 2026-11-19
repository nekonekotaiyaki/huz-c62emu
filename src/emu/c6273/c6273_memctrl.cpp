//--------------------------------------------------------------------------------------------------
// File		: c6273_memctrl.cpp
// Desc		: AURORA メモリコントローラー 
//--------------------------------------------------------------------------------------------------
#include "c6273_memctrl.h"
#include "c6273_reg.h"
#include "c6273_pe_reg.h"
#include "c6273_timing.h"
#include "common/logger.h"

namespace c62emu {
namespace c6273 {

//--------------------------------------------------------------------------------------------------
// MemoryController
// Desc		: コンストラクタ
// Param	: ラスタライザ
// Return	: なし
//--------------------------------------------------------------------------------------------------
MemoryController::MemoryController(IAurRasterizer *r)
{
	// 破棄しちゃダメ 
	mRasterizer = r;
	mPE = nullptr;
}
//--------------------------------------------------------------------------------------------------
// ~MemoryController
// Desc		: デストラクタ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
MemoryController::~MemoryController()
{
}
//--------------------------------------------------------------------------------------------------
// isWideMode
// Desc		: 320x200モードかどうか（PE control registerのWDM）
// Param	: なし
// Return	: 真=320x200
//			: 偽=256x240
//--------------------------------------------------------------------------------------------------
bool MemoryController::isWideMode()
{
	u16 control = mPE->control();
	if (control & C6273_PE_CR_WDM) {
		return (true);
	}
	return (false);
}
//--------------------------------------------------------------------------------------------------
// onFrameSync
// Desc		: Frame syncでのバッファスワップとクリア（固定フレームレートモード）
// Param	: Display control register
//			: 垂直のずらし（EVB - VCE表示開始ラスター）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void MemoryController::onFrameSync(u16 dpctl, s32 shiftY)
{
	// 実機はここでTEとラスタライザの動作を中断し、PEは実行中の画素処理を終えて
	// アイドルになり、CPUのSRSTを待つ（未実装）。
	// BCM=10（テクスチャからのコピー）とDTTは、テクスチャバッファが前提のため未実装。
	// CAUTION: PEのレジスタ（PE control, IC mask, clear値）は、フレームシンクの時点でラッチする。
	//			実機はラインごとに読むはずで、途中の変更は反映されない 
	mRasterizer->latchFrame(
		dpctl,
		mPE->control(),
		mPE->icMask(),
		mPE->clearZ(),
		mPE->clearColor(),
		shiftY);

	// バッファクリア（BCM=01）の時間をPEから引く。
	// ヒドゥンクリアはBCM=0で使うので、クリア動作そのものがなく、時間も発生しない（Appendix B）。
	// TODO: BCM=10（テクスチャからのコピー）とDTTの時間 
	if (((dpctl & C6273_DPCTL_BCM_MASK) == C6273_DPCTL_BCM1)) {
		mPE->consumeClocks(C6273_CLK_BUFFER_CLEAR);
	}

}


}	// c6273
}	// c62emu

