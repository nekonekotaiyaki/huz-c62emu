//--------------------------------------------------------------------------------------------------
// File		: pio_core.h
// Desc		: PIO（デバッガ・パラレルポート）のボード側
//			: ホストとの間の線を持つだけ。その上の手順（コマンド、ハンドシェイク）は、ボード上のプログラムと
//			: ホストの取り決めで、ここは知らない。ホスト側の口は IPioHost
//
// 【資料にない、または推測で決めた点（CAUTION の一覧）】
//   資料（FXGABOAD.WRI 2.3）にあるのは、3つのレジスタのアドレス、R/W、8ビット幅だけ。以下は、ボード上の
//   ROM と、PC-98 側ドライバの動きからの推測
//   - F800_0000 は、ホストのデータ線を読む。書いても何も起きない
//   - F800_0002 を書くと、出力バッファ（OBF）が埋まる。ホストの応答線（ACK）が 1→0 になると空になる。
//     ACK のレベルではなく、立ち下がりで空にする（空になってすぐ次を書いても、取りこぼさないため）
//   - F800_0004 は、ビット2（OBF）、ビット3（ホストのストローブ線）が読み出し専用。ビット4（ボードの応答線）、
//     ビット5（意味不明）は読み書きできる。使っていないビット（0、1、6、7）は、読むと1、書いても無視
//     （実機で、モニタの待機中に F800_0002、F800_0004 が FF だったことから。1回の観測）
//   - F800_0006 は、資料にない。実機で読むと 02 だった（1回の観測。意味は不明）ので、その値を返す。書いても無視
//   - リセットで、出力バッファは空、データは 0、ビット4、5 は 0。ホストが出している線（データ、ストローブ、
//     応答）は、ボードのリセットでは変わらない
//   - ホストの線の初期値は、ストローブ、応答が 1（無効）、データが 0
//   - ホストのブレーク線が 0 の間、CPU に NMI を出す（IIrqLine）。CPU は NMI を立ち上がりで1回受け付けるので、
//     ホストが線を 0 にして戻すと、1回の NMI になる。実機で CTRL+B のブレークのあと、ECR の FECC が FFD0（NMI）、
//     FEPC が止まった位置だったことから。線の向きは、ホスト側ドライバの動きからの推測。ITC は通らない
//     （基板上のつながりは資料にない）。F800_0004 のビット5 との関係は不明（NMI のマスクかもしれない）
//   - ブレーク線の初期値は 1（無効）。ボードのリセットでは変わらない
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_PIO_CORE_H__
#define	__C62EMU_PIO_CORE_H__

#include "common/types.h"
#include "interface/idevice.h"
#include "interface/iregport.h"
#include "interface/ipio.h"
#include "interface/iirqline.h"
#include "pio_reg.h"

namespace c62emu {
namespace pio {

class Core : public IDevice, public IRegPort, public IPioHost {
public:
	Core();
	virtual ~Core();

	// IDevice
	virtual void reset() override;
	virtual void process() override { }

	// IRegPort
	virtual u16 readReg(u32 no) override;
	virtual void writeReg(u32 no, u16 data) override;

	// IPioHost
	virtual void setData(u8 data) override;
	virtual void setStrobe(bool level) override;
	virtual void setAck(bool level) override;
	virtual void setBreak(bool level) override;
	virtual u8 getData() const override;
	virtual bool isOutputFull() const override;
	virtual bool getBoardAck() const override;
	virtual void setListener(IPioHostListener *listener) override;

	// NMI の出力先（破棄しない）。つながないと、NMI は出さない 
	void setNmiLine(IIrqLine *line);

private:
	// ボードが持つ状態（リセットで変わる） 
	u8		mDataOut;		// ボードが書いたデータ
	bool	mObf;			// 出力バッファが埋まっている
	u8		mCtrlOut;		// ボードが書いたビット（PIO_CTRL_OUT_MASK の分だけ）

	// ホストが出している線（ボードのリセットでは変わらない） 
	u8		mDataIn;
	bool	mStrobe;
	bool	mAck;
	bool	mBreak;

	// NMI 
	IIrqLine	*mNmiLine;

	// ホスト側の知らせ先（破棄しない） 
	IPioHostListener	*mListener;
};

}	// pio
}	// c62emu

#endif	// __C62EMU_PIO_CORE_H__
