#include <QCoreApplication>
#include <QImage>
#include <QTimer>
#include <QEventLoop>
#include <QSerialPort>
#include <deque>
#include <vector>
#include <utility>
#include <cstdio>
#include <cstdlib>
#include "serialio.h"
extern "C" {
#include "../../Core/Inc/step_motor.h"
void fw_reset(void);
void fw_input(const char *, int);
int fw_output(char *, int);
void fw_step(unsigned);
unsigned fw_completed(void), fw_taken(void), fw_received(void);
unsigned fw_xedges(void), fw_yedges(void);
int fw_laser(void), fw_paused(void), fw_running(void), fw_waiting(void);
void fw_limit(int), fw_block_tx(int);
int fw_position(int, int, int, int);
unsigned fw_xposition(void), fw_yposition(void);
unsigned fw_first_ticks(void), fw_last_ticks(void), fw_fastest_ticks(void);
}
#define CHECK(expr) do { if (!(expr)) { \
    std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); std::abort(); \
} } while (0)

/* No COM driver is required: only the transport is replaced. Production Qt
 * parsing, image packing, flow control, V1 delays and firmware ISR all run. */
class SerialIoTest : public SerialIo {
public:
    struct Delivery { int due; QByteArray data; };
    std::deque<Delivery> down, up;
    int now = 0, latency = 40, maxWrite = 2;
    int successes = 0, aborts = 0;
    bool holdDown = false;
    QByteArray sent;
    SerialIoTest() {
        connect(this, &SerialIo::streamFinished, this, [this](bool aborted) {
            if (aborted) ++aborts; else ++successes;
        });
    }
    bool isOpen() const override { return true; }
    qint64 writeToPort(const QByteArray &bytes) override {
        const QByteArray part = bytes.left(maxWrite);
        sent += part;
        down.push_back({now + latency, part});
        return part.size();
    }
    void receive(const QByteArray &bytes) { processIncoming(bytes); }
    void timeout() { onHandshakeTimeout(); }
    void resourceError() { onPortError(int(QSerialPort::ResourceError)); }
    bool watchdogActive() const { return m_hsTimer->isActive(); }
    int retainedPackets() const { return m_queue.size() + m_expectedReports.size(); }
    void advance() {
        ++now;
        // Accepted bytes can be acknowledged before reaching the remote MCU.
        for (int i = 0; i < 32 && (m_inFlight > 0 || !m_pendingWrite.isEmpty()); ++i)
            onBytesWritten(m_inFlight);
        while (!holdDown && !down.empty() && down.front().due <= now) {
            const QByteArray bytes = down.front().data;
            down.pop_front();
            fw_input(bytes.constData(), bytes.size());
        }
        for (int i = 0; i < 20; ++i) fw_step(50);
        char bytes[7];
        int n;
        while ((n = fw_output(bytes, 1 + now % 7)) > 0)
            up.push_back({now + latency, QByteArray(bytes, n)});
        while (!up.empty() && up.front().due <= now) {
            const QByteArray bytes = up.front().data;
            up.pop_front();
            processIncoming(bytes);
        }
    }
};

static QImage image(int w, int h) {
    QImage out(w, h, QImage::Format_Grayscale8);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            out.scanLine(y)[x] = uchar((x * 53 + y * 37) & 255);
    return out;
}

static void job(int w, int h, bool stall, bool backpressure) {
    fw_reset();
    SerialIoTest io;
    const QImage src = image(w, h);
    io.setConfigValues(w, h, 100, 0, 0);
    io.startStream(src, w, true);
    CHECK(io.isStreaming());
    // Starting before the MCU's first ready notification must work.
    CHECK(io.sent.isEmpty());
    bool sawPause = false, blocked = false;
    int runningAt = -1, blockAt = -1;
    for (int t = 0; t < 180000 && io.isStreaming(); ++t) {
        if (fw_running() && runningAt < 0) runningAt = io.now;
        if (stall && runningAt >= 0)
            io.holdDown = io.now - runningAt < 4800;
        if (backpressure && fw_completed() >= 3 && !blocked) {
            fw_block_tx(1); blockAt = io.now; blocked = true;
        }
        if (blockAt >= 0 && io.now - blockAt >= 20) fw_block_tx(0);
        io.advance();
        sawPause |= fw_paused() != 0;
        CHECK(fw_received() >= fw_taken());
        CHECK(fw_received() - fw_taken() <= 1024);
        CHECK(io.retainedPackets() <= 1024);
        if (fw_completed() < unsigned(w * h)) CHECK(io.successes == 0);
    }
    CHECK(io.successes == 1 && io.aborts == 0);
    CHECK(io.reportCount() == w * h);
    CHECK(fw_completed() == unsigned(w * h));
    CHECK(fw_xedges() == unsigned(w * h * 96));
    CHECK(fw_yedges() == unsigned((h - 1) * 96));
    CHECK(!fw_laser());
    if (stall) CHECK(sawPause);
    // Validate exact pixels including AA/55/33/CC payloads and odd-row order.
    int pixel = 0;
    for (int i = 0; i < io.sent.size();) {
        const unsigned char head = io.sent.at(i);
        if (head == 0x44) { i += 4; continue; }
        CHECK(head == 0x55);
        const unsigned char cmd = io.sent.at(i + 1);
        if (cmd == 0x66 || cmd == 0x99) { i += 3; continue; }
        CHECK(i + 3 < io.sent.size());
        const int row = pixel / w, col = pixel % w;
        CHECK(cmd == (col == w - 1 ? 0x22 : 0x11));
        CHECK(uchar(io.sent.at(i + 2)) == src.constScanLine(row)[row & 1 ? w - 1 - col : col]);
        ++pixel; i += 4;
    }
    CHECK(pixel == w * h);
    std::printf("PASS %dx%d%s%s (%d ms simulated)\n", w, h,
                stall ? " underflow/resume" : "", backpressure ? " TX backpressure" : "", io.now);
}

static void stopTests() {
    for (int scenario = 0; scenario < 3; ++scenario) {
        fw_reset();
        SerialIoTest io;
        QImage src = image(80, 40); src.fill(255);
        io.startStream(src, src.width(), true);
        for (int t = 0; t < 30000 && !fw_laser(); ++t) io.advance();
        CHECK(fw_laser());
        if (scenario == 0) io.abortStream();
        if (scenario == 1) io.timeout();
        if (scenario == 2) fw_limit(1);
        for (int t = 0; t < 500 && (!fw_waiting() || io.isStreaming()); ++t) io.advance();
        CHECK(io.aborts == 1 && io.successes == 0);
        CHECK(!fw_laser() && fw_waiting());
    }
    std::puts("PASS cancel, watchdog and limit stop");
}

static void badReportTest() {
    fw_reset(); SerialIoTest io;
    const QImage src = image(2, 1);
    io.startStream(src, 2, true);
    io.receive(SerialIo::readyFrame());
    io.receive(SerialIo::reqDataFrame());
    io.receive(SerialIo::buildReportFrame(0x11, 0xFE));
    CHECK(io.aborts == 1 && !io.isStreaming());
    std::puts("PASS mismatched report stops instead of shifting the image");
}

static void lifecycleTests() {
    // Complete multiple jobs without resetting either side.
    fw_reset(); SerialIoTest io;
    for (int run = 0; run < 3; ++run) {
        const QImage src = image(7 + run, 3);
        io.startStream(src, src.width(), true);
        CHECK(!io.sendNewline()); // Lazy source is not the manual packet queue.
        for (int t = 0; t < 30000 && io.isStreaming(); ++t) io.advance();
        CHECK(io.successes == run + 1 && io.aborts == 0);
        CHECK(io.reportCount() == src.width() * src.height());
        CHECK(!fw_laser());
    }
    // Interrupt an exposure and start another job after the stop handshake.
    QImage src = image(80, 40); src.fill(255);
    io.startStream(src, src.width(), true);
    for (int t = 0; t < 30000 && !fw_laser(); ++t) io.advance();
    CHECK(fw_laser());
    io.abortStream();
    for (int t = 0; t < 1000; ++t) io.advance();
    CHECK(fw_waiting() && !fw_laser());
    src = image(3, 2); io.startStream(src, 3, true);
    for (int t = 0; t < 30000 && io.isStreaming(); ++t) io.advance();
    CHECK(io.successes == 4 && io.aborts == 1 && io.reportCount() == 6);
    std::puts("PASS repeated jobs and restart after exposure abort");
}

static void failureTests() {
    for (int scenario = 0; scenario < 2; ++scenario) {
        fw_reset(); SerialIoTest io;
        const QImage src = image(80, 40);
        io.startStream(src, src.width(), true);
        for (int t = 0; t < 30000 && !fw_running(); ++t) io.advance();
        CHECK(fw_running());
        if (scenario == 0) {
            // Hold all replacement pixels beyond the firmware's 5s RX timeout.
            io.holdDown = true;
        } else {
            const char malformed[] = {char(0x55), char(0x11), char(0x7F), 0};
            fw_input(malformed, sizeof(malformed));
        }
        for (int t = 0; t < 12000 && io.isStreaming(); ++t) io.advance();
        CHECK(io.aborts == 1 && io.successes == 0 && !fw_laser());
    }
    fw_reset(); SerialIoTest io;
    io.startStream(image(2, 1), 2, true);
    io.resourceError();
    CHECK(!io.isStreaming() && io.aborts == 1);
    // Partial input and noise must not start/restart the progress watchdog.
    io.startStream(image(2, 1), 2, true);
    CHECK(!io.watchdogActive());
    io.receive(QByteArray(1, char(0x33)));
    CHECK(!io.watchdogActive());
    io.abortStream();
    // A stop/error in the same read as the last report takes priority.
    SerialIoTest last;
    last.startStream(image(1, 1), 1, true);
    last.receive(SerialIo::readyFrame());
    last.receive(SerialIo::reqDataFrame());
    last.advance(); // Drain local writes, still before the first remote delivery.
    QByteArray result = SerialIo::buildReportFrame(0x22, 0);
    result.append(char(0x55)); result.append(char(0x10)); result.append(char(0xAA));
    last.receive(result);
    CHECK(last.successes == 0 && last.aborts == 1);
    std::puts("PASS firmware RX timeout, malformed pixel, disconnect and watchdog");
}

static void zeroWriteTest() {
    SerialIoTest io;
    io.maxWrite = 0;
    io.startStream(image(1, 1), 1, true);
    io.receive(SerialIo::readyFrame());
    CHECK(io.sent.isEmpty() && io.isStreaming());
    io.maxWrite = 2;
    QEventLoop loop;
    QTimer::singleShot(35, &loop, &QEventLoop::quit);
    loop.exec();
    io.advance();
    CHECK(io.sent == SerialIo::startFrame());
    io.abortStream();
    std::puts("PASS serial write returning zero retries without losing frame");
}

static void motionTests() {
    CHECK(!MotionProfile_Configure(84000000, 2626, 0, 2000, 100000));
    CHECK(MotionProfile_Configure(84000000, 2626, 100, 2000, 100000));
    const unsigned start = MotionProfile_StartTicks();
    CHECK(start == 21000);
    unsigned fastest = start;
    for (unsigned count : {1U, 2U, 3U, 48U, 100U, 1000U, 5000U}) {
        motion_profile profile; MotionProfile_Reset(&profile);
        std::vector<unsigned> ticks;
        for (unsigned i = 0; i < count; ++i) {
            const unsigned period = MotionProfile_NextTicks(&profile, count - i);
            CHECK(period >= 2626 && period <= start);
            fastest = qMin(fastest, period);
            ticks.push_back(period);
        }
        CHECK(ticks.front() == start && ticks.back() == start);
        for (unsigned i = 0; i < count; ++i) CHECK(ticks[i] == ticks[count - 1U - i]);
        for (unsigned i = 1; i <= (count - 1U) / 2U; ++i) CHECK(ticks[i] <= ticks[i-1]);
    }
    CHECK(fastest < start);
    CHECK(MotionProfile_Configure(84000000, 2626, 50, 2000, 100000));
    motion_profile slower; MotionProfile_Reset(&slower);
    for (unsigned i = 0; i < 10000; ++i) CHECK(MotionProfile_NextTicks(&slower, 10000-i) >= 5252);
    // A ramp longer than the table reduces the attainable speed.
    CHECK(MotionProfile_Configure(84000000, 2626, 100, 2000, 1));
    MotionProfile_Reset(&slower);
    for (unsigned i = 0; i < 10000; ++i)
        CHECK(MotionProfile_NextTicks(&slower, 10000-i) >= 20900);
    for (const auto &lengths : {std::pair<unsigned,unsigned>(0,0), {1,0}, {0,48}, {7,3}, {300,401}, {4800,960}}) {
        motion_line line; MotionLine_Init(&line, lengths.first, lengths.second);
        unsigned nx=0, ny=0;
        while (line.completed < line.total) {
            const unsigned axes=MotionLine_Next(&line);
            nx += (axes & 1U) != 0; ny += (axes & 2U) != 0;
            CHECK(nx == (uint64_t(line.completed) * lengths.first) / line.total);
            CHECK(ny == (uint64_t(line.completed) * lengths.second) / line.total);
        }
        CHECK(nx == lengths.first && ny == lengths.second);
        CHECK(MotionLine_Next(&line) == 0);
    }
    std::puts("PASS trapezoid/triangle symmetry, speed caps, short moves and XY interpolation");
}

static void positioningTests() {
    for (int direction = 0; direction < 2; ++direction) {
        fw_reset();
        CHECK(MotionProfile_Configure(84000000, 2626, 100, 2000, 100000));
        CHECK(fw_position(direction ? 73 : 0, direction ? 29 : 0,
                          direction ? 0 : 73, direction ? 0 : 29) == 1);
        CHECK(fw_xposition() == unsigned(direction ? 0 : 73));
        CHECK(fw_yposition() == unsigned(direction ? 0 : 29));
        CHECK(fw_xedges() == 73U * 96 && fw_yedges() == 29U * 96);
        CHECK(!fw_laser());
    }
    fw_reset();
    CHECK(MotionProfile_Configure(84000000, 2626, 100, 2000, 100000));
    CHECK(fw_position(0,0,0,0) == 1);
    CHECK(fw_xedges() == 0 && fw_yedges() == 0);
    fw_limit(1);
    CHECK(fw_position(0,0,10,10) == -1);
    CHECK(fw_xedges() == 0 && fw_yedges() == 0 && !fw_laser());
    CHECK(fw_position(0,0,-1,0) == -1);
    std::puts("PASS production XY positioning, reverse moves, exact pulses and limit stop");
}

static int speedJob(int percent) {
    fw_reset(); SerialIoTest io;
    io.setConfigValues(65, 1, percent, 0, 0);
    io.startStream(image(65, 1), 65, true);
    for (int i=0; i<40000 && io.isStreaming(); ++i) io.advance();
    CHECK(io.successes == 1 && io.aborts == 0 && io.reportCount() == 65);
    CHECK(fw_xedges() == 65U * 96 && fw_yedges() == 0);
    CHECK(fw_first_ticks() == MotionProfile_StartTicks());
    CHECK(fw_last_ticks() == MotionProfile_StartTicks());
    CHECK(fw_fastest_ticks() >= unsigned((2626 * 100 + percent - 1) / percent));
    return io.now;
}

static void speedTests() {
    const int full = speedJob(100), half = speedJob(50), minimum = speedJob(1);
    CHECK(full < half && half < minimum);
    std::printf("PASS actual scan speed 100%%=%dms 50%%=%dms 1%%=%dms, slow start/end", full, half, minimum);
    std::puts("");
}

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    motionTests();
    positioningTests();
    speedTests();
    job(1, 1, false, false);
    job(7, 9, false, false);
    job(32, 32, false, false);
    job(65, 33, false, true);
    job(113, 130, true, false); // > one DWT wrap, >1024 points, non-aligned rows.
    stopTests();
    badReportTest();
    lifecycleTests();
    failureTests();
    zeroWriteTest();
    std::puts("All Bluetooth protocol integration tests passed.");
    return 0;
}
