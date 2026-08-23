// 頂点シェーダー（右手座標） 
// 頂点カラー、ライトなし 

// 構造体 
struct VSInput {
	float3 Position : POSITION;
};
struct PSInput {
	float4 Position : SV_POSITION;
};

// 定数バッファ 
cbuffer VPMTX : register(b0) {
	float4x4 ViewProjMtx;
};
cbuffer WMTX : register(b1) {
	float4x4 WorldMtx;
};

// エントリー 
PSInput main(VSInput In)
{
	PSInput Out = (PSInput)0;
	float4 Pos;

	// 座標変換 
	float4x4 wvpMtx = mul(WorldMtx, ViewProjMtx);
	Pos = mul(wvpMtx, float4(In.Position, 1.0));
	
	// 出力 
	Out.Position = Pos;
	return (Out);
}


