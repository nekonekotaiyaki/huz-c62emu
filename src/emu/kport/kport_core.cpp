//--------------------------------------------------------------------------------------------------
// File		: kport_core.cpp
// Desc		: K-PORT（キーパッドインターフェース）
//--------------------------------------------------------------------------------------------------
#include "kport_core.h"

namespace c62emu {
namespace kport {

// パッドのボタンID（C62EMU_KP_*）。値は、データのビット位置と同じ
static const u32 sPadButton[] = {
	C62EMU_KP_B1, C62EMU_KP_B2, C62EMU_KP_B3, C62EMU_KP_B4, C62EMU_KP_B5, C62EMU_KP_B6,
	C62EMU_KP_SEL, C62EMU_KP_RUN, C62EMU_KP_U, C62EMU_KP_R, C62EMU_KP_D, C62EMU_KP_L,
	C62EMU_KP_MODE1, C62EMU_KP_MODE2
};

//--------------------------------------------------------------------------------------------------
// Core
// Desc		: コンストラクタ。レジスタの値は reset() で決まる（呼び出し側が、使う前に reset() を呼ぶ）
// Param	: 入力の取得先（破棄しない）。nullptr ならパッドなし
// Return	: なし
//--------------------------------------------------------------------------------------------------
Core::Core(IInput *input)
{
	// 破棄しちゃダメ 
	mInput = input;

	// 割り込み 
	mIrq = nullptr;
	mIrqOut = false;

	// 初期値は、両ポートともパッド（プレイヤーはポート番号と同じ） 
	for (u32 i = 0; i < KPORT_PORT_COUNT; i++) {
		mPort[i].dev = KPORT_DEV_PAD;
		mPort[i].firstPlayer = i;
		mPort[i].taps = 1;
		mPort[i].tapIndex = 0;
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
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット。IOS、MOD、END、データを0にする
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::reset()
{
	for (u32 i = 0; i < KPORT_PORT_COUNT; i++) {
		mPort[i].ios = false;
		mPort[i].mod = false;
		mPort[i].end = false;
		mPort[i].data = 0;
		mPort[i].tapIndex = 0;
	}
	UpdateIrq();
}
//--------------------------------------------------------------------------------------------------
// readReg
// Desc		: レジスタ読み出し。DL を読むと、END と割り込みがクリアされる
// Param	: レジスタ番号（KPORT_REG_*。ポート #0 が 0〜2、#1 が 3〜5）
// Return	: データ
//--------------------------------------------------------------------------------------------------
u16 Core::readReg(u32 no)
{
	u32 port = no / KPORT_REG_PER_PORT;
	if (port >= KPORT_PORT_COUNT) {
		return (0);
	}
	PORT *p = &mPort[port];

	switch (no % KPORT_REG_PER_PORT) {
	case KPORT_REG_CRSR:
		// 転送は書いた時点で終わるので、TRG は常に0 
		return ((u16)((p->end ? KPORT_SR_END : 0) | (p->ios ? KPORT_SR_IOS : 0) | (p->mod ? KPORT_SR_MOD : 0)));
	case KPORT_REG_DL:
		p->end = false;
		UpdateIrq();
		return ((u16)(p->data & 0xFFFF));
	case KPORT_REG_DH:
		return ((u16)(p->data >> 16));
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// writeReg
// Desc		: レジスタ書き込み
// Param	: レジスタ番号（KPORT_REG_*。ポート #0 が 0〜2、#1 が 3〜5）、データ
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::writeReg(u32 no, u16 data)
{
	u32 port = no / KPORT_REG_PER_PORT;
	if (port >= KPORT_PORT_COUNT) {
		return;
	}
	PORT *p = &mPort[port];

	switch (no % KPORT_REG_PER_PORT) {
	case KPORT_REG_CRSR:
		// END が1の間は書けない 
		if (!p->end) {
			p->ios = (data & KPORT_CR_IOS) != 0;
			p->mod = (data & KPORT_CR_MOD) != 0;
			if (data & KPORT_CR_TRG) {
				Transfer(port);
			}
		}
		break;
	case KPORT_REG_DL:
		p->data = (p->data & 0xFFFF0000u) | data;
		break;
	case KPORT_REG_DH:
		p->data = (p->data & 0x0000FFFFu) | ((u32)data << 16);
		break;
	}
	UpdateIrq();
}
//--------------------------------------------------------------------------------------------------
// setDevice
// Desc		: ポートにつなぐ装置を決める。マルチタップの位置は先頭に戻る
// Param	: ポート番号（0、1）
//			: 装置
//			: IInput に渡す最初のプレイヤー番号
//			: マルチタップの台数（1〜5に丸める）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::setDevice(u32 port, KportDevice dev, u32 firstPlayer, u32 taps)
{
	if (port >= KPORT_PORT_COUNT || dev < 0 || dev >= KPORT_DEV_COUNT) {
		return;
	}
	if (taps < KPORT_TAP_MIN) {
		taps = KPORT_TAP_MIN;
	}
	if (taps > KPORT_TAP_MAX) {
		taps = KPORT_TAP_MAX;
	}
	mPort[port].dev = dev;
	mPort[port].firstPlayer = firstPlayer;
	mPort[port].taps = taps;
	mPort[port].tapIndex = 0;
}
//--------------------------------------------------------------------------------------------------
// setIrqLine
// Desc		: 割り込み要求線（INTKP）をつなぐ。今の状態をすぐに伝える
// Param	: 要求線（破棄しない）。nullptr で外す
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::setIrqLine(IIrqLine *irq)
{
	mIrq = irq;
	mIrqOut = isIrqAsserted();
	if (mIrq) {
		mIrq->setIrq(mIrqOut);
	}
}

//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// isIrqAsserted
// Desc		: 割り込み出力の状態。どちらかのポートの END が1のとき真
// Param	: なし
// Return	: 割り込み出力があれば真
//--------------------------------------------------------------------------------------------------
bool Core::isIrqAsserted()
{
	for (u32 i = 0; i < KPORT_PORT_COUNT; i++) {
		if (mPort[i].end) {
			return (true);
		}
	}
	return (false);
}
//--------------------------------------------------------------------------------------------------
// UpdateIrq
// Desc		: 割り込み出力が変わったときだけ、要求線に伝える
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::UpdateIrq()
{
	bool out = isIrqAsserted();
	if (out != mIrqOut) {
		mIrqOut = out;
		if (mIrq) {
			mIrq->setIrq(out);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// Transfer
// Desc		: 転送。入力（IOS=1）のときは、つないだ装置のデータを読み込む。すぐに終わって、END を立てる
// Param	: ポート番号
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::Transfer(u32 port)
{
	PORT *p = &mPort[port];
	if (p->ios) {
		p->data = ReadDevice(port);
	}
	p->end = true;
}
//--------------------------------------------------------------------------------------------------
// ReadDevice
// Desc		: つないだ装置のデータ
// Param	: ポート番号
// Return	: 32ビットのデータ。装置がない、または IInput がなければ0
//--------------------------------------------------------------------------------------------------
u32 Core::ReadDevice(u32 port)
{
	PORT *p = &mPort[port];
	if (!mInput) {
		return (0);
	}
	switch (p->dev) {
	case KPORT_DEV_PAD:
		return (ReadPad(p->firstPlayer));
	case KPORT_DEV_MOUSE:
		return (ReadMouse(p->firstPlayer));
	case KPORT_DEV_MULTITAP:
		return (ReadTap(port));
	default:
		break;
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// ReadPad
// Desc		: 標準パッドのデータ。D31〜D28 はシグネチャ、ボタンは押されていると1
// Param	: プレイヤー番号
// Return	: 32ビットのデータ
//--------------------------------------------------------------------------------------------------
u32 Core::ReadPad(u32 player)
{
	u32 data = (u32)KPORT_SIG_PAD << KPORT_SIG_SHIFT;
	for (u32 i = 0; i < sizeof(sPadButton) / sizeof(sPadButton[0]); i++) {
		if (mInput->isButtonDown((s32)player, (s32)sPadButton[i])) {
			data |= 1u << sPadButton[i];
		}
	}
	return (data);
}
//--------------------------------------------------------------------------------------------------
// ReadMouse
// Desc		: マウスのデータ。D15〜D8 が X、D7〜D0 が Y（-127〜+127に張り付く）、D17=SW-R、D16=SW-L
// Param	: プレイヤー番号
// Return	: 32ビットのデータ
//--------------------------------------------------------------------------------------------------
u32 Core::ReadMouse(u32 player)
{
	s32 dx = 0;
	s32 dy = 0;
	mInput->getMouseDelta((s32)player, &dx, &dy);
	if (dx < -KPORT_MOUSE_MAX) {
		dx = -KPORT_MOUSE_MAX;
	}
	if (dx > KPORT_MOUSE_MAX) {
		dx = KPORT_MOUSE_MAX;
	}
	if (dy < -KPORT_MOUSE_MAX) {
		dy = -KPORT_MOUSE_MAX;
	}
	if (dy > KPORT_MOUSE_MAX) {
		dy = KPORT_MOUSE_MAX;
	}

	u32 data = (u32)KPORT_SIG_MOUSE << KPORT_SIG_SHIFT;
	data |= ((u32)dx & 0xFF) << 8;
	data |= (u32)dy & 0xFF;
	if (mInput->isButtonDown((s32)player, C62EMU_KP_MOUSE_L)) {
		data |= 1u << C62EMU_KP_MOUSE_L;
	}
	if (mInput->isButtonDown((s32)player, C62EMU_KP_MOUSE_R)) {
		data |= 1u << C62EMU_KP_MOUSE_R;
	}
	return (data);
}
//--------------------------------------------------------------------------------------------------
// ReadTap
// Desc		: マルチタップのデータ。クリア付き（MOD=1）の転送で1台目、クリアなしの転送で次の台。
//			: 台数ぶん読んだあとは、マルチタップのシグネチャ
// Param	: ポート番号
// Return	: 32ビットのデータ
//--------------------------------------------------------------------------------------------------
u32 Core::ReadTap(u32 port)
{
	PORT *p = &mPort[port];
	if (p->mod) {
		p->tapIndex = 0;
	}
	else if (p->tapIndex < p->taps) {
		p->tapIndex++;
	}

	if (p->tapIndex >= p->taps) {
		return ((u32)KPORT_SIG_TAP << KPORT_SIG_SHIFT);
	}
	return (ReadPad(p->firstPlayer + p->tapIndex));
}

}	// kport
}	// c62emu

