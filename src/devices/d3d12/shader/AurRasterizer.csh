// コンピュートシェーダー 
// Aurora ラスタライザー 
//
// フレームシンク（swap）のたびに1回だけ動く。1回のDispatchで次の2つを同時に行う。
//   1. 描画: キューの三角形を、Frameのbackへ描く（PEのバッファ書き込み）
//   2. ビデオ出力: Frameのfrontを、VdcSelへ渡す256x240（pixelBuf）へ書く
// frontとbackは別のバッファなので、同じDispatchの中で読み書きが衝突しない。
//
// ビデオ出力の内容
//   ・垂直のずらし（VTIMのEVB - VCEの表示開始ラスター）
//   ・320x200モードの水平間引き（320 -> 256）と、物理アドレスの折り返しの解消
//   ・12bit -> 9bit（I-Cモードは IC mask register で I と C をつなぐ。Indexモードは下位9bit）
//   範囲外は0（透明）。
//
// 320x200モードのFrameの物理アドレス（マニュアル）
//   x>255: x'=(x-256)+(y%4)*64, y'=y/4+200
//   描画は、物理1ピクセルを1スレッドとし、論理座標へ逆変換して判定する。
//
// CAUTION: 描画の色は頂点0の12bitをそのまま塗る（フラット）。
//          頂点ごとのIの補間は、法線付きプリミティブ（VG/VF）の実装時に入れる。
// CAUTION: 12bitモード（IC mask=全ビット1）で、HuC6261へ何が出るかは不明。下位9bitにする。
// CAUTION: I-Cモードの出力下位4bitが全部0のとき、HuC6261で透明になる（マニュアル）。
//          ここでは処理しない。
// TODO: Z比較・Z書き込み、PE mask register、面積0（RJM=1）の線・点描画
// Dispatch(1,256,1) numthreads(256,1,1)

// 頂点データ（C++のAurRasterizer::TRIANGLE::POINTと同じ並び。cは下位16bit）
struct POINT {
	int	dx;	
	int	dy;
	int z;
	uint c;
};

// 三角形 （C++のAurRasterizer::TRIANGLEと同じ並び。72バイト）
struct TRIANGLE {
	POINT	p[3];
	int		minX;
	int		minY;
	int		maxX;
	int		maxY;
	uint	area;
	uint	pixels;
};

StructuredBuffer<TRIANGLE>	Tris : register(t0);
RWBuffer<uint> Front	: register(u0);	// Frame（表示中）。読むだけ。256x256
RWBuffer<uint> Back		: register(u1);	// Frame（描画先）。256x256
RWBuffer<uint> Output	: register(u2);	// VdcSelへ渡す。256x240

cbuffer Control : register(b0) {
	uint	TriCount;	// 三角形の数 
	uint	DpCtl;		// Display control register
	uint	PeControl;	// PE control register
	uint	IcMask;		// PE I-C mask register
	uint	ClearZ;		// PE clear z value register
	uint	ClearColor;	// PE clear color value register
	int		ShiftY;		// EVB - VCE表示開始ラスター。正で下へ	
};

// PE control register 
#define	PE_CR_FLSHC			(1 << 0)	// Flash color
#define	PE_CR_FLSHI			(1 << 1)	// Flash intensity
#define	PE_CR_RFOG			(1 << 2)	// R-FOG 
#define	PE_CR_FOG			(1 << 3)	// Fog mode
#define	PE_CR_TLM			(1 << 4)	// Texture light mode
#define	PE_CR_TLEN			(1 << 5)	// Texture light enable
#define	PE_CR_DZD			(1 << 6)	// Dither disable
#define	PE_CR_PES			(1 << 7)	// PE sync
#define	PE_CR_OLEN			(1 << 8)	// Overlay enable
#define	PE_CR_ZCAT			(1 << 9)	// Z Compare Always True
#define	PE_CR_C12M			(1 << 10)	// Color 12bit mode
#define	PE_CR_WDM			(1 << 11)	// Wide display mode
#define	PE_CR_SDW			(1 << 12)	// Shadow mode
#define	PE_CR_RSDW			(1 << 13)	// Reversed shadow
#define	PE_CR_FWOZ			(1 << 14)	// Fog without Z
#define	PE_CR_SSFT			(1 << 15)	// Shadow bit shift
 


// 辺の関数。点(x,y)が辺a->bのどちら側か 
int Edge(int2 a, int2 b, int2 p)
{
	return ((b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x));
}

// エントリ 
[numthreads(256, 1, 1)]
void main(
	uint3 GTid : SV_GroupThreadID,
	uint3 GId  : SV_GroupID)
{
	uint x = GTid.x;
	uint y = GId.y;
	bool Wide = (PeControl & PE_CR_WDM) != 0;
	bool IndexMode = (PeControl & PE_CR_C12M) != 0;
	uint pos = y * 256 + x;

	// フロントバッファをビデオ出力
	if (y < 240) {
		int sy = (int)y - ShiftY;
		uint sx = (x * (Wide ? 320 : 256)) >> 8;
		uint o = 0;

		if ((sy >= 0) && (sy < (Wide ? 200 : 240))) {

			// アドレス計算 
			uint at = (sx > 255) ? ((sy / 4 + 200) * 256 + (sx - 256) + (sy % 4) * 64) : (sy * 256 + sx);

			uint c = Front[at] & 0xfff;
			uint hole = ~IcMask & 0xfff;				// ic maskの0のビット（IとCの間）
			uint low = (1u << firstbitlow(hole)) - 1;	// Cのビット
			bool ic = (IndexMode == 0) && (hole != 0);
			o = ic ? ((c & low) | ((c >> 3) & ~low & 0x1ff)) : (c & 0x1ff);
		}
		Output[pos] = o;
	}

	// 描画。物理座標から論理座標へ戻す
	int2 p = int2(x, y);
	if (Wide) {
		if (y >= 250) {
			return;
		}
		if (y >= 200) {
			p = int2(256 + (x & 63), (y - 200) * 4 + (x >> 6));
		}
	}
	else if (y >= 240) {
		return;
	}

	uint color = Back[pos];
	for (uint i = 0; i < TriCount; i++) {
		TRIANGLE t = Tris[i];
		int e0 = Edge(int2(t.p[0].dx, t.p[0].dy), int2(t.p[1].dx, t.p[1].dy), p);
		int e1 = Edge(int2(t.p[1].dx, t.p[1].dy), int2(t.p[2].dx, t.p[2].dy), p);
		int e2 = Edge(int2(t.p[2].dx, t.p[2].dy), int2(t.p[0].dx, t.p[0].dy), p);
		bool inside = ((e0 >= 0) && (e1 >= 0) && (e2 >= 0)) || ((e0 <= 0) && (e1 <= 0) && (e2 <= 0));
		bool inBox = all(p >= int2(t.minX, t.minY)) && all(p <= int2(t.maxX, t.maxY));
		if ((t.area != 0) && inside && inBox) {
			color = t.p[0].c & 0xfff;
		}
	}
	Back[pos] = color;
}

