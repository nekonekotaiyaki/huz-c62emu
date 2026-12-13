// コンピュートシェーダー 
// RAINBOW RLE 展開（パレット画像ブロック用）
//
// c6271 が集めたトークン列から、16 ラスターブロック（256x16）のパレットコードを作る。
// トークン（huz-c62tool の raindec と同じ。パレットビット数 plt = 4-7）
//   shift = 4 - (plt - 4)、コード = (b & ((1<<plt)-1) << shift) >> shift 
//   連続数 = b & ((1<<shift)-1)。0 のときはアンパックモードで、次のバイトが連続数。
//   その値が FFH のときは 256 で、後ろに 00H が付く 
//
// 手順
//   1. 先頭スレッドが、トークン境界を順に追って、ランの終了位置の累積とコードを作る
//      TODO: 境界の探索は、ポインタジャンプと prefix sum で並列化できる
//   2. 全スレッドが、画素ごとにランの累積を二分探索してコードを書く 
// 4096 画素に満たなかった画素は 0（透明）
//
// Dispatch(1, RAIN_MAX_PENDING, 1) numthreads(256,1,1)

#define	RAIN_SLOT_PIXELS	(4096)
#define	RAIN_RLE_UINTS		(3072)		// 1 ブロックのトークンバッファ（uint 単位。12288 バイト）

RWBuffer<uint>	Ctrl		: register(u0);
RWBuffer<uint>	RleBuf		: register(u1);		// [b][RAIN_RLE_UINTS]、リトルエンディアンのバイト列 
RWBuffer<uint>	RleSize		: register(u2);		// [b] バイト数 
RWBuffer<uint>	SlotPix		: register(u3);

// ランの終了位置(13bit)とコード(7bit)を 1 つに詰める。別々に持つと 32KB を超える（cs_5_0 の上限）
// [31:8]=終了位置、[7:0]=コード 
groupshared uint Runs[RAIN_SLOT_PIXELS];
groupshared uint RunNum;

uint byteAt(uint b, uint i)
{
	return (RleBuf[(b * RAIN_RLE_UINTS) + (i >> 2)] >> ((i & 3) * 8)) & 0xff;
}

[numthreads(256, 1, 1)]
void main(uint3 GTid : SV_GroupThreadID, uint3 GId : SV_GroupID)
{
	uint b = GId.y;
	uint t = GTid.x;
	// バリアの前で return しない（UAV の値による分岐はスレッドごとに違うとみなされる）
	uint numBlocks = Ctrl[0];
	bool active = (b < numBlocks);
	uint kind = active ? Ctrl[4 + b * 4 + 1] : 0;
	uint slot = active ? Ctrl[4 + b * 4 + 0] : 0;
	uint plt = active ? Ctrl[4 + b * 4 + 3] : 4;
	uint size = active ? RleSize[b] : 0;
	active = active && (kind == 1);
	if (!active) {
		size = 0;
	}

	if (t == 0) {
		RunNum = 0;
		uint shift = 4 - (plt - 4);
		uint cmask = (1u << shift) - 1u;
		uint pos = 0;
		uint pix = 0;
		uint runs = 0;
		while ((pos < size) && (pix < RAIN_SLOT_PIXELS)) {
			uint v = byteAt(b, pos);
			uint code = v >> shift;
			uint count = v & cmask;
			pos++;
			if (count == 0) {
				if (pos >= size) {
					break;
				}
				count = byteAt(b, pos);
				pos++;
				if (count == 0xff) {
					pos++;
					count = 256;
				}
			}
			if (count == 0) {
				continue;
			}
			pix = min(pix + count, (uint)RAIN_SLOT_PIXELS);
			Runs[runs] = (pix << 8) | code;
			runs++;
		}
		RunNum = runs;
	}
	GroupMemoryBarrierWithGroupSync();

	uint runs = RunNum;
	for (uint p = t; active && (p < RAIN_SLOT_PIXELS); p += 256) {
		// RunEnd[r] > p となる最小の r 
		uint lo = 0;
		uint hi = runs;
		while (lo < hi) {
			uint mid = (lo + hi) >> 1;
			if ((Runs[mid] >> 8) > p) {
				hi = mid;
			}
			else {
				lo = mid + 1;
			}
		}
		uint code = (lo < runs) ? (Runs[lo] & 0xff) : 0;
		SlotPix[(slot * RAIN_SLOT_PIXELS) + p] = code;
	}
}
