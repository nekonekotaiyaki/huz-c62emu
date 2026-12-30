//--------------------------------------------------------------------------------------------------
// File		: pio_stream.h
// Desc		: PIO のホスト側。線の上げ下げを受け持って、バイトの列として送受信できるようにする
//			: 上に載る手順（命令の並び）は知らない。通信（IPC）も知らない
//
// 線の手順は、PC-98 側ドライバの動きに合わせた
//   送る: ボードの応答が 1 のとき、データを置いてストローブを 0 → 応答が 0 になったらストローブを 1 → 応答が 1 に戻ったら次
//   受け取る: 出力バッファが埋まったら、データを読んで、応答を 0、1
// ボードがレジスタに書いた、その場で次に進める（IPioHostListener）ので、CPU の速さで転送できる
//
// 【CAUTION】
//   - ドライバは、線を動かした後に短い待ちを入れる。ここでは、待ちを入れない
//   - ボードのリセットで、送りかけと受け取ったデータは、すべて捨てる
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_PIO_STREAM_H__
#define	__C62EMU_PIO_STREAM_H__

#include "common/types.h"
#include "interface/ipio.h"
#include <deque>

// 受け取ったデータをためる上限。いっぱいの間は、ボードから取らない（ボードは待つ）
#define	PIO_STREAM_RECV_MAX	(65536)

namespace c62emu {

// 来たものを、その場で受け取る口。ボード上のプログラムがレジスタに書いた、その場で呼ばれる。
// 呼ばれている間に、Stream の recv() と send() を使ってよい
class IPioStreamListener {
public:
	IPioStreamListener() { }
	virtual ~IPioStreamListener() { }

	virtual void onStreamRecv() = 0;			// 受け取ったデータがある
	virtual void onStreamReset() = 0;			// ボードがリセットされて、途中のものを捨てた
};

namespace pio {

class Stream : public IPioHostListener {
public:
	Stream(IPioHost *host);
	virtual ~Stream();

	// 送る（ためるだけで、待たない）
	void send(const u8 *data, u32 size);

	// 受け取ったデータを取り出す。取り出したバイト数を返す（なければ 0）
	u32 recv(u8 *data, u32 size);

	// 来たものの知らせ先（破棄しない）。nullptr なら知らせない
	void setListener(IPioStreamListener *listener);

	// ボード上のプログラムを止める（ブレーク線を、1回だけ 0 にして戻す）
	void breakProgram();

	// まだボードに渡していないバイト数、受け取ってたまっているバイト数
	u32 sendCount() const;
	u32 recvCount() const;

	// IPioHostListener
	virtual void onPioWrite() override;
	virtual void onPioReset() override;

private:
	enum SendState {
		SENDSTATE_IDLE,			// 次を送れる（ボードの応答が 1 なら）
		SENDSTATE_STROBE,		// ストローブを 0 にした。応答が 0 になるのを待つ
		SENDSTATE_RELEASE		// ストローブを 1 に戻した。応答が 1 に戻るのを待つ
	};

	void Pump();
	void PumpSend();
	void PumpRecv();

	IPioHost		*mHost;		// 破棄しない
	SendState		mState;
	std::deque<u8>	mSend;
	std::deque<u8>	mRecv;
	IPioStreamListener	*mListener;	// 破棄しない
};

}	// pio
}	// c62emu

#endif	// __C62EMU_PIO_STREAM_H__
