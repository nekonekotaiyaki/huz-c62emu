// コンピュートシェーダー 
// New鉄観音 VDCセレクタ
// 
// c6270A（上位）と、下位（c6270Bまたはc6273）を、VCEのPixelVdcの形に詰める。
//
// PixelVdc[pos]
//   bit0-8   上位（c6270A）の9bit。0=透明（クロマキー）
//   bit9-17  下位（c6270Bまたはc6273）の9bit。0=透明
//   bit31    1=下位がHuC6273
//
// CAUTION: HuC6273の12bit出力をHuC6261がどう扱うかは不明。
//          PC-FXGAのパレットRAMは512エントリなので、9bitカラーのみ扱う。
//
// Dispatch(1,256,1) numthreads(256,1,1)

// ピクセルバッファ 
RWBuffer<uint> SupA		: register(u0);		// c6270A
RWBuffer<uint> SupB		: register(u1);		// c6270B
RWBuffer<uint> Aurora	: register(u2);		// c6273
RWBuffer<uint> PixelVdc	: register(u3);		// 出力。VCEが読む 

// コントロールバッファ 
cbuffer Control : register(b0) {
	uint AuroraSelected;	// 1ならc6273が選ばれている 
};

#define	VDC_DOT_MASK		(0x1ff)
#define	VDC_FRONT_SHIFT		(0)
#define	VDC_BACK_SHIFT		(9)
#define	VDC_AURORA_FLAG		(0x80000000)

[numthreads(256,1,1)]
void main(
	uint3 GTid : SV_GroupThreadID,
	uint3 GId  : SV_GroupID)
{
	uint dot = GTid.x;
	uint raster = GId.y;
	uint pos = raster * 256 + dot;

	bool auroraSelected = (AuroraSelected != 0);

	uint front = SupA[pos] & VDC_DOT_MASK;
	uint back = auroraSelected ? Aurora[pos] & VDC_DOT_MASK : SupB[pos] & VDC_DOT_MASK;

	uint data = (front << VDC_FRONT_SHIFT) | (back << VDC_BACK_SHIFT);
	if (auroraSelected) {
		data |= VDC_AURORA_FLAG;
	}
	PixelVdc[pos] = data;
}


