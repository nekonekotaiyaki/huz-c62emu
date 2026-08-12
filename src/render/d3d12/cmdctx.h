//--------------------------------------------------------------------------------------------------
// File		: cmdctx.h
// Desc		: コマンドコンテキスト  
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_COMMAND_CONTEXT_H__
#define	__C62EMU_COMMAND_CONTEXT_H__

#include "common/types.h"
#include "resstatecache.h"
#include <d3d12.h>

namespace c62emu {

class CommandContext {
public:
	CommandContext(ResourceStateCache *resStateCache);
	virtual ~CommandContext();
	s32 init(ID3D12Device *dev, D3D12_COMMAND_LIST_TYPE type);
	s32 shutdown();
	s32 reset();
	s32 finish();
	s32 setViewportAndSissor(u32 w, u32 h);
	s32 setRenderTarget(D3D12_CPU_DESCRIPTOR_HANDLE handle);
	s32 clearRenderTargetView(float r, float g, float b, float a);
	s32 resourceBarrier(ID3D12Resource *res, D3D12_RESOURCE_STATES state);
	s32 resourceBarrier(ID3D12Resource *res);

	inline bool hasResource(ID3D12Resource *res) {
		return (mResStateCache->exists(res));
	}
	inline void initResourceState(ID3D12Resource *res, D3D12_RESOURCE_STATES state) {
		mResStateCache->set(res, state);
	}
	inline ID3D12GraphicsCommandList *list() {
		return (mList);
	}


private:
	ResourceStateCache			*mResStateCache;
	ID3D12CommandAllocator		*mAllocator;
	ID3D12GraphicsCommandList	*mList;
	D3D12_CPU_DESCRIPTOR_HANDLE	mCurrRTV;
};

}	// c62emu

#endif	// __C62EMU_COMMAND_CONTEXT_H__
