//--------------------------------------------------------------------------------------------------
// File		: aur_rasterizer.h
// Desc		: Aurora シェーダーグルー 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_AUR_RASTERIZER_H__
#define	__C62EMU_AUR_RASTERIZER_H__

#include "common/types.h"
#include "interface/iaurrasterizer.h"
#include "render/d3d12/d3d12_graphics.h"
#include "render/d3d12/computebuffer.h"
#include "videotransfer.h"
#include <vector>

// 解像度 
#define	AUR_BUFF_W				(256)
#define	AUR_BUFF_H				(256)
#define	AUR_VCE_VERTICAL_RESO	(240)

namespace c62emu {

class AurRasterizer : public IAurRasterizer {
public:
	struct TRIANGLE {
		struct POINT {
			s32 dx, dy;	// デバイス座標 
			s32 z;
			u16 c;
			u16 padding;
		} p[3];
		s32 minX, minY;	// バウンディングボックス（クリップ後） 
		s32 maxX, maxY;
		u32	area;		// 三角形の面積（クリップ前）
		u32	pixels;		// 描画される画素数見積もり（クリップ後）
	};

	AurRasterizer(GraphicsContext *gfxContext);
	virtual ~AurRasterizer();
	
	s32 init(ID3D12Device *dev);
	s32 shutdown();

	// IRasterizer
	virtual s32 dispatch() override;

	// IAurRasterizer
	virtual u32 drawTriangle(const VERTEX v[3], const s16 *clip, const s16 *st, u16 cr) override;

	s32 readBack(u32 *out);

	inline void swapDBuff() {
		mBack ^= 1;
	}

	// バッファを返す 
	inline ComputeBuffer *dbuff(s32 index) {
		return (mDBuff[index]);
	}
	inline ComputeBuffer *zbuff() {
		return (mZBuff);
	}
	inline ComputeBuffer *dbuffBack() {
		return (dbuff(mBack));
	}

private:
	s32 InitBuffers(ID3D12Device *dev);
	bool SetupTriangle(
		TRIANGLE *out,
		const IAurRasterizer::VERTEX v[3],
		const s16 *clip,
		const s16 *st,
		u16 cr);


	// ラスタライザコンピュート本体 
	class Rasterizer : public VideoTransfer {
	public:
		Rasterizer(GraphicsContext *gfxContext, AurRasterizer *owner);
		virtual ~Rasterizer();
	protected:
		virtual void BuildTables(RootSignature *rootSig) override;
		virtual void BindResources(ID3D12GraphicsCommandList *list) override;
		virtual void BarrierResources(CommandContext *cmd) override;
	private:
		AurRasterizer	*mOwner;
	};

	GraphicsContext	*mGfxContext;
	Rasterizer		*mCompute;
	ComputeBuffer	*mDBuff[2];
	ComputeBuffer	*mZBuff;
	u32	mBack;
	std::vector<TRIANGLE>	mQueue;
};

// アクセス関数 
AurRasterizer *CreateAurRasterizer(D3D12Graphics *gfx);
IRasterizer *AsIRasterizer(AurRasterizer *rasterizer);

}	// c62emu

#endif	// __C62EMU_AUR_RASTERIZER_H__
		
