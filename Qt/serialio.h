#ifndef SERIALIO_H
#define SERIALIO_H

#include <QByteArray>
#include <QObject>
#include <QQueue>
#include <QImage>
#include <QString>
#include <QStringList>

class QSerialPort;
class QTimer;
class QImage;

/**
 * 串口下发模块（默认 115200 / 8 数据位 / 无校验 / 1 停止位）
 *
 * ============================ 帧格式（v2：4 字节定长）============================
 *
 *  上位机 → 固件   数据帧（4 字节，无 CRC）
 *      0x55 | cmd | gray | 0xAA
 *      cmd  = 0x11 行内点 / 0x22 行尾点
 *      gray = 该点的出光灰度
 *
 *  固件 → 上位机   回显帧（4 字节）
 *      0x33 | cmd | gray | 0xCC
 *      cmd / gray 原样回带刚消费的那一条，上位机据此监看固件实际的输出顺序。
 *
 *  ★ 一帧 = 一个像素点。固件侧 RX_data[1024][2] 就是 1024 条这样的记录，
 *    主循环每消费一条就回显一条，上位机收到回显再补一条 —— 严格 1:1 流控。
 *
 *  ★ 0x22 的语义：挂在**行尾那个点**上，它本身属于刚结束的这一行，不是新行。
 *    固件实际不靠 cmd 换行（它自己按 x.cur_point >= x.all_point 换），
 *    cmd 只用于回显监看，让上位机能看出行边界落在哪。
 *
 * ============================ 配置字段交互 ============================
 *
 *  固件发（3 字节）：   0x44 | field | 0xBB
 *  上位机回（4 字节）： 0x44 | hi | lo | 0xBB      （16 位大端，高字节在前）
 *
 *  field 取值（与固件 configure.h 完全一致）：
 *    0x11  X 轴一行像素点（图像宽）
 *    0x22  Y 轴一列像素点（图像高）
 *    0x33  加工速度（固件当前只校验帧格式，不取用数值）
 *    0x44  X 作业原点
 *    0x55  Y 作业原点
 *
 *  ★ 固件是**逐项请求**的，一次只要一个字段，所以必须逐项应答；
 *    v1 那种「一个 69 字节大配置包一次搞定全部」的做法已经不适用。
 *  ★ 0x44 既是配置请求的帧头，又是 CtrlReqData（55 44 AA 的中间字节）——
 *    两者靠**首字节**区分（0x44 开头 vs 0x55 开头），不会混。
 *
 * ============================ 两种发送模式 ============================
 *
 * 【自由模式】free run —— 上位机按 setPacketInterval() 自己定节拍往外吐。
 *   简单，但不看固件脸色：固件消化不过来就在缓冲区里堆帧，最后丢帧/错位。
 *
 * 【握手模式】handshake —— **固件来要一条，上位机才发一条**。v2 协议下有两条
 *   驱动路径，同时存在、谁先到谁先发：
 *
 *   (a) 请求驱动：固件发 0x55 0x44 0xAA（3 字节）→ 上位机发一条数据帧（4 字节）
 *       BT_Init() 阶段靠它把固件的 1024 条启动缓冲填满。
 *   (b) 回显驱动：固件每消费一条就回显 0x33 cmd gray 0xCC（4 字节），
 *       上位机收到就补一条。主循环阶段靠它 —— 固件此时**不再发 55 44 AA**。
 *
 *   ★ 为什么 v2 要保留两条：BT_Init 阶段还没有任何回显，只有 (a) 能把缓冲填起来；
 *     进入主循环后固件只在消费时才回显，(b) 天然是背压信号，速率等于雕刻速率。
 *
 *   ⚠ 上行帧长度不统一：控制帧 3 字节（55 xx AA / 44 xx BB），回显帧 4 字节
 *     （33 cmd gray CC）。解析**必须按首字节分派 + 定长整体消费**，
 *     不能"见到 0xAA 就收"—— 回显帧的 cmd/gray 是任意值，跨帧拼凑会凑出假请求帧。
 *     见 m_rxBuf 的解析逻辑。
 *
 *   ⚠ 死锁风险：握手下若固件不再发 0x44（跑飞、断线、复位），上位机会一直等。
 *     用 setHandshakeTimeout() 兜底，超时后报错停发，别让界面无声卡住。
 *     ★ 超时表**只在收到第一个请求之后**才开始计（m_firstReqSeen）——
 *       否则"点完发送、人还没去按固件启动"这 3 秒就会误报超时。
 *       等第一个请求之前，等待无限长是正确行为。
 *
 *   ⚠ 队列必须**先装载**：握手模式下的数据来源是 m_queue，而 m_queue 只在
 *     调用 beginImage/feedRow（界面上是「发送整幅图」）时才被填。
 *     光打开串口不装队列，固件来要也没东西可发 —— 这是最常见的"没反应"原因。
 *
 *   ⚠⚠ 校验位必须两端一致！**默认用无校验 8N1**，因为实测固件就是按 8N1 发的。
 *
 *     踩过的坑（留档，因为这类错位极难自行看出）：
 *     最初按需求配了 8O1，而固件实际发 8N1，结果是
 *     收端把"停止位"当成"校验位"、再把下一帧"起始位"当成"停止位" →
 *     帧错误 → 重新找下降沿时晚一个 bit 才同步 → **从第 2 个字节起全部错位**。
 *     实测 0x55 0x44 0xAA 被解成 0x55 0x94 0xFD。
 *     因为 0x55/0x44/0xAA 的 1 的个数都是偶数，奇校验位恰好=停止位=1，
 *     所以**第 1 个字节既不错位也不报校验错**，极具迷惑性。
 *     判据：第 1 字节对、后面全乱 → 几乎一定是校验位/帧格式不匹配。
 *
 *     → 用 setPortParams() 可改；界面上有下拉框。
 *       若哪天要改回奇校验，**MCU 侧必须同步改成奇校验**，否则又是这个现象。
 */
class SerialIo : public QObject
{
    Q_OBJECT

public:
    /* 帧内控制字节 / 帧首字节 */
    enum Ctrl {
        CtrlInitTimeout = 0x10, /* 上行：固件接收超时上报（帧 55 10 AA）
                                   对应固件的 BT_INIT_TIMEOUT */
        CtrlData = 0x11,    /* 下行：行内点 */
        CtrlNewline = 0x22, /* 下行：行尾点（它本身属于刚结束的这一行） */
        CtrlEcho = 0x33,    /* 上行：回显帧头（33 cmd gray CC） */
        CtrlReqData = 0x44, /* 上行：取一条数据（帧 55 44 AA）；
                               同时也是配置字段请求的帧头（44 field BB） */
        CtrlReqCfg  = 0x55, /* 上行：老固件请求配置（帧 55 55 AA）—— 新握手已不发，保留兼容 */
        CtrlStart   = 0x66, /* 下行：启动帧（55 66 AA），**只在用户点「发送整幅图」时发** */
        CtrlReady   = 0x77, /* 上行：老固件就绪通知（55 77 AA）—— 新握手已不发，保留兼容 */
        CtrlAgain   = 0x88  /* 上行：请求重发上一帧（55 88 AA）。
                               固件收到帧尾不对时会发它，上位机必须把刚发出去的那一帧
                               原样再发一次；**不能算作新帧**（sentPkts 不递增）。 */
    };

    /* 配置字段编号：固件发 44 field BB，上位机回 44 hi lo BB */
    enum CfgField {
        CfgFieldX       = 0x11, /* X 轴一行像素点（图像宽）*/
        CfgFieldY       = 0x22, /* Y 轴一列像素点（图像高）*/
        CfgFieldSpeed   = 0x33, /* 加工速度（固件暂不取用，只校验帧）*/
        CfgFieldXOrigin = 0x44, /* X 作业原点 */
        CfgFieldYOrigin = 0x55  /* Y 作业原点 */
    };

    /* ==================== 雕刻回显（固件 → 上位机） ====================
       固件每消费一个像素回显一条，上位机实时画到监看画布上。

         偏移  长度  内容
           0     1   0x33          帧头
           1     1   cmd           0x11 行内点 / 0x22 行尾点（原样回带）
           2     1   出光灰度值     （固件实际用的那个值，0~255）
           3     1   0xCC          帧尾

       ★ 必须按首字节分派 + 定长整体消费：
         上行流里混着 3 字节控制帧（55 xx AA / 44 xx BB）和 4 字节回显帧
         （33 cmd gray CC）。回显帧的 cmd/gray 是任意值，连发时跨帧拼凑
         很容易凑出 "55 44 AA" 这种假请求帧 → 上位机多发一条 → 握手错乱。
         所以按首字节分派，每种帧各吃各的定长，互不干扰。

       ★ 帧里不带坐标，只带序号 —— 上位机按"第几个到达"依次落点。
         这恰好是最有价值的监控视角：画出来的是**固件实际的输出顺序**，
         固件若重复/跳行/错位，画面上会立刻显形。 */
    enum { ReportFrameBytes = 4, ReportHead = 0x33, ReportTail = 0xCC };

    /* 回传统计：收到多少条、丢弃多少条（帧尾不符） */
    int reportCount() const;
    int reportDropped() const;
    void resetReportStats();

    /* 回显监看开关：关掉后解析器不再尝试解析回显帧 */
    void setReportWatch(bool on);
    bool reportWatch() const;

    /* ==================== 回显驱动补货 ====================
       v2 固件的行为：
         · BT_Init() 阶段：主动发 55 44 AA 要，一次一条（共 1024 条启动缓冲）
         · 主循环阶段：**不再发 55 44 AA**，改为每消费一个点回显一条
                       33 cmd gray CC，等上位机补下一条

       所以主循环阶段只能靠"数回显"补货。v2 下是严格 1:1：
       收 1 条回显 → 补 1 条数据帧。

       ⚠ 预填充：主循环刚开始时固件手上还有 BT_Init 的 1024 条，
         严格说不需要预填充；但保留 2 条能容忍第一拍的抖动。 */
    void setEchoDriven(bool on);
    bool echoDriven() const;

    /* 每收到多少条回显补一帧。v2 默认 1（一帧 = 一个点）。 */
    void setEchoPerPacket(int n);
    int  echoPerPacket() const;

    /* 启动时主动预填充几帧。v2 默认 0（不预填充）。
       ★ 为什么不预填充：固件 BT_Init() 是严格「发一条 55 44 AA、收一条」，
         上位机主动发的帧会插进这个序列，被固件当成某个请求的应答 → 之后整体错位。
       ★ 上限 16：只在确知固件能容忍乱序时才开。 */
    void setPrefillCount(int n);
    int  prefillCount() const;

    /* 组装一条回显帧 {0x33, cmd, gray, 0xCC}（用于上位机自检 / 模拟发端） */
    static QByteArray buildReportFrame(quint8 cmd, quint8 gray);

    /* 校验位（对应界面下拉框，避免在头文件里引入 QSerialPort） */
    enum Parity { ParityNone = 0, ParityOdd = 1, ParityEven = 2 };

    /* 发送模式 */
    enum Mode {
        ModeFree = 0,       /* 自由模式：按包间隔自己吐 */
        ModeHandshake = 1   /* 握手模式：收到 0x55 0x44 0xAA 才发一包 */
    };

    explicit SerialIo(QObject *parent = 0);
    ~SerialIo();

    /* 按 "串口名|描述" 列表枚举可用端口 */
    static QStringList availablePorts();

    virtual bool isOpen() const;

    /* 打开串口；失败原因通过 errorString() 取 */
    bool open(const QString &portName);
    void close();

    /* 串口参数。默认 = 115200 / 8 数据位 / 无校验 / 1 停止位（与固件实测一致）。
       必须在 open() 之前调用才会生效；打开后修改请重新打开。 */
    void setPortParams(int baud, int dataBits, int parity, int stopBits);
    int  cfgBaud() const;
    int  cfgDataBits() const;
    int  cfgParity() const;       /* ParityNone / ParityOdd / ParityEven */
    int  cfgStopBits() const;     /* 0=1位 1=1.5位 2=2位 */
    QString cfgText() const;      /* 如 "115200 8-N-1"，用于显示与日志 */

    QString portName() const;
    QString errorString() const;
    QString stateText() const;

    /* 一帧的字节数：0x55 + cmd + gray + 0xAA = 4 */
    static int packetBytes();

    /* 发一条数据帧 {0x55, ctrl, gray, 0xAA}。返回 false = 串口未开 */
    bool sendPacket(quint8 ctrl, quint8 gray);

    /* 单独补一条行尾帧 {0x55, 0x22, 0x00, 0xAA}。
       feedRow 已经会自动给行尾那个点打 0x22，这个函数只在需要手动钉行边界时用。 */
    bool sendNewline();

    /* ---- 配置字段应答 ----
       固件逐项发 0x44 field 0xBB，上位机按 field 回 0x44 hi lo 0xBB。
       数值取自 setConfigValues() 存下来的那一组。 */
    /* 按字段号组一帧应答（4 字节）。静态，便于界面预览/自检。 */
    static QByteArray buildConfigFieldFrame(quint8 field, int xPixels, int yPixels,
                                            int speed, int xOrigin, int yOrigin);
    /* 立即写出一个字段应答；field 不认识时返回 false */
    bool writeConfigField(quint8 field);

    /* 手动把 5 个字段一次性答一遍（界面调试按钮用）。
       ★ 固件只在 BT_Send_Ctrl() 里主动要这 5 项，正常流程不需要手动发。 */
    bool sendConfigPacket(int xPixels, int yPixels, int speed);

    /* 配置的五个字段值（界面改动时同步过来；固件来要时用这组值应答） */
    void setConfigValues(int xPixels, int yPixels, int speed,
                         int xOrigin, int yOrigin);
    int  cfgXPixels() const;
    int  cfgYPixels() const;
    int  cfgSpeed() const;
    int  cfgXOrigin() const;      /* 作业原点 X（像素，2 字节大端） */
    int  cfgYOrigin() const;      /* 作业原点 Y（像素，2 字节大端） */

    /* ---- 流式推送 ---- */
    /* 开一幅图：记录尺寸/行号，弓字形倒序在这里生效 */
    void beginImage(int width, int height, bool bidi);
    /* 喂一整行（灰度字节，长度 = width）；内部每点组一帧，行尾那个点打 0x22 */
    void feedRow(const uchar *scanLine, int width);
    /* 结束一幅图：排空队列 */
    void endImage();

    /* 一次性把整幅图推完（小图用；大图请用 beginImage/feedRow） */
    void startStream(const QImage &gray, int rowWidth, bool bidi);

    void stopStream();                  /* 停节拍，保留队列 */
    void abortStream();                 /* 停 + 清队列 */
    bool isStreaming() const;

    /* 队列里还没发出去的字节数（用于流控） */
    int pendingBytes() const;
    /* 队列里还没发出去的**帧数**（握手模式下就是"固件还欠我几条"） */
    int pendingPackets() const;

    /* ---- 发送模式 ---- */
    void setMode(Mode m);
    Mode mode() const;
    bool isHandshake() const;

    /* ---- 握手请求帧（固件 → 上位机，均 3 字节，无 CRC）----
       0x55 0x44 0xAA   请求一条像素数据 → 上位机回一条数据帧（0x11 或 0x22）
       0x55 0x55 0xAA   请求下发配置     → 上位机回一个配置包（0x33）

       两者都是 0x55 开头、0xAA 结尾，只差中间那个字节，
       所以解析必须按 **3 字节精确匹配**（见 onReadyRead），
       不能用"见了 0xAA 就收"的宽松扫描 —— 否则下行包的回显会被误判。 */
    static QByteArray reqDataFrame();    /* {0x55, 0x44, 0xAA} */
    static QByteArray reqConfigFrame();  /* {0x55, 0x55, 0xAA} */

    /* ---- 固件错误上报（固件 → 上位机，3 字节）----
       0x55 0x10 0xAA   固件接收超时：它已经发出 0x44 请求，但在自己的超时窗口
                        （固件侧 REPLY_TIMEOUT_MS，默认 1 秒）内没收到完整的 4 字节
                        数据帧，固件 OLED 会显示 BT_RX TIMEOUT!!!。
                        上位机必须把"固件为什么收不到数据"讲清楚 ——
                        最常见的原因就是本机发送队列是空的（没点「发送整幅图」）。 */
    static QByteArray initTimeoutFrame(); /* {0x55, 0x10, 0xAA} */

    /* ---- 启动握手（固件先报告就绪，上位机再下令开始）----
       固件进 main() 后先停在 waiting() 里，反复发 0x55 0x77 0xAA 报告"我准备好了"；
       上位机收到就知道板子已就绪，等用户点「发送整幅图」把队列装好，
       再回一个 0x55 0x66 0xAA 让固件进入 BT_Init() 开始要数据。
       这样彻底避开"固件在 main() 开头就要数据、用户根本来不及点"的时序问题。 */
    static QByteArray readyFrame();  /* {0x55, 0x77, 0xAA}  固件 → 上位机 */
    static QByteArray startFrame();  /* {0x55, 0x66, 0xAA}  上位机 → 固件 */

    /* 下发启动命令（帧 55 66 AA）。返回 true = 已写进串口 */
    bool sendStart();

    /* 握手超时（毫秒）：等待 0x44 超过这个时间没等到就报错停发。
       0 = 不超时（一直等）。默认 3000。 */
    void setHandshakeTimeout(int ms);
    int  handshakeTimeout() const;

    /* 已收到的请求帧计数 / 已因握手发出的包数 */
    int requestCount() const;
    int handshakeSentCount() const;

    /* 发送节流：包间隔毫秒；0 = 不限速（仅用于本机虚拟串口联调）。
       ⚠ 握手模式下这个值只作为"两个响应之间最小间隔"的保险丝，
       真正的节拍由固件决定。 */
    void setPacketInterval(int ms);
    int  packetInterval() const;
    /* 依据"目标总时长(秒)"反推包间隔，用于把整幅图的耗时压在预期内 */
    void setIntervalByDuration(double seconds, int totalPackets);

    /* 日志回调：把每包摘要吐给界面 */
    void setLogCallback(void (*fn)(void *ctx, const QString &line), void *ctx);

signals:
    void opened(const QString &portName);
    void closed();
    void errorOccurred(const QString &msg);
    void packetSent(int ctrl, int pixelCount, quint16 crc, int bytesInFlight);
    void streamProgress(int sentPackets, int totalPackets, int sentRows, int totalRows);
    void packetIntervalAutoChanged(int ms);   /* setIntervalByDuration 反推结果 */
    void streamFinished(bool aborted);

    /* 握手：收到固件请求 / 等待请求超时 */
    void requestReceived(int seq, int remainingPackets);
    void configRequestReceived(int seq);      /* 收到 0x55 0x55 0xAA */
    void handshakeTimedOut(int waitedMs, int remainingPackets);
    void modeChanged(int mode);
    /* 收到任意上行字节（用于界面显示"我到底听到没有"） */
    void rxActivity(qint64 totalBytes);

    /* 固件主动上报的错误（帧 55 <code> AA）。
       code 目前只有 CtrlInitTimeout(0x10)；msg 是已写好的中文原因说明，界面直接显示即可。
       与 errorOccurred（串口自身出错）区分开：这条是"固件活着、但在抱怨"，
       说明串口链路是通的，问题出在数据供给或时序上。 */
    void firmwareError(int code, const QString &msg);

    /* 收到固件的就绪通知（帧 55 77 AA），count = 累计次数。
       固件会在 waiting() 里反复发，直到上位机回 0x55 0x66 0xAA 为止。 */
    void firmwareReady(int count);

    /* 固件回传了一个像素：seq = 第几个到达（从 0 开始），gray = 出光灰度值。
       ★ 界面按 seq 依次落点，画出的就是固件实际的输出顺序。 */
    void pixelReported(int seq, int gray);

private slots:
    void onTimerTick();
    void onBytesWritten(qint64 n);
    void onReadyRead();
    void onHandshakeTimeout();
    /* 延迟执行的预填充（避开固件处理 55 66 AA 时 abort RX 的窗口） */
    void onPrefillTimeout();

protected:
    virtual qint64 writeToPort(const QByteArray &bytes);

private:
    friend class SerialIoTest;
    void processIncoming(const QByteArray &chunk);
    qint64 writeFrame(const QByteArray &frame);
    bool flushWrites();
    void maybeFinishHandshake();
    QByteArray imagePacket(int index) const;
    QImage m_sourceImage;
    QQueue<QByteArray> m_expectedReports;
    QByteArray m_pendingWrite;
    bool m_streamActive = false;
    bool m_firmwareReady = false;
    bool m_waitStart = false;
    bool m_writeRetryPending = false;
    QByteArray buildPacket(quint8 ctrl, quint8 gray) const;
    void emitLog(const QString &line);
    /* 串口层面的错误（校验位错/帧错/掉线）——诊断"字节到了但解不出来"的关键 */
    void onPortError(int err);
    /* 队列降到低水位以下才返回，避免一次性把整幅图灌进驱动 */
    void waitQueueDrain();
    /* 真的有包要发、且没有被握手卡住时，才启动定时器 */
    void kickTimerIfNeeded();
    /* 从队列摘一包真正写出去；返回是否写了 */
    bool pumpOne();
    /* 握手模式收尾（幂等） */
    void finishHandshake(bool aborted);
    /* 回显异常日志限流（回显帧连续不断，格式错会刷屏） */
    bool mayLogReport();
    /* ---- 回显驱动补货 ---- */
    /* 回显计数跨过一包的点数时补一包；内部按"已补货计数"做增量，不会重复补 */
    void maybePumpByEcho();
    /* 启动时主动预填充几包（固件不再开口要，必须由上位机先喂） */
    void prefillPackets();

    QSerialPort *m_port;
    QTimer      *m_timer;
    QTimer      *m_hsTimer;
    QString      m_state;

    QQueue<QByteArray> m_queue;   /* 已封装好的整包 FIFO */
    QByteArray   m_lastFrame;     /* 最近下发的数据帧，仅保留记录，不执行重发 */
    qint64       m_inFlight;      /* 已交给驱动、尚未写完的字节数 */
    int          m_intervalMs;
    int          m_totalPkts;     /* 整幅图预期包数，仅用于进度显示 */
    int          m_sentPkts;

    /* 发送模式 */
    Mode         m_mode;
    QByteArray   m_rxBuf;         /* 上行字节累积缓冲（3 字节滑动窗） */
    int          m_reqCount;      /* 收到的取数据请求(0x44)总数 */
    int          m_cfgReqCount;   /* 收到的取配置请求(0x55)总数 */
    int          m_againCount;    /* 收到的重发请求(0x88)总数 —— 反映链路质量 */
    int          m_fwErrCount;    /* 收到的固件超时上报(0x10)总数 */
    int          m_readyCount;    /* 收到的固件就绪通知(0x77)总数 */
    int          m_hsSent;        /* 握手模式下已下发的包数 */
    int          m_hsTimeoutMs;
    bool         m_finished;      /* 本幅图已完成标记，防重复 emit */
    qint64       m_lastWriteMs;   /* 上一次真正写串口的时刻，用于最小间隔保险 */
    qint64       m_rxTotal;       /* 自打开以来收到的上行字节总数 */
    bool         m_firstReqSeen;  /* 是否已收到过第一个 0x44 请求（决定超时表何时起） */
    qint64       m_lastRxLogMs;   /* 上行日志限流，防止垃圾流刷爆日志窗口 */

    /* ---- 雕刻回传监看 ----
       ★ 解析从"搜 55 xx AA"改成"按首字节分派的状态机"：
           首字节 0x33 → 按回显帧收 4 字节（33 cmd gray CC）
           首字节 0x55 → 按请求帧收 3 字节（55 xx AA）
         两种帧混在同一字节流里也不会互相误判。 */
    bool         m_reportWatch;
    int          m_reportCount;
    int          m_reportDropped;
    int          m_lastReportLogMs;

    /* ---- 回显驱动补货（主循环阶段的主要流控方式）---- */
    bool         m_echoDriven;      /* true = 数回显补货 */
    int          m_echoPerPacket;   /* 兜底值（拿不到行信息时用），v2 默认 1 */
    int          m_prefillCount;    /* 旧主动预填接口参数；新流程默认 0，等待请求 */
    int          m_pumpedReports;   /* 上次补货时的回显计数增量基准 */

    /* ★ 按「行」精确补货
       v2 一帧一点，所以一行 = width 条回显 = width 帧，换算天然是 1:1。
       保留这套累加器是为了兼容"一帧多点"的旧行为，同时让补货能抗丢帧：
       用增量基准而不是取模，丢几条回显也不会永久错位。 */
    int          m_rowPixels;       /* 一行的像素数（= 图片宽度） */
    int          m_rowPackets;      /* 一行占几帧 = width（v2 一帧一点） */
    int          m_echoAccum;       /* 累加器：≥ m_rowPixels 就补一帧 */

    /* 串口参数（默认 115200 / 8 / 无校验 / 1） */
    int          m_cfgBaud;
    int          m_cfgDataBits;
    int          m_cfgParity;
    int          m_cfgStopBits;

    /* 配置字段的五个值 */
    int          m_cfgX;
    int          m_cfgY;
    int          m_cfgSpeed;
    int          m_cfgXOrigin;    /* 作业原点 X（像素，2 字节大端） */
    int          m_cfgYOrigin;    /* 作业原点 Y（像素，2 字节大端） */

    /* 图像级状态（beginImage 时重置） */
    int          m_imgW;
    int          m_imgH;
    bool         m_bidi;
    int          m_rowIndex;      /* 当前正在喂的行号，0 起 */
    int          m_sentRows;
    bool         m_aborted;

    void (*m_logFn)(void *ctx, const QString &line);
    void        *m_logCtx;
};

#endif // SERIALIO_H
