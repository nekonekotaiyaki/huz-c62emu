// デバッグ用 VCE コンピュートシェーダー（最小）
// 本物の NtVce.csh の代わりに一時的に差し替えて使う。
// Dispatch(1,240,1) numthreads(256,1,1)
//
// 画面を上から4つの帯に分けて、それぞれ別の情報を色で表示する。
//   帯1 (raster   0- 59) : RegsPerRaster の R[0] を見る
//                          白=0x0303(期待どおり) / 赤=0(GPUに届いていない) / 青=その他
//   帯2 (raster  60-119) : PixelVdc の下位9bitが0でないドットを白、0を暗い灰色
//   帯3 (raster 120-179) : PixelVdc の値をグレーで表示
//                          左半分=前面(bit0-3)、右半分=背面(bit9-12)
//   帯4 (raster 180-239) : 無条件に緑（出力経路そのものの確認）

struct REG {
	uint R[0x16];
};

RWTexture2D<uint> OutBuff : register(u0);
RWBuffer<uint> PixelVdc : register(u1);
StructuredBuffer<REG> RegsPerRaster : register(t0);

// RGB888 にパックする（OutBuff は RGB 直書き）
uint rgb(uint r, uint g, uint b)
{
	return (r << 16) | (g << 8) | b;
}

[numthreads(256, 1, 1)]
void main(uint3 GTid : SV_GroupThreadID, uint3 GId : SV_GroupID)
{
	uint dot = GTid.x;
	uint raster = GId.y;
	uint pos = raster * 256 + dot;

	REG r = RegsPerRaster[raster];
	uint cr = r.R[0] & 0x7fff;
	uint v = PixelVdc[pos];

	uint color;
	if (raster < 60) {
		if (cr == 0x0303) {
			color = rgb(255, 255, 255);
		}
		else if (cr == 0) {
			color = rgb(255, 0, 0);
		}
		else {
			color = rgb(0, 0, 255);
		}
	}
	else if (raster < 120) {
		if ((v & 0x1ff) != 0) {
			color = rgb(255, 255, 255);
		}
		else {
			color = rgb(32, 32, 32);
		}
	}
	else if (raster < 180) {
		uint g;
		if (dot < 128) {
			g = (v & 0xf) * 16;
		}
		else {
			g = ((v >> 9) & 0xf) * 16;
		}
		color = rgb(g, g, g);
	}
	else {
		color = rgb(0, 255, 0);
	}

	// 2x2 ドットで書き込む（ノンインターレース想定）
	uint x = dot * 2;
	uint y = raster * 2;
	OutBuff[uint2(x + 0, y + 0)] = color;
	OutBuff[uint2(x + 1, y + 0)] = color;
	OutBuff[uint2(x + 0, y + 1)] = color;
	OutBuff[uint2(x + 1, y + 1)] = color;
}
