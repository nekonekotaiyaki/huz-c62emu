// コンピュートシェーダー 
// New鉄観音 ビデオカラーエンコード 
//
// Dispatch(1,240,1) numthreads(256,1,1)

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

// 画面情報保持用の仮想スクリーン 
RWBuffer<uint> VirtualScreen : register(u5);


// ラスターごとのレジスタ値 
StructuredBuffer<REG>	RegsPerRaster : register(t0);

// デバイスの種類の定義 
#define	DEV_VDC		0
#define	DEV_KING	1
#define	DEV_RAINBOW	2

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
	// デフォルトは下位vdc。抜け色なら上位 
	uint index = a;
	uint winSrc = a;
	if (index == 0) {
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
		if ((CR & 0x40) && vdb) {
			index = (a << 8) | b;
		}
	}
	else {
		offset = CPO1 & 0xff;

		// bg256フラグをチェックして拡張する 
		if ((CR & 0x20) && vdb) {
			index = (a << 8) | b;
		}
	}

	// 透明かどうか 
	bool transparent = (index == 0);
	
	// パレットをオフセットする 
	// アドレス計算では16bit深度ぶん必要だが、配列アクセスなので足し込む 
	index += offset;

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
	// アドレス計算では16bit深度ぶん必要だが、配列アクセスなので足し込む 
	index += offset;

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
	// アドレス計算では16bit深度ぶん必要だが、配列アクセスなので足し込む 
	index += offset;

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
	int y = int(my * yA + ny * yB) / 8;
	int u = (int(mu) * (int(uA) - 0x80) + int(nu) * (int(uB) - 0x80)) / 8 + 0x80;	
	int v = (int(mv) * (int(vA) - 0x80) + int(nv) * (int(vB) - 0x80)) / 8 + 0x80;	

	// 0-255
	y = clamp(y, 0, 0xff);
	u = clamp(u, 0, 0xff);
	v = clamp(v, 0, 0xff);
	return yuvOf(uint(y), uint(u), uint(v));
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
	uint dot = GTid.x;		// ラスタ上のドット位置 
	uint raster = GId.y;	// 現在のラスター  

	REG r = RegsPerRaster[raster];
	uint CR = r.R[0x00];
	uint PRI1 = r.R[0x08];
	uint PRI2 = r.R[0x09];
	uint BLE = r.R[0x0e];
	uint SPBL = r.R[0x0f];
	uint CCR = r.R[0x0d];

	// ピクセル位置 
	uint pos = raster * 256 + dot;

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

		// 7MHzモードかどうか 
		bool dc7 = (CR & 0x08) != 0;

		// ゲートイン 
		VCE_INPUT vdcIn = decodeVdc(pos, pltt_addr, r, isSp, spBank);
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

	// 仮想スクリーンのライン 
	uint virtualRaster = raster * 2;

	// 半ドットシフト用ワーク（512幅）へ書き込み 
	uint dotX2 = dot * 2;

	// 書き込み 
	uint dcc = CR & 0x3;
	uint oddEven = (CR >> 15) & 1;
	bool isInterlace = (dcc & 0x2) != 0;
	if (isInterlace) {

		// インターレース 

		virtualRaster += oddEven;

		// 書き込み 
		VirtualScreen[virtualRaster * 512 + dotX2 + 0] = resultColor;
		VirtualScreen[virtualRaster * 512 + dotX2 + 1] = resultColor;

		// 表示モードが1/2シフトかどうか 
		if (dcc == 3) {

			// シフトするかどうか 
			bool halfShift = (dcc == 3) && ((virtualRaster & 1) == 0);	// 偶数ライン 

			// 仮想スクリーンから色を取り出す  
			uint readPos = virtualRaster * 512 + dotX2 + (halfShift ? 1 : 0);
			uint finalColor = VirtualScreen[readPos];

			// RGBへ 
			uint fy = (finalColor >> 16) & 0xff;
			uint fu = (finalColor >>  8) & 0xff;
			uint fv = (finalColor >>  0) & 0xff;
			uint3 rgb = yuvToRgb(fy, fu, fv);
	
			// 書き出し 
			uint2 writePos = uint2(dotX2 + (halfShift ? 1 : 0), virtualRaster);
			OutBuff[writePos] = (rgb.x << 16) | (rgb.y << 8) | rgb.z;
		}
		else {

			// 通常インターレース 

			// 仮想スクリーンから色を取り出す  
			uint readPos = virtualRaster * 512 + dotX2;
			uint finalColor = VirtualScreen[readPos];

			// RGBへ 
			uint fy = (finalColor >> 16) & 0xff;
			uint fu = (finalColor >>  8) & 0xff;
			uint fv = (finalColor >>  0) & 0xff;
			uint3 rgb = yuvToRgb(fy, fu, fv);
	
			// 書き出し 
			uint2 writePos0 = uint2(dotX2 + 0, virtualRaster);
			uint2 writePos1 = uint2(dotX2 + 1, virtualRaster);
			OutBuff[writePos0] = (rgb.x << 16) | (rgb.y << 8) | rgb.z;
			OutBuff[writePos1] = (rgb.x << 16) | (rgb.y << 8) | rgb.z;
		}
	}
	else {

		// ノンインターレース 

		// 書き込み 
		VirtualScreen[(virtualRaster + 0) * 512 + dotX2] = resultColor;
		VirtualScreen[(virtualRaster + 0) * 512 + dotX2 + 1] = resultColor;
		VirtualScreen[(virtualRaster + 1) * 512 + dotX2] = resultColor;
		VirtualScreen[(virtualRaster + 1) * 512 + dotX2 + 1] = resultColor;

		// 仮想スクリーンから色を取り出す  
		uint readPos = virtualRaster * 512 + dotX2;
		uint finalColor = VirtualScreen[readPos];

		// RGBへ 
		uint fy = (finalColor >> 16) & 0xff;
		uint fu = (finalColor >>  8) & 0xff;
		uint fv = (finalColor >>  0) & 0xff;
		uint3 rgb = yuvToRgb(fy, fu, fv);
	
		// 書き出し 
		uint2 writePos0 = uint2(dotX2 + 0, virtualRaster + 0);
		uint2 writePos1 = uint2(dotX2 + 1, virtualRaster + 0);
		uint2 writePos2 = uint2(dotX2 + 0, virtualRaster + 1);
		uint2 writePos3 = uint2(dotX2 + 1, virtualRaster + 1);
		OutBuff[writePos0] = (rgb.x << 16) | (rgb.y << 8) | rgb.z;
		OutBuff[writePos1] = (rgb.x << 16) | (rgb.y << 8) | rgb.z;
		OutBuff[writePos2] = (rgb.x << 16) | (rgb.y << 8) | rgb.z;
		OutBuff[writePos3] = (rgb.x << 16) | (rgb.y << 8) | rgb.z;
	}
}

