// コンピュートシェーダー 
// New鉄観音 ビデオカラーエンコード 
//
// 出力の横幅は1024。5MHzの1/4ドットを単位にする（5MHzの1ドットが4、7MHzの1ドットが3）。
//   5MHz : どの面も256ドット。1ドットずつ計算する 
//   7MHz : VDCだけが341.33ドット。KINGとRAINBOWは256ドット。
//          境目が合わないので、実機と同じ1/4ドット（21MHz）ずつ計算する 
//
// Dispatch(4,240,1) numthreads(256,1,1)

// レジスタ 
struct REG {
	uint R[0x16];	// R00-R15
};

// ゲートイン 
struct VCE_INPUT {
	bool transparent;
	uint data;
};

// レイヤーデータ 
struct LAYER {
	int value;		// プライオリティ値。透明/非表示なら-1
	uint data;
	uint bleShift;	// BLEの2bitフィールドのシフト値 
	uint kind;		// デバイスの種類 
	bool isSp;		// kind==DEV_VDC
	uint spBank;	// kind==DEV_VDC && isSp
};

// 書き込み先 
RWTexture2D<uint> OutBuff : register(u0);

// ピクセル面 
RWBuffer<uint> PixelVdc : register(u1);
RWBuffer<uint> PixelKing : register(u2);
RWBuffer<uint> PixelRainbow : register(u3);

// パレットRAM 
RWBuffer<uint> PlttRAM : register(u4);


// ラスターごとのレジスタ値 
StructuredBuffer<REG>	RegsPerRaster : register(t0);

// デバイスの種類の定義 
#define	DEV_VDC		0
#define	DEV_KING	1
#define	DEV_RAINBOW	2

// 画面の大きさ。横は、5MHzの1/4ドットの単位 
#define	SCREEN_W		(1024)
#define	DOT_W_5MHz		(4)
#define	DOT_W_7MHz		(3)
#define	KING_DOTS		(256)	// KINGとRAINBOWの、1ラインのドット数 
#define	VDC_DOTS_MAX	(342)	// VDCの、1ラインのドット数（7MHzのとき）

//--------------------------------------------------------------------------------------------------
// yuv888にパックする 
uint yuvOf(uint y, uint u, uint v)
{
	return (y << 16) | (u << 8) | v;
}
// yuv844のuvの下位4bitを0埋めしてyuv888にする 
void unpackPalette(uint color, out uint y, out uint u, out uint v)
{
	y = (color >> 8) & 0xff;
	u = (color & 0xf0);
	v = (color & 0x0f) << 4;
}

// カラーパレットアドレスを求める。オフセットレジスタの値は、2倍して足す。511を超えた分は、0番地に続く 
uint paletteAddress(uint index, uint offset)
{
	return (index + (offset << 1)) & 0x1ff;
}

//--------------------------------------------------------------------------------------------------
// VDC
VCE_INPUT decodeVdc(uint pos, uint pltt_addr, REG r, out bool isSp, out uint spBank)
{
	uint data = PixelVdc[pos];
	uint CR = r.R[0x00];
	uint CPO1 = r.R[0x04];
	uint PRI1 = r.R[0x08];

	// 70A, 70B
	uint a = data & 0x1ff;
	uint b = (data >> 9) & 0x1ff;
	uint vdb = b & 0x80;

	// パレットインデックス 
	// デフォルトは上位vdc（70A）。抜け色なら下位（70B）
	uint index = a;
	uint winSrc = a;
	if ((index & 0xff) == 0) {
		index = b;
		winSrc = b;
	}

	// ゲートイン処理 
	VCE_INPUT input;

	// C6273
	// VDCSELフラグをここに書き込んでおく 
	// C6273は、下位VDCと置き換えられる。 
	if (data & 0x80000000) {

		// プライオリティはsp>bgで連続していること。違う場合は表示しない 
		uint bgPri = PRI1 & 0x07;
		uint spPri = (PRI1 >> 4) & 0x07;
		bool auroraValid = ((bgPri + 1) == spPri);

		// 透明チェック 
		input.transparent = (index == 0) || !auroraValid;

		// 9bitカラーのためパレットオフセットは無視 
		// YUV888にする。UVは下位4bitを0で埋める 
		uint y, u, v;
		unpackPalette(PlttRAM[pltt_addr + index], y, u, v);
		input.data = yuvOf(y, u, v);

		// プライオリティ用のパラメータ 
		// Auroraにはスプライトの概念はない
		isSp = false;
		spBank = 0;

		// 返す 
		return input;
	}

	// プライオリティ情報 
	isSp = (winSrc & 0x100) != 0;	// SPB/BGBビットのチェック 
	spBank = (winSrc >> 4) & 0xf;	// SATBカラーバンク	

	// これより下が通常のC6270 
	uint offset = 0;

	// SP/BGのチェック 1=SP 
	if (isSp) {
		offset = (CPO1 >> 8) & 0xff;
		index &= 0xff;	// VD8を含めない 

		// sp256フラグをチェックして拡張する  
		if ((CR & 0x80) && vdb) {
			index = ((a & 0xf) << 4) | (b & 0xf);
		}
	}
	else {
		offset = CPO1 & 0xff;

		// bg256フラグをチェックして拡張する 
		if ((CR & 0x40) && vdb) {
			index = ((a & 0xf) << 4) | (b & 0xf);
		}
	}

	// 透明かどうか 
	bool transparent = (index == 0);
	
	// パレットをオフセットする 
	index = paletteAddress(index, offset);

	// YUV888をに変換 
	uint y, u, v;
	unpackPalette(PlttRAM[pltt_addr + index], y, u, v);
	input.data = yuvOf(y, u, v);
	input.transparent = transparent;
	return input;
}	

//--------------------------------------------------------------------------------------------------
// KING BG
VCE_INPUT decodeKing(uint pos, uint pltt_addr, REG r, out uint bmgIndex)
{
	uint data = PixelKing[pos];
	uint CLO2 = r.R[0x05];
	uint CLO3 = r.R[0x06];

	// フルカラーかどうか 
	bool direct = (data & 0x80000000) != 0;

	// C6272内でのプライオリティで勝ったBG面の番号 
	bmgIndex = (data >> 28) & 0x7;

	VCE_INPUT input;

	// ダイレクト転送かどうか 
	// 抜け色はY==0
	if (direct) {
		input.data = data & 0xffffff;
		input.transparent = ((input.data >> 16) & 0xff) == 0;
		return input;
	}

	// インデックスを取り出す 
	uint index = data & 0xff;

	// 透明かどうか 
	bool transparent = (index == 0);

	// オフセットを取り出す 
	uint offset = 0;
	if (bmgIndex == 0) {
		offset = CLO2 & 0xff;
	}
	else if (bmgIndex == 1) {
		offset = (CLO2 >> 8) & 0xff;
	}
	else if (bmgIndex == 2) {
		offset = CLO3 & 0xff;
	}
	else if (bmgIndex == 3) {
		offset = (CLO3 >> 8) & 0xff;
	}

	// パレットをオフセットする 
	index = paletteAddress(index, offset);

	// YUV888をに変換 
	uint y, u, v;
	unpackPalette(PlttRAM[pltt_addr + index], y, u, v);
	input.data = yuvOf(y, u, v);
	input.transparent = transparent;
	return input;
}

//--------------------------------------------------------------------------------------------------
// Rainbow
VCE_INPUT decodeRainbow(uint pos, uint pltt_addr, REG r)
{
	uint data = PixelRainbow[pos];
	uint CR = r.R[0x00];
	uint CLO4 = r.R[0x07];
	uint CKY = r.R[0x0a];
	uint CKU = r.R[0x0b];
	uint CKV = r.R[0x0c];

	//  7MHzのドットクロックモードをチェック 
	bool dc7 = (CR & 0x08) != 0;

	// フルカラーかどうか 
	bool direct = (data & 0x80000000) != 0;

	VCE_INPUT input;

	// ダイレクト転送かどうか 
	if (direct) {
		input.data = data & 0xffffff;

		if (dc7) {
			input.transparent = false;	// 7MHzモードのときはクロマキーは無効 
		}
		else {
			uint Y = (input.data >> 16) & 0xff;
			uint U = (input.data >>  8) & 0xff;
			uint V = (input.data >>  0) & 0xff;

			// クロマキーを取り出す 
			uint Yl = CKY & 0xff;
			uint Ul = CKU & 0xff;
			uint Vl = CKV & 0xff;
			uint Yu = (CKY >> 8) & 0xff;
			uint Uu = (CKU >> 8) & 0xff;
			uint Vu = (CKV >> 8) & 0xff;
			input.transparent = 
				((Y <= Yu) && (Y >= Yl)) &&
				((U <= Uu) && (U >= Ul)) &&
				((V <= Vu) && (V >= Vl));
		}
		return input;
	}

	// インデックスモード 
	uint index = data & 0x7f;
	uint offset = CLO4 & 0xff;

	// 透明かどうか 
	bool transparent = (index == 0);

	// パレットをオフセットする 
	index = paletteAddress(index, offset);

	// YUV888をに変換 
	uint y, u, v;
	unpackPalette(PlttRAM[pltt_addr + index], y, u, v);
	input.data = yuvOf(y, u, v);
	input.transparent = transparent;
	return input;
}

//--------------------------------------------------------------------------------------------------
// 確定デバイスのプライオリティ値を返す 
uint getPriorityValue(uint kind, bool isSp, uint bmgIndex, uint PRI1, uint PRI2)
{
	if (kind == DEV_VDC) {
		return int(isSp ? ((PRI1 >> 4) & 0x7) : (PRI1 & 0x7));
	}
	else if (kind == DEV_KING) {
		return int((PRI2 >> (bmgIndex * 4)) & 0x7);
	}

	// DEV_RAINBOW
	return int((PRI1 >> 8) & 0x7);
}

// ブランキングのチェック 
// CRのbit9以降 
bool dispEnabled(uint kind, bool isSp, uint bmgIndex, uint CR)
{
	if (kind == DEV_VDC) {
		return isSp ? (CR & 0x0200) != 0 : (CR & 0x0100) != 0;
	}
	else if (kind == DEV_KING) {
		return (CR & (0x0400 << bmgIndex)) != 0;
	}
	return (CR & 0x4000) != 0;
}

//--------------------------------------------------------------------------------------------------
// U、Vのブレンド。80Hを0とみなした、符号付きの数として計算する。結果は00H〜FFHに収める 
#define	CHROMA_BIAS		(0x1000)	// 途中の値をマイナスにしないために足す数。8の倍数 
uint blendChroma(uint m, uint a, uint n, uint b)
{
	// Windowsのシェーダーコンパイラーを通すと、マイナスの数を8で割るところが、
	// 符号なしの割り算になることがあった（Vが0になるはずの点が、255になる）。
	// そのため、いつもプラスになるように、数を足してから計算する 

	uint sum = m * a + n * b + CHROMA_BIAS - (m + n) * 0x80;

	// マイナスの結果は、0に近い側へ丸める 
	if (sum < CHROMA_BIAS) {
		sum += 7;
	}

	// 足した数を引いて、80Hを中心に戻す 
	uint value = sum / 8;
	uint zero = (CHROMA_BIAS / 8) - 0x80;
	return (value < zero) ? 0 : min(value - zero, 0xff);
}

//--------------------------------------------------------------------------------------------------
// セロファン 
uint blend(uint dataA, uint dataB, uint coefSet, REG r)
{
	// 係数レジスタの取得 
	uint regA = r.R[0x10 + (coefSet - 1) * 2];
	uint regB = r.R[0x10 + (coefSet - 1) * 2 + 1];

	// yuvの係数をm,nに取り出す 
	uint my = (regA >> 8) & 0xf, ny = (regB >> 8) & 0xf;
	uint mu = (regA >> 4) & 0xf, nu = (regB >> 4) & 0xf;
	uint mv = (regA >> 0) & 0xf, nv = (regB >> 0) & 0xf;

	// 入力カラーを取り出す 
	// 重ねる面=A、重ねられる面=B
	uint yA = (dataA >> 16) & 0xff, uA = (dataA >> 8) & 0xff, vA = dataA & 0xff;
	uint yB = (dataB >> 16) & 0xff, uB = (dataB >> 8) & 0xff, vB = dataB & 0xff;

	// ブレンド 
	uint y = min((my * yA + ny * yB) / 8, 0xff);
	uint u = blendChroma(mu, uA, nu, uB);
	uint v = blendChroma(mv, vA, nv, vB);
	return yuvOf(y, u, v);
}

// セロファン設定から係数を取得する 
uint effectiveCoef(LAYER l, uint BLE, uint SPBL)
{
	uint coef = (BLE >> l.bleShift) & 0x3;

	// スプライ面のトセロファンの特殊処理 
	if ((coef != 0) && ((l.kind == DEV_VDC) && l.isSp)) {
		bool spbEnabled = (SPBL & (1 << l.spBank)) != 0;
		if (!spbEnabled) {
			coef = 0;
		}
	}
	return coef;
}

//--------------------------------------------------------------------------------------------------
// RGB変換 
uint3 yuvToRgb(uint y, uint u, uint v)
{
	int yi = int(y);
	int ui = int(u) - 128;
	int vi = int(v) - 128;

	int ri = yi + (vi * 1402) / 1000;
	int gi = yi - (ui * 344136) / 1000000 - (vi * 714136) / 1000000;
	int bi = yi + (ui * 1772) / 1000;

	ri = clamp(ri, 0, 255);
	gi = clamp(gi, 0, 255);
	bi = clamp(bi, 0, 255);
	return uint3(ri, gi, bi);
}

//--------------------------------------------------------------------------------------------------
// プライオリティ演算 
// それぞれスワップ 
void sortLayers3(inout LAYER layers[3])
{
	LAYER t;
	if (layers[0].value < layers[1].value) {
		t = layers[0];
		layers[0] = layers[1];
		layers[1] = t;
	}
	if (layers[1].value < layers[2].value) {
		t = layers[1];
		layers[1] = layers[2];
		layers[2] = t;
	}
	if (layers[0].value < layers[1].value) {
		t = layers[0];
		layers[0] = layers[1];
		layers[1] = t;
	}
}

//--------------------------------------------------------------------------------------------------
// エントリ 
[numthreads(256, 1, 1)]
void main(
	uint3 DTid : SV_DispatchThreadID,
	uint3 GTid : SV_GroupThreadID,
	uint3 GId  : SV_GroupID)
{
	uint dot = DTid.x;		// ラスタ上の位置。5MHzは1ドット、7MHzは1/4ドットの単位 
	uint raster = GId.y;	// 現在のラスター  

	REG r = RegsPerRaster[raster];
	uint CR = r.R[0x00];
	uint PRI1 = r.R[0x08];
	uint PRI2 = r.R[0x09];
	uint BLE = r.R[0x0e];
	uint SPBL = r.R[0x0f];
	uint CCR = r.R[0x0d];

	// 7MHzモードかどうか。計算する単位の幅が決まる 
	bool dc7 = (CR & 0x08) != 0;
	uint dotW = dc7 ? 1 : DOT_W_5MHz;
	if (dot >= (SCREEN_W / dotW)) {
		return;
	}

	// ピクセル位置 
	uint posVdc = raster * VDC_DOTS_MAX + (dc7 ? (dot / DOT_W_7MHz) : dot);
	uint pos = raster * KING_DOTS + (dc7 ? (dot / DOT_W_5MHz) : dot);

	// パレットのラスターオフセット 
	uint pltt_addr = raster * 512;

	uint resultColor;

	// オールブ	ランキング 
	if ((CR & 0x7f00) == 0) {
		resultColor = yuvOf(0x00, 0x80, 0x80);	// 黒 
	}
	else {

		// 受け取る変数 
		bool isSp;
		uint spBank;
		uint bmgIndex;

		// ゲートイン 
		VCE_INPUT vdcIn = decodeVdc(posVdc, pltt_addr, r, isSp, spBank);
		VCE_INPUT kingIn = decodeKing(pos, pltt_addr, r, bmgIndex);
		VCE_INPUT rainbowIn = decodeRainbow(pos, pltt_addr, r);
		
		// 透明フラグにブランキングいれる 
		vdcIn.transparent = vdcIn.transparent || !dispEnabled(DEV_VDC, isSp, 0, CR);
		kingIn.transparent = kingIn.transparent || !dispEnabled(DEV_KING, false, bmgIndex, CR);
		rainbowIn.transparent = rainbowIn.transparent || !dispEnabled(DEV_RAINBOW, false, 0, CR);

		// ソート用レイヤー情報を生成 
		// レイヤーはVDC, King, Rainbowの3面が候補。それぞれにデフォルトデータを入れる  
		LAYER layers[3];

		// VDCを入れておく 
		layers[0].value = vdcIn.transparent ? -1 : getPriorityValue(DEV_VDC, isSp, 0, PRI1, PRI2);
		layers[0].data = vdcIn.data;
		layers[0].bleShift = isSp ? 2 : 0;	// BLE 0,1=bg, 2,3=sp
		layers[0].kind = DEV_VDC;
		layers[0].isSp = isSp;
		layers[0].spBank = spBank;

		// Kingを入れておく 
		layers[1].value = 
			kingIn.transparent ? -1 : getPriorityValue(DEV_KING, false, bmgIndex, PRI1, PRI2);
		layers[1].data = kingIn.data;
		layers[1].bleShift = 4 + (bmgIndex * 2);	// BLE 4,5=bmg0, 6,7=bmg1, 8,9=bmg2, 10,11=bmg3
		layers[1].kind = DEV_KING;
		layers[1].isSp = false;
		layers[1].spBank = 0;

		// Rainbowを入れておく 
		layers[2].value =
			rainbowIn.transparent ? -1 : getPriorityValue(DEV_RAINBOW, false, 0, PRI1, PRI2);
		layers[2].data = rainbowIn.data;
		layers[2].bleShift = 12;	// BLE 12,13
		layers[2].kind = DEV_RAINBOW;
		layers[2].isSp = false;
		layers[2].spBank = 0;

		// プライオリティ演算。
		sortLayers3(layers);	// 降順ソート。layers[0]が最上位になる  

		// 固定カラーフラグのチェック 
		bool celFixedEnabled = !dc7 && ((BLE & 0x4000) != 0);
		
		// フロントセロファンかどうか 
		bool frontCelMode = (BLE & 0x8000) != 0;

		// 固定カラーをYUV888で作る 
		uint fixedY, fixedU, fixedV;	
		unpackPalette(CCR, fixedY, fixedU, fixedV);
		uint fixedColor = yuvOf(fixedY, fixedU, fixedV);

		// セロファン合成
		// 最前面から最背面を背面から描いていく。
		// layer.valueが-1のときは非表示or透明 

		int accum = 0;	// 一度でも処理が走ったかどうか 
		uint blendedColor = 0;

		// 最背面 
		if (layers[2].value >= 0) {
			uint coef = dc7 ? 0 : effectiveCoef(layers[2], BLE, SPBL);

			// バックセロファンが有効、固定カラー有効時のみブレンドする。 
			if (!frontCelMode && celFixedEnabled && (coef != 0)) {
				blendedColor = blend(layers[2].data, fixedColor, coef, r);
			}
			else {
				blendedColor = layers[2].data;
			}
			accum++;
		}

		// layers[1] → layers[0]の順で重ねる 
		[unroll]
		for (int i = 1; i >= 0; i--) {
			if (layers[i].value >= 0) {
				uint coef = dc7 ? 0 : effectiveCoef(layers[i], BLE, SPBL);

				// 自分のセロファンがONで、ブレンドする面がある場合 
				if ((accum > 0) && (coef != 0)) {
					blendedColor = blend(layers[i].data, blendedColor, coef, r);
				}
				else {
					blendedColor = layers[i].data;
				}
				accum++;
			}
		}

		// 重ね合わせがなかった場合、
		// 固定カラーを使用するか、パレットの0を使用するか 
		if (accum == 0) {
			if (celFixedEnabled && frontCelMode) {
				resultColor = fixedColor;
			}
			else {
				uint y, u, v;
				unpackPalette(PlttRAM[pltt_addr + 0], y, u, v);
				resultColor = yuvOf(y, u, v);
			}
		}
		else {
			resultColor = blendedColor;

			// 最後にフロントセロファンが有効なら固定カラーでブレンドする 
			// ブレンド係数は1A/B固定 
			if (celFixedEnabled && frontCelMode) {
				resultColor = blend(resultColor, fixedColor, 1, r);
			}
		}
	}
	/*
	uint rv = CR & 0x7fff;
	if (rv == 0x0303) {
		resultColor = yuvOf(0xEB, 0x80, 0x80);   // 白: R[0] は期待どおり
	}
	else if (rv == 0) {
		resultColor = yuvOf(0x51, 0x5A, 0xF0);   // 赤: GPU の RegsPerRaster が空
	}
	else {
		resultColor = yuvOf(0x29, 0xF0, 0x6E);   // 青: 別の値
	}
	*/

	// RGBへ 
	uint3 rgb = yuvToRgb((resultColor >> 16) & 0xff, (resultColor >> 8) & 0xff, resultColor & 0xff);
	uint outColor = (rgb.x << 16) | (rgb.y << 8) | rgb.z;

	// 書き出し 
	// 出力（1024x480）を仮想スクリーンとして使う。
	// どの表示モードも、1ドットの幅、右へのずれ、書くラインの3つで決まる。
	//   ノンインターレース : ずれなし。2ラインとも書く 
	//   インターレース     : ずれなし。今のフィールドの1ラインだけ書く。もう1ラインには、前のフィールドが残る 
	//   1/2ドットシフト    : 1走査線おきに、1/2ドット右にずらす。書くラインは、インターレースと同じ 
	uint dcc = CR & 0x3;
	uint oddEven = (CR >> 15) & 1;	// 0=偶数フィールド（上）、1=奇数フィールド（下） 
	bool isInterlace = (dcc & 0x2) != 0;
	bool useShift = (dcc == 3);

	uint numLines = isInterlace ? 1 : 2;
	uint top = raster * 2 + (isInterlace ? oddEven : 0);

	// ずらすラインは、偶数フィールドでは偶数番目、奇数フィールドでは奇数番目。
	// CAUTION: 7MHzのときのずれの幅は、マニュアルに説明がない。5MHzと同じ幅にしている 
	bool halfShift = useShift && (((raster + oddEven) & 1) == 0);
	uint left = dot * dotW + (halfShift ? (DOT_W_5MHz / 2) : 0);

	// 1/2ドットシフトのときは、左端の1/2ドットがマスクされて、255.5ドットの表示になる。
	// CAUTION: マニュアルにあるのは、255.5ドットということだけ。左端をマスクするのと、黒なのは推測 
	if (useShift && (dot == 0)) {
		OutBuff[uint2(0, top)] = 0;
		OutBuff[uint2(1, top)] = 0;
	}

	[loop]
	for (uint y = 0; y < numLines; y++) {
		[loop]
		for (uint x = 0; x < dotW; x++) {
			uint outX = left + x;
			if ((outX < SCREEN_W) && (!useShift || (outX >= (DOT_W_5MHz / 2)))) {
				OutBuff[uint2(outX, top + y)] = outColor;
			}
		}
	}
}
