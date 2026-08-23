// ビデオアウト用（uintのカラーをそのまま出力する）
// 頂点シェーダー（右手座標） 

// 構造体 
struct VSInput {
	float3 Position : POSITION;
	float2 TexUV : TEXCOORD;
};
struct PSInput {
	float4 Position : SV_POSITION;
	float2 TexCoord : TEXCOORD0;
};

// 定数バッファ 
cbuffer VSINFO : register(b0) {
	float4x4 WorldMtx;
	float4x4 ViewProjMtx;
};

// エントリー 
PSInput main(VSInput In)
{
	PSInput Out = (PSInput)0;
	float4 Pos;

	// 変換 
	float4x4 wvpMtx = mul(WorldMtx, ViewProjMtx);
	Pos = mul(wvpMtx, float4(In.Position, 1.0));
	
	// 出力 
	Out.Position = Pos;
	Out.TexCoord = In.TexUV;
	return (Out);
}


