//--------------------------------------------------------------------------------------------------
// File		: c6273_TE_clip.h
// Desc		: AURORA TE プリミティブのリジェクトと、Zクリップ
//			: 座標変換の済んだ三角形と線分を、ラスタライザに渡す前に、描ける形にする。
//			:   1. リジェクト: 1つでも論理領域の外の頂点があれば、プリミティブごと捨てる。
//			:      ビュー座標系のZがf以上（W <= 0）の頂点も同じ
//			:   2. Zクリップ: 正規スクリーン座標で -1.0 < z <= 0.0 の範囲だけを残す（マニュアル 1.2.4.3、図1.7）。
//			:      範囲をまたぐ三角形は、z = 0.0 と z = -1.0 の平面で切って、三角形（1〜3個）に分ける
//			: X、Yのクリップ（window clip register）は、ラスタライザが画素の範囲で行う
// CAUTION	: 切った点の座標、色、u、vの求め方と丸め、かかる時間は、マニュアルに記述がない。
//			: 切った点の値は、切らずに画素ごとに補間したときと同じになるように求める。時間は課金しない
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_TE_CLIP_H__
#define	__C62EMU_C6273_TE_CLIP_H__

#include "common/types.h"
#include "interface/iaurrasterizer.h"
#include "interface/ipebus.h"

// 三角形を2枚の面（手前と奥）で切ると、最大で5角形になる。三角形にすると3個 
#define	C6273_TE_CLIP_VERTEX_MAX	(5)
#define	C6273_TE_CLIP_TRIANGLE_MAX	(3)

namespace c62emu {
namespace c6273 {

class TEClip {
public:
	TEClip();
	virtual ~TEClip();

	// 切った点の色のIを求めるために、PE I-C mask registerを読む 
	void attachPE(IPEBus *pe);

	// 三角形をクリップする。stは、window scale register x4、crは、TE control register。
	// 戻り値は、できた三角形の数（0なら描かない）
	u32 clipTriangle(
		IAurRasterizer::VERTEX out[C6273_TE_CLIP_TRIANGLE_MAX][3],
		const IAurRasterizer::VERTEX v[3], const s16 *st, u16 cr);

	// 線分をクリップする。偽なら描かない 
	bool clipLine(
		IAurRasterizer::VERTEX out[2],
		const IAurRasterizer::VERTEX v[2], const s16 *st, u16 cr);

private:
	// 色の分け方。hasIが偽なら、最後の頂点の色を、そのまま全体に使う 
	struct COLOR {
		bool	hasI;
		u32		cMask;
		u32		iMask;
		u32		shift;
	};

	void GetColor(COLOR *out, u16 cr);
	u32 ClipPlane(
		IAurRasterizer::VERTEX *out, const IAurRasterizer::VERTEX *in, u32 count,
		s32 z, bool isNear, const COLOR *color);

	IPEBus	*mPE;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_TE_CLIP_H__
