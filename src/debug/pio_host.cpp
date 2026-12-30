//--------------------------------------------------------------------------------------------------
// File		: pio_host.cpp
// Desc		: PIO の向こう側にいる、ホストの役 
//--------------------------------------------------------------------------------------------------
#include "pio_host.h"

// リクエスト。これより小さい番号は、止まった理由 
#define	REQUEST_FIRST		(0x80)
#define	REQUEST_PUTSTR		(0x80)
#define	REQUEST_PUTCHAR		(0x81)
#define	REQUEST_GETCHAR		(0x82)
#define	REQUEST_FOPEN		(0x83)
#define	REQUEST_FCLOSE		(0x84)
#define	REQUEST_FREAD		(0x85)
#define	REQUEST_FWRITE		(0x86)
#define	REQUEST_FSEEK		(0x87)
#define	REQUEST_GETERROR	(0x89)

#define	REQUEST_DATA_MAX	(16 * 1024 * 1024)	// 1つのリクエストの長さの上限。超えたら、切れ目を間違えたとみなす 
#define	OUT_MAX				(256 * 1024)		// デバッガに渡す分を、ためる量の目安 

#define	RESULT_FAIL			(0xFFFFFFFF)
#define	ERROR_NOT_FOUND		(0x02)				// PIOLIB.TXT 2.11 

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// PioHost
// Desc		: コンストラクタ 
// Param	: PIO のホスト側の口（破棄しない） 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
PioHost::PioHost(IPioHost *host) : mStream(host)
{
	for (u32 i = 0; i < PIO_HOST_BACKUP_COUNT; i++) {
		mBackup[i] = nullptr;
		mPos[i] = 0;
	}
	mAttached = false;
	mRunning = false;
	mSynced = true;
	mDropped = false;
	mStream.setListener(this);
}
//--------------------------------------------------------------------------------------------------
// ~PioHost
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
PioHost::~PioHost()
{
	mStream.setListener(nullptr);
}
//--------------------------------------------------------------------------------------------------
// setBackup
// Desc		: バックアップメモリをつなぐ 
// Param	: 番号（0 が内蔵、1 がカード） 
//			: 中身（破棄しない）。nullptr なら、なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PioHost::setBackup(u32 no, IBackupMedia *media)
{
	mBackup[no] = media;
	mPos[no] = 0;
}
//--------------------------------------------------------------------------------------------------
// update
// Desc		: デバッガが切れたあと、流れが止まったら、次に来るものをリクエストの先頭とみなす 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PioHost::update()
{
	if (!mAttached && !mSynced && !mDropped) {
		mSynced = true;
	}
	mDropped = false;
}
//--------------------------------------------------------------------------------------------------
// attach
// Desc		: デバッガがつながった。途中のリクエストがあれば、答え終わってから、デバッガに渡し始める 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PioHost::attach()
{
	mAttached = true;
	mRunning = false;
	mOut.clear();
}
//--------------------------------------------------------------------------------------------------
// detach
// Desc		: デバッガが切れた。プログラムが動いている間なら、切れ目が分かるので、すぐに引き継ぐ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PioHost::detach()
{
	mSynced = mRunning || !mRequest.empty();
	mDropped = !mSynced;
	mAttached = false;
	mRunning = false;
	mOut.clear();
	Process();
}
//--------------------------------------------------------------------------------------------------
// startProgram
// Desc		: 次に送るもので、プログラムが動き始める。ボードから次に来るのは、リクエストか、止まった理由 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PioHost::startProgram()
{
	if (mAttached) {
		mRunning = true;
		Process();
	}
}
//--------------------------------------------------------------------------------------------------
// send
// Desc		: ボードへ送る。ためるだけで、待たない 
// Param	: データ 
//			: バイト数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PioHost::send(const u8 *data, u32 size)
{
	mStream.send(data, size);
}
//--------------------------------------------------------------------------------------------------
// recv
// Desc		: デバッガに渡す分を取り出す 
// Param	: 格納先 
//			: 格納先の大きさ 
// Return	: 取り出したバイト数 
//--------------------------------------------------------------------------------------------------
u32 PioHost::recv(u8 *data, u32 size)
{
	u32 n = 0;
	Process();
	while ((n < size) && !mOut.empty()) {
		data[n++] = mOut.front();
		mOut.pop_front();
	}
	return (n);
}
//--------------------------------------------------------------------------------------------------
// breakProgram
// Desc		: ボード上のプログラムを止める 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PioHost::breakProgram()
{
	mStream.breakProgram();
}
//--------------------------------------------------------------------------------------------------
// sendCount
// Desc		: まだボードに渡していないバイト数 
// Param	: なし 
// Return	: バイト数 
//--------------------------------------------------------------------------------------------------
u32 PioHost::sendCount() const
{
	return (mStream.sendCount());
}
//--------------------------------------------------------------------------------------------------
// onStreamRecv
// Desc		: ボードからデータが来た 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PioHost::onStreamRecv()
{
	Process();
}
//--------------------------------------------------------------------------------------------------
// onStreamReset
// Desc		: ボードがリセットされた 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PioHost::onStreamReset()
{
	mRequest.clear();
	mOut.clear();
	mRunning = false;
	mSynced = true;
	mDropped = false;
	for (u32 i = 0; i < PIO_HOST_BACKUP_COUNT; i++) {
		mPos[i] = 0;
	}
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// Process
// Desc		: 来ている分を、答えるか、デバッガに渡すか、捨てる。デバッガに渡す分がたまっている間は、取らずにボードを待たせる 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PioHost::Process()
{
	u8 b;
	while ((mOut.size() < OUT_MAX) && (mStream.recv(&b, 1) != 0)) {

		// 止まっている間は、そのまま渡す 
		if (mAttached && !mRunning && mRequest.empty()) {
			mOut.push_back(b);
			continue;
		}
		if (!mAttached && !mSynced) {
			mDropped = true;
			continue;
		}

		// 止まった理由 
		if (mRequest.empty() && (b < REQUEST_FIRST)) {
			if (mAttached) {
				mOut.push_back(b);
				mRunning = false;
			}
			continue;
		}

		mRequest.push_back(b);
		u32 size = RequestSize();
		if (size > REQUEST_DATA_MAX) {
			mRequest.clear();
			mSynced = false;
			mDropped = true;
			continue;
		}
		if (mRequest.size() < size) {
			continue;
		}
		if (mRunning && !IsBackupRequest()) {
			mOut.insert(mOut.end(), mRequest.begin(), mRequest.end());
		}
		else {
			Answer();
		}
		mRequest.clear();
	}
}
//--------------------------------------------------------------------------------------------------
// RequestSize
// Desc		: 今までに来た分から分かる、リクエストの長さ。長さの欄が来るまでは、欄の終わりまで 
// Param	: なし 
// Return	: バイト数。長すぎれば、REQUEST_DATA_MAX より大きい値 
//--------------------------------------------------------------------------------------------------
u32 PioHost::RequestSize() const
{
	u32 have = (u32)mRequest.size();
	switch (mRequest[0]) {
	case REQUEST_PUTCHAR:
	case REQUEST_FCLOSE:
		return (2);
	case REQUEST_FREAD:
		if ((have >= 6) && (Word(2) > REQUEST_DATA_MAX)) {
			return (RESULT_FAIL);
		}
		return (6);
	case REQUEST_FSEEK:
		return (7);
	case REQUEST_FWRITE:
		if (have < 6) {
			return (6);
		}
		return ((Word(2) > REQUEST_DATA_MAX - 6) ? RESULT_FAIL : (6 + Word(2)));
	case REQUEST_PUTSTR:
		if (have < 5) {
			return (5);
		}
		return ((Word(1) > REQUEST_DATA_MAX - 5) ? RESULT_FAIL : (5 + Word(1)));
	case REQUEST_FOPEN: {
		if (have < 5) {
			return (5);
		}
		if (Word(1) > REQUEST_DATA_MAX / 2) {
			return (RESULT_FAIL);
		}
		u32 second = 5 + Word(1);
		if (have < second + 4) {
			return (second + 4);
		}
		return ((Word(second) > REQUEST_DATA_MAX / 2 - 9) ? RESULT_FAIL : (second + 4 + Word(second)));
	}
	default:
		break;
	}
	return (1);
}
//--------------------------------------------------------------------------------------------------
// IsBackupRequest
// Desc		: バックアップメモリへのリクエストか 
// Param	: なし 
// Return	: そうなら true 
//--------------------------------------------------------------------------------------------------
bool PioHost::IsBackupRequest() const
{
	return ((mRequest[0] >= REQUEST_FREAD) && (mRequest[0] <= REQUEST_FSEEK) && (mRequest[1] < PIO_HOST_BACKUP_COUNT));
}
//--------------------------------------------------------------------------------------------------
// Answer
// Desc		: そろったリクエストに答える 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PioHost::Answer()
{
	static const u8 noChar = 0x00;
	static const u8 noFile = 0xFF;
	switch (mRequest[0]) {
	case REQUEST_GETCHAR:
		mStream.send(&noChar, 1);
		break;
	case REQUEST_FOPEN:
		mStream.send(&noFile, 1);
		break;
	case REQUEST_FREAD:
		AnswerRead();
		break;
	case REQUEST_FWRITE:
		AnswerWrite();
		break;
	case REQUEST_FSEEK:
		AnswerSeek();
		break;
	case REQUEST_GETERROR:
		SendWord(ERROR_NOT_FOUND);
		break;
	default:
		break;
	}
}
//--------------------------------------------------------------------------------------------------
// AnswerRead
// Desc		: 読む。足りない分は 0 で埋めて、頼まれた長さを必ず返す 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PioHost::AnswerRead()
{
	IBackupMedia *media = Backup();
	u32 size = Word(2);
	u32 result = RESULT_FAIL;
	std::vector<u8> data(size, 0);
	if (media != nullptr) {
		u32 *pos = &mPos[mRequest[1]];
		u32 rest = media->size() - *pos;
		result = (size < rest) ? size : rest;
		media->read(*pos, data.data(), result);
		*pos += result;
	}
	mStream.send(data.data(), size);
	SendWord(result);
}
//--------------------------------------------------------------------------------------------------
// AnswerWrite
// Desc		: 書く。大きさは変えられないので、終わりより後ろには書かない 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PioHost::AnswerWrite()
{
	IBackupMedia *media = Backup();
	u32 size = Word(2);
	u32 result = RESULT_FAIL;
	if (media != nullptr) {
		u32 *pos = &mPos[mRequest[1]];
		u32 rest = media->size() - *pos;
		size = (size < rest) ? size : rest;
		if (media->write(*pos, mRequest.data() + 6, size)) {
			result = size;
			*pos += size;
		}
	}
	SendWord(result);
}
//--------------------------------------------------------------------------------------------------
// AnswerSeek
// Desc		: 読み書きの位置を動かす 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PioHost::AnswerSeek()
{
	IBackupMedia *media = Backup();
	u32 result = RESULT_FAIL;
	if (media != nullptr) {
		u32 *pos = &mPos[mRequest[1]];
		u32 from = mRequest[6];		// 0: 先頭、1: 今の位置、2: 終わり 
		s64 target = (s64)(s32)Word(2) + ((from == 0) ? 0 : ((from == 1) ? *pos : media->size()));
		if ((from <= 2) && (target >= 0) && (target <= (s64)media->size())) {
			*pos = (u32)target;
			result = *pos;
		}
	}
	SendWord(result);
}
//--------------------------------------------------------------------------------------------------
// Backup
// Desc		: リクエストのファイル番号の、バックアップメモリ 
// Param	: なし 
// Return	: 中身。なければ nullptr 
//--------------------------------------------------------------------------------------------------
IBackupMedia *PioHost::Backup() const
{
	return ((mRequest[1] < PIO_HOST_BACKUP_COUNT) ? mBackup[mRequest[1]] : nullptr);
}
//--------------------------------------------------------------------------------------------------
// Word
// Desc		: リクエストの中の、4バイトの値（下位が先） 
// Param	: 位置 
// Return	: 値 
//--------------------------------------------------------------------------------------------------
u32 PioHost::Word(u32 pos) const
{
	const u8 *p = mRequest.data() + pos;
	return ((u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24));
}
//--------------------------------------------------------------------------------------------------
// SendWord
// Desc		: 4バイトの値を返す（下位が先） 
// Param	: 値 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PioHost::SendWord(u32 value)
{
	u8 b[4] = { (u8)value, (u8)(value >> 8), (u8)(value >> 16), (u8)(value >> 24) };
	mStream.send(b, sizeof(b));
}

}	// c62emu
