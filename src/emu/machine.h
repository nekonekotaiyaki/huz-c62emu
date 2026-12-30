//--------------------------------------------------------------------------------------------------
// File		: machine.h
// Desc		: エミュレータ本体 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_MACHINE_H__
#define	__C62EMU_MACHINE_H__

#include "emu/device_test.h"
#include "common/types.h"
#include "interface/iinput.h"
#include "interface/ivce.h"
#include "interface/ivdcselector.h"
#include "interface/irasterizer.h"
#include "interface/isoundbox.h"
#include "interface/idevice.h"
#include "interface/ipio.h"
#include "bus/bus_core.h"
#include "v810/v810_core.h"
#include "itc/itc_core.h"
#include "tmc/tmc_core.h"
#include "kport/kport_core.h"
#include "pio/pio_core.h"
#include "ioc/ioc_core.h"
#include "c6261/c6261_core.h"
#include "c6270/c6270_core.h"
#include "c6271/c6271_core.h"
#include "c6272/c6272_core.h"
#include "c6273/c6273_core.h"
#include "c6230/c6230_core.h"
#include "scsi/scsi_cdrom.h"
#include "nmi_or.h"

// reset() で呼ぶデバイスの最大数
#define	MACHINE_DEVICE_MAX	(16)

namespace c62emu {

class Machine {
public:
	Machine(
		IVce *vce,
		IVdcSelector *vdcsel,
		IRasterizer *supa,
		IRasterizer *supb,
		IRasterizer *aur,
		IRasterizer *king,
		IRasterizer *rain,
		ISoundBox *sb,
		IInput *mInput,
		const KPORTSETTING *kport);
	virtual ~Machine();

	void reset();
	void run();
	void setRom(const u8 *data, u32 size);
	void attachCdrom(ICdMedia *media);
	void changeDisc(ICdMedia *media);
	IPioHost *pioHost();

private:
	void AddDevice(IDevice *device);

	c6261::Core	*mNT;
	c6270::Core	*mSUP[2];
	c6271::Core	*mRAINBOW;
	c6272::Core	*mKING;
	c6273::Core	*mAURORA;
	c6230::Core	*mSB;

	// CPU、バス、バスに載るデバイス 
	bus::Core	*mBus;
	v810::Core	*mCPU;
	itc::Core	*mITC;
	tmc::Core	*mTMC;
	kport::Core	*mKPORT;
	pio::Core	*mPIO;
	ioc::Core	*mIOC;
	NmiOr		*mNmiOr;

	// CD-ROM ドライブ。attachCdrom() を呼ぶまでは、つながっていない 
	scsi::Cdrom	*mCdrom;

	// reset() で順に呼ぶデバイス 
	IDevice		*mDevice[MACHINE_DEVICE_MAX];
	u32			mDeviceCount;

	// 破棄しない 
	IInput		*mInput;

#if C62EMU_DEVICE_TEST
	// テストコード（machine_test.cpp）
	void TestReset();
	void TestRun();
#endif
};

}	// c62emu

#endif	// __C62EMU_MACHINE_H__

