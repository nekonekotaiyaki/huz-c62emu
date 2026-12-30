//--------------------------------------------------------------------------------------------------
// File		: pio_host.h
// Desc		: PIO の向こう側にいる、ホストの役。ボード上のプログラムのリクエストに答える 
//
// 当時は、FXDB がデバッガと、バックアップメモリの代わりの、両方をしていた。ここでは、 
//   - デバッガ（huzdb）がいなければ、全部のリクエストに、ここで答える 
//   - デバッガがいて、プログラムが動いている間は、バックアップメモリへのものだけ、ここで答えて、残りはデバッガに渡す 
//   - プログラムが止まっている間は、何が流れているか分からないので、そのままデバッガに渡す 
// 答えは、ボードがレジスタに書いた、その場で返す（フレームの区切りを待つと、保存に時間がかかる） 
//
// リクエストの番号と形は、huz-c62env の docs/rom-design.md。ファイル番号の 0 が内蔵、1 がカードで、 
// ふつうの読み、書き、位置の移動のリクエストで来る 
// 【CAUTION】 
//   - デバッガがいないとき、プログラムが表示した文字は捨てる。ファイルは、開けないと答える。文字の入力には 0 を返す 
//   - エラー情報（0x89）は、ここで答えたリクエストの分も、デバッガに聞く。バックアップメモリの失敗は、反映されない 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_PIO_HOST_H__
#define	__C62EMU_PIO_HOST_H__

#include "common/types.h"
#include "interface/ibackupmedia.h"
#include "interface/ipio.h"
#include "emu/pio/pio_stream.h"
#include <deque>
#include <vector>

#define	PIO_HOST_BACKUP_COUNT	(2)

namespace c62emu {

class PioHost : public IPioStreamListener {
public:
	// 破棄しちゃダメ。これより先に破棄しないこと 
	PioHost(IPioHost *host);
	virtual ~PioHost();

	// バックアップメモリをつなぐ（破棄しない）。no は 0 が内蔵、1 がカード。nullptr なら、なし 
	void setBackup(u32 no, IBackupMedia *media);

	// フレームごとに呼ぶ 
	void update();

	// ここから下は、デバッガの待ち受けが使う 
	void attach();					// デバッガがつながった 
	void detach();					// デバッガが切れた 
	void startProgram();			// 次に送るもので、プログラムが動き始める 
	void send(const u8 *data, u32 size);
	u32 recv(u8 *data, u32 size);	// デバッガに渡す分を取り出す 
	void breakProgram();
	u32 sendCount() const;

	// IPioStreamListener 
	virtual void onStreamRecv() override;
	virtual void onStreamReset() override;

private:
	void Process();
	u32 RequestSize() const;
	bool IsBackupRequest() const;
	void Answer();
	void AnswerRead();
	void AnswerWrite();
	void AnswerSeek();
	IBackupMedia *Backup() const;
	u32 Word(u32 pos) const;
	void SendWord(u32 value);

	pio::Stream		mStream;
	IBackupMedia	*mBackup[PIO_HOST_BACKUP_COUNT];
	u32				mPos[PIO_HOST_BACKUP_COUNT];
	bool			mAttached;		// デバッガがいる 
	bool			mRunning;		// デバッガがいて、プログラムが動いている 
	bool			mSynced;		// リクエストの切れ目が分かっている（デバッガがいないとき） 
	bool			mDropped;		// 前の update() のあとに、捨てたものがある 
	std::vector<u8>	mRequest;		// そろうのを待っているリクエスト 
	std::deque<u8>	mOut;			// デバッガに渡す分 
};

}	// c62emu

#endif	// __C62EMU_PIO_HOST_H__
