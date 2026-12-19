//--------------------------------------------------------------------------------------------------
// File		: kport_core.h
// Desc		: K-PORT（キーパッドインターフェース）
//			: ポートは2つ（#0、#1）。コントロールレジスタに転送要求（TRG）を書くと、パッドのデータを
//			: 32ビットで読み込む。終了すると END が立ち、K-PORT 転送終了割り込み（INTKP）が出る。
//			: データレジスタ（DL）を読むと、END と割り込みがクリアされる
//			: つなぐ装置は、標準パッド、マウス、マルチタップ（口ごとに、パッドかマウスを6個まで）。
//			: ポートごとに setDevice()、setMultitap() で決める
//
// 【資料にない、または推測で決めた点（CAUTION の一覧）】
//   - 転送時間は資料にない。TRG を書いた時点で転送が終わるものとする（TRG は読むと常に0、END は1）
//   - 割り込み線（INTKP）は、2つのポートで共有する。どちらかの END が立っている間、出す
//   - DH を読んでも、END と割り込みはクリアしない（資料は DL を読んだときだけ）
//   - IOS=0（出力）の転送は、データレジスタの値をどこにも出さない（END を立てるだけ）
//   - IOS=1（入力）の転送で、IInput がないとき、または装置が NONE のとき（タップの口が空のときも）は、データは0
//   - パッドのデータで「不定」とされたビット（D13、D15、D27〜D16）は0。ボタンは、押されていると1
//   - コントロールレジスタは、END が1の間は書けない（資料の「TRG と END がどちらも0のときだけ」。TRG は常に0）
//   - 転送要求（TRG）なしの CR 書き込みでも、IOS、MOD は保持する
//   - ソフトリセット（Select + Run）は K-PORT の機能ではない。ライブラリ（V93.H の reset_check）が、
//     パッドのデータを読んでソフトウェアで検出している
//   - リセットでは、IOS、MOD、END、データを0にする
//   - レジスタは16ビット幅（32ビットのアクセスはバスが16ビット2回に分ける）
//   - 装置は、IInput の定義の番号（パッドは padId、マウスは mouseId）で指す。初期値は、両ポートとも NONE
//   - マウスの移動量は、IInput::getMouseDelta()（前回からの合計）。転送のたびに取り、IInput 側で0に戻る
//     （資料はマウスの内部カウンタの範囲だけで、読み出しでクリアするかを書いていない）。X は右が+、Y は下が+。
//     データは -127〜+127 に張り付かせる。D27〜D18 は不定なので 0
//   - マルチタップ: MOD=1（クリア付き）の転送で0番目の口から。MOD=0 の転送は次の口。count 個ぶん読んだ次の転送は、
//     シグネチャ（$E0000000）。そのあとも MOD=0 の間はシグネチャのまま。リセット直後に MOD=0 で始めたときは
//     2台目から読むことになる（ソフトは先頭でクリアする決まり）
//   - 口の数は1〜6に丸める（資料はコネクタ数2〜5のタップに適用するとだけ書いている。6は、パッドの定義が
//     口ごとに6個（pad00〜pad05）あることから）。口にマウスをつなぐ場合のデータは、マウスのデータそのまま
//     （タップがマウスを通すかは資料にない）
//   - setDevice() は、リセットでは戻らない（装置の接続は、リセットと関係ない）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_KPORT_CORE_H__
#define	__C62EMU_KPORT_CORE_H__

#include "common/types.h"
#include "interface/idevice.h"
#include "interface/iregport.h"
#include "interface/iirqline.h"
#include "interface/iinput.h"
#include "kport_reg.h"

namespace c62emu {
namespace kport {

class Core : public IDevice, public IRegPort {
public:
	// 入力の取得先（破棄しない）。nullptr なら、パッドは何もつながっていない
	Core(IInput *input);
	virtual ~Core();

	// IDevice
	virtual void reset() override;
	virtual void process() override { }

	// IRegPort。番号は KPORT_REG_*（ポート #0 が 0〜2、#1 が 3〜5）
	virtual u16 readReg(u32 no) override;
	virtual void writeReg(u32 no, u16 data) override;

	// ポートにつなぐ装置（パッド、マウス、なし）。port は 0 か 1。id は、IInput に渡す定義の番号
	// （パッドは padId、マウスは mouseId）。MULTITAP や範囲外のポートは、何もしない。
	// マルチタップの位置は先頭に戻る
	void setDevice(u32 port, KportDevice dev, u32 id);

	// ポートにつなぐマルチタップ。list は口の0番目から count 個ぶんの装置（NONE は空の口）。
	// count は 1〜KPORT_TAP_MAX に丸める。list は、呼んだあとに使わない（コピーする）。
	// 範囲外のポートや、list が nullptr のときは、何もしない。マルチタップの位置は先頭に戻る
	void setMultitap(u32 port, const KPORTDEV *list, u32 count);

	// 割り込み要求線（INTKP）。割り込みコントローラの INTKP（ITC_LINE_KPORT）に当たる。
	// つなぐ先は知らない。nullptr で外す。出力は、どちらかのポートの END が1のとき真
	void setIrqLine(IIrqLine *irq);

private:
	struct PORT {
		bool	ios;
		bool	mod;
		bool	end;
		u32		data;	// 32ビットのデータ
		KportDevice	dev;
		KPORTDEV	unit;		// dev が PAD、MOUSE のときの装置
		KPORTDEV	tap[KPORT_TAP_MAX];	// dev が MULTITAP のときの、口ごとの装置
		u32	taps;		// 口の数
		u32	tapIndex;	// マルチタップで、次に読む口（taps になるとシグネチャ）
	};

	bool isIrqAsserted();
	void UpdateIrq();
	void Transfer(u32 port);
	u32 ReadDevice(u32 port);
	u32 ReadUnit(const KPORTDEV *unit);
	u32 ReadPad(u32 padId);
	u32 ReadMouse(u32 mouseId);
	u32 ReadTap(u32 port);

	IInput		*mInput;
	PORT		mPort[KPORT_PORT_COUNT];
	IIrqLine	*mIrq;
	bool		mIrqOut;
};

}	// kport
}	// c62emu

#endif	// __C62EMU_KPORT_CORE_H__
