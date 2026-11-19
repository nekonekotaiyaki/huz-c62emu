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
#include "render/d3d12/constantbuffer.h"
#include "videotransfer.h"
#include <vector>

// 解像度 
#define	AUR_BUFF_W				(256)
#define	AUR_BUFF_H				(256)
#define	AUR_VCE_VERTICAL_RESO	(240)

// 1回の描画パスに渡せる三角形の数。frontのスワップまでに溜まる数より十分多くしておく 
#define	AUR_QUEUE_MAX			(8192)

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
	virtual void latchFrame(
		u16 dpctl,
		u16 peControl,
		u16 icMask,
		u16 clearZ,
		u16 clearColor,
		s32 shiftY) override;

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
	inline ComputeBuffer *dbuffFront() {
		return (dbuff(mBack ^ 1));
	}
	inline ComputeBuffer *fbuffBack() {
		return (mFrameBuff[mFrameBack]);
	}
	inline ComputeBuffer *fbuffFront() {
		return (mFrameBuff[mFrameBack ^ 1]);
	}
	inline ComputeBuffer *triBuff() {
		return (mTriBuff);
	}
	inline ConstantBuffer *control() {
		return (mCtl);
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

	// 定数バッファ 
	struct CONTROL {
		u32	triCount;
		u32	dpctl;
		u32	peControl;
		u32	icMask;
		u32	clearZ;
		u32	clearColor;
		s32	shiftY;
		u32	padding;
	};
	struct FRAME {
		bool	swap;			// スワップ要求 
		u16		dpctl;			// Display control register
		u16		peControl;		// PE control register
		u16		icMask;			// PE I-C mask register
		u16		clearZ;			// PE clear z value register
		u16		clearColor;		// PE clear color value register
		u16		padding;
		s32		shiftY;			// 垂直のずらし（EVB - VCE表示開始ラスター）
	};

	GraphicsContext	*mGfxContext;
	Rasterizer		*mCompute;
	ComputeBuffer	*mFrameBuff[2];	// 書き込み 
	ComputeBuffer	*mDBuff[2];		// 出力 
	ComputeBuffer	*mZBuff;
	ComputeBuffer	*mTriBuff;		// トライアングルキュー 
	ConstantBuffer	*mCtl;
	u32	mBack;
	u32	mFrameBack;
	FRAME	mFrameReg;
	std::vector<TRIANGLE>	mQueue;
};

// アクセス関数 
AurRasterizer *CreateAurRasterizer(D3D12Graphics *gfx);
IRasterizer *AsIRasterizer(AurRasterizer *rasterizer);

}	// c62emu

#endif	// __C62EMU_AUR_RASTERIZER_H__
		
