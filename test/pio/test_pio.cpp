//--------------------------------------------------------------------------------------------------
// File		: test_pio.cpp
// Desc		: PIO（デバッガ・パラレルポート）のボード側の単体テスト
//			: 資料（FXGABOAD.WRI 2.3）にあるのはアドレスと幅だけ。線の動きは、推測（pio_core.h の CAUTION）
//--------------------------------------------------------------------------------------------------
#include <stdio.h>
#include "emu/pio/pio_core.h"
#include "emu/pio/pio_stream.h"
#include "emu/bus/bus_core.h"

using namespace c62emu;

static int gFail = 0, gCount = 0;
#define CHECK(cond) do { gCount++; if (!(cond)) { gFail++; printf("  NG %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { gCount++; u32 _a = (u32)(a), _b = (u32)(b); \
	if (_a != _b) { gFail++; printf("  NG %s:%d  %s = %08X, expected %08X\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

static void testInitial()
{
	puts("initial");
	pio::Core c;
	c.reset();

	// ホストの線は無効（ストローブ 1）。データは 0 
	CHECK_EQ(c.readReg(PIO_REG_DATA_IN), 0);
	CHECK_EQ(c.readReg(PIO_REG_DATA_OUT), 0);
	CHECK_EQ(c.readReg(PIO_REG_CTRL), PIO_CTRL_STB | PIO_CTRL_UNUSED);
	CHECK_EQ(c.readReg(PIO_REG_RSV), PIO_RSV_VALUE);
	CHECK(!c.isOutputFull());
	CHECK(!c.getBoardAck());
}

static void testHostToBoard()
{
	puts("host to board");
	pio::Core c;
	c.reset();

	// ボードは、起動時に応答線とビット5を 1 にする 
	c.writeReg(PIO_REG_CTRL, PIO_CTRL_ACK | PIO_CTRL_B5);
	CHECK(c.getBoardAck());

	// ホストは、データを置いて、ストローブを 0 にする 
	c.setData(0x48);
	CHECK_EQ(c.readReg(PIO_REG_CTRL) & PIO_CTRL_STB, PIO_CTRL_STB);	// まだ 1
	c.setStrobe(false);
	CHECK_EQ(c.readReg(PIO_REG_CTRL) & PIO_CTRL_STB, 0);
	CHECK_EQ(c.readReg(PIO_REG_DATA_IN), 0x48);

	// ボードは、データを読んで、応答線を 0 にする。ビット5は残る 
	c.writeReg(PIO_REG_CTRL, PIO_CTRL_B5);
	CHECK(!c.getBoardAck());
	CHECK_EQ(c.readReg(PIO_REG_CTRL) & (PIO_CTRL_ACK | PIO_CTRL_B5), PIO_CTRL_B5);

	// ホストは、ストローブを 1 に戻す。ボードは、応答線を 1 に戻す 
	c.setStrobe(true);
	CHECK_EQ(c.readReg(PIO_REG_CTRL) & PIO_CTRL_STB, PIO_CTRL_STB);
	c.writeReg(PIO_REG_CTRL, PIO_CTRL_ACK | PIO_CTRL_B5);
	CHECK(c.getBoardAck());

	// データ線は、変えるまで残る 
	CHECK_EQ(c.readReg(PIO_REG_DATA_IN), 0x48);
}

static void testBoardToHost()
{
	puts("board to host");
	pio::Core c;
	c.reset();

	// ボードが書くと、出力バッファが埋まる。ホストはデータを読める 
	c.writeReg(PIO_REG_DATA_OUT, 0x08);
	CHECK(c.isOutputFull());
	CHECK_EQ(c.getData(), 0x08);
	CHECK_EQ(c.readReg(PIO_REG_CTRL) & PIO_CTRL_OBF, PIO_CTRL_OBF);

	// ホストが応答線を 0 にすると、空になる 
	c.setAck(false);
	CHECK(!c.isOutputFull());
	CHECK_EQ(c.readReg(PIO_REG_CTRL) & PIO_CTRL_OBF, 0);

	// 応答線が 0 のまま、ボードが次を書く。応答線を 1 に戻すだけでは、空にならない 
	c.writeReg(PIO_REG_DATA_OUT, 0x11);
	CHECK(c.isOutputFull());
	c.setAck(true);
	CHECK(c.isOutputFull());
	CHECK_EQ(c.getData(), 0x11);

	// 次の立ち下がりで空になる。0 のままもう一度 0 にしても、何も起きない 
	c.setAck(false);
	CHECK(!c.isOutputFull());
	c.writeReg(PIO_REG_DATA_OUT, 0x22);
	c.setAck(false);
	CHECK(c.isOutputFull());

	// 埋まっている間に書くと、上書き。埋まったまま 
	c.writeReg(PIO_REG_DATA_OUT, 0x33);
	CHECK(c.isOutputFull());
	CHECK_EQ(c.getData(), 0x33);
}

static void testCtrlBits()
{
	puts("ctrl bits");
	pio::Core c;
	c.reset();

	// 読み出し専用のビット（OBF、STB）は書けない。ボードが書けるのはビット4、5だけ 
	c.writeReg(PIO_REG_CTRL, 0xFF);
	CHECK_EQ(c.readReg(PIO_REG_CTRL), PIO_CTRL_ACK | PIO_CTRL_B5 | PIO_CTRL_STB | PIO_CTRL_UNUSED);
	c.writeReg(PIO_REG_CTRL, 0x00);
	CHECK_EQ(c.readReg(PIO_REG_CTRL), PIO_CTRL_STB | PIO_CTRL_UNUSED);

	// DATA_IN、RSV に書いても何も起きない 
	c.setData(0x5A);
	c.writeReg(PIO_REG_DATA_IN, 0x12);
	c.writeReg(PIO_REG_RSV, 0x34);
	CHECK_EQ(c.readReg(PIO_REG_DATA_IN), 0x5A);
	CHECK_EQ(c.readReg(PIO_REG_RSV), PIO_RSV_VALUE);
	CHECK(!c.isOutputFull());

	// 範囲外の番号は 0 
	CHECK_EQ(c.readReg(9), 0);
	c.writeReg(9, 0xFF);
}

static void testReset()
{
	puts("reset");
	pio::Core c;
	c.reset();

	c.setData(0x77);
	c.setStrobe(false);
	c.setAck(false);
	c.writeReg(PIO_REG_DATA_OUT, 0x99);
	c.writeReg(PIO_REG_CTRL, PIO_CTRL_ACK | PIO_CTRL_B5);
	CHECK(c.isOutputFull());

	// ボードの状態は戻る。ホストが出している線は、そのまま 
	c.reset();
	CHECK(!c.isOutputFull());
	CHECK_EQ(c.getData(), 0);
	CHECK(!c.getBoardAck());
	CHECK_EQ(c.readReg(PIO_REG_DATA_IN), 0x77);
	CHECK_EQ(c.readReg(PIO_REG_CTRL), PIO_CTRL_UNUSED);		// ストローブは 0 のまま 

	// 応答線が 0 のままなので、立ち下がりは起きない 
	c.writeReg(PIO_REG_DATA_OUT, 0x01);
	c.setAck(false);
	CHECK(c.isOutputFull());
}

static void testObserved()
{
	puts("observed on hardware");
	pio::Core c;
	c.reset();

	// 実機のモニタの待機中。ボードが F800_0002 に FF を書いたまま、ホストは取っていない。
	// ホストの線は無効。応答、ビット5 は 1。F800_0002、F800_0004 は FF に見える 
	c.writeReg(PIO_REG_CTRL, PIO_CTRL_ACK | PIO_CTRL_B5);
	c.writeReg(PIO_REG_DATA_OUT, 0xFF);
	CHECK_EQ(c.readReg(PIO_REG_DATA_OUT), 0xFF);
	CHECK_EQ(c.readReg(PIO_REG_CTRL), 0xFF);
}

// NMI の出力先 
class NmiProbe : public IIrqLine {
public:
	NmiProbe() : asserted(false), calls(0) { }
	void setIrq(bool a) override { asserted = a; calls++; }
	bool asserted;
	int calls;
};

static void testBreak()
{
	puts("break");
	pio::Core c;
	NmiProbe nmi;
	c.setNmiLine(&nmi);
	c.reset();

	// 初期値は無効。ホストが 0 にしている間だけ NMI。戻すと下がる 
	CHECK(!nmi.asserted);
	c.setBreak(false);
	CHECK(nmi.asserted);
	CHECK_EQ(nmi.calls, 1);
	c.setBreak(false);
	CHECK_EQ(nmi.calls, 1);
	c.setBreak(true);
	CHECK(!nmi.asserted);
	CHECK_EQ(nmi.calls, 2);

	// ボードのリセットでは、ブレーク線は変わらない。NMI も出し直さない 
	c.setBreak(false);
	c.reset();
	CHECK(nmi.asserted);
	CHECK_EQ(nmi.calls, 3);

	// 出力先をつなぐ前から有効だったら、つないだときに出す。つながなくても動く 
	pio::Core d;
	d.setBreak(false);
	NmiProbe late;
	d.setNmiLine(&late);
	CHECK(late.asserted);
	pio::Core e;
	e.setBreak(false);
	e.setBreak(true);
}

static void testBus()
{
	puts("via bus");
	bus::Core b;
	pio::Core c;
	c.reset();
	CHECK(b.attachReg(bus::BUSDEV_PIO, &c));

	// F800_0000: ホストのデータ。F800_0002: ボードのデータ。F800_0004: 制御 
	c.setData(0xA5);
	CHECK_EQ(b.read8(0xF8000000), 0xA5);
	b.write8(0xF8000002, 0x3C);
	CHECK_EQ(c.getData(), 0x3C);
	CHECK(c.isOutputFull());
	CHECK_EQ(b.read8(0xF8000004) & PIO_CTRL_OBF, PIO_CTRL_OBF);
	CHECK_EQ(b.read8(0xF8000006), PIO_RSV_VALUE);
	b.write8(0xF8000004, PIO_CTRL_ACK);
	CHECK(c.getBoardAck());

	// 16ビットアクセスも、下位8ビットの1回 
	b.write16(0xF8000002, 0x1234);
	CHECK_EQ(c.getData(), 0x34);
}

static void testStream()
{
	puts("stream");
	const u8 idle = PIO_CTRL_ACK | PIO_CTRL_B5;
	pio::Core c;
	NmiProbe nmi;
	c.setNmiLine(&nmi);
	{
		pio::Stream s(&c);
		c.reset();

		// ボードの準備ができる（応答が 1）まで、送り始めない 
		const u8 msg[] = { 0x48, 0x75, 0x07 };
		s.send(msg, 3);
		CHECK_EQ(c.readReg(PIO_REG_CTRL) & PIO_CTRL_STB, PIO_CTRL_STB);
		c.writeReg(PIO_REG_CTRL, idle);

		// ボード側のプログラムの手順で、順に受け取れる。ストローブは、ボードが書いたその場で動く 
		for (u32 i = 0; i < 3; i++) {
			CHECK_EQ(c.readReg(PIO_REG_CTRL) & PIO_CTRL_STB, 0);
			CHECK_EQ(c.readReg(PIO_REG_DATA_IN), msg[i]);
			CHECK_EQ(s.sendCount(), 3 - i);
			c.writeReg(PIO_REG_CTRL, PIO_CTRL_B5);
			CHECK_EQ(c.readReg(PIO_REG_CTRL) & PIO_CTRL_STB, PIO_CTRL_STB);
			c.writeReg(PIO_REG_CTRL, idle);
		}
		CHECK_EQ(s.sendCount(), 0);
		CHECK_EQ(c.readReg(PIO_REG_CTRL) & PIO_CTRL_STB, PIO_CTRL_STB);

		// ボードから。書いたその場で取るので、出力バッファはすぐ空になる 
		for (u32 i = 0; i < 5; i++) {
			c.writeReg(PIO_REG_DATA_OUT, (u16)(0x30 + i));
			CHECK_EQ(c.readReg(PIO_REG_CTRL) & PIO_CTRL_OBF, 0);
		}
		CHECK_EQ(s.recvCount(), 5);
		u8 buf[8];
		CHECK_EQ(s.recv(buf, 2), 2);
		CHECK_EQ(s.recv(buf + 2, 8 - 2), 3);
		CHECK_EQ(s.recv(buf, 0), 0);
		for (u32 i = 0; i < 5; i++) {
			CHECK_EQ(buf[i], 0x30 + i);
		}

		// たまりすぎたら、ボードを待たせる。取り出すと再開する 
		for (u32 i = 0; i < PIO_STREAM_RECV_MAX; i++) {
			c.writeReg(PIO_REG_DATA_OUT, (u16)(i & 0xFF));
		}
		CHECK_EQ(c.readReg(PIO_REG_CTRL) & PIO_CTRL_OBF, 0);
		c.writeReg(PIO_REG_DATA_OUT, 0x99);
		CHECK_EQ(c.readReg(PIO_REG_CTRL) & PIO_CTRL_OBF, PIO_CTRL_OBF);
		CHECK_EQ(s.recvCount(), PIO_STREAM_RECV_MAX);
		CHECK_EQ(s.recv(buf, 1), 1);
		CHECK_EQ(buf[0], 0);
		CHECK_EQ(c.readReg(PIO_REG_CTRL) & PIO_CTRL_OBF, 0);
		CHECK_EQ(s.recvCount(), PIO_STREAM_RECV_MAX);

		// ブレークは、線を 0 にして戻すので、2回変わる 
		int calls = nmi.calls;
		s.breakProgram();
		CHECK_EQ(nmi.calls, calls + 2);
		CHECK(!nmi.asserted);

		// 送っている途中のリセットで、すべて捨てて、線は無効に戻る 
		s.send(msg, 3);
		CHECK_EQ(c.readReg(PIO_REG_CTRL) & PIO_CTRL_STB, 0);
		c.reset();
		CHECK_EQ(s.sendCount(), 0);
		CHECK_EQ(s.recvCount(), 0);
		CHECK_EQ(c.readReg(PIO_REG_CTRL) & PIO_CTRL_STB, PIO_CTRL_STB);
		s.send(msg, 1);
		c.writeReg(PIO_REG_CTRL, idle);
		CHECK_EQ(c.readReg(PIO_REG_CTRL) & PIO_CTRL_STB, 0);
		CHECK_EQ(c.readReg(PIO_REG_DATA_IN), 0x48);
	}

	// 破棄したあとは、誰も取らない。線は無効 
	CHECK_EQ(c.readReg(PIO_REG_CTRL) & PIO_CTRL_STB, PIO_CTRL_STB);
	c.writeReg(PIO_REG_DATA_OUT, 1);
	CHECK(c.isOutputFull());
}

int main()
{
	testInitial();
	testHostToBoard();
	testBoardToHost();
	testCtrlBits();
	testReset();
	testObserved();
	testBreak();
	testBus();
	testStream();
	printf("%d checks, %d failed\n", gCount, gFail);
	return (gFail ? 1 : 0);
}
