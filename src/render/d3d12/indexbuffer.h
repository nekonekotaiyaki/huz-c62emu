//--------------------------------------------------------------------------------------------------
// File		: indexbuffer.h
// Desc		: インデックスバッファ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_INDEX_BUFFER_H__
#define	__C62EMU_INDEX_BUFFER_H__

#include "common/types.h"
#include "gpubuffer.h"
#include "transfer.h"
#include <d3d12.h>
#include <dxgi1_6.h>

namespace c62emu {

class IndexBuffer {
public:
	IndexBuffer();
	virtual ~IndexBuffer();
	s32 init(ID3D12Device *dev, DXGI_FORMAT format, u32 numFaces);
	s32 shutdown();
	s32 write(Transfer *transfer, const void *indices);

	inline D3D12_INDEX_BUFFER_VIEW *view() {
		return (&mView);
	}
	inline GpuBuffer *get() {
		return (mBuff);
	}
	inline u32 numIndices() {
		return (mNumFaces * 3);
	}
	inline u32 numFaces() {
		return (mNumFaces);
	}

private:
	GpuBuffer	*mBuff;
	D3D12_INDEX_BUFFER_VIEW	mView;
	u32	mNumFaces;
	u32	mStride;
};

}	// c62emu

#endif	// __C62EMU_INDEX_BUFFER_H__

