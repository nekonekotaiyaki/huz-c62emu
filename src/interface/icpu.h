//--------------------------------------------------------------------------------------------------
// File		: icpu.h
// Desc		: CPU基底クラス
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_ICPU_H__
#define	__C62EMU_ICPU_H__

#include "common/types.h"
#include "idevice.h"
#include "iclock.h"

namespace c62emu {

// CPUのピンに当たる入口。onClock() はCPUクロックのサイクル数を渡して、そのぶん命令を進める。
// reset() は IDevice のもの（RESET ピンに当たる）。process() はCPUでは使わないので、空の実装でよい。
// 別のCPUを試すときは、これを実装して Machine につなぐ。
class ICpu : public IDevice, public IClock {
public:
	ICpu() { }
	virtual ~ICpu() { }

	// INT ピン（マスカブル割り込み）。asserted が true の間は要求を出し続ける。
	// level は割り込みレベル（V810の INTV3-INTV0）。レベルを持たないCPUは無視してよい
	virtual void setInt(bool asserted, u32 level) = 0;

	// NMI ピン（ノンマスカブル割り込み）。false→true の変化で要求を1回受け付ける
	virtual void setNmi(bool asserted) = 0;
};

}	// c62emu

#endif	//__C62EMU_ICPU_H__
