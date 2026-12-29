// コンピュートシェーダー 
// Aurora ラスタライザー（ビデオ出力） 
//
// Frameのfrontを、VdcSelへ渡すOutputへ転送する。
// Outputの1ラインは342ドット。VCEは、5MHzで左の256ドット、7MHzで341.33ドットを使う。
// 1回のDispatchで、RowFirst以上RowEnd未満のラスターだけを出力する。
// frontの切り替わり（Hblankスワップ）のたびに、ラスターの区間ごとに呼ばれる。
// バッファへの描画は AurFrameProcess.csh が行う。
//
// ビデオ出力の内容
//   ・垂直のずらし（VTIMのEVB - VCEの表示開始ラスター）
//   ・水平のずらし（HTIMのEHB - VCEの表示開始ドット）
//   ・320x200モードの、物理アドレスの折り返しの解消
//   ・12bit -> 9bit（I-Cモードは IC mask register で I と C をつなぐ。Indexモードは下位9bit）
//   ・オーバーレイ面（Display buffer[15..14]。OLEN=1）をOverlay LUTで置き換える
//   ・VDATA[11]（SVD11で選んだDisplay bufferのbit）と、Video out disable（VOD）
//   範囲外は0（透明）。
//
// 320x200モードのFrameの物理アドレス（マニュアル）
//   x>255: x'=(x-256)+(y%4)*64, y'=y/4+200
//
// CAUTION: 12bitモード（IC mask=全ビット1）で、HuC6261へ何が出るかは不明。下位9bitにする。
// I-Cモードの出力下位4bitが全部0のとき、HuC6261で透明になる（マニュアル）。HuC6273は特別な処理をしない
// （アプリがそのカラーコードを使わない）ので、ここでは何もしない。
//
// Hidden clear（マニュアルAppendix B）
//   Hidden clear（HCE=1）のとき、Displayの画素が「未描画」（PVLD[0]=bit12が0）のものは、
//   PE clear mask / clear colorで置き換えて出力する（その時点のレジスタの値。注2）。
//   CAUTION: 未描画の画素の出力が、clear colorそのものになるかは、マニュアルに記述がない。
//            「Video outがPVLDを操作することでクリア時間をゼロにする」とあることから、そう扱う。
//            PVLDの2bitが何に対応するかも記述がない。ここでは、PE target registerのWBENと同じ並びで、
//            PVLD[1]=Z、PVLD[0]=Display（AurFrameProcess.cshと同じ）とする
//
// Dispatch(1,240,1) numthreads(342,1,1)

RWBuffer<uint> Buff0	: register(u0);	// FrameBuff0 読むだけ。256x256
RWBuffer<uint> Buff1	: register(u1);	// FrameBuff1 読むだけ。256x256
RWBuffer<uint> Output	: register(u2);	// VdcSelへ渡す。342x240

cbuffer Control : register(b0) {
	uint	Front;		// frontのバッファ（0/1）
	uint	RowFirst;	// 出力するラスターの先頭 
	uint	RowEnd;		// 出力するラスターの終わり（含まない）
	uint	PeControl;	// PE control register
	uint	IcMask;		// PE I-C mask register
	int		ShiftY;		// EVB - VCE表示開始ラスター。正で下へ	
	uint	DpCtl;		// Display control register
	uint	ClearColor;	// PE clear color value register
	uint	ClearMask;	// PE clear mask register
	uint	Lut1;		// Overlay LUT[1]（12bit）
	uint	Lut2;		// Overlay LUT[2]
	uint	Lut3;		// Overlay LUT[3]
	int		ShiftX;		// EHB - VCE表示開始ドット。正で右へ 
};

#define	SCREEN_DOTS_MAX		(342)	// Outputの1ラインのドット数 

// PE control register 
#define	PE_CR_FLSHC			(1 << 0)	// Flash color
#define	PE_CR_FLSHI			(1 << 1)	// Flash intensity
#define	PE_CR_RFOG			(1 << 2)	// R-FOG 
#define	PE_CR_FOG			(1 << 3)	// Fog mode
#define	PE_CR_TLM			(1 << 4)	// Texture light mode
#define	PE_CR_TLEN			(1 << 5)	// Texture light enable
#define	PE_CR_DZD			(1 << 6)	// Dither disable
#define	PE_CR_PES			(1 << 7)	// PE sync
#define	PE_CR_OLEN			(1 << 8)	// Overlay enable
#define	PE_CR_ZCAT			(1 << 9)	// Z Compare Always True
#define	PE_CR_C12M			(1 << 10)	// Color 12bit mode
#define	PE_CR_WDM			(1 << 11)	// Wide display mode
#define	PE_CR_SDW			(1 << 12)	// Shadow mode
#define	PE_CR_RSDW			(1 << 13)	// Reversed shadow
#define	PE_CR_FWOZ			(1 << 14)	// Fog without Z
#define	PE_CR_SSFT			(1 << 15)	// Shadow bit shift
 
// Display control register
#define	DPCTL_HCE			(1 << 7)	// Hidden Clear Enable
#define	DPCTL_VOD			(1 << 12)	// Video out Disable。全画素を透明（全12bitが0）にする
#define	DPCTL_SVD11_SHIFT	(13)		// Select VD11（3bit）。VDATA[11]に出すDisplay bufferのbit

// Display bufferのPVLD（Pixel valid flag）。AurFrameProcess.cshと同じ割り当て 
#define	PVLD_D				(1 << 12)	// PVLD[0]。Display bufferの画素が描かれた

// エントリ 
[numthreads(SCREEN_DOTS_MAX, 1, 1)]
void main(
	uint3 GTid : SV_GroupThreadID,
	uint3 GId  : SV_GroupID)
{
	uint x = GTid.x;
	uint y = GId.y;
	if ((y < RowFirst) || (y >= RowEnd) || (y >= 240)) {
		return;
	}

	bool Wide = (PeControl & PE_CR_WDM) != 0;
	bool IndexMode = (PeControl & PE_CR_C12M) != 0;
	uint pos = y * SCREEN_DOTS_MAX + x;

	int sy = (int)y - ShiftY;
	int sx = (int)x - ShiftX;
	uint o = 0;

	if ((sy >= 0) && (sy < (Wide ? 200 : 240)) && (sx >= 0) && (sx < (Wide ? 320 : 256))) {

		// アドレス計算 
		uint at = (sx > 255) ? ((sy / 4 + 200) * 256 + (sx - 256) + (sy % 4) * 64) : (sy * 256 + sx);

		uint pix = (Front == 0) ? Buff0[at] : Buff1[at];
		if (((DpCtl & DPCTL_HCE) != 0) && ((pix & PVLD_D) == 0)) {
			pix = (pix & ~ClearMask) | (ClearColor & ClearMask);
		}
		uint c = pix & 0xfff;
		uint hole = ~IcMask & 0xfff;				// ic maskの0のビット（IとCの間）
		uint low = (1u << firstbitlow(hole)) - 1;	// Cのビット
		bool ic = (IndexMode == 0) && (hole != 0);
		o = ic ? ((c & low) | ((c >> 3) & ~low & 0x1ff)) : (c & 0x1ff);

		// オーバーレイ面（Display buffer[15..14]）。OLEN=1のとき、ディスプレイ面より優先して表示する。
		// 2bitをLUTで12bitへ拡張し、下位9bitがパレットのインデックスになる（上位3bitは無視）。
		// 0は透明で、ディスプレイ面が見える。OLENはswapのあとで有効になる（PeControlはswapでラッチした値）
		if ((PeControl & PE_CR_OLEN) != 0) {
			uint ov = (pix >> 14) & 3;
			if (ov != 0) {
				o = ((ov == 1) ? Lut1 : ((ov == 2) ? Lut2 : Lut3)) & 0x1ff;
			}
		}

		// VDATA[11]。SVD11で選んだDisplay bufferのbit（xx0=bit11、001=bit12、011=bit13、101=bit14、111=bit15）を、
		// 出力のbit11に載せる。
		// CAUTION: VDATA[11]をHuC6261が何に使うかは分からない。NtVdcSelは下位9bitしか渡さないので、
		//          ここで載せたbit11は、いまは使われない 
		uint svd = (DpCtl >> DPCTL_SVD11_SHIFT) & 7;
		uint vbit = ((svd & 1) != 0) ? (12 + (svd >> 1)) : 11;
		o |= ((pix >> vbit) & 1) << 11;
	}

	// Video out disable。Display bufferの内容に関係なく、常に透明（全12bitが0）を出す 
	if ((DpCtl & DPCTL_VOD) != 0) {
		o = 0;
	}
	Output[pos] = o;
}

