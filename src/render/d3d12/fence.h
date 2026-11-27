//--------------------------------------------------------------------------------------------------
// File		: fence.h
// Desc		: フェンス 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_FENCE_H__
#define	__C62EMU_FENCE_H__

#include "common/types.h"
#include <windows.h>
#include <d3d12.h>

namespace c62emu {

class Fence {
public:
	Fence();
	virtual ~Fence();
	s32 init(ID3D12Device *dev, ID3D12CommandQueue *queue);
	s32 shutdown();
	s32 signal();
	s32 wait();
	s32 syncGpu();
	bool isDone();

private:
	ID3D12CommandQueue	*mCmdQueue;
	ID3D12Fence			*mFence;
	HANDLE				mEvent;
	u64					mValue;
};

}	// c62emu

#endif	// __C62EMU_FENCE_H__
