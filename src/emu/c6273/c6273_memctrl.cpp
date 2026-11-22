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
	mFrameControl = C6273_PE_FC_RESET;	// ハードリセット時の値 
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
// reset
// Desc		: リセット 
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void MemoryController::reset()
{
	mFrameControl = C6273_PE_FC_RESET;
	mRasterizer->setWriteMask(0xffff);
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
	// 自動スワップは、frontとbackを入れ替える。
	// CAUTION: 自動スワップがframe control registerのBSLに従うかは、マニュアルに記述がない 
	Swap(dpctl, shiftY, C6273_PE_FC_BSL_SWAP);
}
//--------------------------------------------------------------------------------------------------
// onVblankStart
// Desc		: 垂直ブランクの開始。手動スワップ（SWV=1）を実行する 
// Param	: Display control register
//			: 垂直のずらし（EVB - VCE表示開始ラスター）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void MemoryController::onVblankStart(u16 dpctl, s32 shiftY)
{
	if ((mFrameControl & C6273_PE_FC_SWP) && (mFrameControl & C6273_PE_FC_SWV)) {
		Swap(dpctl, shiftY, mFrameControl);
		mFrameControl &= ~C6273_PE_FC_SWP;
	}
}
//--------------------------------------------------------------------------------------------------
// onHblank
// Desc		: 水平ブランクの開始。手動スワップ（SWV=0）を実行する 
// Param	: Display control register
//			: 垂直のずらし（EVB - VCE表示開始ラスター）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void MemoryController::onHblank(u16 dpctl, s32 shiftY)
{
	// SWV=0は、次のHblankで切り替える。
	// TODO: Hblankスワップとクリアが、フレームシンクの自動スワップと重なったときは、
	//		フレームシンクのスワップとクリアは無視される（マニュアル）。未実装 
	if ((mFrameControl & C6273_PE_FC_SWP) && !(mFrameControl & C6273_PE_FC_SWV)) {
		Swap(dpctl, shiftY, mFrameControl);
		mFrameControl &= ~C6273_PE_FC_SWP;
	}
}
//--------------------------------------------------------------------------------------------------
// onFrameControl
// Desc		: PE frame control registerが書かれた
// Param	: 書かれた値 
// Return	: なし
//--------------------------------------------------------------------------------------------------
void MemoryController::onFrameControl(u16 value)
{
	fprintf(stderr, "fc write %04x\n", value);
	// SWPが1なら、切替え要求。実行するまで保持する。
	// CAUTION: 実機はMCがビジーのときFrame control registerの書き込みを待たせる（Appendix A）が、未実装 
	mFrameControl = value;
}
//--------------------------------------------------------------------------------------------------
// onWriteMask
// Desc		: PE mask registerが書かれた
// Param	: 書かれた値 
// Return	: なし
//--------------------------------------------------------------------------------------------------
void MemoryController::onWriteMask(u16 value)
{
	// Display bufferへの書き込みは、このマスクでビットごとに制限される（3.6.9.3）。
	// 実機は、Pixel FIFOがPEの前段なので、FIFOに残っている画素（直前の三角形の最後の部分、
	// 最大でFIFOの深さ分）にも、変更後のマスクが効く。
	// ここでは三角形単位で描くので、積んだ時点のマスクを使う（変更後に積まれた三角形から効く）。
	mRasterizer->setWriteMask(value);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// Swap
// Desc		: バッファの切替えとクリア 
// Param	: Display control register
//			: 垂直のずらし（EVB - VCE表示開始ラスター）
//			: frame control register
// Return	: なし
//--------------------------------------------------------------------------------------------------
void MemoryController::Swap(u16 dpctl, s32 shiftY, u16 frameControl)
{
	// 実機はここでTEとラスタライザの動作を中断し、PEは実行中の画素処理を終えて
	// アイドルになり、CPUのSRSTを待つ（未実装）。
	// BCM=10（テクスチャからのコピー）とDTTは、テクスチャバッファが前提のため未実装。
	// クリア値（clear color, clear Z）は、切替えを実行する時点の値が使われる（Appendix A）。
	// CAUTION: PE control、IC maskをいつ読むかは、マニュアルに記述がない。ここでは切替えの時点でラッチする。
	// CAUTION: 同じVblankで自動スワップと手動スワップが重なったときの動作は、マニュアルに記述がない。
	//			ここでは両方が呼ばれ、あとのframe controlが残る（クリア時間は2回引かれる）
	mRasterizer->swap(
		dpctl,
		mPE->control(),
		mPE->icMask(),
		mPE->clearZ(),
		mPE->clearColor(),
		mPE->clearMask(),
		frameControl,
		shiftY);

	// バッファクリア（BCM=01）の時間をPEから引く。
	// Hidden clear（BCM=0、HCE=1）は、クリア動作の時間が0（Appendix B）。ここでは引かない。
	// TODO: BCM=10（テクスチャからのコピー）とDTTの時間 
	if (((dpctl & C6273_DPCTL_BCM_MASK) == C6273_DPCTL_BCM1)) {
		mPE->consumeClocks(C6273_CLK_BUFFER_CLEAR);
	}
}


}	// c6273
}	// c62emu

