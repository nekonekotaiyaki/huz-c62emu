//--------------------------------------------------------------------------------------------------
// File		: c6271_core.h
// Desc		: RAINBOW コア 
//
// HuC6271 は画像伸長プロセッサ。HuC6272(KR) から渡された圧縮データを伸長し、HuC6261 に
// カラーデータとして返す。伸長は 16 ラスター単位で、外部の R-RAM を2面（書き込み中と表示中）
// のダブルバッファで使う。
//
// ここは基板の動作をできるだけそのままエミュレートする。基板にないフラグは作らず、
// 外とのやり取りはピンに相当するインターフェースだけで行う。
//   -HSYNC  : IKbusReceiver::onTick
//   KR データ: IKbusReceiver::onTransfer（IKbus::fetch）
//   -REQR   : IKbusReceiver::reqr
//   INVALID : IKbusReceiver::invalid
//   CPU バス : IRegPort::writeReg（レジスタ番号, D7-D0）
//   出力    : IRainRasterizer（HuC6261 へのデータ）
// VSYNC は入力されない。16 ラスターの周期は、ヘッダー検出からの -HSYNC の数で数える。
//
// 【資料にない、または推測で決めた点（CAUTION の一覧）】
// HuC6271 (emu/c6271)
//   - 16 個目の MCU のあとに残るデータ（QCx など）を 1 -HSYNC に解釈する数 
//     C6271_DECODE_MCU_PER_HSYNC（このファイル）
//   - ヘッダー(0xFFxx)の後ろのサイズワードは、値を使わない。伸長の終わりはデータそのもので判断する 
//   - ヘッダーの種類のバイト。F0-F3 は RLE、FF(QTあり)/F8(QTなし)は DCT とする。ほかの値は、ヘッダーとして扱わない 
//   - 検索中のヘッダー以外のワードは、全部読み捨てる 
//   - 初期化（ブロックの切り替え、リセット）で FIFO のビットは捨てるが、QCx は残す 
//   - ワード内のバイト順。DCT も RLE も、下位バイトが先。
//     根拠: CD から SCSI の DMA で KRAM に入れた .mix（huz-c62tool の movieconv）を、SDK のサンプル（mixplay）で再生できる。
//     DMA は、先に来たバイトを下位に置く（同じ .mix の ADPCM が、この順で正しく鳴る）。
//     ヘッダーは、DCT も RLE も「FF、種類」の順 
//   - RLE の形（ヘッダー、連続数 - 1 を書くこと）。根拠: PC-FXGA の実機で表示できたデータ。
//     1ブロックを展開すると、ちょうど 256x16 画素になる 
//   - K-BUS から受け取る幅（16ビット）。1バイトずつかもしれないが、バイトの順番は同じになる 
//   - ゼロラン15 のコードは zr=1, size=0 で来るものとする（huz-c62tool のテーブルに合わせた）
//   - ブロック間フィルタ(B)の条件。「分割」は HuC6271 から区別できないので考慮しない。
//     前のブロックが RLE のときのフィルタは、行わないものとした 
//   - R05 (HSR) は値を保持するだけで、ラスタライザは使わない 
// HuC6272 KR (emu/c6272/c6272_kr.h)
//   - 1 -HSYNC に送るワード数 C6272_KR_WORDS_PER_HSYNC（128）
//   - 転送開始ラスターの補正 C6272_KR_TSR_OFFSET（2。表示開始=22 ラスター目に合わせた値）
//   - プリフェッチのワード数 C6272_KR_PREFETCH_WORDS（3）
// ラスタライザ (devices/d3d12)
//   - フィルタ(A/B/C/D)の係数。境界の 2 画素を平均する暫定の 2 タップ 
//   - IDCT の精度と丸め。float で計算していて、HuC6271 の内部演算と一致するとは限らない 
//   - RLE のトークンの読み取りは、シェーダー内で 1 スレッドが順に行う（並列化は未対応）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6271_CORE_H__
#define	__C62EMU_C6271_CORE_H__

#include "common/types.h"
#include "interface/idevice.h"
#include "interface/iregport.h"
#include "interface/ikbusreceiver.h"
#include "interface/irainrasterizer.h"
#include "c6271_reg.h"
#include <vector>

// CAUTION: 資料に記述がなく、推測で決めた値 
// 16 個目の MCU のあとに残るデータ（QCx など）を、1 -HSYNC に解釈する数 
#define	C6271_DECODE_MCU_PER_HSYNC	(8)

// RLE トークンバッファの大きさ（バイト）。1ブロック=4096画素。最大トークン長3バイト 
#define	C6271_RLE_BUFFER_SIZE		(4096 * 3)

namespace c62emu {
namespace c6271 {

class Core : public IDevice, public IRegPort, public IKbusReceiver {
public:
	Core(IRainRasterizer *rasterizer);
	virtual ~Core();

	// IDevice
	virtual void reset() override;
	virtual void process() override	 { }	// 何もしない。HSYNC は K-BUS から来る 

	// IRegPort 
	virtual u16 readReg(u32 no) override { return (0); }
	virtual void writeReg(u32 no, u16 data) override;

	// IKbusReceiver
	virtual void onTick(IKbus *kbus) override;
	virtual void onTransfer(IKbus *kbus) override;
	virtual bool reqr() override;
	virtual bool invalid() override;

private:
	// R-RAM 1面ぶん。伸長結果を保持する 
	struct RRAM {
		s32	coef[C62EMU_RAIN_MCUS_PER_BLOCK * 6 * 64];
		u8	corr[C62EMU_RAIN_MCUS_PER_BLOCK * 3];
		u8	rle[C6271_RLE_BUFFER_SIZE];
		u32	rleSize;
		u32	rlePixels;		// トークンの連続数の合計 
		u32	kind;
		u32	pltBits;
		u8	fts;			// ヘッダー検出時の R01 FTS 
		u8	nr[3];			// ヘッダー検出時の NRY/NRU/NRV
		s32	numMcus;		// 書き込み済み MCU 
	};

	enum State {
		ST_RESET,	// リセット中。出力は透明 
		ST_SEARCH,	// ヘッダー検索 
		ST_SIZE,	// ヘッダーの次のワード 
		ST_QT,		// 逆量子化テーブル 
		ST_BODY,	// 圧縮データ 
		ST_FULL,	// 16ラスター分の伸長が済み、-REQR を落として待っている 
	};

	// 内部 
	void HardReset();
	void InitDecoders();
	void OnHeader(u16 word);
	void OnBodyWord(u16 word);
	void OnRleByte(u8 b);
	void PushStreamByte(u8 b);
	void Pump(s32 budget);
	bool DecodeOne();
	void WriteNrlMcus(s32 count);
	void EmitRaster();
	void Toggle();
	void LatchRegisters();

	// ビットリーダー（枯渇検出つき）
	u32 Peek(u32 bits);
	void Skip(u32 bits);
	s32 GetCoef(s32 bits);
	u8 GetHuffCode(s32 peekBits, const unsigned short (*tbl)[2]);
	bool DecodeBlock(s32 *out, s32 *dcPred, s32 dcBits, const unsigned short (*dcTbl)[2],
		const unsigned short (*acTbl)[2], bool chroma);

	Register		*mReg;
	IRainRasterizer	*mRasterizer;

	// CPU が書いたレジスタ（即時）と、-HSYNC でラッチした値 
	u16	mLatched[6];
	bool	mSrtLatched;
	bool	mSrtWritten;

	State	mState;
	bool	mInvalid;
	s32	mHsyncCount;	// ヘッダー検出からの -HSYNC 数 
	u32	mWordIndex;		// ST_QT 用 
	u16	mHeader;

	// R-RAM。mWrite が書き込み中、mDisp が表示中（なければ -1）
	RRAM	mRRam[2];
	s32	mWrite;
	s32	mDisp;
	s32	mDispSlot;		// ラスタライザのスロット番号。-1=透明 
	s32	mDispRow;
	u8	mDispFts;
	u32	mSlotSerial;
	bool	mDispFilterB;

	// DCT デコーダ。ビットストリームと状態（枯渇したら巻き戻す）
	std::vector<u8>	mStream;
	u32	mBitPos;
	bool	mOverrun;
	s32		mBlkPhase;		// 伸長中の 8x8。0=未着手、1=DC 待ち、2=AC の途中 
	s32		mBlkCount;		// 次に書く係数の位置（ジグザグの順）
	u8		mBlkInvQ[64];	// 伸長中の 8x8 の逆量子化テーブル 
	s32		mStage;			// 伸長中の MCU の進み具合。0=MCU の先頭、1-6=Y1..V のうち済んだ数 
	s32		mMcuCoef[6 * 64];	// 伸長中の MCU の係数 
	bool	mSkipStuff;		// 0xFF の次のバイトを捨てる 
	s32		mDcPred[3];

	// RLE デコーダ 
	s32	mRleState;
	u32	mRleCode;
	u32	mRleCount;
};


}	// c6271
}	// c62emu

#endif	// __C62EMU_C6271_CORE_H__

