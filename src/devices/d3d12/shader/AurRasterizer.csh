// コンピュートシェーダー 
// Aurora ラスタライザー・フラグメント 
//
// Dispatch(1,256,1) numthreads(256,1,1)

RWBuffer<uint> DBuff : register(u0);
RWBuffer<uint> ZBuff : register(u1);

[numthreads(256, 1, 1)]
void main(
	uint3 GTid : SV_GroupThreadID,
	uint3 GId  : SV_GroupID)
{
	uint pos = GId.y * 256 + GTid.x;
	DBuff[pos] = (GTid.x + GId.y) & 0x1ff;
}

