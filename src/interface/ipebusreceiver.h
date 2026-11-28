//--------------------------------------------------------------------------------------------------
// File		: ipebusreceiver.h
// Desc		: PE側の導線。PEがメモリコントローラに頼む口
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IPEBUS_RECEIVER_H__
#define	__C62EMU_IPEBUS_RECEIVER_H__

#include "common/types.h"

namespace c62emu {

class IPEBusReceiver {
public:
	IPEBusReceiver() { }
	virtual ~IPEBusReceiver() { }
	virtual void onFrameControl(u16 value) = 0;	// PE frame control registerが書かれた

	// Texture bufferへのアクセス。バンクのサイズ外、またはバンク内のアドレス（x + 256y）が64K以上なら失敗（偽）。
	// データは9bit（上位ビットは0）。PEは、失敗したらonError()を呼ぶ 
	virtual bool writeTexel(u32 bank, u32 x, u32 y, u16 data) = 0;
	virtual bool readTexel(u32 bank, u32 x, u32 y, u16 *data) = 0;
};

}	// c62emu

#endif	//__C62EMU_IPEBUS_RECEIVER_H__

