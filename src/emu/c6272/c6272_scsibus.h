//--------------------------------------------------------------------------------------------------
// File		: c6272_scsibus.h
// Desc		: KING の SCSI バス（イニシエータ(KING)とターゲットのワイヤードOR）
//			: バスは Kbus の一部で、ターゲットは外側から挿す 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6272_SCSIBUS_H__
#define	__C62EMU_C6272_SCSIBUS_H__

#include "common/types.h"
#include "interface/iscsitarget.h"

#define	C6272_SCSIBUS_MAX_ID	(8)

namespace c62emu {
namespace c6272 {

class ScsiBus {
public:
	ScsiBus();
	virtual ~ScsiBus();

	// ターゲットを挿す（破棄しない）。ID はターゲット自身が持つ。ID が使用済みなら false 
	bool attach(IScsiTarget *t);

	// イニシエータが出力する信号を更新する。
	//   sig      : イニシエータがアサートする制御線（RST/ACK/SEL/ATN。ほかは無視）
	//   data     : データバスに出す値
	//   dataOut  : true のときだけデータバスを駆動する（ASSERT DATA BUS）
	// バスの状態は呼び出しの中で確定する（ターゲットの応答は戻る前に反映される）
	void drive(u32 sig, u8 data, bool dataOut);

	// バスの現在の状態（イニシエータとターゲット全員の OR）
	u32 signals();
	u8 data();

	// 1H 進める（ターゲットの時間経過）
	void tick();

private:
	void Resolve();

	IScsiTarget	*mTarget[C6272_SCSIBUS_MAX_ID];
	u32		mInitSig;
	u8		mInitData;
	bool	mInitDataOut;
	u32		mSig;		// 確定したバスの状態 
	u8		mData;
};

}	// c6272
}	// c62emu

#endif	// __C62EMU_C6272_SCSIBUS_H__

