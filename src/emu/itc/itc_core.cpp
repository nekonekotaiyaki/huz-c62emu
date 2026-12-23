//--------------------------------------------------------------------------------------------------
// File		: itc_core.cpp
// Desc		: 割り込みコントローラ（ITC）
//--------------------------------------------------------------------------------------------------
#include "itc_core.h"

namespace c62emu {
namespace itc {

// 要求線ごとの、レベル設定レジスタ（0=ILR0、1=ILR1）と、その中のビット位置（3ビット）
static const u32 sLevelReg[ITC_LINE_COUNT]   = { 0, 0, 0, 0, 1, 1, 1 };
static const u32 sLevelShift[ITC_LINE_COUNT] = { 0, 3, 6, 9, 0, 3, 6 };

// リセット後のレベル値（73=7、7B=6、72=5、7A=4、KP=3、EX=2、TM=1）
static const u32 sInitLevel[ITC_LINE_COUNT] = { 7, 6, 5, 4, 3, 2, 1 };

//--------------------------------------------------------------------------------------------------
// Core
// Desc		: コンストラクタ
// Param	: INT の出力先。nullptr なら出さない（確認用の状態だけ更新する）
// Return	: なし
//--------------------------------------------------------------------------------------------------
Core::Core(ICpu *cpu)
{
	// 破棄しちゃダメ 
	mCpu = cpu;
	mNmiLine = nullptr;

	mAerr = false;
	mReq = 0;
	mOutInt = false;
	mOutLevel = 0;
	mOutNmi = false;
	for (u32 i = 0; i < ITC_LINE_COUNT; i++) {
		mLine[i] = new Line(this, (ItcLine)i);
	}
}
//--------------------------------------------------------------------------------------------------
// ~Core
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Core::~Core()
{
	for (u32 i = 0; i < ITC_LINE_COUNT; i++) {
		delete mLine[i];
	}
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット。マスクは全部禁止、レベルは初期値、アドレスエラーは無し。
//			: 要求線の状態はデバイスの出力なので、変えない
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::reset()
{
	mMask = ITC_LINE_MASK_ALL;
	for (u32 i = 0; i < ITC_LINE_COUNT; i++) {
		mLevel[i] = sInitLevel[i];
	}
	mAerr = false;
	Update();
}
//--------------------------------------------------------------------------------------------------
// readReg
// Desc		: レジスタ読み出し
// Param	: レジスタ番号（ITC_REG_*）
// Return	: データ
//--------------------------------------------------------------------------------------------------
u16 Core::readReg(u32 no)
{
	switch (no) {
	case ITC_REG_ISR:
		// マスクされていても、要求はそのまま見える
		return ((u16)(mReq | (mAerr ? ITC_ISR_AERR : 0)));
	case ITC_REG_IMR:
		return ((u16)mMask);
	case ITC_REG_ILR0:
	case ITC_REG_ILR1:
		return (ReadLevels(no - ITC_REG_ILR0));
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// writeReg
// Desc		: レジスタ書き込み
// Param	: レジスタ番号（ITC_REG_*）
//			: データ
//--------------------------------------------------------------------------------------------------
void Core::writeReg(u32 no, u16 data)
{
	switch (no) {
	case ITC_REG_ISR:
		// IO_ADRERR_CLR。書く値は見ない（ダミー）
		mAerr = false;
		Update();
		break;
	case ITC_REG_IMR:
		mMask = data & ITC_LINE_MASK_ALL;
		Update();
		break;
	case ITC_REG_ILR0:
	case ITC_REG_ILR1:
		WriteLevels(no - ITC_REG_ILR0, data);
		break;
	}
}
//--------------------------------------------------------------------------------------------------
// setNmiLine
// Desc		: NMI の出力先を設定する
// Param	: 出力先（破棄しない）。nullptr なら出さない
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::setNmiLine(IIrqLine *line)
{
	mNmiLine = line;
	if (mNmiLine && mOutNmi) {
		mNmiLine->setIrq(true);
	}
}
//--------------------------------------------------------------------------------------------------
// irqLine
// Desc		: デバイスにつなぐ要求線を返す
// Param	: 要求線
// Return	: 要求線。範囲外は nullptr
//--------------------------------------------------------------------------------------------------
IIrqLine *Core::irqLine(ItcLine line)
{
	if ((u32)line >= ITC_LINE_COUNT) {
		return (nullptr);
	}
	return (mLine[line]);
}
//--------------------------------------------------------------------------------------------------
// setAddressError
// Desc		: CPU のアドレスエラー。ISR の D7 を立てて、NMI を出す
//--------------------------------------------------------------------------------------------------
void Core::setAddressError()
{
	mAerr = true;
	Update();
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// SetRequest
// Desc		: 要求線の状態を変える（IIrqLine から呼ばれる）
// Param	: 要求線
//			: 要求を出しているか
//--------------------------------------------------------------------------------------------------
void Core::SetRequest(ItcLine line, bool asserted)
{
	u32 bit = 1u << line;
	if (asserted) {
		mReq |= bit;
	}
	else {
		mReq &= ~bit;
	}
	Update();
}
//--------------------------------------------------------------------------------------------------
// CanChangeLevel
// Desc		: レベル設定を書き換えられるか。全部の要求がマスクされているときだけ
// Return	: 書き換えられるなら真
//--------------------------------------------------------------------------------------------------
bool Core::CanChangeLevel()
{
	return (mMask == ITC_LINE_MASK_ALL);
}
//--------------------------------------------------------------------------------------------------
// ReadLevels
// Desc		: レベル設定レジスタの値を作る
// Param	: 0=ILR0、1=ILR1
// Return	: レジスタの値
//--------------------------------------------------------------------------------------------------
u16 Core::ReadLevels(u32 reg)
{
	u32 v = 0;
	for (u32 i = 0; i < ITC_LINE_COUNT; i++) {
		if (sLevelReg[i] == reg) {
			v |= mLevel[i] << sLevelShift[i];
		}
	}
	return ((u16)v);
}
//--------------------------------------------------------------------------------------------------
// WriteLevels
// Desc		: レベル設定レジスタへの書き込み。全部マスクされていなければ、何もしない
// Param	: 0=ILR0、1=ILR1
//			: データ
//--------------------------------------------------------------------------------------------------
void Core::WriteLevels(u32 reg, u16 data)
{
	if (!CanChangeLevel()) {
		return;
	}
	for (u32 i = 0; i < ITC_LINE_COUNT; i++) {
		if (sLevelReg[i] == reg) {
			mLevel[i] = (data >> sLevelShift[i]) & 7;
		}
	}
	Update();
}
//--------------------------------------------------------------------------------------------------
// Update
// Desc		: 出力を決め直す。マスクされていない要求のうち、一番高いレベルを INT として CPU に出す。
//			: アドレスエラーは NMI。変わったときだけ CPU に伝える
//--------------------------------------------------------------------------------------------------
void Core::Update()
{
	bool irq = false;
	u32 level = 0;
	for (u32 i = 0; i < ITC_LINE_COUNT; i++) {
		if (((mReq >> i) & 1) && !((mMask >> i) & 1)) {
			if (!irq || (mLevel[i] > level)) {
				level = mLevel[i];
				irq = true;
			}
		}
	}
	if ((irq != mOutInt) || (irq && (level != mOutLevel))) {
		mOutInt = irq;
		mOutLevel = level;
		if (mCpu) {
			mCpu->setInt(irq, ITC_LEVEL_BASE + level);
		}
	}
	if (mAerr != mOutNmi) {
		mOutNmi = mAerr;
		if (mNmiLine) {
			mNmiLine->setIrq(mAerr);
		}
	}
}

}	// itc
}	// c62emu

