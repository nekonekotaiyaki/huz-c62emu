//--------------------------------------------------------------------------------------------------
// File		: iirqline.h
// Desc		: 割り込み要求線。デバイスが、要求を出す・下げるために使う
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IIRQLINE_H__
#define	__C62EMU_IIRQLINE_H__

namespace c62emu {

// デバイスの割り込み要求出力に当たる。つながっている先（割り込みコントローラ）はデバイスから見えない。
// 要求が変わったときだけ呼べばよい。asserted が true の間は、要求を出し続けているものとして扱う
class IIrqLine {
public:
	IIrqLine() { }
	virtual ~IIrqLine() { }
	virtual void setIrq(bool asserted) = 0;
};

}	// c62emu

#endif	// __C62EMU_IIRQLINE_H__
