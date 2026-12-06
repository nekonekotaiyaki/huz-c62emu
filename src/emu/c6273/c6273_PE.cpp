//--------------------------------------------------------------------------------------------------
// File		: c6273_PE.cpp
// Desc		: AURORA コマンドバスデバイス（Pixel Engine） 
//--------------------------------------------------------------------------------------------------
#include "c6273_PE.h"
#include "c6273_reg.h"
#include "c6273_timing.h"


namespace c62emu {
namespace c6273 {

//--------------------------------------------------------------------------------------------------
// CMaskOf
// Desc		: PE I-C mask registerのCフィールドのマスク。IとCの境界は、0のビット（IとCの間の3bit）。
//			: 0のビットがなければ0 
// Param	: PE I-C mask register 
// Return	: Cフィールドのマスク 
//--------------------------------------------------------------------------------------------------
static u32 CMaskOf(u16 icMask)
{
	u32 hole = ~(u32)icMask & 0xfff;
	if (hole == 0) {
		return (0);
	}
	u32 shift = 0;
	while ((hole & (1u << shift)) == 0) {
		shift++;
	}
	return ((1u << shift) - 1);
}
//--------------------------------------------------------------------------------------------------
// packColor / unpackColor
// Desc		: Texture bufferへの書き込み時の、12bitから9bitへのパックと、
// 			: 読み出し時のアンパック（C12M=0）。
//			: パックは、Cのビットはそのまま、Iのビットを3bit下へ詰める。ビデオ出力のパックと同じ。
//			: Put image、DTT（メモリコントローラ）が使う 
// Param	: 色（パックは12bit、アンパックは9bit）
//			: PE I-C mask register 
// Return	: 変換した色 
//--------------------------------------------------------------------------------------------------
u16 PE::packColor(u16 c, u16 icMask)
{
	c &= 0xfff;
	if ((~(u32)icMask & 0xfff) == 0) {
		return (c & 0x1ff);
	}
	u32 low = CMaskOf(icMask);
	return ((u16)((c & low) | ((c >> 3) & ~low & 0x1ff)));
}
u16 PE::unpackColor(u16 v, u16 icMask)
{
	v &= 0x1ff;
	if ((~(u32)icMask & 0xfff) == 0) {
		return (v);
	}
	u32 low = CMaskOf(icMask);
	return ((u16)((v & low) | ((v & ~low & 0x1ff) << 3)));
}

//--------------------------------------------------------------------------------------------------
// RectPixels
// Desc		: 矩形の画素数。右が左より小さい、下が上より小さいときは0 
// Param	: left, top, right, bottom 
// Return	: 画素数 
//--------------------------------------------------------------------------------------------------
static u32 RectPixels(u32 l, u32 t, u32 r, u32 b)
{
	if ((r < l) || (b < t)) {
		return (0);
	}
	return ((r - l + 1) * (b - t + 1));
}

//--------------------------------------------------------------------------------------------------
// PE
// Desc		: コンストラクタ 
// Param	: コマンドバス 
//			: コマンドプロセッサ 
//			: ラスタライザー 
//			: ピクセルFIFO 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
PE::PE(ICmdBus *bus, CmdProcessor *cmdProcessor, IAurRasterizer *r, PixelFifo *pixelFifo)
{
	// 破棄しちゃダメ 
	mBus = bus;
	mCmdProcessor = cmdProcessor;
	mRasterizer = r;
	mPixelFifo = pixelFifo;
	mReceiver = nullptr;

	// その他 
	mReg = new PERegister();
	mCycles = 0;
}
//--------------------------------------------------------------------------------------------------
// ~PE
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
PE::~PE()
{
	delete mReg;
}
//--------------------------------------------------------------------------------------------------
// restart
// Desc		: ソフトリスタート（SRST）。Pixel FIFOと、処理の持ち時間をクリアする。レジスタは変えない 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PE::restart()
{
	mPixelFifo->reset();
	mCycles = 0;
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PE::reset()
{
	mReg->setReg(C6273_PE_REG_TEXTURE, 0x0000);
	mReg->setReg(C6273_PE_REG_TARGET, 0x0006);
	mReg->setReg(C6273_PE_REG_MASK, 0xffff);
	mReg->setReg(C6273_PE_REG_CONTROL, 0x0200);
	mReg->setReg(C6273_PE_REG_CLEAR_Z, 0x0000);
	mReg->setReg(C6273_PE_REG_FRAME_CONTROL, 0x000c);
	mReg->setReg(C6273_PE_REG_CLEAR_COLOR, 0x0000);
	mReg->setReg(C6273_PE_REG_IC_MASK, 0x0e3f);
	mReg->setReg(C6273_PE_REG_CLEAR_TEXTURE, 0x0000);
	mReg->setReg(C6273_PE_REG_CLEAR_MASK, 0xffff);
	mReg->setReg(C6273_PE_REG_CWT_X_OFFSET, 0x0000);
	mReg->setReg(C6273_PE_REG_CWT_Y_OFFSET, 0x0000);
	restart();
}
//--------------------------------------------------------------------------------------------------
// process
// Desc		: 仕事の列（ピクセルFIFO）を、積まれた順に、PEの持ち時間で処理する。
//			: 画素は、処理する時点のPEの設定のクロック数で消費する。
//			: 決まったクロックの仕事（Fill、Put、Read、バッファクリア）は、その時間をかけて終わる。
//			: PE syncは、時間がかからず、先頭に来た時点でPESYNCを立てる 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PE::process()
{
	for (;;) {
		PixelFifo::ITEM *item = mPixelFifo->front();

		// 仕事がなかった時間は貯めない 
		if (!item) {
			mCycles = 0;
			return;
		}

		// PE sync。ここまでの仕事は全部終わっている 
		if (item->kind == PixelFifo::Kind::Sync) {
			mPixelFifo->consume(0);
			mBus->onIrqRequest(C6273_INT_PESYNC);
			continue;
		}

		// 時間を使い切った。端数は次に持ち越す 
		if (mCycles <= 0) {
			return;
		}

		if (item->kind == PixelFifo::Kind::Pixels) {
			u32 clocks = clocksPerPixel(item->textured);
			u32 pixels = (u32)mCycles / clocks;
			if (pixels == 0) {
				return;
			}
			if (pixels > item->value) {
				pixels = item->value;
			}
			mCycles -= (s32)(pixels * clocks);
			mPixelFifo->consume(pixels);
		}
		else {
			u32 clocks = (u32)mCycles;
			if (clocks > item->value) {
				clocks = item->value;
			}
			mCycles -= (s32)clocks;
			mPixelFifo->consume(clocks);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// onPacket
// Desc		: パケット取得 
// Param	: ワード 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
s32 PE::onPacket(u16 data)
{
	s32 result = mCmdProcessor->fetch(data);
	if (result < 0) {
		mBus->onError();
	}
	return (result);
}
//--------------------------------------------------------------------------------------------------
// isBlocked
// Desc		: frame control registerの書き込みデータを、いま受け取れないか（Appendix A）
// Param	: opcode
//			: option
// Return	: 真なら待たせる
//--------------------------------------------------------------------------------------------------
bool PE::isBlocked(u32 opcode, u32 option)
{
	// CAUTION	: 実機は、MCがバッファ切替えの待ちとバッファクリアのあいだBusyを出して、PEがそれを見る。
	//			: CMTの転送は、マニュアルに記述がないので含めない 
	if ((opcode != 0x9) || (option != C6273_PE_REG_FRAME_CONTROL) || !mReceiver) {
		return (false);
	}
	return (mReceiver->isFrameControlBusy() || mReceiver->isBufferClearBusy());
}
//--------------------------------------------------------------------------------------------------
// clocksPerPixel
// Desc		: ピクセルあたりのクロック数を求める 
// Param	: 画素がテクスチャを使う 
// Return	: クロック数 
//--------------------------------------------------------------------------------------------------
u32 PE::clocksPerPixel(bool textured)
{
	// CAUTION: Z比較なし/ありの境目はマニュアルに記述がなく、カタログスペックの読み替えである。
	//			ZCAT=1でZ書き込みありの場合（リセット直後の状態）にZバッファへの書き込みだけで
	//			速くなるかは不明。ここでは遅い（Z比較あり）側で数える。
	//
	
	// 現在のPEの設定での、1画素あたりのクロック数 
	// テクスチャを使う画素は、Z比較ありと同じ遅い側（約5M画素/秒。マニュアル）。
	// Zバッファに触れない（Z比較が常に真で、Z書き込みも無効）ときはZ比較なしの速度、
	// それ以外はZ比較ありの速度とする。
	if (textured) {
		return (C6273_CLK_PIXEL_Z_OR_TEX);
	}
	
	// z cmpare always true
	bool zcat = (mReg->getReg(C6273_PE_REG_CONTROL) & C6273_PE_CR_ZCAT) != 0;	
	bool zwrite = (mReg->getReg(C6273_PE_REG_TARGET) & C6273_PE_TARGET_WBEN_Z) != 0;
	if (zcat && !zwrite) {
		return (C6273_CLK_PIXEL_NOZ);
	}
	return (C6273_CLK_PIXEL_Z_OR_TEX);
}
//--------------------------------------------------------------------------------------------------
// clearZ
// Desc		: PE clear Z value registerを返す 
// Param	: なし 
// Return	: レジスタの値 
//--------------------------------------------------------------------------------------------------
u16 PE::clearZ()
{
	return (mReg->getReg(C6273_PE_REG_CLEAR_Z));
}
//--------------------------------------------------------------------------------------------------
// clearColor
// Desc		: PE clear color value registerを返す 
// Param	: なし 
// Return	: レジスタの値 
//--------------------------------------------------------------------------------------------------
u16 PE::clearColor()
{
	return (mReg->getReg(C6273_PE_REG_CLEAR_COLOR));
}
//--------------------------------------------------------------------------------------------------
// clearMask
// Desc		: PE clear color mask registerを返す 
// Param	: なし 
// Return	: レジスタの値 
//--------------------------------------------------------------------------------------------------
u16 PE::clearMask()
{
	return (mReg->getReg(C6273_PE_REG_CLEAR_MASK));
}
//--------------------------------------------------------------------------------------------------
// control
// Desc		: PE control registerを返す 
// Param	: なし 
// Return	: レジスタの値 
//--------------------------------------------------------------------------------------------------
u16 PE::control()
{
	return (mReg->getReg(C6273_PE_REG_CONTROL));
}
//--------------------------------------------------------------------------------------------------
// icMask
// Desc		: I-C mask registerを返す 
// Param	: なし 
// Return	: レジスタの値 
//--------------------------------------------------------------------------------------------------
u16 PE::icMask()
{
	return (mReg->getReg(C6273_PE_REG_IC_MASK));
}
//--------------------------------------------------------------------------------------------------
// textureSelect
// Desc		: PE texture select registerを返す 
// Param	: なし 
// Return	: レジスタの値（TXTSEL。下位5bit）
//--------------------------------------------------------------------------------------------------
u16 PE::textureSelect()
{
	return (mReg->getReg(C6273_PE_REG_TEXTURE) & 0x1f);
}
//--------------------------------------------------------------------------------------------------
// clearTexture
// Desc		: PE clear texture select registerを返す 
// Param	: なし 
// Return	: レジスタの値（ISFT[9..8]、TXTSEL[4..0]）
//--------------------------------------------------------------------------------------------------
u16 PE::clearTexture()
{
	return (mReg->getReg(C6273_PE_REG_CLEAR_TEXTURE));
}
//--------------------------------------------------------------------------------------------------
// cwtXOffset
// Desc		: PE CWT X offset registerを返す 
// Param	: なし 
// Return	: レジスタの値（XWE[15]、XBS[14..13]、XOFST[8..0]）
//--------------------------------------------------------------------------------------------------
u16 PE::cwtXOffset()
{
	return (mReg->getReg(C6273_PE_REG_CWT_X_OFFSET));
}
//--------------------------------------------------------------------------------------------------
// cwtYOffset
// Desc		: PE CWT Y offset registerを返す 
// Param	: なし 
// Return	: レジスタの値（YWE[15]、YBS[13]、YOFST[7..0]）
//--------------------------------------------------------------------------------------------------
u16 PE::cwtYOffset()
{
	return (mReg->getReg(C6273_PE_REG_CWT_Y_OFFSET));
}
//--------------------------------------------------------------------------------------------------
// flashIc
// Desc		: PE flash IC value registerを返す 
// Param	: なし 
// Return	: レジスタの値 
//--------------------------------------------------------------------------------------------------
u16 PE::flashIc()
{
	return (mReg->getReg(C6273_PE_REG_FLASH_IC));
}
//--------------------------------------------------------------------------------------------------
// mask
// Desc		: PE mask registerを返す 
// Param	: なし 
// Return	: レジスタの値 
//--------------------------------------------------------------------------------------------------
u16 PE::mask()
{
	return (mReg->getReg(C6273_PE_REG_MASK));
}
//--------------------------------------------------------------------------------------------------
// target
// Desc		: PE target registerを返す 
// Param	: なし 
// Return	: レジスタの値 
//--------------------------------------------------------------------------------------------------
u16 PE::target()
{
	return (mReg->getReg(C6273_PE_REG_TARGET));
}
//--------------------------------------------------------------------------------------------------
// consumeClocks
// Desc		: PEの時間を使う仕事を、仕事の列に積む。いまある仕事が終わったあとに、この時間がかかる 
// Param	: 種類 
//			: クロック 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PE::consumeClocks(PEClockKind kind, u32 clocks)
{
	mPixelFifo->pushClocks(kind, clocks);
}
//--------------------------------------------------------------------------------------------------
// putImage
// Desc		: 指定先にイメージを書き込む 
// Param	: 書き込む種類 
//			: 書き込み元  
//			: 書き込みサイズ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PE::putImage(u8 kind, u16 *data, u16 size)
{
	// データの並び 
	//   TO_DZBUF（0x60）   : [default Z][left][top][right][bottom][d]...
	//   TO_DZBUF_DZ（0x62）: [left][top][right][bottom][d][z]...
	//	 TO_TBUF（0x61）	: [left][top][right][bottom][data]...
	// 座標は、x=9bit、y=8bit（下位のビットだけ使う）。
	bool withZ = false;
	u32 head = 0;
	u16 defaultZ = 0;
	switch (kind) {
	case C62EMU_ICMD_DISPATCH_KIND_TO_TBUF:
		PutImageToTBuf(data, size);
		return;
	case C62EMU_ICMD_DISPATCH_KIND_TO_DZBUF:
		if (size < 5) {
			return;
		}
		defaultZ = data[0];
		head = 1;
		break;
	case C62EMU_ICMD_DISPATCH_KIND_TO_DZBUF_DZ:
		if (size < 4) {
			return;
		}
		withZ = true;
		break;
	default:
		return;
	}
	u16 left = data[head + 0] & 0x1ff;
	u16 top = data[head + 1] & 0xff;
	u16 right = data[head + 2] & 0x1ff;
	u16 bottom = data[head + 3] & 0xff;
	const u32 words = size - (head + 4);
	mRasterizer->putImage(left, top, right, bottom, &data[head + 4], words, withZ, defaultZ);

	// 書かれる画素数は、矩形と、イメージの量の小さいほう 
	u32 pixels = withZ ? (words / 2) : words;
	const u32 area = RectPixels(left, top, right, bottom);
	if (pixels > area) {
		pixels = area;
	}
	mPixelFifo->pushClocks(PEClockKind::General, pixels * C6273_CLK_PUTIMAGE_PIXEL);
}
//--------------------------------------------------------------------------------------------------
// readPixel
// Desc		: 指定バッファのピクセルを取り出す 
// Param	: 読み込み先 
//			: X座標 
//			: Y座標 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PE::readPixel(u8 kind, u16 x, u16 y)
{
	// Texture buffer（0x71）は、すぐに値が分かるので、同じFIFOに、確定した値で積む。
	// D/Z buffer（0x70）は、RBSEL（PE target register）で、DisplayかZかを選ぶ。
	// 結果は、ラスタライザが、1フレーム後から、pullReadBack()で返す。
	// CoreのreadReg()が、RDBKを読まれた時点で呼ぶ。
	// 座標は、x=9bit、y=8bit（下位のビットだけ使う）
	if (kind == C62EMU_ICMD_DISPATCH_KIND_FROM_TBUF) {
		ReadPixelFromTBuf(x & 0x1ff, y & 0xff);
		return;
	}
	if (kind != C62EMU_ICMD_DISPATCH_KIND_FROM_DZBUF) {
		return;
	}
	// 積む順序は、コマンドの順のまま（ラスタライザのFIFO）。結果は、次のフレームの先頭でRBDONEが立ち、
	// RDBKを読んだ時点で返る。
	mRasterizer->readPixel(x & 0x1ff, y & 0xff);
	mPixelFifo->pushClocks(PEClockKind::General, C6273_CLK_READPIXEL);
}
//--------------------------------------------------------------------------------------------------
// PutImageToTBuf
// Desc		: Texture bufferにイメージを書き込む。バンクは、PE texture select registerのTXTSEL。
//			: アドレスは、バンク内の1次元（n = x + 256y）で数える。nがバンクの終わり（64K）を超える、
//			: またはバンクがTexture bufferのサイズの外なら、onError()を呼んで、残りは書かない。
//			: C12M=0のときは、12bitの色をPE I-C mask registerに従って9bitにパックして書く。
//			: C12M=1のときは、下位9bitをそのまま書く。
// Param	: データ [left][top][right][bottom][data]...
//			: ワード数 
// Return	: なし 
// CAUTION	: イメージは、矩形の左上から右へ、1行ずつ下へ並ぶものとする。イメージが矩形に足りないとき、
//			: 足りない画素は書かない（D/Z bufferのPut imageと同じ）。
//			: C12M=1のとき、9bitを超える上位ビットの扱いはマニュアルに記述がない。下位9bitだけを書く 
//--------------------------------------------------------------------------------------------------
void PE::PutImageToTBuf(u16 *data, u16 size)
{
	if (!mReceiver || (size < 4)) {
		return;
	}
	const u32 bank = mReg->getReg(C6273_PE_REG_TEXTURE) & 0x1f;
	const u32 left = data[0] & 0x1ff;
	const u32 top = data[1] & 0xff;
	const u32 right = data[2] & 0x1ff;
	const u32 bottom = data[3] & 0xff;
	const u16 *image = &data[4];
	const u32 count = size - 4;
	const bool pack = (mReg->getReg(C6273_PE_REG_CONTROL) & C6273_PE_CR_C12M) == 0;
	const u16 icMask = mReg->getReg(C6273_PE_REG_IC_MASK);

	u32 index = 0;
	bool error = false;
	for (u32 y = top; (y <= bottom) && !error && (index < count); y++) {
		for (u32 x = left; x <= right; x++) {
			if (index >= count) {
				break;
			}
			u16 d = pack ? packColor(image[index], icMask) : image[index];
			if (!mReceiver->writeTexel(bank, x, y, d)) {
				mBus->onError();
				error = true;
				break;
			}
			index++;
		}
	}

	// 書いた画素の分だけ、時間がかかる 
	mPixelFifo->pushClocks(PEClockKind::General, index * C6273_CLK_PUTIMAGE_PIXEL);
}
//--------------------------------------------------------------------------------------------------
// ReadPixelFromTBuf
// Desc		: Texture bufferからピクセルを読み、Read back registerへ返す値として、読み戻しのFIFOに積む。
//			: バンクは、PE texture select registerのTXTSEL。範囲外は、onError()を呼ぶ。
//			: C12M=0のときは、9bitを12bitにアンパックして返す。
// Param	: X座標 
//			: Y座標 
// Return	: なし 
// CAUTION	: Texture bufferから読むとき、Read back registerの上位ビットは不定値（マニュアル）。
//			: ここでは0にする 
//--------------------------------------------------------------------------------------------------
void PE::ReadPixelFromTBuf(u16 x, u16 y)
{
	if (!mReceiver) {
		return;
	}
	const u32 bank = mReg->getReg(C6273_PE_REG_TEXTURE) & 0x1f;
	u16 value;
	if (!mReceiver->readTexel(bank, x, y, &value)) {
		mBus->onError();
		return;
	}
	if ((mReg->getReg(C6273_PE_REG_CONTROL) & C6273_PE_CR_C12M) == 0) {
		value = unpackColor(value, mReg->getReg(C6273_PE_REG_IC_MASK));
	}
	mRasterizer->pushReadValue(value);
	mPixelFifo->pushClocks(PEClockKind::General, C6273_CLK_READPIXEL);
}
//--------------------------------------------------------------------------------------------------
// fillBuffer
// Desc		: ディスプレイバッファとZバッファを指定値で塗りつぶす 
// Parm		: left
//			: top
//			: right
//			: bottom
//			: ディスプレイバッファの値 
//			: Zバッファの値 
// Return	: なし
//--------------------------------------------------------------------------------------------------
void PE::fillbuffer(u16 l, u16 t, u16 r, u16 b, u16 d, u16 z)
{
	// 座標は、x=9bit、y=8bit（下位のビットだけ使う）
	l &= 0x1ff;
	t &= 0xff;
	r &= 0x1ff;
	b &= 0xff;
	mRasterizer->fillBuffer(l, t, r, b, d, z);
	mPixelFifo->pushClocks(PEClockKind::General, RectPixels(l, t, r, b) * C6273_CLK_FILL_PIXEL);
}
//--------------------------------------------------------------------------------------------------
// readReg
// Desc		: otpionのレジスタを読み出す 
// Param	: option
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PE::readReg(u8 option)
{
	s32 result = mReg->getReg(option);
	mBus->onResult(C6273_REG_RDBK, result);
}
//--------------------------------------------------------------------------------------------------
// writeLut
// Desc		: Overlay LUTのエントリに書き込む（Write LUT。3.6.13）。
//			: エントリのデータは12bit。ディスプレイバッファのオーバーレイ面（bit15..14）の2bitを、
//			: このLUTで12bitに拡張する（下位9bitがパレットのインデックス、上位3bitは無視される）
// Param	: エントリ番号（1〜3）
//			: データ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PE::writeLut(u8 index, u16 data)
{
	// LUT[0]は常に0（透明色）で、書いてはいけない（マニュアル）。
	// CAUTION: 0を指定されたときの動作は、マニュアルに記述がない。
	if ((index < 0) || (index > 3)) {
		return;
	}
	mOverlayLut[index] = data & 0x0fff;
}
//--------------------------------------------------------------------------------------------------
// readLut
// Desc		: Overlay LUTのエントリを、Read back registerへ入れる（Read LUT。3.6.14）
// Param	: エントリ番号（1〜3）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PE::readLut(u8 index)
{
	// CAUTION: 0を指定されたときの動作は、マニュアルに記述がない。ここでは、LUT[0]（=0）を返す 
	if (index > 3) {
		return;
	}
	mBus->onResult(C6273_REG_RDBK, mOverlayLut[index]);
}
//--------------------------------------------------------------------------------------------------
// overlayLut
// Desc		: Overlay LUTのエントリを返す 
// Param	: エントリ番号（0〜3）
// Return	: エントリの値（12bit）
//--------------------------------------------------------------------------------------------------
u16 PE::overlayLut(u32 index)
{
	return (mOverlayLut[index & 3]);
}
//--------------------------------------------------------------------------------------------------
// writeReg
// Desc		: otpionのレジスタに書き込む 
// Param	: option
//			: データ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PE::writeReg(u8 option, u16 *data)
{
	// PE control registerのPESは、write only。1を書くと、ここまでの仕事が終わった時点で
	// PESYNCが立つ。読むと0が返るので、値は保持しない 
	u16 value = data[0];
	if ((option == C6273_PE_REG_CONTROL) && (value & C6273_PE_CR_PES)) {
		mPixelFifo->pushSync();
		value &= (u16)~C6273_PE_CR_PES;
	}
	mReg->setReg(option, value);

	// frame control registerは、バッファを持つメモリコントローラに知らせる。
	// CAUTION: SWPを読み出したときに0へ戻るかは、マニュアルに記述がない。
	//			ここでは書かれた値をそのまま保持する 
	if ((option == C6273_PE_REG_FRAME_CONTROL) && mReceiver) {
		mReceiver->onFrameControl(data[0]);
	}
}

}	// c6273
}	// c62emu

