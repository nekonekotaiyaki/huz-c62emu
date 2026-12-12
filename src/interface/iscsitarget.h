//--------------------------------------------------------------------------------------------------
// File		: iscsitarget.h
// Desc		: SCSI ターゲット インターフェース（KING のバスに挿すもの）
//			: バスは KING（Kbus）の中にある。外側の機器は、バスから見たこの口だけを持つ。
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_ISCSITARGET_H__
#define	__C62EMU_ISCSITARGET_H__

#include "common/types.h"
#include "interface/idevice.h"

// SCSI 制御線。ビットが立っているとき、その信号はアサート（バス上で Low）されている。
// 実機のオープンドレイン（ワイヤードOR）は「誰か1人でもアサートしていればアサート」なので、
// 論理値の OR で表現できる
#define	C62EMU_SCSI_SIG_IO		(1 << 0)	// I/O  (1=ターゲット→イニシエータ)
#define	C62EMU_SCSI_SIG_CD		(1 << 1)	// C/D  (1=コマンド/ステータス/メッセージ)
#define	C62EMU_SCSI_SIG_MSG		(1 << 2)	// MSG
#define	C62EMU_SCSI_SIG_REQ		(1 << 3)	// REQ  (ターゲットが出す)
#define	C62EMU_SCSI_SIG_SEL		(1 << 4)	// SEL
#define	C62EMU_SCSI_SIG_BSY		(1 << 5)	// BSY
#define	C62EMU_SCSI_SIG_RST		(1 << 6)	// RST
#define	C62EMU_SCSI_SIG_ACK		(1 << 7)	// ACK  (イニシエータが出す)
#define	C62EMU_SCSI_SIG_ATN		(1 << 8)	// ATN  (イニシエータが出す)

namespace c62emu {

// IDevice::process は 1 ラスター(1H)分の時間を進める（シークなど、ターゲット側の時間経過用）
class IScsiTarget : public IDevice {
public:
	IScsiTarget() { }
	virtual ~IScsiTarget() { }

	// SCSI ID（0-7）
	virtual u8 scsiId() const = 0;

	// バスへの出力（バスがワイヤードOR に使う）
	virtual u32 driveSignals() const = 0;
	virtual u8 driveData() const = 0;

	// バスの状態が変わった 
	virtual void onBusChanged(u32 sig, u8 data) = 0;
};

}	// c62emu

#endif	// __C62EMU_ISCSITARGET_H__
