//--------------------------------------------------------------------------------------------------
// File		: profile.h
// Desc		: 処理時間の計測（デバッグ用）。C62EMU_PROFILE を 1 にしたときだけ有効 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_PROFILE_H__
#define	__C62EMU_PROFILE_H__

#include <chrono>

#define	C62EMU_PROFILE	(0)

namespace c62emu {
namespace profile {

// 区間の累計（秒）
struct Slot {
	double sec = 0.0;
};
inline Slot gKr;		// KR 転送 + HuC6271 の伸長 
inline Slot gDispatch;	// RainRasterizer::dispatch（GPU 待ちを含む）
inline Slot gMachine;	// Machine::run 全体（エミュレーション）
inline Slot gSleep;		// フレームの残りを待つ sleep 
inline Slot gDraw;		// drawFrame（描画）

inline double now()
{
	using namespace std::chrono;
	return duration<double>(steady_clock::now().time_since_epoch()).count();
}

class Scope {
public:
	explicit Scope(Slot &s) : mSlot(s), mStart(now()) {}
	~Scope() { mSlot.sec += now() - mStart; }
private:
	Slot &mSlot;
	double mStart;
};

}	// profile
}	// c62emu

#if C62EMU_PROFILE
#define	C62EMU_PROFILE_SCOPE(slot)	c62emu::profile::Scope _prof_scope(slot)
#else
#define	C62EMU_PROFILE_SCOPE(slot)
#endif

#endif	// __C62EMU_PROFILE_H__
