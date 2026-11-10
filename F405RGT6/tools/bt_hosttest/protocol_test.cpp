#include <QCoreApplication>
#include <QImage>
#include <QTimer>
#include <QEventLoop>
#include <QSerialPort>
#include <deque>
#include <cstdio>
#include <cstdlib>
#include "serialio.h"
extern "C" {
void fw_reset(void);
void fw_input(const char *, int);
int fw_output(char *, int);
void fw_step(unsigned);
unsigned fw_completed(void), fw_taken(void), fw_received(void);
unsigned fw_xedges(void), fw_yedges(void);
int fw_laser(void), fw_paused(void), fw_running(void), fw_waiting(void);
void fw_limit(int), fw_block_tx(int);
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
            io.holdDown = io.now - runningAt < 4200;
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

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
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
