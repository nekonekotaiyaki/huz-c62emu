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
	mCycles = 0;
}
//--------------------------------------------------------------------------------------------------
// process
// Desc		: ピクセルFIFOの画素を、PEの処理速度で消費する
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PE::process()
{
	// 貯まった時間で処理できる画素数 
	u32 clocks = clocksPerPixel();
	u32 pixels = mCycles / clocks;
	u32 popped = mPixelFifo->pop(pixels);

	// FIFOが空になった。仕事がなかった時間は貯めない 
	if (popped < pixels) {
		mCycles = 0;
		return;
	}
	mCycles -= popped * clocks;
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
// clocksPerPixel
// Desc		: ピクセルあたりのクロック数を求める 
// Param	: なし 
// Return	: クロック数 
//--------------------------------------------------------------------------------------------------
u32 PE::clocksPerPixel()
{
	// CAUTION: Z比較なし/ありの境目はマニュアルに記述がなく、カタログスペックの読み替えである。
	//			ZCAT=1でZ書き込みありの場合（リセット直後の状態）にZバッファへの書き込みだけで
	//			速くなるかは不明。ここでは遅い（Z比較あり）側で数える。
	//			テクスチャを使う場合も遅い側になるが、未実装。
	//
	
	// 現在のPEの設定での、1画素あたりのクロック数 
	// Zバッファに触れない（Z比較が常に真で、Z書き込みも無効）ときはZ比較なしの速度、
	//それ以外はZ比較ありの速度とする。
	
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
}// cosumeClocks
// Desc		: PEの時間を使う  
// Param	: クロック 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PE::consumeClocks(u32 clocks)
{
	mCycles -= (s32)clocks;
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
	// 座標は、x=9bit、y=8bit（下位のビットだけ使う）。
	// TO_TBUF（0x61）は、Texture bufferが未実装のため捨てる 
	bool withZ = false;
	u32 head = 0;
	u16 defaultZ = 0;
	switch (kind) {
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
	mRasterizer->putImage(left, top, right, bottom, &data[head + 4], size - (head + 4), withZ, defaultZ);

	// TODO: Put imageのPEの時間（Busyと合わせる）。いまは消費しない 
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
	// Texture buffer（0x71）は未実装のため捨てる。
	// D/Z buffer（0x70）は、RBSEL（PE target register）で、DisplayかZかを選ぶ。
	// 結果は、ラスタライザが、1フレーム後から、pullReadBack()で返す。CoreのreadReg()が、RDBKを読まれた時点で呼ぶ。
	// 座標は、x=9bit、y=8bit（下位のビットだけ使う）
	if (kind != C62EMU_ICMD_DISPATCH_KIND_FROM_DZBUF) {
		return;
	}
	// 積む順序は、コマンドの順のまま（ラスタライザのFIFO）。結果は、次のフレームの先頭でRBDONEが立ち、
	// RDBKを読んだ時点で返る。
	mRasterizer->readPixel(x & 0x1ff, y & 0xff);

	// TODO: Read pixelのPEの時間（1画素 C6273_CLK_READPIXEL。Busyと合わせる）。いまは消費しない 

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
	mRasterizer->fillBuffer(l & 0x1ff, t & 0xff, r & 0x1ff, b & 0xff, d, z);

	// TODO: Fill bufferの時間（1画素あたりのクロック）は、まだ消費しない 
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
// writeReg
// Desc		: otpionのレジスタに書き込む 
// Param	: option
//			: データ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PE::writeReg(u8 option, u16 *data)
{
	mReg->setReg(option, data[0]);

	// frame control registerは、バッファを持つメモリコントローラに知らせる。
	// CAUTION: SWPを読み出したときに0へ戻るかは、マニュアルに記述がない。
	//			ここでは書かれた値をそのまま保持する 
	if ((option == C6273_PE_REG_FRAME_CONTROL) && mReceiver) {
		mReceiver->onFrameControl(data[0]);
	}
}

}	// c6273
}	// c62emu

