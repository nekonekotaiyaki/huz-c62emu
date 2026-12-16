//--------------------------------------------------------------------------------------------------
// File		: iardrport.h
// Desc		: バスにつなぐ、AR（SR）とDRで受けるデバイスの口
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IARDRPORT_H__
#define	__C62EMU_IARDRPORT_H__

#include "common/types.h"

namespace c62emu {

// 外にAR（アドレスレジスタ、読むとSR=ステータス）とDR（データレジスタ）だけを出すデバイス
// （HuC6261、HuC6270、HuC6272）の口。ARで内部のレジスタ番号を選び、DRでその値を読み書きする。
// part は、16ビットを超えるレジスタの何番目の16ビットか（0=Low、1=High）。HuC6272 だけが1を使う。
// ビットストリングの窓も、この口のDRを読み書きする。
// 使わないレジスタは実装しなくてよい（読み出しは0、書き込みは無視）
class IArDrPort {
public:
	IArDrPort() { }
	virtual ~IArDrPort() { }
	virtual u16 readSR(u32 part) { (void)part; return (0); }
	virtual void writeAR(u32 part, u16 data) { (void)part; (void)data; }
	virtual u16 readDR(u32 part) { (void)part; return (0); }
	virtual void writeDR(u32 part, u16 data) { (void)part; (void)data; }
};

}	// c62emu

#endif	// __C62EMU_IARDRPORT_H__
