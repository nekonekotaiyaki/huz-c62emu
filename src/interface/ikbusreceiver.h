//--------------------------------------------------------------------------------------------------
// File		: ikbusreceiver.h
// Desc		: K-BUS レシーバー インターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IKBUS_RECEIVER_H__
#define	__C62EMU_IKBUS_RECEIVER_H__

#include "common/types.h"
#include "ikbus.h"

namespace c62emu {

class IKbusReceiver {
public:
	IKbusReceiver() { }
	virtual ~IKbusReceiver() { }

	// -HSYNC の立ち下がり。転送中かどうかに関係なく、ラスターごとに呼ばれる 
	virtual void onTick(IKbus *kbus) = 0;

	// K-BUS データサイクル。1ワード（16bit）受け取るごとに呼ばれる。
	// データは kbus->fetch() から取り出す。
	// KS は onTick で1サイクルを処理するので、デフォルトは何もしない 
	virtual void onTransfer(IKbus *kbus) { (void)kbus; }

	// -REQR ピン（HuC6271 → HuC6272）。true = アサート（データを受け取れる）
	// KR 以外は使わない 
	virtual bool reqr() { return (true); }

	// INVALID ピン（HuC6271 → HuC6272）。true = アサート
	// CAUTION: HuC6272 側でどう使われるかは資料に記述がない。KR は参照しない 
	virtual bool invalid() { return (false); }
};


}	// c62emu

#endif	// __C62EMU_IKBUS_RECEIVER_H__
		
