//--------------------------------------------------------------------------------------------------
// File		: c6261_core.h
// Desc		: New鉄 コア 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6261_CORE_H__
#define	__C62EMU_C6261_CORE_H__

#include "common/types.h"
#include "interface/iclock.h"
#include "interface/idevice.h"
#include "interface/ivideodevice.h"
#include "interface/ivdcselector.h"
#include "interface/ivce.h"
#include "c6261_reg.h"
#include "c6261_pltt.h"
#include "c6261_vdcbussel.h"

namespace c62emu {
namespace c6261 {

class Core : public IDevice {
public:
	Core(
		IClock *cpu,
		IClock *psg,
		IVce *vce,
		IVdcSelector *vdcsel,
		IVideoDevice *supa,
		IVideoDevice *supb,
		IVideoDevice *aur,
		IVideoDevice *king);
	virtual ~Core();

	// IDevice
	virtual void reset() override;
	virtual void process() override;

private:
	void Interlace(bool shift1by2, bool use7MHz);
	void NonInterlace(bool line263, bool use7MHz);

	IClock			*mCpu;
	IClock			*mPsg;
	IClock			*mAurora;
	IVce			*mVce;
	IVideoDevice	*mKing;
	VdcBusSelector	*mVdcBusSel;
	Register		*mReg;
	Palette			*mPltt;
};


}	// c6261
}	// c62emu

#endif	// __C62EMU_C6261_CORE_H__
