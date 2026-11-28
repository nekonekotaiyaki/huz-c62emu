//--------------------------------------------------------------------------------------------------
// File		: c6273_memctrl.h
// Desc		: AURORA メモリコントローラー 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_MEMCTRL_H__
#define	__C62EMU_C6273_MEMCTRL_H__

#include "common/types.h"
#include "interface/idevice.h"
#include "interface/iaurrasterizer.h"
#include "interface/ipebus.h"
#include "interface/ipebusreceiver.h"
#include "c6273_texbuff.h"

namespace c62emu {
namespace c6273 {

class MemoryController : public IDevice, public IPEBusReceiver {
public:
	MemoryController(IAurRasterizer *r);
	virtual ~MemoryController();

	bool isWideMode();
	void onFrameSync(u16 dpctl, s32 shiftY);
	void onVblankStart(u16 dpctl, s32 shiftY);
	void onHblank(u16 dpctl, s32 shiftY);
	bool directWrite(u32 bank, bool packed, u32 offset, u16 data);
	bool directRead(u32 bank, bool packed, u32 offset, u16 *data);

	// IDevice
	virtual void reset() override;
	virtual void process() override { }

	inline void attachTextureBuffer(TextureBuffer *t) {
		mTexBuff = t;
	}
	inline void attachPE(IPEBus *pe) {
		mPE = pe;
		mRasterizer->attachPE(pe);
	}


	// IPEBusReceiver
	virtual void onFrameControl(u16 value) override;
	virtual bool writeTexel(u32 bank, u32 x, u32 y, u16 data) override;
	virtual bool readTexel(u32 bank, u32 x, u32 y, u16 *data) override;

private:
	void Swap(u16 dpctl, s32 shiftY, u16 frameControl);

	IAurRasterizer	*mRasterizer;
	IPEBus	*mPE;
	TextureBuffer	*mTexBuff;	// PEと、CPUのアクセスを、ここで受ける。CWT、DTTでも使う
	u16		mFrameControl;	// PE frame control register
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_MEMCTRL_H__

