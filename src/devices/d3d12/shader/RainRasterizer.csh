// コンピュートシェーダー 
// RAINBOW ラスタライザー（出力パス）
//
// スロットバッファ（伸長済みの 16 ラスターブロック）から、PixelRainbow（256x240）を作る。
// ラスターごとに c6271 が渡した情報（表示ブロック、ブロック内の行、SCX、CHR、フィルタ）で出力する。
//
// PixelRainbow: bit31=1 ダイレクト(YUV888)。0 のときはパレットコードで、0=透明。
//
// フィルタ（R01 FTS=1 のブロックのみ。RLE は対象外）
//   A: ブロック内、8 ラスター目の境界（行 7/8）の垂直フィルタ 
//   B: ブロック間（行 15 と次ブロックの行 0）の垂直フィルタ。c6271 が filterB を指示したラスターだけ 
//   C: 8 ドットブロック間の水平フィルタ 
//   D: 円筒の継ぎ目（画素 255/0）の水平フィルタ。CHR=1 のときだけ 
// CAUTION: フィルタ係数は資料にない。境界の 2 画素を平均する暫定の 2 タップ 
//
// Dispatch(1, 240, 1) numthreads(256,1,1)

#define	RAIN_SLOT_PIXELS	(4096)
#define	RAIN_TOP_LINE		(22)
#define	RAIN_KIND_RLE		(1)
#define	PIXEL_DIRECT		(0x80000000)

RWBuffer<uint>	PixelRainbow	: register(u0);
RWBuffer<uint>	SlotPix			: register(u1);
RWBuffer<uint>	SlotMeta		: register(u2);		// [slot*4] kind、+1 fts 
RWBuffer<uint>	Rasters			: register(u3);		// [raster*8] slot,row,scx,cyl,filterB,nextSlot,hsr,0 

uint pixAt(uint slot, uint row, uint sx)
{
	return SlotPix[(slot * RAIN_SLOT_PIXELS) + (row * 256) + sx];
}

uint avg(uint a, uint b)
{
	uint y = (((a >> 16) & 0xff) + ((b >> 16) & 0xff) + 1) >> 1;
	uint u = (((a >> 8) & 0xff) + ((b >> 8) & 0xff) + 1) >> 1;
	uint v = ((a & 0xff) + (b & 0xff) + 1) >> 1;
	return (y << 16) | (u << 8) | v;
}

// 垂直フィルタ A/B 
uint fetchV(uint slot, uint row, uint sx, bool filterB, uint nextSlot)
{
	uint p = pixAt(slot, row, sx);
	if (row == 7) {
		p = avg(p, pixAt(slot, 8, sx));
	}
	else if (row == 8) {
		p = avg(p, pixAt(slot, 7, sx));
	}
	else if ((row == 15) && filterB) {
		p = avg(p, pixAt(nextSlot, 0, sx));
	}
	return p;
}

[numthreads(256, 1, 1)]
void main(uint3 GTid : SV_GroupThreadID, uint3 GId : SV_GroupID)
{
	uint x = GTid.x;
	uint y = GId.y;
	uint outPos = (y * 256) + x;

	uint r = (y + RAIN_TOP_LINE) * 8;
	int slotI = (int)Rasters[r + 0];
	if (slotI < 0) {
		PixelRainbow[outPos] = 0;
		return;
	}
	uint slot = (uint)slotI;
	uint row = Rasters[r + 1];
	int scx = (int)Rasters[r + 2];
	bool cyl = (Rasters[r + 3] != 0);
	bool filterB = (Rasters[r + 4] != 0);
	uint nextSlot = Rasters[r + 5];

	// 出力 x は data[SCX + x] を読む。円筒なら 256 でラップ、そうでなければ範囲外は透明 
	int sxI = (int)x + scx;
	if (cyl) {
		sxI = sxI & 255;
	}
	else if ((sxI < 0) || (sxI > 255)) {
		PixelRainbow[outPos] = 0;
		return;
	}
	uint sx = (uint)sxI;

	// パレット画像 
	if (SlotMeta[(slot * 4) + 0] == RAIN_KIND_RLE) {
		PixelRainbow[outPos] = pixAt(slot, row, sx);
		return;
	}

	// フルカラー 
	bool fts = (SlotMeta[(slot * 4) + 1] != 0);
	uint p;
	if (!fts) {
		p = pixAt(slot, row, sx);
	}
	else {
		p = fetchV(slot, row, sx, filterB, nextSlot);
		int nx = -1;
		if ((sx & 7) == 7) {
			nx = (sx == 255) ? (cyl ? 0 : -1) : (int)sx + 1;
		}
		else if ((sx & 7) == 0) {
			nx = (sx == 0) ? (cyl ? 255 : -1) : (int)sx - 1;
		}
		if (nx >= 0) {
			p = avg(p, fetchV(slot, row, (uint)nx, filterB, nextSlot));
		}
	}
	PixelRainbow[outPos] = PIXEL_DIRECT | (p & 0xffffff);
}
