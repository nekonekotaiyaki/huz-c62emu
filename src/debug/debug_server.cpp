//--------------------------------------------------------------------------------------------------
// File		: debug_server.cpp
// Desc		: デバッガからの接続を受けて、PIO につなぐ
//--------------------------------------------------------------------------------------------------
#include "debug_server.h"
#include "debug_protocol.h"
#include <string.h>
#include <cstddef>

// 1回の update() で受け取る量の上限。送りきれずにたまる量も、これくらいに抑える 
#define	DEBUG_TRANSFER_MAX	(256 * 1024)

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// DebugServer
// Desc		: コンストラクタ
// Param	: ホストの役（破棄しない）
// Return	: なし
//--------------------------------------------------------------------------------------------------
DebugServer::DebugServer(PioHost *host)
{
	// 破棄しちゃダメ 
	mHost = host;
	
	mAttached = false;
	mResetRequest = false;
}
//--------------------------------------------------------------------------------------------------
// ~DebugServer
// Desc		: デストラクタ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
DebugServer::~DebugServer()
{
	if (mAttached) {
		mHost->detach();
	}
}
//--------------------------------------------------------------------------------------------------
// open
// Desc		: 待ち受けを始める
// Param	: ポート番号。0 なら、空いている番号
// Return	: 成功なら true
//--------------------------------------------------------------------------------------------------
bool DebugServer::open(u32 port)
{
	return (mServer.open(port));
}
//--------------------------------------------------------------------------------------------------
// update
// Desc		: 通信を進める。待たない
// Param	: なし
// Return	: リセットの要求が来ていたら true
//--------------------------------------------------------------------------------------------------
bool DebugServer::update()
{
	if (mServer.update()) {
		// 新しい接続。前の接続の残りは捨てて、名乗る 
		mHost->attach();
		mAttached = true;
		mRecv.clear();
		mResetRequest = false;
		u8 hello[sizeof(DEBUG_HELLO_TEXT)];
		memcpy(hello, DEBUG_HELLO_TEXT, sizeof(DEBUG_HELLO_TEXT) - 1);
		hello[sizeof(DEBUG_HELLO_TEXT) - 1] = DEBUG_VERSION;
		SendPacket(DEBUG_MSG_HELLO, hello, sizeof(hello));
	}
	if (!mServer.isConnected()) {
		if (mAttached) {
			mHost->detach();
			mAttached = false;
		}
		return (false);
	}
	if (!mResetRequest) {
		Receive();
		Parse();
	}
	SendPioData();
	return (mResetRequest && mServer.isConnected());
}
//--------------------------------------------------------------------------------------------------
// onReset
// Desc		: マシンのリセットが終わったことを、デバッガに知らせる。要求の後ろに届いていた分も、次の update() から処理する
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void DebugServer::onReset()
{
	mResetRequest = false;
	SendPacket(DEBUG_MSG_RESET, nullptr, 0);
}
//--------------------------------------------------------------------------------------------------
// isConnected
// Desc		: デバッガがつながっているか
// Param	: なし
// Return	: つながっているなら true
//--------------------------------------------------------------------------------------------------
bool DebugServer::isConnected() const
{
	return (mServer.isConnected());
}
//--------------------------------------------------------------------------------------------------
// port
// Desc		: 待ち受けているポート番号
// Param	: なし
// Return	: 番号。待ち受けていなければ 0
//--------------------------------------------------------------------------------------------------
u32 DebugServer::port() const
{
	return (mServer.port());
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// SendPacket
// Desc		: デバッガへ、1つ送る
// Param	: 種類（DEBUG_MSG_*）
//			: 中身。なければ nullptr
//			: 中身のバイト数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void DebugServer::SendPacket(u32 type, const u8 *data, u32 size)
{
	// 1回で送る。分けると、相手には別々に届くことがある 
	std::vector<u8> b(DEBUG_HEADER_SIZE + (size_t)size);
	b[0] = (u8)type;
	b[1] = (u8)size;
	b[2] = (u8)(size >> 8);
	b[3] = (u8)(size >> 16);
	b[4] = (u8)(size >> 24);
	if (size != 0) {
		memcpy(b.data() + DEBUG_HEADER_SIZE, data, size);
	}
	mServer.send(b.data(), (u32)b.size());
}
//--------------------------------------------------------------------------------------------------
// Receive
// Desc		: 届いている分を受け取る。ボードに渡していない分が多いときは、受け取らずに待たせる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void DebugServer::Receive()
{
	u8 buf[4096];
	while ((mRecv.size() < DEBUG_TRANSFER_MAX) && (mHost->sendCount() < DEBUG_TRANSFER_MAX)) {
		u32 n = mServer.recv(buf, sizeof(buf));
		if (n == 0) {
			break;
		}
		mRecv.insert(mRecv.end(), buf, buf + n);
	}
}
//--------------------------------------------------------------------------------------------------
// Parse
// Desc		: 届いたものを、そろっている分だけ処理する。リセットの要求が来たら、そこで止める。
//			: 知らない種類や、長すぎるものが来たら、相手が違うとみなして切る
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void DebugServer::Parse()
{
	size_t pos = 0;
	while (!mResetRequest && (mRecv.size() - pos >= DEBUG_HEADER_SIZE)) {
		const u8 *p = mRecv.data() + pos;
		u32 size = (u32)p[1] | ((u32)p[2] << 8) | ((u32)p[3] << 16) | ((u32)p[4] << 24);
		bool ok = (p[0] == DEBUG_MSG_DATA) ? (size <= DEBUG_PAYLOAD_MAX) :
			(((p[0] == DEBUG_MSG_BREAK) || (p[0] == DEBUG_MSG_RESET) || (p[0] == DEBUG_MSG_RUN)) && (size == 0));
		if (!ok) {
			mServer.disconnect();
			mRecv.clear();
			return;
		}
		if (mRecv.size() - pos < (size_t)DEBUG_HEADER_SIZE + size) {
			break;
		}
		switch (p[0]) {
		case DEBUG_MSG_DATA:
			mHost->send(p + DEBUG_HEADER_SIZE, size);
			break;
		case DEBUG_MSG_BREAK:
			mHost->breakProgram();
			break;
		case DEBUG_MSG_RUN:
			mHost->startProgram();
			break;
		default:
			mResetRequest = true;
			break;
		}
		pos += (size_t)DEBUG_HEADER_SIZE + size;
	}
	mRecv.erase(mRecv.begin(), mRecv.begin() + (std::ptrdiff_t)pos);
}
//--------------------------------------------------------------------------------------------------
// SendPioData
// Desc		: ボードから来た分を、デバッガへ送る。送りきれずにたまっているときは、ボードを待たせる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void DebugServer::SendPioData()
{
	u8 buf[4096];
	while (mServer.isConnected() && (mServer.sendCount() < DEBUG_TRANSFER_MAX)) {
		u32 n = mHost->recv(buf, sizeof(buf));
		if (n == 0) {
			break;
		}
		SendPacket(DEBUG_MSG_DATA, buf, n);
	}
}

}	// c62emu
