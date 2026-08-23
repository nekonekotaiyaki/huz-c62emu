//--------------------------------------------------------------------------------------------------
// File		: vertexbuffer.h
// Desc		: 頂点バッファ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_VERTEX_BUFFER_H__
#define	__C62EMU_VERTEX_BUFFER_H__

#include "common/types.h"
#include "gpubuffer.h"
#include "transfer.h"
#include <d3d12.h>

namespace c62emu {

class VertexBuffer {
public:
	VertexBuffer();
	virtual ~VertexBuffer();
	s32 init(ID3D12Device *dev, u32 stride, u32 numVertices);
	s32 shutdown();
	s32 write(Transfer *transfer, const void *vertices);

	inline D3D12_VERTEX_BUFFER_VIEW *view() {
		return (&mView);
	}
	inline GpuBuffer *get() {
		return (mBuff);
	}
	inline u32 numVertices() {
		return (mNumVertices);
	}
	inline u32 bytesPerVertex() {
		return (mBytesPerVertex);
	}

private:
	GpuBuffer	*mBuff;
	D3D12_VERTEX_BUFFER_VIEW	mView;
	u32	mBytesPerVertex;
	u32	mNumVertices;
};

}	// c62emu

#endif	// __C62EMU_VERTEX_BUFFER_H__

