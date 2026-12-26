//--------------------------------------------------------------------------------------------------
// File		: c6273_TE_clip.cpp
// Desc		: AURORA TE プリミティブのリジェクトと、Zクリップ
//--------------------------------------------------------------------------------------------------
#include "c6273_TE_clip.h"
#include "c6273_TE_reg.h"

// 正規スクリーン座標系（1.0.15）とデバイス座標系の論理領域。頂点がこの範囲外なら、プリミティブごと捨てる。
// CAUTION: 論理領域は、16bitに切り詰める前の値に対する範囲と解釈している（マニュアルの記述からの推測）
#define	CLIP_FRAC_BITS		(15)
#define	CLIP_ONE			(1 << CLIP_FRAC_BITS)
#define	CLIP_NSC_MIN_XY		(-7 * CLIP_ONE)			// -7.0 <= x, y
#define	CLIP_NSC_MAX_XY		(8 * CLIP_ONE)			// x, y < 8.0
#define	CLIP_NSC_MIN_Z		(-17 * CLIP_ONE / 2)	// -8.5 <= z
#define	CLIP_NSC_MAX_Z		(7 * CLIP_ONE)			// z <= 7.0
#define	CLIP_DEV_MIN		(-4088)
#define	CLIP_DEV_MAX		(4096)

// Zクリップの面。デバイス座標のZは 65536 * zs + 65535 で、これが 0〜65535 に入る zs の範囲。
// マニュアル 1.2.4.3 の表示範囲（-1.0 < z <= 0.0）と同じ。-1.0（-32768）ちょうどは、範囲の外になる 
#define	CLIP_Z_NEAR			(0)						// スクリーン面。デバイス座標で65535 
#define	CLIP_Z_FAR			(-(CLIP_ONE - 1))		// 最遠。デバイス座標で1 

#define	CLIP_COLOR_MASK		(0xfff)

namespace c62emu {
namespace c6273 {

typedef IAurRasterizer::VERTEX VERTEX;

//--------------------------------------------------------------------------------------------------
// ScaleFrac
// Desc		: (scale * v) >> 15 を求める
// Param	: スケール（1.15.0）
//			: 値（1.0.15）
// Return	: 整数に直した値
//--------------------------------------------------------------------------------------------------
static s32 ScaleFrac(s32 scale, s32 v)
{
	return ((s32)(((s64)scale * v) >> CLIP_FRAC_BITS));
}
//--------------------------------------------------------------------------------------------------
// IsLogical
// Desc		: 頂点が論理領域の中か
// Param	: 頂点
//			: window scale register x4
// Return	: 真=中
//--------------------------------------------------------------------------------------------------
static bool IsLogical(const VERTEX *v, const s16 *st)
{
	if ((v->x < CLIP_NSC_MIN_XY) || (v->x >= CLIP_NSC_MAX_XY) ||
		(v->y < CLIP_NSC_MIN_XY) || (v->y >= CLIP_NSC_MAX_XY) ||
		(v->z < CLIP_NSC_MIN_Z)  || (v->z > CLIP_NSC_MAX_Z)) {
		return (false);
	}
	s32 dx = ScaleFrac(st[0], v->x) + st[1];
	s32 dy = ScaleFrac(st[2], v->y) + st[3];
	return ((dx >= CLIP_DEV_MIN) && (dx < CLIP_DEV_MAX) && (dy >= CLIP_DEV_MIN) && (dy < CLIP_DEV_MAX));
}
//--------------------------------------------------------------------------------------------------
// CheckVertices
// Desc		: 頂点のリジェクトの判定。SOVF=1のときは、論理領域のチェックをせず、16bitに折り返す
// Param	: 出力先
//			: 頂点
//			: 頂点の数
//			: window scale register x4
//			: TE control register
// Return	: 真=描く。偽=リジェクト
// CAUTION	: SOVF=1のとき、論理領域の外の頂点は、折り返された位置に演算される（マニュアル）。
//			: 折り返しは、正規スクリーン座標（1.0.15）とデバイス座標（1.15.0）のそれぞれの16bitで行うと
//			: 解釈した。桁数の記述はない。デバイス座標の折り返しは、変換をするラスタライザが行う
//--------------------------------------------------------------------------------------------------
static bool CheckVertices(VERTEX *out, const VERTEX *v, u32 count, const s16 *st, u16 cr)
{
	for (u32 i = 0; i < count; i++) {
		// 透視投影のWが0以下（ビュー座標系のZがfより大きい）。割り算ができない。このとき、1/W = 0 になっている 
		if (v[i].rw <= 0) {
			return (false);
		}
		out[i] = v[i];
		if ((cr & C6273_TE_CR_SOVF) != 0) {
			out[i].x = (s16)v[i].x;
			out[i].y = (s16)v[i].y;
			out[i].z = (s16)v[i].z;
		}
		else if (!IsLogical(&v[i], st)) {
			return (false);
		}
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// IsInside
// Desc		: Zが、クリップの範囲の中か
// Param	: Z（正規スクリーン座標）
// Return	: 真=中
//--------------------------------------------------------------------------------------------------
static bool IsInside(s32 z)
{
	return ((z >= CLIP_Z_FAR) && (z <= CLIP_Z_NEAR));
}
//--------------------------------------------------------------------------------------------------
// Lerp
// Desc		: 2つの値の間を求める
// Param	: 値0
//			: 値1
//			: 位置の分子（0でv0、denでv1）
//			: 位置の分母
// Return	: 間の値（0方向への切り捨て）
//--------------------------------------------------------------------------------------------------
static s32 Lerp(s32 v0, s32 v1, s32 num, s32 den)
{
	return ((s32)(v0 + ((s64)v1 - v0) * num / den));
}
//--------------------------------------------------------------------------------------------------
// LitI
// Desc		: 頂点のIに、ライトの倍率を掛ける（シェーダーのLitIと同じ）
// Param	: 頂点
//			: Iのビット
//			: Iの位置
// Return	: I（小数部15bit）
//--------------------------------------------------------------------------------------------------
static s32 LitI(const VERTEX *v, u32 iMask, u32 shift)
{
	u32 i = (v->C & iMask) >> shift;
	if ((v->I & C62EMU_AUR_LIGHT_NONE) != 0) {
		return ((s32)((i << CLIP_FRAC_BITS) | (v->I & 0x7fff)));
	}
	u32 lit = (i * v->I + 0x4000) >> 15;
	u32 max = iMask >> shift;
	return ((s32)(((lit < max) ? lit : max) << CLIP_FRAC_BITS));
}
//--------------------------------------------------------------------------------------------------
// TEClip
// Desc		: コンストラクタ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
TEClip::TEClip()
{
	mPE = nullptr;
}
//--------------------------------------------------------------------------------------------------
// ~TEClip
// Desc		: デストラクタ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
TEClip::~TEClip()
{
}
//--------------------------------------------------------------------------------------------------
// attachPE
// Desc		: PEを接続する
// Param	: PE
// Return	: なし
//--------------------------------------------------------------------------------------------------
void TEClip::attachPE(IPEBus *pe)
{
	// 破棄しちゃダメ 
	mPE = pe;
}
//--------------------------------------------------------------------------------------------------
// clipTriangle
// Desc		: 三角形をクリップする
// Param	: 出力先
//			: 座標変換の済んだ頂点
//			: window scale register x4
//			: TE control register
// Return	: できた三角形の数。0なら描かない
//--------------------------------------------------------------------------------------------------
u32 TEClip::clipTriangle(
	VERTEX out[C6273_TE_CLIP_TRIANGLE_MAX][3], const VERTEX v[3], const s16 *st, u16 cr)
{
	if (!CheckVertices(out[0], v, 3, st, cr)) {
		return (0);
	}
	const VERTEX *t = out[0];
	if (IsInside(t[0].z) && IsInside(t[1].z) && IsInside(t[2].z)) {
		return (1);
	}

	// RJM=1で、頂点が重なった三角形は、直線か点になり、ZとIは第1頂点の値になる（マニュアル 注3）。
	// Zが1つなので、切らずに、描くか捨てるかだけになる 
	bool overlap =
		((t[0].x == t[1].x) && (t[0].y == t[1].y)) ||
		((t[1].x == t[2].x) && (t[1].y == t[2].y)) ||
		((t[0].x == t[2].x) && (t[0].y == t[2].y));
	if (overlap && ((cr & C6273_TE_CR_RJM) != 0)) {
		return (IsInside(t[0].z) ? 1 : 0);
	}

	// 手前と奥の面で切る 
	COLOR color;
	GetColor(&color, cr);
	const u16 last = t[2].C;
	VERTEX nearSide[C6273_TE_CLIP_VERTEX_MAX];
	VERTEX poly[C6273_TE_CLIP_VERTEX_MAX];
	u32 count = ClipPlane(nearSide, t, 3, CLIP_Z_NEAR, true, &color);
	count = ClipPlane(poly, nearSide, count, CLIP_Z_FAR, false, &color);
	if (count < 3) {
		return (0);
	}

	// 色のCは、最後の頂点のものを全体に使う（3.5 注1）。切ると最後の頂点が変わるので、全部の頂点に入れておく 
	for (u32 i = 0; i < count; i++) {
		poly[i].C = color.hasI ? (u16)((poly[i].C & color.iMask) | (last & color.cMask)) : last;
	}

	// 頂点の並び（向き）は変えずに、三角形に分ける 
	for (u32 i = 0; i < count - 2; i++) {
		out[i][0] = poly[0];
		out[i][1] = poly[i + 1];
		out[i][2] = poly[i + 2];
	}
	return (count - 2);
}
//--------------------------------------------------------------------------------------------------
// clipLine
// Desc		: 線分をクリップする
// Param	: 出力先
//			: 座標変換の済んだ頂点
//			: window scale register x4
//			: TE control register
// Return	: 真=描く。偽=描かない
//--------------------------------------------------------------------------------------------------
bool TEClip::clipLine(VERTEX out[2], const VERTEX v[2], const s16 *st, u16 cr)
{
	if (!CheckVertices(out, v, 2, st, cr)) {
		return (false);
	}
	if (IsInside(out[0].z) && IsInside(out[1].z)) {
		return (true);
	}
	if (((out[0].z > CLIP_Z_NEAR) && (out[1].z > CLIP_Z_NEAR)) ||
		((out[0].z < CLIP_Z_FAR) && (out[1].z < CLIP_Z_FAR))) {
		return (false);
	}
	COLOR color;
	GetColor(&color, cr);
	const u16 last = out[1].C;

	// 2頂点の多角形とみなして切ると、行きと帰りで、同じ点が2回できる。端点ごとに、はみ出した側だけを切る 
	const VERTEX seg[2] = { out[0], out[1] };
	for (u32 i = 0; i < 2; i++) {
		if (IsInside(seg[i].z)) {
			continue;
		}
		bool isNear = (seg[i].z > CLIP_Z_NEAR);
		VERTEX cut[C6273_TE_CLIP_VERTEX_MAX];
		ClipPlane(cut, seg, 2, isNear ? CLIP_Z_NEAR : CLIP_Z_FAR, isNear, &color);
		// 残る端点が0番なら、出力は（端点、切った点、切った点）、1番なら（切った点、端点、切った点）になる 
		out[i] = cut[i];
	}
	for (u32 i = 0; i < 2; i++) {
		out[i].C = color.hasI ? (u16)((out[i].C & color.iMask) | (last & color.cMask)) : last;
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// GetColor
// Desc		: 色のIとCの分け方を求める（シェーダーのPixelColorと同じ）
// Param	: 出力先
//			: TE control register
// Return	: なし
//--------------------------------------------------------------------------------------------------
void TEClip::GetColor(COLOR *out, u16 cr)
{
	out->hasI = false;
	out->cMask = CLIP_COLOR_MASK;
	out->iMask = 0;
	out->shift = 0;
	if ((cr & C6273_TE_CR_ICM) == 0) {
		return;
	}

	// PE I-C mask registerの0のビットの、下がC、上がI
	const u32 mask = mPE->icMask() & CLIP_COLOR_MASK;
	u32 bit = 0;
	while ((bit < 12) && (((mask >> bit) & 1) != 0)) {
		bit++;
	}
	const u32 cMask = (1u << bit) - 1;
	const u32 iMask = mask & ~cMask;
	if (iMask == 0) {
		return;
	}
	u32 shift = 0;
	while (((iMask >> shift) & 1) == 0) {
		shift++;
	}
	out->hasI = true;
	out->cMask = cMask;
	out->iMask = iMask;
	out->shift = shift;
}
//--------------------------------------------------------------------------------------------------
// ClipPlane
// Desc		: 多角形を、Zが一定の面で切る
// Param	: 出力先（入力より1つ多い頂点が入る）
//			: 頂点
//			: 頂点の数
//			: 面のZ（正規スクリーン座標）
//			: 真=この面より手前（Zが大きい側）を捨てる。偽=奥を捨てる
//			: 色の分け方
// Return	: 残った頂点の数
//--------------------------------------------------------------------------------------------------
u32 TEClip::ClipPlane(
	VERTEX *out, const VERTEX *in, u32 count, s32 z, bool isNear, const COLOR *color)
{
	u32 n = 0;
	for (u32 i = 0; i < count; i++) {
		const VERTEX *a = &in[i];
		const VERTEX *b = &in[(i + 1) % count];
		const bool insideA = isNear ? (a->z <= z) : (a->z >= z);
		const bool insideB = isNear ? (b->z <= z) : (b->z >= z);
		if (insideA) {
			out[n++] = *a;
		}
		if (insideA == insideB) {
			continue;
		}

		// 辺の途中で切る。いつも中から外へ計算する。となりの三角形と共有する辺で、向きが逆でも、同じ点になる 
		const VERTEX *p = insideA ? a : b;
		const VERTEX *q = insideA ? b : a;
		const s32 den = (q->z > p->z) ? (q->z - p->z) : (p->z - q->z);
		const s32 num = (z > p->z) ? (z - p->z) : (p->z - z);
		VERTEX *o = &out[n++];
		*o = *p;
		o->x = Lerp(p->x, q->x, num, den);
		o->y = Lerp(p->y, q->y, num, den);
		o->z = z;
		o->rw = Lerp(p->rw, q->rw, num, den);

		// u、vは透視補正をする。1/Wを掛けた値が、画面の上で直線的に変わる 
		if (p->tex != 0) {
			const double wp = (double)p->rw * (den - num);
			const double wq = (double)q->rw * num;
			o->u = (u16)((p->u * wp + q->u * wq) / (wp + wq));
			o->v = (u16)((p->v * wp + q->v * wq) / (wp + wq));

			// テクスチャのIに掛ける倍率。ライトなしなら、両端とも同じ印が入っている 
			o->I = (u16)Lerp(p->I, q->I, num, den);
		}
		else if (color->hasI) {
			// Iは、ライトの倍率を掛けたあとの値を補間する。整数部をCのIのビットに、小数部を「ライトなし」の印の下に入れる 
			const s32 lit = Lerp(
				LitI(p, color->iMask, color->shift), LitI(q, color->iMask, color->shift), num, den);
			o->C = (u16)((p->C & ~color->iMask) | (((u32)lit >> CLIP_FRAC_BITS) << color->shift));
			o->I = (u16)(C62EMU_AUR_LIGHT_NONE | (lit & 0x7fff));
		}
	}
	return (n);
}

}	// c6273
}	// c62emu
