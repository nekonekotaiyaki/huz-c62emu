//--------------------------------------------------------------------------------------------------
// File		: c6273_pixelfifo.h
// Desc		: AURORA ピクセルFIFO 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_PIXEL_FIFO_H__
#define	__C62EMU_C6273_PIXEL_FIFO_H__

#include "common/types.h"
#include "interface/idevice.h"
#include "interface/ipebus.h"
#include "c6273_reg.h"
#include <deque>

// フラグメントFIFOの深さ（画素数）。
// CAUTION: マニュアルに記述がない。10万トライアングル/秒の見積もりのために64とした推定値 
#define	C6273_PIXELFIFO_DEPTH	(64)

namespace c62emu {
namespace c6273 {

// PEは、積まれた順に、1つずつ仕事を処理する。
//   Pixels : 3D描画の画素。1画素のクロック数は、処理する時点のPEの設定で決まる
//   Clocks : 決まった時間のかかる仕事（Fill buffer、Put image、Read pixel、バッファクリア）。
//            種類（PEClockKind）で、バッファクリアかどうかを区別する 
//   Sync   : PE control registerのPES。ここまでの仕事が終わった時点でPESYNCを立てる
class PixelFifo : public IDevice {
public:
	enum class Kind : u8 {
		Pixels,
		Clocks,
		Sync,
	};
	struct ITEM {
		Kind	kind;
		u32		value;				// Pixels=残りの画素数、Clocks=残りのクロック数、Sync=0
		PEClockKind	clockKind;		// Clocksのときの種類 
		bool	textured = false;	// Pixelsのとき、画素がテクスチャを使う（ラスタライザからの画素に付く）
	};

	PixelFifo();
	virtual ~PixelFifo();

	// IDevice
	virtual void reset() override;
	virtual void process() override { }

	// 積む
	void push(u32 pixels, bool textured);
	void pushClocks(PEClockKind kind, u32 clocks);
	void pushSync();

	// 先頭の仕事。なければnullptr
	ITEM *front();

	// 先頭の仕事のうち、value分（画素数またはクロック数）を処理した。0になったら列から外す。
	// Syncは、valueにかかわらず外す
	void consume(u32 value);

	// 列にある画素数
	inline u32 count() {
		return (mPixels);
	}
	inline bool isEmpty() {
		return (mQueue.empty());
	}

	// 次のコマンドを取ってよいか。画素数だけで決める。Clocksは、画素の列と同じく、
	// 後ろに溜まる画素がFIFOを埋めることで、コマンドバスを止める
	inline bool hasSpace() {
		return (mPixels < C6273_PIXELFIFO_DEPTH);
	}

private:
	std::deque<ITEM>	mQueue;
	u32	mPixels;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_PIXEL_FIFO_H__

