//--------------------------------------------------------------------------------------------------
// File		: tcp_server.h
// Desc		: TCP の待ち受け（Windows、Linux 共通）。
//			: 自分の PC の中（127.0.0.1）からの接続を、1つだけ受ける
//			: どの関数も待たない。update() を定期的に呼んで進める
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_TCP_SERVER_H__
#define	__C62EMU_TCP_SERVER_H__

#include "common/types.h"
#include <vector>

namespace c62emu {

class TcpServer {
public:
	TcpServer();
	virtual ~TcpServer();

	// 待ち受けを始める。port が 0 なら、空いている番号を使う（port() で分かる）
	bool open(u32 port);
	void close();

	// 接続の受け付けと、たまっている送信を進める。新しい接続を受けたら true
	bool update();

	bool isConnected() const;
	void disconnect();
	u32 port() const;

	// 送る（送りきれない分はためる）。たまっているバイト数は sendCount()
	void send(const u8 *data, u32 size);
	u32 sendCount() const;

	// 届いている分だけ受け取る。取り出したバイト数を返す（なければ 0）。相手が切ったら、接続を閉じる
	u32 recv(u8 *data, u32 size);

private:
	// コピー禁止 
	TcpServer(const TcpServer &);
	TcpServer &operator=(const TcpServer &);

	void Flush();

	// ソケット。OS の型をヘッダーに出さないため、整数で持つ（-1 は、なし） 
	s64				mListen;
	s64				mClient;
	u32				mPort;
	bool			mStarted;	// OS の通信機能を使い始めたか（Windows だけで意味がある）
	std::vector<u8>	mSend;
};

}	// c62emu

#endif	// __C62EMU_TCP_SERVER_H__
