//--------------------------------------------------------------------------------------------------
// File		: c6273_icmdbus.h
// Desc		: コマンドパケット用バス 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_ICMDBUS_H__
#define	__C62EMU_C6273_ICMDBUS_H__

#include "common/types.h"

namespace c62emu {
namespace c6273 {

// 処理時間の出どころ 
enum class CmdCostKind : u8 {
	TE,			// TE（頂点の変換など）
	Raster,		// ラスタライザ（画素の出力）
};

class ICmdBus {
public:
	ICmdBus() { }
	virtual ~ICmdBus() { }
	virtual void onResult(u8 no, u16 data) = 0;
	virtual void onError() = 0;
	virtual void onIrqRequest(u16 kind) = 0;
	virtual void onCost(CmdCostKind kind, u32 clocks) = 0;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_ICMDBUS_H__


