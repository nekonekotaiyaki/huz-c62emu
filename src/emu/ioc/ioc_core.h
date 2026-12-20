//--------------------------------------------------------------------------------------------------
// File		: ioc_core.h
// Desc		: IOC（ゲートアレイのオンボードレジスタ）
//			: 拡張バスリセット、HuC6270 の AR 保持（7AR）、バックアップメモリ許可、GA のバージョン、
//			: リフレッシュ・マスク、I/O ウェイト数、K-PORT クロック。
//			: 値を持って、読み書きできるだけ。ほかの機器の動きは、持ち主（Machine など）が getter で読んで決める
//
// 【資料にない、または推測で決めた点（CAUTION の一覧）】
//   - 7AR_A/B は、バスが HuC6270 の AR への書き込みを ISupArWatch で知らせる。保持するのは、書かれた16ビットそのまま
//     （マニュアルは「最後に書き込まれた内容」とだけ書く）。リセットで0にする（資料にない）。書いても無視
//   - VERSION は 0001（実機で読んだ値）。書いても無視
//   - REFMASK、WAIT は、読み書きできる16ビットのラッチ。KCS は bit0 だけ（0=1/128、1=1/256。SYSBOARD.H）
//     いずれも、使うビット数は資料にない。リセット値は0。実機（FXDB 起動後）で、どれも 0000 だった
//     ので、電源投入直後の値かどうかは分からない
//   - WAIT は、値を持つだけで、バスのウェイトには反映しない。REFMASK も、リフレッシュはモデル化していない。
//     KCS も K-PORT の転送時間（モデル化していない）に反映しない
//   - 拡張バスリセットは、bit0 だけ。リセット後は0（実機で 0000）
//   - バックアップの許可は、bit0（内蔵）、bit1（外付）。リセット後は0（資料）。バックアップメモリの機器は、まだない
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IOC_CORE_H__
#define	__C62EMU_IOC_CORE_H__

#include "common/types.h"
#include "interface/idevice.h"
#include "interface/iregport.h"
#include "interface/isuparwatch.h"
#include "ioc_reg.h"

namespace c62emu {
namespace ioc {

class Core : public IDevice, public IRegPort, public ISupArWatch {
public:
	Core();
	virtual ~Core();

	// IDevice
	virtual void reset() override;
	virtual void process() override { }

	// IRegPort
	virtual u16 readReg(u32 no) override;
	virtual void writeReg(u32 no, u16 data) override;

	// ISupArWatch
	virtual void onArWrite(u32 unit, u16 data) override;

	// 拡張バスのリセット信号が有効か
	bool isExtReset() const;
	// 内蔵バックアップメモリ、外付バックアップメモリのアクセスが許可されているか
	bool isBackupBramEnabled() const;
	bool isBackupCardEnabled() const;
	// K-PORT クロックが 1/256 か（false は 1/128）
	bool isKportClock256() const;
	// 値を持っているだけのレジスタ
	u16 refMask() const;
	u16 ioWait() const;

private:
	u16	mAr[IOC_7AR_COUNT];
	u16	mReset;
	u16	mBkup;
	u16	mRefMask;
	u16	mWait;
	u16	mKcs;
};

}	// ioc
}	// c62emu

#endif	// __C62EMU_IOC_CORE_H__
