//--------------------------------------------------------------------------------------------------
// File		: c6271_core.cpp
// Desc		: RAINBOW コア 
//--------------------------------------------------------------------------------------------------
#include "c6271_core.h"
#include <string.h>
#include <stdio.h>

// ハフマンデコードテーブル（huffman/huffdec_tbl.cpp）。{コード, 長さ}
extern unsigned short huffdec_dcy[512][2];
extern unsigned short huffdec_dcc[256][2];
extern unsigned short huffdec_acy[4096][2];
extern unsigned short huffdec_acc[4096][2];

namespace c62emu {
namespace c6271 {

// 圧縮データの1ブロックあたりの画素数 
#define	BLOCK_PIXELS		(256 * 16)

// 8x8 ジグザグスキャン 
static const u8 sZigzag[64] = {
	0x00, 0x01, 0x08, 0x10, 0x09, 0x02, 0x03, 0x0A,
	0x11, 0x18, 0x20, 0x19, 0x12, 0x0B, 0x04, 0x05,
	0x0C, 0x13, 0x1A, 0x21, 0x28, 0x30, 0x29, 0x22,
	0x1B, 0x14, 0x0D, 0x06, 0x07, 0x0E, 0x15, 0x1C,
	0x23, 0x2A, 0x31, 0x38, 0x39, 0x32, 0x2B, 0x24,
	0x1D, 0x16, 0x0F, 0x17, 0x1E, 0x25, 0x2C, 0x33,
	0x3A, 0x3B, 0x34, 0x2D, 0x26, 0x1F, 0x27, 0x2E,
	0x35, 0x3C, 0x3D, 0x36, 0x2F, 0x37, 0x3E, 0x3F
};
//--------------------------------------------------------------------------------------------------
// Core
// Desc		: コンストラクタ 
// Param	: ラスタライザ（HuC6261 へ渡すデータの出力先）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Core::Core(IRainRasterizer *rasterizer)
{
	// 破棄しちゃダメ 
	mRasterizer = rasterizer;
	
	mReg = new Register();
	memset(mRRam, 0, sizeof(mRRam));
	mStage = 0;
	mBlkPhase = 0;
}
//--------------------------------------------------------------------------------------------------
// ~Core
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Core::~Core()
{
	delete mReg;
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット（RESET ピン）
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::reset()
{
	// レジスタは全部クリアされる。SRT=0 なので、SRT=1 を書いて解除されるまでリセット状態 
	HardReset();
	mSlotSerial = 0;
}
//--------------------------------------------------------------------------------------------------
// write
// Desc		: CPU バスからのレジスタ書き込み 
// Param	: A3-A0 
//			: D7-D0 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::write(u8 a, u8 d)
{
	u8 no = (a >> 1) & 0x7;
	if (no > C6271_REG_HSYNC) {
		return;
	}

	// リセット中に書けるのは SRT だけ 
	if (!mSrtLatched && (no != C6271_REG_CR)) {
		return;
	}

	u16 v = mReg->getReg(no);
	if (a & 1) {
		v = (v & 0x00ff) | ((u16)d << 8);
	}
	else {
		v = (v & 0xff00) | d;
	}
	mReg->setReg(no, v);
}
//--------------------------------------------------------------------------------------------------
// onTick
// Desc		: -HSYNC の立ち下がり 
// Param	: K-BUS
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::onTick(IKbus *kbus)
{
	(void)kbus;

	// 終わったラスターの出力。このラスターの間に有効だった（前の -HSYNC でラッチした）値で出す 
	EmitRaster();

	// リセット中は、SRT のラッチだけ。解除されたら次のラスターからヘッダー検索 
	if (mState == ST_RESET) {
		LatchRegisters();
		return;
	}

	// 余ったデータの前段（QCx）の解釈は、-REQR が落ちたあとも続く 
	if (mState == ST_FULL) {
		Pump(C6271_DECODE_MCU_PER_HSYNC);
	}

	// -HSYNC のタイミングで、スクロールなどをラッチする。ソフトリセットもここで入る 
	LatchRegisters();
	if (mState == ST_RESET) {
		return;
	}

	// 表示ブロックの次のラスターへ 
	if (mDispSlot >= 0) {
		mDispRow++;
		if (mDispRow >= 16) {
			// 次のブロックが来なければ透明 
			mDispSlot = -1;
			mDispRow = 0;
		}
	}

	// ヘッダー検出からの -HSYNC を数える 
	mDispFilterB = false;
	if (mState != ST_SEARCH) {
		mHsyncCount++;

		// ブロック間のフィルタは、ヘッダー検出から15ラスター目に決める。
		// 次の16ラスターのデータが R-RAM にあり、次がRLEでも、分割でもないとき。
		// CAUTION: 「分割」は HuC6271 からは区別できないので考慮しない。
		//			前のブロックがRLEのときのフィルタは、行わないものとした 
		RRAM *wr = &mRRam[mWrite];
		if ((mDispSlot >= 0) && (mDispRow == 15) && mDispFts && (mState == ST_FULL) &&
			(wr->kind == IRainRasterizer::KIND_DCT) && wr->fts &&
			(mRRam[mDisp].kind == IRainRasterizer::KIND_DCT)) {
			mDispFilterB = true;
		}

		// 16 ラスター目。R-RAM の書き込み面を判定する 
		if (mHsyncCount >= 16) {
#ifdef C6271_TRACE
			fprintf(stderr, "judge: state=%d mcus=%d stream=%zu bitpos=%u kind=%u\n", (int)mState,
				mRRam[mWrite].numMcus, mStream.size(), mBitPos, mRRam[mWrite].kind);
#endif
			if (mState == ST_FULL) {
				Toggle();
			}
			else {
				// 伸長が間に合わなかった。INVALID を出して、次の16ラスターは透明 
				mInvalid = true;
				mDispSlot = -1;
				mDispRow = 0;
			}
			InitDecoders();
		}
	}
}
//--------------------------------------------------------------------------------------------------
// onTransfer
// Desc		: K-BUS データサイクル 
// Param	: K-BUS 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::onTransfer(IKbus *kbus)
{
	u16 word = (u16)(kbus->fetch() & 0xffff);

	switch (mState) {
	case ST_SEARCH:
		OnHeader(word);
		break;
	case ST_SIZE:
		// ヘッダーの次のワード（ブロックサイズ）。
		// CAUTION: 資料に記述がない。値は使わず、伸長の終わりはデータそのもので判断する 
		mStream.clear();
		mBitPos = 0;
		mStage = 0;
		mBlkPhase = 0;
		if ((mRRam[mWrite].kind == IRainRasterizer::KIND_DCT) && ((mHeader & 0xff) == 0xff)) {
			mState = ST_QT;
			mWordIndex = 0;
		}
		else {
			mState = ST_BODY;
		}
		break;
	case ST_QT: {
		// 先頭ブロックだけ、逆量子化テーブル 128 バイト 
		u8 b[2] = {(u8)(word >> 8), (u8)(word & 0xff)};
		mReg->setInvQt(b, mWordIndex * 2, 2);
		if (++mWordIndex >= 64) {
			mState = ST_BODY;
		}
		break;
	}
	case ST_BODY:
		OnBodyWord(word);

		// 伸長はデータが届くのと並行して進む。16 個目の MCU が揃った時点で -REQR が落ちる。
		// 伸長が遅れてデータが先に溜まると、次のブロックのヘッダーまで取り込んで、
		// 初期化で捨ててしまう
		if (mRRam[mWrite].kind == IRainRasterizer::KIND_DCT) {
			Pump(C62EMU_RAIN_MCUS_PER_BLOCK);
		}
		break;
	default:
		// ST_FULL では -REQR が落ちているので受け取らない。ST_RESET は捨てる 
		break;
	}
}
//--------------------------------------------------------------------------------------------------
// reqr
// Desc		: -REQR 
// Param	: なし 
// Return	: true=アサート（データを受け取れる）
//--------------------------------------------------------------------------------------------------
bool Core::reqr()
{
	return (mState != ST_FULL);
}
//--------------------------------------------------------------------------------------------------
// invalid
// Desc		: INVALID 
// Param	: なし 
// Return	: true=アサート 
//--------------------------------------------------------------------------------------------------
bool Core::invalid()
{
	return (mInvalid);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// HardReset
// Desc		: レジスタクリアとリセット状態への移行 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::HardReset()
{
	mReg->clear();
	memset(mLatched, 0, sizeof(mLatched));
	mSrtLatched = false;
	mState = ST_RESET;
	mInvalid = false;
	mHsyncCount = 0;
	mWrite = 0;
	mDisp = 0;
	mDispSlot = -1;
	mDispRow = 0;
	mDispFts = 0;
	mDispFilterB = false;
	mRRam[0].kind = mRRam[1].kind = IRainRasterizer::KIND_DCT;
	InitDecoders();
}
//--------------------------------------------------------------------------------------------------
// InitDecoders
// Desc		: IDCT/RLE デコーダの初期化。書き込み面は空にする 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::InitDecoders()
{
	// CAUTION: FIFO のビットは初期化で捨てる。QCx は残す（初期化されるという記述がない）
	mStream.clear();
	mBitPos = 0;
	mOverrun = false;
	mStage = 0;
	mBlkPhase = 0;
	mSkipStuff = false;
	mDcPred[0] = mDcPred[1] = mDcPred[2] = 0;
	mRleState = 0;
	mHsyncCount = 0;
	mWordIndex = 0;

	RRAM *wr = &mRRam[mWrite];
	wr->numMcus = 0;
	wr->rleSize = 0;
	wr->rlePixels = 0;

	if (mState != ST_RESET) {
		mState = ST_SEARCH;
	}
}
//--------------------------------------------------------------------------------------------------
// LatchRegisters
// Desc		: -HSYNC でラッチするレジスタを取り込む。SRT による リセット/解除もここ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::LatchRegisters()
{
	u16 cr = mReg->getReg(C6271_REG_CR);
	bool srt = ((cr & C6271_CR_SRT) != 0);

	if (!srt && mSrtLatched) {
		// ソフトリセット。レジスタは全部クリア 
		HardReset();
		return;
	}
	if (srt && !mSrtLatched) {
		// 解除。次のラスターからヘッダー検索 
		mSrtLatched = true;
		mState = ST_SEARCH;
		InitDecoders();
	}

	// スクロール、CHR、HSR、SRT は次のラスターから有効 
	mLatched[C6271_REG_SCROLL] = mReg->getReg(C6271_REG_SCROLL);
	mLatched[C6271_REG_CR] = cr;
	mLatched[C6271_REG_HSYNC] = mReg->getReg(C6271_REG_HSYNC);
}
//--------------------------------------------------------------------------------------------------
// OnHeader
// Desc		: ヘッダー検索。0xFFxx を見つけたら 16 ラスターのカウントを始める 
// Param	: ワード 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::OnHeader(u16 word)
{
	// CAUTION: ヘッダー以外のワードは全部読み捨てる（検索中はデータとして扱わない）
	if ((word >> 8) != 0xff) {
		return;
	}

	RRAM *wr = &mRRam[mWrite];
	u8 type = word & 0xff;
	mHeader = word;

	// CAUTION: F0-F3 は RLE、それ以外（FF=QTあり、F8=QTなし）は DCT とする 
	if ((type >= 0xf0) && (type <= 0xf3)) {
		wr->kind = IRainRasterizer::KIND_RLE;
		wr->pltBits = 4 + (type & 0x3);
	}
	else {
		wr->kind = IRainRasterizer::KIND_DCT;
		wr->pltBits = 0;
	}

	// FTS と NRL は、ヘッダー以降に送られるデータに適用される 
	u16 cr = mReg->getReg(C6271_REG_CR);
	wr->fts = (cr & C6271_CR_FTS) ? 1 : 0;
	wr->nr[0] = (u8)mReg->getReg(C6271_REG_NRLY);
	wr->nr[1] = (u8)mReg->getReg(C6271_REG_NRLU);
	wr->nr[2] = (u8)mReg->getReg(C6271_REG_NRLV);
	wr->numMcus = 0;
	wr->rleSize = 0;
	wr->rlePixels = 0;
	mRleState = 0;
	mSkipStuff = false;
	mInvalid = false;
	mHsyncCount = 0;
	mState = ST_SIZE;
}
//--------------------------------------------------------------------------------------------------
// OnBodyWord
// Desc		: 圧縮データ 1 ワード 
// Param	: ワード 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::OnBodyWord(u16 word)
{
	if (mRRam[mWrite].kind == IRainRasterizer::KIND_DCT) {
		// CAUTION: DCT は上位バイトから。RLE は下位バイトから（huz-c62tool のデータに合わせた）
		PushStreamByte(word >> 8);
		PushStreamByte(word & 0xff);
	}
	else {
		OnRleByte(word & 0xff);
		OnRleByte(word >> 8);
	}
}
//--------------------------------------------------------------------------------------------------
// OnRleByte
// Desc		: RLE のバイト。トークンを数えて、4096 画素になったら R-RAM 面が埋まる 
// Param	: バイト 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::OnRleByte(u8 b)
{
	RRAM *wr = &mRRam[mWrite];
	if (mState != ST_BODY) {
		return;
	}

	// 展開は GPU で行う。ここはトークンを保存して、画素数を数えるだけ 
	if (wr->rleSize < C6271_RLE_BUFFER_SIZE) {
		wr->rle[wr->rleSize++] = b;
	}

	switch (mRleState) {
	case 0: {
		u32 shift = 4 - (wr->pltBits - 4);
		u32 count = b & ((1u << shift) - 1);
		if (count == 0) {
			mRleState = 1;		// 連続数が次のバイト（アンパックモード）
		}
		else {
			wr->rlePixels += count;
		}
		break;
	}
	case 1:
		if (b == 0xff) {
			mRleState = 2;		// 256 画素。後ろに 00 がある 
		}
		else {
			wr->rlePixels += b;
			mRleState = 0;
		}
		break;
	default:
		wr->rlePixels += 256;
		mRleState = 0;
		break;
	}

	if (wr->rlePixels >= BLOCK_PIXELS) {
		mState = ST_FULL;
	}
}
//--------------------------------------------------------------------------------------------------
// PushStreamByte
// Desc		: DCT のビットストリームにバイトを追加する。0xFF の次のバイト（スタッフィング）は捨てる 
// Param	: バイト 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::PushStreamByte(u8 b)
{
	if (mSkipStuff) {
		mSkipStuff = false;
		return;
	}
	mStream.push_back(b);
	if (b == 0xff) {
		mSkipStuff = true;
	}
}
//--------------------------------------------------------------------------------------------------
// Pump
// Desc		: 受け取っているビットから MCU を伸長する。ビットが足りなければそこで止まる 
// Param	: 伸長する MCU の最大数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::Pump(s32 budget)
{
	RRAM *wr = &mRRam[mWrite];
	if (wr->kind != IRainRasterizer::KIND_DCT) {
		return;
	}

	// 16 MCU を書いたあとも、前段（QCx、NRL）の解釈は続く。次のMCUを書く段階で止まる。
	// データが余っていると QCx が上書きされるのはこのため 
	while (budget-- > 0) {
		if (!DecodeOne()) {
			break;
		}
		if ((wr->numMcus >= C62EMU_RAIN_MCUS_PER_BLOCK) && (mState == ST_BODY)) {
			mState = ST_FULL;
		}
	}

	// 読み終えたバイトを捨てる 
	if (mBitPos >= 8 * 1024) {
		u32 bytes = mBitPos / 8;
		mStream.erase(mStream.begin(), mStream.begin() + bytes);
		mBitPos -= bytes * 8;
	}
}
//--------------------------------------------------------------------------------------------------
// WriteNrlMcus
// Desc		: NRL の MCU を書き込む（R-RAM 書き込み面が満杯なら残りは捨てる）
// Param	: MCU 数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::WriteNrlMcus(s32 count)
{
	RRAM *wr = &mRRam[mWrite];
	for (s32 i = 0; (i < count) && (wr->numMcus < C62EMU_RAIN_MCUS_PER_BLOCK); i++) {
		s32 n = wr->numMcus++;
		memset(&wr->coef[n * 6 * 64], 0, sizeof(s32) * 6 * 64);
		// NRL は レジスタ値の MSB を反転した色 
		wr->corr[n * 3 + 0] = wr->nr[0] ^ 0x80;
		wr->corr[n * 3 + 1] = wr->nr[1] ^ 0x80;
		wr->corr[n * 3 + 2] = wr->nr[2] ^ 0x80;
	}
}
//--------------------------------------------------------------------------------------------------
// Peek
// Desc		: ビットを覗く。足りなければ 0 で埋めて、枯渇を記録する 
// Param	: ビット数 
// Return	: 値 
//--------------------------------------------------------------------------------------------------
u32 Core::Peek(u32 bits)
{
	u32 size = (u32)mStream.size();
	if (mBitPos + bits > size * 8) {
		mOverrun = true;
	}

	// 3 バイト（24 ビット）の窓から取り出す。bits は 16 以下。ストリームの外は 0 
	u32 byte = mBitPos >> 3;
	u32 w = 0;
	for (u32 k = 0; k < 3; k++) {
		w = (w << 8) | (((byte + k) < size) ? mStream[byte + k] : 0);
	}
	u32 shift = 24 - (mBitPos & 7) - bits;
	return ((w >> shift) & ((1u << bits) - 1));
}
//--------------------------------------------------------------------------------------------------
// Skip
// Desc		: ビットを進める 
// Param	: ビット数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::Skip(u32 bits)
{
	mBitPos += bits;
	if (mBitPos > (u32)mStream.size() * 8) {
		mOverrun = true;
	}
}
//--------------------------------------------------------------------------------------------------
// GetHuffCode
// Desc		: ハフマンコードを取り出す 
// Param	: 覗くビット数 
//			: テーブル 
// Return	: コード 
//--------------------------------------------------------------------------------------------------
u8 Core::GetHuffCode(s32 peekBits, const unsigned short (*tbl)[2])
{
	u32 bits = Peek(peekBits);
	Skip(tbl[bits][1]);
	return ((u8)tbl[bits][0]);
}
//--------------------------------------------------------------------------------------------------
// GetCoef
// Desc		: 係数（符号つき可変長）
// Param	: ビット数 
// Return	: 係数 
//--------------------------------------------------------------------------------------------------
s32 Core::GetCoef(s32 bits)
{
	s32 coef = (s32)Peek(bits);
	if (bits) {
		if (coef < (1 << (bits - 1))) {
			coef += 1 - (1 << bits);
		}
	}
	Skip(bits);
	return (coef);
}
//--------------------------------------------------------------------------------------------------
// DecodeBlock
// Desc		: 8x8 を1面伸長する（逆量子化込み）。
//			: ビットが足りなければ、最後に確定したシンボルの終わりまで戻って false を返す。
//			: 次のワードが来たら、続きから伸長する（読み直さない）
// Param	: 出力（自然順）
//			: DC予測値 
//			: DCコードのビット数 
//			: DCテーブル 
//			: ACテーブル 
//			: 色差かどうか 
// Return	: true=伸長した
//			: false=ビット不足 
//--------------------------------------------------------------------------------------------------
bool Core::DecodeBlock(s32 *out, s32 *dcPred, s32 dcBits, const unsigned short (*dcTbl)[2],
	const unsigned short (*acTbl)[2], bool chroma)
{
	if (mBlkPhase == 0) {
		memset(out, 0, sizeof(s32) * 64);

		// 逆量子化テーブルは QCx との積。値が 0 なら強制的に 1。
		// 色差のDC（アドレス40H）は QCx によらず N=1 
		u8 *qt = mReg->getInvQt() + (chroma ? 0x40 : 0x00);
		s32 qc = mReg->qc();
		for (s32 i = 0; i < 64; i++) {
			s32 n = (chroma && (i == 0)) ? 1 : qc;
			s32 v = (qt[i] * n) >> 2;
			if (v < 1) v = 1;
			if (v > 0xfe) v = 0xfe;
			mBlkInvQ[i] = (u8)v;
		}
		mBlkPhase = 1;
	}

	// DC 
	if (mBlkPhase == 1) {
		u32 pos = mBitPos;
		mOverrun = false;
		u8 code = GetHuffCode(dcBits, dcTbl);
		s32 diff = (code < 0xf) ? GetCoef(code) : 0xff;
		if (mOverrun) {
			mBitPos = pos;
			return (false);
		}
		*dcPred += diff;
		out[0] = mBlkInvQ[0] * (*dcPred);
		mBlkCount = 1;
		mBlkPhase = 2;
	}

	// AC 
	while (mBlkCount < 64) {
		u32 pos = mBitPos;
		mOverrun = false;
		u8 ac = GetHuffCode(12, acTbl);
		s32 zr = (ac & 0xf0) >> 4;
		s32 size = ac & 0x0f;
		s32 coef = (ac == 0x00) ? 0 : GetCoef(size);
		if (mOverrun) {
			mBitPos = pos;
			return (false);
		}

		// EOB 
		if ((coef == 0) && (zr == 0)) {
			break;
		}
		// CAUTION: ゼロラン15 のコードは zr=1, size=0 で来る（huz-c62tool のテーブルに合わせた）
		if ((coef == 0) && (zr == 1)) {
			zr = 0xf;
		}
		mBlkCount += zr;
		if (mBlkCount < 64) {
			s32 idx = sZigzag[mBlkCount++];
			out[idx] = mBlkInvQ[idx] * coef;
		}
	}
	mBlkPhase = 0;
	return (true);
}
//--------------------------------------------------------------------------------------------------
// DecodeOne
// Desc		: 前段（QCx/NRL）と、ワンブロックセット（Y1-Y4,U,V）を 1 つ伸長する。
//			: ビットが足りなければ MCU の先頭まで戻って待つ 
// Param	: なし 
// Return	: true=進んだ 
//			: false=ビット不足、または R-RAM 書き込み面が満杯 
//--------------------------------------------------------------------------------------------------
bool Core::DecodeOne()
{
	RRAM *wr = &mRRam[mWrite];
	bool full = (wr->numMcus >= C62EMU_RAIN_MCUS_PER_BLOCK);
	mOverrun = false;

	// MCU の途中から再開するときは、前段は済んでいる 
	if ((mStage == 0) && (mBlkPhase == 0)) {
		u32 commitPos = mBitPos;

		// 前段 
		for (;;) {
			u32 bits = Peek(9);
			u16 code = huffdec_dcy[bits][0];
			if (mOverrun) {
				mBitPos = commitPos;
				return (false);
			}

			if (code == 0xf) {
				// ヌルラン。MCU を書く段階なので、満杯なら止まる 
				if (full) {
					mBitPos = commitPos;
					return (false);
				}
				GetHuffCode(9, huffdec_dcy);
				u8 ac = GetHuffCode(12, huffdec_acy);
				if ((ac & 0x0f) != 0) {
					GetCoef(ac & 0x0f);
				}
				if (mOverrun) {
					mBitPos = commitPos;
					return (false);
				}
				WriteNrlMcus(((ac & 0xf0) >> 4) + 1);
				mDcPred[0] = mDcPred[1] = mDcPred[2] = 0;
				return (true);
			}
			else if (code >= 0x10) {
				// QCx。ワンブロックセットの前に1つ置け、次のワンブロックセットから有効 
				GetHuffCode(9, huffdec_dcy);
				if (mOverrun) {
					mBitPos = commitPos;
					return (false);
				}
				mReg->setQc((u8)(code - 0x10));
				commitPos = mBitPos;
				continue;
			}
			break;
		}

		// 書き込み先が満杯。次の MCU が書けないので止まる 
		if (full) {
			mBitPos = commitPos;
			return (false);
		}
	}

	// ワンブロックセット（Y1-Y4,U,V）。ビット枯渇は、確定したシンボルの終わりから再開する 
	// （MCU の先頭からやり直した場合と結果は同じ。読み直しをしないだけ）
	for (; mStage < 6; mStage++) {
		s32 *out = &mMcuCoef[mStage * 64];
		s32 *pred = &mDcPred[(mStage < 4) ? 0 : (mStage - 3)];
		bool done;
		if (mStage < 4) {
			done = DecodeBlock(out, pred, 9, huffdec_dcy, huffdec_acy, false);
		}
		else {
			done = DecodeBlock(out, pred, 8, huffdec_dcc, huffdec_acc, true);
		}
		if (!done) {
			// ビット枯渇。次のワードを待つ（QCx は確定済み）
			return (false);
		}
	}
	mStage = 0;

	s32 n = wr->numMcus++;
#ifdef C6271_TRACE
	fprintf(stderr, "  mcu%d dc=%d,%d,%d,%d,%d,%d bitpos=%u qc=%d\n", n, mMcuCoef[0], mMcuCoef[64], mMcuCoef[128],
		mMcuCoef[192], mMcuCoef[256], mMcuCoef[320], mBitPos, mReg->qc());
#endif
	memcpy(&wr->coef[n * 6 * 64], mMcuCoef, sizeof(mMcuCoef));
	wr->corr[n * 3 + 0] = 0x80;
	wr->corr[n * 3 + 1] = 0x80;
	wr->corr[n * 3 + 2] = 0x80;
	return (true);
}
//--------------------------------------------------------------------------------------------------
// Toggle
// Desc		: R-RAM の面を切り替える。書き込み済みの面が次の 16 ラスターの表示になる 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::Toggle()
{
	RRAM *wr = &mRRam[mWrite];
	s32 slot = (s32)(mSlotSerial % C62EMU_RAIN_SLOTS);
	mSlotSerial++;

	if (mRasterizer) {
		IRainRasterizer::BLOCK block;
		block.kind = wr->kind;
		block.coef = wr->coef;
		block.corr = wr->corr;
		block.pltBits = wr->pltBits;
		block.rle = wr->rle;
		block.rleSize = wr->rleSize;
		block.fts = wr->fts;
		mRasterizer->latchBlock(slot, &block);
	}

	mDisp = mWrite;
	mDispSlot = slot;
	mDispRow = 0;
	mDispFts = wr->fts;
	mDispFilterB = false;
	mWrite ^= 1;
	mInvalid = false;
}
//--------------------------------------------------------------------------------------------------
// EmitRaster
// Desc		: 1 ラスター分の出力情報をラスタライザへ渡す 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::EmitRaster()
{
	if (!mRasterizer) {
		return;
	}

	IRainRasterizer::RASTER r;
	bool reset = (mState == ST_RESET);
	r.slot = reset ? -1 : mDispSlot;
	r.row = mDispRow;

	// R00 は 9bit の2の補数、R05 は 8bit の2の補数 
	s32 scx = mLatched[C6271_REG_SCROLL] & 0x1ff;
	r.scx = (scx & 0x100) ? (scx - 0x200) : scx;
	r.hsr = (s8)(mLatched[C6271_REG_HSYNC] & 0xff);
	r.cylinder = (mLatched[C6271_REG_CR] & C6271_CR_CHR) ? 1 : 0;
	r.filterB = mDispFilterB ? 1 : 0;
	r.nextSlot = (s32)(mSlotSerial % C62EMU_RAIN_SLOTS);
	mRasterizer->latchRaster(&r);
}

}	// c6271
}	// c62emu
	
