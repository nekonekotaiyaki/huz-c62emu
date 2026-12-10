// コンピュートシェーダー 
// KING BG面ラスタライザー
//
// BG面処理部（CPU）がKRAMから取り出したグループから、1画面分（256x240）のPixelKingを作る。
// デコード、微スクロール、透明、BG面のプライオリティを行う。手順は emu/c6272/c6272_bgpixel.cpp と同じ。
//
// PixelKing: bit31=1ダイレクト(YUV888)、bit30-28=勝った面、パレットはbit7-0（0=透明）。
//            4色=(バンク<<2)|画素、16色=(バンク<<4)|画素、256色=画素。0=透明。
//
// ラインバッファ（1ラスター = LINE_UINTS 個の uint）
//   IKingRasterizer::BGLINE をそのまま（memcpy）置く。リトルエンディアン。
//   [(面*33 + グループ)*8 + 0..3] w[0..7]（2ワード/uint。偶数番が下位16bit）
//   [(面*33 + グループ)*8 + 4..5] sub[0..7]（1バイト/画素）
//   [(面*33 + グループ)*8 + 6..7] bank[0..7]（1バイト/画素）
//   [1056] BG面形式(REG.10)（下位16bit）、BGプライオリティ(REG.12)（上位16bit）
//   [1057] 微スクロール（面ごと8bit、面0が最下位）
//
// Dispatch(1,240,1) numthreads(256,1,1)

#define	LINE_UINTS		(1058)
#define	HEADER_UINTS	(1056)
#define	GROUP_UINTS		(8)
#define	GROUPS			(33)
#define	PLANES			(4)
#define	PRI_RSW			(0x1000)
#define	PIXEL_DIRECT	(0x80000000)

// バッファ 
RWBuffer<uint>	PixelKing	: register(u0);
RWBuffer<uint>	BgLines		: register(u1);

// グループの w[k] 
uint groupWord(uint base, uint k)
{
	uint v = BgLines[base + (k >> 1)];
	return ((k & 1) != 0) ? (v >> 16) : (v & 0xffff);
}

// エントリ 
[numthreads(256, 1, 1)]
void main(uint3 GTid : SV_GroupThreadID, uint3 GId : SV_GroupID)
{
	uint raster = GId.y;
	uint x = GTid.x;
	uint lineBase = raster * LINE_UINTS;

	uint header = BgLines[lineBase + HEADER_UINTS];
	uint modeReg = header & 0xffff;
	uint priReg = header >> 16;
	uint fineReg = BgLines[lineBase + HEADER_UINTS + 1];
	bool rsw = (priReg & PRI_RSW) != 0;

	uint j = x >> 3;
	uint i = x & 7;

	uint bestPrio = 0;
	uint result = 0;

	for (uint p = 0; p < PLANES; p++) {
		uint mode = (modeReg >> (4 * p)) & 0xf;
		uint prio = (priReg >> (3 * p)) & 0x7;

		// 未使用の面 
		bool isInternal = (mode >= 0x1) && (mode <= 0x5);
		bool isExternal = (mode >= 0x9) && (mode <= 0xf);
		if ((prio == 0) || !(isInternal || isExternal)) {
			continue;
		}

		// 同じ優先度なら面番号の小さい方 
		if (prio <= bestPrio) {
			continue;
		}

		// グループと位置 
		bool rot = (p == 0) && rsw;
		uint f = rot ? 0 : ((fineReg >> (8 * p)) & 0x7);
		uint u = i + f;
		uint k = u & 7;
		uint group = (u < 8) ? j : (j + 1);
		uint base = lineBase + (p * GROUPS + group) * GROUP_UINTS;

		uint color = mode & 0x7;
		uint pixel = 0;
		bool transparent = false;

		if (color <= 3) {
			uint bits = 1u << color;
			uint ppw = 16 / bits;
			uint word, sub;
			if (rot) {
				word = groupWord(base, k);
				sub = (BgLines[base + 4 + (k >> 2)] >> (8 * (k & 3))) & 0xff;
			}
			else {
				word = groupWord(base, k / ppw);
				sub = k % ppw;
			}
			uint value = (word >> (16 - bits * (sub + 1))) & ((1u << bits) - 1);
			transparent = (value == 0);
			uint bank = (BgLines[base + 6 + (k >> 2)] >> (8 * (k & 3))) & 0xf;
			if (color == 1) {
				value |= bank << 2;
			}
			else if (color == 2) {
				value |= bank << 4;
			}
			pixel = value;
		}
		else if ((color == 4) || (color == 6)) {
			// 64K Y8 U4 V4 
			uint w = groupWord(base, k);
			uint y = w >> 8;
			transparent = (y == 0);
			pixel = PIXEL_DIRECT | (y << 16) | ((w & 0xf0) << 8) | ((w & 0x0f) << 4);
		}
		else {
			// 16M [Y0:Y1][U:V] 
			uint pr = k & ~1u;
			uint yy = groupWord(base, pr);
			uint uv = groupWord(base, pr + 1);
			uint y = ((k & 1) != 0) ? (yy & 0xff) : (yy >> 8);
			transparent = (y == 0);
			pixel = PIXEL_DIRECT | (y << 16) | uv;
		}

		if (transparent) {
			continue;
		}
		bestPrio = prio;
		result = pixel | (p << 28);
	}

	PixelKing[raster * 256 + x] = result;
}
