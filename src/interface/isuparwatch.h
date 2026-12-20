//--------------------------------------------------------------------------------------------------
// File		: isuparwatch.h
// Desc		: バスが、HuC6270（SUP）の AR への書き込みを見て知らせる先の口
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_ISUPARWATCH_H__
#define	__C62EMU_ISUPARWATCH_H__

#include "common/types.h"

namespace c62emu {

// HuC6270 の AR に書き込みがあったことを受ける口（ゲートアレイの、7up AR 保持レジスタ用）。
// バスが、書き込みを HuC6270 に渡す前に呼ぶ。HuC6270 は、この口を知らない
class ISupArWatch {
public:
	ISupArWatch() { }
	virtual ~ISupArWatch() { }
	// unit は HuC6270 の番号（0=#0（A）、1=#1（B））。data は書き込まれた16ビット
	virtual void onArWrite(u32 unit, u16 data) = 0;
};

}	// c62emu

#endif	// __C62EMU_ISUPARWATCH_H__
