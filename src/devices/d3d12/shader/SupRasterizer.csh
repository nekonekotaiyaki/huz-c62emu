// コンピュートシェーダー 
// 7up ラスタライザー
//
// 1画面分（256x240）のドットを作る。
// ドットは9bit。bit8=SPB/BGB（1=スプライト）、bit4-7=パレットバンク、bit0-3=色。
// 値0は透明。
//
// Dispatch(1,256,1) numthreads(256,1,1)
#define SUP_TEST_PATTERN (1)	// 1にすると、16ドット幅の縦縞を描く 
 
RWBuffer<uint> Dots : register(u0);
 
[numthreads(256, 1, 1)]
void main(uint3 GTid : SV_GroupThreadID, uint3 GId : SV_GroupID)
{
	uint pos = GId.y * 256 + GTid.x;
#if SUP_TEST_PATTERN
	// 色0は透明になるので、そのまま縞の最初の1本は見えない 
	Dots[pos] = (GTid.x >> 4) & 0xf;
#else
	Dots[pos] = 0;
#endif
}
 
