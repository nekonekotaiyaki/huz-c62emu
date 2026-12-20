//--------------------------------------------------------------------------------------------------
// File		: nmi_or.h
// Desc		: NMI の合流。CPU の NMI ピンは1本なので、ITC（アドレスエラー）と PIO（ホストのブレーク）の
//			: NMI を OR して、変わったときだけ CPU に伝える。基板上の配線に当たる（資料にない）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_NMI_OR_H__
#define	__C62EMU_NMI_OR_H__

#include "common/types.h"
#include "interface/icpu.h"
#include "interface/iirqline.h"

namespace c62emu {

#define	NMIOR_INPUT_ITC		(0)
#define	NMIOR_INPUT_PIO		(1)
#define	NMIOR_INPUT_COUNT	(2)

class NmiOr {
public:
	NmiOr(ICpu *cpu);
	~NmiOr();

	// 入力線。つなぎ先のデバイスは、これに setIrq() するだけ 
	IIrqLine *input(u32 no);

	// 今 CPU に出している状態（確認用） 
	inline bool isAsserted() {
		return (mOut);
	}

private:
	class Input : public IIrqLine {
	public:
		Input(NmiOr *owner, u32 no) : mOwner(owner), mNo(no) { }
		virtual void setIrq(bool asserted) override {
			mOwner->SetInput(mNo, asserted);
		}
	private:
		NmiOr	*mOwner;
		u32		mNo;
	};

	void SetInput(u32 no, bool asserted);

	ICpu	*mCpu;
	Input	*mInput[NMIOR_INPUT_COUNT];
	bool	mAsserted[NMIOR_INPUT_COUNT];
	bool	mOut;
};


}	// c62emu

#endif	// __C62EMU_NMI_OR_H__
