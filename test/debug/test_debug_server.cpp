//--------------------------------------------------------------------------------------------------
// File		: test_debug_server.cpp
// Desc		: デバッガの待ち受けの単体テスト。本物の TCP（127.0.0.1）でつなぐ
//--------------------------------------------------------------------------------------------------
#include "debug/debug_protocol.h"
#include "debug/debug_server.h"
#include "emu/pio/pio_core.h"
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#endif
#include <stdio.h>
#include <string.h>
#include <vector>

using namespace c62emu;

static int gFail = 0, gCount = 0;
#define CHECK(cond) do { gCount++; if (!(cond)) { gFail++; printf("  NG %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { gCount++; u32 _a = (u32)(a), _b = (u32)(b); \
	if (_a != _b) { gFail++; printf("  NG %s:%d  %s = %08X, expected %08X\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

// ボードの待機中の制御レジスタ（応答 1、ビット5 が 1）
#define	BOARD_IDLE	(PIO_CTRL_ACK | PIO_CTRL_B5)

// 相手を待つ回数の上限（1回は、最大で約1ミリ秒）
#define	RETRY_MAX	(3000)

typedef std::vector<u8>	BYTES;

#ifdef _WIN32
typedef SOCKET	TESTSOCKET;
#define	TEST_NO_SOCKET	(INVALID_SOCKET)
#else
typedef int		TESTSOCKET;
#define	TEST_NO_SOCKET	(-1)
#endif

// テスト用のデバッガ側。受信は、約1ミリ秒だけ待つ
class Client {
public:
	Client() : mSock(TEST_NO_SOCKET) { }
	~Client() { close(); }

	bool open(u32 port)
	{
		mSock = ::socket(AF_INET, SOCK_STREAM, 0);
#ifdef _WIN32
		DWORD tv = 1;
#else
		timeval tv = { 0, 1000 };
#endif
		setsockopt(mSock, SOL_SOCKET, SO_RCVTIMEO, (const char *)&tv, sizeof(tv));
		sockaddr_in a;
		memset(&a, 0, sizeof(a));
		a.sin_family = AF_INET;
		a.sin_port = htons((u16)port);
		a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		return (::connect(mSock, (const sockaddr *)&a, sizeof(a)) == 0);
	}
	void close()
	{
		if (mSock == TEST_NO_SOCKET) {
			return;
		}
#ifdef _WIN32
		closesocket(mSock);
#else
		::close(mSock);
#endif
		mSock = TEST_NO_SOCKET;
	}
	void raw(const BYTES &d)
	{
		::send(mSock, (const char *)d.data(), (int)d.size(), 0);
	}
	void message(u8 type, const BYTES &d)
	{
		u32 n = (u32)d.size();
		BYTES b = { type, (u8)n, (u8)(n >> 8), (u8)(n >> 16), (u8)(n >> 24) };
		b.insert(b.end(), d.begin(), d.end());
		raw(b);
	}
	// 届いている分を足す。相手が切ったら false
	bool pull(BYTES *out)
	{
		u8 b[4096];
		int n = (int)::recv(mSock, (char *)b, sizeof(b), 0);
		if (n > 0) {
			out->insert(out->end(), b, b + n);
		}
		return (n != 0);
	}

private:
	TESTSOCKET	mSock;
};

class NmiProbe : public IIrqLine {
public:
	NmiProbe() : calls(0) { }
	void setIrq(bool) override { calls++; }
	int calls;
};

// ボード上のプログラムの代わり。1バイト受け取る（来ていなければ -1）
static int BoardRecv(pio::Core *c)
{
	if (c->readReg(PIO_REG_CTRL) & PIO_CTRL_STB) {
		return (-1);
	}
	int d = c->readReg(PIO_REG_DATA_IN);
	c->writeReg(PIO_REG_CTRL, PIO_CTRL_B5);
	c->writeReg(PIO_REG_CTRL, BOARD_IDLE);
	return (d);
}

// デバッガ側に size バイト届くまで、両側を進める
static BYTES Wait(DebugServer *s, Client *c, size_t size)
{
	BYTES r;
	for (int i = 0; (i < RETRY_MAX) && (r.size() < size); i++) {
		s->update();
		c->pull(&r);
	}
	return (r);
}

// ボードに size バイト届くまで進める
static BYTES WaitBoard(DebugServer *s, Client *c, pio::Core *core, size_t size)
{
	BYTES r, unused;
	for (int i = 0; (i < RETRY_MAX) && (r.size() < size); i++) {
		s->update();
		int d;
		while ((d = BoardRecv(core)) >= 0) {
			r.push_back((u8)d);
		}
		c->pull(&unused);		// 待つため
	}
	return (r);
}

// huz に切られるまで進める
static bool WaitClosed(DebugServer *s, Client *c)
{
	BYTES r;
	for (int i = 0; i < RETRY_MAX; i++) {
		s->update();
		if (!c->pull(&r)) {
			return (true);
		}
	}
	return (false);
}

static const BYTES sHello = { 0x00, 7, 0, 0, 0, 'H', 'U', 'Z', 'D', 'B', 'G', 2 };

static void testSession()
{
	puts("session");
	pio::Core c;
	NmiProbe nmi;
	c.setNmiLine(&nmi);
	PioHost h(&c);
	DebugServer s(&h);
	c.reset();
	c.writeReg(PIO_REG_CTRL, BOARD_IDLE);
	CHECK(s.open(0));
	CHECK(s.port() != 0);
	CHECK(!s.update());
	CHECK(!s.isConnected());

	// つながる前にボードが送ったものは、新しい接続には渡らない
	c.writeReg(PIO_REG_DATA_OUT, 0xEE);
	Client a;
	CHECK(a.open(s.port()));
	CHECK(Wait(&s, &a, sHello.size()) == sHello);
	CHECK(s.isConnected());

	// 2つ目の接続は断る。1つ目は続く
	Client b;
	CHECK(b.open(s.port()));
	CHECK(WaitClosed(&s, &b));
	CHECK(s.isConnected());

	// デバッガ → ボード。形の途中で切れて届いても、そろってから処理する
	BYTES unused;
	a.raw({ 0x01, 3 });
	for (int i = 0; i < 20; i++) {
		s.update();
		a.pull(&unused);
	}
	CHECK_EQ(BoardRecv(&c), -1);
	a.raw({ 0, 0, 0, 0x48, 0x75 });
	a.raw({ 0x07 });
	CHECK(WaitBoard(&s, &a, &c, 3) == BYTES({ 0x48, 0x75, 0x07 }));

	// ボード → デバッガ
	c.writeReg(PIO_REG_DATA_OUT, 0x11);
	c.writeReg(PIO_REG_DATA_OUT, 0x22);
	CHECK(Wait(&s, &a, 7) == BYTES({ 0x01, 2, 0, 0, 0, 0x11, 0x22 }));

	// ブレーク（線を 0 にして戻すので、2回変わる）
	int calls = nmi.calls;
	a.message(DEBUG_MSG_BREAK, {});
	for (int i = 0; (i < RETRY_MAX) && (nmi.calls == calls); i++) {
		s.update();
		a.pull(&unused);
	}
	CHECK_EQ(nmi.calls, calls + 2);

	// リセットの要求。終わるまで、後ろに届いたものは処理しない
	a.message(DEBUG_MSG_RESET, {});
	a.message(DEBUG_MSG_DATA, { 0x55 });
	bool req = false;
	for (int i = 0; (i < RETRY_MAX) && !req; i++) {
		req = s.update();
		if (!req) {
			a.pull(&unused);
		}
	}
	CHECK(req);
	CHECK(s.update());
	CHECK_EQ(BoardRecv(&c), -1);
	c.reset();
	s.onReset();
	c.writeReg(PIO_REG_CTRL, BOARD_IDLE);
	CHECK(Wait(&s, &a, 5) == BYTES({ 0x03, 0, 0, 0, 0 }));
	CHECK(WaitBoard(&s, &a, &c, 1) == BYTES({ 0x55 }));

	// 切って、つなぎ直せる
	a.close();
	Client e;
	for (int i = 0; (i < 1000000) && s.isConnected(); i++) {
		s.update();
	}
	CHECK(!s.isConnected());
	CHECK(e.open(s.port()));
	CHECK(Wait(&s, &e, sHello.size()) == sHello);

	// huz が切断に気づく前に、つなぎ直しても断られない 
	e.close();
	Client g;
	CHECK(g.open(s.port()));
	CHECK(Wait(&s, &g, sHello.size()) == sHello);

	// 最後のデータを送ってから切り、すぐつなぎ直しても断られない。最後のデータも届く
	g.close();
	for (int i = 0; i < 20; i++) {
		Client e, f;
		CHECK(e.open(s.port()));
		CHECK(Wait(&s, &e, sHello.size()) == sHello);
		e.message(DEBUG_MSG_DATA, { 0x66 });
		e.close();
		CHECK(f.open(s.port()));
		CHECK(Wait(&s, &f, sHello.size()) == sHello);
		CHECK(WaitBoard(&s, &f, &c, 1) == BYTES({ 0x66 }));
		f.close();
	}
}

static void testBadMessage()
{
	puts("bad message");
	const std::vector<BYTES> bad = {
		{ 0x05, 0, 0, 0, 0 },				// 知らない種類
		{ 0x00, 0, 0, 0, 0 },				// HELLO は huz からだけ
		{ 0x02, 1, 0, 0, 0, 0 },			// 中身のあるブレーク
		{ 0x01, 1, 0, 1, 0 },				// 65537 バイト
		{ 'G', 'E', 'T', ' ', '/' },		// ほかの通信
	};
	for (size_t i = 0; i < bad.size(); i++) {
		pio::Core c;
		PioHost h(&c);
		DebugServer s(&h);
		c.reset();
		CHECK(s.open(0));
		Client a;
		CHECK(a.open(s.port()));
		CHECK(Wait(&s, &a, sHello.size()) == sHello);
		a.raw(bad[i]);
		CHECK(WaitClosed(&s, &a));
		CHECK(!s.isConnected());
	}
}

// 大きなデータを、両方向に流す。ボードは、受け取ったものをそのまま返す
static void testBulk()
{
	puts("bulk");
	pio::Core c;
	PioHost h(&c);
	DebugServer s(&h);
	c.reset();
	c.writeReg(PIO_REG_CTRL, BOARD_IDLE);
	CHECK(s.open(0));
	Client a;
	CHECK(a.open(s.port()));
	CHECK(Wait(&s, &a, sHello.size()) == sHello);

	const u32 total = 300000;
	BYTES raw, back;
	u32 sent = 0;
	for (int i = 0; (i < 100000) && (back.size() < total); i++) {
		if ((sent < total) && (sent < back.size() + 60000)) {
			u32 n = (total - sent > 20000) ? 20000 : (total - sent);
			BYTES d;
			for (u32 k = 0; k < n; k++) {
				d.push_back((u8)((sent + k) * 7 + ((sent + k) >> 8)));
			}
			a.message(DEBUG_MSG_DATA, d);
			sent += n;
		}
		s.update();
		// 出力バッファが空でなければ（huz 側がいっぱい）、次の update() を待つ
		while (!(c.readReg(PIO_REG_CTRL) & PIO_CTRL_OBF)) {
			int d = BoardRecv(&c);
			if (d < 0) {
				break;
			}
			c.writeReg(PIO_REG_DATA_OUT, (u16)d);
		}
		a.pull(&raw);
		size_t pos = 0;
		while (raw.size() - pos >= 5) {
			size_t n = raw[pos + 1] | (raw[pos + 2] << 8) | (raw[pos + 3] << 16);
			if ((raw[pos] != DEBUG_MSG_DATA) || (raw.size() - pos < 5 + n)) {
				break;
			}
			back.insert(back.end(), raw.begin() + pos + 5, raw.begin() + pos + 5 + n);
			pos += 5 + n;
		}
		raw.erase(raw.begin(), raw.begin() + pos);
	}
	CHECK_EQ(back.size(), total);
	bool same = (back.size() == total);
	for (u32 k = 0; same && (k < total); k++) {
		same = (back[k] == (u8)(k * 7 + (k >> 8)));
	}
	CHECK(same);
}

static void testPort()
{
	puts("port");
	pio::Core c1, c2;
	PioHost h1(&c1), h2(&c2);
	DebugServer s1(&h1), s2(&h2);
	CHECK(s1.open(0));
	CHECK(!s2.open(s1.port()));		// 使用中の番号
	CHECK_EQ(s2.port(), 0);
	CHECK(!s2.open(65536));
	CHECK(!s2.update());
	CHECK(s2.open(0));
}

int main()
{
#ifdef _WIN32
	WSADATA wsa;
	WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
	testSession();
	testBadMessage();
	testBulk();
	testPort();
	printf("%d checks, %d failed\n", gCount, gFail);
	return (gFail ? 1 : 0);
}
