//--------------------------------------------------------------------------------------------------
// File		: c6261_vdcsel.h
// Desc		: New鉄 VDCセレクタ  
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6261_VDC_SEL_H__
#define	__C62EMU_C6261_VDC_SEL_H__

#include "common/types.h"
#include "interface/ivideodevice.h"

namespace c62emu {
namespace c6261 {

#define	VDC_DCMODE_256		(0)
#define	VDC_DCMODE_320		(1)

class VdcSelector : public IVideoDevice {
public:
	VdcSelector(IVideoDevice *supa, IVideoDevice *supb, IVideoDevice *aur);
	virtual ~VdcSelector();
	virtual void process() override;
	virtual void reset() override;
	virtual void onVsync() override;
	virtual void onHsync(s32 raster) override;

	inline void setDotClockMode(s32 mode) {
	}

private:
	IVideoDevice	*mSupA;		// 破棄しない 
	IVideoDevice	*mSupB;		// 破棄しない 
	IVideoDevice	*mAurora;	// 破棄しない 
};

}	// c6261
}	// c62emu

#endif	// __C62EMU_C6261_VDC_SEL_H__

