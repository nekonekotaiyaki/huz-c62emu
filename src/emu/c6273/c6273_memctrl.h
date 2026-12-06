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
#include <deque>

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

	// DTTの保留のうち、終わっているものを確定する。待たない。フレームの終わりで呼ぶ 
	void pollDtt();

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

	// PE（スプライトコントローラが、PEのレジスタ値を読む）
	inline IPEBus *peBus() {
		return (mPE);
	}


	// ITextureSource
	virtual const u16 *buffer(u32 bank) override;
	virtual void settle(u32 bank) override;

	// IPEBusReceiver
	virtual void onFrameControl(u16 value) override;
	virtual bool isFrameControlBusy() override;
	virtual bool isBufferClearBusy() override;
	virtual bool writeTexel(u32 bank, u32 x, u32 y, u16 data) override;
	virtual bool readTexel(u32 bank, u32 x, u32 y, u16 *data) override;

private:
	void Swap(u16 dpctl, s32 shiftY, u16 frameControl);
	void StartCmt();
	void FinishCmt();
	bool ReadCmtWord(u16 *word);

	// DTT（Display to Texture copy）。スワップで、ラスタライザへDisplay bufferのコピーを命令して保留にし、
	// 保留したバンクに触るとき（または、フレームの終わりに終わっていたとき）に、Texture bufferへ書く（確定）
	struct DTT_PENDING {
		s32		ticket;
		u32		bank;		// バンクグループの左上のバンク 
		u32		bw, bh;		// バンクグループの大きさ（バンク数）
		u16		xOffset;	// PE CWT X offset register 
		u16		yOffset;	// PE CWT Y offset register 
		u16		icMask;
		bool	pack;		// 12bitから9bitへパックする（C12M=0）
		bool	wide;		// 320x200モード 
		u32		banks;		// 書き込む可能性のあるバンクのビット 
	};
	void BeginDtt(u16 clearTexture, u16 cwtX, u16 cwtY, u16 peControl, u16 icMask);
	void SettleBank(u32 bank);
	void FinishDtt(const DTT_PENDING &p);
	std::deque<DTT_PENDING>	mDttPending;	// 古い順 

	IAurRasterizer	*mRasterizer;
	IPEBus	*mPE;
	TextureBuffer	*mTexBuff;	// PEと、CPUのアクセスを、ここで受ける。CWT、DTTでも使う
	u16		mFrameControl;		// PE frame control register
	u32		mClearRemain;		// バッファクリアの残り時間（クロック）。0でない間、Buffer Clear Busy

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

