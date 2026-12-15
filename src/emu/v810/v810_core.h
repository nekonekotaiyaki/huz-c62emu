//--------------------------------------------------------------------------------------------------
// File		: v810_core.h
// Desc		: V810 コア
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_V810_CORE_H__
#define	__C62EMU_V810_CORE_H__

#include "common/types.h"
#include "interface/icpu.h"
#include "interface/ibus.h"
#include "v810_reg.h"
#include "v810_inst.h"

namespace c62emu {
namespace v810 {

// 命令単位で進めるインタプリタ。パイプラインはモデル化しない。
// onClock() で渡されたサイクルを命令ごとのサイクルで消費する（余りは次の呼び出しへ持ち越す）。
class Core : public ICpu {
public:
	Core(IBus *bus);
	virtual ~Core();

	// IDevice（process() はCPUでは使わない）
	virtual void reset() override;
	virtual void process() override { }

	// ICpu
	virtual void setInt(bool asserted, u32 level) override;
	virtual void setNmi(bool asserted) override;

	// IClock（V810のクロック）
	virtual void onClock(u32 cycles) override;

	// 命令を1つだけ進める。消費したサイクルを返す
	u32 step();

	// 実行した総サイクル
	inline u64 cycles() {
		return (mCycles);
	}

	// デバッガ・テスト用。レジスタとフラグ
	inline Context *context() {
		return (&mCtx);
	}

private:
	void Decode(Decoded *d);
	bool AcceptInterrupt();
	bool HasPendingInterrupt();

	Context	mCtx;
	u64		mCycles;
	s32		mBudget;		// onClock() で受け取って、まだ使っていないサイクル（命令の使いすぎで負になる）

	// 割り込み入力
	bool	mIntAsserted;
	u32		mIntLevel;
	bool	mNmiPin;
	bool	mNmiPending;	// NMIの要求。NP=1 の間は保持して、NP=0 になってから受け付ける
};

}	// v810
}	// c62emu

#endif	// __C62EMU_V810_CORE_H__
