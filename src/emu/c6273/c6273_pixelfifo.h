//--------------------------------------------------------------------------------------------------
// File		: c6273_pixelfifo.h
// Desc		: AURORA ピクセルFIFO 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_PIXEL_FIFO_H__
#define	__C62EMU_C6273_PIXEL_FIFO_H__

#include "common/types.h"
#include "interface/idevice.h"
#include "c6273_reg.h"

// フラグメントFIFOの深さ（画素数）。
// CAUTION: マニュアルに記述がない。10万トライアングル/秒の見積もりのために64とした推定値 
#define	C6273_PIXELFIFO_DEPTH	(64)


namespace c62emu {
namespace c6273 {

class PixelFifo : public IDevice {
public:
	PixelFifo();
	virtual ~PixelFifo();

	// IDevice
	virtual void reset() override;
	virtual void process() override { }

	void push(u32 pixels);
	u32 pop(u32 pixels);

	inline u32 count() {
		return (mCount);
	}
	inline bool isEmpty() {
		return (mCount == 0);
	}
	inline bool hasSpace() {
		return (mCount < C6273_PIXELFIFO_DEPTH);
	}

private:
	u32	mCount;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_PIXEL_FIFO_H__

