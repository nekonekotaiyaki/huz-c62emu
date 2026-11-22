// コンピュートシェーダー 
// Aurora フレームプロセス 
//
// PEのバッファプロセス。キューのPE_PROCESS（三角形とクリア）を、順番にFrameのバッファへ適用する。
// 1スレッドが物理1画素。他のスレッドの画素は読み書きしない。
// ビデオ出力（Frameのfrontを読む処理）は AurRasterizer.csh が行う。
//
// 320x200モードのFrameの物理アドレス（マニュアル）
//   x>255: x'=(x-256)+(y%4)*64, y'=y/4+200
//   描画は、物理1ピクセルを1スレッドとし、論理座標へ逆変換して判定する。
//
// TODO: 描画の色は頂点0の12bitをそのまま塗る（フラット）。
//       頂点ごとのIの補間は、法線付きプリミティブ（VG/VF）の実装時に入れる。
// TODO: Z比較・Z書き込み（Z bufferを足す。クリアはPE_PROCESS_CLEARのclearZで、色と一緒に行う）、
//       PE mask register、面積0（RJM=1）の線・点描画
//
// Dispatch(1,256,1) numthreads(256,1,1)

// 頂点データ（C++のAurFrameProcess::TRIANGLE::POINTと同じ並び。cは下位16bit）
struct POINT {
	int	dx;	
	int	dy;
	int z;
	uint c;
};

// 三角形（C++のAurFrameProcess::TRIANGLEと同じ並び。72バイト）
struct TRIANGLE {
	POINT	p[3];
	int		minX;
	int		minY;
	int		maxX;
	int		maxY;
	uint	area;
	uint	pixels;
};

// PEの処理（C++のAurFrameProcess::PE_PROCESSと同じ並び。92バイト）
//   kind=0 三角形。maskはPE mask register 
//   kind=1 クリア。maskはPE clear mask register、clearColorはPE clear color value register（16bit）
//   targetは描き込み先のバッファ（0/1）
struct PE_PROCESS {
	uint		kind;
	uint		target;
	uint		mask;
	uint		clearColor;
	uint		clearZ;
	TRIANGLE	tri;
};

#define	PE_PROCESS_TRIANGLE	(0)
#define	PE_PROCESS_CLEAR	(1)

StructuredBuffer<PE_PROCESS>	Processes : register(t0);
RWBuffer<uint> Buff0	: register(u0);	// Frame Buffer 0。256x256
RWBuffer<uint> Buff1	: register(u1);	// Frame Buffer 1。256x256

cbuffer Control : register(b0) {
	uint	First;		// 適用する処理の先頭 
	uint	Count;		// 適用する処理の数 
	uint	Wide;		// 1=320x200モード（PE controlのWDM）
};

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
	uint pos = y * 256 + x;

	// 物理座標から論理座標へ戻す。描画対象外の画素は、クリアだけ受ける。
	// 320x200モードの物理の行は、x<256の部分が0〜199行、x>=256の部分の折り返しが200〜249行
	// （論理y=0〜199 → y'=y/4+200 = 200〜249）。250行以降は、どの論理座標にも対応しない 
	bool valid = true;
	int2 p = int2(x, y);
	if (Wide != 0) {
		if (y >= 250) {
			valid = false;
		}
		else if (y >= 200) {
			p = int2(256 + (x & 63), (y - 200) * 4 + (x >> 6));
		}
	}
	else if (y >= 240) {
		valid = false;
	}

	uint color[2];
	color[0] = Buff0[pos];
	color[1] = Buff1[pos];

	for (uint i = First; i < First + Count; i++) {
		PE_PROCESS e = Processes[i];
		uint t = e.target & 1;

		uint mask = e.mask & 0xffff;
		if (e.kind == PE_PROCESS_CLEAR) {

			// マスクが1のビットだけクリアされる。0のビットは前の値が残る 
			color[t] = (color[t] & ~mask) | (e.clearColor & mask);
		}
		else if (valid) {
			TRIANGLE tri = e.tri;
			int e0 = Edge(int2(tri.p[0].dx, tri.p[0].dy), int2(tri.p[1].dx, tri.p[1].dy), p);
			int e1 = Edge(int2(tri.p[1].dx, tri.p[1].dy), int2(tri.p[2].dx, tri.p[2].dy), p);
			int e2 = Edge(int2(tri.p[2].dx, tri.p[2].dy), int2(tri.p[0].dx, tri.p[0].dy), p);
			bool inside = ((e0 >= 0) && (e1 >= 0) && (e2 >= 0)) || ((e0 <= 0) && (e1 <= 0) && (e2 <= 0));
			bool inBox = all(p >= int2(tri.minX, tri.minY)) && all(p <= int2(tri.maxX, tri.maxY));
			if ((tri.area != 0) && inside && inBox) {

				// 3D描画のピクセルは、下位12bitが色、上位4bitは常に1111。
				// Display bufferへの書き込みは、PE mask registerでビットごとにマスクされる 
				uint pixel = 0xf000 | (tri.p[0].c & 0xfff);
				color[t] = (color[t] & ~mask) | (pixel & mask);
			}
		}
	}
	Buff0[pos] = color[0];
	Buff1[pos] = color[1];
}

