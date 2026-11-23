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
//       マニュアルでは、C成分はプリミティブの最後の頂点の色コードを全体に使い、
//       I（明度）は頂点のIを補間する（I-Cカラーモード時）。頂点の選び方とIの補間は、
//       法線付きプリミティブ（VG/VF）の実装時に直す。
// TODO: 面積0（RJM=1）の線・点描画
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

// PEの処理（C++のAurFrameProcess::PE_PROCESSと同じ並び。104バイト）
//   kind=0 三角形。maskはPE mask register、peTargetはPE target register、
//          peControlはPE control register、clearZはPE clear Z value register、
//          dpctlはDisplay control register（積んだ時点の値）
//   kind=1 クリア。maskはPE clear mask register、clearColorはPE clear color value register（16bit）、
//          clearZはPE clear Z value register
//   kind=2 PVLD（ピクセルバリッドフラグ）を全画素「未描画」にする（Hidden clear）
//   bufferは描き込み先のバッファ（0/1）
struct PE_PROCESS {
	uint		kind;
	uint		buffer;
	uint		mask;
	uint		peTarget;
	uint		peControl;
	uint		dpctl;
	uint		clearColor;
	uint		clearZ;
	TRIANGLE	tri;
};

#define	PE_PROCESS_TRIANGLE	(0)
#define	PE_PROCESS_CLEAR	(1)
#define	PE_PROCESS_INVALIDATE	(2)

// Display bufferのPVLD（Pixel valid flag）。bit13:12
// CAUTION: PVLDの2bitが何に対応するかは、マニュアルに記述がない。
//			ここでは、DisplayとZで別々のフラグとし、PE target registerのWBEN[1..0]と同じ並びで、
//			PVLD[1]=Z bufferの有効、PVLD[0]=Display bufferの有効とする。
//			フラグは、それぞれの書き込み（WBEN）で立つ
#define	PVLD_D				(1 << 12)	// PVLD[0]。Display bufferの画素が描かれた
#define	PVLD_Z				(1 << 13)	// PVLD[1]。Z bufferの値が書かれた
#define	PVLD_MASK			(PVLD_D | PVLD_Z)

// PE target registerのWBEN（Write Buffer Enable）
#define	PE_TARGET_WBEN_D	(1 << 1)	// WBEN[0]。Display bufferへの書き込み許可
#define	PE_TARGET_WBEN_Z	(1 << 2)	// WBEN[1]。Z bufferへの書き込み許可

// Display control registerのHCE（Hidden Clear Enable）
#define	DPCTL_HCE			(1 << 7)

// PE control registerのZCAT
#define	PE_CONTROL_ZCAT		(1 << 9)	// Z比較を常に真にする

StructuredBuffer<PE_PROCESS>	Processes : register(t0);
RWBuffer<uint> Buff0	: register(u0);	// Frame Buffer 0。256x256
RWBuffer<uint> Buff1	: register(u1);	// Frame Buffer 1。256x256
RWBuffer<uint> ZBuff	: register(u2);	// Z Buffer。256x256、16bit（単一バッファ。0x0000が最遠）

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
	uint zbuf = ZBuff[pos];

	for (uint i = First; i < First + Count; i++) {
		PE_PROCESS e = Processes[i];
		uint t = e.buffer & 1;

		uint mask = e.mask & 0xffff;
		if (e.kind == PE_PROCESS_CLEAR) {

			// マスクが1のビットだけクリアされる。0のビットは前の値が残る。
			// clear maskはDisplay bufferだけに効く。Z bufferは全ビットがclearZになる 
			color[t] = (color[t] & ~mask) | (e.clearColor & mask);
			zbuf = e.clearZ & 0xffff;
		}
		else if (e.kind == PE_PROCESS_INVALIDATE) {

			// Hidden clear。画素の色は触らず、PVLDだけを「未描画」にする 
			color[t] = color[t] & ~PVLD_MASK;
		}
		else if (valid) {
			TRIANGLE tri = e.tri;
			int e0 = Edge(int2(tri.p[0].dx, tri.p[0].dy), int2(tri.p[1].dx, tri.p[1].dy), p);
			int e1 = Edge(int2(tri.p[1].dx, tri.p[1].dy), int2(tri.p[2].dx, tri.p[2].dy), p);
			int e2 = Edge(int2(tri.p[2].dx, tri.p[2].dy), int2(tri.p[0].dx, tri.p[0].dy), p);
			bool inside = ((e0 >= 0) && (e1 >= 0) && (e2 >= 0)) || ((e0 <= 0) && (e1 <= 0) && (e2 <= 0));
			bool inBox = all(p >= int2(tri.minX, tri.minY)) && all(p <= int2(tri.maxX, tri.maxY));
			if ((tri.area != 0) && inside && inBox) {

				// 画素のZ。頂点のZ（デバイス座標。TEでクリップ済みで0〜65535）を、辺の関数から求めた重みで
				// 線形補間し、小数部は切り捨てる。
				// 頂点0を基準にした差で計算するので、Zが同じ頂点の三角形はそのZになる。
				// CAUTION: 画素ごとのZの補間方法は、マニュアルに記述がない 
				float sum = (float)(e0 + e1 + e2);
				float dz1 = (float)(tri.p[1].z - tri.p[0].z);
				float dz2 = (float)(tri.p[2].z - tri.p[0].z);
				uint zs = (uint)((float)tri.p[0].z + ((float)e2 * dz1 + (float)e0 * dz2) / sum);

				// Z比較（1.6.1）。Zd <= Zs ならZsの画素が手前で、等しいときも通る（後から描いたほうが残る）。
				// ZCAT=1のときは比較せず、常に通す。
				// CAUTION: ZCAT=0でWBEN[1]（Z buffer書き込み許可）=0の組み合わせは、Z bufferへの
				//			アクセスが禁止され、描画動作が不定になる（3.6.9.2）。ここでは、Z bufferの値を
				//			そのまま使って比較する 
				// Hidden clear（HCE=1）のとき、PVLDが「未描画」の画素は、Z bufferの値ではなく、
				// PE clear Z value registerの値と比較する（Zがクリアされた扱い）。
				// CAUTION: 未描画の画素のZをclear Zとみなすのは、マニュアルに記述がない
				//			（HCEはZ比較の動作を指定する、とだけある）。Zの有効はPVLD[1]で判定する 
				uint zd = zbuf;
				if (((e.dpctl & DPCTL_HCE) != 0) && ((color[t] & PVLD_Z) == 0)) {
					zd = e.clearZ & 0xffff;
				}
				bool zPass = ((e.peControl & PE_CONTROL_ZCAT) != 0) || (zd <= zs);
				if (zPass) {
					// 書き込むビットと値。PE mask registerでビットごとにマスクされる。
					// Display bufferへの書き込み：色（下位12bit）、上位4bitの1111のうち、オーバーレイ（bit15:14）と
					//   PVLD[0]（bit12）。Z bufferへの書き込み：PVLD[1]（bit13）。
					// WBEN=11のときは、3D描画のピクセルの上位4bitが1111になる 
					uint wbits = 0;
					uint wval = 0;
					if ((e.peTarget & PE_TARGET_WBEN_D) != 0) {
						wbits |= 0xdfff;
						wval |= 0xd000 | (tri.p[0].c & 0xfff);
					}
					if ((e.peTarget & PE_TARGET_WBEN_Z) != 0) {
						wbits |= PVLD_Z;
						wval |= PVLD_Z;
						zbuf = zs;
					}
					wbits &= mask;
					color[t] = (color[t] & ~wbits) | (wval & wbits);
				}
			}
		}
	}
	Buff0[pos] = color[0];
	Buff1[pos] = color[1];
	ZBuff[pos] = zbuf;
}

