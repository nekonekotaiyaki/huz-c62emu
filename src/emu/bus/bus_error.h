//--------------------------------------------------------------------------------------------------
// File		: bus_error.h
// Desc		: バスエラー（範囲外アクセスなど）の通知
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_BUS_ERROR_H__
#define	__C62EMU_BUS_ERROR_H__

#include "common/types.h"

namespace c62emu {
namespace bus {

enum BusErrorReason {
	BUSERR_RESERVED_MEM = 0,	// メモリ空間の Reserved、または主メモリの末尾をまたぐアクセス
	BUSERR_RESERVED_IO,			// I/O空間の Reserved
	BUSERR_NOT_ATTACHED,		// 区画は存在するが、デバイスが取り付けられていない（ROM未設定を含む）
	BUSERR_ROM_WRITE			// ROMへの書き込み
};

struct BUSERROR {
	BusErrorReason	reason;
	bool			write;		// 書き込みなら true
	bool			io;			// IN/OUT命令なら true（メモリ空間のI/Oイメージは false）
	u32				addr;		// CPUが出したアドレス
	u32				width;		// アクセス幅（バイト数）
	u32				data;		// 書き込みデータ（読み出しは0）
};

// バスがエラーを検出したときに呼ばれる。CPUを止める（ハルトさせる）のは、受け取った側の仕事。
// 呼ばれたあとバスは、読み出しなら0を返し、書き込みなら捨てて、処理を続ける
class IBusErrorHandler {
public:
	IBusErrorHandler() { }
	virtual ~IBusErrorHandler() { }
	virtual void onBusError(const BUSERROR *err) = 0;
};

// デバッグ用。内容を stderr へ fprintf する。止める処理は持たない
class BusErrorPrinter : public IBusErrorHandler {
public:
	virtual void onBusError(const BUSERROR *err) override;
};

// エラーの種類の名前
const char *BusErrorReasonName(BusErrorReason reason);

}	// bus
}	// c62emu

#endif	// __C62EMU_BUS_ERROR_H__
