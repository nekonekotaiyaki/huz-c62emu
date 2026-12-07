//--------------------------------------------------------------------------------------------------
// File		: c6273_icmdbusdevice.h
// Desc		: コマンドパケット用バス 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_ICMDBUSDEVICE_H__
#define	__C62EMU_C6273_ICMDBUSDEVICE_H__

#include "common/types.h"
#include "interface/idevice.h"

namespace c62emu {
namespace c6273 {

class ICmdBusDevice : public IDevice {
public:
	ICmdBusDevice() { }
	virtual ~ICmdBusDevice() { }
	virtual s32 onPacket(u16 value) = 0;

	// 実行中のコマンドの次のワードを、いま受け取れないか。
	// 真の間、バスは次のワードをFIFOから取り出さずに待つ 
	virtual bool isBlocked(u32 opcode, u32 option) = 0;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_ICMDBUSDEVICE_H__

