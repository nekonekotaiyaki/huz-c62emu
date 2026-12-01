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
#include "c6273_cmdfifo.h"
#include "c6273_reg.h"

namespace c62emu {
namespace c6273 {

class MemoryController : public IDevice, public IPEBusReceiver, public ITextureSource {
public:
	MemoryController(IAurRasterizer *r);
	virtual ~MemoryController();

	bool isWideMode();
	void onFrameSync(u16 dpctl, s32 shiftY);
	void onVblankStart(u16 dpctl, s32 shiftY);
	void onHblank(u16 dpctl, s32 shiftY);
	bool directWrite(u32 bank, bool packed, u32 offset, u16 data);
	bool directRead(u32 bank, bool packed, u32 offset, u16 *data);
	void onCmtKick();
	void abortCmt();

	// 使える時間を受け取る（CMTの転送用）。IDevice::process()はパラメータを取れないので、専用 
	void onReceiveClock(u32 cycles);

	// メモリコントローラがバッファにアクセス中か（MSTAT: MBSY）。
	// いまは、コマンドマクロの転送中。SCTの実行を実装したら、その間も含める。
	// PEの描画やバッファクリアは、PEの仕事の列から判断する 
	inline bool isBusy() {
		return (mCmtBusy);
	}


	// IDevice
	virtual void reset() override;
	virtual void process() override;

	inline void attachTextureBuffer(TextureBuffer *t) {
		mTexBuff = t;
	}
	inline void attachCommandMacro(Register *reg, CmdFifo *fifo) {
		mReg = reg;
		mCmdFifo = fifo;
	}
	inline void attachPE(IPEBus *pe) {
		mPE = pe;
		mRasterizer->attachPE(pe);
	}


	// ITextureSource
	virtual const u16 *buffer(u32 bank) override;

	// IPEBusReceiver
	virtual void onFrameControl(u16 value) override;
	virtual bool writeTexel(u32 bank, u32 x, u32 y, u16 data) override;
	virtual bool readTexel(u32 bank, u32 x, u32 y, u16 *data) override;

private:
	void Swap(u16 dpctl, s32 shiftY, u16 frameControl);
	void StartCmt();
	void FinishCmt();
	bool ReadCmtWord(u16 *word);

	IAurRasterizer	*mRasterizer;
	IPEBus	*mPE;
	TextureBuffer	*mTexBuff;	// PEと、CPUのアクセスを、ここで受ける。CWT、DTTでも使う
	u16		mFrameControl;	// PE frame control register

	// コマンドマクロ（CMT）
	Register	*mReg;
	CmdFifo		*mCmdFifo;
	bool	mCmtBusy;		// 転送中（MSTAT: CMBSY）
	bool	mCmtPending;	// 起動要求あり（MSTAT: CMPND）。値は、起動するときにレジスタから取る 
	u32		mCmtBank;		// 次に読むバンク 
	u32		mCmtAddr;		// 次に読むバンク内アドレス（バイト）
	u32		mCmtRemain;		// 残りバイト数 
	s32		mCmtCycles;		// 転送に使える時間（クロック）。仕事がない間は貯めない 
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_MEMCTRL_H__

