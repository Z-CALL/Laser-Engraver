#ifndef WIDGET_H
#define WIDGET_H

#include <QWidget>
#include <QImage>
#include <QElapsedTimer>

class QLabel;
class QLineEdit;
class QSpinBox;
class QCheckBox;
class QComboBox;
class QPushButton;
class QPlainTextEdit;
class QListWidget;
class QListWidgetItem;
class QStackedWidget;
class QProgressBar;
class SerialIo;

namespace Ui {
class Widget;
}

/**
 * 激光雕刻上位机：图片 -> 灰度 -> 导出 C 二维数组
 *
 * 只做离线转换：不发串口、不生成 G-code。
 * 导出的数组已按「运动顺序」排列（弓字形），固件可直接顺序消费。
 */
class Widget : public QWidget
{
    Q_OBJECT

public:
    explicit Widget(QWidget *parent = 0);
    ~Widget();

    /* ★ 界面设计尺寸（竖屏 600x1024）。
       屏幕适配（逆时针转 90° / 等比缩小到屏幕）统一交给 main.cpp 的显示层做，
       构造函数里**不要**再按 availableGeometry 改尺寸 —— 否则旋转前尺寸就被改掉了，
       转 90° 之后凑不出开发板要的 1024x600。 */
    static int designWidth()  { return 600; }
    static int designHeight() { return 1024; }

    /* ★ 内嵌提示层。
       旋转显示时整个界面被放进 QGraphicsScene，而 QMessageBox::warning/::question
       弹出来的是**独立顶层窗口**，不在场景里、不会跟着转（竖屏板上会看到歪 90° 的
       对话框）。所以这两个提示统一改成"界面的一部分"。
       原来的 QMessageBox::warning(this, ...) 换成 noticeInfo(...)，
       QMessageBox::question(this, ...) == Yes 换成 noticeConfirm(...)。 */
    void noticeInfo(const QString &title, const QString &text);
    bool noticeConfirm(const QString &title, const QString &text);

    /* SerialIo 日志回调的落点（供 C 风格回调函数调用） */
    void appendSerialLog(const QString &line);

private slots:
    void onOpenImage();       /* 载入图片 */
    void refreshGray();       /* 按当前参数重算灰度与预览 */
    void onSaveGrayArray();   /* 导出灰度 C 二维数组 */

    /* ★ 新增：导出「TF 卡图像」二进制文件（16 字节头 + 原始灰度字节）。
       拷到 TF 卡根目录（建议命名 IMG.BIN），固件那边用 tf_image.c 读。 */
    void onSaveCardImage();

    /* 串口面板 */
    void onSerialRefresh();   /* 重新枚举端口 */
    void onSerialOpenClose(); /* 打开/关闭串口 */
    void onSerialSend();      /* 按新协议下发整幅图 */
    void onSerialAbort();     /* 中止发送 */
    void onSerialPreview();   /* 只打包不发，把包结构打到日志 */
    void onSerialSendConfig();/* 下发配置包（控制位 0x33） */
    void onSerialConfigRequest(int seq); /* 固件发 0x55 0x55 0xAA 来要配置 */
    void onCfgValueChanged(); /* 配置的 X/Y/速度 改动 → 同步给 SerialIo */
    void onSerialIntervalChanged(int ms);
    void onSerialModeChanged(int idx);
    void onSerialHsTimeoutChanged(int ms);
    void onSerialPacketSent(int ctrl, int pixelCount, quint16 crc, int inFlight);
    void onSerialProgress(int sent, int total, int rows, int totalRows);
    void onSerialFinished(bool aborted);
    void onSerialError(const QString &msg);
    void onSerialRequestReceived(int seq, int remaining);
    void onSerialHandshakeTimeout(int waitedMs, int remaining);
    void onSerialRxActivity(qint64 totalBytes);
    void onSerialFirmwareError(int code, const QString &msg);
    void onSerialFirmwareReady(int count);
    void onSerialPixelReported(int seq, int gray);   /* 固件回传一个像素 */
    void onViewSwap();                                /* 灰度预览 ⇄ 回传监看 */

    /* 内嵌文件浏览面板 */
    void onFbUp();
    void onFbActivated(QListWidgetItem *item);
    void onFbClicked(QListWidgetItem *item);
    void onFbOpen();
    void onFbCancel();
    void onFbFilterChanged(int idx);

private:
    void buildUi();
    void setStatus(const QString &msg, bool ok);
    void logMsg(const QString &msg, bool ok);
    void updatePreview();
    void loadImage(const QString &path);
    QStringList buildGrayArrayLines() const;

    /* ★ 新增：拼出「TF 卡图像」的二进制内容（格式见 tf_image.h 的说明）：
       'GRY1' + u16 宽 + u16 高 + u32 数据字节数 + u32 CRC32 + 原始灰度字节。
       ★ 数据部分和 buildGrayArrayLines() 用的是**同一套规则**
         （弓字形倒序 + 灰度映射），所以两种导出出来的数据完全一致。 */
    QByteArray buildCardImageBinary() const;
    QImage buildBluetoothImage() const;
    void setTransferControls(bool active);

    /* 内嵌文件浏览面板（不弹独立窗口） */
    void enterFileBrowser(bool saveMode, const QStringList &filters,
                          const QString &suggested = QString());
    void refreshFbList();
    QStringList fbCurrentPatterns() const;

    /* ---- 雕刻回传监看 ----
       固件每消费一个像素回显一条（0x33 cmd 灰度 0xCC），这里把点依次打到画布上。
       ★ 按"第几个到达"落点：固件不报坐标，而按到达顺序画出来的正是
         **固件实际的输出顺序** —— 重复 / 跳行 / 错位会直接在画面上显形。 */
    void monitorBegin(int w, int h, bool bidi);   /* 开工：清空画布、切到监看页 */
    void monitorFeed(int gray);
    void monitorEnd(bool aborted);
    void monitorRepaint();
    void showViewPage(int page);       /* 0 = 灰度预览, 1 = 回传监看 */
    void updateViewSwapBtn();

    Ui::Widget *ui;

    QImage  m_srcImage;       /* 原图 */
    QImage  m_gray;           /* 灰度数据：黑=255（出光强度），导出用 */
    QImage  m_previewImg;     /* 预览图：翻回正常显示，深色 = 会烧的地方 */
    QString m_srcPath;

    QLabel    *m_preview;
    QLabel    *m_srcLabel;
    QLabel    *m_status;
    QSpinBox  *m_widthSpin;
    QSpinBox  *m_heightSpin;

    QCheckBox *m_bidiBox;     /* 弓字形：奇数行倒序 */
    QSpinBox  *m_grayLoSpin;  /* 灰度映射下限（导出 C 数组时用） */
    QSpinBox  *m_grayHiSpin;  /* 灰度映射上限（导出 C 数组时用） */
    QSpinBox  *m_grayCutSpin; /* ★ 背景截断阈值（雕刻用）：出光强度低于它的点归零 */

    QPushButton    *m_openBtn;
    QPushButton    *m_grayBtn;
    QPushButton    *m_cardBtn;         /* ★ 新增：导出 TF 卡图像 */
    QPlainTextEdit *m_log;

    /* ---- 串口下发 ---- */
    QComboBox    *m_serPortCombo;
    QPushButton  *m_serRefreshBtn;
    QPushButton  *m_serOpenBtn;
    QComboBox    *m_serBaudCombo;      /* 波特率 */
    QComboBox    *m_serDataCombo;      /* 数据位 */
    QComboBox    *m_serParityCombo;    /* 校验位：无/奇/偶 */
    QComboBox    *m_serStopCombo;      /* 停止位 */
    QComboBox    *m_serModeCombo;      /* 握手 / 自由 */
    QSpinBox     *m_serHsTimeoutSpin;  /* 握手超时 ms */
    QSpinBox     *m_serIntervalSpin;   /* 包间隔 ms，限速用 */
    QPushButton  *m_serSendBtn;
    QPushButton  *m_serAbortBtn;
    QPushButton  *m_serPreviewBtn;     /* 仅打包含但不发送 */
    /* 配置包（控制位 0x33）：X / Y / 加工速度 / 作业原点 */
    QSpinBox     *m_cfgXSpin;
    QSpinBox     *m_cfgYSpin;
    QSpinBox     *m_cfgSpeedSpin;
    QSpinBox     *m_cfgXOrgSpin;       /* X 轴作业原点（像素） */
    QSpinBox     *m_cfgYOrgSpin;       /* Y 轴作业原点（像素） */
    QPushButton  *m_serConfigBtn;
    QProgressBar *m_serBar;
    QLabel       *m_serInfo;
    SerialIo     *m_ser;
    QElapsedTimer m_serClock;
    int           m_serSentPkts;       /* 已发包数，握手进度显示用 */
    int           m_serTotalPkts;      /* 本幅图总包数 */
    qint64        m_serRxBytes;        /* 自打开以来收到的上行字节数 */

    /* ---- 雕刻回传监看 ---- */
    QStackedWidget *m_viewStack;       /* 0 = 灰度预览, 1 = 回传监看 */
    QLabel       *m_viewTitle;         /* 当前页标题 */
    QPushButton  *m_viewSwapBtn;       /* 手动切换两页 */
    QLabel       *m_monitor;           /* 监看画布 */
    QLabel       *m_monitorInfo;       /* 监看统计 */
    QImage        m_monitorImg;        /* 监看图像：灰度，边收边填 */
    bool          m_monitorActive;     /* 是否正在监看 */
    int           m_monitorW;
    int           m_monitorH;
    /* ★ 开工那一刻锁存的"是否弓字形" —— 不能实时读复选框：
       数据的方向是 sendImage 里 beginImage() 定的，
       若中途改了勾选，监看落点就和实际数据方向对不上，会画出"隔行镜像"的假故障。 */
    bool          m_monitorBidi;
    int           m_monitorGot;        /* 已收到的点数 */
    qint64        m_monitorLastPaintMs;/* 重绘节流 */

    /* ★ 自诊断：把"发出去的首包字节"和"固件回传的前几个灰度"直接对着打出来。
       目的：一眼分开两种完全不同的故障 ——
         · 发出去是真实值、回传全是 0  → 固件没吃到我发的包（链路/时序）
         · 发出去本来就是 0            → 数据被灰度阈值砍光了
       复现"机器在动但不雕刻、回显全白"时，这两行就是判据。 */
    QString       m_monitorFirstHex;   /* 固件回传的前若干灰度，累积成串 */
    bool          m_firstPktAllZero;   /* 本次待发数据的前若干字节是否全 0 */

    /* 文件浏览面板 */
    bool           m_fbSaveMode;
    /* ★ 新增：本次保存是"二进制"（TF 卡图像）还是"文本行"（灰度 C 数组）。
       两者共用同一个文件浏览面板，靠这个开关分流。 */
    bool           m_fbSaveBinary;
    QString        m_fbDir;
    QStringList    m_pendingGrayLines;
    QByteArray     m_pendingBinary;    /* ★ 新增：待保存的 TF 卡图像二进制内容 */
    QStackedWidget *m_stack;
    QWidget        *m_mainPage;
    QLabel         *m_fbPathLabel;
    QPushButton    *m_fbUpBtn;
    QListWidget    *m_fbList;
    QLineEdit      *m_fbNameEdit;
    QComboBox      *m_fbFilterCombo;
    QPushButton    *m_fbOpenBtn;
    QPushButton    *m_fbCancelBtn;
};

#endif // WIDGET_H
