//--------------------------------------------------------------------------------------------------
// File		: bus_error.cpp
// Desc		: バスエラーの通知 
//--------------------------------------------------------------------------------------------------
#include "bus_error.h"
#include <stdio.h>

namespace c62emu {
namespace bus {

// エラーの種類の名前（BusErrorReason の並びと合わせる）
static const char *sReasonName[] = {
	"reserved memory",
	"reserved I/O",
	"device not attached",
	"ROM write"
};

//--------------------------------------------------------------------------------------------------
// BusErrorReasonName
// Desc		: エラーの種類の名前 
// Param	: 種類 
// Return	: 名前 
//--------------------------------------------------------------------------------------------------
const char *BusErrorReasonName(BusErrorReason reason)
{
	return (sReasonName[reason]);
}
//--------------------------------------------------------------------------------------------------
// onBusError
// Desc		: バスエラーを stderr へ表示する 
// Param	: バスエラー 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void BusErrorPrinter::onBusError(const BUSERROR *err)
{
	const char *kind = err->write ? "WRITE" : "READ";
	if (err->io) {
		kind = err->write ? "OUT" : "IN";
	}

	fprintf(stderr, "[bus] bus error: %s %s%d addr=%08X",
		BusErrorReasonName(err->reason), kind, err->width * 8, err->addr);
	if (err->write) {
		fprintf(stderr, " data=%0*X", err->width * 2, err->data);
	}
	fprintf(stderr, "\n");
}

}	// bus
}	// c62emu
