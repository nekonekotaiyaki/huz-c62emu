//--------------------------------------------------------------------------------------------------
// File		: ivideodevice.h
// Desc		: ビデオデバイス基底クラス 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IVIDEO_DEVICE_H__
#define	__C62EMU_IVIDEO_DEVICE_H__

#include "common/types.h"
#include "idevice.h"

// VCEのラスター番号（システムの定義。NTSCの走査線番号とは一致しない）。
// ラスター0は同期パルスの先頭。22から240ライン表示する（22?261）
#define	C62EMU_VIDEO_TOP_LINE	(22)
#define	C62EMU_VIDEO_LINES		(240)

namespace c62emu {

class IVideoDevice : public IDevice {
public:
	IVideoDevice() { }
	virtual ~IVideoDevice() { }
	virtual void onDotClock(u32 cycles) = 0;
	virtual void onHsync() = 0;
	virtual void onVsync() = 0;
	virtual void kickVideo() = 0;
};

}	// c62emu

#endif	// __C62EMU_IVIDEO_DEVICE_H__

