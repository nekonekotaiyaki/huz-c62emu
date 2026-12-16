//--------------------------------------------------------------------------------------------------
// File		: ibus.h
// Desc		: CPUから見たバス
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IBUS_H__
#define	__C62EMU_IBUS_H__

#include "common/types.h"

namespace c62emu {

// CPUのアクセスを受ける側（メモリマップ）が実装する。
// アドレスのアラインメント補正（下位ビットのマスク）はCPU側で行ってから呼ぶ。
// メモリ空間とI/O空間を分けて持たないCPUは、in/outをメモリ空間へ流してよい。
class IBus {
public:
	IBus() { }
	virtual ~IBus() { }

	// メモリ空間（ロード／ストア、命令フェッチ）
	virtual u8 read8(u32 addr) = 0;
	virtual u16 read16(u32 addr) = 0;
	virtual u32 read32(u32 addr) = 0;
	virtual void write8(u32 addr, u8 data) = 0;
	virtual void write16(u32 addr, u16 data) = 0;
	virtual void write32(u32 addr, u32 data) = 0;

	// I/O空間（IN/OUT命令）
	virtual u8 in8(u32 addr) = 0;
	virtual u16 in16(u32 addr) = 0;
	virtual u32 in32(u32 addr) = 0;
	virtual void out8(u32 addr, u8 data) = 0;
	virtual void out16(u32 addr, u16 data) = 0;
	virtual void out32(u32 addr, u32 data) = 0;

	// 最後に呼んでからの、アクセスで増えた待ちサイクル（0ウェイトのメモリアクセスを基準にした余分）。
	// 呼ぶと0に戻る。CPUは命令を実行したあとに呼んで、その命令のサイクルに足す
	virtual u32 waitCycles() = 0;
};

}	// c62emu

#endif	//__C62EMU_IBUS_H__
