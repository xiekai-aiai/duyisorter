#include <opencv2/opencv.hpp>

#include "aimodelset.h"
#include "ui_aimodelset.h"
#include "cmdudpmanager.h"
#include "cmdworker.h"
#include "unilog.h"
#include "sqlitemgr.h"
#include "globalparams.h"
#include "common/darktitlebar.h"
#include <queue>
#include <iostream>
#include <sstream>
#include <cmath>

// ── unilog LOG_*_STM 依赖：允许 Qt 类型直接通过 << 输出 ──
#ifndef AIMODELSET_QT_STREAM_FIX
#define AIMODELSET_QT_STREAM_FIX
#include <sstream>
inline std::ostream& operator<<(std::ostream& os, const QString& s) {
    return os << s.toStdString();
}
inline std::ostream& operator<<(std::ostream& os, const QByteArray& b) {
    return os << b.toStdString();
}
inline std::ostream& operator<<(std::ostream& os, const QStringList& l) {
    return os << l.join(", ").toStdString();
}
#endif

#include <QDirIterator>
#include <QListWidget>
#include <QListWidgetItem>
#include <QImageReader>
#include <QTimer>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QMessageBox>
#include <QDir>
#include <QStandardPaths>
#include <QApplication>
#include <QHostAddress>
#include <QCryptographicHash>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QEventLoop>

#include <QDialog>
#include <QLineEdit>
#include <QCheckBox>
#include <QLabel>
#include "common/myinputmethod.h"
#include "common/myinputpanel.h"
#include <QPushButton>
#include <QButtonGroup>
#include <QDialogButtonBox>
#include <QAbstractButton>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QRegularExpressionValidator>
#include <QIntValidator>
#include <QCryptographicHash>
#include <QFile>
#include <QJsonParseError>
#include <QJsonObject>
#include <QJsonArray>
#include <QFileInfo>
#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QIcon>
#include <QVector>
#include <QAbstractItemModel>
#include <algorithm>   // std::sort

// ═══ 新增 include ═══
#include "globalflow.h"   // myFlow.mountUdisk()
#include <QProgressBar>
#include <QThread>

// ═══ UI 兼容宏：.ui 里删除了 validImgPushButton，但保留实现代码 ═══
#define AIMODELSET_VALID_IMG_BUTTON_REMOVED 1

// ── IoU 辅助：两个矩形的交并比 ──
static double calcIoU(const QRect& a, const QRect& b)
{
    QRect inter = a.intersected(b);
    if (inter.width() <= 0 || inter.height() <= 0) return 0.0;
    double interArea = inter.width() * inter.height();
    double unionArea = (double)a.width() * a.height() + (double)b.width() * b.height() - interArea;
    return unionArea > 0 ? interArea / unionArea : 0.0;
}

// ── 类别按钮尺寸常量（setupClassCheckBoxes / updateClassAnnotCounts 共用）──
static const int CLS_AREA_W  = 700;  // 类别按钮可用总宽（不压到右侧“面积阈值”）
static const int CLS_SPACING = 5;    // 按钮水平间距
static const int CLS_SLICE_X = 12;   // 9-slice 左右切片（必须与 border-width 一致）
static const int CLS_PAD_X   = 2;    // QSS 内边距
static const int CLS_ICON_W  = 14;   // 标签颜色块宽度
// 按钮额外占宽 = 左右切片 + 左右内边距 + 颜色块 + 图标文字间距(4) + 余量(8)
static const int CLS_CHROME  = CLS_SLICE_X * 2 + CLS_PAD_X * 2 + CLS_ICON_W + 4 + 8;

// ── 顶部新增“新建模型:xxx, 类别数:x”提示行 + 分割线后，页面内容整体下移量 ──
static const int PAGE_CONTENT_OFFSET = 60;

// 计算类别按钮容纳指定文字所需宽度（fontSize 与 QSS 中 font-size 一致）
static int classBtnWidth(const QFont& baseFont, const QString& text, int fontSize)
{
    QFont f = baseFont;
    f.setPixelSize(fontSize);
    return QFontMetrics(f).width(text) + CLS_CHROME;
}

// ── 训练图片列表空态占位：参考设计稿“请先选择图片！” ──
namespace {
class ImageListEmptyOverlay : public QWidget
{
public:
    ImageListEmptyOverlay(QWidget* parent, const QString& title, const QString& subtitle)
        : QWidget(parent), m_title(title), m_subtitle(subtitle)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        // 深色卡片底 + 细描边
        p.setPen(QPen(QColor(30, 58, 74), 1));
        p.setBrush(QColor(11, 16, 23));
        p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);

        const int cx = width() / 2;
        const int cy = height() / 2 - 24;

        // 虚线圆环
        p.setPen(QPen(QColor(42, 91, 110), 1, Qt::DashLine));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(cx, cy), 24, 24);

        // 图片图标（青色）
        const QColor cyan(34, 211, 238);
        p.setPen(QPen(cyan, 1.4));
        const QRectF icon(cx - 10, cy - 7.5, 20, 15);
        p.drawRoundedRect(icon, 2, 2);
        p.setBrush(cyan);
        p.drawEllipse(QPointF(cx - 4.5, cy - 3), 1.5, 1.5);
        p.setBrush(Qt::NoBrush);
        QPainterPath path;
        path.moveTo(icon.left() + 1, icon.bottom() - 2.5);
        path.lineTo(icon.left() + 6.5, icon.bottom() - 7.5);
        path.lineTo(icon.left() + 11, icon.bottom() - 4);
        path.lineTo(icon.left() + 14.5, icon.bottom() - 6.5);
        path.lineTo(icon.right() - 1.5, icon.bottom() - 2.5);
        p.drawPath(path);

        // 主标题
        QFont tf = font();
        tf.setPixelSize(15);
        tf.setBold(true);
        tf.setLetterSpacing(QFont::AbsoluteSpacing, 2);
        p.setFont(tf);
        p.setPen(QColor(69, 210, 228));
        p.drawText(QRect(0, cy + 32, width(), 18), Qt::AlignHCenter | Qt::AlignVCenter, m_title);

        // 副标题
        QFont sf = font();
        sf.setPixelSize(11);
        sf.setLetterSpacing(QFont::AbsoluteSpacing, 1);
        p.setFont(sf);
        p.setPen(QColor(107, 135, 148));
        p.drawText(QRect(0, cy + 52, width(), 16), Qt::AlignHCenter | Qt::AlignVCenter, m_subtitle);
    }

private:
    QString m_title;
    QString m_subtitle;
};
} // namespace

// ── 辅助：判断一张图片是否存在"标注和仿真 cls_id 不一致"的情况 ──
// 读取 {imgDir}/.pred/{modelName}_pred/pred_{name}.txt + {imgDir}/{name}.txt（人工标注）
// 返回 true 表示有错标
static bool hasMismatch(const QString& imgPath, const QString& modelName)
{
    QFileInfo fi(imgPath);
    QString baseDir = fi.absolutePath();
    QString baseName = fi.completeBaseName();

    // 1. pred txt（按模型隔离在 .pred/{modelName}_pred/）
    QString predDir = baseDir + "/.pred/" + modelName + "_pred";
    QFile predFile(predDir + "/pred_" + baseName + ".txt");
    if (!predFile.exists()) return false;
    QVector<ObjInfo> predObjs;
    {
        predFile.open(QIODevice::ReadOnly | QIODevice::Text);
        QTextStream ts(&predFile);
        while (!ts.atEnd()) {
            QString line = ts.readLine().trimmed();
            if (line.isEmpty()) continue;
            QStringList parts = line.split(' ', QString::SkipEmptyParts);
            if (parts.size() < 6) continue;
            ObjInfo o;
            o.cls_id_ = parts[0].toInt();
            o.x_ = parts[1].toInt(); o.y_ = parts[2].toInt();
            o.w_ = parts[3].toInt(); o.h_ = parts[4].toInt();
            o.score_ = parts[5].toFloat();
            predObjs.append(o);
        }
    }
    if (predObjs.isEmpty()) return false;

    // 2. 人工标注 txt
    QFile annoFile(baseDir + "/" + baseName + ".txt");
    if (!annoFile.exists()) return false;
    QVector<QPair<int, QRect>> annoList;  // classId + rect
    {
        annoFile.open(QIODevice::ReadOnly | QIODevice::Text);
        QTextStream ts(&annoFile);
        while (!ts.atEnd()) {
            QString line = ts.readLine().trimmed();
            if (line.isEmpty()) continue;
            QStringList parts = line.split(' ', QString::SkipEmptyParts);
            if (parts.size() != 5) continue;
            int cid = parts[0].toInt();
            QRect r(parts[1].toInt(), parts[2].toInt(), parts[3].toInt(), parts[4].toInt());
            annoList.append(qMakePair(cid, r));
        }
    }
    if (annoList.isEmpty()) return false;

    // 3. IoU 匹配 + cls_id 对比
    for (const auto& ap : annoList) {
        int annoCls = ap.first;
        QRect annoRect = ap.second;
        double bestIoU = 0; int bestCls = -1;
        for (const ObjInfo& p : predObjs) {
            QRect pr(p.x_, p.y_, p.w_, p.h_);
            double iou = calcIoU(annoRect, pr);
            if (iou > bestIoU) { bestIoU = iou; bestCls = p.cls_id_; }
        }
        if (bestIoU > 0.3 && bestCls != annoCls) return true;  // 找到一个错标就返回
    }
    return false;
}

// ── FLOW 日志宏（走 unilog WARN 级别）：毫秒时间戳 + 线程ID，定位阻塞点 ──
#define FLOW(tag) LOG_WARN_STM("[FLOW]" << QDateTime::currentMSecsSinceEpoch() \
    << "thr=" << (quintptr)QThread::currentThreadId() << tag)

//#include <opencv2/opencv.hpp>

// 将字节数转为人类可读大小（如 "5.23 MB"、"1.50 GB"），用于下载进度提示
static QString formatFileSize(qint64 bytes)
{
    if (bytes < 0) return "0 B";
    const double KB = 1024.0;
    const double MB = KB * 1024.0;
    const double GB = MB * 1024.0;
    double v = static_cast<double>(bytes);
    if (v >= GB) return QString("%1 GB").arg(v / GB, 0, 'f', 2);
    if (v >= MB) return QString("%1 MB").arg(v / MB, 0, 'f', 2);
    if (v >= KB) return QString("%1 KB").arg(v / KB, 0, 'f', 2);
    return QString("%1 B").arg(bytes);
}


// ── 训练阶段细线进度条：数据准备中(1/8) / 训练中(6/8) / 模型转换中(1/8) ──
class TrainStageBar : public QWidget
{
public:
    TrainStageBar(const QStringList& runningNames, const QStringList& doneNames,
                  QWidget* parent = nullptr)
        : QWidget(parent), m_runningNames(runningNames), m_doneNames(doneNames)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        // 数据准备 / 模型转换阶段的蓝色心跳
        m_breathTimer = new QTimer(this);
        m_breathTimer->setInterval(40);
        connect(m_breathTimer, &QTimer::timeout, this, [this]() {
            m_breathPhase += 0.16;
            if (m_breathPhase > 6.283185307)
                m_breathPhase -= 6.283185307;
            update();
        });
    }

    // progress < 0：未开始训练，整条进度条隐藏；0：数据准备；1~89：训练中；
    // 90~99：模型转换；>=100：全部完成
    void setProgress(int progress)
    {
        m_progress = progress;
        setVisible(progress >= 0);
        updateBreathTimer();
        update();
    }

    void reset()
    {
        m_progress = -1;
        setVisible(false);
        updateBreathTimer();
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const int gap = 8;
        const double weights[3] = { 1.0, 6.0, 1.0 };
        const double unit = (width() - gap * 2) / 8.0;

        const int barH = 3;
        const int labelTop = barH + 1;
        const int active = activeStage();

        // 心跳亮度 0.38 ~ 1.0
        const double breath = 0.5 + 0.5 * std::sin(m_breathPhase);

        QFont f = font();
        f.setPixelSize(9);
        p.setFont(f);

        double x = 0;
        for (int i = 0; i < 3; ++i) {
            const double w = unit * weights[i];
            const QRectF track(x, 0, w, barH);

            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0x23, 0x37, 0x44));
            p.drawRoundedRect(track, 1.5, 1.5);

            const bool done = (active >= 3) || (active > i);
            const bool cur  = (active == i);

            QColor labelColor(0x7f, 0x97, 0xa6);
            QString labelText = m_runningNames.value(i);

            if (done) {
                p.setBrush(QColor(0x2e, 0xcc, 0x71));
                p.drawRoundedRect(track, 1.5, 1.5);
                labelColor = QColor(0x2e, 0xcc, 0x71);
                labelText = m_doneNames.value(i);
            } else if (cur) {
                if (i == 0 || i == 2) {
                    // 数据准备 / 模型转换：整段拉满，蓝色心跳
                    const QColor blue(0x2f, 0x9b, 0xff);
                    QColor glow = blue;
                    glow.setAlpha(24 + static_cast<int>(56 * breath));
                    p.setBrush(glow);
                    p.drawRoundedRect(track.adjusted(-1, -1, 1, 1), 2.5, 2.5);

                    QColor fill = blue;
                    fill.setAlpha(97 + static_cast<int>(158 * breath));
                    p.setBrush(fill);
                    p.drawRoundedRect(track, 1.5, 1.5);

                    labelColor = blue;
                    labelColor.setAlpha(150 + static_cast<int>(105 * breath));
                } else {
                    // 训练中：正常进度，青色常亮
                    const int pct = qBound(5, m_progress * 100 / 90, 98);
                    QRectF fillRect(track.left(), track.top(),
                                    track.width() * pct / 100.0, barH);
                    p.setBrush(QColor(0x2f, 0xa8, 0xd8));
                    p.drawRoundedRect(fillRect, 1.5, 1.5);
                    labelColor = QColor(0x2f, 0xa8, 0xd8);
                }
            }

            p.setPen(labelColor);
            p.drawText(QRectF(x, labelTop, w, height() - labelTop),
                       Qt::AlignLeft | Qt::AlignVCenter, labelText);

            x += w + gap;
        }
    }

private:
    int activeStage() const
    {
        if (m_progress < 0)   return -1;
        if (m_progress >= 100) return 3;
        if (m_progress >= 90)  return 2;
        if (m_progress > 0)    return 1;
        return 0;
    }

    void updateBreathTimer()
    {
        const int a = activeStage();
        const bool need = (a == 0 || a == 2);
        if (need && !m_breathTimer->isActive()) {
            m_breathPhase = 0.0;
            m_breathTimer->start();
        } else if (!need && m_breathTimer->isActive()) {
            m_breathTimer->stop();
            m_breathPhase = 0.0;
        }
    }

    QStringList m_runningNames;
    QStringList m_doneNames;
    int m_progress = -1;
    QTimer* m_breathTimer = nullptr;
    double m_breathPhase = 0.0;
};

// ── 训练状态心跳灯：未训练不绘制 / 训练中绿闪 / 异常红闪 ──
class HeartbeatLamp : public QWidget
{
public:
    enum Mode { Off, Running, Error };

    explicit HeartbeatLamp(QWidget* parent = nullptr) : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setFixedSize(18, 18);
    }

    void setMode(Mode m) { m_mode = m; update(); }
    void setBlinkOn(bool on) { m_on = on; update(); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        // 未开始训练：不显示任何圆圈
        if (m_mode == Off)
            return;

        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const QRectF r = rect().adjusted(2, 2, -2, -2);

        QColor c = (m_mode == Error) ? QColor(0xff, 0x4d, 0x4f)
                                     : QColor(0x2e, 0xcc, 0x71);
        if (!m_on) c = c.darker(260);

        QColor glow = c;
        glow.setAlpha(m_on ? 90 : 20);
        p.setPen(Qt::NoPen);
        p.setBrush(glow);
        p.drawEllipse(r.adjusted(-2, -2, 2, 2));
        p.setBrush(c);
        p.drawEllipse(r);
    }

private:
    Mode m_mode = Off;
    bool m_on = true;
};


AiModelSet::AiModelSet(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::AiModelSet)
{
    ui->setupUi(this);
    // 强制对齐到 parent 左上角，避免 stackedWidget layout 偏移
    move(0, 0);
    modelCategoryNum = 0;  // ⭐ 默认 0，页面刚进来不显示类别按钮；新建/加载模型后才设置

    // ⭐ 开启鼠标追踪：让 mouseMoveEvent 在不按任何键时也能触发（悬停提示前景像素数）
    setMouseTracking(true);
    ui->imgLabel->setMouseTracking(true);
    // 图片在 label 内居中显示（配合 showPixmapScaled 的偏移计算）
    ui->imgLabel->setAlignment(Qt::AlignCenter);
    // imgLabel 上的鼠标移动事件转发给父级（AiModelSet::mouseMoveEvent）
    ui->imgLabel->installEventFilter(this);

    // 登录进来不显示 checkbox，等用户新建或加载模型后再显示
    // (m_cbContainer 初始为 nullptr, setupClassCheckBoxes 首次调用时才创建)

    // ── m_imageList 自适应 2行×5列 ──────────────────────────────────────
    ui->m_imageList->setViewMode(QListView::IconMode);
    ui->m_imageList->setWrapping(true);                   // 自动换行
    ui->m_imageList->setMovement(QListWidget::Static);    // 禁止拖拽
    ui->m_imageList->setSpacing(8);                        // 间距

    // 隐藏滚动条
    ui->m_imageList->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui->m_imageList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    // 根据 .ui 里 m_imageList 的实际尺寸自适应：5 列 × 2 行
    const int COL = 5;
    const int ROW = 2;
    const int PAD_X = 12;  // 列表左右 padding
    const int PAD_Y = 10;  // 列表上下 padding

    int listW = ui->m_imageList->width();
    int listH = ui->m_imageList->height();

    int gridW = (listW - PAD_X * 2) / COL;   // 每格宽度
    int gridH = (listH - PAD_Y * 2) / ROW;   // 每格高度
    int iconW = gridW - ui->m_imageList->spacing();  // 图标宽度
    int iconH = gridH - 24;                          // 图标高度（24px 给文件名）
    if (iconH < 20) iconH = 20;  // 最低保底

    ui->m_imageList->setGridSize(QSize(gridW, gridH));
    ui->m_imageList->setIconSize(QSize(iconW, iconH));

    // ── 空态占位：深色底 + 居中“请先选择图片！”，替代默认白色背景 ──
    // 图片文件名统一白字（深色底上可读）；选中项用淡青色底 + 白字
    ui->m_imageList->setStyleSheet(
        "QListWidget { background: transparent; border: none; }"
        "QListWidget::item { color: #FFFFFF; }"
        "QListWidget::item:selected { color: #FFFFFF; background: rgba(69, 210, 228, 0.25); }");
    m_imgEmptyOverlay = new ImageListEmptyOverlay(
        ui->m_imageList->viewport(),
        tr("请先选择图片") + QStringLiteral("！"),
        tr("从训练资源列表选择图片，或导入新的图片资源"));
    m_imgEmptyOverlay->setGeometry(ui->m_imageList->viewport()->rect());
    m_imgEmptyOverlay->show();
    ui->m_imageList->viewport()->installEventFilter(this);

    // 列表内容变化时同步空态显隐（clear → 显示；插入缩略图 → 隐藏）
    auto syncListEmptyState = [this]() {
        if (!m_imgEmptyOverlay) return;
        m_imgEmptyOverlay->setGeometry(ui->m_imageList->viewport()->rect());
        m_imgEmptyOverlay->setVisible(ui->m_imageList->count() == 0);
    };
    connect(ui->m_imageList->model(), &QAbstractItemModel::rowsInserted, this,
            [syncListEmptyState](const QModelIndex&, int, int) { syncListEmptyState(); });
    connect(ui->m_imageList->model(), &QAbstractItemModel::rowsRemoved, this,
            [syncListEmptyState](const QModelIndex&, int, int) { syncListEmptyState(); });
    connect(ui->m_imageList->model(), &QAbstractItemModel::modelReset, this, syncListEmptyState);

    // 初始化模型接口
    m_modelApi = new ModelApi(this);
    m_modelApi->setHttpTimeout(5000);  // 训练查询/创建/启动超时 5 秒（超过基本可以判定服务挂了）
    
    // 加载训练服务器配置（arm 版本从 JSON 读，开发版用默认值）
    loadTrainServerConfig();
    // 同步到 ModelApi（用成员变量构建 base URL）
    QString baseUrl = QString("http://%1:%2").arg(m_trainServerIp).arg(m_trainHttpPort);
    m_modelApi->setBaseUrl(baseUrl);
    LOG_INFO_STM("训练服务器配置：" << baseUrl << " SFTP=" << m_trainServerIp << ":" << m_trainSftpPort);

    SftpClient::init_sftp_lib();  // libssh2 全局一次
    // 注意：m_sftpWorker 留空（默认 nullptr），每次训练在 onCreateDirTrainResult 里 new

    connect(ui->backPushButton, SIGNAL(pressed()), this, SLOT(onSetBackBtnClicked()));
    connect(ui->modelSelPushButton, SIGNAL(pressed()), this, SLOT(onModelSelPushButtonClicked()));
    connect(ui->importImgPushButton, SIGNAL(clicked()), this, SLOT(onImportImgPushButtonClicked()));
    connect(ui->mergeImgPushButton, &QPushButton::clicked, this, &AiModelSet::onMergeDirsClicked);
    connect(ui->m_prevBtn, SIGNAL(clicked()), this, SLOT(prevPage()));
    connect(ui->m_nextBtn, SIGNAL(clicked()), this, SLOT(nextPage()));

    // 页码跳转：只允许输入正整数，回车触发 gotoPage；超限在 gotoPage 里裁剪到 m_totalPages
    ui->m_curPagelineEdit->setValidator(new QIntValidator(1, 99999, this));
    ui->m_curPagelineEdit->setFocusPolicy(Qt::NoFocus);  // 阻止系统虚拟键盘，只用 myInputPanel
    ui->m_curPagelineEdit->setText("1");  // 默认值 1
    {
        struct KbFilter : QObject {
            bool eventFilter(QObject *o, QEvent *e) override {
                if (e->type() == QEvent::MouseButtonPress) {
                    auto *le = qobject_cast<QLineEdit*>(o);
                    if (le) {
                        int minV = 1;
                        int maxV = 99999;
                        myInputPanel kb(intType, minV, maxV, le->text().toInt());
                        kb.setTitle(QCoreApplication::translate("AiModelSet", "跳转页码"));
                        if (kb.exec() == QDialog::Accepted) {
                            le->setText(QString::number(kb.getValue()));
                            le->returnPressed();  // 触发 gotoPage
                        }
                        e->accept();
                        return true;
                    }
                }
                return QObject::eventFilter(o, e);
            }
        };
        ui->m_curPagelineEdit->installEventFilter(new KbFilter());
    }
    connect(ui->m_curPagelineEdit, &QLineEdit::returnPressed, this, &AiModelSet::gotoPage);

    // ── 前景目标按钮（独立 toggle，不参与互斥组）──────────────────
    ui->fgPushButton->setCheckable(true);
    connect(ui->fgPushButton, &QPushButton::clicked, this, &AiModelSet::onShowFgRectsBtnClicked);

    // ── 前景像素过滤按钮（toggle，显示每个框的前景像素个数）──────────
    ui->areaThresholdAnnoPushButton->setCheckable(true);
    connect(ui->areaThresholdAnnoPushButton, &QPushButton::clicked, this, &AiModelSet::onAreaThresholdAnnoPushButtonClicked);

    // ── .ui 已移除仿真按钮：创建隐藏占位按钮，保证原引用点可安全调用 ──
    m_validImgBtn = new QPushButton(this);
    m_validImgBtn->setVisible(false);

    // ── 校验图片按钮（toggle，触发完整仿真流程）───────────────────
#if !AIMODELSET_VALID_IMG_BUTTON_REMOVED
    m_validImgBtn->setCheckable(true);
    connect(m_validImgBtn, &QPushButton::clicked, this, &AiModelSet::onValidImgPushButtonClicked);
#endif

    ui->batchValidImgPushButton->setCheckable(true);
    connect(ui->batchValidImgPushButton, &QPushButton::clicked, this, &AiModelSet::onBatchValidImgPushButtonClicked);

    ui->validvsAnnoImgPushButton->setCheckable(true);
    connect(ui->validvsAnnoImgPushButton, &QPushButton::clicked, this, &AiModelSet::onValidvsAnnoImgPushButtonClicked);

    // ═══ 阈值 LineEdit：改完回车/失焦自动重算前景框 + 像素计数 ═══
    auto onThresholdChanged = [this]() {
        // 同步共享默认值：方案类别页新建方案时取该值作为色差阈值缺省
        aiColorDiffThresholdShared() = qBound(0, ui->m_colorDiffThresholdlineEdit->text().toInt(), 255);
        if (!m_currentImagePath.isEmpty()) {
            getFgRects();
            if (m_show_fg_pixel_count) computeFgPixelCounts();  // ⭐ 像素过滤开着也同步重算
            if (m_show_fg_rects || m_show_fg_pixel_count) update();
            else LOG_DEBUG_STM("[阈值] 已重算，但前景/像素过滤显示未开启");
        }
    };
    connect(ui->m_areaThresholdlineEdit, &QLineEdit::textChanged, this, onThresholdChanged);
    connect(ui->m_colorDiffThresholdlineEdit, &QLineEdit::textChanged, this, onThresholdChanged);
    aiColorDiffThresholdShared() = qBound(0, ui->m_colorDiffThresholdlineEdit->text().toInt(), 255);

    // ⭐ 板卡上点击阈值输入框弹纯数字面板（myInputPanel = 项目内专用数字面板）
    {
        struct KbFilter : QObject {
            QString t;
            bool onlyDigits;
            explicit KbFilter(const QString &tt, bool digits, QObject *p) : QObject(p), t(tt), onlyDigits(digits) {}
            bool eventFilter(QObject *o, QEvent *e) override {
                if (e->type() == QEvent::MouseButtonPress) {
                    QLineEdit *le = qobject_cast<QLineEdit*>(o);
                    if (le) {
                        if (onlyDigits) {
                            // 与 mainwidget 里 operation level 密码同模式：栈上构造、不传 parent、intType=纯数字不遮罩
                            myInputPanel kb(intType, 1, 9999, le->text().toInt());
                            kb.setTitle(t);
                            if (kb.exec() == QDialog::Accepted) {
                                le->setText(QString::number((int)kb.getValue()));
                            }
                        } else {
                            myInputMethod kb(t, le->text());
                            if (kb.exec() == QDialog::Accepted) {
                                le->setText(kb.getText());
                            }
                        }
                        return true;
                    }
                }
                return QObject::eventFilter(o, e);
            }
        };
        ui->m_areaThresholdlineEdit->setFocusPolicy(Qt::NoFocus);
        ui->m_areaThresholdlineEdit->setValidator(new QIntValidator(1, 9999, this));
        ui->m_areaThresholdlineEdit->installEventFilter(new KbFilter(tr("面积阈值"), true, this));
        ui->m_colorDiffThresholdlineEdit->setFocusPolicy(Qt::NoFocus);
        ui->m_colorDiffThresholdlineEdit->setValidator(new QIntValidator(1, 9999, this));
        ui->m_colorDiffThresholdlineEdit->installEventFilter(new KbFilter(tr("色差阈值"), true, this));
    }

    // ═══════════════════════════════════════════════════════════════════════
    // 按钮风格统一（参考页面）：
    //   红框 → 底部导航式深蓝实心块（白字，块间留间隔）
    //   黄框 → 参考页签式线框（常态暗线框 / 悬停亮 / 选中亮青线框）
    // ═══════════════════════════════════════════════════════════════════════

    // 线框（黄框）
    const QString lineStyle = QStringLiteral(
        "QPushButton { border-width: 8px 12px 8px 12px; border-style: solid; border-color: transparent;"
        " border-image: url(:/res/png2/sidelist/btn_line_normal.png) 8 12 8 12 stretch stretch;"
        " color: #FFFFFF; font-size: 12px; padding: 0px; text-align: center; outline: none; }"
        "QPushButton:hover { border-image: url(:/res/png2/button/btn_pressed.png) 8 12 8 12 stretch stretch; }"
        "QPushButton:pressed { border-image: url(:/res/png2/button/btn_pressed.png) 8 12 8 12 stretch stretch; }"
        "QPushButton:checked { border-image: url(:/res/png2/sidelist/btn_line_active.png) 8 12 8 12 stretch stretch; }"
        "QPushButton:disabled { border-image: url(:/res/png2/button/btn_disabled.png) 8 12 8 12 stretch stretch;"
        " color: #5A7686; }");

    // 实心（红框，与底部导航键一致）
    const QString solidStyle = QStringLiteral(
        "QPushButton { border-width: 8px 12px 8px 12px; border-style: solid; border-color: transparent;"
        " border-image: url(:/res/png2/button/btn_normal.png) 8 12 8 12 stretch stretch;"
        " color: #FFFFFF; font-size: 13px; padding: 0px; text-align: center; outline: none; }"
        "QPushButton:hover { border-image: url(:/res/png2/button/btn_pressed.png) 8 12 8 12 stretch stretch; }"
        "QPushButton:pressed { border-image: url(:/res/png2/button/btn_pressed.png) 8 12 8 12 stretch stretch; }"
        "QPushButton:checked { border-image: url(:/res/png2/button/btn_pressed.png) 8 12 8 12 stretch stretch; }"
        "QPushButton:disabled { border-image: url(:/res/png2/button/btn_disabled.png) 8 12 8 12 stretch stretch;"
        " color: #5A7686; }");
    ui->selectAnnoPushButton->setCheckable(true);
    ui->drawAnnoPushButton->setCheckable(true);
    connect(ui->oneKeyAnnoPushButton, &QPushButton::clicked, this, &AiModelSet::onOneKeyAnnoBtnClicked);
    connect(ui->selectAnnoPushButton, &QPushButton::clicked, this, &AiModelSet::onSelectAnnoBtnClicked);
    connect(ui->drawAnnoPushButton,   &QPushButton::clicked, this, &AiModelSet::onDrawAnnoBtnClicked);

    // 新增：绑定图片项点击信号（点击后触发预览）
    connect(ui->m_imageList, SIGNAL(itemClicked(QListWidgetItem*)), this, SLOT(onImageItemClicked(QListWidgetItem*)));
    connect(ui->modelTrainPushButton, SIGNAL(pressed()), this, SLOT(onModelTrainPushButtonClicked()));
    connect(ui->modelNewPushButton, SIGNAL(pressed()), this, SLOT(onModelNewPushButtonClicked()));
    connect(ui->trainServerCfgPushButton, &QPushButton::clicked, this, &AiModelSet::onTrainServerCfgPushButtonClicked);

    connect(ui->addTrainListPushButton, SIGNAL(pressed()), this, SLOT(addTrainListPushButtonPressed()));
    connect(ui->delTrainListPushButton, SIGNAL(pressed()), this, SLOT(delTrainListPushButtonPressed()));
    connect(ui->delTrainListAllPushButton, &QPushButton::pressed, this, &AiModelSet::delTrainListAllPushButtonPressed);
    connect(ui->addAllLabeledTrainListPushButton, SIGNAL(pressed()), this, SLOT(addAllLabeledTrainListPushButtonPressed()));

    // ═══════════════════════════════════════════════════════════════════════
    // 黄框：中间操作行 + 上一页/下一页（线框页签风）
    QList<QPushButton*> lineBtns = {
        ui->fgPushButton,          ui->oneKeyAnnoPushButton,
        ui->selectAnnoPushButton,  ui->drawAnnoPushButton,
        ui->erasePushButton,       ui->areaThresholdAnnoPushButton,
        ui->backLastAnnoPushButton,
        ui->addTrainListPushButton, ui->delTrainListPushButton,
        ui->addAllLabeledTrainListPushButton, ui->delTrainListAllPushButton,
        ui->m_prevBtn,             ui->m_nextBtn,
    };
    for (auto *b : lineBtns) {
        if (!b) continue;
        b->setProperty("lineStyle", lineStyle);
        b->setStyleSheet(lineStyle);
    }

    // 红框：顶栏 4 个 + 底栏 5 个（与底部导航键一致的实心风）
    QList<QPushButton*> solidBtns = {
        ui->modelTrainPushButton,    ui->trainServerCfgPushButton,
        ui->modelSelPushButton,      ui->modelNewPushButton,
        ui->importImgPushButton,     ui->mergeImgPushButton,
        ui->batchValidImgPushButton, ui->validvsAnnoImgPushButton,
        ui->backPushButton,
    };
    for (auto *b : solidBtns) {
        if (!b) continue;
        b->setProperty("solidStyle", solidStyle);
        b->setStyleSheet(solidStyle);
    }

    // 蓝框标签统一白字（深色底上可见）
    {
        const QString labelStyle = QStringLiteral("QLabel { color: #FFFFFF; background: transparent; }");
        for (auto *lb : { ui->modelNameLabel, ui->tipLabel, ui->areaLabel,
                          ui->colorDiffLabel, ui->m_pageInfoLabel }) {
            if (lb) lb->setStyleSheet(labelStyle);
        }
    }

    // ── 训练三段细线进度条：替换原白线（仅占 96~110 区域）──
    m_trainStageBar = new TrainStageBar(
        { tr("数据准备中"), tr("训练中"), tr("模型转换中") },
        { tr("数据准备完成"), tr("训练完成"), tr("模型转换完成") },
        this);
    m_trainStageBar->setGeometry(5, 96, LCD_WIDTH - 10, 14);
    m_trainStageBar->hide();   // 未启动训练时不显示进度条
    m_trainStageBar->raise();

    // ── 心跳灯：位于“开始训练”左侧，未训练时熄灭 ──
    m_heartbeatLamp = new HeartbeatLamp(this);
    m_heartbeatLamp->setGeometry(0, 21, 18, 18);
    m_heartbeatLamp->raise();
    m_heartbeatTimer = new QTimer(this);
    m_heartbeatTimer->setInterval(500);
    connect(m_heartbeatTimer, &QTimer::timeout, this, [this]() {
        m_heartbeatOn = !m_heartbeatOn;
        if (m_heartbeatLamp) m_heartbeatLamp->setBlinkOn(m_heartbeatOn);
    });
    setTrainLamp(0);

    /* ── 按文字实测宽度重排按钮：宽度 = 文字宽 + 左右描边，固定间隔，杜绝截断 ── */
    {
        QFont f12 = font();
        f12.setPixelSize(12);
        QFontMetrics fm12(f12);
        QFont f13 = font();
        f13.setPixelSize(13);
        QFontMetrics fm13(f13);

        const int PAD_H = 26;   // 左右各 12px 描边 + 2px 余量
        const int BTN_H = 40;

        // 中间操作行（11 个，按 x 从左到右），间隔 6，起点 5，右端让出翻页列
        QList<QPushButton*> midRow = {
            ui->fgPushButton,       ui->oneKeyAnnoPushButton,
            ui->selectAnnoPushButton, ui->drawAnnoPushButton,
            ui->erasePushButton,    ui->areaThresholdAnnoPushButton,
            ui->backLastAnnoPushButton,
            ui->addTrainListPushButton, ui->delTrainListPushButton,
            ui->addAllLabeledTrainListPushButton, ui->delTrainListAllPushButton,
        };
        int x = 5;
        for (auto *b : midRow) {
            if (!b) continue;
            // 中间行统一 12px 线框样式
            int w = qMax(64, fm12.width(b->text()) + PAD_H);
            b->setMinimumWidth(0);
            b->setMaximumWidth(QWIDGETSIZE_MAX);
            b->setGeometry(x, 400 + PAGE_CONTENT_OFFSET, w, BTN_H);
            x += w + 6;
        }

        // 顶栏（4 个）：右对齐到 x=1000，间隔 10，高度对齐原布局
        QList<QPushButton*> topRow = {
            ui->modelTrainPushButton, ui->trainServerCfgPushButton,
            ui->modelSelPushButton,   ui->modelNewPushButton,
        };
        QVector<int> widths;
        int total = 0;
        for (auto *b : topRow) {
            int w = qMax(72, fm13.width(b->text()) + PAD_H);
            widths.append(w);
            total += w;
        }
        total += 10 * (topRow.size() - 1);
        const int txStart = LCD_WIDTH - 24 - total;
        int tx = txStart;
        for (int i = 0; i < topRow.size(); ++i) {
            topRow[i]->setMinimumWidth(0);
            topRow[i]->setMaximumWidth(QWIDGETSIZE_MAX);
            topRow[i]->setGeometry(tx, 10, widths[i], BTN_H);
            tx += widths[i] + 10;
        }
        // 心跳灯紧跟“开始训练”左侧
        if (m_heartbeatLamp) {
            m_heartbeatLamp->move(txStart - 24, 21);
            m_heartbeatLamp->raise();
        }

        // 底栏：左侧 4 个（间隔 10、起点 5），返回右对齐到 x=1000，高度保持 51
        QList<QPushButton*> bottomRow = {
            ui->importImgPushButton, ui->mergeImgPushButton,
            ui->batchValidImgPushButton, ui->validvsAnnoImgPushButton,
        };
        int bx = 5;
        for (auto *b : bottomRow) {
            if (!b) continue;
            int w = qMax(72, fm13.width(b->text()) + PAD_H);
            b->setMinimumWidth(0);
            b->setMaximumWidth(QWIDGETSIZE_MAX);
            b->setGeometry(bx, 620 + PAGE_CONTENT_OFFSET, w, 51);
            bx += w + 10;
        }
        if (ui->backPushButton) {
            int w = qMax(80, fm13.width(ui->backPushButton->text()) + PAD_H);
            ui->backPushButton->setMinimumWidth(0);
            ui->backPushButton->setMaximumWidth(QWIDGETSIZE_MAX);
            ui->backPushButton->setGeometry(LCD_WIDTH - 24 - w, 620 + PAGE_CONTENT_OFFSET, w, 51);
        }
    }

    // selectAnnoPushButton / drawAnnoPushButton 为 checkable 互斥，选中态由 QSS :checked 表现
    // modelTrainPushButton 在训练流程里 setEnabled(false/true)，禁用态由 QSS :disabled 自动切换

    // ═══════════════════════════════════════════════════════════════════════
    // 训练流程信号槽链：
    //   onModelTrainPushButtonClicked
    //     → createDirTrain (HTTP POST /train/create)
    //        → SFTP 上传 raw/image + raw/label + classes.txt
    //           → startTrain (HTTP POST /train/start)
    //              → QTimer 每 5s 查 queryTrainProgress
    //                 → progress==100 → downloadModel + downloadModelJson
    // ═══════════════════════════════════════════════════════════════════════

    // [0] 创建远程目录 → moveToThread → worker.connect() → mkdir_p → 依次上传 → startTrain
    //
    // ── 信号槽机制回顾（Qt5 新式函数指针写法） ───────────────────────────────
    // connect(发送者, 信号, 接收者, 槽) 四个参数：
    //   1. m_modelApi                     —— 信号的发送者（发射 signal 的对象）
    //   2. &ModelApi::createDirTrainResult —— 要监听的信号（带类名限定，编译期校验）
    //   3. this                           —— 接收者（槽函数所在的对象，即当前 AiModelSet）
    //   4. &AiModelSet::onCreateDirTrainResult —— 槽函数（信号触发时要执行的方法）
    //
    // 触发时机：当 m_modelApi 内部调用 emit createDirTrainResult(response) 时，
    //   Qt 会自动调用 this->onCreateDirTrainResult(response)，参数原样传过来。
    //
    // 签名匹配：信号与槽的参数类型必须兼容（槽参数可以比信号少，但类型要对应）。
    //   本例双方都是 const TrainStartResponse&，完全一致。
    //
    // 线程安全：默认 AutoConnection —— 同线程直接调用（Direct），跨线程走事件队列（Queued）。
    //   m_modelApi 和 this 都在主线程，所以这里是同步直接调用。
    //
    // 生命周期：接收者 this 析构时，Qt 会自动断开这条连接，不会产生悬空调用。
    connect(m_modelApi, &ModelApi::createDirTrainResult, this, &AiModelSet::onCreateDirTrainResult);

    // [全局] HTTP 网络错误兜底处理（createDirTrain/startTrain/queryTrain/arch 查询等环节的 ConnectionRefused/Timeout 等）
    // 下载阶段（DownloadModel/DownloadJson）由 downloadFinished/downloadJsonFinished 独立处理，不走这里
    connect(m_modelApi, &ModelApi::networkError, this, [this](const QString& errMsg) {
        // ⭐ 轮询阶段的网络波动：允许重试 3 次（15 秒超时 × 3 = 45 秒足够判断）
        if (m_pollTimer && m_pollTimer->isActive()) {
            m_pollFailCount++;
            showTip(tr("训练服务连接波动（%1/3）：%2").arg(m_pollFailCount).arg(errMsg), true);
            if (m_pollFailCount >= 3) {
                m_pollTimer->stop();
                resetTrainingState();
                setTrainLamp(2);   // 训练异常终止 → 红灯
                showTip(tr("训练服务连接连续失败 3 次，已停止轮询"), true);
            }
            return;
        }
        // 非轮询阶段（createDir/startTrain/arch 查询等），立即终止
        showTip(errMsg, true);
        resetTrainingState();
        setTrainLamp(2);   // 训练流程异常终止 → 红灯
        LOG_DEBUG_STM("[训练流程] networkError 兜底：m_trainingBusy 已重置");
    });


    // [1] 训练启动成功 → 启动 QTimer 轮询进度（每 5 秒一次）
    connect(m_modelApi, &ModelApi::startTrainResult, this, [this](const TrainStartResponse& response) {
        if (!response.isSuccess()) {
            showTip(tr("训练启动失败：%1（错误码：%2）").arg(response.message).arg(response.code), true);
            resetTrainingState();
            setTrainLamp(2);   // 训练启动失败 → 红灯
            return;
        }
        showTip(tr("训练任务已提交，开始查询进度..."));
        m_pollFailCount = 0;
        m_pollTimer->start();  // 每 5s 触发 queryTrainProgress
    });

    // [2] 查询进度结果
    connect(m_modelApi, &ModelApi::queryTrainResult, this, &AiModelSet::onQueryTrainResult);

    // [3] 下载进度反馈
    connect(m_modelApi, &ModelApi::downloadProgress, this, [this](qint64 received, qint64 total) {
        if (total <= 0) return;
        int p = (received * 100) / total;
        showTip(tr("模型下载中：%1%（%2/%3）").arg(p).arg(formatFileSize(received)).arg(formatFileSize(total)));
    });
    
    // [3.5] 硬件架构查询结果 → 先下载 JSON（取 md5），再下载 .bin/.dlc 并校验
    // ═══ 关键修复：用 QTimer::singleShot(0, ...) 延迟触发 ═══
    // 原因：archResult 是由 HttpTool::requestSuccess 同步 emit 的，
    // 而 ModelApi 对 requestSuccess 有两个 DirectConnection connect：
    //   connect #1: onHttpRequestSuccess → 处理 archResult → 同步进入本 handler
    //   connect #2: lambda 检查 m_currentRequestType 是否为 DownloadJson
    // 如果本 handler 里同步调用 downloadModelJson 把 m_currentRequestType
    // 改成 DownloadJson，那 connect #2 就会误判 JSON 下载成功（其实还没开始），
    // 导致真正的 JSON reply 还没收到数据就被后续 bin 下载 cancel 掉。
    // 延迟到下一个事件循环 tick，让两个 connect 全部执行完再改 m_currentRequestType。
    connect(m_modelApi, &ModelApi::archResult, this, [this](const QString& arch) {
        m_modelArch = arch;
        QString savePath = ai_helper::GetModelRootPath() + downLoadModelName + ".json";
        LOG_DEBUG_STM("[下载流程] archResult 触发：arch=" << arch << "downLoadModelName=" << downLoadModelName << "savePath=" << savePath);
        showTip(tr("硬件架构：%1，先下载 JSON：%2.json").arg(arch).arg(downLoadModelName));
        QTimer::singleShot(0, this, [this, savePath]() {
            m_modelApi->downloadModelJson(this->downLoadModelName + ".json", savePath);
        });
    });

    // [4] JSON 下载完成 → 读 JSON 取 md5 → 下载 .bin/.dlc
    connect(m_modelApi, &ModelApi::downloadJsonFinished, this, [this](bool success, const QString& errorMsg) {
        LOG_DEBUG_STM("[下载流程] downloadJsonFinished 触发：success=" << success << "errorMsg=" << errorMsg << "downLoadModelName=" << downLoadModelName);
        if (!success) {
            showTip(tr("JSON 下载失败：%1").arg(errorMsg), true);
            resetTrainingState();
            return;
        }

        // 读 JSON 取 md5（模型文件名里写进去，供 .bin 下载完成后校验）
        QString jsonPath = ai_helper::GetModelRootPath() + downLoadModelName + ".json";
        LOG_DEBUG_STM("[下载流程] 尝试读取 JSON：" << jsonPath << "文件存在=" << QFile::exists(jsonPath) << "文件大小=" << (QFile::exists(jsonPath) ? QFileInfo(jsonPath).size() : 0));
        QFile jsonFile(jsonPath);
        QString expectedMd5;
        if (jsonFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QByteArray raw = jsonFile.readAll();
            jsonFile.close();
            LOG_DEBUG_STM("[下载流程] JSON 原始内容（前 300 字节）：" << raw.left(300));
            QJsonParseError parseErr;
            QJsonDocument doc = QJsonDocument::fromJson(raw, &parseErr);
            if (parseErr.error != QJsonParseError::NoError) {
                LOG_WARN_STM("[下载流程] JSON 解析错误：" << parseErr.errorString() << "offset=" << parseErr.offset);
            }
            QJsonObject obj = doc.object();
            LOG_DEBUG_STM("[下载流程] JSON object keys=" << obj.keys());
            // 常见字段：md5 / file_md5 / model_md5 / bin_md5
            for (const QString& key : {"md5", "file_md5", "model_md5", "bin_md5", "dlc_md5"}) {
                if (obj.contains(key)) { expectedMd5 = obj.value(key).toString(); break; }
            }
            LOG_DEBUG_STM("[下载流程] JSON 解析完成，expectedMd5=" << expectedMd5);
        } else {
            LOG_WARN_STM("[下载流程] JSON 文件读失败" << jsonFile.errorString() << "路径=" << jsonPath);
        }
        m_expectedModelMd5 = expectedMd5;

        // 开始下载模型文件
        QString ext = (m_modelArch == "snpe") ? "dlc" : "bin";
        QString fileName = downLoadModelName + "." + ext;
        QString savePath = ai_helper::GetModelRootPath() + fileName;
        showTip(tr("JSON 已下载，开始下载模型：%1").arg(fileName));
        QTimer::singleShot(0, this, [this, fileName, savePath]() {
            m_modelApi->downloadModel(fileName, savePath);
        });
    });

    // [5] 模型下载完成 → md5 校验 → 训练流程结束
    connect(m_modelApi, &ModelApi::downloadFinished, this, [this](bool success, const QString& errorMsg) {
        if (!success) {
            showTip(tr("模型下载失败：%1").arg(errorMsg), true);
            resetTrainingState();
            return;
        }

        // 做 md5 校验
        QString ext = (m_modelArch == "snpe") ? "dlc" : "bin";
        QString modelPath = ai_helper::GetModelRootPath() + downLoadModelName + "." + ext;
        QString actualMd5;
        {
            QFile f(modelPath);
            if (f.open(QIODevice::ReadOnly)) {
                actualMd5 = QString::fromLatin1(QCryptographicHash::hash(f.readAll(), QCryptographicHash::Md5).toHex());
                f.close();
            }
        }
        LOG_DEBUG_STM("[下载流程] md5 校验：expected=" << m_expectedModelMd5 << "actual=" << actualMd5);

        // 模型文件读不到（不存在/无权限）→ 无法校验，弹窗告警并终止
        if (actualMd5.isEmpty()) {
            showTip(tr("✗ 模型文件读取失败，无法校验 MD5：%1").arg(modelPath), true);
            QMessageBox::warning(this, tr("模型校验失败"),
                tr("模型文件无法读取，MD5 校验失败！\n\n文件：%1\n"
                   "请检查文件权限或存储空间后重新训练/下载。").arg(modelPath));
            resetTrainingState();
            return;
        }
        
        if (m_expectedModelMd5.isEmpty()) {
            LOG_WARN_STM("[下载流程] JSON 中未找到 md5 字段，跳过 MD5 校验");
        } else if (m_expectedModelMd5.compare(actualMd5, Qt::CaseInsensitive) != 0) {
            // MD5 不一致 → 弹窗告警 + 红字 + 终止（不要回写 JSON / 不入库）
            showTip(tr("✗ 模型 MD5 校验失败！expected=%1 actual=%2")
                    .arg(m_expectedModelMd5).arg(actualMd5), true);
            QMessageBox::warning(this, tr("模型校验失败"),
                tr("模型文件的 MD5 与 JSON 中记录的不一致，文件可能已损坏！\n\n"
                   "模型文件：%1\n"
                   "JSON 中的 md5：%2\n"
                   "实际计算的 md5：%3\n\n"
                   "本次下载的模型不可用，请重新训练/下载。")
                .arg(modelPath).arg(m_expectedModelMd5).arg(actualMd5));
            resetTrainingState();
            return;
        }

        // md5 一致或 JSON 无 md5 字段 → 视为下载成功
        showTip(tr("模型下载完成"));

        // ⭐ 把用户在"新建模型"里设置的类别名写回下载下来的 JSON
        //    这样下次切模型 → 加载 JSON 时就能读到真实名称（不再是 "1"/"2"）
        if (!m_classNames.isEmpty()) {
            QString jsonPath = ai_helper::GetModelRootPath() + downLoadModelName + ".json";
            QFile jf(jsonPath);
            if (jf.open(QIODevice::ReadOnly)) {
                QJsonDocument doc = QJsonDocument::fromJson(jf.readAll());
                jf.close();
                if (doc.isObject()) {
                    QJsonObject obj = doc.object();
                    QJsonArray arr = obj.value("class").toArray();
                    for (int i = 0; i < arr.size() && i < m_classNames.size(); ++i) {
                        QJsonObject cls = arr[i].toObject();
                        cls["name"] = m_classNames[i];   // 替换成用户设的名字
                        arr[i] = cls;
                    }
                    obj["class"] = arr;
                    QFile wf(jsonPath);
                    if (wf.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                        wf.write(QJsonDocument(obj).toJson());
                        wf.close();
                        LOG_DEBUG_STM("[下载流程] 已把类别名写回 JSON:" << m_classNames);
                    }
                }
            }
        }

        // ⭐ 模型下载成功 → 插入数据库（ModelInfo + ModelClsParam 列表）
        {
            // 1) 插入模型主记录
            ModelInfo mi;
            mi.model_id_  = downLoadModelName;
            mi.model_name_ = downLoadModelName+".bin";
            mi.is_apply_  = false;
            mi.is_upload_ = false;
            if (!SQLiteMgr::Instance().InsertModelInfo(mi)) {
                LOG_WARN_STM("[下载流程] 插入 ModelInfo 失败（可能已存在）：" << downLoadModelName);
            }

            // 2) 插入每个类别的参数
            /* 同一模型重复训练/重试下载时先清掉旧类别行，避免 (modelId, clsId) 重复 */
            SQLiteMgr::Instance().DelModelClsParam(downLoadModelName);

            QVector<ModelClsParam> clsParams;
            for (int ci = 0; ci < m_classNames.size(); ++ci) {
                ModelClsParam cp;
                cp.model_id_      = downLoadModelName;
                cp.cls_id_        = static_cast<quint8>(ci);
                cp.cls_name_      = m_classNames[ci];
                cp.level_         = 0;
                cp.identify_grp_  = 0;
                cp.threshold_     = 0;
                cp.is_apply_      = false;
                cp.area_model_    = 0;
                cp.area_threshold_ = 0;
                clsParams.append(cp);
            }
            if (!clsParams.isEmpty()) {
                if (!SQLiteMgr::Instance().InsertModelClsParams(clsParams)) {
                    LOG_WARN_STM("[下载流程] 插入 ModelClsParam 失败：model=" << downLoadModelName);
                } else {
                    LOG_INFO_STM("[下载流程] 数据库已写入：ModelInfo(" << downLoadModelName
                                 << ") + " << clsParams.size() << " 个类别参数");
                }
            }
        }

        // 下载成功 → 训练流程结束，心跳灯熄灭
        setTrainLamp(0);
        resetTrainingState();
    });


   m_currentAnnotType = AnnotationType::TYPE_NONE;
   m_isDrawing = false;
   m_selectedAnnotIndex = -1;

   // 登录进来不创建 checkbox，等用户点"新建模型"或"加载模型"时再创建

   connect(ui->erasePushButton, &QPushButton::clicked, this, &AiModelSet::onDeleteAnnotBtnClicked);

   // ── 退回上一步标注（独立工程专属） ─────────────────────────────────
   connect(ui->backLastAnnoPushButton, &QPushButton::clicked, this, &AiModelSet::onBackLastAnnoBtnClicked);
   ui->backLastAnnoPushButton->setEnabled(false);  // 初始无历史，按钮置灰

}

// [0] 创建远程目录 → moveToThread → worker.connect() → mkdir_p → 依次上传 → startTrain
void AiModelSet::onCreateDirTrainResult(const TrainStartResponse& response)
{
    qInfo() << "[SFTP] ⭐ onCreateDirTrainResult：success=" << response.isSuccess()
            << "msg=" << response.message << "code=" << response.code;
    if (!response.isSuccess()) {
        showTip(tr("创建远程目录失败：%1（错误码：%2）").arg(response.message).arg(response.code), true);
        resetTrainingState();
        return;
    }
    showTip(tr("远程目录已创建，准备 SFTP 上传..."));

    // 构造路径（存到成员变量，供后续信号槽使用）
    QString tmpDir = QDir(QCoreApplication::applicationDirPath()).filePath("tmp");
    m_sftpLocalImgDir  = QDir(tmpDir).filePath("image");
    m_sftpLocalLblDir  = QDir(tmpDir).filePath("label");
    m_sftpClassesFile  = QDir(tmpDir).filePath("classes.txt");
    m_sftpRemoteRootDir = QString("/ftp/%1/raw").arg(m_currentTaskId);
    m_sftpRemoteImgDir  = m_sftpRemoteRootDir + "/image";
    m_sftpRemoteLblDir  = m_sftpRemoteRootDir + "/label";
    m_sftpUploadPhase = 0;

    // 1. 清理旧 SFTP 线程 + worker（每次训练都用全新的 SFTP session）
    qInfo() << "[SFTP] ⭐ step1: cleanupSftpResources() + new SftpWorker";
    cleanupSftpResources();

    // ⭐ 创建全新的 SftpWorker（不复用旧的，避免上次 session 半断开导致卡死）
    m_sftpWorker = new SftpWorker(m_trainServerIp, m_trainSftpUser, m_trainSftpPass,
                                  m_trainSftpPort);

    // ⭐ 重新 connect 5 个信号槽（因为 worker 每次都 new，之前构造函数里的 connect 已删除）
    // [0.1] SftpWorker 单文件上传进度 → showTip
    // m_sftpUploadPhase 语义：0=图片上传中，1=标签上传中，2=classes 上传中
    connect(m_sftpWorker, &SftpWorker::progressChanged, this, [this](int current, int total) {
        QString phaseLabel = (m_sftpUploadPhase == 0) ? tr("图片上传")
                           : (m_sftpUploadPhase == 1) ? tr("标签上传")
                           : tr("classes 上传");
        showTip(QString("%1 %2|%3").arg(phaseLabel).arg(current).arg(total));
    });
    connect(m_sftpWorker, &SftpWorker::fileUploadCompleted, this,
        [this](const QString& localFile, const QString& remoteFile, bool success) {
        if (!success) {
            QFileInfo fi(localFile);
            showTip(tr("上传失败: %1").arg(fi.fileName()), true);
        }
    });
    connect(m_sftpWorker, &SftpWorker::error, this, [this](const QString& msg) {
        showTip(tr("SFTP 错误：%1").arg(msg), true);
    });
    // [0.2] SftpWorker 一批上传完成 → 串联下一个（image → label → classes → startTrain）
    connect(m_sftpWorker, &SftpWorker::allUploadCompleted, this, &AiModelSet::onSftpUploadCompleted);
    // [0.3] 上传后验证：remoteList 完成回调
    connect(m_sftpWorker, &SftpWorker::remoteListCompleted, this, &AiModelSet::onSftpRemoteListCompleted);

    // 2. 主线程 connect（服务器端会在 startTrain 时自动准备好 /ftp/{taskId}/raw/ 目录结构）
    qInfo() << "[SFTP] ⭐ step2: m_sftpWorker->connect()";
    if (!m_sftpWorker->connect()) {
        showTip(tr("SFTP connect 失败：%1:%2").arg(m_trainServerIp).arg(m_trainSftpPort), true);
        resetTrainingState();
        return;
    }
    showTip(tr("SFTP 已连接，开始上传训练数据..."));

    // 3. moveToThread + 启动上传（session 已建立，moveToThread 后继续复用）
    m_sftpThread = new QThread(this);
    m_sftpWorker->moveToThread(m_sftpThread);
    qInfo() << "[SFTP] ⭐ step3: moveToThread done, starting thread";

    connect(m_sftpThread, &QThread::started, this, [this]() {
        qInfo() << "[SFTP] ⭐ thread started → invokeMethod onUploadLocalDir("
                << m_sftpLocalImgDir << ")";
        QMetaObject::invokeMethod(m_sftpWorker, "onUploadLocalDir", Qt::QueuedConnection,
                                  Q_ARG(QString, m_sftpLocalImgDir),
                                  Q_ARG(QString, m_sftpRemoteImgDir));
    });
    connect(m_sftpThread, &QThread::finished, this, [this]() {
        if (m_sftpWorker) m_sftpWorker->moveToThread(this->thread());
    });

    m_sftpThread->start();
}

// [0.2] SftpWorker 一批上传完成 → 验证 → 串联下一个（image → label → classes → startTrain）
void AiModelSet::onSftpUploadCompleted(bool success)
{
    qInfo() << "[SFTP] ⭐ onSftpUploadCompleted：phase=" << m_sftpUploadPhase
            << "success=" << success
            << "lastMethod=" << m_sftpLastUploadMethod;
    LOG_DEBUG_STM("[SFTP] onSftpUploadCompleted：phase=" << m_sftpUploadPhase << " success=" << success);
    if (!success) {
        showTip(tr("SFTP 上传出现错误，继续验证..."), true);
    }

    // 图片/标签/classes 每个阶段上传完后都做验证
    m_sftpVerifyRetry = 0;  // 重置重试计数
    QString remoteDir;
    QString phaseName;
    QString uploadMethod;      // "onUploadLocalDir" 或 "onUploadFiles"
    QString uploadArg1;        // 第一个参数（本地目录 or 本地文件）
    QString uploadArg2;        // 第二个参数（远程目录）

    if (m_sftpUploadPhase == 0) {
        remoteDir = m_sftpRemoteImgDir;
        phaseName = tr("图片");
        uploadMethod = "onUploadLocalDir";
        uploadArg1 = m_sftpLocalImgDir;
        uploadArg2 = m_sftpRemoteImgDir;
    } else if (m_sftpUploadPhase == 1) {
        remoteDir = m_sftpRemoteLblDir;
        phaseName = tr("标签");
        uploadMethod = "onUploadLocalDir";
        uploadArg1 = m_sftpLocalLblDir;
        uploadArg2 = m_sftpRemoteLblDir;
    } else if (m_sftpUploadPhase == 2) {
        remoteDir = m_sftpRemoteRootDir;
        phaseName = "classes.txt";
        uploadMethod = "onUploadFiles";
        uploadArg1 = m_sftpClassesFile;
        uploadArg2 = m_sftpRemoteRootDir;
    } else {
        goto TRAIN_START;
    }

    m_sftpLastUploadMethod = uploadMethod;
    m_sftpLastUploadArg1 = uploadArg1;
    m_sftpLastUploadArg2 = uploadArg2;
    m_sftpVerifyPhase = m_sftpUploadPhase;

    // 发起 remoteList 验证
    m_sftpVerifying = true;
    showTip(tr("%1上传完成，正在验证...").arg(phaseName));
    LOG_DEBUG_STM("[SFTP] 开始验证 phase=" << m_sftpUploadPhase << " remoteDir=" << remoteDir);
    QMetaObject::invokeMethod(m_sftpWorker, "onRemoteList", Qt::QueuedConnection,
                              Q_ARG(QString, remoteDir));
    return;

TRAIN_START:
    // ── 全部上传验证通过 → disconnect + quit + startTrain ──
    showTip(tr("训练数据上传验证通过，正在启动远程训练..."));
    QMetaObject::invokeMethod(m_sftpWorker, "disconnect", Qt::QueuedConnection);
    QTimer::singleShot(0, m_sftpThread, [this]() {
        if (m_sftpThread) m_sftpThread->quit();
    });
    m_modelApi->startTrain(m_currentTaskId);
}

// [0.3] 上传后验证回调：remoteList 返回远程文件列表 → 对比本地数量
void AiModelSet::onSftpRemoteListCompleted(const QStringList& remoteFiles)
{
    if (!m_sftpVerifying) return;
    m_sftpVerifying = false;

    // 算本地期望文件数
    int localCount = 0;
    if (m_sftpVerifyPhase == 0 || m_sftpVerifyPhase == 1) {
        localCount = QDir(m_sftpVerifyPhase == 0 ? m_sftpLocalImgDir : m_sftpLocalLblDir)
                         .entryInfoList(QDir::Files).size();
    } else if (m_sftpVerifyPhase == 2) {
        localCount = QFileInfo(m_sftpClassesFile).exists() ? 1 : 0;
    }

    int remoteCount = remoteFiles.size();
    QString phaseName = (m_sftpVerifyPhase == 0) ? tr("图片")
                       : (m_sftpVerifyPhase == 1) ? tr("标签")
                                                  : QStringLiteral("classes.txt");

    LOG_DEBUG_STM("[SFTP] 验证 phase=" << m_sftpVerifyPhase
                  << " localCount=" << localCount << " remoteCount=" << remoteCount
                  << " retry=" << m_sftpVerifyRetry);

    if (remoteCount >= localCount && localCount > 0) {
        // ✅ 验证通过，进入下一 phase
        showTip(tr("%1验证通过（%2/%3）").arg(phaseName).arg(remoteCount).arg(localCount));
        m_sftpUploadPhase++;
        // 递归触发下一个阶段（直接调 onSftpUploadCompleted，它会根据 phase 决定是验证还是 startTrain）
        onSftpUploadCompleted(true);
        return;
    }

    // 远程文件数 < 本地期望 → 重试上传（最多 3 次）
    if (m_sftpVerifyRetry < 3) {
        m_sftpVerifyRetry++;
        showTip(tr("%1验证失败（远程%2 < 本地%3），重试上传 (%4/3)...")
                    .arg(phaseName).arg(remoteCount).arg(localCount).arg(m_sftpVerifyRetry), true);
        if (m_sftpLastUploadMethod == "onUploadLocalDir") {
            QMetaObject::invokeMethod(m_sftpWorker, "onUploadLocalDir", Qt::QueuedConnection,
                                      Q_ARG(QString, m_sftpLastUploadArg1),
                                      Q_ARG(QString, m_sftpLastUploadArg2));
        } else {
            QMetaObject::invokeMethod(m_sftpWorker, "onUploadFiles", Qt::QueuedConnection,
                                      Q_ARG(QStringList, QStringList{m_sftpLastUploadArg1}),
                                      Q_ARG(QString, m_sftpLastUploadArg2));
        }
        return;
    }

    // ❌ 3 次重试都失败 → 报错 + 终止
    showTip(tr("%1上传验证失败（远程%2 < 本地%3），重试 3 次仍不通过，终止训练")
                .arg(phaseName).arg(remoteCount).arg(localCount), true);
    resetTrainingState();
    setTrainLamp(2);   // 上传校验失败导致训练终止 → 红灯
}

// 心跳灯：0=未训练(熄灭) 1=训练中(绿闪) 2=异常(红闪)
void AiModelSet::setTrainLamp(int mode)
{
    if (!m_heartbeatLamp || !m_heartbeatTimer) return;

    if (mode == 0) {
        m_heartbeatTimer->stop();
        m_heartbeatOn = true;
        m_heartbeatLamp->setBlinkOn(true);
        m_heartbeatLamp->setMode(HeartbeatLamp::Off);
        return;
    }

    m_heartbeatLamp->setMode(mode == 2 ? HeartbeatLamp::Error : HeartbeatLamp::Running);
    if (!m_heartbeatTimer->isActive()) {
        m_heartbeatOn = true;
        m_heartbeatLamp->setBlinkOn(true);
        m_heartbeatTimer->start();
    }
}

// 三段进度条：progress<0 全部未开始；0~89 训练中；90~99 模型转换；>=100 全部完成
void AiModelSet::updateTrainStage(int progress)
{
    if (m_trainStageBar) m_trainStageBar->setProgress(progress);
}

// ⭐ 统一的训练状态重置：所有错误/成功结束都调用
void AiModelSet::resetTrainingState()
{
    LOG_DEBUG_STM("[训练流程] resetTrainingState() 被调用");
    // 1. 标志位
    m_trainingBusy = false;
    setTrainLamp(0);   // 训练结束/失败恢复空闲：熄灭心跳灯
    if (ui) {
        ui->modelTrainPushButton->setEnabled(true);   // 训练按钮恢复
#if !AIMODELSET_VALID_IMG_BUTTON_REMOVED
        m_validImgBtn->setEnabled(true);     // 仿真按钮恢复
#endif
        ui->batchValidImgPushButton->setEnabled(true);
        ui->validvsAnnoImgPushButton->setEnabled(true);
    }
    m_sftpUploadPhase = 0;
    m_sftpVerifyRetry = 0;
    m_sftpVerifyPhase = 0;
    m_sftpVerifying = false;
    m_sftpLastUploadMethod.clear();
    m_sftpLastUploadArg1.clear();
    m_sftpLastUploadArg2.clear();
    // 2. 轮询定时器
    if (m_pollTimer) m_pollTimer->stop();
    m_pollFailCount = 0;
    // 3. SFTP 资源彻底清理（阻塞等待线程退出，确保无悬垂指针）
    cleanupSftpResources();
}

// ⭐ 彻底清理 SFTP 线程 + worker（每次训练都用全新的 SFTP session，避免上次残留状态卡死）
void AiModelSet::cleanupSftpResources()
{
    LOG_DEBUG_STM("[训练流程] cleanupSftpResources()  thread="
                  << (m_sftpThread ? "running" : "null")
                  << " worker=" << (m_sftpWorker ? "valid" : "null"));

    // ── 先处理线程（如果还活着）──
    if (m_sftpThread) {
        // ⭐ 先阻塞 disconnect（BlockingQueuedConnection，立即在子线程执行），确保 socket 正常关闭
        if (m_sftpWorker && m_sftpThread->isRunning()) {
            QMetaObject::invokeMethod(m_sftpWorker, "disconnect",
                                                Qt::QueuedConnection);
        }

        // 通知线程退出
        m_sftpThread->quit();
        if (!m_sftpThread->wait(500)) {
            LOG_WARN_STM("[训练流程] cleanupSftpResources 线程未正常退出，terminate");
            m_sftpThread->terminate();
            m_sftpThread->wait(200);
        }
        // 把 worker 移回主线程（在删除 thread 之前）
        if (m_sftpWorker) {
            m_sftpWorker->moveToThread(QThread::currentThread());
        }
        delete m_sftpThread;
        m_sftpThread = nullptr;
    }

    // ── 重点：delete 旧 worker + 置空。下次 startTrainUpload 里会 new 全新的 ──
    //    不复用 worker 的原因：SftpWorker 内部持有 SFTP session，上次训练出错/中断后
    //    session 可能处于半断开状态，再次 connect 会卡死或行为异常
    if (m_sftpWorker) {
        if (m_sftpWorker->thread() != QThread::currentThread()) {
            m_sftpWorker->moveToThread(QThread::currentThread());
        }
        delete m_sftpWorker;
        m_sftpWorker = nullptr;
    }
}

// [2] 查询进度结果
void AiModelSet::onQueryTrainResult(const TrainQueryResponse& response)
{
    // ⭐ task_id 匹配：只处理当前正在训练的任务响应，忽略旧任务/其他任务的异步返回
    if (!response.task_id.isEmpty() && response.task_id != m_currentTaskId) {
        LOG_DEBUG_STM("[轮询] 忽略非当前任务响应：response.task_id=" << response.task_id
                     << " m_currentTaskId=" << m_currentTaskId);
        return;
    }

    if (!response.isSuccess()) {
        m_pollTimer->stop();   // 服务端已返回错误，立即停止轮询
        resetTrainingState();
        setTrainLamp(2);       // 训练服务报错 → 红灯
        showTip(tr("训练服务错误：%1（错误码：%2）").arg(response.message).arg(response.code), true);
        return;
    }
    m_pollFailCount = 0;

    // 正常轮询成功：训练中的心跳灯保持绿色（清除瞬时网络波动留下的红灯）
    if (m_trainingBusy) setTrainLamp(1);

    // 排队 / 训练中 / 完成 三种状态
    QString stateText;
    if (response.number > 0) {
        stateText = tr("排队中（前面还有 %1 个任务）").arg(response.number);
    } else if (response.progress >= 100) {
        stateText = tr("训练完成");
    } else if (response.progress == 0) {
        stateText = tr("数据准备中");
    } else if (response.progress == 90) {
        stateText = tr("模型转换中");
    } else {
        stateText = tr("训练中");
    }

    // ⭐ 训练过程中如果服务端返回了 message（可能是错误/警告/状态），一并显示到 tipLabel
    QString tipMsg = tr("训练进度：%1% | %2").arg(response.progress).arg(stateText);
    const QString detail = response.message.trimmed();
    const bool chinese = (struCnfg.nLang == LANG_CHS || struCnfg.nLang == LANG_CHT);
    if (!detail.isEmpty() && response.progress < 100) {
        // 中文设置下服务端返回的 "normal" 不显示
        if (!(chinese && detail.compare("normal", Qt::CaseInsensitive) == 0)) {
            tipMsg += QString(" | %1").arg(detail);
        }
    }
    showTip(tipMsg);

    // 排队中三段都未开始；否则按 progress 推进阶段
    updateTrainStage(response.number > 0 ? -1 : response.progress);

    // 进度 100% → 停止轮询 + 开始下载
    if (response.progress >= 100 && !response.model_name.isEmpty()) {
        m_pollTimer->stop();
        // 提取模型名 stem（去路径、去扩展名），后续用于拼 .bin/.dlc/.json 下载文件名
        downLoadModelName = QFileInfo(response.model_name).completeBaseName();
        m_modelRemoteDir = response.model_dir;   // 保存 SFTP 远程目录
        m_modelApi->setModelRemoteDir(response.model_dir);  // 传给 ModelApi 用于 SFTP get
        showTip(tr("训练完成！开始下载模型：%1").arg(response.model_name));

        // 先查询硬件架构，决定下载 .bin（x5）还是 .dlc（snpe）
        m_modelApi->queryArch();
    }
}

// ── 动态创建类别按钮 ──────────────────────────────────────────────────────────
// 固定区域: x=30, y=30, w=640, h=40
// 按钮宽度固定 24px，在区域内居中展开；底部跟计数 label
void AiModelSet::setupClassCheckBoxes(int count, const QStringList& names)
{
    if (m_cbContainer) {
        delete m_cbContainer;
        m_cbContainer = nullptr;
    }
    if (m_classBtnGroup) {
        delete m_classBtnGroup;
        m_classBtnGroup = nullptr;
    }

    // ⭐ 没加载数据 / 新建模型时 count<=0 → 不创建按钮
    if (count <= 0) {
        LOG_DEBUG_STM("🟡 setupClassCheckBoxes: count<=0, 跳过创建");
        return;
    }
    if (count > 8) count = 8;

    auto colorTable = getClassColorTable();

    // 存类别名
    m_classNames = names;
    if (m_classNames.size() < count) {
        for (int i = m_classNames.size(); i < count; ++i) {
            m_classNames.append(QString("%1").arg(i));
        }
    }

    const int AREA_X = 5, AREA_Y = 63 + PAGE_CONTENT_OFFSET, AREA_W = CLS_AREA_W, AREA_H = 40;
    const int BTN_H = 40;
    const int SPACING = CLS_SPACING;  // 按钮间水平间距

    // ── 统一字号：按全部按钮总宽不越界选最大字号（12→10）──
    // 文字预留两位数量（"：00"），避免计数增长到两位后再次截断
    int fontSize = 12;
    for (; fontSize >= 10; --fontSize) {
        int need = SPACING * (count - 1);
        for (int i = 0; i < count; ++i) {
            const QString nm = (i < m_classNames.size()) ? m_classNames[i] : QString::number(i);
            need += classBtnWidth(font(), nm + QStringLiteral("：00"), fontSize);
        }
        if (need <= AREA_W) break;
    }
    if (fontSize < 10) fontSize = 10;

    m_cbContainer = new QWidget(this);
    m_cbContainer->setObjectName("classButtonContainer");
    m_cbContainer->setGeometry(AREA_X, AREA_Y, AREA_W, AREA_H);

    m_classBtnGroup = new QButtonGroup(this);
    m_classBtnGroup->setExclusive(true);

    // ⭐ 容器用 QHBoxLayout：单行按钮，每个按钮内显示"名称：数量"
    auto *hbox = new QHBoxLayout(m_cbContainer);
    hbox->setContentsMargins(0, 0, 0, 0);
    hbox->setSpacing(SPACING);

    m_classButtons.clear();
    m_classCountLabels.clear();  // 不再创建 countLbl

    LOG_DEBUG_STM("🟢 setupClassCheckBoxes: count=" << count);

    for (int i = 0; i < count; ++i) {
        QColor color = (i < colorTable.size()) ? colorTable[i] : QColor(Qt::black);
        QString name = (i < m_classNames.size()) ? m_classNames[i] : QString("%1").arg(i);

        // 颜色块图标：14×14 圆角色块，对应该类别的标注颜色
        QPixmap swatch(14, 14);
        swatch.fill(Qt::transparent);
        {
            QPainter sp(&swatch);
            sp.setRenderHint(QPainter::Antialiasing, true);
            sp.setPen(QPen(QColor(255, 255, 255, 60), 1));
            sp.setBrush(color);
            sp.drawRoundedRect(QRectF(0.5, 0.5, 13, 13), 3, 3);
        }

        // 文案：颜色块 + 类别名：数量
        auto* btn = new QPushButton(QIcon(swatch), QString("%1：%2").arg(name).arg(0), m_cbContainer);
        btn->setCheckable(true);
        btn->setFixedHeight(BTN_H);
        btn->setIconSize(QSize(14, 14));
        btn->setCursor(Qt::PointingHandCursor);

        // 宽度按实际文字重算：文字(预留两位数量) + 颜色块 + 左右切片 + 内边距 + 余量
        // 这样文字完整落在 9-slice 边框内部，不会压到右边框被裁掉
        const int shareW = (AREA_W - SPACING * (count - 1)) / count;
        int btnW = qBound(60, classBtnWidth(font(), QString("%1：00").arg(name), fontSize), shareW);
        btn->setFixedWidth(btnW);
        btn->setProperty("clsFontSize", fontSize);

        // 线框页签风（参考页面黄框）：常态暗线框 / 悬停亮 / 选中亮青线框
        btn->setStyleSheet(QStringLiteral(
            "QPushButton { border-width: 8px %1px 8px %1px; border-style: solid; border-color: transparent;"
            " border-image: url(:/res/png2/sidelist/btn_line_normal.png) 8 %1 8 %1 stretch stretch;"
            " color: #FFFFFF; font-size: %2px; padding: 0px %3px; text-align: left; outline: none; }"
            "QPushButton:hover { border-image: url(:/res/png2/button/btn_pressed.png) 8 %1 8 %1 stretch stretch; }"
            "QPushButton:pressed { border-image: url(:/res/png2/button/btn_pressed.png) 8 %1 8 %1 stretch stretch; }"
            "QPushButton:checked { border-image: url(:/res/png2/sidelist/btn_line_active.png) 8 %1 8 %1 stretch stretch; }")
            .arg(CLS_SLICE_X).arg(fontSize).arg(CLS_PAD_X));

        m_classBtnGroup->addButton(btn, i);
        connect(btn, &QPushButton::clicked, this, &AiModelSet::onClassButtonClicked);

        hbox->addWidget(btn);
        m_classButtons.append(btn);
    }

    hbox->addStretch(1);

    m_cbContainer->show();
    updateClassAnnotCounts();
}

// 通用类别按钮点击槽
void AiModelSet::onClassButtonClicked()
{
    auto* btn = qobject_cast<QPushButton*>(sender());
    if (!btn) return;
    int classId = m_classBtnGroup->id(btn);
    if (classId < 0) return;

    QString className = (classId < m_classNames.size()) ? m_classNames[classId] : QString("%1").arg(classId);

    // QButtonGroup 互斥 + QSS :checked 已能表现选中态，无需手动切贴图
    m_currentAnnotType = annotTypeFromClassId(classId);
    showTip(tr("当前标注类型：%1").arg(className));
}

// 刷新每个类别按钮下的标注计数（统计所有训练图片的标签，非当前图片）
void AiModelSet::updateClassAnnotCounts()
{
    // ⭐ 统计所有训练图片的标签（不是当前图片）
    // 规则：当前图片用内存 m_annotations（可能尚未保存），其余图片读同名 txt
    QMap<int, int> counts;
    for (const QString& imgPath : m_train_lists) {
        if (imgPath == m_currentImagePath) {
            // 当前图片：用内存标注，避免未保存导致计数遗漏
            for (const auto& a : m_annotations) {
                counts[static_cast<int>(a.type)]++;
            }
            continue;
        }
        // 其他图片：读取同名 label txt
        QFileInfo fi(imgPath);
        QString txtPath = fi.absolutePath() + "/" + fi.completeBaseName() + ".txt";
        QFile f(txtPath);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) continue;
        QTextStream in(&f);
        while (!in.atEnd()) {
            QString line = in.readLine().trimmed();
            if (line.isEmpty()) continue;
            QStringList parts = line.split(QRegularExpression("\\s+"));
            if (parts.isEmpty()) continue;
            bool ok = false;
            int cid = parts[0].toInt(&ok);
            if (ok) counts[cid]++;
        }
        f.close();
    }

    // 更新按钮 text → "名称：数量"；宽度随数量位数变化重算，避免 "：1234" 被截断
    const int n = m_classButtons.size();
    const int shareW = (n > 0) ? ((CLS_AREA_W - CLS_SPACING * (n - 1)) / n) : 0;
    for (int i = 0; i < n; ++i) {
        int cnt = counts.value(i, 0);
        QString name = (i < m_classNames.size()) ? m_classNames[i] : QString("%1").arg(i);
        QPushButton* btn = m_classButtons[i];
        btn->setText(QString("%1：%2").arg(name).arg(cnt));
        int fs = btn->property("clsFontSize").toInt();
        if (fs <= 0) fs = 12;
        btn->setFixedWidth(qBound(60, classBtnWidth(font(), btn->text(), fs), shareW));
    }
}

// 清除所有标注
void AiModelSet::onClearAnnotBtnClicked()
{
    pushAnnotUndo();
    m_annotations.clear();
    m_selectedAnnotIndex = -1;
    ui->annotationInfoEdit->clear();
    updateClassAnnotCounts();
    update(); // 刷新绘图
}

// ── 标注模式按钮（select / draw 互斥）──────────────────────────────────
// 辅助：清除另一个按钮的 checked 状态（避免触发其 signal）
static void _clearOtherBtn(QPushButton* other) {
    other->blockSignals(true);
    other->setChecked(false);
    other->blockSignals(false);
}

// 提示信息（red=true 用红色文字，否则恢复默认色）
void AiModelSet::showTip(const QString &msg, bool red) {
    // ⭐ 显式清除/设置颜色，避免上一条红色残留
    ui->tipLabel->setStyleSheet(red ? "color: #FF6B6B;" : "color: #FFFFFF;");
    ui->tipLabel->setText(msg);
    // 心跳灯只跟随训练状态：训练中恒为绿色，只有真正的训练异常才置红（见各失败分支），
    // 普通提示（请先选择类别、标注过小、轮询瞬时波动等）不再改变灯色
}

void AiModelSet::onOneKeyAnnoBtnClicked()
{
    // ⭐ 一次性触发：点击立即执行，不保持按下态，也不改变 m_anno_mode
    if (m_currentAnnotType == AnnotationType::TYPE_NONE) {
        showTip(tr("请先选一个类别 checkbox"), true);
        return;
    }
    if (!m_currentImagePath.isEmpty()) {
        // 每次都重算，确保阈值调整后生效
        getFgRects();
    }
    if (m_fg_rects.isEmpty()) {
        showTip(tr("未检测到前景框，无法一键标注"), true);
        return;
    }
    // 所有前景框 → annotation，类别 = 当前 checkbox
    pushAnnotUndo();
    for (const QRect& fg : m_fg_rects) {
        AnnotationData a;
        a.type  = m_currentAnnotType;
        a.rect  = fg;
        a.color = getAnnotColorByType(m_currentAnnotType);
        a.label = getAnnotLabelByType(m_currentAnnotType);
        m_annotations.append(a);
        m_activate_class_ids.insert(classIdFromAnnotType(a.type));
    }
    showTip(tr("一键标注完成，共 %1 个框（类别 %2）")
        .arg(m_fg_rects.size()).arg(getAnnotLabelByType(m_currentAnnotType)));
    updateClassAnnotCounts();
    update();
}

void AiModelSet::onSelectAnnoBtnClicked()
{
    bool isActive = ui->selectAnnoPushButton->isChecked();
    if (isActive && m_currentAnnotType == AnnotationType::TYPE_NONE) {
        // 没选类别：回弹按钮 + 红色提示
        ui->selectAnnoPushButton->setChecked(false);
        m_anno_mode = AnnotaionMode::MODE_NONE;
        showTip(tr("请先选择类别 checkbox"), true);
        return;
    }
    if (isActive) _clearOtherBtn(ui->drawAnnoPushButton);  // 选中 select 时取消 draw
    m_anno_mode = isActive ? AnnotaionMode::MODE_SELECT : AnnotaionMode::MODE_NONE;
    if (isActive) showTip(tr("点击前景框 → 标记为当前类别"));
}

void AiModelSet::onDrawAnnoBtnClicked()
{
    bool isActive = ui->drawAnnoPushButton->isChecked();
    if (isActive && m_currentAnnotType == AnnotationType::TYPE_NONE) {
        // 没选类别：回弹按钮 + 红色提示
        ui->drawAnnoPushButton->setChecked(false);
        m_anno_mode = AnnotaionMode::MODE_NONE;
        showTip(tr("请先选择类别 checkbox"), true);
        return;
    }
    if (isActive) _clearOtherBtn(ui->selectAnnoPushButton);  // 选中 draw 时取消 select
    m_anno_mode = isActive ? AnnotaionMode::MODE_DRAW : AnnotaionMode::MODE_NONE;
    if (isActive) showTip(tr("按住鼠标左键拖动 → 手动画框"));
}


QRect AiModelSet::processROI(const QImage& img, const QRect& roi, int blueThres = 80, int minArea = 50)
{
    if (img.isNull() || !roi.isValid())
        return roi;

    QRect r = roi.intersected(img.rect());
    if (!r.isValid())
        return roi;

    int w = img.width();
    int h = img.height();

    // ----------------- 1. ROI 内前景中心点（种子点） -----------------
    int sumX = 0, sumY = 0, count = 0;
    for (int y = r.top(); y < r.bottom(); y++) {
        for (int x = r.left(); x < r.right(); x++) {
            if (qBlue(img.pixel(x, y)) < blueThres) {
                sumX += x;
                sumY += y;
                count++;
            }
        }
    }

    if (count == 0)
        return roi;  // ROI 内没有前景

    QPoint seed(sumX / count, sumY / count);

    // ----------------- 2. 扩展探索区域（ROI × 3，中心在 ROI 中心） -----------------
    int newW = r.width() * 3;
    int newH = r.height() * 3;
    QPoint center = r.center();
    QRect explore(center.x() - newW / 2, center.y() - newH / 2, newW, newH);
    explore = explore.intersected(img.rect());

    // ----------------- 3. Flood Fill (8 邻域) -----------------
    QVector<QVector<bool>> visited(h, QVector<bool>(w, false));
    QVector<QPoint> stack;
    stack.push_back(seed);
    visited[seed.y()][seed.x()] = true;

    int minX = seed.x(), maxX = seed.x();
    int minY = seed.y(), maxY = seed.y();
    int area = 0;

    const int dx[8] = {1, -1, 0, 0, 1, 1, -1, -1};
    const int dy[8] = {0, 0, 1, -1, 1, -1, 1, -1};

    while (!stack.isEmpty()) {
        QPoint p = stack.takeLast();
        int x = p.x();
        int y = p.y();

        if (!explore.contains(p))
            continue;

        if (qBlue(img.pixel(x, y)) >= blueThres)
            continue; // 背景像素停止扩散

        // 更新 bounding box
        minX = std::min(minX, x);
        maxX = std::max(maxX, x);
        minY = std::min(minY, y);
        maxY = std::max(maxY, y);
        area++;

        // 8 邻域扩散
        for (int i = 0; i < 8; i++) {
            int nx = x + dx[i];
            int ny = y + dy[i];
            QPoint np(nx, ny);

            if (!img.rect().contains(np))
                continue;
            if (!explore.contains(np))
                continue;
            if (visited[ny][nx])
                continue;

            visited[ny][nx] = true;
            stack.push_back(np);
        }
    }

    if (area < minArea)
        return QRect(); // 面积太小，忽略

    return QRect(QPoint(minX, minY), QPoint(maxX, maxY));
}


// 删除选中标注
void AiModelSet::onDeleteAnnotBtnClicked()
{
    if (m_selectedAnnotIndex >= 0 && m_selectedAnnotIndex < m_annotations.size()) {
        pushAnnotUndo();
        m_annotations.removeAt(m_selectedAnnotIndex);
        m_selectedAnnotIndex = -1;
        ui->annotationInfoEdit->clear();
        updateClassAnnotCounts();
        update();
    } else {
        showTip(tr("请先选中标注"), true);
    }
}

// ── 标注撤销（缓存最多 3 个快照） ───────────────────────────────────────
void AiModelSet::pushAnnotUndo()
{
    const int kMaxUndoDepth = 3;  // 最多缓存 3 次操作
    if (m_annotUndoStack.size() >= kMaxUndoDepth) {
        m_annotUndoStack.removeFirst();  // 超出上限，丢弃最早的一次
    }
    m_annotUndoStack.append(m_annotations);
    ui->backLastAnnoPushButton->setEnabled(true);
}

void AiModelSet::clearAnnotUndo()
{
    m_annotUndoStack.clear();
    ui->backLastAnnoPushButton->setEnabled(false);
}

void AiModelSet::onBackLastAnnoBtnClicked()
{
    if (m_annotUndoStack.isEmpty()) {
        ui->backLastAnnoPushButton->setEnabled(false);  // 没有可退回的历史
        return;
    }
    m_annotations = m_annotUndoStack.takeLast();  // 恢复上一步标注状态
    m_selectedAnnotIndex = -1;
    ui->annotationInfoEdit->clear();
    update();

    if (m_annotUndoStack.isEmpty()) {
        ui->backLastAnnoPushButton->setEnabled(false);  // 历史退回完 → 置灰
    }
}


// ── 10 类颜色表（用户指定，索引 = classId） ─────────────────────────────────
QVector<QColor> AiModelSet::getClassColorTable()
{
    static const QVector<QColor> table = {
        QColor(89,   173, 91),    // 0: 绿色 白色
        QColor(212, 84,   83),    // 1: 红色 白色
        QColor(70,   98,   213),  // 2: 蓝色 白色
        QColor(240, 218, 74),    // 3: 黄色 黑色
        QColor(201, 52, 0),    // 4: 橙色 白色
        QColor(255, 59,   48),  // 5: 品红 白色
        QColor(137, 68,   171),  // 6: 紫色 白色
        QColor(100,   210, 255),  // 7: 青色 黑色
        QColor(255, 100, 230),  // 8: 粉色 
        QColor(127, 101,  69),   // 9: 棕色
    };
    return table;
}

// ── 10 类按钮文字颜色表（与颜色表一一对应，索引 = classId，用户指定） ──────
QVector<QColor> AiModelSet::getClassTextColorTable()
{
    static const QVector<QColor> table = {
        QColor(Qt::white),   // 0: 绿色 → 白色
        QColor(Qt::white),   // 1: 红色 → 白色
        QColor(Qt::white),   // 2: 蓝色 → 白色
        QColor(Qt::black),   // 3: 黄色 → 黑色
        QColor(Qt::white),   // 4: 橙色 → 白色
        QColor(Qt::white),   // 5: 品红 → 白色
        QColor(Qt::white),   // 6: 紫色 → 白色
        QColor(Qt::black),   // 7: 青色 → 黑色
        QColor(Qt::black),   // 8: 粉色 → 黑色（未标注，按浅色底取黑）
        QColor(Qt::white),   // 9: 棕色 → 白色（未标注，按深色底取白）
    };
    return table;
}

// 根据类型获取标注颜色
QColor AiModelSet::getAnnotColorByType(AnnotationType type)
{
    int classId = classIdFromAnnotType(type);
    if (classId < 0) return Qt::black;
    auto table = getClassColorTable();
    return (classId < table.size()) ? table[classId] : Qt::black;
}

// 根据类型获取标注名称
QString AiModelSet::getAnnotLabelByType(AnnotationType type)
{
    int classId = classIdFromAnnotType(type);
    if (classId < 0) return tr("未知类型");
    return tr("类型%1").arg(classId);
}

// 规范化矩形（确保左上角为起点，宽高为正）
QRect AiModelSet::getNormalizedRect(const QPoint& start, const QPoint& end)
{
    int x = qMin(start.x(), end.x());
    int y = qMin(start.y(), end.y());
    int width = qAbs(end.x() - start.x());
    int height = qAbs(end.y() - start.y());
    return QRect(x, y, width, height);
}

// 检查鼠标是否点击标注（返回索引，-1 无选中）
int AiModelSet::hitTestAnnotation(const QPoint& imageRelativePos)
{
    // 从后往前遍历（后画的框在上层，优先命中可见的框）
    for (int i = m_annotations.size() - 1; i >= 0; --i) {
        const QRect& annotRect = m_annotations[i].rect;
        // 扩大点击范围（图片内坐标）
        QRect expandRect = annotRect.adjusted(-10, -10, 10, 10); // 触摸适配，扩大10px
        if (expandRect.contains(imageRelativePos)) {
            return i;
        }
    }
    return -1;
}


/*!
 * \brief 显示图片：imgLabel 宽度固定 1020，高度随图片高度自适应，并在中间区域内垂直居中
 *   - 图片宽度固定 1020，高度只会是 64/128/192/256，因此正常情况 1:1 显示，不缩放不裁剪
 *   - 超出可用区域的图片才等比缩小，保证整张图完整可见
 *   - 同时记录显示区域 m_pixmapDrawRect 与缩放比 m_scaleX/m_scaleY，
 *     供鼠标坐标 ↔ 图片坐标换算使用
 */
void AiModelSet::showPixmapScaled(const QPixmap& pixmap)
{
    if (pixmap.isNull()) return;

    const int labelWidth = 1020;   // 与 .ui 保持一致：预览区宽度固定

    /* 中间可用区域：line_4（顶部阈值分隔线）与 line_2（底部工具栏分隔线）之间 */
    const int areaTop    = ui->line_4->geometry().bottom() + 1;
    const int areaBottom = ui->line_2->geometry().top();
    const int maxHeight  = qMax(1, areaBottom - areaTop);

    const QSize srcSize = pixmap.size();
    QSize target = srcSize;
    if ((target.width() > labelWidth) || (target.height() > maxHeight))
    {
        target.scale(QSize(labelWidth, maxHeight), Qt::KeepAspectRatio);   // 超大图才等比缩小
    }

    /* imgLabel 宽度固定 1020，高度 = 图片显示高度，并在可用区域内垂直居中 */
    const QSize labelSize(labelWidth, target.height());
    if (ui->imgLabel->size() != labelSize)
    {
        ui->imgLabel->setFixedSize(labelSize);
    }
    const int labelY = areaTop + (maxHeight - target.height()) / 2;
    if (ui->imgLabel->y() != labelY)
    {
        ui->imgLabel->move(0, labelY);
    }

    const int offsetX = (labelWidth - target.width()) / 2;   // 宽度不足 1020 时水平居中
    const int offsetY = 0;
    m_pixmapDrawRect = QRect(QPoint(offsetX, offsetY), target);
    m_scaleX = double(target.width())  / srcSize.width();
    m_scaleY = double(target.height()) / srcSize.height();

    QPixmap shown = (target == srcSize)
        ? pixmap
        : pixmap.scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    ui->imgLabel->setPixmap(shown);
}

/*!
 * \brief imgLabel 控件坐标 → 原始图片像素坐标
 */
QPoint AiModelSet::widgetToImgCoord(const QPoint& widgetPos)
{
    if (m_pixmapDrawRect.isEmpty() || (m_scaleX <= 0.0) || (m_scaleY <= 0.0)) return widgetPos;
    return QPoint(qRound((widgetPos.x() - m_pixmapDrawRect.x()) / m_scaleX),
                  qRound((widgetPos.y() - m_pixmapDrawRect.y()) / m_scaleY));
}

/*!
 * \brief 原始图片像素坐标 → imgLabel 控件坐标
 */
QPoint AiModelSet::imgToWidgetCoord(const QPoint& imgPos)
{
    if (m_pixmapDrawRect.isEmpty() || (m_scaleX <= 0.0) || (m_scaleY <= 0.0)) return imgPos;
    return QPoint(qRound(imgPos.x() * m_scaleX + m_pixmapDrawRect.x()),
                  qRound(imgPos.y() * m_scaleY + m_pixmapDrawRect.y()));
}

// 鼠标按下：开始绘制或选中标注
void AiModelSet::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) return;

    if (m_currentPixmap.isNull()) {
        showTip(tr("请先选择图片"), true);
        return;
    }

    // ── 公共：算图片坐标（label 坐标按显示缩放比换算到原图像素） ──────
    QPoint labelPos = ui->imgLabel->mapFromParent(event->pos());
    if (m_currentPixmap.isNull()) return;
    if (!m_pixmapDrawRect.contains(labelPos)) {
        showTip(tr("请在图片内操作"), true);
        return;
    }
    QPoint imageRelativePos = widgetToImgCoord(labelPos);

    switch (m_anno_mode) {

    // ── MODE_SELECT：点框改类别 + 切换为选中态 ──────────────────
    case AnnotaionMode::MODE_SELECT: {
        if (m_currentAnnotType == AnnotationType::TYPE_NONE) {
            showTip(tr("请先选择类别 checkbox"), true);
            return;
        }
        // ① 点中已有 annotation → 改类别/颜色 + 设为选中（实线）
        int hitAnnotIdx = hitTestAnnotation(imageRelativePos);
        if (hitAnnotIdx != -1) {
            m_selectedAnnotIndex = hitAnnotIdx;
            pushAnnotUndo();
            AnnotationData& annot = m_annotations[hitAnnotIdx];
            annot.type  = m_currentAnnotType;
            annot.color = getAnnotColorByType(m_currentAnnotType);
            annot.label = getAnnotLabelByType(m_currentAnnotType);
            m_activate_class_ids.insert(classIdFromAnnotType(m_currentAnnotType));
            ui->annotationInfoEdit->setText(
                tr("选中标注 %1: x=%2 y=%3 w=%4 h=%5")
                .arg(annot.label).arg(annot.rect.x()).arg(annot.rect.y())
                .arg(annot.rect.width()).arg(annot.rect.height()));
            showTip(tr("已改为类别 %1").arg(annot.label));
            update();
            return;  // ⭐ 点中已有 annotation 就不再找前景框
        }
        // ② 没点中 annotation → 找前景框变成新标注
        if (!m_show_fg_rects || m_fg_rects.isEmpty()) {
            showTip(tr("请先点「前景目标」显示自动标注框"), true);
            return;
        }
        int hitIdx = -1;
        for (int i = 0; i < m_fg_rects.size(); ++i) {
            if (m_fg_rects[i].adjusted(-10, -10, 10, 10).contains(imageRelativePos)) {
                hitIdx = i;
                break;
            }
        }
        if (hitIdx == -1) {
            showTip(tr("请点击一个前景框或已有标注"), true);
            return;
        }
        AnnotationData a;
        a.type  = m_currentAnnotType;
        a.rect  = m_fg_rects[hitIdx];
        a.color = getAnnotColorByType(m_currentAnnotType);
        a.label = getAnnotLabelByType(m_currentAnnotType);
        pushAnnotUndo();
        m_annotations.append(a);
        m_activate_class_ids.insert(classIdFromAnnotType(a.type));
        m_selectedAnnotIndex = m_annotations.size() - 1;  // ⭐ 新建后自动选中
        showTip(tr("点击标注：类别 %1").arg(a.label));
        updateClassAnnotCounts();
        update();
        return;
    }

    // ── MODE_DRAW：手动拉框 ────────────────────────────────────────
    case AnnotaionMode::MODE_DRAW: {
        if (m_currentAnnotType == AnnotationType::TYPE_NONE) {
            showTip(tr("请先选一个类别 checkbox"), true);
            return;
        }
        m_selectedAnnotIndex = hitTestAnnotation(imageRelativePos);
        if (m_selectedAnnotIndex != -1) {
            const AnnotationData& annot = m_annotations[m_selectedAnnotIndex];
            ui->annotationInfoEdit->setText(
                tr("选中标注：%1  x=%2 y=%3 w=%4 h=%5")
                .arg(annot.label).arg(annot.rect.x()).arg(annot.rect.y())
                .arg(annot.rect.width()).arg(annot.rect.height()));
            update();
            return;
        }
        m_isDrawing = true;
        m_drawStartPos = imageRelativePos;
        m_drawEndPos = imageRelativePos;
        return;
    }

    // ── MODE_NONE / MODE_ONEKEY：空闲态，仅允许点击选中已有标注 ──
    default: {
        m_selectedAnnotIndex = hitTestAnnotation(imageRelativePos);
        if (m_selectedAnnotIndex != -1) {
            const AnnotationData& annot = m_annotations[m_selectedAnnotIndex];
            ui->annotationInfoEdit->setText(
                tr("选中标注：%1  x=%2 y=%3 w=%4 h=%5")
                .arg(annot.label).arg(annot.rect.x()).arg(annot.rect.y())
                .arg(annot.rect.width()).arg(annot.rect.height()));
        } else {
            m_selectedAnnotIndex = -1;
            ui->annotationInfoEdit->clear();
        }
        update();
        return;
    }
    } // switch
}

// 鼠标移动：调整标注大小
void AiModelSet::mouseMoveEvent(QMouseEvent *event)
{
    // ── 悬停提示：像素过滤开启时，显示当前悬停框的前景像素数 ──
    if (!m_isDrawing && m_show_fg_pixel_count && !m_currentPixmap.isNull()) {
        QPoint labelPos = ui->imgLabel->mapFromParent(event->pos());
        if (m_pixmapDrawRect.contains(labelPos)) {
            QPoint imgPos = widgetToImgCoord(labelPos);

            // 检查标注框
            for (int i = 0; i < m_annotations.size(); ++i) {
                if (m_annotations[i].rect.contains(imgPos)) {
                    int cnt = (i < m_annot_pixel_counts.size()) ? m_annot_pixel_counts[i] : 0;
                    int thresh = 50;
                    bool ok = true;
                    int t = ui->m_areaThresholdlineEdit->text().toInt(&ok);
                    if (ok && t > 0) thresh = t;
                    showTip(tr("标注[%1] 前景像素=%2 %3")
                        .arg(m_annotations[i].label).arg(cnt)
                        .arg(cnt >= thresh ? tr("≥阈值 ✓") : tr("<阈值 ✗")));
                    return;
                }
            }
            // 检查前景框
            for (int i = 0; i < m_fg_rects.size(); ++i) {
                if (m_fg_rects[i].contains(imgPos)) {
                    int cnt = (i < m_fg_pixel_counts.size()) ? m_fg_pixel_counts[i] : 0;
                    int thresh = 50;
                    bool ok = true;
                    int t = ui->m_areaThresholdlineEdit->text().toInt(&ok);
                    if (ok && t > 0) thresh = t;
                    showTip(tr("前景框[%1] 前景像素=%2 %3")
                        .arg(i).arg(cnt)
                        .arg(cnt >= thresh ? tr("≥阈值 ✓") : tr("<阈值 ✗")));
                    return;
                }
            }
            // 检查预测/仿真框
            for (int i = 0; i < m_emulateObjInfos.size(); ++i) {
                const ObjInfo& oi = m_emulateObjInfos[i];
                QRect r(static_cast<int>(oi.x_), static_cast<int>(oi.y_),
                        static_cast<int>(oi.w_), static_cast<int>(oi.h_));
                if (r.contains(imgPos)) {
                    int cnt = (i < m_emulate_pixel_counts.size()) ? m_emulate_pixel_counts[i] : 0;
                    int thresh = 50;
                    bool ok = true;
                    int t = ui->m_areaThresholdlineEdit->text().toInt(&ok);
                    if (ok && t > 0) thresh = t;
                    showTip(tr("预测框[%1] 前景像素=%2 %3")
                        .arg(oi.cls_id_).arg(cnt)
                        .arg(cnt >= thresh ? tr("≥阈值 ✓") : tr("<阈值 ✗")));
                    return;
                }
            }
        }
    }

    if (!m_isDrawing) return;
    LOG_INFO_STM("Begin to draw move");
    // 1. 鼠标坐标 → imgLabel 控件坐标 → 图片内坐标（按显示缩放比换算）
    QPoint labelPos = ui->imgLabel->mapFromParent(event->pos());
    QPoint imageRelativePos = widgetToImgCoord(labelPos);

    // 2. 限制移动范围在原图内
    const int imgW = m_currentPixmap.width();
    const int imgH = m_currentPixmap.height();
    imageRelativePos.setX(qMin(qMax(imageRelativePos.x(), 0), imgW));
    imageRelativePos.setY(qMin(qMax(imageRelativePos.y(), 0), imgH));

    m_drawEndPos = imageRelativePos;
    update(); // 刷新绘图
}

// 鼠标松开：完成标注
void AiModelSet::mouseReleaseEvent(QMouseEvent *event)
{
    Q_UNUSED(event);
    if (!m_isDrawing) return;

    m_isDrawing = false;
    QRect newAnnotRect = getNormalizedRect(m_drawStartPos, m_drawEndPos);

    // MODE_DRAW 下拉框后自动用边缘提取拟合（可选，用户原逻辑保留）
    if (m_anno_mode == AnnotaionMode::MODE_DRAW) {
        QImage image = m_currentPixmap.toImage();  // ✅ 必须用原图，不能用 imgLabel 上已画框的合成图
    FLOW("getFgRects toImage后");
        QRect roi(m_drawStartPos, m_drawEndPos);
        QRect fitted = processROI(image, roi, 80, 50);
        if (fitted.width() > 10 && fitted.height() > 10) {
            newAnnotRect = fitted;
        }
    }
    
   // 过滤过小矩形
   if (newAnnotRect.width() < 10 || newAnnotRect.height() < 10) {
       showTip(tr("标注矩形过小，请重新绘制"), true);
       return;
   }

   // 创建标注（坐标是图片内相对坐标）
   AnnotationData newAnnot;
   newAnnot.type = m_currentAnnotType;
   newAnnot.rect = newAnnotRect; // 关键：存储的是图片内的坐标，而非控件坐标
   newAnnot.color = getAnnotColorByType(m_currentAnnotType);
   newAnnot.label = getAnnotLabelByType(m_currentAnnotType);

   pushAnnotUndo();
   m_annotations.append(newAnnot);
   // ⭐ 新画的框自动选中
   m_selectedAnnotIndex = m_annotations.size() - 1;

   m_activate_class_ids.insert(classIdFromAnnotType(newAnnot.type)); // 更新实际出现的标签
   QString info = tr("标注完成：类型：%1; 边框：x=%2, y=%3, 宽=%4, 高=%5; 中心：x=%6, y=%7")
       .arg(newAnnot.label)
       .arg(newAnnot.rect.x()).arg(newAnnot.rect.y()).arg(newAnnot.rect.width()).arg(newAnnot.rect.height())
       .arg(newAnnot.center().x()).arg(newAnnot.center().y());
   ui->annotationInfoEdit->setText(info);

   //打印所有标注
//    for (const AnnotationData& annot : m_annotations) {
//        qDebug() << "Annotation:" << annot.label << "Rect:" << annot.rect;
//    }


   updateClassAnnotCounts();
   update();
}

// ═══════════════════════════════════════════════════════════
// 事件过滤器：转发 imgLabel 的鼠标移动事件到 mouseMoveEvent
// 因为 imgLabel 是子控件，AiModelSet::mouseMoveEvent 默认收不到它上面的悬停事件
// ═══════════════════════════════════════════════════════════
bool AiModelSet::eventFilter(QObject *watched, QEvent *event)
{
    // 图片列表尺寸变化时，空态占位跟随铺满 viewport
    if (watched == ui->m_imageList->viewport() && event->type() == QEvent::Resize) {
        if (m_imgEmptyOverlay)
            m_imgEmptyOverlay->setGeometry(ui->m_imageList->viewport()->rect());
    }
    if (watched == ui->imgLabel && event->type() == QEvent::MouseMove) {
        QMouseEvent *me = static_cast<QMouseEvent *>(event);
        // 把 imgLabel 坐标转成 AiModelSet 父级坐标，调用自身 mouseMoveEvent
        QPoint parentPos = ui->imgLabel->mapToParent(me->pos());
        QMouseEvent newEvent(QEvent::MouseMove, parentPos, me->globalPos(),
                              me->button(), me->buttons(), me->modifiers());
        mouseMoveEvent(&newEvent);
    }
    return QWidget::eventFilter(watched, event);
}

void AiModelSet::paintEvent(QPaintEvent *event)
{
    QWidget::paintEvent(event); // 必须调用父类方法，确保图片正常显示

    // ⭐ 辅助 lambda：在 painter 上只涂 ROI 区域内的前景像素（半透红 mask）
    auto tintFgPixels = [&](QPainter& painter, const QRect& roiRect) {
        if (m_fgMaskQImageCached.isNull()) return;

        QRect roi = roiRect.intersected(QRect(0, 0, m_fgMaskQImageCached.width(),
                                                    m_fgMaskQImageCached.height()));
        if (roi.width() <= 0 || roi.height() <= 0) return;

        QImage roiMask = m_fgMaskQImageCached.copy(roi);  // Format_Grayscale8
        int fgCnt = 0;
        for (int y = 0; y < roi.height(); y++) {
            const uchar* s = roiMask.scanLine(y);
            for (int x = 0; x < roi.width(); x++)
                if (s[x] > 0) fgCnt++;
        }
        if (fgCnt == 0) return;

        // 生成带 alpha 的红色 tint 图
        QImage tintImg(roi.width(), roi.height(), QImage::Format_ARGB32);
        tintImg.fill(Qt::transparent);

        for (int y = 0; y < roi.height(); y++) {
            const uchar* src = roiMask.scanLine(y);
            QRgb* dst = (QRgb*)tintImg.scanLine(y);
            for (int x = 0; x < roi.width(); x++) {
                int alpha = src[x] * 150 / 255;  // 0→0, 255→150（红色更明显）
                dst[x] = qRgba(255, 0, 0, alpha);
            }
        }
        painter.drawImage(roi.x(), roi.y(), tintImg);
    };

    QPixmap tmpPixmap = m_currentPixmap.copy(); // 复制原图
    bool needUpdatePixmap = false;

    // ═══ 仿真vs标注对比模式 ═══
    if (m_vsAnnoMode) {
        // 对比 pred txt 和人工标注，错标的标注框画虚线 + 外面贴一个 AI 预测类别的小色块
        QPainter painter(&tmpPixmap);
        painter.setRenderHint(QPainter::Antialiasing);

        // 没 pred → 什么都不画
        QVector<ObjInfo> predObjs;
        loadEmulateResultFromFile(m_currentImagePath, predObjs);
        if (!predObjs.isEmpty() && !m_annotations.isEmpty()) {
            // 对每个人工标注，找 IoU 最大的 AI 预测框
            for (const AnnotationData& anno : m_annotations) {
                int annoClsId = anno.classId;
                // 遍历找匹配
                int bestIdx = -1;
                double bestIoU = 0.0;
                for (int p = 0; p < predObjs.size(); p++) {
                    const ObjInfo& pred = predObjs[p];
                    QRect predRect(pred.x_, pred.y_, pred.w_, pred.h_);
                    double iou = calcIoU(anno.rect, predRect);
                    if (iou > bestIoU) { bestIoU = iou; bestIdx = p; }
                }
                // 找到匹配且 cls_id 不同 → 错标
                if (bestIdx >= 0 && bestIoU > 0.3 && predObjs[bestIdx].cls_id_ != annoClsId) {
                    // 画虚线标注框（颜色 = 标注类别的颜色）
                    QColor annoColor = getClassColorTable().value(annoClsId, QColor(255, 0, 0));
                    QPen dashPen(annoColor, 2, Qt::DashLine);
                    painter.setPen(dashPen);
                    painter.setBrush(Qt::NoBrush);
                    painter.drawRect(anno.rect);

                    // AI 预测类别的小色块（直接放在标注框中心）
                    QColor predColor = getClassColorTable().value(predObjs[bestIdx].cls_id_, QColor(255, 0, 0));
                    const int sq = 16;
                    int sqX = anno.rect.center().x() - sq / 2;
                    int sqY = anno.rect.center().y() - sq / 2;
                    painter.fillRect(sqX, sqY, sq, sq, predColor);
                }
            }
            needUpdatePixmap = true;
        }
    } else if (m_emulating) {
        // ═══ 仿真模式：只画仿真框，跳过人工标注和前景框 ═══
        if (!m_emulateObjInfos.isEmpty()) {
            QPainter painter(&tmpPixmap);
            painter.setRenderHint(QPainter::Antialiasing);

            // 提前读面积阈值（避免每个循环重复 fromText）
            int areaThresh = 50;
            if (m_show_fg_pixel_count) {
                bool ok = true;
                int t = ui->m_areaThresholdlineEdit->text().toInt(&ok);
                if (ok && t > 0) areaThresh = t;
            }

            for (int oi = 0; oi < m_emulateObjInfos.size(); ++oi) {
                const ObjInfo& obj = m_emulateObjInfos[oi];
                QColor color = getClassColorTable().value(obj.cls_id_, QColor(255, 0, 0));

                // ⭐ 面积过滤粗细：前景像素数 ≥ 阈值 → 粗框(5)，否则 → 细框(2)
                int penWidth = 3;
                if (m_show_fg_pixel_count && oi < m_emulate_pixel_counts.size()) {
                    penWidth = (m_emulate_pixel_counts[oi] >= areaThresh) ? 5 : 2;
                }

                QPen pen(color, penWidth, Qt::SolidLine);
                painter.setPen(pen);
                QRect r(obj.x_, obj.y_, obj.w_, obj.h_);
                painter.drawRect(r);

                // ⭐ 像素面积过滤：满足条件的框内前景像素区域填半透红色
                if (m_show_fg_pixel_count && oi < m_emulate_pixel_counts.size()
                    && m_emulate_pixel_counts[oi] >= areaThresh) {
                    tintFgPixels(painter, r);
                }
            }
            needUpdatePixmap = true;
        }
    } else {
        // ═══ 非仿真模式：原来的绘制逻辑 ═══

        // 1. 绘制正在创建的临时标注（拖拽过程中）
        if (m_isDrawing && !tmpPixmap.isNull()) {
            QPainter painter(&tmpPixmap);
            painter.setRenderHint(QPainter::Antialiasing);
            QRect drawRect = getNormalizedRect(m_drawStartPos, m_drawEndPos);
            QPen pen(getAnnotColorByType(m_currentAnnotType), 2, Qt::DashLine);
            painter.setPen(pen);
            painter.drawRect(drawRect);
            painter.setPen(Qt::black);
            painter.drawText(drawRect.topLeft() + QPoint(5, 15), tr("绘制中..."));
            needUpdatePixmap = true;
        }

        // 2. 绘制所有标注（选中的先跳过，最后单独画选中态）
        if (!tmpPixmap.isNull() && !m_annotations.isEmpty()) {
            QPainter painter(&tmpPixmap);
            painter.setRenderHint(QPainter::Antialiasing);
            
            // 提前读面积阈值
            int areaThresh = 50;
            if (m_show_fg_pixel_count) {
                bool ok = true;
                int t = ui->m_areaThresholdlineEdit->text().toInt(&ok);
                if (ok && t > 0) areaThresh = t;
            }

            for (int i = 0; i < m_annotations.size(); ++i) {
                if (i == m_selectedAnnotIndex) continue;
                const AnnotationData& annot = m_annotations[i];

                // ⭐ 面积过滤粗细：开过滤时按像素数区分
                int penWidth = 2;
                if (m_show_fg_pixel_count && i < m_annot_pixel_counts.size()) {
                    penWidth = (m_annot_pixel_counts[i] >= areaThresh) ? 3 : 1;
                }
                QPen pen(getAnnotColorByType(annot.type), penWidth, Qt::DashLine);
                painter.setPen(pen);
                painter.drawRect(annot.rect);

                // ⭐ 像素面积过滤：满足条件的框内前景像素区域填半透红色
                if (m_show_fg_pixel_count && i < m_annot_pixel_counts.size()
                    && m_annot_pixel_counts[i] >= areaThresh) {
                    tintFgPixels(painter, annot.rect);
                }
            }
            needUpdatePixmap = true;
        }

        // 3. 选中框：实线 + 加粗（选中态视觉优先），也加红色像素数字
        if (m_selectedAnnotIndex >= 0 && m_selectedAnnotIndex < m_annotations.size()) {
            const AnnotationData& annot = m_annotations[m_selectedAnnotIndex];
            QPainter painter(&tmpPixmap);
            painter.setRenderHint(QPainter::Antialiasing);
            QPen pen(getAnnotColorByType(annot.type), 5, Qt::SolidLine);
            painter.setPen(pen);
            painter.drawRect(annot.rect);

            // ⭐ 像素面积过滤：选中框满足条件也填半透红色
            int areaThresh = 50;
            if (m_show_fg_pixel_count) {
                bool ok = true;
                int t = ui->m_areaThresholdlineEdit->text().toInt(&ok);
                if (ok && t > 0) areaThresh = t;
            }
            if (m_show_fg_pixel_count && m_selectedAnnotIndex < m_annot_pixel_counts.size()
                && m_annot_pixel_counts[m_selectedAnnotIndex] >= areaThresh) {
                tintFgPixels(painter, annot.rect);
            }
            needUpdatePixmap = true;
        }

        // 4. 前景框（默认黑虚线，开面积过滤后按像素数区分粗细）
        if (m_show_fg_rects && !m_fg_rects.isEmpty()) {
            QPainter painter(&tmpPixmap);
            painter.setRenderHint(QPainter::Antialiasing);

            int areaThresh = 50;
            if (m_show_fg_pixel_count) {
                bool ok = true;
                int t = ui->m_areaThresholdlineEdit->text().toInt(&ok);
                if (ok && t > 0) areaThresh = t;
            }

            for (int i = 0; i < m_fg_rects.size(); ++i) {
                const QRect &rc = m_fg_rects[i];
                bool overlapped = false;
                for (const AnnotationData& a : m_annotations) {
                    if (a.rect.intersects(rc)) { overlapped = true; break; }
                }
                if (overlapped) continue;

                // ⭐ 面积过滤粗细：前景像素数 ≥ 阈值 → 粗框(3)，否则 → 细框(1)
                int penWidth = 2;
                if (m_show_fg_pixel_count && i < m_fg_pixel_counts.size()) {
                    penWidth = (m_fg_pixel_counts[i] >= areaThresh) ? 3 : 1;
                }
                QPen pen(Qt::black, penWidth, Qt::DashLine);
                painter.setPen(pen);
                painter.drawRect(rc);

                // ⭐ 像素面积过滤：满足条件的前景框内前景像素区域填半透红色
                if (m_show_fg_pixel_count && i < m_fg_pixel_counts.size()
                    && m_fg_pixel_counts[i] >= areaThresh) {
                    tintFgPixels(painter, rc);
                }
            }
            needUpdatePixmap = true;
        }
    }

    if (needUpdatePixmap) {
        showPixmapScaled(tmpPixmap);   // 等比缩放显示，整张图完整可见
    }
}


// ⭐ 统一设置 imgLabel 训练集绿框（QSS border，比 QPainter 画在主窗口更可靠）
void AiModelSet::updateImgLabelBorder()
{
    if (!m_currentImagePath.isEmpty()
        && m_train_lists.contains(m_currentImagePath))
    {
        
        ui->imgLabel->setStyleSheet(
            "QLabel { border: 3px solid rgb(0, 220, 0); background: transparent; }"
        );
    } else {
        ui->imgLabel->setStyleSheet("QLabel { border: none; }");
    }
}






// classIdFromAnnotType / annotTypeFromClassId 已改为 .h 内联的 classIdFromAnnotType / annotTypeFromClassId

void AiModelSet::getFgRects()
{
    FLOW("getFgRects 入口");
    if (ui->imgLabel->pixmap() == nullptr || ui->imgLabel->pixmap()->isNull()) {
        LOG_WARN_STM("⚠️ getFgRects: 没有图片，跳过");
        return;
    }

    // 从 UI 读取阈值（默认值参照 Python label_page.py 的 _extract_edges）
    bool ok1 = true, ok2 = true;
    int areaThresh = ui->m_areaThresholdlineEdit->text().toInt(&ok1);
    int colorDiffThresh = ui->m_colorDiffThresholdlineEdit->text().toInt(&ok2);
    if (!ok1 || areaThresh <= 0) areaThresh = 50;     // UI 默认 50（像素面积）
    if (!ok2 || colorDiffThresh <= 0) colorDiffThresh = 30;  // Python 默认 30（色差）
    FLOW("getFgRects 阈值 areaThresh=" << areaThresh << "colorDiffThresh=" << colorDiffThresh);

    QImage image = m_currentPixmap.toImage();  // ✅ 必须用原图，不能用 imgLabel 上已画框的合成图

    // QImage(RGB) → cv::Mat(BGR)，OpenCV 默认 BGR
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
    image = image.convertToFormat(QImage::Format_BGR888);
    cv::Mat img(image.height(), image.width(), CV_8UC3,
                image.bits(), image.bytesPerLine());
    img = img.clone();
#else
    image = image.convertToFormat(QImage::Format_RGB888);
    cv::Mat img(image.height(), image.width(), CV_8UC3,
                image.bits(), image.bytesPerLine());
    img = img.clone();
    cv::cvtColor(img, img, cv::COLOR_RGB2BGR);
#endif
    FLOW("getFgRects 转 Mat后");


    // ═══ 核心：absdiff 背景均值方案（和 Python label_page.py 一致） ═══
    cv::Mat processMat;
    if (m_hasBgMean) {
        cv::Mat bgMat(img.size(), img.type(),
                      cv::Scalar(m_bgMeanBGR[0], m_bgMeanBGR[1], m_bgMeanBGR[2]));
        cv::Mat diff;
        cv::absdiff(img, bgMat, diff);
        cv::Mat diffGray;
        cv::cvtColor(diff, diffGray, cv::COLOR_BGR2GRAY);

        cv::Mat fgMask;
        cv::threshold(diffGray, fgMask, colorDiffThresh, 255, cv::THRESH_BINARY);

        cv::Mat kernel3x3 = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(3, 3));
        cv::morphologyEx(fgMask, processMat, cv::MORPH_CLOSE, kernel3x3);
        FLOW("getFgRects absdiff→threshold→close后");
    } else {
        // 没有 bg 均值 → 直接用灰度图（回退）
        cv::cvtColor(img, processMat, cv::COLOR_BGR2GRAY);
        LOG_DEBUG_STM("[getFgRects] m_hasBgMean=false，使用纯灰度回退");
    }

    // Canny 边缘提取（参数和 Python 一致：50, 150）
    cv::Mat edges;
    cv::Canny(processMat, edges, 50, 150);
    FLOW("getFgRects Canny后");

    // 膨胀连接断裂边缘（kernel 2x2，和 Python 一致）
    cv::Mat kernel2x2 = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(2, 2));
    cv::dilate(edges, edges, kernel2x2, cv::Point(-1, -1), 1);
    FLOW("getFgRects dilate后");

    // findContours（RETR_EXTERNAL 只取最外层，CHAIN_APPROX_SIMPLE）
    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(edges, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
    FLOW("getFgRects findContours后 数量=" << contours.size());

    // 筛选轮廓：像素面积 >= areaThresh
    m_fg_rects.clear();
    LOG_DEBUG_STM("\n═══════════════ [getFgRects] 筛选前所有轮廓 ═══════════════");
    LOG_DEBUG_STM("总轮廓数=" << contours.size() << " 面积阈值=" << areaThresh << " 图像尺寸=" << img.cols << "x" << img.rows);
    int idx = 0;
    for (const auto& cnt : contours) {
        cv::Rect r = cv::boundingRect(cnt);
        int area = r.width * r.height;
        QString reason;
        bool passed = area >= areaThresh;
        if (passed) {
            // 左边缘细长竖条过滤：x<2 且 h≈图像高度 且 w<4 → 黑边
            if (r.x < 2 && r.height >= img.rows - 2 && r.width < 4) {
                passed = false;
                reason = "SKIP:左边缘竖条";
            }
        } else {
            reason = "SKIP:面积";
        }
        LOG_DEBUG_STM(QString("  [%1] x=%2 y=%3 w=%4 h=%5 area=%6  %7") .arg(idx++).arg(r.x).arg(r.y).arg(r.width).arg(r.height).arg(area) .arg(passed ? "PASS" : reason));
        if (passed) m_fg_rects.append(QRect(r.x, r.y, r.width, r.height));
    }
    LOG_DEBUG_STM("─────────────── 筛选后保留" << m_fg_rects.size() << "个 ───────────────");
    for (int i = 0; i < m_fg_rects.size(); i++) {
        const QRect& r = m_fg_rects[i];
        LOG_DEBUG_STM(QString("  [%1] x=%2 y=%3 w=%4 h=%5  area=%6  center=(%7,%8)  right=%9  bottom=%10") .arg(i).arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height()) .arg(r.width() * r.height()) .arg(r.center().x()).arg(r.center().y()) .arg(r.right()).arg(r.bottom()));
    }

    // 去重嵌套框：大框包含小框时仅保留大框（和 Python _remove_nested_bboxes 一致）
    removeNestedBoxes(m_fg_rects);
    FLOW("getFgRects 去重后 数量=" << m_fg_rects.size());

    LOG_DEBUG_STM("\n═══════════════ [getFgRects] 去重后最终前景框 ═══════════════");
    LOG_DEBUG_STM("最终框数量=" << m_fg_rects.size());
    for (int i = 0; i < m_fg_rects.size(); i++) {
        const QRect& r = m_fg_rects[i];
        LOG_DEBUG_STM(QString("  [%1] x=%2 y=%3 w=%4 h=%5  area=%6  center=(%7,%8)  right=%9  bottom=%10") .arg(i).arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height()) .arg(r.width() * r.height()) .arg(r.center().x()).arg(r.center().y()) .arg(r.right()).arg(r.bottom()));
    }
    LOG_DEBUG_STM("══════════════════════════════════════════════════════════════════\n");
}

// ═══ removeNestedBoxes：移除被大框完全包含的小框，仅保留最外层框 ═══
// 对应 Python label_page.py 的 _remove_nested_bboxes()
void AiModelSet::removeNestedBoxes(QVector<QRect>& rects)
{
    if (rects.size() < 2) return;

    // 按面积降序排列，大框优先
    std::sort(rects.begin(), rects.end(), [](const QRect& a, const QRect& b) {
        return a.width() * a.height() > b.width() * b.height();
    });

    QVector<QRect> kept;
    for (const QRect& candidate : rects) {
        bool nested = false;
        for (const QRect& outer : kept) {
            // 检查 candidate 是否被 outer 完全包含
            if (outer.x() <= candidate.x() &&
                outer.y() <= candidate.y() &&
                outer.right()  >= candidate.right() &&
                outer.bottom() >= candidate.bottom()) {
                nested = true;
                break;
            }
        }
        if (!nested) kept.append(candidate);
    }
    rects = kept;
}


void AiModelSet::addTrainListPushButtonPressed(){
    // 空值校验：未加载图片时不添加
    if (m_currentImagePath.isEmpty()) {
        showTip(tr("请先加载图片"), true);
        return;
    }
    // 去重：已在训练集则跳过
    if (m_train_lists.contains(m_currentImagePath)) {
        return;
    }
    m_train_lists.append(m_currentImagePath);
    // ⭐ 刷新缩略图 + 更新大图 QSS 绿框
    refreshThumbnails();
    updateImgLabelBorder();
    updateClassAnnotCounts();  // ⭐ 加入训练集后刷新全局类别计数
}

void AiModelSet::delTrainListPushButtonPressed(){
    //从m_train_lists中删除m_currentImagePath
    m_train_lists.removeAll(m_currentImagePath);
    // ⭐ 刷新缩略图 + 更新大图 QSS 绿框
    refreshThumbnails();
    updateImgLabelBorder();
    updateClassAnnotCounts();  // ⭐ 移出训练集后刷新全局类别计数
}

// ⭐ 全部删除：清空训练集，所有绿框消失
void AiModelSet::delTrainListAllPushButtonPressed()
{
    if (m_train_lists.isEmpty()) {
        showTip(tr("训练集已为空"), true);
        return;
    }
    int n = m_train_lists.size();
    m_train_lists.clear();
    m_train_lists.squeeze();
    refreshThumbnails();     // 缩略图四周绿框消失
    updateImgLabelBorder();  // 大图绿框消失
    updateClassAnnotCounts();  // ⭐ 清空训练集后刷新全局类别计数
    showTip(tr("已从训练集移除 %1 张图片").arg(n));
}

// ⭐ 一键添加所有「有标注文件」的图片到训练集（自动去重）
void AiModelSet::addAllLabeledTrainListPushButtonPressed()
{
    if (m_allImagePaths.isEmpty()) {
        showTip(tr("请先导入图片"), true);
        return;
    }

    int added = 0;
    int skipped = 0;
    for (const QString& imgPath : m_allImagePaths) {
        QFileInfo fi(imgPath);
        QString txtPath = fi.absolutePath() + "/" + fi.completeBaseName() + ".txt";
        QFile txtFile(txtPath);

        // 标注文件存在且非空
        if (!txtFile.exists()) { skipped++; continue; }
        if (txtFile.size() == 0) { skipped++; continue; }

        // 去重：已在训练集则跳过
        if (m_train_lists.contains(imgPath)) { skipped++; continue; }

        m_train_lists.append(imgPath);
        added++;
    }

    refreshThumbnails();
    updateImgLabelBorder();
    updateClassAnnotCounts();  // ⭐ 批量加入后刷新全局类别计数

    showTip(
        tr("批量添加完成：新增 %1 张，跳过 %2 张")
            .arg(added).arg(skipped)
    );
}

// ⭐ 刷新当前页所有缩略图的绿框（训练集状态变更后调用）
void AiModelSet::refreshThumbnails()
{
    if (!ui || !ui->m_imageList) return;

    int thumbW = ui->m_imageList->iconSize().width();
    int thumbH = ui->m_imageList->iconSize().height();
    if (thumbW <= 0) thumbW = 150;
    if (thumbH <= 0) thumbH = 120;

    for (int i = 0; i < ui->m_imageList->count(); ++i) {
        QListWidgetItem* item = ui->m_imageList->item(i);
        if (!item) continue;
        QString imagePath = item->data(Qt::UserRole).toString();
        if (imagePath.isEmpty()) continue;

        QImageReader reader(imagePath);
        reader.setScaledSize(QSize(thumbW, thumbH));
        QImage thumb = reader.read();
        if (thumb.isNull()) continue;

        // 训练集 → 画 4px 绿框；非训练集 → 纯缩略图
        if (m_train_lists.contains(imagePath)) {
            QPainter p(&thumb);
            QPen pen(Qt::green, 4);
            p.setPen(pen);
            p.drawRect(thumb.rect().adjusted(2, 2, -2, -2));
            p.end();
        }
        item->setIcon(QIcon(QPixmap::fromImage(thumb)));
    }
}


AiModelSet::~AiModelSet()
{
    cleanupScanThread();

    // 清理 SFTP 线程与 worker（worker 无 parent，需手动释放）
    if (m_sftpThread && m_sftpThread->isRunning()) {
        m_sftpThread->quit();
        m_sftpThread->wait(3000);
    }
    if (m_sftpWorker) {
        // 确保 worker 回到主线程再删除，避免跨线程 delete
        if (m_sftpWorker->thread() != QThread::currentThread()) {
            m_sftpWorker->moveToThread(QThread::currentThread());
        }
        delete m_sftpWorker;
        m_sftpWorker = nullptr;
    }
    if (m_sftpThread) {
        delete m_sftpThread;
        m_sftpThread = nullptr;
    }

    FLOW("import cleanup后");
    delete ui;
}

void AiModelSet::cleanupScanThread()
{
    if (!m_scanThread) return;
    // 不 wait：绝不阻塞 UI 线程（否则第二次点导入 QFileDialog 都弹不出来）
    m_scanThread->requestInterruption();
    m_scanThread->quit();
    m_scanThread->deleteLater();
    m_scanWorker->deleteLater();
    m_scanWorker = nullptr;
    m_scanThread = nullptr;
}

void AiModelSet::updateWidget(){
    updateCategoryChenkBox();
}

void AiModelSet::updateCategoryChenkBox(){
    // ⭐ 没加载模型时 modelCategoryNum==0 → 跳过（setupClassCheckBoxes 里有 count<=0 guard）
    setupClassCheckBoxes(modelCategoryNum, m_classNames);
    m_currentAnnotType = AnnotationType::TYPE_NONE;
}

void AiModelSet::onSetBackBtnClicked(){
    emit backToHomePageSig();
}

// ── 模型加载：弹出 QDialog，列出 LOCAL_MODEL_PATH 下所有 .bin 文件，按时间倒序 ──────
void AiModelSet::onModelSelPushButtonClicked()
{
    // 预加载路径（优先编译宏，否则默认 LOCAL_MODEL_PATH）

    QString dirPath = ai_helper::GetModelRootPath();

    qDebug() << "[MODEL] dirPath=" << dirPath
             << "exists=" << QDir(dirPath).exists();

    // 目录不存在则自动创建
    QDir dir(dirPath);
    if (!dir.exists()) {
        dir.mkpath(dirPath);
    }

    QDialog dlg(this);
    dlg.setWindowTitle(tr("加载模型"));
    dlg.setWindowModality(Qt::ApplicationModal);
    dlg.resize(700, 400);
    dlg.setMinimumWidth(600);

    // 深色配色，与整机界面风格保持一致，并放大字体
    dlg.setStyleSheet(
        "QDialog { background:#0c161c; }"
        "QLabel { color:#cfe3ea; font-size:18px; }"
        "QListWidget { background:#0a141a; border:1px solid #16303b; border-radius:4px;"
        "  color:#cfe3ea; font-size:20px; outline:none; }"
        "QListWidget::item { padding:10px 12px; }"
        "QListWidget::item:hover { background:#0f2a34; }"
        "QListWidget::item:selected { background:#123a47; color:#22d3ee; }"
        "QPushButton { background:#0d1a21; border:1px solid #1e3a4a; color:#cfe3ea;"
        "  padding:8px 22px; border-radius:4px; font-size:18px; }"
        "QPushButton:hover { border-color:#155e6b; color:#22d3ee; }"
        "QPushButton:pressed { background:#0a141a; }");

    QVBoxLayout *mainLayout = new QVBoxLayout(&dlg);

    // 不显示模型目录路径（用户不需要看见）

    QListWidget *listWidget = new QListWidget(&dlg);
    listWidget->setSelectionMode(QAbstractItemView::SingleSelection);
    mainLayout->addWidget(listWidget, 1);

    // 扫描 .bin 文件 + 手动按修改时间倒序（最新在前）
    QStringList filters; filters << "*.bin";
    QFileInfoList files = dir.entryInfoList(filters, QDir::Files);
    std::sort(files.begin(), files.end(), [](const QFileInfo& a, const QFileInfo& b) {
        return a.lastModified() > b.lastModified();  // 时间大（新）的排前面
    });

    // 填充列表 + 存 .bin 名（去掉后缀）
    QStringList binNames;
    for (const auto &fi : files) {
        binNames.append(fi.completeBaseName());
        auto *item = new QListWidgetItem(fi.completeBaseName(), listWidget);
        item->setData(Qt::UserRole, fi.filePath());   // 存完整路径
        item->setToolTip(QString("%1  |  %2").arg(fi.filePath())
                         .arg(fi.lastModified().toString("yyyy-MM-dd HH:mm:ss")));
    }

    if (binNames.isEmpty()) {
        new QListWidgetItem(tr("(该目录下没有 .bin 模型文件)"), listWidget);
    } else {
        // 默认选中第一个模型
        listWidget->setCurrentRow(0);
    }

    // 底部按钮：[模型删除] [模型导出] [模型导入]  stretch  [确定] [取消]
    QHBoxLayout *btnRow = new QHBoxLayout();
    QPushButton *delModelBtn   = new QPushButton(tr("模型删除"), &dlg);
    QPushButton *exportModelBtn = new QPushButton(tr("模型导出"), &dlg);
    QPushButton *importModelBtn = new QPushButton(tr("模型导入"), &dlg);
    btnRow->addWidget(delModelBtn);
    btnRow->addWidget(exportModelBtn);
    btnRow->addWidget(importModelBtn);
    btnRow->addStretch(1);
    QPushButton *okBtn = new QPushButton(tr("确定"), &dlg);
    QPushButton *cancelBtn = new QPushButton(tr("取消"), &dlg);
    btnRow->addWidget(okBtn);
    btnRow->addWidget(cancelBtn);
    mainLayout->addLayout(btnRow);

    auto currentBinPath = [&]() -> QString {
        QListWidgetItem *it = listWidget->currentItem();
        if (!it) return {};
        // 过滤掉列表里的占位符
        if (!binNames.contains(it->text())) return {};
        return it->data(Qt::UserRole).toString();
    };
    auto currentBinName = [&]() -> QString {
        QListWidgetItem *it = listWidget->currentItem();
        if (!it) return {};
        return it->text();  // 无后缀
    };
    auto refreshList = [&]() {
        listWidget->clear();
        QStringList filters; filters << "*.bin";
        QFileInfoList files = dir.entryInfoList(filters, QDir::Files);
        std::sort(files.begin(), files.end(), [](const QFileInfo& a, const QFileInfo& b) {
            return a.lastModified() > b.lastModified();
        });
        binNames.clear();
        for (const auto &fi : files) {
            binNames.append(fi.completeBaseName());
            auto *item = new QListWidgetItem(fi.completeBaseName(), listWidget);
            item->setData(Qt::UserRole, fi.filePath());
        }
        if (binNames.isEmpty())
            new QListWidgetItem(tr("(该目录下没有 .bin 模型文件)"), listWidget);
        else
            listWidget->setCurrentRow(0);
    };

    // ── 模型删除 ──
    connect(delModelBtn, &QPushButton::clicked, &dlg, [&]() {
        QString binPath = currentBinPath();
        if (binPath.isEmpty()) {
            QMessageBox::warning(&dlg, tr("提示"), tr("请先选择一个模型"));
            return;
        }
        QString baseName = currentBinName();
        if (QMessageBox::question(&dlg, tr("删除模型"),
                tr("确定删除模型 %1 吗？\n将同时删除 .bin 和 .json 文件，此操作不可恢复！").arg(baseName),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        QString jsonPath = binPath; jsonPath.chop(4); jsonPath += ".json";
        bool binOk  = QFile::remove(binPath);
        bool jsonOk = QFile::remove(jsonPath);

        // 删除数据库记录（ModelInfo + ModelClsParam）
        bool dbOk = true;
        if (!SQLiteMgr::Instance().DelModelClsParam(baseName)) {
            LOG_WARN_STM("[模型删除] DelModelClsParam 失败：" << baseName);
            dbOk = false;
        }
        if (!SQLiteMgr::Instance().DelModelInfo(baseName)) {
            LOG_WARN_STM("[模型删除] DelModelInfo 失败：" << baseName);
            dbOk = false;
        }

        if (binOk || jsonOk || dbOk) {
            QStringList parts;
            if (binOk) parts << binPath;      else parts << tr("(bin 删除失败)");
            if (jsonOk) parts << jsonPath;     else parts << tr("(json 不存在)");
            if (dbOk)   parts << tr("(数据库已清除)"); else parts << tr("(数据库清除失败)");
            QMessageBox::information(&dlg, tr("提示"), tr("已删除: %1\n%2")
                .arg(baseName).arg(parts.join("\n")));
            // 如果删的是当前正在用的模型 → 清空 modelNameLabel
            if (ui->modelNameLabel->text() == baseName) {
                ui->modelNameLabel->clear();
                modelCategoryNum = 0;
                m_classNames.clear();
                setupClassCheckBoxes(0);
            }
            refreshList();
        } else {
            QMessageBox::warning(&dlg, tr("删除失败"), tr("无法删除模型文件"));
        }
    });

    // ── 模型导出（bin + json → /udisk/<baseName>/） ──
    connect(exportModelBtn, &QPushButton::clicked, &dlg, [&]() {
        QString binPath = currentBinPath();
        if (binPath.isEmpty()) {
            QMessageBox::warning(&dlg, tr("提示"), tr("请先选择一个模型"));
            return;
        }
        QString baseName = currentBinName();
        QString jsonPath = binPath; jsonPath.chop(4); jsonPath += ".json";
        if (!QFile::exists(jsonPath)) {
            if (QMessageBox::question(&dlg, tr("提示"),
                    tr("模型 %1 缺少 .json 文件，是否仍要导出 .bin？").arg(baseName),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
                return;
        }
        // 禁用所有按钮（导出期间不让动）
        QList<QPushButton*> allBtns = dlg.findChildren<QPushButton*>();
        for (auto *b : allBtns) b->setEnabled(false);

        showTip(tr("检测U盘..."));
        if (!myFlow.mountUdisk()) {
            for (auto *b : allBtns) b->setEnabled(true);
            QMessageBox::warning(&dlg, tr("提示"), tr("未检测到U盘！\n请插上U盘后再试。"));
            return;
        }
        QDir().mkpath(QString("/udisk") + "/" + baseName);

        showTip(tr("正在拷贝 %1.bin ...").arg(baseName));
        QApplication::processEvents();

        QFile::remove(QString("/udisk/%1/%1.bin").arg(baseName));
        bool b1 = QFile::copy(binPath, QString("/udisk/%1/%1.bin").arg(baseName));
        bool b2 = true;
        if (b1 && QFile::exists(jsonPath)) {
            showTip(tr("正在拷贝 %1.json ...").arg(baseName));
            QApplication::processEvents();
            QFile::remove(QString("/udisk/%1/%1.json").arg(baseName));
            b2 = QFile::copy(jsonPath, QString("/udisk/%1/%1.json").arg(baseName));
        }

        for (auto *b : allBtns) b->setEnabled(true);
        if (b1) {
            showTip(tr("模型导出完成"));
            QMessageBox::information(&dlg, tr("提示"),
                tr("导出完成！\n已拷贝到 /udisk/%1/").arg(baseName));
        } else {
            showTip(tr("模型导出失败"), true);
            QMessageBox::warning(&dlg, tr("导出失败"), tr("U盘写入失败"));
        }
    });

    // ── 模型导入（从 /udisk 选 .bin → 拷到 userdata/model/） ──
    connect(importModelBtn, &QPushButton::clicked, &dlg, [&]() {
        showTip(tr("检测U盘..."));
        if (!myFlow.mountUdisk()) {
            QMessageBox::warning(&dlg, tr("提示"), tr("未检测到U盘！\n请插上U盘后再试。"));
            return;
        }
        // 列出 /udisk 下所有 .bin 文件（递归搜子目录）
        QStringList binList;
        QDirIterator it(QString("/udisk"), QStringList{"*.bin"}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) { binList.append(it.next()); }
        if (binList.isEmpty()) {
            QMessageBox::information(&dlg, tr("提示"), tr("U 盘里没有 .bin 模型文件"));
            return;
        }
        // 弹选择框
        QDialog impDlg(&dlg);
        impDlg.setWindowTitle(tr("从U盘导入模型"));
        impDlg.resize(500, 350);
        auto *iv = new QVBoxLayout(&impDlg);
        auto *ilist = new QListWidget(&impDlg);
        ilist->setSelectionMode(QAbstractItemView::SingleSelection);
        for (const auto &p : binList) {
            auto *item = new QListWidgetItem(p, ilist);
            item->setData(Qt::UserRole, p);
        }
        iv->addWidget(ilist, 1);
        auto *ibtnRow = new QHBoxLayout();
        ibtnRow->addStretch();
        auto *okI = new QPushButton(tr("确定"), &impDlg);
        auto *caI = new QPushButton(tr("取消"), &impDlg);
        ibtnRow->addWidget(okI); ibtnRow->addWidget(caI);
        iv->addLayout(ibtnRow);
        connect(caI, &QPushButton::clicked, &impDlg, &QDialog::reject);
        connect(okI, &QPushButton::clicked, &impDlg, &QDialog::accept);

        DarkTitleBar::apply(&impDlg);

        if (impDlg.exec() == QDialog::Accepted) {
            QListWidgetItem *sel = ilist->currentItem();
            if (!sel) return;
            QString srcBin = sel->data(Qt::UserRole).toString();
            QString base = QFileInfo(srcBin).completeBaseName();
            QString dstBin = dirPath + base + ".bin";
            QString srcJson = srcBin; srcJson.chop(4); srcJson += ".json";
            QString dstJson = dirPath + base + ".json";
            // 冲突保护
            if (QFile::exists(dstBin)) {
                if (QMessageBox::question(&dlg, tr("提示"),
                        tr("本地已存在 %1，是否覆盖？").arg(base + ".bin"),
                        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
                    return;
            }
            QFile::remove(dstBin);
            bool okBin = QFile::copy(srcBin, dstBin);
            bool okJson = true;
            if (QFile::exists(srcJson)) {
                QFile::remove(dstJson);
                okJson = QFile::copy(srcJson, dstJson);
            }
            if (okBin) {
                // ── 写入数据库（ModelInfo + ModelClsParam 列表） ──
                {
                    // 1) 删旧记录（如果已存在）
                    SQLiteMgr::Instance().DelModelInfo(base);
                    SQLiteMgr::Instance().DelModelClsParam(base);

                    // 2) 写 ModelInfo
                    ModelInfo mi;
                    mi.model_id_   = base;
                    mi.model_name_ = base + ".bin";
                    mi.is_apply_   = false;
                    mi.is_upload_  = false;
                    if (!SQLiteMgr::Instance().InsertModelInfo(mi))
                        LOG_WARN_STM("[模型导入] InsertModelInfo 失败：" << base);

                    // 3) 读 .json 解析类别 → 写 ModelClsParam
                    QVector<ModelClsParam> clsParams;
                    QFile jf(dstJson);
                    if (okJson && jf.open(QIODevice::ReadOnly)) {
                        QJsonDocument doc = QJsonDocument::fromJson(jf.readAll());
                        jf.close();
                        if (doc.isObject()) {
                            QJsonArray classes = doc.object().value("class").toArray();
                            for (int ci = 0; ci < classes.size(); ++ci) {
                                QJsonObject cls = classes[ci].toObject();
                                ModelClsParam cp;
                                cp.model_id_       = base;
                                cp.cls_id_         = static_cast<quint8>(ci);
                                cp.cls_name_       = cls.value("name").toString(QString::number(ci));
                                cp.level_          = 0;
                                cp.identify_grp_   = 0;
                                cp.threshold_      = 0;
                                cp.is_apply_       = false;
                                cp.area_model_     = 0;
                                cp.area_threshold_ = 0;
                                clsParams.append(cp);
                            }
                        }
                    }
                    if (!clsParams.isEmpty()) {
                        if (!SQLiteMgr::Instance().InsertModelClsParams(clsParams))
                            LOG_WARN_STM("[模型导入] InsertModelClsParams 失败：model=" << base);
                        else
                            LOG_INFO_STM("[模型导入] 数据库写入：ModelInfo(" << base << ") + "
                                         << clsParams.size() << " 个类别");
                    } else {
                        // 没 json 也写空 ModelClsParam，保证 ModelInfo 能查到
                        ModelClsParam cp;
                        cp.model_id_ = base;
                        cp.cls_id_   = 0;
                        cp.cls_name_ = base;
                        cp.level_    = 0;
                        cp.identify_grp_ = 0;
                        cp.threshold_    = 0;
                        cp.is_apply_     = false;
                        cp.area_model_   = 0;
                        cp.area_threshold_ = 0;
                        SQLiteMgr::Instance().InsertModelClsParam(cp);
                    }
                }

                QMessageBox::information(&dlg, tr("提示"),
                    tr("导入完成：%1\n%2")
                    .arg(dstBin)
                    .arg(okJson ? dstJson : tr("(无 json 文件)")));
                refreshList();
            } else {
                QMessageBox::warning(&dlg, tr("导入失败"), tr("拷贝 .bin 失败"));
            }
        }
    });

    connect(cancelBtn, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(okBtn, &QPushButton::clicked, &dlg, &QDialog::accept);

    DarkTitleBar::apply(&dlg);

    // 执行
    if (dlg.exec() == QDialog::Accepted) {
        QListWidgetItem *item = listWidget->currentItem();
        if (item && !binNames.isEmpty()) {
            modelName = item->text();   // 文件名 (去 .bin)
            ui->modelNameLabel->setText(modelName);

            // 尝试读取同名 .json 解析类别信息
            QString binPath = item->data(Qt::UserRole).toString();
            QString jsonPath = binPath;
            jsonPath.chop(4);  // 去掉 .bin
            jsonPath += ".json";

            bool jsonOk = false;
            QStringList classNames;
            int classCount = 0;

            QFile jsonFile(jsonPath);
            if (jsonFile.open(QIODevice::ReadOnly)) {
                QByteArray data = jsonFile.readAll();
                jsonFile.close();
                QJsonParseError err;
                QJsonDocument doc = QJsonDocument::fromJson(data, &err);
                if (err.error == QJsonParseError::NoError && doc.isObject()) {
                    QJsonArray arr = doc.object().value("class").toArray();
                    classCount = arr.size();
                    // 读 json 里每个 class 的 name 字段（服务器可能填 "1"/"2" 也可能是真实名称）
                    for (int i = 0; i < classCount; ++i) {
                        QString n = arr[i].toObject().value("name").toString();
                        if (n.isEmpty()) n = QString("%1").arg(i);
                        classNames.append(n);
                    }
                    jsonOk = true;
                    LOG_DEBUG_STM("🟡 从 json 读到 class:" << classCount << "names:" << classNames);
                }
            }

            if (jsonOk && classCount > 0) {
                modelCategoryNum = classCount;
                setupClassCheckBoxes(classCount, classNames);
                showTip(tr("加载模型: %1  (%2 类)").arg(modelName).arg(classCount));
            } else {
                // json 读不到，默认 1 类
                modelCategoryNum = 1;
                m_classNames.clear();
                setupClassCheckBoxes(1);
                showTip(tr("加载模型: %1 (json 读取失败, 默认 1 类)").arg(modelName), true);
                LOG_WARN_STM("⚠️ json 读取失败:" << jsonPath);
            }
        }
    }
}

// onOkPushButtonClicked / onModelNameLineEditClicked / onModelsize1/2CheckBoxClicked
// 已删除（modeInfowidget UI 已移除，相关逻辑迁移到 onModelNewPushButtonClicked 的 QDialog）

// 删除导入对话框里当前选中的目录（供“删除”按钮使用）
static void removeDirInFileDialog(QFileDialog *dlg)
{
    if (!dlg) return;

    // 本函数是文件级 static 自由函数（无 this），必须用显式 translate 指定上下文
    const QString sel = dlg->selectedFiles().value(0);
    if (sel.isEmpty() || !QFileInfo(sel).isDir()) {
        QMessageBox::warning(dlg, QCoreApplication::translate("AiModelSet", "提示"),
                             QCoreApplication::translate("AiModelSet", "请先在列表中选择要删除的目录"));
        return;
    }
    // 保护图片根目录，避免误删整个数据目录
    if (QDir(sel) == QDir(ai_helper::GetAcqImgRootPath())) {
        QMessageBox::warning(dlg, QCoreApplication::translate("AiModelSet", "提示"),
                             QCoreApplication::translate("AiModelSet", "不能删除图片根目录：\n%1").arg(sel));
        return;
    }
    if (QMessageBox::question(dlg, QCoreApplication::translate("AiModelSet", "删除目录"),
            QCoreApplication::translate("AiModelSet", "确定删除该目录及其全部内容吗？此操作不可恢复！\n\n%1").arg(sel),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
        return;
    }

    const QFileInfo fi(sel);
    if (QDir(sel).removeRecursively()) {
        LOG_INFO_STM("🗑️ 已删除目录:" << sel);
        dlg->setDirectory(fi.absolutePath());   // 回到父目录并刷新列表
    } else {
        LOG_WARN_STM("⚠️ 删除目录失败:" << sel);
        QMessageBox::warning(dlg, QCoreApplication::translate("AiModelSet", "删除失败"),
                             QCoreApplication::translate("AiModelSet", "无法删除目录：\n%1").arg(sel));
    }
}

// ═══════════════════════════════════════════════════════════
// U盘导出功能：CopyThread + exportDirToUsb
// ═══════════════════════════════════════════════════════════
namespace {
class CopyThread : public QThread {
public:
    CopyThread(const QString &src, const QString &dst, int total)
        : m_src(src), m_dst(dst), m_total(total) {}
    int done() const { return m_done; }
    int total() const { return m_total; }
    bool stopped() const { return m_stopped; }
    QString currentFile() const { return m_current; }
    void stop() { m_stopped = true; }
protected:
    void run() override {
        QDirIterator it(m_src, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            if (m_stopped) break;
            const QString srcFile = it.next();
            QFileInfo fi(srcFile);
            if (!fi.isFile()) continue;
            const QString rel = fi.absoluteFilePath().mid(m_src.length() + 1);
            const QString dstFile = m_dst + "/" + rel;
            m_current = rel;
            QDir().mkpath(QFileInfo(dstFile).absolutePath());
            QFile::remove(dstFile);
            QFile::copy(srcFile, dstFile);
            ++m_done;
        }
    }
private:
    QString m_src, m_dst;
    int m_total, m_done = 0;
    bool m_stopped = false;
    QString m_current;
};
}

bool AiModelSet::exportDirToUsb(const QString &srcDir, QWidget *parent)
{
    QDir src(srcDir);
    if (!src.exists()) {
        QMessageBox::warning(parent, tr("提示"), tr("源目录不存在！"));
        return false;
    }
    showTip(tr("检测U盘..."));
    if (!myFlow.mountUdisk()) {
        QMessageBox::warning(parent, tr("提示"),
            tr("未检测到U盘！\n请插上U盘后再试。"));
        return false;
    }
    QDir udisk(QString("/udisk"));
    if (!udisk.exists()) {
        QMessageBox::warning(parent, tr("提示"), tr("U盘挂载失败（/udisk 不存在）"));
        return false;
    }
    const QString dstDir = QString("/udisk") + "/" + QFileInfo(srcDir).fileName();
    QDir().mkpath(dstDir);
    int total = 0;
    QDirIterator it(srcDir, QDirIterator::Subdirectories);
    while (it.hasNext()) { it.next(); if (QFileInfo(it.filePath()).isFile()) ++total; }
    if (total == 0) {
        QMessageBox::information(parent, tr("提示"), tr("目录为空，无需导出"));
        return true;
    }
    QDialog dlg(parent);
    dlg.setWindowTitle(tr("导出到U盘"));
    dlg.setMinimumWidth(420);
    auto *v = new QVBoxLayout(&dlg);
    auto *bar = new QProgressBar(&dlg);
    bar->setRange(0, total); bar->setValue(0);
    auto *lbl = new QLabel(tr("准备中..."), &dlg);
    auto *cancelBtn = new QPushButton(tr("取消"), &dlg);
    auto *btnRow = new QHBoxLayout();
    btnRow->addStretch(); btnRow->addWidget(cancelBtn);
    v->addWidget(bar); v->addWidget(lbl); v->addLayout(btnRow);
    auto *copyThread = new CopyThread(srcDir, dstDir, total);
    connect(cancelBtn, &QPushButton::clicked, copyThread, &CopyThread::stop);
    connect(cancelBtn, &QPushButton::clicked, &dlg, &QDialog::close);
    copyThread->start();
    QTimer poller;
    connect(&poller, &QTimer::timeout, [&]() {
        bar->setValue(copyThread->done());
        lbl->setText(QString("%1 / %2  %3").arg(copyThread->done()).arg(total).arg(copyThread->currentFile()));
        if (!copyThread->isRunning()) {
            poller.stop();
            if (copyThread->stopped()) {
                QMessageBox::information(parent, tr("提示"), tr("已取消"));
            } else {
                QMessageBox::information(parent, tr("提示"),
                    tr("导出完成！\n已拷贝到 %1").arg(dstDir));
            }
            copyThread->deleteLater();
            dlg.accept();
        }
    });
    poller.start(50);
    DarkTitleBar::apply(&dlg);
    dlg.exec();
    if (copyThread->isRunning()) { copyThread->stop(); copyThread->wait(); copyThread->deleteLater(); }
    return true;
}

void AiModelSet::onImportImgPushButtonClicked(){
    FLOW("import 入口");
    FLOW("import 弹框前");
    // 确保初始目录存在（否则 QFileDialog 会 fallback 到程序工作目录）
    const QString initDir = ai_helper::GetAcqImgRootPath();
    QDir().mkpath(initDir);
    qDebug() << "[IMPORT] GetAcqImgRootPath=" << initDir
             << "exists=" << QDir(initDir).exists()
             << "AA_DontUseNativeDialogs="
             << QCoreApplication::testAttribute(Qt::AA_DontUseNativeDialogs);

    QFileDialog dlg(this, tr("选择图片文件夹"), initDir);
    dlg.setFileMode(QFileDialog::Directory);
    dlg.setOption(QFileDialog::ShowDirsOnly, true);
    dlg.setOption(QFileDialog::DontResolveSymlinks, true);
    // 板卡上 GTK3 原生对话框无 transient parent 会卡死，必须走 Qt 自绘对话框
    dlg.setOption(QFileDialog::DontUseNativeDialog, true);
    // 默认打开 GetAcqImgRootPath()（部分平台会忽略构造参数，这里再显式设置一次）
    dlg.setDirectory(initDir);

    // 深色配色 + 放大字体，与整机界面风格一致
    dlg.setStyleSheet(
        "QFileDialog { background:#0c161c; color:#cfe3ea; font-size:18px; }"
        "QFileDialog QLabel { color:#cfe3ea; font-size:18px; }"
        "QFileDialog QTreeView, QFileDialog QListView { background:#0a141a; color:#cfe3ea;"
        "  border:1px solid #16303b; font-size:18px; outline:none;"
        "  selection-background-color:#123a47; selection-color:#22d3ee; }"
        "QFileDialog QTreeView::item, QFileDialog QListView::item { padding:6px; }"
        "QFileDialog QHeaderView::section { background:#0d1a21; color:#8fb0bf; border:none;"
        "  border-right:1px solid #16303b; border-bottom:1px solid #16303b;"
        "  padding:6px; font-size:16px; }"
        "QFileDialog QPushButton { background:#0d1a21; border:1px solid #1e3a4a; color:#cfe3ea;"
        "  padding:6px 18px; border-radius:4px; font-size:18px; }"
        "QFileDialog QPushButton:hover { border-color:#155e6b; color:#22d3ee; }"
        "QFileDialog QToolButton { background:transparent; border:1px solid transparent;"
        "  border-radius:4px; padding:4px; }"
        "QFileDialog QToolButton:hover { background:#0d1a21; border-color:#1e3a4a; }"
        "QFileDialog QToolBar { background:#0c161c; border:none; spacing:2px; }"
        "QFileDialog QSplitter::handle { background:#16303b; }"
        "QFileDialog QComboBox, QFileDialog QLineEdit { background:#0a141a; color:#e6f6fa;"
        "  border:1px solid #1e3a4a; border-radius:4px; padding:2px 8px; font-size:16px; }"
        "QFileDialog QScrollBar:vertical { background:#0a141a; width:12px; }"
        "QFileDialog QScrollBar::handle:vertical { background:#1e3a4a; border-radius:6px; min-height:24px; }"
        "QFileDialog QScrollBar:horizontal { background:#0a141a; height:12px; }"
        "QFileDialog QScrollBar::handle:horizontal { background:#1e3a4a; border-radius:6px; min-width:24px; }");

    // ═══ 隐藏所有非必要控件 ═══
    for (QComboBox *cb : dlg.findChildren<QComboBox*>()) cb->hide();
    if (QLineEdit *fileNameEdit = dlg.findChild<QLineEdit*>("fileNameEdit")) fileNameEdit->hide();
    if (QWidget *filterW = dlg.findChild<QWidget*>("filterWidget")) filterW->hide();
    for (QLabel *lbl : dlg.findChildren<QLabel*>()) lbl->hide();

    // ═══ Delete + Export 加到 buttonBox，和 Choose/Cancel 并排 ═══
    QDialogButtonBox *box = dlg.findChild<QDialogButtonBox*>("buttonBox");
    if (box) {
        box->setOrientation(Qt::Horizontal);

        // ⭐ 清理 Qt 原生 Choose/Cancel 按钮：去掉系统主题图标 + 快捷键括号（如 取消(&C)）
        for (QAbstractButton *btn : box->buttons()) {
            switch (box->buttonRole(btn)) {
            case QDialogButtonBox::AcceptRole:
                btn->setIcon(QIcon());
                btn->setText(tr("选择"));
                break;
            case QDialogButtonBox::RejectRole:
                btn->setIcon(QIcon());
                btn->setText(tr("取消"));
                break;
            default:
                break;
            }
        }

        QPushButton *delBtn = box->addButton(tr("删除"), QDialogButtonBox::DestructiveRole);
        QPushButton *exportBtn = box->addButton(tr("导出"), QDialogButtonBox::ActionRole);
        connect(delBtn, &QPushButton::clicked, &dlg, [&dlg]() {
            removeDirInFileDialog(&dlg);
        });
        connect(exportBtn, &QPushButton::clicked, &dlg, [this, &dlg]() {
            QString dir = dlg.selectedFiles().value(0);
            if (dir.isEmpty()) dir = dlg.directory().absolutePath();
            if (dir.isEmpty() || !QDir(dir).exists()) {
                QMessageBox::warning(&dlg, tr("提示"), tr("请先选择要导出的目录！"));
                return;
            }
            exportDirToUsb(dir, &dlg);
        });
    }

    DarkTitleBar::apply(&dlg);

    if (dlg.exec() != QDialog::Accepted) return;
    const QString dirPath = dlg.selectedFiles().value(0);
    FLOW("import 弹框后 dirPath=" << dirPath);
    if (dirPath.isEmpty()) return;
    m_currentDir = dirPath;
    showTip(tr("扫描中..."));
    
    // 先干净地停掉上一次的扫描（如果有）
    cleanupScanThread();
    FLOW("import cleanup后");

    // ── 标准 Qt Worker 模式：QThread + moveToThread ────────────────────
    m_scanThread = new QThread(this);
    m_scanWorker = new ImageScanWorker();
    m_scanWorker->moveToThread(m_scanThread);

    // 扫描进度 + 完成信号（Worker 子线程 emit，UI 线程 QueuedConnection 接收）
    connect(m_scanWorker, &ImageScanWorker::scanProgress,
            this, [this](int count) {
                showTip(tr("扫描中：已找到 %1 张").arg(count));
            }, Qt::QueuedConnection);

    connect(m_scanWorker, &ImageScanWorker::scanFinished,
            this, &AiModelSet::onScanFinished, Qt::QueuedConnection);

    // 扫描完成后自动退出线程（让 cleanupScanThread 的 wait 能干净返回）
    connect(m_scanWorker, &ImageScanWorker::scanFinished,
            m_scanThread, &QThread::quit);

    // 启动线程 + 异步投递扫描任务
    m_scanThread->start();
    FLOW("import 线程已启动");
    QMetaObject::invokeMethod(m_scanWorker, "doScan", Qt::QueuedConnection,
                              Q_ARG(QString, dirPath));
}

// ── 合并标注目录对话框入口 ─────────────────────────────────────────────────
void AiModelSet::onMergeDirsClicked()
{
    MergeDialog dlg(this);
    dlg.exec();
}

// ── 图片文件名排序辅助 ──────────────────────────────────────────────────────
// 前缀优先级：bg_ < img_ < 其他
static int imageFilePrefixRank(const QString& fn)
{
    if (fn.startsWith("bg_")) return 0;
    if (fn.startsWith("img_")) return 1;
    return 2;
}

// 解析文件名中的相机序号 x、图像序号 xxxx、可选源目录后缀 @n（格式：prefix_x_xxxx[@n].ext）
// 例：img_01_0001.jpg      → cam=1, seq=1,  src=-1（无 @）
//     img_01_0001@2.jpg    → cam=1, seq=1,  src=2
//     bg_02_0003@1.jpg     → cam=2, seq=3,  src=1
static bool parseImageNums(const QString& fn, int& cam, int& seq, int& src)
{
    int u1 = fn.indexOf('_');
    if (u1 < 0) return false;
    int u2 = fn.indexOf('_', u1 + 1);
    if (u2 < 0) return false;
    // 去掉后缀
    QString rest = fn.mid(u2 + 1);
    int dot = rest.lastIndexOf('.');
    if (dot >= 0) rest = rest.left(dot);
    // 去掉 @源序号（如果有）
    int at = rest.indexOf('@');
    src = -1;  // 默认无 @
    if (at >= 0) {
        src = rest.mid(at + 1).toInt();
        rest = rest.left(at);
    }
    cam = fn.mid(u1 + 1, u2 - u1 - 1).toInt();
    seq = rest.toInt();
    return true;
}

// 图片文件排序比较器：bg_ 前缀在前，组内优先级 → 图像序号 seq → 相机序号 cam → 源目录 src
// 这样合并后的文件名 img_01_0001@1.jpg 和 img_01_0001@2.jpg 会排在一起，按 @序号 区分
static bool compareImageFileNames(const QString& a, const QString& b)
{
    QString na = QFileInfo(a).fileName();
    QString nb = QFileInfo(b).fileName();

    int ra = imageFilePrefixRank(na);
    int rb = imageFilePrefixRank(nb);
    if (ra != rb) return ra < rb;

    int camA = 0, seqA = 0, srcA = -1;
    int camB = 0, seqB = 0, srcB = -1;
    bool okA = parseImageNums(na, camA, seqA, srcA);
    bool okB = parseImageNums(nb, camB, seqB, srcB);

    // 解析失败的放最后
    if (!okA && !okB) return na < nb;
    if (!okA) return false;
    if (!okB) return true;

    if (seqA != seqB) return seqA < seqB;
    if (camA != camB) return camA < camB;
    return srcA < srcB;  // @源序号 最后比较
}

void AiModelSet::onScanFinished(const QStringList& imagePaths)
{
    FLOW("scanFinished 入口 数量=" << imagePaths.size());

    // ⭐ 排序：bg_ 开头 → img_ 开头；每组内按相机序号 x → 图像序号 xxxx 升序
    QStringList allPaths = imagePaths;
    std::sort(allPaths.begin(), allPaths.end(), compareImageFileNames);

    // ═══ 分离 bg_ 和 img_：bg_ 不进 imglist，但存到 m_bgPaths 供训练时一并提交 ═══
    m_bgPaths.clear();
    QStringList imgOnlyPaths;
    for (const QString& p : allPaths) {
        if (QFileInfo(p).fileName().startsWith("bg_")) {
            m_bgPaths.append(p);
        } else {
            imgOnlyPaths.append(p);
        }
    }
    m_allImagePaths = imgOnlyPaths;   // imglist 只显示 img_ 开头的

    // ═══ bg_ 图片校验 + 背景均值提取 ═══
    // 用户要求：bg_ 开头图片 >= 2 张，否则警告并取消导入
    m_bgCount = m_bgPaths.size();
    FLOW("bg_ 图片数量=" << m_bgCount);

    if (m_bgCount < 2) {
        // 警告：bg_ 图片不足 2 张
        showTip(tr("导入目录必须包含 2 张以上 bg_ 开头的背景图像（当前 %1 张）").arg(m_bgCount), true);
        QMessageBox::warning(this, tr("警告"),
            tr("导入目录必须包含 2 张以上 bg_ 开头的背景图像\n当前目录仅有 %1 张 bg_ 图片").arg(m_bgCount));
        // 清空数据 + 返回
        m_allImagePaths.clear();
        m_bgPaths.clear();
        showTip(tr("bg_ 图片不足，导入取消"));
        ui->m_prevBtn->setEnabled(false);
        ui->m_nextBtn->setEnabled(false);
        clearImageList();
        m_hasBgMean = false;
        m_bgCount = 0;
        return;
    }

    // 计算 bg_ 图片均值（参考 Python label_page.py 的 load_directories 逻辑）
    // Python 用 cv2.mean(img)[:3] 取 BGR，再转 RGB 存。C++ 直接用 BGR 存（OpenCV 默认）
    double bgSumB = 0, bgSumG = 0, bgSumR = 0;
    int bgValid = 0;
    for (const QString& path : m_bgPaths) {
        cv::Mat img = cv::imread(path.toStdString(), cv::IMREAD_COLOR);
        if (img.empty()) {
            LOG_WARN_STM("[bg均值] 跳过无法读取的文件:" << path);
            continue;
        }
        cv::Scalar mean = cv::mean(img);  // BGR 顺序
        bgSumB += mean[0];
        bgSumG += mean[1];
        bgSumR += mean[2];
        bgValid++;
    }
    if (bgValid > 0) {
        m_bgMeanBGR[0] = int(bgSumB / bgValid + 0.5);
        m_bgMeanBGR[1] = int(bgSumG / bgValid + 0.5);
        m_bgMeanBGR[2] = int(bgSumR / bgValid + 0.5);
        m_hasBgMean = true;
        LOG_DEBUG_STM("[bg均值] 已计算，共" << bgValid << "张，BGR=(" << m_bgMeanBGR[0] << "," << m_bgMeanBGR[1] << "," << m_bgMeanBGR[2] << ")");
    } else {
        m_bgMeanBGR[0] = m_bgMeanBGR[1] = m_bgMeanBGR[2] = 128;  // 默认中灰
        m_hasBgMean = false;
        LOG_WARN_STM("[bg均值] 所有 bg_ 图片都读取失败，使用默认中灰");
    }
    // ═══ bg 校验/均值 结束 ═══

    m_currentPage = 1;  // 重置为第1页

    // 计算总页数
    m_totalPages = (m_allImagePaths.size() + m_pageSize - 1) / m_pageSize;

    // 更新状态和按钮状态
    if (m_allImagePaths.isEmpty()) {
        showTip(tr("未找到支持的图片文件"), true);

        ui->m_prevBtn->setEnabled(false);
        ui->m_nextBtn->setEnabled(false);
        clearImageList();
    } else {
        showTip(tr("共找到 %1 张图片").arg(m_allImagePaths.size()));
        ui->m_prevBtn->setEnabled(false);  // 第1页禁用上一页
        ui->m_nextBtn->setEnabled(m_totalPages > 1);  // 超过1页才启用下一页
        showPage(m_currentPage);  // 显示第1页
    }

    updatePageInfo();  // 更新页码信息
}

void AiModelSet::showPage(int page)
{
    FLOW("showPage 入口 page=" << page);
    if (m_allImagePaths.isEmpty() || page < 1 || page > m_totalPages) return;

    clearImageList();  // 清空当前列表
    FLOW("showPage clear后");

    // 计算当前页的图片索引范围
    int startIdx = (page - 1) * m_pageSize;
    int endIdx = qMin(startIdx + m_pageSize, m_allImagePaths.size());

    // 目标缩略图尺寸（从 .ui + cpp 自适应配置动态取）
    int thumbW = ui->m_imageList->iconSize().width();
    int thumbH = ui->m_imageList->iconSize().height();
    if (thumbW <= 0) thumbW = 150;
    if (thumbH <= 0) thumbH = 120;

    // 添加当前页的图片
    for (int i = startIdx; i < endIdx; ++i) {
        QString imagePath = m_allImagePaths[i];
        QFileInfo fileInfo(imagePath);

        QListWidgetItem* item = new QListWidgetItem(ui->m_imageList);
        item->setText(fileInfo.fileName());
        item->setData(Qt::UserRole, imagePath);

        // 缩略图：QImageReader::setScaledSize 让解码器直接出小图，避免解码原图
        QImageReader reader(imagePath);
        reader.setScaledSize(QSize(thumbW, thumbH));
        QImage thumb = reader.read();
        if (!thumb.isNull()) {
            // 已在训练集 → 缩略图四周加绿框标识
            if (m_train_lists.contains(imagePath)) {
                QPainter p(&thumb);
                QPen pen(Qt::green, 4);       // ⭐ 加粗到 4px，小图更清晰
                p.setPen(pen);
                p.drawRect(thumb.rect().adjusted(2, 2, -2, -2));
                p.end();
            }
            item->setIcon(QIcon(QPixmap::fromImage(thumb)));
        } else {
            item->setText(fileInfo.fileName() + tr(" (加载失败)"));
        }
    }
    FLOW("showPage 缩略图加载完成");
    ui->m_imageList->setCurrentRow(0);
    m_currentImg = 1;
    m_currentPage = page;

    updatePageInfo();
    updateSelectImgInfo();


    // 更新按钮状态
    ui->m_prevBtn->setEnabled(m_currentPage > 1);
    ui->m_nextBtn->setEnabled(m_currentPage < m_totalPages);

    // ⭐ 自动显示第一张图片：延迟到事件循环下一拍，先让缩略图渲染完
    if (ui->m_imageList->count() > 0) {
        QListWidgetItem* firstItem = ui->m_imageList->item(0);
        QString path = firstItem->data(Qt::UserRole).toString();
        QTimer::singleShot(0, this, [this, path]() { loadFirstImage(path); });
    }
}

// ⭐ 加载并显示指定图片（保存上一张标注 → 加载新标注 → 显示原图）
void AiModelSet::loadFirstImage(const QString& path)
{
    FLOW("lambda 入口 加载第一张原图");
    QString prevPath = m_currentImagePath;
    if (!prevPath.isEmpty()) saveMyAnnotation(prevPath);
    m_currentImagePath = path;
    LoadMyAnnotation(path);
    QImage image(path);
    FLOW("lambda QImage解码后");
    if (!image.isNull()) {
        m_currentPixmap = QPixmap::fromImage(image).copy();
        showPixmapScaled(m_currentPixmap);   // 等比缩放显示，整张图完整可见
    }
    m_selectedAnnotIndex = -1;
    ui->annotationInfoEdit->clear();
    updateImgLabelBorder();  // ⭐ 训练集状态切换绿框

    // 仿真状态下，翻页后第一张也需要自动触发仿真（有 pred 读 pred，没有调板卡）
    if (m_emulating) {
        m_emulateObjInfos.clear();
        if (loadEmulateResultFromFile(path, m_emulateObjInfos)) {
            update();
        } else {
            update();
            QApplication::processEvents();
            runEmulateOnce();
        }
    }

    // 前景框：翻页切换图片必须重算，否则 m_fg_rects 保留上一张图的数据
    if (m_show_fg_rects) {
        getFgRects();
    } else {
        m_fg_rects.clear();  // 即使前景显示没开，也清掉上一张的残留框
    }

    // ⭐ 前景像素过滤：翻页必须重算
    m_fg_pixel_counts.clear();
    m_emulate_pixel_counts.clear();
    m_annot_pixel_counts.clear();
    if (m_show_fg_pixel_count) computeFgPixelCounts();

    updateClassAnnotCounts();  // ⭐ 切换图片后刷新全局类别计数
    update();
}

void AiModelSet::updatePageInfo()
{
    ui->m_pageInfoLabel->setText(
        tr("第%1页/共%2页 | 当前第%3张/共%4张")
            .arg(m_currentPage).arg(m_totalPages)
            .arg(m_currentImg).arg(m_totalImg));
    ui->m_curPagelineEdit->setText(QString("%1").arg(m_currentPage));

}

void AiModelSet::updateSelectImgInfo()
{
    if(m_currentPage<m_totalPages){
        m_totalImg = m_pageSize;
    }else{
        m_totalImg = m_allImagePaths.size()%((m_totalPages-1)*m_pageSize);
    }

    // 合并到 m_pageInfoLabel（不再写 m_curPageInfoLabel）
    updatePageInfo();

}

void AiModelSet::clearImageList()
{
   ui->m_imageList->clear();
}

void AiModelSet::prevPage()
{
    if (m_currentPage > 1) {
        m_currentPage = m_currentPage - 1;
        showPage(m_currentPage);
    }else{
        ui->m_nextBtn->setEnabled(false);
    }
}

void AiModelSet::nextPage()
{
    if (m_currentPage < m_totalPages) {
        m_currentPage = m_currentPage + 1;
        showPage(m_currentPage);
    }else{
        ui->m_prevBtn->setEnabled(false);
    }
}

void AiModelSet::gotoPage()
{
    bool ok = false;
    int page = ui->m_curPagelineEdit->text().toInt(&ok);
    if (!ok) {
        showTip(tr("请输入有效页码"), true);
        ui->m_curPagelineEdit->setText(QString("%1").arg(m_currentPage));
        return;
    }
    if (m_totalPages <= 0) {
        showTip(tr("暂无图片，无法跳转"), true);
        ui->m_curPagelineEdit->setText(QString("%1").arg(m_currentPage));
        return;
    }
    if (page < 1) page = 1;
    if (page > m_totalPages) page = m_totalPages;
    ui->m_curPagelineEdit->setText(QString("%1").arg(page));  // 修正回合法值
    if (page != m_currentPage) {
        m_currentPage = page;
        showPage(m_currentPage);
    }
}

void AiModelSet::saveMyAnnotation(const QString& imgPath)
{
    LOG_DEBUG_STM("m_currentImagePath "<<imgPath);
    QFileInfo imgFileInfo(imgPath);
    QString imgFileName = imgFileInfo.completeBaseName(); // 示例：H:/images/xxx.jpg → "xxx"
    QString txtFileName = imgFileName + ".txt"; // 文件名与图片相同："xxx.txt"
    QString txtPath = imgFileInfo.absolutePath() + "/" + txtFileName; // 拼接路径：H:/labels/xxx.txt
    QFile txtFile(txtPath);
    if (!txtFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        showTip(tr("保存标注失败：无法打开文件 %1").arg(txtPath), true);
        return;
    }
    QTextStream out(&txtFile);
    out.setRealNumberPrecision(3); // 数值保留 3 位小数（可调整）
    for (const auto& annot : m_annotations) {
        // a. 获取标注框的原始坐标（基于原始图片，而非缩放后）
        int bboxX = annot.rect.x();      // 原始图片中矩形左上角 x
        int bboxY = annot.rect.y();      // 原始图片中矩形左上角 y
        int bboxW = annot.rect.width();  // 原始图片中矩形宽度
        int bboxH = annot.rect.height(); // 原始图片中矩形高度

        int classId = classIdFromAnnotType(annot.type); // 或从 annot 中存储 class_id
        // e. 写入文件（格式：class_id x_center y_center width height）
        out << classId << " "
            << bboxX << " "
            << bboxY << " "
            << bboxW << " "
            << bboxH << "\n";
    }
    txtFile.close();
    showTip(tr("标注已保存：%1").arg(txtPath));
    m_annotations.clear();
}

void AiModelSet::LoadMyAnnotation(const QString& imgPath)
{
    m_annotations.clear();
    clearAnnotUndo();  // 切换图片 → 丢弃上一张的撤销历史
    LOG_DEBUG_STM("load txt " << imgPath);
    QFileInfo imgFileInfo(imgPath);
    
    QString imgFileName = imgFileInfo.completeBaseName(); 
    QString txtFileName = imgFileName + ".txt"; 
    QString txtPath = imgFileInfo.absolutePath() + "/" + txtFileName;

    QFile txtFile(txtPath);
    if (!txtFile.exists()) {
        showTip(tr("标注文件不存在：%1").arg(txtPath), true);
        return;
    }

    if (!txtFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        showTip(tr("无法打开标注文件：%1").arg(txtPath), true);
        return;
    }

    QTextStream in(&txtFile);

    m_annotations.clear(); // 清空旧标注
    
    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.isEmpty()) continue;

        // YOLO 格式：class x_center y_center w h
        QStringList parts = line.split(' ');
        if (parts.size() != 5) continue;

        int classId = parts[0].toInt();
        int bboxX = parts[1].toInt();
        int bboxY = parts[2].toInt();
        int bboxW = parts[3].toInt();
        int bboxH = parts[4].toInt();

        QRect rect(bboxX, bboxY, bboxW, bboxH);

        AnnotationData annot;
        annot.type = annotTypeFromClassId(classId); // 映射回类型
        annot.rect = rect;
        annot.classId = classId;                    // 记住原始 classId，对比用

        m_annotations.push_back(annot);
    }

    txtFile.close();
    showTip(tr("标注已加载：%1").arg(QFileInfo(txtPath).fileName()));
    updateClassAnnotCounts();

}




// 图片项点击后，在 previewLabel 中显示原图
void AiModelSet::onImageItemClicked(QListWidgetItem* item)
{
    FLOW("onImageItemClicked 入口");

    LOG_DEBUG_STM("save anno:"<<m_currentImagePath);
    saveMyAnnotation(m_currentImagePath);

    if (!item) return;  // 防止空指针

    // 1. 获取选中图片的完整路径（之前存储在 Qt::UserRole 中）
    m_currentImagePath  = item->data(Qt::UserRole).toString();
    LOG_DEBUG_STM("load anno: "<<m_currentImagePath);
    LoadMyAnnotation(m_currentImagePath);



    if (m_currentImagePath.isEmpty()) {
        showTip(tr("图片路径无效"), true);
        return;
    }

    // 2. 加载原图（支持大图片，避免内存溢出）
    QImage image(m_currentImagePath);
    if (image.isNull()) {
        showTip(tr("图片加载失败"), true);
        return;
    }

    showTip(QFileInfo(m_currentImagePath).fileName());

    // 3. 优化显示：让图片适应 previewLabel 大小，保持比例（不拉伸）
    QPixmap pixmap = QPixmap::fromImage(image);
    // scaled 函数参数：目标大小、保持比例、平滑缩放
    // m_currentPixmap = pixmap.scaled(
    //     QSize(1024, 64),  // 适应标签大小
    //     Qt::IgnoreAspectRatio,       // 保持宽高比
    //     Qt::SmoothTransformation   // 平滑缩放（高清）
    // );
    m_currentPixmap = pixmap.copy();

    m_currentImg = ui->m_imageList->row(item)+1;
    updateSelectImgInfo();

    // 4. 显示图片（清空之前的文字）
    showPixmapScaled(m_currentPixmap);   // 等比缩放显示，整张图完整可见
    updateImgLabelBorder();  // ⭐ 训练集状态切换绿框

    // 只有开启「前景显示」功能后，切换图片才计算前景框
    if (m_show_fg_rects) {
        getFgRects();
    }

    // ⭐ 前景像素过滤：翻页必须重算
    m_fg_pixel_counts.clear();
    m_emulate_pixel_counts.clear();
    m_annot_pixel_counts.clear();
    m_fgMaskQImageCached = QImage();
    if (m_show_fg_pixel_count) {
        if (m_fg_rects.isEmpty()) getFgRects();  // 确保有前景框
        computeFgPixelCounts();
    }
    
    // 仿真状态下，切图自动触发 UDP 仿真
    // 先尝试从 pred txt 读取缓存结果，没有再调用板卡
    if (m_emulating) {
        m_emulateObjInfos.clear();
        if (loadEmulateResultFromFile(m_currentImagePath, m_emulateObjInfos)) {
            // 有缓存 → 直接显示
            update();
        } else {
            // 无缓存 → 先画干净图，再请求板卡
            update();
            QApplication::processEvents();
            runEmulateOnce();
        }
    }

    //qDebug()<<"m_activate_class_ids "<<m_activate_class_ids;

//    ui->imgLabel->setText("");  // 清除初始提示文字

    // 清空标注选中状态和信息显示
    m_selectedAnnotIndex = -1;
    ui->annotationInfoEdit->clear();
//    update(); // 刷新绘图
}

bool AiModelSet::prepareTrain()
{
        // 1. 使用程序目录下的 tmp
        QString tmpDir = QDir(QCoreApplication::applicationDirPath()).filePath("tmp");
        QDir dir;


        // 2. 清空 tmp 目录或创建
        if (QDir(tmpDir).exists()) {
            QDir tmpDirObj(tmpDir);
            tmpDirObj.setFilter(QDir::NoDotAndDotDot | QDir::AllEntries);
            QFileInfoList entries = tmpDirObj.entryInfoList();
            for (const QFileInfo& entry : entries) {
                if (entry.isDir())
                    QDir(entry.absoluteFilePath()).removeRecursively();
                else
                    QFile::remove(entry.absoluteFilePath());
            }
            LOG_DEBUG_STM("Cleared existing tmp directory:" << tmpDir);
        } else {
            dir.mkpath(tmpDir);
            LOG_DEBUG_STM("Created tmp directory:" << tmpDir);
        }

        // 3. 创建 image 和 label 子目录
        QString imageDir = QDir(tmpDir).filePath("image");
        QString labelDir = QDir(tmpDir).filePath("label");
        dir.mkpath(imageDir);
        dir.mkpath(labelDir);
        LOG_DEBUG_STM("Created subdirectories:" << imageDir << labelDir);

        // 4. 复制图片和标注，收集 class_id
        QSet<int> classIds;
        for (const QString& imgPath : m_train_lists) {
            QFileInfo imgFileInfo(imgPath);
            if (!imgFileInfo.exists()) {
                LOG_WARN_STM("Image file not found:" << imgPath);
                continue;
            }

            // 复制图片
            QString destImagePath = QDir(imageDir).filePath(imgFileInfo.fileName());
            QFile::remove(destImagePath);
            if (QFile::copy(imgPath, destImagePath))
                LOG_DEBUG_STM("Copied image:" << imgPath << "->" << destImagePath);
            else
                LOG_WARN_STM("Failed to copy image:" << imgPath << "->" << destImagePath);

            // 复制并清洗标注文件（过滤空行/无效行，防止服务器端 parse_yolo_file 因空行 IndexError）
            // 标注格式：class_id x1 y1 w h（全整数绝对坐标）
            QString txtFileName = imgFileInfo.completeBaseName() + ".txt";
            QString txtPath = imgFileInfo.absolutePath() + "/" + txtFileName;
            QFileInfo txtFileInfo(txtPath);
            if (txtFileInfo.exists()) {
                QString destLabelPath = QDir(labelDir).filePath(txtFileName);

                QFile srcTxt(txtPath);
                if (srcTxt.open(QIODevice::ReadOnly | QIODevice::Text)) {
                    QStringList validLines;
                    QTextStream in(&srcTxt);
                    while (!in.atEnd()) {
                        QString line = in.readLine().trimmed();
                        if (line.isEmpty()) continue;
                        QStringList parts = line.split(QRegularExpression("\\s+"));
                        if (parts.size() < 5) continue;
                        bool ok0, ok1, ok2, ok3, ok4;
                        int classId = parts[0].toInt(&ok0);
                        parts[1].toInt(&ok1); parts[2].toInt(&ok2);
                        parts[3].toInt(&ok3); parts[4].toInt(&ok4);
                        if (!(ok0 && ok1 && ok2 && ok3 && ok4)) continue;

                        validLines.append(line);
                        classIds.insert(classId);
                    }
                    srcTxt.close();

                    // 重写清洗后的 label 文件（空文件或只有空行的不写入）
                    QFile::remove(destLabelPath);
                    if (!validLines.isEmpty()) {
                        QFile dstTxt(destLabelPath);
                        if (dstTxt.open(QIODevice::WriteOnly | QIODevice::Text)) {
                            QTextStream out(&dstTxt);
                            for (const QString& vl : validLines)
                                out << vl << "\n";
                            dstTxt.close();
                        }
                    }
                    LOG_DEBUG_STM("Label cleaned:" << txtPath << "->" << destLabelPath
                                                           << "(" << validLines.size() << " valid lines)");
                } else {
                    LOG_WARN_STM("Failed to open label for cleaning:" << txtPath);
                }
            } else {
                LOG_WARN_STM("Label file not found for image:" << imgPath);
            }
        }

        // ═══ 4.1 一并提交 bg_ 背景图片（复制到 tmp/image/，并创建同名空 .txt 到 label/） ═══
        for (const QString& bgPath : m_bgPaths) {
            QFileInfo bgFileInfo(bgPath);
            if (!bgFileInfo.exists()) {
                LOG_WARN_STM("[bg] Image file not found:" << bgPath);
                continue;
            }
            QString destBgPath = QDir(imageDir).filePath(bgFileInfo.fileName());
            QFile::remove(destBgPath);
            if (QFile::copy(bgPath, destBgPath))
                LOG_DEBUG_STM("[bg] Copied:" << bgPath << "->" << destBgPath);
            else
                LOG_WARN_STM("[bg] Failed to copy:" << bgPath);

            // 创建同名空 .txt（背景图无标注，但训练框架要求 image/ 和 label/ 一一对应）
            QString bgTxtName = bgFileInfo.completeBaseName() + ".txt";
            QString destBgTxtPath = QDir(labelDir).filePath(bgTxtName);
            QFile::remove(destBgTxtPath);
            QFile f(destBgTxtPath);
            if (f.open(QIODevice::WriteOnly)) f.close();  // 创建空文件
        }
        LOG_DEBUG_STM("[bg] prepareTrain: 已追加" << m_bgPaths.size() << "张 bg_ 图片 + 空 txt");

        // 5. 生成 classes.txt
        QString classesFile = QDir(tmpDir).filePath("classes.txt");
        QFile f(classesFile);
        QList<int> sortedIds = classIds.values();
        std::sort(sortedIds.begin(), sortedIds.end());

        // ⭐ 类别校验：扫描出来的 classIds 必须覆盖 [0, modelCategoryNum-1]
        //    缺了 → 弹告警让用户确认（可能是漏标了某个类别的图片）
        QSet<int> expectedIds;
        for (int i = 0; i < modelCategoryNum; ++i) expectedIds.insert(i);
        QSet<int> scannedSet;
        for (int id : sortedIds) scannedSet.insert(id);

        // 缺的（expected - scanned）
        QList<int> missing;
        for (int i = 0; i < modelCategoryNum; ++i)
            if (!scannedSet.contains(i)) missing.append(i);

        // 多余的（scanned - expected）
        QList<int> extra;
        for (int id : sortedIds)
            if (!expectedIds.contains(id)) extra.append(id);

        if (!missing.isEmpty() || !extra.isEmpty()) {
            QStringList ms, es;
            for (int i : missing) ms << QString::number(i);
            for (int i : extra) es << QString::number(i);

            QString warnMsg = tr(
                "当前模型类别数为 %1（0 ~ %2），但标注中扫描到的类别不匹配：\n\n"
            ).arg(modelCategoryNum).arg(modelCategoryNum - 1);

            if (!missing.isEmpty())
                warnMsg += tr("❌ 缺少类别：%1\n").arg(ms.join(", "));
            if (!extra.isEmpty())
                warnMsg += tr("⚠️  存在超范围类别：%1\n").arg(es.join(", "));

            QMessageBox::critical(this, tr("类别不匹配，无法提交训练"), warnMsg);
            showTip(tr("类别不匹配，请检查标注文件后重试"), true);
            return false;
        }

        if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream out(&f);
            for (int id : sortedIds) {
                out << id << "\n";
            }
            f.close();
            LOG_DEBUG_STM("Generated classes.txt:" << classesFile << " count=" << sortedIds.size());
        } else {
            LOG_WARN_STM("Failed to create classes.txt:" << classesFile);
        }

        LOG_DEBUG_STM("prepareTrain completed. Images:" << imageDir << "Labels:" << labelDir << "Classes file:" << classesFile);

        return true;
}

void AiModelSet::onShowFgRectsBtnClicked()
{
    // ⭐ 没有图片时禁用
    if (m_currentPixmap.isNull()) {
        ui->fgPushButton->setChecked(false);
        showTip(tr("请先加载图片"), true);
        return;
    }
    bool willShow = ui->fgPushButton->isChecked();
    // 按下（要显示前景）但还没选类别 → 回弹 + 红色提示
    if (willShow && m_currentAnnotType == AnnotationType::TYPE_NONE) {
        ui->fgPushButton->setChecked(false);
        showTip(tr("请先选择类别 checkbox"), true);
        return;
    }
    m_show_fg_rects = willShow;

    if (willShow) {
        getFgRects();     // ⭐ 立即对当前图片计算前景框
        showTip(tr("前景目标显示中（%1 个框）").arg(m_fg_rects.size()));
    } else {
        m_fg_rects.clear();  // 关闭时清空残留
    }
    update();
}

// ═══════════════════════════════════════════════════════════
// 前景像素过滤按钮（areaThresholdAnnoPushButton）
// 切换 m_show_fg_pixel_count，计算并缓存每个前景框 / 仿真框内的前景像素个数
// 集成 AiSorter/foreground 的 countForegroundPixels 算法：
//   absdiff(img, bg_mean) → threshold(colorDiffThresh) → 前景掩码 → countNonZero(ROI)
// ═══════════════════════════════════════════════════════════
void AiModelSet::onAreaThresholdAnnoPushButtonClicked()
{
    if (m_currentPixmap.isNull()) {
        ui->areaThresholdAnnoPushButton->setChecked(false);
        showTip(tr("请先加载图片"), true);
        return;
    }
    m_show_fg_pixel_count = ui->areaThresholdAnnoPushButton->isChecked();

    if (m_show_fg_pixel_count) {
        // 先确保前景框已算好（前景按钮没开也没关系，这里独立算）
        if (m_fg_rects.isEmpty()) getFgRects();
        computeFgPixelCounts();
        int total = m_fg_pixel_counts.size() + m_emulate_pixel_counts.size();
        showTip(tr("前景像素过滤开启（%1 个框已统计）").arg(total));
    } else {
        m_fg_pixel_counts.clear();
        m_emulate_pixel_counts.clear();
    }
    update();
}

// ═══════════════════════════════════════════════════════════
// 核心：严格按 AiSorter ForegroundExtractor::countForegroundPixels2 实现
//   absdiff(img, scalar(bg_b_, bg_g_, bg_r_)) → split → 每通道平方 → 相加得 dist_sq
//   threshold(dist_sq > thresh^2) → 二值掩码
// ═══════════════════════════════════════════════════════════
void AiModelSet::computeFgPixelCounts()
{
    m_fg_pixel_counts.clear();
    m_emulate_pixel_counts.clear();
    m_annot_pixel_counts.clear();
    m_fgMaskQImageCached = QImage();

    if (m_currentPixmap.isNull()) return;
    if (!m_hasBgMean) {
        for (int i = 0; i < m_fg_rects.size(); i++) m_fg_pixel_counts.append(0);
        for (int i = 0; i < m_emulateObjInfos.size(); i++) m_emulate_pixel_counts.append(0);
        for (int i = 0; i < m_annotations.size(); i++) m_annot_pixel_counts.append(0);
        return;
    }

    // 从 UI 读取阈值
    bool ok = true;
    double colorThreshold = ui->m_colorDiffThresholdlineEdit->text().toDouble(&ok);
    if (!ok || colorThreshold <= 0) colorThreshold = 40.0;
    int areaThresh = 50;
    bool ok2 = true;
    int t = ui->m_areaThresholdlineEdit->text().toInt(&ok2);
    if (ok2 && t > 0) areaThresh = t;

    // QImage → cv::Mat（BGR）
    QImage image = m_currentPixmap.toImage();
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
    image = image.convertToFormat(QImage::Format_BGR888);
    cv::Mat img(image.height(), image.width(), CV_8UC3, image.bits(), image.bytesPerLine());
    img = img.clone();
#else
    image = image.convertToFormat(QImage::Format_RGB888);
    cv::Mat img(image.height(), image.width(), CV_8UC3, image.bits(), image.bytesPerLine());
    img = img.clone();
    cv::cvtColor(img, img, cv::COLOR_RGB2BGR);
#endif

    // ⭐ 严格按 countForegroundPixels2 生成全图前景掩码
    cv::Mat fgMask;
    {
        cv::Mat bgMat(img.size(), img.type(),
                      cv::Scalar(m_bgMeanBGR[0], m_bgMeanBGR[1], m_bgMeanBGR[2]));
        cv::Mat diff;
        cv::absdiff(img, bgMat, diff);

        std::vector<cv::Mat> channels(3);
        cv::split(diff, channels);

        // ⭐ 显式转换 CV_32F，避免隐式类型问题
        cv::Mat ch0f, ch1f, ch2f;
        channels[0].convertTo(ch0f, CV_32F);
        channels[1].convertTo(ch1f, CV_32F);
        channels[2].convertTo(ch2f, CV_32F);

        cv::Mat dist_sq(img.size(), CV_32F, cv::Scalar(0));
        cv::add(ch0f.mul(ch0f), ch1f.mul(ch1f), dist_sq);
        cv::add(dist_sq, ch2f.mul(ch2f), dist_sq);

        double threshold_sq = colorThreshold * colorThreshold;

        // ⭐ threshold 输出跟随 src(CV_32F)，必须 convertTo 成 CV_8U
        cv::Mat mask_32f;
        cv::threshold(dist_sq, mask_32f, threshold_sq, 255.0, cv::THRESH_BINARY);
        mask_32f.convertTo(fgMask, CV_8U);
    }

    // 缓存 QImage 版本供 paintEvent 涂色
    // ⭐ 安全逐行 copy：QImage 和 cv::Mat 的 bytesPerLine 对齐可能不同
    QImage maskImg(fgMask.cols, fgMask.rows, QImage::Format_Grayscale8);
    maskImg.fill(Qt::black);
    for (int y = 0; y < fgMask.rows; y++) {
        const uchar* src = fgMask.ptr<uchar>(y);
        uchar* dst = maskImg.scanLine(y);
        memcpy(dst, src, fgMask.cols);
    }
    m_fgMaskQImageCached = maskImg.copy();

    // ── 对每个前景框计数 ──
    for (int i = 0; i < m_fg_rects.size(); ++i) {
        const QRect& rc = m_fg_rects[i];
        cv::Rect roi(std::max(0, rc.x()), std::max(0, rc.y()),
                     std::min(fgMask.cols - rc.x(), rc.width()),
                     std::min(fgMask.rows - rc.y(), rc.height()));
        int cnt = 0;
        if (roi.width > 0 && roi.height > 0)
            cnt = cv::countNonZero(fgMask(roi));
        m_fg_pixel_counts.append(cnt);
    }

    // ── 对每个仿真框计数 ──
    for (const ObjInfo& obj : m_emulateObjInfos) {
        int ox = static_cast<int>(obj.x_);
        int oy = static_cast<int>(obj.y_);
        int ow = static_cast<int>(obj.w_);
        int oh = static_cast<int>(obj.h_);
        cv::Rect roi(std::max(0, ox), std::max(0, oy),
                     std::min(fgMask.cols - ox, ow),
                     std::min(fgMask.rows - oy, oh));
        if (roi.width > 0 && roi.height > 0)
            m_emulate_pixel_counts.append(cv::countNonZero(fgMask(roi)));
        else
            m_emulate_pixel_counts.append(0);
    }

    // ── 对每个标注框计数 ──
    for (const AnnotationData& annot : m_annotations) {
        int ax = std::max(0, annot.rect.x());
        int ay = std::max(0, annot.rect.y());
        int aw = annot.rect.width();
        int ah = annot.rect.height();
        cv::Rect roi(ax, ay,
                     std::min(fgMask.cols - ax, aw),
                     std::min(fgMask.rows - ay, ah));
        if (roi.width > 0 && roi.height > 0)
            m_annot_pixel_counts.append(cv::countNonZero(fgMask(roi)));
        else
            m_annot_pixel_counts.append(0);
    }
}

// ═══════════════════════════════════════════════════════════
// 板卡模型检查 + 自动上传（SftpWorker 实现，复用训练流程那套）
// 简化策略：直接覆盖上传 .bin/.json（不做 stat + md5sum 校验）
//   · 板卡模型文件一般几 MB，每次仿真都覆盖上传开销可接受
//   · 避免远程 ssh md5sum 命令需要 SftpClient::exec 接口
// 返回 true 表示板卡已有匹配模型，可以进入仿真
// ═══════════════════════════════════════════════════════════
bool AiModelSet::ensureBoardModelUploaded(const QString& modelName)
{
    QString localBin  = ai_helper::GetModelRootPath() + modelName + ".bin";
    QString localJson = ai_helper::GetModelRootPath() + modelName + ".json";
    QString boardDir  = "/ftp/model";

    // 前置：本地必须有 .bin
    if (!QFile::exists(localBin)) {
        showTip(tr("本地模型文件不存在: %1").arg(localBin), true);
        return false;
    }

    showTip(tr("连接板卡上传模型 %1 ...").arg(modelName));
    QApplication::processEvents();

    // 1. 连接板卡
    QString boardIp = getBoardIp();
    SftpWorker w(boardIp, AI_DEV_USER, AI_DEV_PWD, 22);
    if (!w.connect()) {
        showTip(tr("板卡 SFTP 连接失败 %1:22").arg(boardIp), true);
        return false;
    }
    // 2. 确保目录存在
    if (!w.mkdir_p(boardDir)) {
        showTip(tr("板卡创建目录失败 %1").arg(boardDir), true);
        w.disconnect();
        return false;
    }

    // 3. 收集要上传的文件列表（.bin 必传，.json 可选）
    QStringList uploadFiles;
    uploadFiles << localBin;
    if (QFile::exists(localJson)) uploadFiles << localJson;

    // 4. 直接调 onUploadFiles 上传到 /ftp/model/（仿真不 moveToThread，slot 当普通函数调）
    bool uploadOk = false;
    connect(&w, &SftpWorker::allUploadCompleted, &w,
            [&](bool success) { uploadOk = success; }, Qt::DirectConnection);
    w.onUploadFiles(uploadFiles, boardDir);

    w.disconnect();

    if (!uploadOk) {
        showTip(tr("板卡模型 %1 上传失败").arg(modelName), true);
        return false;
    }

    LOG_DEBUG_STM("[板卡模型] 覆盖上传完成:" << uploadFiles);
    showTip(tr("板卡模型 %1 上传完成").arg(modelName));
    return true;
}

// ═══════════════════════════════════════════════════════════
// 单次板卡 UDP 仿真推理（公共函数，按钮/切图都调）
// 不做任何前置条件检查（调用者保证）
// ═══════════════════════════════════════════════════════════
bool AiModelSet::runEmulateOnce()
{
    QString modelBinName = modelName + ".bin";
    QFileInfo imgFi(m_currentImagePath);
    QString imgFileName = imgFi.fileName();
    QString boardIp = getBoardIp();

    // ═══ 先把当前图片 SFTP 上传到板卡的仿真目录（用 SftpWorker 临时对象） ═══
    QString boardImgDir = "/ftp/emulate";
    showTip(tr("上传图片到板卡：%1 → %2 ...").arg(imgFileName).arg(boardImgDir));
    QApplication::processEvents();

    // ⭐ 关键：记录 SftpWorker 实际上传到板卡的远程文件名 basename
    // 避免上传侧和命令侧各自算 fileName() 导致不一致（ExperienceRecall 教训）
    QString actualRemoteBaseName;
    {
        SftpWorker w(boardIp, AI_DEV_USER, AI_DEV_PWD, 22);
        if (!w.connect()) {
            showTip(tr("板卡 SFTP 连接失败 %1:22").arg(boardIp), true);
            return false;
        }
        w.mkdir_p(boardImgDir);
        bool uploadOk = false;
        // 捕获实际上传的远程文件名
        connect(&w, &SftpWorker::fileUploadCompleted, &w,
                [&](const QString& /*local*/, const QString& remote, bool ok) {
                    if (ok) actualRemoteBaseName = QFileInfo(remote).fileName();
                }, Qt::DirectConnection);
        connect(&w, &SftpWorker::allUploadCompleted, &w,
                [&](bool success) { uploadOk = success; }, Qt::DirectConnection);
        w.onUploadFiles(QStringList{m_currentImagePath}, boardImgDir);
        w.disconnect();
        if (!uploadOk) {
            showTip(tr("图片上传到板卡失败：%1").arg(imgFileName), true);
            return false;
        }
    }
    // 防御：如果实际上传文件名和命令侧计算的不一致，以实际上传的为准（理论上应该相等）
    if (actualRemoteBaseName.isEmpty()) {
        actualRemoteBaseName = imgFileName;
    } else if (actualRemoteBaseName != imgFileName) {
        LOG_WARN_STM("[仿真] 上传远程文件名(" << actualRemoteBaseName
                     << ") 与命令侧计算的(" << imgFileName << ") 不一致！以远程为准");
    }
    LOG_INFO_STM("[仿真] runEmulateOnce 图片名: 本地路径=" << m_currentImagePath
                 << ", 预期basename=" << imgFileName
                 << ", 实际上传basename=" << actualRemoteBaseName);

    // 发送仿真 UDP 请求（img_name_ 用实际上传到板卡的远程文件名！避免分叉计算）
    EmulateParam info;
    info.model_name_ = modelBinName;
    info.img_name_   = actualRemoteBaseName;

    QByteArray request = cmdworker::EmulateParamRequest(info);
    QByteArray response;

    showTip(tr("仿真中：model=%1, img=%2 ...").arg(modelBinName).arg(actualRemoteBaseName));
    QApplication::processEvents();

    // UDP 发送到板卡 :AI_UPD_CMD_PORT（3s 超时）
    bool ok = CmdUdpManager::instance().onSendCommand(
        QHostAddress(boardIp),
        AI_UPD_CMD_PORT,
        request,
        response,
        3000);

    if (!ok) {
        showTip(tr("仿真通信失败：板卡 %1:%2 无响应").arg(boardIp).arg(AI_UPD_CMD_PORT), true);
        return false;
    }

    // 解析响应
    CmdPackage cmdPkg;
    ok = cmdworker::ParseCmdPkg(response, cmdPkg);
    if (!ok) {
        showTip(tr("仿真响应解析失败"), true);
        return false;
    }

    EmulateResInfo resInfo = cmdworker::EmulateParamResponse(cmdPkg);
    if (resInfo.code_ != 1) {
        showTip(tr("仿真执行失败（板卡返回 code=%1，可能图片/模型路径问题）").arg(resInfo.code_), true);
        return false;
    }

    // 存结果 + 重绘
    m_emulateObjInfos = resInfo.obj_infos_;
    saveEmulateResultToFile(m_currentImagePath, m_emulateObjInfos);  // 保存 pred txt
    showTip(tr("仿真完成：检测到 %1 个目标").arg(m_emulateObjInfos.size()));
    update();
    return true;
}

// ═══════════════════════════════════════════════════════════
// 保存/读取 pred_{imgname}.txt 文件（放在图片目录的 pred/ 子目录）
// 格式：cls_id x1 y1 w h score （每行一个目标）
// ═══════════════════════════════════════════════════════════
void AiModelSet::saveEmulateResultToFile(const QString& imgPath, const QVector<ObjInfo>& objs)
{
    if (modelName.isEmpty()) return;   // 没模型名不存（新目录需要）
    QFileInfo fi(imgPath);
    QString predDir  = fi.absolutePath() + "/.pred/" + modelName + "_pred";
    QString predFile = predDir + "/pred_" + fi.completeBaseName() + ".txt";

    QDir().mkpath(predDir);
    QFile f(predFile);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        LOG_WARN_STM("保存 pred txt 失败：" << predFile);
        return;
    }
    QTextStream ts(&f);
    for (const ObjInfo& obj : objs) {
        ts << obj.cls_id_ << " " << obj.x_ << " " << obj.y_ << " "
           << obj.w_ << " " << obj.h_ << " " << obj.score_ << "\n";
    }
    f.close();
}

bool AiModelSet::loadEmulateResultFromFile(const QString& imgPath, QVector<ObjInfo>& outObjs)
{
    if (modelName.isEmpty()) return false;   // 没模型名不读
    QFileInfo fi(imgPath);
    QString predFile = fi.absolutePath() + "/.pred/" + modelName + "_pred/pred_"
                     + fi.completeBaseName() + ".txt";
    QFile f(predFile);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return false;

    outObjs.clear();
    QTextStream ts(&f);
    while (!ts.atEnd()) {
        QString line = ts.readLine().trimmed();
        if (line.isEmpty()) continue;
        QStringList parts = line.split(' ', QString::SkipEmptyParts);
        if (parts.size() < 6) continue;
        ObjInfo obj;
        obj.cls_id_ = parts[0].toInt();
        obj.x_      = parts[1].toInt();
        obj.y_      = parts[2].toInt();
        obj.w_      = parts[3].toInt();
        obj.h_      = parts[4].toInt();
        obj.score_  = parts[5].toFloat();
        outObjs.append(obj);
    }
    return !outObjs.isEmpty();
}

// ═══════════════════════════════════════════════════════════
// 仿真按钮：进入仿真态
//   · 当前图 有 pred txt → 直接读显示（不远程调用）
//   · 当前图 无 pred txt → 远程调一次板卡推理 → 保存 pred → 显示
//   · 切图时：有 pred 读 pred；无 pred 远程推理一次 → 保存 pred
// 和批量仿真按钮互斥
// ═══════════════════════════════════════════════════════════
void AiModelSet::onValidImgPushButtonClicked()
{
#if AIMODELSET_VALID_IMG_BUTTON_REMOVED
    return;
#else

    #if !AIMODELSET_VALID_IMG_BUTTON_REMOVED
    bool willShow = m_validImgBtn->isChecked();
    #endif
    if (!willShow) {
        m_emulating = false;
        m_emulateObjInfos.clear();
        showTip(tr("仿真查看已关闭"));
        update();
        return;
    }

    // 和批量仿真按钮互斥
    ui->batchValidImgPushButton->setChecked(false);
    ui->validvsAnnoImgPushButton->setChecked(false);
    m_vsAnnoMode = false;

    // 从 vsAnno 筛选模式切换过来 → 恢复原始图片列表
    if (!m_origAllImagePaths.isEmpty()) {
        m_allImagePaths = m_origAllImagePaths;
        m_origAllImagePaths.clear();
        m_totalPages = (m_allImagePaths.size() + m_pageSize - 1) / m_pageSize;
        m_currentPage = 1;
        showPage(1);
    }

    // ① 模型必须选中
    if (modelName.isEmpty()) {
        #if !AIMODELSET_VALID_IMG_BUTTON_REMOVED
        m_validImgBtn->setChecked(false);
        #endif
        QMessageBox::warning(this, tr("提示"), tr("请先在模型加载中选择仿真模型！"));
        return;
    }
    // ② 图片必须加载
    if (m_currentPixmap.isNull()) {
        #if !AIMODELSET_VALID_IMG_BUTTON_REMOVED
        m_validImgBtn->setChecked(false);
        #endif
        showTip(tr("请先加载图片"), true);
        return;
    }

    // ③ 先查本地 pred 缓存（.pred/{modelName}_pred/），有就直接用，不连接板卡
    m_emulating = true;
    m_emulateObjInfos.clear();
    if (loadEmulateResultFromFile(m_currentImagePath, m_emulateObjInfos)) {
        showTip(tr("仿真查看（从缓存加载，%1 个目标）").arg(m_emulateObjInfos.size()));
        update();
        return;
    }

    // ④ 板卡模型 MD5 校验 + 自动上传（只在 pred 不存在、需要远程推理时才做）
    if (!ensureBoardModelUploaded(modelName)) {
        #if !AIMODELSET_VALID_IMG_BUTTON_REMOVED
        m_validImgBtn->setChecked(false);
        #endif
        m_emulating = false;
        return;
    }

    // ⑤ 远程推理一次 + 保存 pred + 显示
    runEmulateOnce();  // 内部会保存 pred txt + update()
}

// ═══════════════════════════════════════════════════════════
// 批量仿真按钮：遍历当前目录所有图片，保存 pred txt
// UI 阻塞，tipLabel 显示进度
// ═════════════════════════════════════════════════════════
#endif
}


void AiModelSet::onBatchValidImgPushButtonClicked()
{
    bool willShow = ui->batchValidImgPushButton->isChecked();
    if (!willShow) {
        m_emulating = false;
        m_emulateObjInfos.clear();
        update();
        return;
    }

    // 互斥：关掉其他两个按钮的选中态
    #if !AIMODELSET_VALID_IMG_BUTTON_REMOVED
    m_validImgBtn->setChecked(false);
    #endif
    ui->validvsAnnoImgPushButton->setChecked(false);
    m_vsAnnoMode = false;

    // 从 vsAnno 筛选模式切换过来 → 恢复原始图片列表
    if (!m_origAllImagePaths.isEmpty()) {
        m_allImagePaths = m_origAllImagePaths;
        m_origAllImagePaths.clear();
        m_totalPages = (m_allImagePaths.size() + m_pageSize - 1) / m_pageSize;
        m_currentPage = 1;
        showPage(1);
    }

    // ① 模型必须选中
    if (modelName.isEmpty()) {
        ui->batchValidImgPushButton->setChecked(false);
        QMessageBox::warning(this, tr("提示"), tr("请先在模型加载中选择仿真模型！"));
        return;
    }
    
    // ② 当前目录必须有图（用 m_allImagePaths 取全量，不是 UI 上分页显示的那几条）
    int total = m_allImagePaths.size();
    if (total == 0) {
        ui->batchValidImgPushButton->setChecked(false);
        showTip(tr("图片列表为空，请先导入图片目录"), true);
        return;
    }

    // ③ 先扫 pred 缓存覆盖率（.pred/{modelName}_pred/ 按模型隔离）
    // 全有缓存 → 直接返回，零板卡通信（不会触发 ensureBoardModelUploaded）
    QSet<QString> cachedSet;
    if (!m_allImagePaths.isEmpty()) {
        QFileInfo fi(m_allImagePaths.first());
        QString predDir = fi.absolutePath() + "/.pred/" + modelName + "_pred";
        QDir d(predDir);
        if (d.exists()) {
            for (const QString& name : d.entryList(QStringList{"pred_*.txt"}, QDir::Files))
                cachedSet.insert(name);
        }
    }
    int cachedCount = 0;
    for (const QString& imgPath : m_allImagePaths) {
        QFileInfo fi(imgPath);
        if (cachedSet.contains("pred_" + fi.completeBaseName() + ".txt")) cachedCount++;
    }
    bool allCached = (cachedCount == total && cachedCount > 0);

    if (allCached) {
        showTip(tr("批量仿真已完成（从缓存加载，共 %1 张）").arg(cachedCount));
        ui->batchValidImgPushButton->setChecked(true);
        ui->batchValidImgPushButton->setEnabled(true);
        #if !AIMODELSET_VALID_IMG_BUTTON_REMOVED
        m_validImgBtn->setChecked(false);
        #endif
        m_emulating = true;
        m_emulateObjInfos.clear();
        loadEmulateResultFromFile(m_currentImagePath, m_emulateObjInfos);
        update();
        return;
    }

    // ④ 板卡模型 MD5 校验 + 自动上传（只在有图片需要远程推理时才做）
    if (!ensureBoardModelUploaded(modelName)) {
        ui->batchValidImgPushButton->setChecked(false);
        return;
    }

    // ⑤ 禁用所有按钮（UI 阻塞），保存 enable 状态在 finally 里恢复
    QList<QPushButton*> allBtns = findChildren<QPushButton*>();
    for (auto* b : allBtns) b->setEnabled(false);
    ui->batchValidImgPushButton->setEnabled(true);  // 允许用户再次点击关闭

    // ⑤ 单次板卡连接复用（SftpWorker 临时对象，跨循环复用同一个 session）
    QString boardIp = getBoardIp();
    SftpWorker w(boardIp, AI_DEV_USER, AI_DEV_PWD, 22);
    if (!w.connect()) {
        showTip(tr("板卡 SFTP 连接失败 %1:22").arg(boardIp), true);
        ui->batchValidImgPushButton->setChecked(false);
        for (auto* b : allBtns) b->setEnabled(true);
        return;
    }
    QString boardImgDir = "/ftp/emulate";
    w.mkdir_p(boardImgDir);

    // ⭐ 关键：循环外 connect 一次信号（避免循环内重复 connect 累积导致悬垂引用）
    // 同时从实际上传结果取远程文件名 basename，消除上传侧和命令侧的分叉计算
    bool batchUploadOk = false;
    QString batchActualRemoteBaseName;
    connect(&w, &SftpWorker::fileUploadCompleted, &w,
            [&](const QString& /*local*/, const QString& remote, bool ok) {
                if (ok) batchActualRemoteBaseName = QFileInfo(remote).fileName();
            }, Qt::DirectConnection);
    connect(&w, &SftpWorker::allUploadCompleted, &w,
            [&](bool success) { batchUploadOk = success; }, Qt::DirectConnection);

    // ⑥ ModelApply（只做一次，加载模型到板卡内存）
    QString modelBinName = modelName + ".bin";
    // ⭐ 如果之前刚对同一模型做过 ModelApply，跳过（板卡 RKNN runtime 双重加载会崩溃）
    if (modelName != m_lastModelApplied) {
        ModelApply applyInfo;
        applyInfo.model_name_ = modelBinName;
        QByteArray applyReq = cmdworker::ModelApplyRequest(applyInfo);
        QByteArray applyResp;
        CmdUdpManager::instance().onSendCommand(
            QHostAddress(boardIp), AI_UPD_CMD_PORT, applyReq, applyResp, 3000);
        m_lastModelApplied = modelName;
    }

    int successCount = 0;
    int failCount = 0;

    // ⑦ 遍历所有图片（m_allImagePaths = 整个目录全量，不是 UI 分页那几条）
    for (int i = 0; i < total; i++) {
        QString imgPath = m_allImagePaths.at(i);
        if (imgPath.isEmpty()) { failCount++; continue; }

        QFileInfo fi(imgPath);
        QString imgFileName = fi.fileName();

        // ⭐ 单图已有 pred 缓存 → 跳过 SFTP + EmulateParam，直接算成功
        if (cachedSet.contains("pred_" + fi.completeBaseName() + ".txt")) {
            successCount++;
            if (m_currentImagePath == imgPath) {
                loadEmulateResultFromFile(imgPath, m_emulateObjInfos);
                update();
            }
            showTip(tr("批量仿真 %1/%2（%3%）%4 [已缓存]")
                        .arg(i+1).arg(total).arg(int((i+1)*100.0/total)).arg(imgFileName));
            QApplication::processEvents();
            continue;
        }

        // 进度显示
        showTip(tr("批量仿真 %1/%2（%3%） %4")
                    .arg(i+1).arg(total)
                    .arg(int((i+1)*100.0/total))
                    .arg(imgFileName));
        QApplication::processEvents();

        // 7a. SFTP upload 图片（复用同一个 SftpWorker 连接，不 moveToThread，直接调 slot）
        // 每次循环前重置状态变量
        batchUploadOk = false;
        batchActualRemoteBaseName.clear();
        w.onUploadFiles(QStringList{imgPath}, boardImgDir);
        // DirectConnection 保证信号已同步触发，batchUploadOk / batchActualRemoteBaseName 已更新
        if (!batchUploadOk) {
            LOG_WARN_STM("批量仿真 SFTP 上传失败：" << imgFileName);
            failCount++; continue;
        }
        // 防御：如果实际上传文件名为空（信号没触发），回退到本地计算值
        if (batchActualRemoteBaseName.isEmpty()) {
            batchActualRemoteBaseName = imgFileName;
        } else if (batchActualRemoteBaseName != imgFileName) {
            LOG_WARN_STM("[批量仿真] 上传远程文件名(" << batchActualRemoteBaseName
                         << ") 与命令侧计算的(" << imgFileName << ") 不一致！以远程为准");
        }
        
        // 7b. Emulate UDP 请求（img_name 用实际上传到板卡的远程文件名，避免分叉计算）
        EmulateParam info;
        info.model_name_ = modelBinName;
        info.img_name_   = batchActualRemoteBaseName;
        QByteArray request  = cmdworker::EmulateParamRequest(info);
        QByteArray response;
        bool ok = CmdUdpManager::instance().onSendCommand(
            QHostAddress(boardIp), AI_UPD_CMD_PORT, request, response, 3000);

        if (!ok) { failCount++; continue; }

        CmdPackage cmdPkg;
        if (!cmdworker::ParseCmdPkg(response, cmdPkg)) { failCount++; continue; }

        EmulateResInfo resInfo = cmdworker::EmulateParamResponse(cmdPkg);
        if (resInfo.code_ != 1) { failCount++; continue; }

        // 7c. 保存 pred txt（即使无目标也保存空文件）
        saveEmulateResultToFile(imgPath, resInfo.obj_infos_);
        successCount++;

        // 点击的是当前图 → 同步更新 m_emulateObjInfos + 重绘
        if (m_currentImagePath == imgPath) {
            m_emulateObjInfos = resInfo.obj_infos_;
            update();
        }
    }

    w.disconnect();

    // ⑧ 恢复 UI + 自动进入仿真查看态（从 pred txt 读）
    ui->batchValidImgPushButton->setChecked(true);   // 批量按钮保持选中
    ui->batchValidImgPushButton->setEnabled(true);
    #if !AIMODELSET_VALID_IMG_BUTTON_REMOVED
    m_validImgBtn->setChecked(false);         // 互斥：仿真按钮取消选中
    #endif
    for (auto* b : allBtns) b->setEnabled(true);

    // ⑨ 切换到仿真查看态（只读 pred txt）
    m_emulating = true;
    m_emulateObjInfos.clear();
    loadEmulateResultFromFile(m_currentImagePath, m_emulateObjInfos);
    update();

    showTip(tr("批量仿真完成：成功 %1 / 总计 %2（失败 %3）").arg(successCount).arg(total).arg(failCount)
                + tr("   [仿真查看模式：%1 按钮开启中]").arg(ui->batchValidImgPushButton->text()));
}

// ═══════════════════════════════════════════════════════════
// 仿真vs标注按钮：对比 pred txt 和人工标注
//   · pred 存在 + 标注存在 → IoU 匹配 + cls_id 不同 → 错标：虚线框 + AI 类别小色块
//   · 互斥：和仿真按钮、批量仿真按钮三选一
// ═══════════════════════════════════════════════════════════
void AiModelSet::onValidvsAnnoImgPushButtonClicked()
{
    bool willShow = ui->validvsAnnoImgPushButton->isChecked();
    if (!willShow) {
        m_vsAnnoMode = false;
        // 取消筛选 → 恢复显示全部图片
        if (!m_origAllImagePaths.isEmpty()) {
            m_allImagePaths = m_origAllImagePaths;
            m_origAllImagePaths.clear();
            m_totalPages = (m_allImagePaths.size() + m_pageSize - 1) / m_pageSize;
            m_currentPage = 1;
            showPage(1);
        }
        update();
        return;
    }

    // 和其他按钮互斥
    #if !AIMODELSET_VALID_IMG_BUTTON_REMOVED
    m_validImgBtn->setChecked(false);
    #endif
    ui->batchValidImgPushButton->setChecked(false);
    m_emulating = false;
    m_emulateObjInfos.clear();

    // ① 遍历全目录，筛选出有错标的图片
    showTip(tr("筛选错标图片中..."));
    QApplication::processEvents();
    QStringList mismatchList;
    int checked = 0;
    int total = m_allImagePaths.size();
    for (const QString& path : m_allImagePaths) {
        checked++;
        if (hasMismatch(path, modelName)) mismatchList.append(path);
        if (checked % 20 == 0) {
            showTip(tr("筛选错标图片中... %1/%2（%3 张错标）")
                        .arg(checked).arg(total).arg(mismatchList.size()));
            QApplication::processEvents();
        }
    }
    showTip(tr("筛选完成：%1 张图片有错标 / 总计 %2 张").arg(mismatchList.size()).arg(total));

    // ② 没找到错标 → 弹框提示，取消按钮
    if (mismatchList.isEmpty()) {
        ui->validvsAnnoImgPushButton->setChecked(false);
        QMessageBox::information(this, tr("提示"),
            tr("全部 %1 张图片标注和仿真结果一致，没有错标！").arg(total));
        return;
    }

    // ③ 保存原始列表 + 替换成筛选后的列表 + 刷新 UI
    m_origAllImagePaths = m_allImagePaths;
    m_allImagePaths = mismatchList;
    m_totalPages = (m_allImagePaths.size() + m_pageSize - 1) / m_pageSize;
    m_currentPage = 1;
    showPage(1);

    // ④ 进入对比模式
    m_vsAnnoMode = true;
    update();
}



void AiModelSet::onModelTrainPushButtonClicked(){
    // 先确保训练服务器已配置（未配置会弹对话框让用户填）
    if (!ensureTrainServerConfigured()) {
        return;
    }
    // 防重入：训练正在进行时 → 主动查询进度（不提交新训练）
    if (m_trainingBusy) {
        if (!m_currentTaskId.isEmpty()) {
            showTip(tr("正在训练，查询最新进度..."));
            m_modelApi->queryTrainProgress(m_currentTaskId);
        } else {
            showTip(tr("训练流程正在进行中，请等待完成"));
        }
        return;
    }

    // 空训练集校验
    if (m_train_lists.isEmpty()) {
        showTip(tr("训练集为空，请先添加训练图片"), true);
        return;
    }
    if (m_train_lists.size() <= 20) {
        showTip(tr("训练图片数量不足（当前 %1 张，需超过 20 张，不含背景图）").arg(m_train_lists.size()), true);
        return;
    }
    if (modelName.isEmpty()) {
        showTip(tr("模型名为空，请先创建或加载模型"), true);
        return;
    }

    // 1. 准备训练数据（本地 tmp 目录）
    showTip(tr("准备训练数据（%1 张图片）...").arg(m_train_lists.size()));
    if (!prepareTrain()) {
        // 类别校验没通过且用户点了 No，已经弹过告警了
        return;
    }

    // 1.5 校验 prepareTrain 产物（防止 tmp 里空文件就开始 SFTP）
    QString tmpDir = QDir(QCoreApplication::applicationDirPath()).filePath("tmp");
    int realImgs = QDir(QDir(tmpDir).filePath("image")).entryInfoList(QDir::Files).size();
    int realLbls = QDir(QDir(tmpDir).filePath("label")).entryInfoList(QDir::Files).size();
    if (realImgs == 0) {
        showTip(tr("prepareTrain 失败：tmp/image 为空，请检查训练图片路径"), true);
        return;
    }
    showTip(tr("训练数据准备完成：%1 张图片 + %2 个标签").arg(realImgs).arg(realLbls));

    // 3. 初始化轮询定时器（第一次进的时候创建）
    if (!m_pollTimer) {
        m_pollTimer = new QTimer(this);
        m_pollTimer->setInterval(5000);
        connect(m_pollTimer, &QTimer::timeout, this, [this]() {
            if (m_currentTaskId.isEmpty()) return;
            m_modelApi->queryTrainProgress(m_currentTaskId);
        });
    }

    // 3. 发起远程创建任务目录
    ++m_tryTimes;   // 内部计数，不影响 task_id
    m_currentTaskId = modelName;
    m_trainingBusy = true;
    setTrainLamp(1);              // 训练开始 → 绿灯跳动
    updateTrainStage(0);          // 第一段“数据准备中”开始
    ui->modelTrainPushButton->setEnabled(false);   // 训练按钮置灰
    // 仿真相关按钮全部禁用，直到训练结束/异常退出 → resetTrainingState 统一恢复
#if !AIMODELSET_VALID_IMG_BUTTON_REMOVED
    m_validImgBtn->setEnabled(false);
#endif
    ui->batchValidImgPushButton->setEnabled(false);
    ui->validvsAnnoImgPushButton->setEnabled(false);
    m_pollFailCount = 0;
    showTip(tr("正在创建远程训练任务目录... 任务ID：%1").arg(m_currentTaskId));
    m_modelApi->createDirTrain(m_currentTaskId);
}

// ═══ 对话框专属样式：深色配色（与整机界面一致），字体放大一号
//     用于“新建模型/训练服务器配置”等弹窗，不影响其他页面 ═══
static const char* kDialogLineEditQss =
    "QDialog { background:#0c161c; }"
    "QLabel { color:#cfe3ea; font-size:18px; }"
    "QLineEdit {"
    "  border-width: 1px; border-style: solid; border-color: #1e3a4a; border-image: none;"
    "  background-color: #0a141a; color: #e6f6fa; border-radius: 3px;"
    "  padding: 0px 8px; font-size: 18px; min-height: 34px;"
    "  selection-background-color: #22D3EE; selection-color: #000000;"
    "}"
    "QLineEdit:hover { border-color: #22D3EE; border-image: none; }"
    "QLineEdit:focus { border-color: #22D3EE; border-image: none; }"
    "QLineEdit:disabled { background-color: #0f2029; color: #6b8794;"
    " border-color: #16303b; border-image: none; }"
    "QScrollArea { background:#0c161c; border:none; }"
    "QScrollArea > QWidget > QWidget { background:transparent; }"
    "QPushButton { background:#0d1a21; border:1px solid #1e3a4a; color:#cfe3ea;"
    "  padding:8px 22px; border-radius:4px; font-size:18px; }"
    "QPushButton:hover { border-color:#155e6b; color:#22d3ee; }"
    "QPushButton:pressed { background:#0a141a; }";

void AiModelSet::onModelNewPushButtonClicked()
{
    // ── 创建对话框 ──
    QDialog dlg(this);
    dlg.setWindowTitle(tr("新建模型"));
    dlg.setWindowModality(Qt::ApplicationModal);
    dlg.setMinimumWidth(480);
    dlg.setStyleSheet(kDialogLineEditQss);   // 本弹窗深色样式，字体放大

    QVBoxLayout *mainLayout = new QVBoxLayout(&dlg);

    // ── 第一栏: 模型名称 ──
    QLabel *nameLabel = new QLabel(tr("模型名称:"), &dlg);
    QLineEdit *nameEdit = new QLineEdit(&dlg);
    nameEdit->setPlaceholderText(tr("仅允许英文字母、数字、下划线 _"));
    nameEdit->setFocusPolicy(Qt::NoFocus);  // ⭐ 阻止系统虚拟键盘自动弹出，只用 myInputMethod
    // ⭐ 板卡上点击 QLineEdit 弹软键盘
    struct KbFilter : QObject {
        QString title;
        explicit KbFilter(const QString &t, QObject *p = nullptr) : QObject(p), title(t) {}
        bool eventFilter(QObject *o, QEvent *e) override {
            if (e->type() == QEvent::MouseButtonPress) {
                QLineEdit *le = qobject_cast<QLineEdit*>(o);
                if (le) {
                    myInputMethod kb(title, le->text());
                    if (kb.exec() == QDialog::Accepted) le->setText(kb.getText());
                    return true;
                }
            }
            return QObject::eventFilter(o, e);
        }
    };
    nameEdit->installEventFilter(new KbFilter(tr("新建模型"), &dlg));

    // 正则: 英文字母/数字/下划线，不允许中文和其他特殊符号
    QRegularExpression reModelName("^[A-Za-z0-9_]+$");
    QRegularExpressionValidator *validator = new QRegularExpressionValidator(reModelName, &dlg);
    nameEdit->setValidator(validator);
    if (!modelName.isEmpty()) nameEdit->setText(modelName);

    QHBoxLayout *nameRow = new QHBoxLayout();
    nameRow->addWidget(nameLabel);
    nameRow->addWidget(nameEdit, 1);
    mainLayout->addLayout(nameRow);

    // ── 第二栏: 类别名称列表（动态增删，可编辑名称，最多 8 类） ──
    QLabel *clsTitle = new QLabel(tr("类别列表:"), &dlg);
    mainLayout->addWidget(clsTitle);

    QScrollArea *clsScroll = new QScrollArea(&dlg);
    clsScroll->setWidgetResizable(true);
    clsScroll->setFixedHeight(180);
    clsScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    QWidget *clsContainer = new QWidget(clsScroll);
    QVBoxLayout *clsLayout = new QVBoxLayout(clsContainer);
    clsLayout->setContentsMargins(0, 4, 0, 0);   // 顶部 4px 小间距，其余 0
    clsLayout->setSpacing(4);
    clsLayout->setAlignment(Qt::AlignTop);   // ⭐ 所有行顶对齐（去掉之前的 stretch）
    clsScroll->setWidget(clsContainer);
    mainLayout->addWidget(clsScroll);

    // 行结构：{ idLabel(只读) | nameEdit(可编辑) | delBtn }
    struct ClassRow {
        QWidget   *row;
        QLabel    *idLbl;
        QLineEdit *nameEdit;
        QPushButton *delBtn;
    };
    QVector<ClassRow> clsRows;

    auto refreshRowIds = [&]() {
        for (int i = 0; i < clsRows.size(); ++i) {
            clsRows[i].idLbl->setText(QString("%1").arg(i));
        }
    };

    auto addRow = [&](const QString &initialName) {
        if (clsRows.size() >= 8) return;   // 最多 8 类
        ClassRow r;
        r.row = new QWidget(clsContainer);
        auto *rowLay = new QHBoxLayout(r.row);
        rowLay->setContentsMargins(0, 0, 0, 0);
        rowLay->setSpacing(6);

        r.idLbl = new QLabel(QString("%1").arg(clsRows.size()), r.row);
        r.idLbl->setFixedWidth(24);
        r.idLbl->setAlignment(Qt::AlignCenter);
        r.idLbl->setStyleSheet("QLabel { color: #8fb0bf; font-weight: bold; }");
        rowLay->addWidget(r.idLbl);

        r.nameEdit = new QLineEdit(initialName, r.row);
        r.nameEdit->setPlaceholderText(tr("类别%1").arg(clsRows.size() + 1));
        r.nameEdit->setFocusPolicy(Qt::NoFocus);   // ⭐ 阻止系统键盘，只用 myInputMethod
        r.nameEdit->installEventFilter(new KbFilter(tr("类别%1").arg(clsRows.size() + 1), r.row));
        rowLay->addWidget(r.nameEdit, 1);

        r.delBtn = new QPushButton("-", r.row);
        r.delBtn->setFixedSize(26, 24);
        r.delBtn->setToolTip(tr("删除此类"));
        rowLay->addWidget(r.delBtn);

        connect(r.delBtn, &QPushButton::clicked, &dlg, [&, r]() {
            if (clsRows.size() <= 1) return;   // 至少保留 1 类
            // 从 clsRows 里删掉
            for (int i = 0; i < clsRows.size(); ++i) {
                if (clsRows[i].row == r.row) {
                    clsRows.removeAt(i);
                    break;
                }
            }
            r.row->deleteLater();
            refreshRowIds();
        });

        clsLayout->addWidget(r.row);
        clsRows.append(r);
    };

    // 默认从当前 m_classNames 恢复（编辑已有模型时保留名字），空则给 2 行模板
    QStringList initNames = m_classNames;
    if (initNames.isEmpty() || initNames.size() < modelCategoryNum) {
        initNames.clear();
        for (int i = 0; i < qMax(1, modelCategoryNum); ++i) {
            initNames.append(QString());   // placeholder 会显示 "类别N"
        }
    }
    for (const QString &n : initNames) addRow(n);
    refreshRowIds();

    QPushButton *addClsBtn = new QPushButton(tr("+ 新增类别"), &dlg);
    addClsBtn->setEnabled(clsRows.size() < 8);
    mainLayout->addWidget(addClsBtn);
    connect(addClsBtn, &QPushButton::clicked, &dlg, [&]() {
        addRow(QString());
        addClsBtn->setEnabled(clsRows.size() < 8);
    });

    // ── 确定 / 取消 ──
    QHBoxLayout *btnRow = new QHBoxLayout();
    btnRow->addStretch(1);
    QPushButton *okBtn = new QPushButton(tr("确定"), &dlg);
    QPushButton *cancelBtn = new QPushButton(tr("取消"), &dlg);
    btnRow->addWidget(okBtn);
    btnRow->addWidget(cancelBtn);
    mainLayout->addLayout(btnRow);

    connect(cancelBtn, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(okBtn, &QPushButton::clicked, &dlg, [&]() {
        // 校验模型名称不能为空
        QString name = nameEdit->text().trimmed();
        if (name.isEmpty()) {
            nameEdit->setStyleSheet("QLineEdit { border: 2px solid red; }");
            return;
        }
        dlg.accept();
    });

    // 执行对话框
    DarkTitleBar::apply(&dlg);
    if (dlg.exec() == QDialog::Accepted) {
        // 收集类别名（从 QLineEdit 读）
        QStringList newNames;
        for (const auto &r : clsRows) {
            QString n = r.nameEdit->text().trimmed();
            if (n.isEmpty()) n = tr("类别%1").arg(newNames.size() + 1);
            newNames.append(n);
        }

        modelName = nameEdit->text().trimmed();
        modelCategoryNum = newNames.size();
        m_classNames = newNames;

        // 更新 UI 上的 modelNameLabel
        ui->modelNameLabel->setText(modelName);

        showTip(tr("新建模型: %1, 类别数: %2").arg(modelName).arg(modelCategoryNum));

        // 重建类别按钮（用真实名字）
        updateCategoryChenkBox();
    }
}

// ═══════════════════════════════════════════════════════════
// 训练服务器配置相关实现
// ═══════════════════════════════════════════════════════════

// 静态：判断当前编译目标是否 arm
bool AiModelSet::isArmBuild()
{
#if defined(__arm__) || defined(__aarch64__) || defined(Q_PROCESSOR_ARM)
    return true;
#else
    return false;
#endif
}

// JSON 配置文件路径（arm → /opt/app/userdata/cnf/trainserver.json，开发版 → 程序目录）
QString AiModelSet::trainServerJsonPath() const
{
    if (isArmBuild()) {
        return "/opt/app/userdata/cnf/trainserver.json";
    }
    return QDir(QCoreApplication::applicationDirPath()).filePath("trainserver.json");
}

// 加载训练服务器配置
void AiModelSet::loadTrainServerConfig()
{
    QString path = trainServerJsonPath();
    QFile f(path);
    if (!f.exists()) {
        LOG_INFO_STM("[TrainServerCfg] 配置文件不存在：" << path << "，使用默认值");
        return;
    }
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        LOG_WARN_STM("[TrainServerCfg] 配置文件读失败：" << path);
        return;
    }
    QByteArray data = f.readAll();
    f.close();
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        LOG_WARN_STM("[TrainServerCfg] JSON 解析错误：" << err.errorString());
        return;
    }
    QJsonObject obj = doc.object();
    m_trainServerIp   = obj.value("host").toString(m_trainServerIp);
    m_trainHttpPort   = obj.value("http_port").toInt(m_trainHttpPort);
    m_trainSftpPort   = obj.value("sftp_port").toInt(m_trainSftpPort);
    m_trainSftpUser   = obj.value("sftp_user").toString(m_trainSftpUser);
    m_trainSftpPass   = obj.value("sftp_pass").toString(m_trainSftpPass);

    LOG_INFO_STM("[TrainServerCfg] 已加载：host=" << m_trainServerIp
                 << " http_port=" << m_trainHttpPort
                 << " sftp_port=" << m_trainSftpPort);
}

// 保存训练服务器配置
void AiModelSet::saveTrainServerConfig()
{
    QString path = trainServerJsonPath();
    QJsonObject obj;
    obj["host"]       = m_trainServerIp;
    obj["http_port"]  = m_trainHttpPort;
    obj["sftp_port"]  = m_trainSftpPort;
    obj["sftp_user"]  = m_trainSftpUser;
    obj["sftp_pass"]  = m_trainSftpPass;

    QJsonDocument doc(obj);
    QByteArray data = doc.toJson(QJsonDocument::Indented);

    // arm 版本需要确保目录存在
    QFileInfo fi(path);
    QDir().mkpath(fi.absolutePath());

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        LOG_WARN_STM("[TrainServerCfg] 保存失败：" << path << " " << f.errorString());
        return;
    }
    f.write(data);
    f.close();
    LOG_INFO_STM("[TrainServerCfg] 已保存到：" << path);
}

// 检查训练服务器是否已配置有效，未配置则弹配置对话框
bool AiModelSet::ensureTrainServerConfigured()
{
    bool valid = !m_trainServerIp.isEmpty() && m_trainHttpPort > 0 && m_trainHttpPort < 65536;
    if (valid) return true;

    // arm 版也尝试再读一次文件（可能用户之前手动放了 JSON）
    if (isArmBuild()) {
        loadTrainServerConfig();
        valid = !m_trainServerIp.isEmpty() && m_trainHttpPort > 0;
        if (valid) {
            // 重新同步到 ModelApi
            m_modelApi->setBaseUrl(QString("http://%1:%2").arg(m_trainServerIp).arg(m_trainHttpPort));
            return true;
        }
    }

    // 弹配置对话框
    QMessageBox::information(this, tr("提示"),
        tr("训练服务器尚未配置，请先配置训练服务器参数"));
    onTrainServerCfgPushButtonClicked();
    // 如果用户取消了对话框，valid 还是 false，但我们没法知道他取消了
    // 简单处理：再检查一次（如果他确定了会同步到成员变量）
    return !m_trainServerIp.isEmpty() && m_trainHttpPort > 0;
}

// ── 训练服务器配置对话框 ──
void AiModelSet::onTrainServerCfgPushButtonClicked()
{
    QDialog dlg(this);
    dlg.setWindowTitle(tr("训练服务器配置"));
    dlg.setWindowModality(Qt::ApplicationModal);
    dlg.setMinimumWidth(480);
    dlg.setStyleSheet(kDialogLineEditQss);   // 本弹窗深色样式，字体放大

    QVBoxLayout *mainLayout = new QVBoxLayout(&dlg);

    // ── 3 栏输入 ──
    QFormLayout *form = new QFormLayout();
    form->setLabelAlignment(Qt::AlignRight);
    form->setSpacing(8);

    QLineEdit *ipEdit   = new QLineEdit(&dlg);
    QLineEdit *httpPortEdit = new QLineEdit(&dlg);
    QLineEdit *sftpPortEdit = new QLineEdit(&dlg);
    QLineEdit *userEdit = new QLineEdit(&dlg);
    QLineEdit *passEdit = new QLineEdit(&dlg);
    passEdit->setEchoMode(QLineEdit::Password);
    
    // ⭐ 板卡上点击 QLineEdit 弹软键盘（小 helper）
    auto installKb = [&](QLineEdit *le, const QString &title) {
        le->setFocusPolicy(Qt::NoFocus);  // ⭐ 阻止系统虚拟键盘
        struct KbFilter : QObject {
            QString t;
            explicit KbFilter(const QString &tt, QObject *p) : QObject(p), t(tt) {}
            bool eventFilter(QObject *o, QEvent *e) override {
                if (e->type() == QEvent::MouseButtonPress) {
                    QLineEdit *le2 = qobject_cast<QLineEdit*>(o);
                    if (le2) {
                        myInputMethod kb(t, le2->text());
                        if (kb.exec() == QDialog::Accepted) le2->setText(kb.getText());
                        return true;
                    }
                }
                return QObject::eventFilter(o, e);
            }
        };
        le->installEventFilter(new KbFilter(title, &dlg));
    };
    /* 纯数字项（端口）：点击弹出数字键盘 */
    auto installNumKb = [&](QLineEdit *le, const QString &title, int nMax) {
        le->setFocusPolicy(Qt::NoFocus);
        struct NumKbFilter : QObject {
            QString t;
            int nMaxVal;
            explicit NumKbFilter(const QString &tt, int maxV, QObject *p)
                : QObject(p), t(tt), nMaxVal(maxV) {}
            bool eventFilter(QObject *o, QEvent *e) override {
                if (e->type() == QEvent::MouseButtonPress) {
                    QLineEdit *le2 = qobject_cast<QLineEdit*>(o);
                    if (le2) {
                        int nCur = le2->text().toInt();
                        if (nCur < 1) {
                            nCur = 1;
                        }
                        if (nCur > nMaxVal) {
                            nCur = nMaxVal;
                        }
                        myInputPanel kb(intType, 1, nMaxVal, nCur, le2->window());
                        kb.setTitle(t);
                        if (kb.exec() == QDialog::Accepted) {
                            le2->setText(QString::number((int)(kb.getValue() + 0.5)));
                        }
                        return true;
                    }
                }
                return QObject::eventFilter(o, e);
            }
        };
        le->installEventFilter(new NumKbFilter(title, nMax, &dlg));
    };
    installKb(ipEdit,        tr("训练服务器 IP"));
    installNumKb(httpPortEdit, tr("HTTP 端口"), 65535);
    installNumKb(sftpPortEdit, tr("SFTP 端口"), 65535);
    installKb(userEdit,      tr("SFTP 用户名"));
    installKb(passEdit,      tr("SFTP 密码"));

    // 填入当前值
    ipEdit->setText(m_trainServerIp);
    httpPortEdit->setText(QString::number(m_trainHttpPort));
    sftpPortEdit->setText(QString::number(m_trainSftpPort));
    userEdit->setText(m_trainSftpUser);
    passEdit->setText(m_trainSftpPass);

    httpPortEdit->setValidator(new QIntValidator(1, 65535, &dlg));
    sftpPortEdit->setValidator(new QIntValidator(1, 65535, &dlg));

    form->addRow(tr("服务器 IP:"), ipEdit);
    form->addRow(tr("HTTP 端口:"), httpPortEdit);
    form->addRow(tr("SFTP 端口:"), sftpPortEdit);
    form->addRow(tr("SFTP 用户名:"), userEdit);
    form->addRow(tr("SFTP 密码:"), passEdit);
    mainLayout->addLayout(form);

    // ── 2 个测试按钮 ──
    QHBoxLayout *testRow = new QHBoxLayout();
    QPushButton *testHttpBtn  = new QPushButton(tr("测试 HTTP 连接"), &dlg);
    QPushButton *testSftpBtn  = new QPushButton(tr("测试 SFTP 连接"), &dlg);
    QLabel *testResultLabel = new QLabel("", &dlg);
    testResultLabel->setStyleSheet("color: #8fb0bf; font-size: 16px;");
    testResultLabel->setWordWrap(true);

    testRow->addWidget(testHttpBtn);
    testRow->addWidget(testSftpBtn);
    testRow->addStretch(1);
    mainLayout->addLayout(testRow);
    mainLayout->addWidget(testResultLabel);

    // HTTP 测试：POST /api/cloud/train/query {id: "test"}，5s 超时
    connect(testHttpBtn, &QPushButton::clicked, [&]() {
        QString ip = ipEdit->text().trimmed();
        int port = httpPortEdit->text().toInt();
        if (ip.isEmpty() || port <= 0) {
            testResultLabel->setText(tr("请先填写有效的 IP 和 HTTP 端口"));
            testResultLabel->setStyleSheet("color: #f87171; font-size: 16px;");
            return;
        }
        testHttpBtn->setEnabled(false);
        testResultLabel->setStyleSheet("color: #8fb0bf; font-size: 16px;");
        testResultLabel->setText(tr("正在测试 HTTP 连接 %1:%2 ...").arg(ip).arg(port));
        QApplication::processEvents();

        // 用临时 HttpTool 同步测试（短超时）
        // ⚠️ 同步发送：直接用 QNetworkAccessManager 更简单可控
        QNetworkAccessManager manager;
        QNetworkRequest req(QUrl(QString("http://%1:%2%3")
            .arg(ip).arg(port).arg(API_TRAIN_QUERY)));
        req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        QNetworkReply *reply = manager.post(req, QByteArray("{\"id\":\"test\"}"));
        // 同步等 5s
        QEventLoop loop;
        QTimer timer;
        timer.setSingleShot(true);
        connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
        connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        timer.start(5000);
        loop.exec();

        if (!timer.isActive()) {
            // 超时
            reply->abort();
            testResultLabel->setStyleSheet("color: #f87171; font-size: 16px;");
            testResultLabel->setText(tr("HTTP 连接失败：5 秒超时（%1:%2）").arg(ip).arg(port));
        } else if (reply->error() != QNetworkReply::NoError) {
            testResultLabel->setStyleSheet("color: #f87171; font-size: 16px;");
            testResultLabel->setText(tr("HTTP 连接失败：%1").arg(reply->errorString()));
        } else {
            int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            testResultLabel->setStyleSheet("color: #34d399; font-size: 16px;");
            testResultLabel->setText(tr("HTTP 连接成功（HTTP %1）").arg(code));
        }
        reply->deleteLater();
        testHttpBtn->setEnabled(true);
    });

    // SFTP 测试：尝试 connect + disconnect
    connect(testSftpBtn, &QPushButton::clicked, [&]() {
        QString ip = ipEdit->text().trimmed();
        int port = sftpPortEdit->text().toInt();
        QString user = userEdit->text().trimmed();
        QString pass = passEdit->text();
        if (ip.isEmpty() || port <= 0) {
            testResultLabel->setText(tr("请先填写有效的 IP 和 SFTP 端口"));
            testResultLabel->setStyleSheet("color: #f87171; font-size: 16px;");
            return;
        }
        testSftpBtn->setEnabled(false);
        testResultLabel->setStyleSheet("color: #8fb0bf; font-size: 16px;");
        testResultLabel->setText(tr("正在测试 SFTP 连接 %1:%2 ...").arg(ip).arg(port));
        QApplication::processEvents();

        SftpWorker w(ip, user, pass, port);
        if (w.connect()) {
            w.disconnect();
            testResultLabel->setStyleSheet("color: #34d399; font-size: 16px;");
            testResultLabel->setText(tr("SFTP 连接成功（%1@%2:%3）").arg(user).arg(ip).arg(port));
        } else {
            testResultLabel->setStyleSheet("color: #f87171; font-size: 16px;");
            testResultLabel->setText(tr("SFTP 连接失败：%1:%2").arg(ip).arg(port));
        }
        testSftpBtn->setEnabled(true);
    });

    // ── OK / Cancel ──
    QHBoxLayout *btnRow = new QHBoxLayout();
    btnRow->addStretch(1);
    QPushButton *okBtn = new QPushButton(tr("确定"), &dlg);
    QPushButton *cancelBtn = new QPushButton(tr("取消"), &dlg);
    btnRow->addWidget(okBtn);
    btnRow->addWidget(cancelBtn);
    mainLayout->addLayout(btnRow);

    connect(cancelBtn, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(okBtn, &QPushButton::clicked, [&]() {
        QString ip = ipEdit->text().trimmed();
        int httpPort = httpPortEdit->text().toInt();
        int sftpPort = sftpPortEdit->text().toInt();
        if (ip.isEmpty() || httpPort <= 0 || sftpPort <= 0) {
            QMessageBox::warning(&dlg, tr("输入错误"), tr("请填写有效的 IP 和端口"));
            return;
        }
        dlg.accept();
    });

    DarkTitleBar::apply(&dlg);
    if (dlg.exec() == QDialog::Accepted) {
        m_trainServerIp = ipEdit->text().trimmed();
        m_trainHttpPort = httpPortEdit->text().toInt();
        m_trainSftpPort = sftpPortEdit->text().toInt();
        m_trainSftpUser = userEdit->text().trimmed();
        m_trainSftpPass = passEdit->text();

        // 同步到 ModelApi
        QString baseUrl = QString("http://%1:%2").arg(m_trainServerIp).arg(m_trainHttpPort);
        m_modelApi->setBaseUrl(baseUrl);

        // 清理旧 SFTP 资源（onCreateDirTrainResult 会用新配置统一 new 全新 worker）
        cleanupSftpResources();

        // arm 版本保存到 JSON
        saveTrainServerConfig();

        showTip(tr("训练服务器已更新：HTTP %1，SFTP %2:%3")
                    .arg(baseUrl).arg(m_trainServerIp).arg(m_trainSftpPort));
    }
}

// -------------------------- ImageScanWorker 实现 --------------------------
// (内联在 .h 里，这里无需额外代码)

// -------------------------- ModelApi 实现 --------------------------
ModelApi::ModelApi(QObject *parent)
    : QObject(parent)
    , m_currentRequestType(RequestType::None)
{
    m_httpTool = new HttpTool(this);
    m_httpTool->setTimeout(30000);  // 默认 30 秒超时

    // 绑定 HTTP 信号
    connect(m_httpTool, &HttpTool::requestSuccess, this, &ModelApi::onHttpRequestSuccess);
    connect(m_httpTool, &HttpTool::requestFailed, this, &ModelApi::onHttpRequestFailed);
    connect(m_httpTool, &HttpTool::downloadProgress, this, &ModelApi::onHttpDownloadProgress);

    // 自定义下载完成信号（通过 lambda 转发）
    connect(m_httpTool, &HttpTool::requestSuccess, this, [this](const QByteArray&, int) {
        LOG_DEBUG_STM("[DOWNLOAD] requestSuccess 转发 lambda，当前 m_currentRequestType=" << static_cast<int>(m_currentRequestType));
        if (m_currentRequestType == RequestType::DownloadModel) {
            LOG_DEBUG_STM("[DOWNLOAD] 命中 DownloadModel → emit downloadFinished(true)");
            emit downloadFinished(true, "");
            m_currentRequestType = RequestType::None;
        }
        if (m_currentRequestType == RequestType::DownloadJson) {
            LOG_DEBUG_STM("[DOWNLOAD] 命中 DownloadJson → emit downloadJsonFinished(true)");
            emit downloadJsonFinished(true, "");
            m_currentRequestType = RequestType::None;
        }
    });
    connect(m_httpTool, &HttpTool::requestFailed, this, [this](const QString& errorMsg, int) {
        LOG_DEBUG_STM("[DOWNLOAD] requestFailed 转发 lambda，错误=" << errorMsg << "，当前 m_currentRequestType=" << static_cast<int>(m_currentRequestType));
        if (m_currentRequestType == RequestType::DownloadModel) {
            LOG_DEBUG_STM("[DOWNLOAD] 命中 DownloadModel → emit downloadFinished(false)");
            emit downloadFinished(false, errorMsg);
            m_currentRequestType = RequestType::None;
        }
        if (m_currentRequestType == RequestType::DownloadJson) {
            LOG_DEBUG_STM("[DOWNLOAD] 命中 DownloadJson → emit downloadJsonFinished(false)");
            emit downloadJsonFinished(false, errorMsg);
            m_currentRequestType = RequestType::None;
        }
    });
}

ModelApi::~ModelApi()
{
    delete m_httpTool;
}

// 设置 HTTP 超时时间
void ModelApi::setHttpTimeout(int timeoutMs)
{
    m_httpTool->setTimeout(timeoutMs);
}

void ModelApi:: createDirTrain(const QString& taskId)
{
    if (taskId.isEmpty()) {
        emit networkError(tr("任务 ID 不能为空"));
        return;
    }
    
    // 构建请求 URL
    QString url = m_baseUrl + API_TRAIN_CREATE;

    // 构建请求体（协议要求：{"id": "任务唯一id"}）
    QJsonObject requestBody;
    requestBody["id"] = taskId;
    QByteArray jsonData = QJsonDocument(requestBody).toJson(QJsonDocument::Compact);

    // 记录当前请求类型和任务 ID
    m_currentRequestType = RequestType::CreateDirTrain;
    m_currentTaskId = taskId;

    // 发起 POST JSON 请求（协议要求 POST 方法，请求体为 JSON）
    m_httpTool->sendRequest(
        url,
        HttpRequestType::POST_JSON,  // 匹配 JSON 格式
        QMap<QString, QString>(),    // 无表单参数
        QString(jsonData)            // JSON 数据
    );

    LOG_DEBUG_STM("[模型目录建立] 发起请求：URL=" << url << "，任务ID=" << taskId << "，请求体=" << QString(jsonData));
}




// 1. 启动模型训练（严格匹配协议）
void ModelApi::startTrain(const QString& taskId)
{

    if (taskId.isEmpty()) {
        emit networkError(tr("任务 ID 不能为空"));
        return;
    }

    // 构建请求 URL
    QString url = m_baseUrl + API_TRAIN_START;

    // 构建请求体（协议要求：{"id": "任务唯一id"}）
    QJsonObject requestBody;
    requestBody["id"] = taskId;
    QByteArray jsonData = QJsonDocument(requestBody).toJson(QJsonDocument::Compact);

    // 记录当前请求类型和任务 ID
    m_currentRequestType = RequestType::StartTrain;
    m_currentTaskId = taskId;

    // 发起 POST JSON 请求（协议要求 POST 方法，请求体为 JSON）
    m_httpTool->sendRequest(
        url,
        HttpRequestType::POST_JSON,  // 匹配 JSON 格式
        QMap<QString, QString>(),    // 无表单参数
        QString(jsonData)            // JSON 数据
    );

    LOG_DEBUG_STM("[模型训练启动] 发起请求：URL=" << url << "，任务ID=" << taskId << "，请求体=" << QString(jsonData));
}

// 2. 查询训练进度（严格匹配协议）
void ModelApi::queryTrainProgress(const QString& taskId)
{
    if (taskId.isEmpty()) {
        emit networkError(tr("任务 ID 不能为空"));
        return;
    }

    // 构建请求 URL
    QString url = m_baseUrl + API_TRAIN_QUERY;

    // 构建请求体（协议要求：{"id": "任务唯一id"}）
    QJsonObject requestBody;
    requestBody["id"] = taskId;
    QByteArray jsonData = QJsonDocument(requestBody).toJson(QJsonDocument::Compact);

    // 记录当前请求类型和任务 ID
    m_currentRequestType = RequestType::QueryTrain;
    m_currentTaskId = taskId;

    // 发起 POST JSON 请求（协议要求 POST 方法，请求体为 JSON）
    m_httpTool->sendRequest(
        url,
        HttpRequestType::POST_JSON,
        QMap<QString, QString>(),
        QString(jsonData)
    );

    LOG_DEBUG_STM("[训练进度查询] 发起请求：URL=" << url << "，任务ID=" << taskId << "，请求体=" << QString(jsonData));
}

// 查询硬件架构（GET /api/cloud/config/arch，决定下载 .bin 还是 .dlc）
void ModelApi::queryArch()
{
    QString url = m_baseUrl + API_CONFIG_ARCH;

    m_currentRequestType = RequestType::QueryArch;

    // 发起 GET 请求（无请求体）
    m_httpTool->sendRequest(url, HttpRequestType::GET);

    LOG_DEBUG_STM("[硬件架构查询] 发起请求：URL=" << url);
}

// 3. 下载模型（HTTP GET）
void ModelApi::downloadModel(const QString& modelName, const QString& savePath)
{
    LOG_DEBUG_STM("[DOWNLOAD] ModelApi::downloadModel 入口：modelName=" << modelName << "savePath=" << savePath);
    m_httpTool->setTimeout(120000);  // 下载大文件给 120 秒超时
    if (modelName.isEmpty()) {
        emit networkError(tr("模型名称不能为空"));
        return;
    }
    if (savePath.isEmpty()) {
        emit networkError(tr("保存路径不能为空"));
        return;
    }

    // 构建请求 URL
    QString url = m_baseUrl + API_MODEL_DOWNLOAD + modelName;

    // 记录当前请求类型
    m_currentRequestType = RequestType::DownloadModel;

    // 发起 GET 请求下载文件
    m_httpTool->downloadFile(url, savePath);

    LOG_DEBUG_STM("[模型下载] 发起请求：URL=" << url << "，保存路径=" << savePath);
}

void ModelApi::downloadModelJson(const QString& modelJson, const QString& savePath){
    LOG_DEBUG_STM("[DOWNLOAD] ModelApi::downloadModelJson 入口：modelJson=" << modelJson << "savePath=" << savePath);
    if (modelJson.isEmpty()) {
        emit networkError(tr("模型Json不能为空"));
        return;
    }
    if (savePath.isEmpty()) {
        emit networkError(tr("保存路径不能为空"));
        return;
    }

    // 构建请求 URL
    QString url = m_baseUrl + API_MODEL_DOWNLOAD + modelJson;

    // 记录当前请求类型
    m_currentRequestType = RequestType::DownloadJson;

    // 发起 GET 请求下载文件
    m_httpTool->downloadFile(url, savePath);

    LOG_DEBUG_STM("[模型JSON下载] 发起请求：URL=" << url << "，保存路径=" << savePath);
}


// HTTP 请求成功回调（训练启动/查询）
void ModelApi::onHttpRequestSuccess(const QByteArray& responseData, int statusCode)
{
    // 下载场景（模型文件 / 模型 JSON）由构造函数中的 lambda 独立转发为
    // downloadFinished / downloadJsonFinished，此处跳过，避免提前清空 m_currentRequestType
    if (m_currentRequestType == RequestType::DownloadModel ||
        m_currentRequestType == RequestType::DownloadJson) {
        return;
    }

    LOG_DEBUG_STM("[HTTP 成功] 状态码=" << statusCode << "，响应数据=" << QString(responseData));

    // 严格检查 HTTP 状态码（协议要求 200 正常返回）
    if (statusCode != 200) {
        emit networkError(tr("HTTP 状态码异常：%1").arg(statusCode));
        m_currentRequestType = RequestType::None;
        return;
    }
 
    // 记录进入时的类型，emit 过程中可能触发下游新请求（如 archResult → downloadModel）
    // 只有类型没变时才清 None，避免覆盖下游新请求的类型
    const RequestType enteredType = m_currentRequestType;

    // 根据请求类型解析响应
    switch (m_currentRequestType) {
    case RequestType::StartTrain: {
        TrainStartResponse response = parseStartTrainResponse(responseData);
        emit startTrainResult(response);
        break;
    }
    case RequestType::QueryTrain: {
        TrainQueryResponse response = parseQueryTrainResponse(responseData);
        emit queryTrainResult(response);
        break;
    }
    case RequestType::CreateDirTrain: {
        TrainStartResponse response = parseStartTrainResponse(responseData);
        emit createDirTrainResult(response);
        break;
    }
    case RequestType::QueryArch: {
        QString arch = parseArchResponse(responseData);
        emit archResult(arch);
        break;
    }
    default:
        break;
    }

    // 仅当类型仍为本次请求的类型时才清 None，避免覆盖下游同步发起的新请求类型
    if (m_currentRequestType == enteredType) {
        m_currentRequestType = RequestType::None;
    }
}

// HTTP 请求失败回调
void ModelApi::onHttpRequestFailed(const QString& errorMsg, int errorCode)
{
    // 下载场景（模型文件 / 模型 JSON）由构造函数中的 lambda 独立转发，此处跳过，避免提前清空 m_currentRequestType
    if (m_currentRequestType == RequestType::DownloadModel ||
        m_currentRequestType == RequestType::DownloadJson) {
        return;
    }

    LOG_DEBUG_STM("[HTTP 失败] 错误码=" << errorCode << "，错误信息=" << errorMsg);
    emit networkError(tr("[HTTP 失败] 错误码=%1，错误信息=%2").arg(errorCode).arg(errorMsg));
    m_currentRequestType = RequestType::None;
}

// 下载进度回调
void ModelApi::onHttpDownloadProgress(qint64 bytesReceived, qint64 bytesTotal)
{
    if(m_currentRequestType == RequestType::DownloadModel){
        emit downloadProgress(bytesReceived, bytesTotal);
    }
    if(m_currentRequestType == RequestType::DownloadJson){
        emit downloadJsonProgress(bytesReceived, bytesTotal);
    }
}

// 解析训练启动响应（严格匹配协议返回字段）
TrainStartResponse ModelApi::parseStartTrainResponse(const QByteArray& data)
{
    TrainStartResponse response;
    QJsonParseError jsonError;
    QJsonDocument doc = QJsonDocument::fromJson(data, &jsonError);

    // JSON 解析失败
    if (jsonError.error != QJsonParseError::NoError || !doc.isObject()) {
        response.code = -1;
        response.message = tr("响应解析失败：%1").arg(jsonError.errorString());
        return response;
    }

    QJsonObject obj = doc.object();
    // 解析字段（严格匹配协议中的 key：code、message）
    response.code = obj.contains("code") ? obj["code"].toInt() : -1;
    response.message = obj.contains("message") ? obj["message"].toString() : tr("未知错误");

    return response;
}

// 解析训练查询响应（严格匹配协议返回字段）
TrainQueryResponse ModelApi::parseQueryTrainResponse(const QByteArray& data)
{
    TrainQueryResponse response;
    QJsonParseError jsonError;
    QJsonDocument doc = QJsonDocument::fromJson(data, &jsonError);

    // JSON 解析失败
    if (jsonError.error != QJsonParseError::NoError || !doc.isObject()) {
        response.code = -1;
        response.message = tr("响应解析失败：%1").arg(jsonError.errorString());
        response.progress = 0;
        response.number = -1;
        return response;
    }

    QJsonObject obj = doc.object();
    // 解析字段（严格匹配协议中的 key：code、message、progress、number、model）
    response.task_id = obj.contains("task_id") ? obj["task_id"].toString() : "";
    response.code = obj.contains("code") ? obj["code"].toInt() : -1;
    response.message = obj.contains("message") ? obj["message"].toString() : tr("未知错误");
    response.progress = obj.contains("progress") ? obj["progress"].toInt() : 0;
    response.number = obj.contains("number") ? obj["number"].toInt() : -1;
    response.model_name = obj.contains("model_name") ? obj["model_name"].toString() : "";
    response.model_dir = obj.contains("model_dir") ? obj["model_dir"].toString() : "";
    
    return response;
}

// 解析硬件架构查询响应（返回 arch 字符串，解析失败兜底 "x5"）
QString ModelApi::parseArchResponse(const QByteArray& data)
{
    QJsonParseError jsonError;
    QJsonDocument doc = QJsonDocument::fromJson(data, &jsonError);
    if (jsonError.error != QJsonParseError::NoError || !doc.isObject()) {
        return "x5";
    }
    QJsonObject obj = doc.object();
    QString arch = obj.contains("arch") ? obj["arch"].toString() : "x5";
    return arch.isEmpty() ? "x5" : arch;
}
