//--------------------------------------------------------------------------------------------------
// File		: c6261_vdcsel.h
// Desc		: New鉄 VDCセレクタ  
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6261_VDC_SEL_H__
#define	__C62EMU_C6261_VDC_SEL_H__

#include "common/types.h"
#include "interface/ivideodevice.h"
#include "interface/ivdc.h"
#include "interface/ivdcselect.h"

namespace c62emu {
namespace c6261 {

#define	VDC_DCMODE_256		(0)
#define	VDC_DCMODE_320		(1)

class VdcSelector : public IVideoDevice {
public:
	VdcSelector(IVdc *supa, IVdc *supb, IVdc *aur, IVdcSelect *sel);
	virtual ~VdcSelector();
	virtual void process() override;
	virtual void reset() override;
	virtual void onVsync() override;
	virtual void onHsync(s32 raster) override;

	inline void setDotClockMode(s32 mode) {
	}

private:
	IVdc	*mSupA;			// 破棄しない 
	IVdc	*mSupB;			// 破棄しない 
	IVdc	*mAurora;		// 破棄しない 
	IVdcSelect	*mAurSel;	// 破棄しない 
};

}	// c6261
}	// c62emu

#endif	// __C62EMU_C6261_VDC_SEL_H__

