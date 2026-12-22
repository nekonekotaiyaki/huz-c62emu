//--------------------------------------------------------------------------------------------------
// File		: ipio.h
// Desc		: PIO（デバッガ・パラレルポート）のホスト側の口
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IPIO_H__
#define	__C62EMU_IPIO_H__

#include "common/types.h"

namespace c62emu {

// ボード側の線が動いたことを、ホスト側で受け取る口。ボード上のプログラムがレジスタに書いた、その場で呼ばれる。
// 呼ばれている間に、IPioHost の線を動かしてよい
class IPioHostListener {
public:
	IPioHostListener() { }
	virtual ~IPioHostListener() { }

	virtual void onPioWrite() = 0;				// ボードが、データか制御を書いた
	virtual void onPioReset() = 0;				// ボードがリセットされた
};

// PIO の線を、ホスト（PC-98 側のつもりのアプリ）から見た口。ハードウェアは線があるだけで、
// その上のやり取り（手順、コマンド）は、ホストとボード上のプログラムの取り決め。ここは、それを知らない。
// 線の値は、レベルで渡す。ストローブ、応答は、0 が有効（アクティブ・ロー）。
// CAUTION: 線の名前と、どのビットに見えるかは、資料にない。ROM とドライバの動きからの推測（pio_core.h 参照）
class IPioHost {
public:
	IPioHost() { }
	virtual ~IPioHost() { }

	// ホストからボードへ 
	virtual void setData(u8 data) = 0;			// データ線（ボードの PIO_REG_DATA_IN に見える）
	virtual void setStrobe(bool level) = 0;		// ストローブ線（ボードの PIO_CTRL_STB に見える。0 で有効）
	virtual void setAck(bool level) = 0;		// 応答線（1→0 で、ボードの出力バッファが空になる）
	virtual void setBreak(bool level) = 0;		// ブレーク線（0 の間、ボードは CPU に NMI を出す）

	// ボードからホストへ 
	virtual u8 getData() const = 0;				// データ線（ボードが PIO_REG_DATA_OUT に書いた値）
	virtual bool isOutputFull() const = 0;		// ボードの出力バッファが埋まっている（ホストが取るまで真）
	virtual bool getBoardAck() const = 0;		// ボードの応答線（ボードの PIO_CTRL_ACK。0 で有効）

	// 線が動いたときの知らせ先（破棄しない）。nullptr なら知らせない
	virtual void setListener(IPioHostListener *listener) = 0;
};

}	// c62emu

#endif	// __C62EMU_IPIO_H__
