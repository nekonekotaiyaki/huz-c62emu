//--------------------------------------------------------------------------------------------------
// File		: videoout_sandstorm.h
// Desc		: 砂嵐ノイズのビデオアウトソース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_VIDEOOUT_SANDSTORM_H__
#define	__C62EMU_VIDEOOUT_SANDSTORM_H__

#include "common/types.h"
#include "gfxctx.h"
#include "videoout_source.h"
#include "compute_videoout.h"

namespace c62emu {

class VideoOutSandStorm : public VideoOutSource {
public:
	VideoOutSandStorm(GraphicsContext *gfxContext);
	virtual ~VideoOutSandStorm();
	
	s32 init(ID3D12Device *dev);
	s32 shutdown();

	virtual s32 dispatch() override;
	virtual Texture2D *texture() override;

private:
	GraphicsContext	*mGfxContext;
	ComputeVideoOut	*mCompute;
};

}	// c62emu

#endif	//__C62EMU_VIDEOOUT_SANDSTORM_H__

