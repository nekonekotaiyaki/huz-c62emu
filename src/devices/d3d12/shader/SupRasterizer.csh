// コンピュートシェーダー 
// 7up ラスタライザー
//
// 1画面分（256x240）のドットを作る。
// ドットは9bit。bit8=SPB/BGB（1=スプライト）、bit4-7=パレットバンク、bit0-3=色。
// 値0は透明。
//
// Dispatch(1,240,1) numthreads(256,1,1)

// ラインバッファサイズ 
#define	SP_LINEBUFF_SIZE	(1024)
#define	BG_LINEBUFF_SIZE	(1024 >> 3)

// BGバッファのエリア 
// 必要な最小値は44（7MHzの344ドット/8+1）。適当に8の倍数で48
#define	BG_CHARS_MAX		(48)				
#define	BG_COLOR_WORDS		(BG_CHARS_MAX >> 3)
#define	BG_HEADER			(BG_CHARS_MAX + BG_COLOR_WORDS)

// スクリーン情報 
#define	DOT_SCALE_5MHz		(256)
#define	DOT_SCALE_7MHz		(320)

// バッファ 
RWBuffer<uint>	Dots : register(u0);
RWBuffer<uint>	SpLineBuffs : register(u1);
RWBuffer<uint>	BgLineBuffs : register(u2);
 
// エントリ 
[numthreads(256, 1, 1)]
void main(uint3 GTid : SV_GroupThreadID, uint3 GId : SV_GroupID)
{
	uint raster = GId.y;			// 現在のラスター  
	uint dot = GTid.x;				// ラスタ上のドット位置 
	uint pos = raster * 256 + dot;	// ピクセル位置 

	// スクリーン情報 
	uint bgBase = raster * BG_LINEBUFF_SIZE;
	uint bgHeader = BgLineBuffs[bgBase + BG_HEADER];
	uint scrollx = bgHeader & 0x7;			// BXR端数 
	uint width = (bgHeader >> 8) & 0xff;	// 表示幅（キャラ単位）
	bool dc7 = (bgHeader >> 16) != 0;		// 7MHzのドットクロック  

	// ドットの位置を求める 
	// CAUTION: VCEの取り込み開始位置はマニュアルに記述がない。7UPの表示開始と仮定している。
	// 表示幅(HDW)が取り込み幅より小さければ右が空き、大きければ右が切れる 
	uint scale = dc7 ? DOT_SCALE_7MHz : DOT_SCALE_5MHz;
	int d = (int)((dot * scale) >> 8);
	if (d >= (int)(width * 8)) {
		Dots[pos] = 0x100;	// VD8=1, VD7-0=0
		return;
	}

	// 幅256ドットにスケーリングされた開始ドット位置 
	uint src = (uint)d;

	// BG
	uint bgdot = src + scrollx;
	uint chr = bgdot >> 3;
	uint x = bgdot & 0x7;
	uint bg = 0;
	if (chr < BG_CHARS_MAX) {
		uint cg = BgLineBuffs[bgBase + chr];
		uint cg0 = cg & 0xffff;
		uint cg1 = cg >> 16;
		uint shift = 0x7 - x;	// プレーンのドット位置 
		uint color = (((cg0 >> (shift + 0)) & 1) << 0)
				   | (((cg0 >> (shift + 8)) & 1) << 1)
				   | (((cg1 >> (shift + 0)) & 1) << 2)
				   | (((cg1 >> (shift + 8)) & 1) << 3);
		uint index = bgBase + BG_CHARS_MAX + (chr >> 3);
		uint bank = (BgLineBuffs[index] >> ((chr & 0x7) * 4)) & 0xf;
		bg = (color != 0) ? ((bank << 4) | color) : 0;	// VD7-4=バンク、VD3-0=色 
	}

	// スプライトドット  
	uint sp = SpLineBuffs[raster * SP_LINEBUFF_SIZE + src] & 0x1ff;
	
	// 合成する。SPBP=1のスプライトはBGより前。SPBG=0でもBGが透明ならスプライト 
	bool spDispon= (sp & 0xf) != 0;
	bool spFront = (sp & 0x100) != 0;
	Dots[pos] = (spDispon && (spFront || bg == 0)) ? sp : bg;
}
 
