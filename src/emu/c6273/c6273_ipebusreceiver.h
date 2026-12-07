//--------------------------------------------------------------------------------------------------
// File		: c6273_ipebusreceiver.h
// Desc		: PE側の導線。PEがメモリコントローラに頼む口
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_IPEBUSRECEIVER_H__
#define	__C62EMU_C6273_IPEBUSRECEIVER_H__

#include "common/types.h"

namespace c62emu {
namespace c6273 {

class IPEBusReceiver {
public:
	IPEBusReceiver() { }
	virtual ~IPEBusReceiver() { }
	virtual void onFrameControl(u16 value) = 0;	// PE frame control registerが書かれた

	// MCのBusy信号。バッファ切替え（SWP）の要求が、実行されるまで真。
	// PEは、この間、frame control registerの書き込みを待たせる（Appendix A）
	virtual bool isFrameControlBusy() = 0;

	// MCのBuffer Clear Busy信号（MSTAT: BCBSY）。バッファクリアの期間中、真 
	virtual bool isBufferClearBusy() = 0;

	// Texture bufferへのアクセス。バンクのサイズ外、またはバンク内のアドレス（x + 256y）が64K以上なら失敗（偽）。
	// データは9bit（上位ビットは0）。PEは、失敗したらonError()を呼ぶ 
	virtual bool writeTexel(u32 bank, u32 x, u32 y, u16 data) = 0;
	virtual bool readTexel(u32 bank, u32 x, u32 y, u16 *data) = 0;
};

}	// c6273
}	// c62emu

#endif	//__C62EMU_C6273_IPEBUSRECEIVER_H__

