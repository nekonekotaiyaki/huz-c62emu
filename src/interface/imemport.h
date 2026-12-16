//--------------------------------------------------------------------------------------------------
// File		: imemport.h
// Desc		: バスにつなぐ、メモリのように読み書きされるデバイス内部の領域の口
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IMEMPORT_H__
#define	__C62EMU_IMEMPORT_H__

#include "common/types.h"

namespace c62emu {

// デバイスの中にあって、CPUからメモリのように見える領域（HuC6273 のテクスチャバッファの直接アクセスなど）
// の口。offset は領域の先頭からのバイト数（偶数）で、16ビット単位で受け渡す。
// アドレスの割り当てはバスが決める。領域の大きさの中に収まるものだけが呼ばれる
class IMemPort {
public:
	IMemPort() { }
	virtual ~IMemPort() { }
	virtual u16 readMem(u32 offset) { (void)offset; return (0); }
	virtual void writeMem(u32 offset, u16 data) { (void)offset; (void)data; }
};

}	// c62emu

#endif	// __C62EMU_IMEMPORT_H__
