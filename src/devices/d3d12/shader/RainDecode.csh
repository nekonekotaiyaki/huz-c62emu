// コンピュートシェーダー 
// RAINBOW IDCT + 画素パック（DCT ブロック用）
//
// c6271 が逆量子化した係数から、16 ラスターブロック（256x16）の画素を作ってスロットバッファに置く。
// 手順は huz-c62tool/imageviewer の idct_cs / pack_cs と同じ。
//   画素 = clamp(IDCT + 補正値, 0, 255)。補正値は通常 0x80、NRL のときは NR レジスタ ^ 0x80
//   色差は 2x2 画素で共有（最近傍。HuC6271 の出力が Y,Y,U,V の繰り返しのため）
//
// CAUTION: IDCT の精度と丸めは HuC6271 の内部演算と一致しているとは限らない（float で計算）
//
// 入力は pending 配列の b 番目（1 フレームの間にラッチされたブロックの順）。
// Dispatch(16, RAIN_MAX_PENDING, 1) numthreads(8,8,6)

#define	RAIN_SLOT_PIXELS	(4096)
#define	PI					(3.14159265358979f)

// Ctrl[0]=pending 数、Ctrl[4 + b*4 + 0]=slot、+1=kind(0=DCT,1=RLE)、+2=fts、+3=pltBits 
RWBuffer<uint>	Ctrl		: register(u0);
RWBuffer<uint>	Coef		: register(u1);		// float のビット。[b][16 MCU][6 面][64]
RWBuffer<uint>	Corr		: register(u2);		// [b*16 + mcu] = (Y<<16)|(U<<8)|V
RWBuffer<uint>	SlotPix		: register(u3);		// [slot][4096]

groupshared float PlaneBuff[6][8][8];
groupshared float OutBuff[6][8][8];

float cosOf(uint i, uint u)
{
	return cos(((2.0f * i + 1.0f) * u * PI) / 16.0f);
}

[numthreads(8, 8, 6)]
void main(uint3 GTid : SV_GroupThreadID, uint3 GId : SV_GroupID, uint gi : SV_GroupIndex)
{
	uint mcu = GId.x;
	uint b = GId.y;
	uint x = GTid.x;
	uint y = GTid.y;
	uint z = GTid.z;

	// UAV の値で分岐すると、コンパイラは「スレッドごとに違う」とみなす。
	// バリアの前で return できないので、無効なグループも最後までバリアを通し、書き込みだけ止める 
	uint numBlocks = Ctrl[0];
	bool active = (b < numBlocks);
	uint kind = active ? Ctrl[4 + b * 4 + 1] : 1;
	uint slot = active ? Ctrl[4 + b * 4 + 0] : 0;
	active = active && (kind == 0);

	uint base = ((b * 16) + mcu) * 6 * 64;
	float coef = 0.0f;
	if (active) {
		coef = asfloat(Coef[base + (z * 64) + (y * 8) + x]);
	}
	PlaneBuff[z][y][x] = coef;
	GroupMemoryBarrierWithGroupSync();

	// 横 
	float sum = 0.0f;
	for (uint u = 0; u < 8; u++) {
		float cu = (u == 0) ? 0.353553390593273f : 0.5f;
		sum += cu * PlaneBuff[z][y][u] * cosOf(x, u);
	}
	OutBuff[z][y][x] = sum * 2.0f;
	GroupMemoryBarrierWithGroupSync();

	// 縦 
	sum = 0.0f;
	for (uint v = 0; v < 8; v++) {
		float cv = (v == 0) ? 0.353553390593273f : 0.5f;
		sum += cv * OutBuff[z][v][x] * cosOf(y, v);
	}
	PlaneBuff[z][y][x] = sum * 2.0f;
	GroupMemoryBarrierWithGroupSync();

	// パック。MCU = 16x16 画素。面 0=左上、1=左下、2=右上、3=右下 
	if (active && (gi < 256)) {
		uint px = gi & 15;
		uint py = gi >> 4;
		uint plane = ((px >> 3) << 1) | (py >> 3);
		uint lx = px & 7;
		uint ly = py & 7;
		uint uvy = ((plane & 1) * 4) + (ly >> 1);
		uint uvx = ((plane >> 1) * 4) + (lx >> 1);

		float Y = PlaneBuff[plane][ly][lx];
		float U = PlaneBuff[4][uvy][uvx];
		float V = PlaneBuff[5][uvy][uvx];

		uint c = Corr[(b * 16) + mcu];
		int cy = (int)((c >> 16) & 0xff);
		int cu = (int)((c >> 8) & 0xff);
		int cv = (int)(c & 0xff);

		uint data = (clamp((int)floor(Y + 0.5f) + cy, 0, 255) << 16)
				  | (clamp((int)floor(U + 0.5f) + cu, 0, 255) << 8)
				  | (clamp((int)floor(V + 0.5f) + cv, 0, 255) << 0);
		SlotPix[(slot * RAIN_SLOT_PIXELS) + (py * 256) + (mcu * 16) + px] = data;
	}
}
