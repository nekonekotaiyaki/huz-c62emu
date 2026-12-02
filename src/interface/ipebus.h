//--------------------------------------------------------------------------------------------------
// File		: ipebus.h
// Desc		: AURORA PEバス 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IPEBUS_H__
#define	__C62EMU_IPEBUS_H__

#include "common/types.h"

namespace c62emu {

// PEの時間を使う仕事の種類 
enum class PEClockKind : u8 {
	General,		// 一般。PE busyだけが立つ 
	BufferClear,	// フレーム切り替えのバッファクリア。Buffer clear busyも立つ 
};

class IPEBus {
public:
	IPEBus() { }
	virtual ~IPEBus() { }
	virtual u16 icMask() = 0;
	virtual u16 flashIc() = 0;
	virtual u16 clearZ() = 0;
	virtual u16 clearColor() = 0;
	virtual u16 clearMask() = 0;
	virtual u16 control() = 0;
	virtual u16 mask() = 0;
	virtual u16 target() = 0;
	virtual u16 textureSelect() = 0;	// PE texture select register（TXTSEL）
	virtual u16 clearTexture() = 0;		// PE clear texture select register（CWT、DTTのバンクとISFT）
	virtual u16 cwtXOffset() = 0;		// PE CWT X offset register
	virtual u16 cwtYOffset() = 0;		// PE CWT Y offset register
	virtual void consumeClocks(PEClockKind kind, u32 clocks) = 0;
};

}	// c62emu

#endif	//__C62EMU_IPEBUS_H__

