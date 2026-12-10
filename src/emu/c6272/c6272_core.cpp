//--------------------------------------------------------------------------------------------------
// File		: c6272_core.cpp
// Desc		: KING コア 
//--------------------------------------------------------------------------------------------------
#include "c6272_core.h"
#include "emu/clock_timing.h"

#include <stdio.h>

namespace c62emu {
namespace c6272 {


//--------------------------------------------------------------------------------------------------
// Core
// Desc		: コンストラクタ 
// Param	: ラスタライザ 
//			: KRレシーバー 
//			: KSレシーバー 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Core::Core(IKingRasterizer *r, IKbusReceiver *kr, IKbusReceiver *ks)
{
	// 破棄しちゃダメ 
	mRasterizer = r;

	mReg = new Register();
	mBus = new Kbus(mReg, kr, ks);
	mBg = new Bg(mReg, mBus, r);
}
//--------------------------------------------------------------------------------------------------
// ~Core
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Core::~Core()
{
	delete mBg;
	delete mReg;
	delete mBus;
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::reset()
{
	// クリア。0x00は不定 
	for (s32 i = 0x01; i < 0x62; i++) {
		mReg->setReg(i, 0);
	}
	mReg->setReg(C6272_REG_SCSI_BUSSTAT, 0x8);
	mReg->setReg(C6272_REG_SCSI_IRQRESET, 0xff);	
	mReg->setReg(C6272_REG_SCSI_DMACNT, 0x3ffff);

	// ステータスをクリア 
	mReg->clearSR();

	// BG面処理部をリセット 
	mBg->reset();

	// ドットカウンタをクリア 
	mDot = 0;

	// ここでadpを呼んでみる 
	{
		static u8 tmp[0x20000 * 2];

		FILE *fp = fopen("IYA1_16.ADP", "rb");
		if (fp) {
			u8 h[4];
			fseek(fp, 40, SEEK_SET);
			fread(h, 1, 4, fp);
			u32 size = h[0] | (h[1] << 8) | (h[2] << 16) | (h[3] << 24);
			if (size > sizeof(tmp)) {
				size = sizeof(tmp);
			}
			fseek(fp, 44, SEEK_SET);
			size = (u32)fread(tmp, 1, size, fp);
			fclose(fp);
			printf("adp_size=%d\n", size);

			// KRAMの書き込みアドレス設定 
			u32 n = size / 2;
			mReg->writeAddressReg(C6272_REG_KRAM_AWR);
			WriteRegL(0x0000);
			WriteRegH(0x0004);

			// KRAMに書き込む  
			mReg->writeAddressReg(C6272_REG_KRAM_DATA);
			for (u32 i = 0; i < n; i++) {
				WriteRegL((u16)(tmp[i * 2] | (tmp[i * 2 + 1] << 8)));
			}

			// KS設定 
			u32 div00 = 0;
			u32 div01 = 1;
			u32 div10 = 2;
			u32 div11 = 3;
			u32 div = div01 << C6272_KS_MODE_DIV_SHIFT;
			u32 start = 0;
			u32 end = n & ~0xff;
			u32 half = (end / 2) & ~0xff;
			mReg->setReg(C6272_REG_KRAM_PAGE, 0);
			mReg->setReg(C6272_REG_KS_START1, start >> 8);
			mReg->setReg(C6272_REG_KS_HALF1, half >> 6);
			mReg->setReg(C6272_REG_KS_END1, end);
			mReg->setReg(C6272_REG_KS_CR1, C6272_KS_CR_BUF_HALF | C6272_KS_CR_RING_BUF);
			mReg->setReg(C6272_REG_KS_MODE, div | C6272_KS_MODE_READ_EN2);

			printf("c6272::Core::reset: page=%x, start1=%x, half1=%x, end1=%x, cr1=%x, mode=%x, awr=%x\n",
				mReg->getReg(C6272_REG_KRAM_PAGE),
				mReg->getReg(C6272_REG_KS_START1),
				mReg->getReg(C6272_REG_KS_HALF1),
				mReg->getReg(C6272_REG_KS_END1),
				mReg->getReg(C6272_REG_KS_CR1),
				mReg->getReg(C6272_REG_KS_MODE),
				mReg->getReg(C6272_REG_KRAM_AWR));
		}
		else {
			printf("not found adp.\n");
		}
	}

#if 1
	// BG面のテスト表示（c6261::Core::reset の KING test とセット）
	//   データはKRAMのページ1に置き、BG転送ページ=1。ページ0はHuC6230（ADPCM）が使う
	//   BG0: 64K 内部ドット 256x256 ラスタ（Aバンク）。中央が抜け（Y=0）
	//   BG1: 64K 内部ドット 256x256 ラスタ（Bバンク）。縦縞とチェッカー（パレットは使わない。AuroraがVCEのパレットを占有するため）
	//   BG0 の優先度が高く、抜けの中に BG1 が見える
	{
		for (u32 y = 0; y < 256; y++) {
			for (u32 x = 0; x < 256; x++) {
				// BG0: Y=32..159 の横グラデーション、Uは縦、Vは横 
				bool hole = (x >= 64) && (x < 192) && (y >= 56) && (y < 184);
				u16 w = hole ? 0 : (u16)(((32 + (x >> 1)) << 8) | ((y >> 4) << 4) | ((x >> 4) & 0xf));
				mBus->write(1, (y << 8) | x, w);
			}
			// BG1: 縦縞（8ドット幅、Yが8段階）とチェッカー（8ドット、U/V）。Aurora（パレット512色を占有）と共存できるようダイレクトにする 
			for (u32 x = 0; x < 256; x++) {
				u32 stripe = (x >> 5) & 7;
				bool odd = (((x >> 3) ^ (y >> 3)) & 1) != 0;
				u32 yy = 0x28 + stripe * 0x1c;
				u32 uu = odd ? (stripe * 2) : 8;
				u32 vv = odd ? (15 - stripe * 2) : 8;
				mBus->write(1, 0x20000 | ((y << 8) | x), (u16)((yy << 8) | (uu << 4) | vv));
			}
		}

		// マイクロプログラム。スロット0-7=Aバンク（面0、CGオフセット0-7）、8-F=Bバンク（面1、CGオフセット0-7）
		u16 mp[16];
		for (s32 i = 0; i < 16; i++) {
			mp[i] = 0x100;	// NOP
		}
		for (u16 j = 0; j < 8; j++) {
			mp[j] = j;
		}
		for (u16 j = 0; j < 8; j++) {
			mp[8 + j] = (u16)((1 << 6) | j);
		}
		mReg->writeRegL(C6272_REG_BG_MPAR, 0);
		for (s32 i = 0; i < 16; i++) {
			mReg->writeRegL(C6272_REG_BG_MPDR, mp[i]);
			mBg->onWriteMicroData(mp[i]);
		}
		mReg->writeRegL(C6272_REG_BG_MPCR, C6272_BG_MPCR_MPSW);

		mReg->setReg(C6272_REG_KRAM_PAGE, C6272_KRAM_PAGE_BGP);

		// 面0=64K内部ドット(4)、面1=64K内部ドット(4)、優先度 面0=2、面1=1 
		mReg->writeRegL(C6272_REG_BG_MODE, (u16)(4 | (4 << 4)));
		mReg->writeRegL(C6272_REG_BG_PRI, (u16)(2 | (1 << 3)));
		mReg->writeRegL(C6272_REG_BG_CG0, 0);
		mReg->writeRegL(C6272_REG_BG_CG1, 0);
		mReg->writeRegL(C6272_REG_BG_SIZE0, 0x88);
		mReg->writeRegL(C6272_REG_BG_SIZE1, 0x88);
	}
#endif
}
//--------------------------------------------------------------------------------------------------
// onDotClock
// Desc		: ドットクロック 
// Param	: サイクル数 
// Retuen	: なし 
//--------------------------------------------------------------------------------------------------
void Core::onDotClock(u32 cycles)
{
	mDot += cycles;
	while (mDot >= C62EMU_CLOCK_DCLK_256) {
		mDot -= C62EMU_CLOCK_DCLK_256;

		// BG面処理部（表示期間。K-BUS最優先なので調停なしで先に処理する）
		mBg->onDotClock(C62EMU_CLOCK_DCLK_256);

		// 水平カウンタを更新 
		u16 raster = mReg->readRegL(C6272_REG_RASTER_COUNT) + 1;
		mReg->writeRegL(C6272_REG_RASTER_COUNT, raster);

		// 水平割り込み 
		if (raster >= 262) {
			u16 cr = mReg->readRegL(C6272_REG_KR_CR);
			if (cr & C6272_KR_CR_RINT) {
				mReg->SET_SR_STAT_IRQ_RASTER();
			}
		}
	}
}
//--------------------------------------------------------------------------------------------------
// onHsync
// Desc		: 水平同期 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::onHsync()
{
	mBg->onHsync();

	// K-BUS調停（KS/KR）。表示期間のBGが済んだあと、帰線期間に1ラスター分を割り当てる。
	// KSの転送間隔（2H/4H/8H/16H）はHSYNC単位なので、ここで1回刻む 
	mBus->tick();
}
//--------------------------------------------------------------------------------------------------
// onVsync
// Desc		: 垂直同期 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::onVsync()
{
	mBg->onVsync();
}
//--------------------------------------------------------------------------------------------------
// kickVideo
// Desc		: ビデオデータをVCEに流す 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::kickVideo()
{
	if (mRasterizer) {
		mRasterizer->dispatch();
	}
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// WriteRegL
// Desc		: レジスタ書き込み（下位） 
// Param	: 書き込むデータ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::WriteRegL(u16 data)
{
	u8 ar = mReg->readStatusReg() & C6272_SR_MASK_AR;
	mReg->writeRegL(ar, data);

	// BG マイクロプログラムデータ 
	if (ar == C6272_REG_BG_MPDR) {
		mBg->onWriteMicroData(data);
	}

	// WriteKRAM（L/H 関係なくKRAMにアクセスする）
	if (ar == C6272_REG_KRAM_DATA) {
		u32 awr = mReg->getReg(C6272_REG_KRAM_AWR);

		// 書き込み 
		mBus->write((awr >> 31) & 0x1, awr & 0x3ffff, data);

		// 更新 
		s32 offset = ((s32)((awr >> 18) & 0x3ff) << 22) >> 22;
		s32 kaddr = (s32)(awr & 0x1ffff);
		kaddr += offset;
		kaddr &= 0x1ffff;
		mReg->setReg(C6272_REG_KRAM_AWR, (u32)((awr & ~0x1ffff) | kaddr));
	}
}
//--------------------------------------------------------------------------------------------------
// WriteRegH
// Desc		: レジスタ書き込み（上位） 
// Param	: 書き込むデータ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::WriteRegH(u16 data)
{
	u8 ar = mReg->readStatusReg() & C6272_SR_MASK_AR;
	mReg->writeRegH(ar, data);

	// WriteKRAM（L/H 関係なくKRAMにアクセスする）
	if (ar == C6272_REG_KRAM_DATA) {
		u32 awr = mReg->getReg(C6272_REG_KRAM_AWR);

		// 書き込み 
		mBus->write((awr >> 31) & 0x1, awr & 0x3ffff, data);

		// 更新 
		s32 offset = ((s32)((awr >> 18) & 0x3ff) << 22) >> 22;
		s32 kaddr = (s32)(awr & 0x1ffff);
		kaddr += offset;
		kaddr &= 0x1ffff;
		mReg->setReg(C6272_REG_KRAM_AWR, (u32)((awr & ~0x1ffff) | kaddr));
	}
}
//--------------------------------------------------------------------------------------------------
// ReadRegL
// Desc		: レジスタ読み出し（下位） 
// Param	: なし 
// Return	: データ 
//--------------------------------------------------------------------------------------------------
u16 Core::ReadRegL()
{
	u8 ar = mReg->readStatusReg() & C6272_SR_MASK_AR;

	// ReadKRAM（L/H 関係なくKRAMにアクセスする）
	if (ar == C6272_REG_KRAM_DATA) {
		u32 arr = mReg->getReg(C6272_REG_KRAM_ARR);

		// 書き込み 
		u16 kdata = mBus->read((arr >> 31) & 0x1, arr & 0x3ffff);
		mReg->writeRegL(ar, kdata);

		// 更新 
		s32 offset = ((s32)((arr >> 18) & 0x3ff) << 22) >> 22;
		s32 kaddr = (s32)(arr & 0x1ffff);
		kaddr += offset;
		kaddr &= 0x1ffff;
		mReg->setReg(C6272_REG_KRAM_ARR, (u32)((arr & ~0x1ffff) | kaddr));
	}

	return (mReg->readRegL(ar));
}
//--------------------------------------------------------------------------------------------------
// ReadRegH
// Desc		: レジスタ読み出し（上位） 
// Param	: なし 
// Return	: データ 
//--------------------------------------------------------------------------------------------------
u16 Core::ReadRegH()
{
	u8 ar = mReg->readStatusReg() & C6272_SR_MASK_AR;

	// ReadKRAM（L/H 関係なくKRAMにアクセスする）
	if (ar == C6272_REG_KRAM_DATA) {
		u32 arr = mReg->getReg(C6272_REG_KRAM_ARR);

		// 書き込み 
		u16 kdata = mBus->read((arr >> 31) & 0x1, arr & 0x3ffff);
		mReg->writeRegH(ar, kdata);

		// 更新 
		s32 offset = ((s32)((arr >> 18) & 0x3ff) << 22) >> 22;
		s32 kaddr = (s32)(arr & 0x1ffff);
		kaddr += offset;
		kaddr &= 0x1ffff;
		mReg->setReg(C6272_REG_KRAM_ARR, (u32)((arr & ~0x1ffff) | kaddr));
	}
	
	return (mReg->readRegH(ar));
}

}	// c6272
}	// c62emu
	
