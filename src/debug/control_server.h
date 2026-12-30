//--------------------------------------------------------------------------------------------------
// File		: control_server.h
// Desc		: 外のアプリ（huz-c62manip）からの操作を受ける。ディスクの交換と、リセット 
//			: 通信の約束は、docs/control-protocol.md 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_CONTROL_SERVER_H__
#define	__C62EMU_CONTROL_SERVER_H__

#include "common/types.h"
#include "platform/net/tcp_server.h"
#include <string>

#define	CONTROL_PORT_DEFAULT	(6272)
#define	CONTROL_HELLO			"huz-control 1"		// 最初に来る行。版は 1 

namespace c62emu {

// 操作を実行する相手 
class IControlListener {
public:
	IControlListener() { }
	virtual ~IControlListener() { }

	// ディスクを入れ替える。path は UTF-8。空なら、取り出す。できなければ false（前のディスクのまま） 
	virtual bool onControlDisc(const std::string &path) = 0;

	// マシンをリセットする。できなければ false 
	virtual bool onControlReset() = 0;
};

class ControlServer {
public:
	ControlServer(IControlListener *listener);		// 破棄しちゃダメ 
	virtual ~ControlServer();

	// 待ち受けを始める。port が 0 なら、空いている番号を使う 
	bool open(u32 port);

	// フレームごとに呼ぶ。操作は、この中で実行する 
	void update();

	u32 port() const;

private:
	bool Execute(const std::string &line);
	void Reply(const char *text);

	IControlListener	*mListener;
	TcpServer			mServer;
	std::string			mRecv;		// まだ行になっていないデータ 
	bool				mHello;		// 名乗りが来たか 
};

}	// c62emu

#endif	// __C62EMU_CONTROL_SERVER_H__
