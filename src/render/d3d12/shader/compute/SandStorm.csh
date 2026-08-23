// コンピュートシェーダー 
// 砂嵐 
// カラーフォーマットは ??R8G8B8。Aはない 

cbuffer PARAM : register(b0) {
	uint	frameCount;
};

// 書き込み先 
RWTexture2D<uint> OutBuff : register(u0);

// ワンハッシュ 
uint wang_hash(uint seed)
{
	seed = (seed ^ 61) ^ (seed >> 16);
	seed *= 9;
	seed = seed ^ (seed >> 4);
	seed *= 0x27d4eb2d;
	seed = seed ^ (seed >> 15);
	return seed;
}

// 基本はすべて8でいく 
[numthreads(8, 8, 1)]
void main(int2 DTid : SV_DispatchThreadID)
{
	uint timing = frameCount >> 1;
	uint baseSeed = DTid.x * 73856093u ^ (DTid.y >> 1) * 19349663u ^ timing * 83492791u;

	// 周囲4点のノイズも計算
	uint n0 = wang_hash(baseSeed);
	uint n1 = wang_hash(baseSeed + 1);
	uint n2 = wang_hash(baseSeed + 12345);
	uint n3 = wang_hash(baseSeed - 12345);
	
	// 周囲ノイズとの平均をとる（ちょっとだけブレンド）
	uint avg = (n0 + n1 + n2 + n3) / 4;
	uint gray = (avg & 0xFFu) % 64 + 96;

	uint pixel = (gray << 16) | (gray << 8) | gray;
	OutBuff[DTid.xy] = pixel;	
}

