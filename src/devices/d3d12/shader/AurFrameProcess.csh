// コンピュートシェーダー 
// Aurora フレームプロセス 
//
// PEのバッファプロセス。キューのPE_PROCESS（三角形とクリア）を、順番にFrameのバッファへ適用する。
// 1スレッドが物理1画素。他のスレッドの画素は読み書きしない。
// ビデオ出力（Frameのfrontを読む処理）は AurRasterizer.csh が行う。
//
// 320x200モードのFrameの物理アドレス（マニュアル）
//   x>255: x'=(x-256)+(y%4)*64, y'=y/4+200
//   描画は、物理1ピクセルを1スレッドとし、論理座標へ逆変換して判定する。
//
// Dispatch(1,256,1) numthreads(256,1,1)

// 頂点データ（C++のAurFrameProcess::TRIANGLE::POINTと同じ並び。
// cは下位16bitが色、上位16bitがライトによる明るさの倍率（1.0.15）。LIGHT_NONEはライトなしで、その下位15bitはIの小数部）
struct POINT {
	int	dx;	
	int	dy;
	int z;
	uint c;
	int rw;		// 1/W。テクスチャのu、vの透視補正に使う 
	uint uv;	// テクスチャ座標（小数部8bit）。u | v<<16 
};

// 三角形（C++のAurFrameProcess::TRIANGLEと同じ並び。96バイト）
struct TRIANGLE {
	POINT	p[3];
	int		minX;
	int		minY;
	int		maxX;
	int		maxY;
	uint	area;
	uint	pixels;
};

// PEの処理（C++のAurFrameProcess::PE_PROCESSと同じ並び。208バイト）
//   kind=0 三角形。maskはPE mask register、peTargetはPE target register、
//          peControlはPE control register、clearZはPE clear Z value register、
//          dpctlはDisplay control register、icMaskはPE I-C mask register、
//          teControlはTE control register、meshPatternはTE mesh pattern register、
//          flashIcはPE flash IC value register（いずれも積んだ時点の値）
//   kind=1 クリア。maskはPE clear mask register、clearColorはPE clear color value register（16bit）、
//          clearZはPE clear Z value register
//   kind=2 PVLD（ピクセルバリッドフラグ）を全画素「未描画」にし、Display buffer[15..14]をクリアする（Hidden clear）。
//          maskはPE clear mask register、clearColorはPE clear color value register（bit15..14だけ使う）
//   kind=3 Fill buffer。maskはPE mask register、peTargetはPE target register、
//			left/top/right/bottomは矩形（論理座標）、clearColorがDisplay bufferの値、clearZがZ bufferの値
//   kind=4 Put image。peTargetはPE target register、矩形、imageOffset/imageCountはイメージ（t1）の範囲（ワード）、
//          imageModeは0=[d]の並び（Zはclear Zの欄のdefault Z）、1=[d,z]の並び
//          textureは、テクスチャのスナップショットの番号（Textures）。TEXTURE_NONEはテクスチャなし、
//          TEXTURE_MISSINGはバンクが実機のサイズの外（全テクセルが透明）
//   kind=5 Read pixel。imageOffset/imageCountは、受け持つエントリの範囲（u3の件数）
//   kind=6 テクスチャからのコピーでクリア（CWT。BCM=10）。maskはPE clear mask register、clearColor、clearZは
//          kind=1と同じ。peControl、icMaskは積んだ時点の値。imageOffset=PE CWT X offset register、
//          imageCount=PE CWT Y offset register、imageMode=PE clear texture select register。
//          cwtSlotは、バンクグループの各バンクのスナップショットの番号（左上から右へ、下へ）
//   kind=7 スプライト（Sprite Controllerの起動1回分）。imageOffset/imageCountは、Sprites（t5）内のレコードの
//          先頭（ワード）と個数。left/top/right/bottomはSprite window clip（論理座標。両端を含む）。
//          peControl（C12M）、icMask、dpctl（HCE）、clearZ（Hidden clear中のZ比較）は積んだ時点の値 
//   kind=8 線分（Poly line、Line list）。tri.p[0]からtri.p[1]の線分。tri.p[2]にはp[1]が入っている
//          （色のCと、Iの補間を、三角形と同じ処理で行うため）。tri.minX..maxYは、クリップ後のbbox。
//          maskなどのレジスタは、kind=0と同じ。テクスチャはない
//   bufferは描き込み先のバッファ（0/1）
struct PE_PROCESS {
	uint		kind;
	uint		buffer;
	uint		mask;
	uint		peTarget;
	uint		peControl;
	uint		dpctl;
	uint		icMask;
	uint		teControl;
	uint		meshPattern;
	uint		clearColor;
	uint		clearZ;
	uint		flashIc;
	uint		left;
	uint		top;
	uint		right;
	uint		bottom;
	uint		imageOffset;
	uint		imageCount;
	uint		imageMode;
	uint		texSlot;
	uint		cwtSlot[8];
	TRIANGLE	tri;
};

#define	PE_PROCESS_TRIANGLE			(0)
#define	PE_PROCESS_CLEAR			(1)
#define	PE_PROCESS_INVALIDATE		(2)
#define	PE_PROCESS_FILL				(3)
#define	PE_PROCESS_PUT				(4)
#define	PE_PROCESS_READ				(5)
#define	PE_PROCESS_CLEAR_TEXTURE	(6)
#define	PE_PROCESS_SPRITE			(7)
#define	PE_PROCESS_LINE				(8)
// Control::Mode（C++のAurFrameProcess::MODE_*と同じ）
#define	MODE_REAL					(0)
#define	MODE_PROBE					(1)
#define	MODE_COPY_TO_PROBE			(2)

// スプライトのレコード（C++のAurFrameProcess::SPRITE_*と同じ）
#define	SPRITE_WORDS				(10)
#define	SPRITE_FLAG_HFLIP			(1 << 0)
#define	SPRITE_FLAG_VFLIP			(1 << 1)
#define	SPRITE_FLAG_PDD				(1 << 2)
#define	SPRITE_FLAG_ZCMP			(1 << 3)
#define	SPRITE_FLAG_ZWEN			(1 << 4)
#define	SPRITE_FLAG_CDEN			(1 << 5)

// Display bufferのPVLD（Pixel valid flag）。bit13:12
// CAUTION: PVLDの2bitが何に対応するかは、マニュアルに記述がない。
//			ここでは、DisplayとZで別々のフラグとし、PE target registerのWBEN[1..0]と同じ並びで、
//			PVLD[1]=Z bufferの有効、PVLD[0]=Display bufferの有効とする。
//			フラグは、それぞれの書き込み（WBEN）で立つ
#define	PVLD_D						(1 << 12)	// PVLD[0]。Display bufferの画素が描かれた
#define	PVLD_Z						(1 << 13)	// PVLD[1]。Z bufferの値が書かれた
#define	PVLD_MASK					(PVLD_D | PVLD_Z)

// PE target registerのWBEN			（Write Buffer Enable）
#define	PE_TARGET_WBEN_D			(1 << 1)	// WBEN[0]。Display bufferへの書き込み許可
#define	PE_TARGET_RBSEL_Z			(1 << 0)	// RBSEL。Z bufferを読む
#define	PE_TARGET_WBEN_Z			(1 << 2)	// WBEN[1]。Z bufferへの書き込み許可

// Display control registerのHCE	（Hidden Clear Enable）
#define	DPCTL_HCE					(1 << 7)

// ライトなしの印（C62EMU_AUR_LIGHT_NONE）
#define LIGHT_NONE					(0x8000)

// TE control registerのICM、MSH
#define	TE_CONTROL_ICM				(1 << 0)	// I-Cカラーモード
#define	TE_CONTROL_MSH				(1 << 8)	// メッシュ禁止

// テクスチャのスナップショット（1枚 = 256x256テクセル、2テクセル/ワード。C++のAUR_TEXTURE_*と同じ）
#define	TEXTURE_WORDS				(256 * 256 / 2)
#define	TEXTURE_NONE				(0xfffffffe)
#define	TEXTURE_MISSING				(0xffffffff)

// PE control registerのFLSHC、FLSHI、ZCAT
#define	PE_CONTROL_FLSHC			(1 << 0)	// フラッシュ（C）
#define	PE_CONTROL_FLSHI			(1 << 1)	// フラッシュ（I）
#define	PE_CONTROL_RFOG				(1 << 2)	// 逆フォグ
#define	PE_CONTROL_FOG				(1 << 3)	// フォグモード
#define	PE_CONTROL_TLM				(1 << 4)	// テクスチャのライトモード
#define	PE_CONTROL_TLEN				(1 << 5)	// テクスチャのライト有効
#define	PE_CONTROL_DZD				(1 << 6)	// ディザ禁止
#define	PE_CONTROL_ZCAT				(1 << 9)	// Z比較を常に真にする
#define	PE_CONTROL_C12M				(1 << 10)	// 12bitカラーモード（インデックスカラー）
#define	PE_CONTROL_SDW				(1 << 12)	// シャドウモード
#define	PE_CONTROL_RSDW				(1 << 13)	// シャドウの方向（1=明るく、0=暗く）
#define	PE_CONTROL_FWOZ				(1 << 14)	// Zなしフォグ
#define	PE_CONTROL_SSFT				(1 << 15)	// シャドウのシフト量（0=1bit、1=2bit）

StructuredBuffer<PE_PROCESS>	Processes	: register(t0);	// PE処理用パラメータ 
StructuredBuffer<uint>	Image 				: register(t1);	// Put imageのとめたエントリ番号（エントリ順）
StructuredBuffer<uint> Textures				: register(t2);	// テクスチャのイメージ（ワード）
StructuredBuffer<uint> PixStart				: register(t3);	// 画素ごとのエントリの先頭（AUR_PIXELS+1個）。ReadListの範囲
StructuredBuffer<uint> PixList 				: register(t4);	// 画素ごとにまスナップショット（TEXTURE_WORDSワード/枚）
StructuredBuffer<uint> Sprites				: register(t5);	// スプライトのレコードと、Fnc 4の行パラメータ 
RWBuffer<uint> Buff0	: register(u0);	// Frame Buffer 0。256x256
RWBuffer<uint> Buff1	: register(u1);	// Frame Buffer 1。256x256
RWBuffer<uint> ReadBuff : register(u3);	// Read pixelのエントリ。2ワード/件（[0]=物理画素の位置、[1]=結果 D | Z<<16）
RWBuffer<uint> ZBuff	: register(u2);	// Z Buffer。256x256、16bit（単一バッファ。0x0000が最遠）
RWBuffer<uint> PBuff0	: register(u4);	// プローブ用のFrame Buffer 0（衝突判定の試し描き。MODE_PROBE、MODE_COPY_TO_PROBEのとき使う）
RWBuffer<uint> PBuff1	: register(u5);	// プローブ用のFrame Buffer 1 
RWBuffer<uint> PZBuff	: register(u6);	// プローブ用のZ Buffer 
RWBuffer<uint> CdResult	: register(u7);	// 衝突判定の結果。8フィールド（CD result register 0、1の4bit x 8）。InterlockedOrで集める 

cbuffer Control : register(b0) {
	uint	First;		// 適用する処理の先頭 
	uint	Count;		// 適用する処理の数 
	uint	Wide;		// 1=320x200モード（PE controlのWDM）
	uint	Mode;		// MODE_REAL / MODE_PROBE / MODE_COPY_TO_PROBE 
	uint	CdTarget;	// 衝突判定の結果を集めるPE_PROCESSの番号+1。0=集めない 
};

// 辺の関数。点(x,y)が辺a->bのどちら側か 
int Edge(int2 a, int2 b, int2 p)
{
	return ((b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x));
}

// 頂点のI成分にライトの倍率を掛ける。ライトなしのときはそのまま 
// CAUTION: 倍率を掛けたあとの丸めは、マニュアルに記述がない。
//          倍率の最大が1.0.15の0x7fff（1.0未満）なので、四捨五入にして、全開のときにIが減らないようにする。
uint LitI(uint i, uint light, uint iMax)
{
	return (min((i * light + 0x4000) >> 15, iMax));
}

// 頂点のI。ライトなしのときは、頂点のIと小数部（TEがZクリップで作った頂点だけが持つ）をそのまま使う 
float VertexI(uint c, uint iMask, uint sh, uint iMax)
{
	uint i = (c & iMask) >> sh;
	uint light = (c >> 16) & 0xffff;
	if ((light & LIGHT_NONE) != 0) {
		return ((float)i + (float)(light & 0x7fff) / 32768.0f);
	}
	return ((float)LitI(i, light, iMax));
}

// 画素の色（12bit）。
// 色は最後の頂点（3番目）のC成分と、補間したI成分から作る（3.5 注1,5,6）。
// インデックスカラーモード（ICM=0）は、最後の頂点の色コードをそのまま全体に使う。
// I-Cカラーモードは、PE I-C mask registerの0のビットがIとCの間にあり、その下がC、上がI。
// ライトなしのとき、頂点の12bitのうちIの部分がそのまま補間される。
// CAUTION: Iの補間の方法（重み、端数の扱い）は、マニュアルに記述がない。
//          Zと同じ重みで線形補間し、小数部は切り捨てる 
uint PixelColor(TRIANGLE tri, uint icMask, uint teControl, int e0, int e1, int e2)
{
	uint last = tri.p[2].c & 0xfff;
	uint hole = ~icMask & 0xfff;
	if (((teControl & TE_CONTROL_ICM) == 0) || (hole == 0)) {
		return (last);
	}
	uint cMask = (1u << firstbitlow(hole)) - 1;
	uint iMask = icMask & 0xfff & ~cMask;
	if (iMask == 0) {
		return (last);
	}
	uint sh = firstbitlow(iMask);
	uint iMax = iMask >> sh;
	float i0 = VertexI(tri.p[0].c, iMask, sh, iMax);
	float i1 = VertexI(tri.p[1].c, iMask, sh, iMax);
	float i2 = VertexI(tri.p[2].c, iMask, sh, iMax);
	float sum = (float)(e0 + e1 + e2);
	float iv = i0 + ((float)e2 * (i1 - i0) + (float)e0 * (i2 - i0)) / sum;
	uint ip = min((uint)max(iv, 0.0f), iMax);
	return ((last & cMask) | ((ip << sh) & iMask));
}

// テクスチャの画素の色（12bit）。テクスチャバッファの9bitを、PE I-C mask registerで12bitに戻す（C12M=0）。
// C12M=1（インデックスカラー）は、9bitをそのまま使う。PEのUnpackColorと同じ 
uint UnpackTexel(uint v, uint icMask)
{
	v &= 0x1ff;
	uint hole = ~icMask & 0xfff;
	if (hole == 0) {
		return (v);
	}
	uint low = (1u << firstbitlow(hole)) - 1;
	return ((v & low) | ((v & ~low & 0x1ff) << 3));
}

// CWT（テクスチャからのコピーでクリア。BCM=10）の画素の色（12bit）。pは、Display bufferの論理座標。
// バンクグループ（XBS、YBSの大きさ。各バンクは256x256）の中の、(p + オフセット)の位置のテクセルを読む。
// グループを越えたとき、XWE、YWE=1なら、グループの中へ折り返す。0なら偽を返す（呼び出し側が、
// clear colorで埋める）。読んだテクセルは、C12M=0なら12bitへ展開して、ISFTでIをシフトする。
// 埋める領域には、ISFTは効かない（3.6.9.10）。
// CAUTION: オフセットは、読む位置に足す。スクロールの向きは、マニュアルに記述がない。
// CAUTION: ISFTは、IとCに分けられないとき（I-C maskにIの部分がない）は、何もしない。
//          左シフトは、Iの最大値で止める 
bool CwtColor(PE_PROCESS e, int2 p, out uint col)
{
	col = 0;
	uint xreg = e.imageOffset;
	uint yreg = e.imageCount;
	uint xbs = (xreg >> 13) & 3;
	uint banksX = (xbs == 1) ? 1 : ((xbs == 2) ? 2 : 4);
	uint banksY = ((yreg & (1u << 13)) != 0) ? 1 : 2;
	uint sx = (uint)p.x + (xreg & 0x1ff);
	uint sy = (uint)p.y + (yreg & 0xff);
	uint gw = banksX * 256;
	uint gh = banksY * 256;
	if (sx >= gw) {
		if ((xreg & 0x8000) == 0) {
			return (false);
		}
		sx = sx % gw;
	}
	if (sy >= gh) {
		if ((yreg & 0x8000) == 0) {
			return (false);
		}
		sy = sy % gh;
	}

	// 範囲外のバンク（MISSING）は、全テクセルが0 
	uint raw = 0;
	uint slot = e.cwtSlot[(sy >> 8) * banksX + (sx >> 8)];
	if ((slot != TEXTURE_MISSING) && (slot != TEXTURE_NONE)) {
		uint n = (sy & 255) * 256 + (sx & 255);
		uint pair = Textures[slot * TEXTURE_WORDS + (n >> 1)];
		raw = (((n & 1) != 0) ? (pair >> 16) : pair) & 0x1ff;
	}
	uint texel = ((e.peControl & PE_CONTROL_C12M) != 0) ? raw : UnpackTexel(raw, e.icMask);

	// ISFT。00=そのまま、01=1bit右、10=2bit右、11=1bit左 
	uint isft = (e.imageMode >> 8) & 3;
	uint hole = ~e.icMask & 0xfff;
	if ((isft != 0) && (hole != 0)) {
		uint cMask = (1u << firstbitlow(hole)) - 1;
		uint iMask = e.icMask & 0xfff & ~cMask;
		if (iMask != 0) {
			uint sh = firstbitlow(iMask);
			uint iMax = iMask >> sh;
			uint iv = (texel & iMask) >> sh;
			if (isft == 1) {
				iv = iv >> 1;
			}
			else if (isft == 2) {
				iv = iv >> 2;
			}
			else {
				iv = min(iv << 1, iMax);
			}
			texel = (texel & ~iMask) | ((iv << sh) & iMask);
		}
	}
	col = texel & 0xfff;
	return (true);
}

// テクスチャの画素の色と、透明の判定（1.6.5）。透明（色コード0、I=0）のときは偽を返す（D、Zとも書かない）。
// u、vは、頂点のu、vを、1/Wを重みにして補間する（透視補正）。テクセルは最近傍（補間なし）。
// CAUTION: u、vの補間が、透視補正か、画面上の線形補間かは、マニュアルに記述がない。
//          1/Wがあることから、透視補正とした。小数部は切り捨てる 
// ライト（PE controlのTLEN、TLM）。I-Cカラーモード（ICM=1）で、IとCを分けられるときだけ働く。
//   TLEN=0: テクセルをそのまま使う。
//   TLEN=1, TLM=0: テクセルのIに、頂点カラーのときと同じライト計算（LitI）で倍率を掛ける。
//                  倍率は、頂点の倍率を画素で補間したもの。ライトなしなら、テクセルのまま。
//   TLEN=1, TLM=1: テクセルのIを、ラスタライザーのI（default colorのIにライト計算をした、
//                  頂点カラーのときのI。PixelColorと同じ）に置き換える。Cはテクセルのまま 
// CAUTION: 頂点の倍率の補間の方法、掛けたあとの丸めは、マニュアルに記述がない 
bool TextureColor(PE_PROCESS e, TRIANGLE tri, int e0, int e1, int e2, out uint col)
{
	col = 0;
	if (e.texSlot == TEXTURE_MISSING) {
		return (false);
	}

	// 重み。頂点0はe1、頂点1はe2、頂点2はe0 
	float w0 = (float)e1;
	float w1 = (float)e2;
	float w2 = (float)e0;
	float a0 = w0 * (float)tri.p[0].rw;
	float a1 = w1 * (float)tri.p[1].rw;
	float a2 = w2 * (float)tri.p[2].rw;
	float asum = a0 + a1 + a2;
	if (asum <= 0.0f) {
		a0 = w0;
		a1 = w1;
		a2 = w2;
		asum = w0 + w1 + w2;
	}
	float u = (a0 * (float)(tri.p[0].uv & 0xffff) + a1 * (float)(tri.p[1].uv & 0xffff) + a2 * (float)(tri.p[2].uv & 0xffff)) / asum;
	float v = (a0 * (float)(tri.p[0].uv >> 16) + a1 * (float)(tri.p[1].uv >> 16) + a2 * (float)(tri.p[2].uv >> 16)) / asum;
	uint iu = (uint)clamp(u / 256.0f, 0.0f, 255.0f);
	uint iv = (uint)clamp(v / 256.0f, 0.0f, 255.0f);

	uint n = iv * 256 + iu;
	uint pair = Textures[e.texSlot * TEXTURE_WORDS + (n >> 1)];
	uint raw = (((n & 1) != 0) ? (pair >> 16) : pair) & 0x1ff;
	uint texel = ((e.peControl & PE_CONTROL_C12M) != 0) ? raw : UnpackTexel(raw, e.icMask);
	if (texel == 0) {
		return (false);
	}

	uint hole = ~e.icMask & 0xfff;
	if (((e.peControl & PE_CONTROL_TLEN) != 0) && ((e.teControl & TE_CONTROL_ICM) != 0) && (hole != 0)) {
		uint cMask = (1u << firstbitlow(hole)) - 1;
		uint iMask = e.icMask & 0xfff & ~cMask;
		if (iMask != 0) {
			uint sh = firstbitlow(iMask);
			uint iMax = iMask >> sh;
			if ((e.peControl & PE_CONTROL_TLM) != 0) {
				uint litCol = PixelColor(tri, e.icMask, e.teControl, e0, e1, e2);
				texel = (texel & ~iMask) | (litCol & iMask);
			}
			else {
				uint l0 = (tri.p[0].c >> 16) & 0xffff;
				if ((l0 & LIGHT_NONE) == 0) {
					uint l1 = (tri.p[1].c >> 16) & 0xffff;
					uint l2 = (tri.p[2].c >> 16) & 0xffff;
					float sum = (float)(e0 + e1 + e2);
					float lf = (float)l0 + ((float)e2 * (float)((int)l1 - (int)l0) + (float)e0 * (float)((int)l2 - (int)l0)) / sum;
					uint light = min((uint)max(lf, 0.0f), 0x7fffu);
					uint ti = LitI((texel & iMask) >> sh, light, iMax);
					texel = (texel & ~iMask) | ((ti << sh) & iMask);
				}
			}
		}
	}
	col = texel & 0xfff;
	return (true);
}

// フラッシュ。描く画素の色のI、またはCを、PE flash IC value registerの値に置き換える。
// FLSHI=1でIを、FLSHC=1でCを置き換える。IとCの境界は、PE I-C mask registerの0のビット（PixelColorと同じ）。
// CAUTION: フラッシュの対象（TRIANGLEの描画だけか）、I-Cカラーモード（ICM）との関係、
//          I-C maskの0のビットがない（IとCに分けられない）ときの扱いは、マニュアルに記述がない。
//          ICMに関わらずI-C maskで分け、分けられないときは、FLSHCで全体を置き換え、FLSHIは何もしない 
uint FlashColor(uint color, uint peControl, uint icMask, uint flashIc)
{
	uint hole = ~icMask & 0xfff;
	uint cMask = 0xfff;
	uint iMask = 0;
	if (hole != 0) {
		cMask = (1u << firstbitlow(hole)) - 1;
		iMask = icMask & 0xfff & ~cMask;
	}
	uint replace = 0;
	if ((peControl & PE_CONTROL_FLSHC) != 0) {
		replace |= cMask;
	}
	if ((peControl & PE_CONTROL_FLSHI) != 0) {
		replace |= iMask;
	}
	return ((color & ~replace) | (flashIc & replace));
}

// シャドウ。すでに書き込まれている画素のI成分（輝度）を、シフトして返す。
// RSDW=0で右シフト（暗く）、RSDW=1で左シフト（明るく）。SSFT=0で1bit、SSFT=1で2bit。
// IとCの境界は、PE I-C mask registerの0のビット（PixelColorと同じ）。Iの範囲を超えるときは最大値にする。
// CAUTION: I-C maskにIがない（0のビットがない、またはIのビットがない）ときは、何もしない。
//          左シフトであふれるときは、最大値で止める（マニュアルに記述がない）。
//          ICM（TE controlのI-Cカラーモード）には関係なく、I-C maskでIを分ける 
uint ShadowColor(uint color, uint peControl, uint icMask)
{
	uint hole = ~icMask & 0xfff;
	if (hole == 0) {
		return (color);
	}
	uint cMask = (1u << firstbitlow(hole)) - 1;
	uint iMask = icMask & 0xfff & ~cMask;
	if (iMask == 0) {
		return (color);
	}
	uint sh = firstbitlow(iMask);
	uint iMax = iMask >> sh;
	uint amount = ((peControl & PE_CONTROL_SSFT) != 0) ? 2 : 1;
	uint i = (color & iMask) >> sh;
	if ((peControl & PE_CONTROL_RSDW) != 0) {
		i = min(i << amount, iMax);
	}
	else {
		i = i >> amount;
	}
	return ((color & ~iMask) | ((i << sh) & iMask));
}

// フォグ（1.6.3）、逆フォグ（1.6.4）。描く画素のIに、距離に比例した値と、ディザの乱数を足す（RFOG=1は引く）。
//   FOG=1, RFOG=0: Id = Is + random + Zs（遠方ほど明るくなる）
//   FOG=1, RFOG=1: Id = Is - (random + Zs)（遠方ほど暗くなる）
// 距離は、デバイス座標のZ（0xffffが最も手前）を反転した値（0が最も手前）とする。FWOZ=1のときは常に0。
// 乱数は、Display bufferのbit15:13（3bit）で、あらかじめバッファにロードしておく必要がある。DZD=1のときは0。
// CAUTION: 距離のIへの足し方は、マニュアルに記述がない。Iのビット数（I-C maskで決まる）に合わせて、
//          距離の上位ビットをIの単位に直して足す（距離0xffffでIが最大になる）。
//          乱数（0..7）は、Iの1段の8分の1ずつの重みで、距離の端数に足す。足し込みの上限・下限は、Iの範囲で止める。
//          距離は、Zの向きが、「遠方ほど明るい」「Z=0はフォグなし」という記述に合うように反転した 
uint FogColor(uint color, uint peControl, uint icMask, uint zs, uint random)
{
	uint hole = ~icMask & 0xfff;
	if (hole == 0) {
		return (color);
	}
	uint cMask = (1u << firstbitlow(hole)) - 1;
	uint iMask = icMask & 0xfff & ~cMask;
	if (iMask == 0) {
		return (color);
	}
	uint sh = firstbitlow(iMask);
	uint iMax = iMask >> sh;
	uint iBits = firstbithigh(iMax) + 1;
	uint dist = ((peControl & PE_CONTROL_FWOZ) != 0) ? 0 : (0xffff - (zs & 0xffff));
	uint step = 1u << (16 - iBits);
	uint amount = (dist + ((random * step) >> 3)) >> (16 - iBits);
	uint i = (color & iMask) >> sh;
	if ((peControl & PE_CONTROL_RFOG) != 0) {
		i = (i > amount) ? (i - amount) : 0;
	}
	else {
		i = min(i + amount, iMax);
	}
	return ((color & ~iMask) | ((i << sh) & iMask));
}

// メッシュ描画。画素が、メッシュのパターンで描く位置かどうか 
// x、yの下位2bitで、パターンの1bitを選ぶ（bit = y*4 + x）。1のビットだけ描く。
// MSH=1のときは、メッシュ描画は行わない（常に描く）。
// CAUTION: 320x200モードのx、yが、画素のどのアドレスの下位2bitなのかは、マニュアルに記述がない。
//          論理座標（描画の座標）の下位2bitを使う 
bool MeshPass(uint teControl, uint meshPattern, int2 p)
{
	if ((teControl & TE_CONTROL_MSH) != 0) {
		return (true);
	}
	uint bit = ((uint)(p.y & 3) << 2) | (uint)(p.x & 3);
	return (((meshPattern >> bit) & 1) != 0);
}

// 線分a→bの上の画素か。上のとき、線分の上の位置（長い軸に沿った、aからの画素数n。0からlen）を返す。
// 線分は、長いほうの軸（同じ長さならX）に沿って1画素ずつ進み、もう一方の軸は四捨五入する。
// 端点を含む。a == bのときは、その1点（n=0、len=1）。
// CAUTION: 直線の画素の選び方は、マニュアルに記述がない。縮退した三角形（OnSegment）と、
//          線分（Poly line、Line list）で、同じ規則を使う 
bool SegmentIndex(int2 a, int2 b, int2 p, out int n, out int len)
{
	int2 d = b - a;
	int2 q = p - a;
	n = 0;
	len = 1;
	if ((d.x == 0) && (d.y == 0)) {
		return (all(q == int2(0, 0)));
	}
	if (abs(d.x) >= abs(d.y)) {
		len = abs(d.x);
		if ((q.x < min(0, d.x)) || (q.x > max(0, d.x))) {
			return (false);
		}
		n = abs(q.x);
		float y = (float)d.y * (float)q.x / (float)d.x;
		return (q.y == (int)floor(y + 0.5));
	}
	len = abs(d.y);
	if ((q.y < min(0, d.y)) || (q.y > max(0, d.y))) {
		return (false);
	}
	n = abs(q.y);
	float x = (float)d.x * (float)q.y / (float)d.y;
	return (q.x == (int)floor(x + 0.5));
}

// 縮退した三角形（RJM=1で頂点が重なったもの）の、直線または点の上の画素か。
// 2頂点が重なっているときは残りの2点を結ぶ直線、3頂点が重なっているときは点（マニュアル 注3）。
bool OnSegment(TRIANGLE tri, int2 p)
{
	int2 a = int2(tri.p[0].dx, tri.p[0].dy);
	int2 b = int2(tri.p[1].dx, tri.p[1].dy);
	if (all(a == b)) {
		b = int2(tri.p[2].dx, tri.p[2].dy);
	}
	int n;
	int len;
	return (SegmentIndex(a, b, p, n, len));
}

// 符号つき16bitの取り出し（下位、上位）
int Lo16(uint w)
{
	return ((int)(w << 16) >> 16);
}
int Hi16(uint w)
{
	return ((int)w >> 16);
}

// スプライト1個の描画（1画素分）。pは論理座標。dcolはDisplay buffer、zbufはZ bufferの画素。
// スキャンは、パターン上の位置 (srcPos + Off + 0.5) から、1画素ごとに (XScan, YScan) だけ進み、
// 次の行へは (-YScan, XScan) だけ動く（1.7.8の固定小数点。Fnc 1、2は、XScan=1.0、YScan=0、Off=0）。
// Fnc 4は、行ごとのOff / Scanを使い、行の間の移動はない（行パラメータが、行の先頭を決める）。
// 左右、上下反転は、表示の走査の向きを逆にする。
// パターンのSrcの矩形（srcPos..srcPos+size、両端を含む）の外は透明。バンクの外（256以上）も透明。
// 透明（色コード0）の画素は、D、Zとも書かない。
// 書き込み：Display bufferの下位12bit=色（PDDのときは書かない）、上位4bit=Flag setをORする。
//          Z bufferはZWENのとき書く（PDDでも書く）。PVLDは、Flag setで立てる（自動では立てない）。
// CAUTION: PE mask / PE target（WBEN）は、スプライトには効かせない（PEを通らない）。メッシュも効かない。
//          Z比較は、PEと同じ Zd <= Zs。Hidden clearのとき、PVLD[1]=0の画素のZdはclear Z。
// 衝突判定（CDEN=1で、collectが真のとき）：描く画素（透明でなく、Z比較を通った）ごとに、描き込む前の
//   Display bufferのbit15:12と、Flag checkのANDを、CDres.idxのフィールドへORする。
//   自分のFlag setの書き込みの前の値を使う。
// CAUTION: Z比較に落ちた画素は、判定しない（マニュアルに記述がない）。
//          Fnc 1のZ値はclear Zなので、Z比較をしない（Zcmp=0）のが普通 
void SpriteDraw(PE_PROCESS e, uint o, int2 p, bool collect, inout uint dcol, inout uint zbuf)
{
	uint flags = Sprites[o];
	int dispX = Lo16(Sprites[o + 1]);
	int dispY = Hi16(Sprites[o + 1]);
	int dw = (int)(Sprites[o + 2] & 0xffff);
	int dh = (int)(Sprites[o + 2] >> 16);
	int dx = p.x - dispX;
	int dy = p.y - dispY;
	if ((dx < 0) || (dx >= dw) || (dy < 0) || (dy >= dh)) {
		return;
	}
	int k = ((flags & SPRITE_FLAG_HFLIP) != 0) ? (dw - 1 - dx) : dx;
	int r = ((flags & SPRITE_FLAG_VFLIP) != 0) ? (dh - 1 - dy) : dy;

	int sw = (int)(Sprites[o + 3] & 0xffff);
	int sh = (int)(Sprites[o + 3] >> 16);
	int srcX = (int)(Sprites[o + 4] & 0xffff);
	int srcY = (int)(Sprites[o + 4] >> 16);
	uint fnc = (flags >> 16) & 0xf;
	int u;
	int v;
	if (fnc == 4) {
		uint rb = Sprites[o + 8] + (uint)r * 2;
		uint w0 = Sprites[rb];
		uint w1 = Sprites[rb + 1];
		u = ((srcX + Lo16(w0)) << 8) + 128 + k * Lo16(w1);
		v = ((srcY + Hi16(w0)) << 8) + 128 + k * Hi16(w1);
	}
	else {
		uint w0 = Sprites[o + 6];
		uint w1 = Sprites[o + 7];
		int xs = Lo16(w1);
		int ys = Hi16(w1);
		u = ((srcX + Lo16(w0)) << 8) + 128 + k * xs - r * ys;
		v = ((srcY + Hi16(w0)) << 8) + 128 + k * ys + r * xs;
	}
	int tx = u >> 8;
	int ty = v >> 8;
	if ((tx < srcX) || (tx >= (srcX + sw)) || (ty < srcY) || (ty >= (srcY + sh))
		|| (tx < 0) || (tx > 255) || (ty < 0) || (ty > 255)) {
		return;
	}

	uint slot = Sprites[o + 9];
	if ((slot == TEXTURE_MISSING) || (slot == TEXTURE_NONE)) {
		return;
	}
	uint n = (uint)ty * 256 + (uint)tx;
	uint pair = Textures[slot * TEXTURE_WORDS + (n >> 1)];
	uint raw = (((n & 1) != 0) ? (pair >> 16) : pair) & 0x1ff;
	uint texel = ((e.peControl & PE_CONTROL_C12M) != 0) ? raw : UnpackTexel(raw, e.icMask);
	if (texel == 0) {
		return;
	}

	uint zs = Sprites[o + 5] & 0xffff;
	if ((flags & SPRITE_FLAG_ZCMP) != 0) {
		uint zd = zbuf;
		if (((e.dpctl & DPCTL_HCE) != 0) && ((dcol & PVLD_Z) == 0)) {
			zd = e.clearZ & 0xffff;
		}
		if (zd > zs) {
			return;
		}
	}
	if (collect && ((flags & SPRITE_FLAG_CDEN) != 0)) {
		uint hit = ((dcol >> 12) & 0xf) & ((flags >> 20) & 0xf);
		if (hit != 0) {
			InterlockedOr(CdResult[(flags >> 12) & 7], hit);
		}
	}
	if ((flags & SPRITE_FLAG_PDD) == 0) {
		dcol = (dcol & ~0x0fffu) | (texel & 0xfff);
	}
	dcol |= ((flags >> 8) & 0xf) << 12;
	if ((flags & SPRITE_FLAG_ZWEN) != 0) {
		zbuf = zs;
	}
}

// エントリ 
[numthreads(256, 1, 1)]
void main(
	uint3 GTid : SV_GroupThreadID,
	uint3 GId  : SV_GroupID)
{
	uint x = GTid.x;
	uint y = GId.y;
	uint pos = y * 256 + x;

	// 物理座標から論理座標へ戻す。描画対象外の画素は、クリアだけ受ける。
	// 320x200モードの物理の行は、x<256の部分が0〜199行、x>=256の部分の折り返しが200〜249行
	// （論理y=0〜199 → y'=y/4+200 = 200〜249）。250行以降は、どの論理座標にも対応しない 
	bool valid = true;
	int2 p = int2(x, y);
	if (Wide != 0) {
		if (y >= 250) {
			valid = false;
		}
		else if (y >= 200) {
			p = int2(256 + (x & 63), (y - 200) * 4 + (x >> 6));
		}
	}
	else if (y >= 240) {
		valid = false;
	}

	// MODE_PROBEは、プローブ用のバッファを読み書きする。MODE_COPY_TO_PROBEは、実際のバッファを読んで、
	// プローブ用のバッファへ書く（コピー）。MODE_REALは、実際のバッファを読み書きする 
	bool fromProbe = (Mode == MODE_PROBE);
	bool toProbe = (Mode == MODE_PROBE) || (Mode == MODE_COPY_TO_PROBE);
	uint color[2];
	color[0] = fromProbe ? PBuff0[pos] : Buff0[pos];
	color[1] = fromProbe ? PBuff1[pos] : Buff1[pos];
	uint zbuf = fromProbe ? PZBuff[pos] : ZBuff[pos];

	for (uint i = First; i < First + Count; i++) {
		PE_PROCESS e = Processes[i];
		uint t = e.buffer & 1;

		uint mask = e.mask & 0xffff;
		if (e.kind == PE_PROCESS_CLEAR) {

			// マスクが1のビットだけクリアされる。0のビットは前の値が残る。
			// clear maskはDisplay bufferだけに効く。Z bufferは全ビットがclearZになる 
			color[t] = (color[t] & ~mask) | (e.clearColor & mask);
			zbuf = e.clearZ & 0xffff;
		}
		else if (e.kind == PE_PROCESS_CLEAR_TEXTURE) {

			// テクスチャからコピーしてクリア（CWT）。色の下位12bitはテクスチャから、上位4bitはclear colorから。
			// グループを越えて折り返さない領域と、表示されない画素は、clear colorで埋める。
			// clear maskは、Display bufferだけに効く。Z bufferは、clearZで埋める 
			uint cwtCol = 0;
			uint v = e.clearColor & 0xffff;
			if (valid && CwtColor(e, p, cwtCol)) {
				v = (v & 0xf000) | (cwtCol & 0xfff);
			}
			color[t] = (color[t] & ~mask) | (v & mask);
			zbuf = e.clearZ & 0xffff;
		}
		else if (e.kind == PE_PROCESS_INVALIDATE) {

			// Hidden clear。画素の色は触らず、PVLDを「未描画」にする。
			// Video outが実際にクリアするのは、Display buffer[15..14]の2bitだけ（Appendix B 注3）。
			// clear maskが1のビットが、clear colorになる。衝突判定のフラグと併用するときのため 
			uint vmask = mask & 0xc000;
			color[t] = (color[t] & ~PVLD_MASK & ~vmask) | (e.clearColor & vmask);
		}
		else if (e.kind == PE_PROCESS_READ) {

			// Read pixel（3.6.7）。この処理の順序の位置での画素の値を、エントリの結果へ書く。
			// エントリは、CPUが画素ごとにまとめてある（PixStart/PixList）ので、自分の画素のエントリだけを見る。
			// この処理が受け持つエントリは、imageOffsetからimageCount個。
			// 値は、Display bufferの16bit（上位4bitを含む）を下位に、Z bufferの16bitを上位に詰める。
			// DisplayとZのどちらを返すかは、RBSEL（PE target register）で、返す側が選ぶ 
			uint k = PixStart[pos];
			uint kEnd = PixStart[pos + 1];
			for (; k < kEnd; k++) {
				uint ent = PixList[k];
				if ((ent >= e.imageOffset) && (ent < (e.imageOffset + e.imageCount))) {
					ReadBuff[ent * 2 + 1] = (color[t] & 0xffff) | ((zbuf & 0xffff) << 16);
				}
			}
		}
		else if ((e.kind == PE_PROCESS_FILL) || (e.kind == PE_PROCESS_PUT)) {

			// Fill buffer（3.6.10.1）、Put image（3.6.6）。矩形の中の画素に、値を書く。
			// 書き込みはPE target registerのWBENに従う（Display bufferとZ bufferを別々に止められる）。
			// Fill bufferは、PE mask registerもDisplay bufferに効く。
			// Put imageは、イメージの16bitをそのままDisplay bufferに書く（上位4bitもデータの値。
			// ディザの乱数面をロードするのに使う）。
			// CAUTION: Put imageにPE mask registerが効くかは、マニュアルに記述がない（Fill bufferには明記）。ここでは効かせない。
			// CAUTION: イメージは、矩形の左上から右へ、1行ずつ下へ並ぶものとする。イメージが矩形に足りないとき、
			//          足りない画素は書かない。矩形がleft>rightまたはtop>bottomのときは、何も書かない。
			// CAUTION: 矩形の座標がバッファの外（物理256x256に入らない）のときの動作は不明。ここでは、論理座標が
			//          有効な画素だけを書く 
			if (valid && (p.x >= (int)e.left) && (p.x <= (int)e.right) && (p.y >= (int)e.top) && (p.y <= (int)e.bottom)) {
				uint wd = 0;
				uint wz = e.clearZ & 0xffff;
				bool have = true;
				uint dmask = 0xffff;
				if (e.kind == PE_PROCESS_FILL) {
					wd = e.clearColor & 0xffff;
					dmask = e.mask & 0xffff;
				}
				else {
					uint w = e.right - e.left + 1;
					uint idx = (uint)(p.y - (int)e.top) * w + (uint)(p.x - (int)e.left);
					if (e.imageMode == 0) {
						have = (idx < e.imageCount);
						if (have) {
							wd = Image[e.imageOffset + idx] & 0xffff;
						}
					}
					else {
						have = ((idx * 2 + 1) < e.imageCount);
						if (have) {
							wd = Image[e.imageOffset + idx * 2] & 0xffff;
							wz = Image[e.imageOffset + idx * 2 + 1] & 0xffff;
						}
					}
				}
				if (have) {
					if ((e.peTarget & PE_TARGET_WBEN_D) != 0) {
						color[t] = (color[t] & ~dmask) | (wd & dmask);
					}
					if ((e.peTarget & PE_TARGET_WBEN_Z) != 0) {
						zbuf = wz;
					}
				}
			}
		}
		else if (e.kind == PE_PROCESS_SPRITE) {

			// スプライト。起動1回分のレコードを、順に適用する。
			// Sprite window clip（論理座標。両端を含む）の外は描かない。窓の値は、バッファの大きさに関わらない 
			if (valid && (p.x >= (int)e.left) && (p.x <= (int)e.right) && (p.y >= (int)e.top) && (p.y <= (int)e.bottom)) {
				uint dc = color[t];
				for (uint si = 0; si < e.imageCount; si++) {
					SpriteDraw(e, e.imageOffset + si * SPRITE_WORDS, p, (CdTarget == (i + 1)), dc, zbuf);
				}
				color[t] = dc;
			}
		}
		else if (valid) {

			// kind=0 三角形、kind=8 線分。画素の判定とZ、色の重みだけが違い、以降の画素の処理は共通 
			TRIANGLE tri = e.tri;
			int e0 = Edge(int2(tri.p[0].dx, tri.p[0].dy), int2(tri.p[1].dx, tri.p[1].dy), p);
			int e1 = Edge(int2(tri.p[1].dx, tri.p[1].dy), int2(tri.p[2].dx, tri.p[2].dy), p);
			int e2 = Edge(int2(tri.p[2].dx, tri.p[2].dy), int2(tri.p[0].dx, tri.p[0].dy), p);
			bool inside = ((e0 >= 0) && (e1 >= 0) && (e2 >= 0)) || ((e0 <= 0) && (e1 <= 0) && (e2 <= 0));
			bool inBox = all(p >= int2(tri.minX, tri.minY)) && all(p <= int2(tri.maxX, tri.maxY));
			// 画素のZと、色の補間の重み。
			// 三角形の画素のZは、頂点のZ（デバイス座標。TEでクリップ済みで0〜65535）を、辺の関数から求めた
			// 重みで線形補間し、小数部は切り捨てる。
			// 頂点0を基準にした差で計算するので、Zが同じ頂点の三角形はそのZになる。
			// CAUTION: 画素ごとのZの補間方法は、マニュアルに記述がない 
			// 縮退した三角形（面積0。RJM=1で頂点が重なったもの）は、直線や点として描かれ、ZとIは
			// 第1頂点の値になる（マニュアル 注3）。色の重みを頂点0だけにする。
			// CAUTION: 「第1頂点」は、コマンドパケットで最初に入力された頂点だが、ストリップの偶数番目の
			//          三角形は、TEが頂点を入れ替えて渡すので、入れ替えたあとの頂点0になる 
			// 線分（kind=8）は、端点0→端点1の線分の上の画素で、Zと色のIを、線分の上の位置で線形補間する。
			// 重みは、e0=0、e2=n（長い軸に沿った端点0からの画素数）、e1=len-n（lenは長い軸の長さ）にする。
			// こうすると、三角形の補間式がそのまま使え、和（e0+e1+e2）はlenになる。
			// Zは、32bitに収まる整数の計算で、小数部を切り捨てる（端点では、端点のZになる）。
			// CAUTION: 線分のZ、Iの補間の方法は、マニュアルに記述がない。三角形と同じ「線形、小数部切り捨て」にする 
			bool hit = false;
			uint zs = (uint)tri.p[0].z;
			if (e.kind == PE_PROCESS_LINE) {
				int n;
				int len;
				hit = inBox && SegmentIndex(int2(tri.p[0].dx, tri.p[0].dy), int2(tri.p[1].dx, tri.p[1].dy), p, n, len);
				e0 = 0;
				e1 = len - n;
				e2 = n;
				// z0 + floor(n * dz / len)。dz = len * dzq + dzr（0 <= dzr < len）に分けて、32bitを超えないようにする。
				// デバイス座標のZは、TEでクリップ済みなので、dzは65535までに収まる 
				int dz = tri.p[1].z - tri.p[0].z;
				int dzq = dz / len;
				int dzr = dz - dzq * len;
				if (dzr < 0) {
					dzr += len;
					dzq -= 1;
				}
				zs = (uint)(tri.p[0].z + n * dzq + (n * dzr) / len);
			}
			else if (tri.area != 0) {
				hit = inside && inBox;
				float sum = (float)(e0 + e1 + e2);
				float dz1 = (float)(tri.p[1].z - tri.p[0].z);
				float dz2 = (float)(tri.p[2].z - tri.p[0].z);
				zs = (uint)((float)tri.p[0].z + ((float)e2 * dz1 + (float)e0 * dz2) / sum);
			}
			else {
				hit = inBox && OnSegment(tri, p);
				e0 = 0;
				e1 = 1;
				e2 = 0;
			}
			if (hit && MeshPass(e.teControl, e.meshPattern, p)) {

				// Z比較（1.6.1）。Zd <= Zs ならZsの画素が手前で、等しいときも通る（後から描いたほうが残る）。
				// ZCAT=1のときは比較せず、常に通す。
				// CAUTION: ZCAT=0でWBEN[1]（Z buffer書き込み許可）=0の組み合わせは、Z bufferへの
				//			アクセスが禁止され、描画動作が不定になる（3.6.9.2）。ここでは、Z bufferの値を
				//			そのまま使って比較する 
				// Hidden clear（HCE=1）のとき、PVLDが「未描画」の画素は、Z bufferの値ではなく、
				// PE clear Z value registerの値と比較する（Zがクリアされた扱い）。
				// CAUTION: 未描画の画素のZをclear Zとみなすのは、マニュアルに記述がない
				//			（HCEはZ比較の動作を指定する、とだけある）。Zの有効はPVLD[1]で判定する 
				uint zd = zbuf;
				if (((e.dpctl & DPCTL_HCE) != 0) && ((color[t] & PVLD_Z) == 0)) {
					zd = e.clearZ & 0xffff;
				}
				bool zPass = ((e.peControl & PE_CONTROL_ZCAT) != 0) || (zd <= zs);

				// テクスチャ。透明な画素は、D、Zとも書かない 
				bool textured = (e.texSlot != TEXTURE_NONE);
				uint texCol = 0;
				if (textured && !TextureColor(e, tri, e0, e1, e2, texCol)) {
					zPass = false;
				}
				if (zPass) {
					// 書き込むビットと値。PE mask registerでビットごとにマスクされる。
					// Display bufferへの書き込み：色（下位12bit）、上位4bitの1111のうち、オーバーレイ（bit15:14）と
					//   PVLD[0]（bit12）。Z bufferへの書き込み：PVLD[1]（bit13）。
					// WBEN=11のときは、3D描画のピクセルの上位4bitが1111になる 
					uint wbits = 0;
					uint wval = 0;
					bool ditherPlane = false;
					if ((e.peTarget & PE_TARGET_WBEN_D) != 0) {
						if ((e.peControl & PE_CONTROL_SDW) != 0) {

							// シャドウモード。色は書き込まず、すでにある画素のIだけをシフトする。
							// 上位4bit（オーバーレイ、PVLD）は変えない。
							// CAUTION: Hidden clear（HCE=1）で、まだ描かれていない画素（PVLD[0]=0）は、
							//          書き込まれたI成分がないので、何もしない 
							bool written = ((e.dpctl & DPCTL_HCE) == 0) || ((color[t] & PVLD_D) != 0);
							if (written) {
								wbits |= 0x0fff;
								wval |= ShadowColor(color[t] & 0xfff, e.peControl, e.icMask);
							}
						}
						else {
							uint col = textured ? texCol : PixelColor(tri, e.icMask, e.teControl, e0, e1, e2);
							col = FlashColor(col, e.peControl, e.icMask, e.flashIc);
							if ((e.peControl & PE_CONTROL_FOG) != 0) {

								// フォグ。DZD=0のときは、Display bufferの上位3bitを、ディザの乱数として読む。
								// このとき上位4bitは乱数面なので、書き換えない（オーバーレイ、PVLDとは排他）。
								// CAUTION: フラッシュとフォグが同時に有効なときは、フラッシュのあとにフォグを掛ける 
								uint random = 0;
								if ((e.peControl & PE_CONTROL_DZD) == 0) {
									random = (color[t] >> 13) & 7;
									ditherPlane = true;
								}
								col = FogColor(col, e.peControl, e.icMask, zs, random);
							}
							if (ditherPlane) {
								wbits |= 0x0fff;
								wval |= col;
							}
							else {
								wbits |= 0xdfff;
								wval |= 0xd000 | col;
							}
						}
					}
					if ((e.peTarget & PE_TARGET_WBEN_Z) != 0) {
						if (!ditherPlane) {
							wbits |= PVLD_Z;
							wval |= PVLD_Z;
						}
						zbuf = zs;
					}
					wbits &= mask;
					color[t] = (color[t] & ~wbits) | (wval & wbits);
				}
			}
		}
	}
	if (toProbe) {
		PBuff0[pos] = color[0];
		PBuff1[pos] = color[1];
		PZBuff[pos] = zbuf;
	}
	else {
		Buff0[pos] = color[0];
		Buff1[pos] = color[1];
		ZBuff[pos] = zbuf;
	}
}

