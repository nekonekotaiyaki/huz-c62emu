//--------------------------------------------------------------------------------------------------
// File		: tcp_server.cpp
// Desc		: TCP の待ち受け。OS による違いは、このファイルの中だけに置く
//--------------------------------------------------------------------------------------------------
#include "tcp_server.h"
#ifdef _WIN32
#ifndef NOMINMAX
#define	NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#include <string.h>
#include <cstddef>

namespace c62emu {

#ifdef _WIN32
typedef SOCKET		OSSOCKET;
typedef int			OSSOCKLEN;
#define	OS_SEND_FLAGS	(0)
#else
typedef int			OSSOCKET;
typedef socklen_t	OSSOCKLEN;
#define	OS_SEND_FLAGS	(MSG_NOSIGNAL)		// 相手が切ったときに、シグナルで終了しないように
#endif

#define	TCP_NO_SOCKET	(-1)

//--------------------------------------------------------------------------------------------------
// IsWouldBlock
// Desc		: 直前のエラーが「今はできない（後でやり直す）」かどうか
// Param	: なし
// Return	: 後でやり直すなら true
//--------------------------------------------------------------------------------------------------
static bool IsWouldBlock()
{
#ifdef _WIN32
	return (WSAGetLastError() == WSAEWOULDBLOCK);
#else
	return ((errno == EAGAIN) || (errno == EWOULDBLOCK) || (errno == EINTR));
#endif
}
//--------------------------------------------------------------------------------------------------
// CloseSocket
// Desc		: ソケットを閉じて、なしにする
// Param	: ソケットの置き場所
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void CloseSocket(s64 *s)
{
	if (*s == TCP_NO_SOCKET) {
		return;
	}
#ifdef _WIN32
	closesocket((OSSOCKET)*s);
#else
	::close((OSSOCKET)*s);
#endif
	*s = TCP_NO_SOCKET;
}
//--------------------------------------------------------------------------------------------------
// SetNonBlocking
// Desc		: ソケットを、待たない動きにする
// Param	: ソケット
// Return	: 成功なら true
//--------------------------------------------------------------------------------------------------
static bool SetNonBlocking(s64 s)
{
#ifdef _WIN32
	u_long on = 1;
	return (ioctlsocket((OSSOCKET)s, FIONBIO, &on) == 0);
#else
	int flags = fcntl((OSSOCKET)s, F_GETFL, 0);
	return ((flags >= 0) && (fcntl((OSSOCKET)s, F_SETFL, flags | O_NONBLOCK) == 0));
#endif
}
//--------------------------------------------------------------------------------------------------
// HasUnread
// Desc		: 届いていて、まだ読んでいないデータがあるか。データは取り出さない
// Param	: ソケット（なしでもよい）
// Return	: あれば true
//--------------------------------------------------------------------------------------------------
static bool HasUnread(s64 s)
{
	char c;
	return ((s != TCP_NO_SOCKET) && (::recv((OSSOCKET)s, &c, 1, MSG_PEEK) > 0));
}
//--------------------------------------------------------------------------------------------------
// IsClosedByPeer
// Desc		: 相手が切っているか。届いているデータは、取り出さない
// Param	: ソケット（なしでもよい）
// Return	: 切っていて、読むデータも残っていなければ true
//--------------------------------------------------------------------------------------------------
static bool IsClosedByPeer(s64 s)
{
	if (s == TCP_NO_SOCKET) {
		return (false);
	}
	char c;
	int n = (int)::recv((OSSOCKET)s, &c, 1, MSG_PEEK);
	return ((n == 0) || ((n < 0) && !IsWouldBlock()));
}
//--------------------------------------------------------------------------------------------------
// TcpServer
// Desc		: コンストラクタ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
TcpServer::TcpServer()
{
	mListen = TCP_NO_SOCKET;
	mClient = TCP_NO_SOCKET;
	mPort = 0;
	mStarted = false;
}
//--------------------------------------------------------------------------------------------------
// ~TcpServer
// Desc		: デストラクタ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
TcpServer::~TcpServer()
{
	close();
}
//--------------------------------------------------------------------------------------------------
// open
// Desc		: 待ち受けを始める。127.0.0.1 だけで受けるので、ほかの PC からは、つながらない
// Param	: ポート番号。0 なら、空いている番号
// Return	: 成功なら true
//--------------------------------------------------------------------------------------------------
bool TcpServer::open(u32 port)
{
	close();
	if (port > 65535) {
		return (false);
	}
#ifdef _WIN32
	WSADATA wsa;
	if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
		return (false);
	}
#endif
	mStarted = true;

	OSSOCKET s = ::socket(AF_INET, SOCK_STREAM, 0);
	mListen = (s64)s;
	if (mListen == TCP_NO_SOCKET) {
		close();
		return (false);
	}

	// 同じ番号で、2つ目の待ち受けはさせない。Linux では、終了した直後でも、同じ番号を使えるようにする 
	int on = 1;
#ifdef _WIN32
	setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&on, sizeof(on));
#else
	setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
#endif

	sockaddr_in addr;
	memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_port = htons((u16)port);
	addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	OSSOCKLEN len = sizeof(addr);
	if ((::bind(s, (const sockaddr *)&addr, sizeof(addr)) != 0) || (::listen(s, 1) != 0) ||
		(::getsockname(s, (sockaddr *)&addr, &len) != 0) || !SetNonBlocking(mListen)) {
		close();
		return (false);
	}
	mPort = ntohs(addr.sin_port);
	return (true);
}
//--------------------------------------------------------------------------------------------------
// close
// Desc		: 接続と待ち受けを終える
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void TcpServer::close()
{
	disconnect();
	CloseSocket(&mListen);
	mPort = 0;
	if (mStarted) {
#ifdef _WIN32
		WSACleanup();
#endif
		mStarted = false;
	}
}
//--------------------------------------------------------------------------------------------------
// update
// Desc		: 接続の受け付けと、たまっている送信を進める。つながっている間に来た、別の接続は断る
// Param	: なし
// Return	: 新しい接続を受けたら true
//--------------------------------------------------------------------------------------------------
bool TcpServer::update()
{
	if (mListen == TCP_NO_SOCKET) {
		return (false);
	}
	// 相手が最後のデータを送って切り、すぐつなぎ直してくることがある。
	// 読み終わるまでは、相手が切ったかどうか分からないので、次の接続は待たせておく 
	if (HasUnread(mClient)) {
		Flush();
		return (false);
	}
	bool accepted = false;
	s64 c = (s64)::accept((OSSOCKET)mListen, nullptr, nullptr);
	if (c != TCP_NO_SOCKET) {
		// 前の相手がもう切っているのに、まだ気づいていないことがある 
		if (IsClosedByPeer(mClient)) {
			disconnect();
		}
		if ((mClient != TCP_NO_SOCKET) || !SetNonBlocking(c)) {
			CloseSocket(&c);
		}
		else {
			// 小さなデータを、まとめずにすぐ送る 
			int on = 1;
			setsockopt((OSSOCKET)c, IPPROTO_TCP, TCP_NODELAY, (const char *)&on, sizeof(on));
			mClient = c;
			accepted = true;
		}
	}
	Flush();
	return (accepted);
}
//--------------------------------------------------------------------------------------------------
// isConnected
// Desc		: つながっているか
// Param	: なし
// Return	: つながっているなら true
//--------------------------------------------------------------------------------------------------
bool TcpServer::isConnected() const
{
	return (mClient != TCP_NO_SOCKET);
}
//--------------------------------------------------------------------------------------------------
// disconnect
// Desc		: 接続を切る。待ち受けは続ける
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void TcpServer::disconnect()
{
	CloseSocket(&mClient);
	mSend.clear();
}
//--------------------------------------------------------------------------------------------------
// port
// Desc		: 待ち受けているポート番号
// Param	: なし
// Return	: 番号。待ち受けていなければ 0
//--------------------------------------------------------------------------------------------------
u32 TcpServer::port() const
{
	return (mPort);
}
//--------------------------------------------------------------------------------------------------
// send
// Desc		: 送る。すぐに送れない分は、ためておいて、update() で送る
// Param	: データ
//			: バイト数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void TcpServer::send(const u8 *data, u32 size)
{
	if (mClient == TCP_NO_SOCKET) {
		return;
	}
	mSend.insert(mSend.end(), data, data + size);
	Flush();
}
//--------------------------------------------------------------------------------------------------
// sendCount
// Desc		: まだ送っていないバイト数
// Param	: なし
// Return	: バイト数
//--------------------------------------------------------------------------------------------------
u32 TcpServer::sendCount() const
{
	return ((u32)mSend.size());
}
//--------------------------------------------------------------------------------------------------
// recv
// Desc		: 届いている分だけ受け取る。相手が切っていたら、接続を閉じる
// Param	: 格納先
//			: 格納先の大きさ
// Return	: 受け取ったバイト数
//--------------------------------------------------------------------------------------------------
u32 TcpServer::recv(u8 *data, u32 size)
{
	if ((mClient == TCP_NO_SOCKET) || (size == 0)) {
		return (0);
	}
	int n = (int)::recv((OSSOCKET)mClient, (char *)data, (int)size, 0);
	if (n > 0) {
		return ((u32)n);
	}
	if ((n == 0) || !IsWouldBlock()) {
		disconnect();
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// Flush
// Desc		: たまっている送信を、送れるだけ送る
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void TcpServer::Flush()
{
	size_t pos = 0;
	while ((mClient != TCP_NO_SOCKET) && (pos < mSend.size())) {
		size_t rest = mSend.size() - pos;
		int size = (rest > 65536) ? 65536 : (int)rest;
		int n = (int)::send((OSSOCKET)mClient, (const char *)mSend.data() + pos, size, OS_SEND_FLAGS);
		if (n > 0) {
			pos += (size_t)n;
			continue;
		}
		if (!IsWouldBlock()) {
			disconnect();
			return;
		}
		break;
	}
	mSend.erase(mSend.begin(), mSend.begin() + (std::ptrdiff_t)pos);
}

}	// c62emu
