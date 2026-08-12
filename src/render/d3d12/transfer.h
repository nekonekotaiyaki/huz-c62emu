//--------------------------------------------------------------------------------------------------
// File		: transfer.h
// Desc		: 転送コントローラ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_TRANSFER_N__
#define	__C62EMU_TRANSFER_N__

#include "common/types.h"
#include "cmdctx.h"
#include "fence.h"
#include "gpubuffer.h"
#include "resstatecache.h"
#include <d3d12.h>

namespace c62emu {

class Transfer {
public:
	Transfer();
	virtual ~Transfer();
	s32 init(ID3D12Device *dev, ID3D12CommandQueue *queue, ResourceStateCache *resStateCache);
	s32 shutdown();
	s32 upload(GpuBuffer *dest, const void *src, u32 srcSize);
	s32 readback(void *dest, u32 destSize, GpuBuffer *src);
	inline u32 size() {
		return (mSize);
	}

private:
	ID3D12Resource *CreateBuffer(
		ID3D12Device *dev, D3D12_HEAP_TYPE type, D3D12_RESOURCE_STATES state, u32 size);

	ID3D12Resource		*mUploadBuff;
	ID3D12Resource		*mReadbackBuff;
	ID3D12CommandQueue	*mCmdQueue;
	CommandContext		*mCmdContext;
	Fence				*mFence;
	u32	mSize;
};

}	// c62emu

#endif	// __C62EMU_TRANSFER_N__
