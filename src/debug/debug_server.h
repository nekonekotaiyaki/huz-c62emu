//--------------------------------------------------------------------------------------------------
// File		: debug_server.h
// Desc		: デバッガ（huzdb など）からの接続を受けて、PIO につなぐ。ボードとのやり取りは、PioHost を通す
//
// 使い方: フレームごとに update() を呼ぶ。true が返ったら、マシンをリセットして、onReset() を呼ぶ
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_DEBUG_SERVER_H__
#define	__C62EMU_DEBUG_SERVER_H__

#include "common/types.h"
#include "platform/net/tcp_server.h"
#include "pio_host.h"
#include <vector>

namespace c62emu {

class DebugServer {
public:
	// 破棄しちゃダメ。これより先に破棄しないこと 
	DebugServer(PioHost *host);
	virtual ~DebugServer();

	// 待ち受けを始める。port が 0 なら、空いている番号を使う
	bool open(u32 port);

	// 通信を進める。リセットの要求が来ていたら true（リセットして、onReset() を呼ぶまで、続きは処理しない）
	bool update();

	// マシンのリセットが終わった
	void onReset();

	bool isConnected() const;
	u32 port() const;

private:
	void SendPacket(u32 type, const u8 *data, u32 size);
	void Receive();
	void Parse();
	void SendPioData();

	TcpServer		mServer;
	PioHost			*mHost;
	std::vector<u8>	mRecv;			// 届いて、まだ解釈していないもの
	bool			mAttached;		// PioHost に、デバッガがいると伝えてある
	bool			mResetRequest;	// リセットの要求を受けて、終わるのを待っている
};

}	// c62emu

#endif	// __C62EMU_DEBUG_SERVER_H__
