//--------------------------------------------------------------------------------------------------
// File		: c6272_scsi.h
// Desc		: KING SCSI インターフェース部（イニシエータ専用）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6272_SCSI_H__
#define	__C62EMU_C6272_SCSI_H__

#include "common/types.h"
#include "interface/idevice.h"
#include "interface/iscsitarget.h"
#include "c6272_reg.h"
#include "c6272_scsibus.h"

// SCSI→KRAM DMA が 1H（63.556us）に転送できるバイト数。
// 資料の「非同期 1.5Mバイト/秒」から計算した上限で、実機のタイミングを再現したものではない。
// CAUTION: 1ワード(2バイト)単位で動くので偶数にしている 
#define	C6272_SCSI_DMA_BYTES_PER_H		(94)

namespace c62emu {
namespace c6272 {

class Kbus;
class Scsi : public IDevice {
public:
	Scsi(Register *r, Kbus *bus, ScsiBus *scsi);
	virtual ~Scsi();

	virtual void reset() override;
	virtual void process() override;	// 1H 

	// CPUからのレジスタアクセス（L=D0-15、H=D16-31）
	u16 readRegL(u8 reg);
	u16 readRegH(u8 reg);
	void writeRegL(u8 reg, u16 data);
	void writeRegH(u8 reg, u16 data);

private:
	u8 CurrentBusStatus();		// REG.04
	bool PhaseMatch();
	void DriveBus();
	void PulseAck();
	u8 PseudoDmaRead();
	void PseudoDmaWrite(u8 data);
	void StartDma();
	void RunDma();
	void FinishDma();
	void UpdateStatus();

	Register	*mReg;
	Kbus		*mBus;
	ScsiBus		*mScsi;

	// レジスタ 
	u8		mOdata;			// REG.00 W 
	u8		mIcmd;			// REG.01 
	u8		mMode;			// REG.02 
	u8		mTcmd;			// REG.03 
	u8		mDmaCtl;		// REG.0B W 
	u32		mDmaAddr;		// REG.09。bit17=A/B、bit16-0=KRAMアドレス 
	u32		mDmaCount;		// REG.0A。バイト数。0 から開始すると 0x40000（256Kバイト）になる

	// 状態 
	bool	mDmaRun;		// SCSI→KRAM DMA が動作中 
	bool	mDmaEnd;		// REG.0B R の DMA END 
	bool	mDmaIrq;		// DMA END 割り込み要求（ステータスレジスタ D13）
	bool	mIrq;			// SCSI ブロック割り込み要求（ステータスレジスタ D14、BUS&STATUS の INT）
	bool	mMismatch;		// 直近でフェーズ不一致だったか（割り込みは一致→不一致の変化で立てる）
	bool	mHaveLo;		// DMA 中、下位バイトを受け取り済み 
	u8		mLo;
};

}	// c6272
}	// c62emu

#endif	// __C62EMU_C6272_SCSI_H__

