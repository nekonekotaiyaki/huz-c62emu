//--------------------------------------------------------------------------------------------------
// File		: test_control_server.cpp
// Desc		: 外のアプリからの操作の単体テスト。本物の TCP（127.0.0.1）でつなぐ 
//--------------------------------------------------------------------------------------------------
#include "debug/control_server.h"
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#define	closesocket	::close
#endif
#include <stdio.h>
#include <string.h>

using namespace c62emu;

static int gFail = 0, gCount = 0;
#define CHECK(cond) do { gCount++; if (!(cond)) { gFail++; printf("  NG %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)

#define	RETRY_MAX	(300)

class Listener : public IControlListener {
public:
	std::string log;
	virtual bool onControlDisc(const std::string &path) override
	{
		log += "[" + path + "]";
		return (path != "bad.cde");
	}
	virtual bool onControlReset() override
	{
		log += "R";
		return (true);
	}
};

//--------------------------------------------------------------------------------------------------
// Talk
// Desc		: つないで、文を送り、返事を受ける 
// Param	: 待ち受け 
//			: 送る文 
// Return	: 返事。相手が切ったら、後ろに "#" が付く 
//--------------------------------------------------------------------------------------------------
static std::string Talk(ControlServer *server, const std::string &text)
{
	auto s = ::socket(AF_INET, SOCK_STREAM, 0);
#ifdef _WIN32
	DWORD tv = 1;
#else
	timeval tv = { 0, 1000 };
#endif
	setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&tv, sizeof(tv));
	sockaddr_in a;
	memset(&a, 0, sizeof(a));
	a.sin_family = AF_INET;
	a.sin_port = htons((u16)server->port());
	a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	CHECK(::connect(s, (const sockaddr *)&a, sizeof(a)) == 0);
	::send(s, text.data(), (int)text.size(), 0);

	std::string reply;
	for (int i = 0; i < RETRY_MAX; i++) {
		server->update();
		char buf[256];
		int n = (int)::recv(s, buf, sizeof(buf), 0);
		if (n > 0) {
			reply.append(buf, n);
		}
		else if (n == 0) {
			reply += "#";
			break;
		}
	}
	closesocket(s);
	for (int i = 0; i < 10; i++) {
		server->update();
	}
	return (reply);
}
//--------------------------------------------------------------------------------------------------
// main
// Desc		: エントリ 
// Param	: なし 
// Return	: 0=成功 
//--------------------------------------------------------------------------------------------------
int main()
{
	Listener listener;
	ControlServer server(&listener);
	CHECK(server.open(0));

	CHECK(Talk(&server, "huz-control 1\ndisc C:/ゲーム 1/猫.cde\r\neject\ndisc bad.cde\nreset\n") == "ok\nok\nok\nerror\nok\n");
	CHECK(listener.log == "[C:/ゲーム 1/猫.cde][][bad.cde]R");

	// 名乗らない相手と、知らない行 
	listener.log.clear();
	CHECK(Talk(&server, "POST / HTTP/1.1\r\n\r\nreset\n").find("ok") == std::string::npos);
	CHECK(Talk(&server, "huz-control 1\nformat\nreset\n").compare(0, 3, "ok\n") == 0);
	CHECK(Talk(&server, "reset\n").find("ok") == std::string::npos);
	CHECK(listener.log.empty());

	// 切れたあとも、またつなげる 
	CHECK(Talk(&server, "huz-control 1\nreset\n") == "ok\nok\n");
	CHECK(listener.log == "R");
	printf("%d checks, %d failed\n", gCount, gFail);
	return (gFail ? 1 : 0);
}
