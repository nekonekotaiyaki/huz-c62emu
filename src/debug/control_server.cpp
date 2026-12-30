//--------------------------------------------------------------------------------------------------
// File		: control_server.cpp
// Desc		: 外のアプリからの操作を受ける 
//--------------------------------------------------------------------------------------------------
#include "control_server.h"

#define	LINE_MAX_SIZE	(8192)		// 1行の長さの上限 

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// ControlServer
// Desc		: コンストラクタ 
// Param	: 操作を実行する相手（破棄しない） 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
ControlServer::ControlServer(IControlListener *listener)
{
	mListener = listener;
	mHello = false;
}
//--------------------------------------------------------------------------------------------------
// ~ControlServer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
ControlServer::~ControlServer()
{
}
//--------------------------------------------------------------------------------------------------
// open
// Desc		: 待ち受けを始める 
// Param	: ポート番号。0 なら、空いている番号 
// Return	: 成功なら true 
//--------------------------------------------------------------------------------------------------
bool ControlServer::open(u32 port)
{
	return (mServer.open(port));
}
//--------------------------------------------------------------------------------------------------
// port
// Desc		: 待ち受けている番号 
// Param	: なし 
// Return	: ポート番号 
//--------------------------------------------------------------------------------------------------
u32 ControlServer::port() const
{
	return (mServer.port());
}
//--------------------------------------------------------------------------------------------------
// update
// Desc		: 届いた行を、順番に実行する。フレームごとに呼ぶ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void ControlServer::update()
{
	if (mServer.update()) {
		mRecv.clear();
		mHello = false;
	}
	if (!mServer.isConnected()) {
		return;
	}
	u8 data[1024];
	u32 size;
	while ((size = mServer.recv(data, sizeof(data))) > 0) {
		mRecv.append((const char *)data, size);

		size_t end;
		while ((end = mRecv.find('\n')) != std::string::npos) {
			std::string line = mRecv.substr(0, end);
			mRecv.erase(0, end + 1);
			if (!line.empty() && (line.back() == '\r')) {
				line.pop_back();
			}
			if (!Execute(line)) {
				mServer.disconnect();
				return;
			}
		}
		if (mRecv.size() > LINE_MAX_SIZE) {
			mServer.disconnect();
			return;
		}
	}
}

//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// Execute
// Desc		: 1行を実行して、返事を送る 
// Param	: 行（改行は含まない） 
// Return	: 約束と違う相手なら false（切る） 
//--------------------------------------------------------------------------------------------------
bool ControlServer::Execute(const std::string &line)
{
	// 名乗らない相手は、すぐに切る。ウェブページなどが、ここに勝手なものを送ってきても、動かないように 
	if (!mHello) {
		mHello = (line == CONTROL_HELLO);
		if (mHello) {
			Reply("ok\n");
		}
		return (mHello);
	}

	bool result;
	if (line == "eject") {
		result = mListener->onControlDisc("");
	}
	else if ((line.compare(0, 5, "disc ") == 0) && (line.size() > 5)) {
		result = mListener->onControlDisc(line.substr(5));
	}
	else if (line == "reset") {
		result = mListener->onControlReset();
	}
	else {
		return (false);
	}
	Reply(result ? "ok\n" : "error\n");
	return (true);
}
//--------------------------------------------------------------------------------------------------
// Reply
// Desc		: 返事を送る 
// Param	: 文 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void ControlServer::Reply(const char *text)
{
	std::string s = text;
	mServer.send((const u8 *)s.data(), (u32)s.size());
}

}	// c62emu
