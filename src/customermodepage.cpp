/*!
 * \Copyright   Copyright (C) 2013 Hefei Duyi Optoelectronic Technology Inc.\n
 *              All rights reserved.
 * \file        customermodepage.cpp
 * \brief       客户模式工作台（方案选择 / 精度调节 / 供料速度）源文件
 * \date        2026.11.27
 */
#include "customermodepage.h"
#include <QComboBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QSlider>
#include <QTimer>
#include <QEvent>
#include <QPainter>
#include <QShowEvent>
#include <QHideEvent>
#include <QSignalBlocker>
#include <QStorageInfo>
#include <QDir>
#include <QtMath>
#include <algorithm>
#include "common/myinputpanel.h"
#include "sqlitemgr.h"
#include "unilog.h"

/* ---------------- 页面样式 ---------------- */

/*! 卡片（规则卡 / 供料卡） */
static QString cardStyle()
{
    return QString("QFrame#card{"
                   "background:qlineargradient(x1:0,y1:0,x2:1,y2:1,"
                   "stop:0 rgba(22,58,82,150),stop:1 rgba(9,26,40,185));"
                   "border:1px solid rgba(79,209,232,56);border-radius:8px;}");
}

/*! 单条规则容器 */
static QString ruleBoxStyle()
{
    return QString("QFrame#ruleBox{"
                   "background:qlineargradient(x1:0,y1:0,x2:0,y2:1,"
                   "stop:0 rgba(11,32,48,140),stop:1 rgba(7,20,32,90));"
                   "border:1px solid rgba(79,209,232,26);border-radius:6px;}");
}

/*! 精度滑条（value 为 0 时滑块置灰） */
static QString ruleSliderStyle(bool zero)
{
    QString thumb = zero
        ? "qradialgradient(cx:0.35,cy:0.3,radius:0.8,fx:0.35,fy:0.3,"
          "stop:0 #EAFBFF,stop:0.58 #8FB6C6,stop:1 #40606F)"
        : "qradialgradient(cx:0.35,cy:0.3,radius:0.8,fx:0.35,fy:0.3,"
          "stop:0 #FFFFFF,stop:0.58 #7FF0FF,stop:1 #2A8FB0)";

    return QString("QSlider::groove:horizontal{height:8px;border-radius:4px;"
                   "border:1px solid rgba(79,209,232,72);"
                   "background:rgba(127,240,255,26);}"
                   "QSlider::sub-page:horizontal{border-radius:4px;"
                   "background:qlineargradient(x1:0,y1:0,x2:1,y2:0,"
                   "stop:0 #1B6E8C,stop:1 #7FF0FF);}"
                   "QSlider::handle:horizontal{width:18px;height:18px;margin:-6px 0;"
                   "border-radius:9px;background:%1;}").arg(thumb);
}

/*! 页签按钮 */
static QString tabStyle(bool on)
{
    if (on) {
        return QString("QPushButton{color:#F2FEFF;font-size:19px;"
                       "background:qlineargradient(x1:0,y1:0,x2:0,y2:1,"
                       "stop:0 rgba(20,58,84,242),stop:1 rgba(8,26,40,242));"
                       "border:2px solid #7FF0FF;border-radius:4px;}"
                       "QPushButton:disabled{color:#5F7F8F;"
                       "background:rgba(9,24,36,200);"
                       "border:1px solid rgba(79,209,232,34);}");
    }
    return QString("QPushButton{color:#D7EEF8;font-size:19px;"
                   "background:qlineargradient(x1:0,y1:0,x2:0,y2:1,"
                   "stop:0 rgba(17,44,64,230),stop:1 rgba(9,25,38,230));"
                   "border:1px solid rgba(79,209,232,72);border-radius:4px;}"
                   "QPushButton:disabled{color:#5F7F8F;"
                   "background:rgba(9,24,36,180);"
                   "border:1px solid rgba(79,209,232,30);}");
}

/*! 小方形加减按钮 */
static QString squareBtnStyle()
{
    return QString("QPushButton{color:#7FF0FF;font-size:18px;"
                   "background:qlineargradient(x1:0,y1:0,x2:0,y2:1,"
                   "stop:0 rgba(18,50,72,242),stop:1 rgba(9,26,40,242));"
                   "border:1px solid rgba(79,209,232,115);border-radius:4px;}"
                   "QPushButton:pressed{border:1px solid #7FF0FF;"
                   "background:rgba(20,70,96,242);}");
}

/*! 数值框 */
static QString valueBoxStyle(int fontSize)
{
    return QString("QLabel{color:#EAFBFF;font-size:%1px;"
                   "font-family:\"DejaVu Sans Mono\",monospace;"
                   "background:#0E2739;border:1px solid rgba(111,160,184,90);"
                   "border-radius:4px;padding-right:8px;}").arg(fontSize);
}

/* ---------------- 算法名称文字（与感度调节列表一致） ---------------- */

/*! 单色：红低 / 红高 / 绿低 ... */
static QString colorModeText(int colorMode)
{
    switch (colorMode) {
    case 0: return myLan.red + myLan.lower;
    case 1: return myLan.red + myLan.upper;
    case 2: return myLan.green + myLan.lower;
    case 3: return myLan.green + myLan.upper;
    case 4: return myLan.blue + myLan.lower;
    case 5: return myLan.blue + myLan.upper;
    default: return myLan.unknown;
    }
}

/*! 双色：红<绿 / 红>蓝 ... */
static QString colorPairText(int colorMode)
{
    switch (colorMode) {
    case 0: return myLan.red + "<" + myLan.green;
    case 1: return myLan.red + ">" + myLan.green;
    case 2: return myLan.red + "<" + myLan.blue;
    case 3: return myLan.red + ">" + myLan.blue;
    case 4: return myLan.green + "<" + myLan.blue;
    case 5: return myLan.green + ">" + myLan.blue;
    default: return myLan.unknown;
    }
}

/*! 复合/差分颜色：按 COLOR_OPT_* 编码（0黑 1红 2绿 3自动 4蓝 7白），与算法参数页一致 */
static QString colorText(int color)
{
    switch (color) {
    case COLOR_OPT_BLACK: return myLan.black;
    case COLOR_OPT_R:     return myLan.red;
    case COLOR_OPT_G:     return myLan.green;
    case COLOR_OPT_AUTO:  return myLan.automatic;
    case COLOR_OPT_B:     return myLan.blue;
    case COLOR_OPT_WHITE: return myLan.white;
    default: return myLan.unknown;
    }
}

/* ---------------- 通用文字/检测 ---------------- */

/*! 中英文文案：简体/繁体用中文，其余用英文 */
static QString cmText(int lang, const char* zh, const char* en)
{
    return ((lang == LANG_CHS) || (lang == LANG_CHT)) ? QString::fromUtf8(zh)
                                                      : QString::fromUtf8(en);
}

/*! 是否插入了U盘（系统盘为 eMMC，U盘枚举为 sd*） */
static bool cmUsbInserted()
{
    QDir sysBlock("/sys/block");
    return !sysBlock.entryList(QStringList() << "sd*",
                               QDir::Dirs | QDir::NoDotAndDotDot).isEmpty();
}

/*!
 * \brief 卡片头：左徽标（+可选模型名）  右 分页（上一页 ｜ x / y ｜ 下一页）
 */
static QWidget* makeCardHeader(QWidget* parent, const QString& chipText,
                               QLabel** modelLab, QLabel** pageLab,
                               myPushButton** prevBtn, myPushButton** nextBtn)
{
    QWidget* head = new QWidget(parent);
    head->setObjectName("cardHead");
    head->setAttribute(Qt::WA_StyledBackground, true);
    head->setFixedHeight(44);
    head->setStyleSheet("QWidget#cardHead{"
                        "background:qlineargradient(x1:0,y1:0,x2:0,y2:1,"
                        "stop:0 rgba(19,52,74,140),stop:1 rgba(10,28,40,64));"
                        "border:none;border-bottom:1px solid rgba(79,209,232,36);}");

    QHBoxLayout* lay = new QHBoxLayout(head);
    lay->setContentsMargins(14, 0, 14, 0);
    lay->setSpacing(10);

    QLabel* chip = new QLabel(chipText, head);
    chip->setFixedHeight(24);
    chip->setAlignment(Qt::AlignCenter);
    chip->setStyleSheet("QLabel{color:#0A2029;font-size:14px;font-weight:600;"
                        "background:qlineargradient(x1:0,y1:0,x2:0,y2:1,"
                        "stop:0 #9BF3FF,stop:1 #4FD1E8);"
                        "border-radius:12px;padding:0 11px;}");
    lay->addWidget(chip);

    if (modelLab != NULL) {
        QLabel* model = new QLabel("--", head);
        QFont mf = model->font();
        mf.setPixelSize(13);
        model->setFont(mf);
        model->setStyleSheet("QLabel{color:#9FD0E0;background:transparent;}");
        lay->addWidget(model);
        *modelLab = model;
    }

    lay->addStretch(1);

    myPushButton* prev = new myPushButton(cmText(struCnfg.nLang, "上一页", "PREV"), QIcon(), head);
    myPushButton* next = new myPushButton(cmText(struCnfg.nLang, "下一页", "NEXT"), QIcon(), head);
    QLabel* page = new QLabel("0 / 0", head);

    const QString pgStyle = QString(
        "QPushButton{color:#BCDDEB;font-size:14px;"
        "background:qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "stop:0 rgba(16,42,60,220),stop:1 rgba(7,22,34,220));"
        "border:1px solid rgba(79,209,232,56);border-radius:4px;}"
        "QPushButton:hover{border-color:rgba(127,240,255,160);color:#FFFFFF;}"
        "QPushButton:disabled{color:#3E5A68;border-color:rgba(79,209,232,24);}");

    prev->setFixedSize(84, 28);
    prev->setStyleSheet(pgStyle);
    next->setFixedSize(84, 28);
    next->setStyleSheet(pgStyle);

    page->setFixedWidth(58);
    page->setAlignment(Qt::AlignCenter);
    page->setStyleSheet("QLabel{color:#9FD0E0;background:transparent;"
                        "font-size:14px;font-family:\"DejaVu Sans Mono\",monospace;}");

    lay->addWidget(prev);
    lay->addWidget(page);
    lay->addWidget(next);

    *pageLab = page;
    *prevBtn = prev;
    *nextBtn = next;
    return head;
}

/* ---------------- 供料速度仪表盘 ---------------- */

FeedSpeedKnob::FeedSpeedKnob(QWidget* parent) :
    QWidget(parent),
    m_value(0)
{
    setFixedSize(224, 224);
}

void FeedSpeedKnob::setValue(int value)
{
    if (value < 0) value = 0;
    if (value > 100) value = 100;
    if (value == m_value) return;

    m_value = value;
    update();
}

int FeedSpeedKnob::getValue() const
{
    return m_value;
}

QSize FeedSpeedKnob::sizeHint() const
{
    return QSize(224, 224);
}

void FeedSpeedKnob::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const qreal scale = qMin(width(), height()) / 224.0;
    const QPointF c(width() / 2.0, height() / 2.0);
    const qreal rOut = 112.0 * scale;

    /* 外圈光晕 */
    QRadialGradient halo(c, rOut);
    halo.setColorAt(0.72, QColor(127, 240, 255, 0));
    halo.setColorAt(1.0, QColor(127, 240, 255, 26));
    p.setPen(Qt::NoPen);
    p.setBrush(halo);
    p.drawEllipse(c, rOut, rOut);

    /* 刻度环：45 格，每 5 格一条长刻度（起点 135°，扫过 270°） */
    for (int i = 0; i <= 45; i++) {
        const qreal deg = 135.0 + 270.0 * i / 45.0;
        const qreal rad = qDegreesToRadians(deg);
        const bool major = (i % 5 == 0);
        const qreal r1 = (major ? 88.0 : 93.0) * scale;
        const qreal r2 = 99.0 * scale;

        QPen pen(major ? QColor(127, 240, 255) : QColor(127, 240, 255, 66));
        pen.setWidthF(major ? 2.0 : 1.0);
        pen.setCapStyle(Qt::RoundCap);
        p.setPen(pen);
        p.drawLine(QPointF(c.x() + r1 * qCos(rad), c.y() + r1 * qSin(rad)),
                   QPointF(c.x() + r2 * qCos(rad), c.y() + r2 * qSin(rad)));
    }

    /* 进度轨道（270°，左下起顺时针） */
    const qreal rArc = 76.0 * scale;
    const QRectF arcRect(c.x() - rArc, c.y() - rArc, 2 * rArc, 2 * rArc);

    QPen trackPen(QColor(79, 209, 232, 40), 10.0 * scale);
    trackPen.setCapStyle(Qt::RoundCap);
    p.setPen(trackPen);
    p.setBrush(Qt::NoBrush);
    p.drawArc(arcRect, 225 * 16, -270 * 16);

    /* 实际进度弧 */
    if (m_value > 0) {
        QLinearGradient grad(arcRect.topLeft(), arcRect.bottomRight());
        grad.setColorAt(0.0, QColor(27, 110, 140));
        grad.setColorAt(0.55, QColor(79, 209, 232));
        grad.setColorAt(1.0, QColor(127, 240, 255));

        QPen arcPen(QBrush(grad), 10.0 * scale);
        arcPen.setCapStyle(Qt::RoundCap);
        p.setPen(arcPen);
        p.drawArc(arcRect, 225 * 16, int(-270.0 * m_value / 100.0 * 16));
    }

    /* 圆心面板 */
    const qreal rFace = 58.0 * scale;
    QRadialGradient faceGrad(c + QPointF(0, -0.12 * rFace), rFace * 1.15);
    faceGrad.setColorAt(0.0, QColor(22, 75, 102));
    faceGrad.setColorAt(0.62, QColor(12, 39, 57));
    faceGrad.setColorAt(1.0, QColor(6, 21, 32));
    p.setPen(QPen(QColor(79, 209, 232, 115), 1.5 * scale));
    p.setBrush(faceGrad);
    p.drawEllipse(c, rFace, rFace);

    p.setPen(QPen(QColor(127, 240, 255, 36), 1.0 * scale));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(c, 49.0 * scale, 49.0 * scale);

    /* 圆心文字 */
    QFont f = font();
    f.setPixelSize(qMax(10, int(17 * scale)));
    p.setFont(f);
    p.setPen(QColor(234, 251, 255));
    QRectF titleRect(c.x() - rFace, c.y() - 22 * scale, 2 * rFace, 24 * scale);
    p.drawText(titleRect, int(Qt::AlignHCenter | Qt::AlignBottom), myLan.feeder_speed);

    f.setPixelSize(qMax(8, int(11 * scale)));
    p.setFont(f);
    p.setPen(QColor(95, 142, 163));
    QRectF subRect(c.x() - rFace, c.y() + 4 * scale, 2 * rFace, 18 * scale);
    p.drawText(subRect, int(Qt::AlignHCenter | Qt::AlignTop), "FEED SPEED");
}

/* ---------------- 客户模式页面 ---------------- */

CustomerModePage::CustomerModePage(QWidget* parent) :
    QWidget(parent),
    m_schemeCombo(NULL),
    m_tabLay(NULL),
    m_ruleGrid(NULL),
    m_curTab(0),
    m_rulePageLab(NULL),
    m_rulePrev(NULL),
    m_ruleNext(NULL),
    m_rulePage(0),
    m_modelLab(NULL),
    m_clsPageLab(NULL),
    m_clsPrev(NULL),
    m_clsNext(NULL),
    m_clsPage(0),
    m_clsCount(0),
    m_knob(NULL),
    m_feedValLab(NULL),
    m_statusTimer(NULL)
{
    for (int i = 0; i < 8; i++) {
        m_statVal[i] = NULL;
    }

    createPage();

    /* 设备状态监测：页面可见时每秒刷新 */
    m_statusTimer = new QTimer(this);
    m_statusTimer->setInterval(1000);
    connect(m_statusTimer, &QTimer::timeout, this, &CustomerModePage::updateDeviceStatus);

    refreshPage();
}

void CustomerModePage::createPage()
{
    setObjectName("customerModePage");
    setAttribute(Qt::WA_StyledBackground, true);
    setStyleSheet("#customerModePage{"
                  "background:qlineargradient(x1:0,y1:0,x2:0,y2:1,"
                  "stop:0 rgba(10,32,48,255),stop:1 rgba(4,12,20,255));}");

    QVBoxLayout* rootLay = new QVBoxLayout(this);
    rootLay->setContentsMargins(8, 6, 8, 6);
    rootLay->setSpacing(8);

    /* ---------- 页签 ---------- */
    QWidget* tabWrap = new QWidget(this);
    tabWrap->setFixedHeight(56);

    QHBoxLayout* tabOuter = new QHBoxLayout(tabWrap);
    tabOuter->setContentsMargins(0, 0, 0, 0);
    tabOuter->setSpacing(12);
    tabOuter->addStretch();
    m_tabLay = new QHBoxLayout;
    m_tabLay->setContentsMargins(0, 0, 0, 0);
    m_tabLay->setSpacing(12);
    tabOuter->addLayout(m_tabLay);
    tabOuter->addStretch();

    rootLay->addWidget(tabWrap);

    /* ---------- 方案选择行 ---------- */
    QWidget* schemeRow = new QWidget(this);
    schemeRow->setFixedHeight(44);

    QHBoxLayout* schemeLay = new QHBoxLayout(schemeRow);
    schemeLay->setContentsMargins(4, 0, 4, 0);
    schemeLay->setSpacing(14);

    myLabel* schemeLab = new myLabel(myLan.schemeNew_select, schemeRow);
    QFont labFont = schemeLab->font();
    labFont.setPixelSize(19);
    schemeLab->setFont(labFont);
    schemeLab->setStyleSheet("color:#DCEFF8;background:transparent;");
    schemeLab->setMinimumWidth(90);
    schemeLay->addWidget(schemeLab);

    m_schemeCombo = new QComboBox(schemeRow);
    m_schemeCombo->setFixedHeight(40);
    m_schemeCombo->setFont(labFont);
    m_schemeCombo->setStyleSheet(
        "QComboBox{color:#EAFBFF;font-size:18px;padding-left:14px;"
        "background:qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "stop:0 rgba(14,39,57,242),stop:1 rgba(8,22,34,242));"
        "border:1px solid rgba(79,209,232,76);border-radius:6px;}"
        "QComboBox::drop-down{width:36px;border:none;}"
        "QComboBox QAbstractItemView{background:#0E2739;color:#EAFBFF;"
        "border:1px solid rgba(79,209,232,90);selection-background-color:#1B6E8C;"
        "font-size:18px;outline:none;}");
    schemeLay->addWidget(m_schemeCombo, 1);

    rootLay->addWidget(schemeRow);

    /* ---------- 主体：左规则卡 + 右供料卡 ---------- */
    QHBoxLayout* mainLay = new QHBoxLayout;
    mainLay->setContentsMargins(0, 0, 0, 0);
    mainLay->setSpacing(12);

    /* 左列：上=当前配置项（高度与右侧供料卡一致）  下=深度学习类别 */
    QWidget* leftCol = new QWidget(this);
    QVBoxLayout* leftLay = new QVBoxLayout(leftCol);
    leftLay->setContentsMargins(0, 0, 0, 0);
    leftLay->setSpacing(12);

    /* 上：规则卡片（当前配置项） */
    QFrame* rulesCard = new QFrame(leftCol);
    rulesCard->setObjectName("card");
    rulesCard->setStyleSheet(cardStyle());
    rulesCard->setFixedHeight(320);

    QVBoxLayout* rulesCardLay = new QVBoxLayout(rulesCard);
    rulesCardLay->setContentsMargins(0, 0, 0, 0);
    rulesCardLay->setSpacing(0);

    rulesCardLay->addWidget(makeCardHeader(rulesCard,
        cmText(struCnfg.nLang, "智能算法", "SMART"), NULL,
        &m_rulePageLab, &m_rulePrev, &m_ruleNext));

    QWidget* ruleGridWrap = new QWidget(rulesCard);
    m_ruleGrid = new QGridLayout(ruleGridWrap);
    m_ruleGrid->setContentsMargins(14, 8, 14, 8);
    m_ruleGrid->setHorizontalSpacing(18);
    m_ruleGrid->setVerticalSpacing(6);
    rulesCardLay->addWidget(ruleGridWrap, 1);

    for (int i = 0; i < 14; i++) {
        RuleRow& row = m_rules[i];
        row.arith = -1;
        row.type = 0;

        QFrame* box = new QFrame(ruleGridWrap);
        box->setObjectName("ruleBox");
        box->setStyleSheet(ruleBoxStyle());
        /* 行高固定，不随卡片高度拉伸 */
        box->setFixedHeight(62);

        QVBoxLayout* boxLay = new QVBoxLayout(box);
        boxLay->setContentsMargins(8, 4, 8, 4);
        boxLay->setSpacing(3);

        QLabel* nameLab = new QLabel(box);
        QFont nameFont = nameLab->font();
        nameFont.setPixelSize(15);
        nameLab->setFont(nameFont);
        nameLab->setStyleSheet("color:#9FC6D8;background:transparent;");
        boxLay->addWidget(nameLab);

        QHBoxLayout* ctlLay = new QHBoxLayout;
        ctlLay->setContentsMargins(0, 0, 0, 0);
        ctlLay->setSpacing(8);

        myPushButton* minusBtn = new myPushButton(QString::fromUtf8("−"), QIcon(), box);
        minusBtn->setFixedSize(28, 28);
        minusBtn->setStyleSheet(squareBtnStyle());
        ctlLay->addWidget(minusBtn);

        QSlider* slider = new QSlider(Qt::Horizontal, box);
        slider->setRange(0, 100);
        slider->setFixedHeight(22);
        slider->setStyleSheet(ruleSliderStyle(true));
        ctlLay->addWidget(slider, 1);

        myPushButton* plusBtn = new myPushButton(QString::fromUtf8("＋"), QIcon(), box);
        plusBtn->setFixedSize(28, 28);
        plusBtn->setStyleSheet(squareBtnStyle());
        ctlLay->addWidget(plusBtn);

        QLabel* valLab = new QLabel("0", box);
        QFont valFont = valLab->font();
        valFont.setPixelSize(15);
        valLab->setFont(valFont);
        valLab->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        valLab->setFixedSize(88, 28);
        valLab->setStyleSheet(valueBoxStyle(15));
        /* 点击数值框可直接编辑（表达式与感度调节一致） */
        valLab->installEventFilter(this);
        ctlLay->addWidget(valLab);

        boxLay->addLayout(ctlLay);

        row.box = box;
        row.nameLab = nameLab;
        row.slider = slider;
        row.valLab = valLab;
        row.minusBtn = minusBtn;
        row.plusBtn = plusBtn;

        m_ruleGrid->addWidget(box, i / 2, i % 2);

        /* 滑条拖动只刷新数值显示，松手才下发 */
        connect(slider, &QSlider::valueChanged, this, [this, i](int v) {
            updateRuleValueView(i, sliderToRaw(i, v));
        });
        connect(slider, &QSlider::sliderReleased, this, [this]() {
            onRuleSliderReleasedSlt();
        });
        connect(minusBtn, &QPushButton::clicked, this, [this, i]() {
            const int nStep = qMax(1, qRound(ruleRawMax(i) / 100.0));
            applyRuleRawValue(i, ruleRawValue(i) - nStep);
        });
        connect(plusBtn, &QPushButton::clicked, this, [this, i]() {
            const int nStep = qMax(1, qRound(ruleRawMax(i) / 100.0));
            applyRuleRawValue(i, ruleRawValue(i) + nStep);
        });
    }

    /* 行高固定：多余高度留在卡片底部，不拉伸各行 */
    m_ruleGrid->setRowStretch(7, 1);

    /* 下：深度学习类别卡片（两栏 + 滑条调精度） */
    QFrame* clsCard = new QFrame(leftCol);
    clsCard->setObjectName("card");
    clsCard->setStyleSheet(cardStyle());

    QVBoxLayout* clsCardLay = new QVBoxLayout(clsCard);
    clsCardLay->setContentsMargins(0, 0, 0, 0);
    clsCardLay->setSpacing(0);

    clsCardLay->addWidget(makeCardHeader(clsCard,
        cmText(struCnfg.nLang, "深度学习", "DEEP LEARNING"), &m_modelLab,
        &m_clsPageLab, &m_clsPrev, &m_clsNext));

    QWidget* clsWrap = new QWidget(clsCard);
    QGridLayout* clsGrid = new QGridLayout(clsWrap);
    clsGrid->setContentsMargins(14, 8, 14, 10);
    clsGrid->setHorizontalSpacing(12);
    clsGrid->setVerticalSpacing(8);

    for (int i = 0; i < MODEL_MAX_CLS_NUM; i++) {
        QFrame* box = new QFrame(clsWrap);
        box->setObjectName("ruleBox");
        box->setStyleSheet(ruleBoxStyle());
        box->setFixedHeight(56);

        QHBoxLayout* lay = new QHBoxLayout(box);
        lay->setContentsMargins(10, 4, 10, 4);
        lay->setSpacing(8);

        myPushButton* chk = new myPushButton("", QIcon(), box);
        chk->setFixedSize(22, 22);
        chk->setCheckable(true);
        chk->setTechCheckBoxStyle(false);
        lay->addWidget(chk);

        QLabel* nameLab = new QLabel(box);
        QFont nameFont = nameLab->font();
        nameFont.setPixelSize(14);
        nameLab->setFont(nameFont);
        nameLab->setStyleSheet("color:#DDF4FF;background:transparent;");
        nameLab->setMinimumWidth(66);
        nameLab->setMaximumWidth(112);
        lay->addWidget(nameLab);

        myPushButton* minusBtn = new myPushButton(QString::fromUtf8("−"), QIcon(), box);
        minusBtn->setFixedSize(24, 24);
        minusBtn->setStyleSheet(squareBtnStyle());
        lay->addWidget(minusBtn);

        QSlider* slider = new QSlider(Qt::Horizontal, box);
        slider->setRange(0, 100);
        slider->setFixedHeight(20);
        slider->setMinimumWidth(36);
        slider->setStyleSheet(ruleSliderStyle(true));
        lay->addWidget(slider, 1);

        QLabel* valLab = new QLabel("0", box);
        QFont valFont = valLab->font();
        valFont.setPixelSize(14);
        valLab->setFont(valFont);
        valLab->setAlignment(Qt::AlignCenter);
        valLab->setFixedSize(50, 26);
        valLab->setStyleSheet(valueBoxStyle(14));
        lay->addWidget(valLab);

        myPushButton* plusBtn = new myPushButton(QString::fromUtf8("＋"), QIcon(), box);
        plusBtn->setFixedSize(24, 24);
        plusBtn->setStyleSheet(squareBtnStyle());
        lay->addWidget(plusBtn);

        m_cls[i].box = box;
        m_cls[i].chk = chk;
        m_cls[i].nameLab = nameLab;
        m_cls[i].slider = slider;
        m_cls[i].valLab = valLab;
        m_cls[i].minusBtn = minusBtn;
        m_cls[i].plusBtn = plusBtn;

        clsGrid->addWidget(box, i / 2, i % 2);
        box->hide();

        connect(slider, &QSlider::valueChanged, this, [this, i](int v) {
            if (i < m_clsCount) m_cls[i].valLab->setText(QString::number(v));
        });
        connect(slider, &QSlider::sliderReleased, this, [this, i]() {
            applyClsValue(i, m_cls[i].slider->value());
        });
        connect(minusBtn, &QPushButton::clicked, this, [this, i]() {
            applyClsValue(i, m_cls[i].slider->value() - 5);
        });
        connect(plusBtn, &QPushButton::clicked, this, [this, i]() {
            applyClsValue(i, m_cls[i].slider->value() + 5);
        });
        connect(chk, &QPushButton::clicked, this, [this, i]() {
            applyClsApply(i, m_cls[i].chk->isChecked());
        });
    }
    clsGrid->setRowStretch(2, 1);

    clsCardLay->addWidget(clsWrap, 1);

    leftLay->addWidget(rulesCard, 0);
    leftLay->addWidget(clsCard, 1);
    mainLay->addWidget(leftCol, 1);

    /* 右列：供料速度卡 + 设备状态卡，两块独立背景板 */
    QWidget* rightCol = new QWidget(this);
    rightCol->setFixedWidth(252);
    QVBoxLayout* rightLay = new QVBoxLayout(rightCol);
    rightLay->setContentsMargins(0, 0, 0, 0);
    rightLay->setSpacing(12);

    /* 上：供料速度卡片 */
    QFrame* feedCard = new QFrame(rightCol);
    feedCard->setObjectName("card");
    feedCard->setStyleSheet(cardStyle());
    feedCard->setFixedWidth(252);
    feedCard->setFixedHeight(320);      /* 与左侧「当前配置项」卡等高 */

    QVBoxLayout* feedLay = new QVBoxLayout(feedCard);
    feedLay->setContentsMargins(12, 10, 12, 10);
    feedLay->setSpacing(0);

    m_knob = new FeedSpeedKnob(feedCard);
    feedLay->addWidget(m_knob, 0, Qt::AlignHCenter);

    /* 加减按钮与数值框紧贴圆盘下方 */
    feedLay->addSpacing(6);

    QHBoxLayout* feedCtlLay = new QHBoxLayout;
    feedCtlLay->setContentsMargins(0, 0, 0, 0);
    feedCtlLay->setSpacing(12);
    feedCtlLay->addStretch();

    myPushButton* feedMinus = new myPushButton(QString::fromUtf8("−"), QIcon(), feedCard);
    feedMinus->setFixedSize(28, 28);
    feedMinus->setStyleSheet(squareBtnStyle());
    feedCtlLay->addWidget(feedMinus);

    m_feedValLab = new QLabel("0%", feedCard);
    QFont feedFont = m_feedValLab->font();
    feedFont.setPixelSize(19);
    m_feedValLab->setFont(feedFont);
    m_feedValLab->setAlignment(Qt::AlignCenter);
    m_feedValLab->setFixedSize(96, 34);
    m_feedValLab->setStyleSheet(
        "QLabel{color:#7FF0FF;font-size:19px;"
        "font-family:\"DejaVu Sans Mono\",monospace;"
        "background:#0E2739;border:1px solid rgba(79,209,232,90);"
        "border-radius:5px;}");
    m_feedValLab->installEventFilter(this);   // 点击数值框直接编辑
    feedCtlLay->addWidget(m_feedValLab);

    myPushButton* feedPlus = new myPushButton(QString::fromUtf8("＋"), QIcon(), feedCard);
    feedPlus->setFixedSize(28, 28);
    feedPlus->setStyleSheet(squareBtnStyle());
    feedCtlLay->addWidget(feedPlus);

    feedCtlLay->addStretch();
    feedLay->addLayout(feedCtlLay);

    rightLay->addWidget(feedCard, 0);

    /* 下：设备状态监测卡片（独立背景板） */
    QFrame* statCard = new QFrame(rightCol);
    statCard->setObjectName("card");
    statCard->setStyleSheet(cardStyle());
    statCard->setFixedWidth(252);

    QVBoxLayout* statLay = new QVBoxLayout(statCard);
    statLay->setContentsMargins(10, 6, 10, 6);
    statLay->setSpacing(0);

    /* ---------- 设备状态监测 ---------- */
    QGridLayout* statGrid = new QGridLayout;
    statGrid->setContentsMargins(0, 0, 0, 0);
    statGrid->setHorizontalSpacing(6);
    statGrid->setVerticalSpacing(4);

    const QString statKeys[8] = {
        cmText(struCnfg.nLang, "气压状态", "AIR"),
        cmText(struCnfg.nLang, "供料状态", "FEED"),
        cmText(struCnfg.nLang, "喷阀状态", "VALVE"),
        cmText(struCnfg.nLang, "皮带1状态", "BELT1"),
        cmText(struCnfg.nLang, "温度监控", "TEMP"),
        cmText(struCnfg.nLang, "通信报警", "COMM"),
        cmText(struCnfg.nLang, "U盘", "USB"),
        cmText(struCnfg.nLang, "硬盘", "DISK")
    };

    for (int i = 0; i < 8; i++) {
        QFrame* box = new QFrame(statCard);
        box->setMinimumHeight(34);
        box->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
        box->setStyleSheet("QFrame{background:rgba(12,34,50,140);"
                           "border:1px solid rgba(79,209,232,42);border-radius:6px;}");

        QVBoxLayout* boxLay = new QVBoxLayout(box);
        boxLay->setContentsMargins(7, 2, 7, 2);
        boxLay->setSpacing(1);

        QLabel* keyLab = new QLabel(statKeys[i], box);
        QFont keyFont = keyLab->font();
        keyFont.setPixelSize(10);
        keyLab->setFont(keyFont);
        keyLab->setStyleSheet("color:#7FA6B8;background:transparent;");

        QLabel* valLab = new QLabel("--", box);
        QFont valFont = valLab->font();
        valFont.setPixelSize(14);
        valFont.setBold(true);
        valLab->setFont(valFont);
        valLab->setStyleSheet("color:#5F8EA3;background:transparent;");

        boxLay->addWidget(keyLab);
        boxLay->addWidget(valLab);

        m_statVal[i] = valLab;
        statGrid->addWidget(box, i / 2, i % 2);
    }
    statLay->addLayout(statGrid);
    rightLay->addWidget(statCard, 1);

    mainLay->addWidget(rightCol);

    rootLay->addLayout(mainLay, 1);

    /* 槽函数 */
    connect(m_schemeCombo, SIGNAL(currentIndexChanged(int)),
            this, SLOT(onSchemeChangedSlt(int)));
    connect(feedMinus, &QPushButton::clicked, this, &CustomerModePage::onFeedMinusClickedSlt);
    connect(feedPlus, &QPushButton::clicked, this, &CustomerModePage::onFeedPlusClickedSlt);

    /* 上下两块的独立分页 */
    if (m_rulePrev != NULL && m_ruleNext != NULL) {
        connect(m_rulePrev, &QPushButton::clicked, this, &CustomerModePage::onRulePagePrevSlt);
        connect(m_ruleNext, &QPushButton::clicked, this, &CustomerModePage::onRulePageNextSlt);
    }
    if (m_clsPrev != NULL && m_clsNext != NULL) {
        connect(m_clsPrev, &QPushButton::clicked, this, &CustomerModePage::onClsPagePrevSlt);
        connect(m_clsNext, &QPushButton::clicked, this, &CustomerModePage::onClsPageNextSlt);
    }
}

/*!
 * \brief 进入页面时刷新（其他页面改过的参数在这里同步）
 */
void CustomerModePage::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    refreshPage();
    updateDeviceStatus();
    if (m_statusTimer != NULL) {
        m_statusTimer->start();
    }
}

void CustomerModePage::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    if (m_statusTimer != NULL) {
        m_statusTimer->stop();
    }
}

/*!
 * \brief 刷新整个页面
 */
void CustomerModePage::refreshPage()
{
    refreshSchemeCombo();
    refreshTabBar();
    refreshRules();
    refreshClsRows();
    refreshFeed();
}

/*!
 * \brief 刷新方案下拉：与「方案选择」页的已有方案一一对应
 */
void CustomerModePage::refreshSchemeCombo()
{
    if (m_schemeCombo == NULL) return;

    m_schemeCombo->blockSignals(true);
    m_schemeCombo->clear();

    for (int i = 0; i < struCnfg.nProfileTotal && i < MAX_PROFILE; i++) {
        QString name = QString::fromLocal8Bit(struCnfg.struProfileIndex[i].sMaterialName);
        m_schemeCombo->addItem(QString("%1-%2").arg(i + 1).arg(name));
    }

    if (struCnfg.nProfile >= 0 && struCnfg.nProfile < m_schemeCombo->count()) {
        m_schemeCombo->setCurrentIndex(struCnfg.nProfile);
    }
    m_schemeCombo->blockSignals(false);
}

/*!
 * \brief 刷新页签：当前方案的识别组（第几次 × 前后视）
 */
void CustomerModePage::refreshTabBar()
{
    if (m_tabLay == NULL) return;

    m_tabLevel.clear();
    m_tabGroup.clear();

    for (int lv = 0; lv < struCnfg.nLevelTotal && lv < MAX_LEVEL; lv++) {
        int nTotal = struCnfg.struLevelInfo[lv].nIdentifyGroupTotal;
        if (nTotal > MAX_GROUP_IDTNTIFY) nTotal = MAX_GROUP_IDTNTIFY;
        for (int gp = 0; gp < nTotal; gp++) {
            m_tabLevel.append(lv);
            m_tabGroup.append(gp);
        }
    }
    if (m_tabLevel.isEmpty()) {
        m_tabLevel.append(0);
        m_tabGroup.append(0);
    }

    const int nTabTotal = m_tabLevel.size();

    /* 按需创建页签按钮 */
    while (m_tabs.size() < nTabTotal) {
        const int idx = m_tabs.size();
        myPushButton* btn = new myPushButton(QString(""), QIcon(), this);
        btn->setFixedHeight(40);
        m_tabLay->addWidget(btn);
        m_tabs.append(btn);
        connect(btn, &QPushButton::clicked, this, [this, idx]() {
            selectTab(idx);
        });
    }

    /* 页签宽度按数量均分整行：原来固定 180 宽，识别组多于一屏时整行超出容器，
       相邻页签被挤压、相互遮挡，这里按可用宽度与间距实时计算 */
    const int nPageW = (width() > 200) ? width() : 1008;
    const int nAvail = nPageW - 16;                     // 扣掉页面左右边距
    const int nGap = (nTabTotal >= 7) ? 8 : 12;
    int nTabW = (nAvail - nGap * (nTabTotal - 1)) / nTabTotal;
    nTabW = qBound(88, nTabW, 180);
    m_tabLay->setSpacing(nGap);

    if (m_curTab >= nTabTotal) m_curTab = 0;
    if (m_curTab < 0) m_curTab = 0;

    for (int i = 0; i < m_tabs.size(); i++) {
        if (i >= nTabTotal) {
            m_tabs[i]->hide();
            continue;
        }

        const int gp = m_tabGroup[i];
        QString name = myString.sIdentifyGroupName[m_tabLevel[i]][gp];
        if (name.isEmpty()) {
            name = QString("%1-%2").arg(m_tabLevel[i] + 1).arg(gp + 1);
        }
        m_tabs[i]->setFixedSize(nTabW, 40);
        m_tabs[i]->setText(name);
        m_tabs[i]->show();

        /* 与算法选择/感度调节页一致：非独立模式下只允许编辑首个识别组 */
        bool bEnable = true;
        switch (struCnfp.nMatAssembleMode) {
        case PARAMS_ALL_SAME:
            bEnable = (i == 0);
            break;
        case PARAMS_FRONT_REAR_SAME:
            bEnable = (i % 2 == 0);
            break;
        case PARAMS_FIRST_SECOND_SAME:
            bEnable = (gp < 2);
            break;
        default:
            bEnable = true;
            break;
        }
        m_tabs[i]->setEnabled(bEnable);
    }

    /* 当前页签被置灰时回到第一个可编辑页签 */
    if (m_curTab < m_tabs.size() && !m_tabs[m_curTab]->isEnabled()) {
        m_curTab = 0;
    }

    for (int i = 0; i < nTabTotal; i++) {
        m_tabs[i]->setStyleSheet(tabStyle(i == m_curTab));
    }
}

/*!
 * \brief 切换识别组页签
 */
void CustomerModePage::selectTab(int index)
{
    if (index < 0 || index >= m_tabLevel.size()) return;
    if (index < m_tabs.size() && !m_tabs[index]->isEnabled()) return;
    if (index == m_curTab) return;

    m_curTab = index;
    refreshTabBar();
    refreshRules();
    refreshClsRows();
}

/*!
 * \brief 当前页签对应的层（第几次）
 */
int CustomerModePage::curLevel() const
{
    return m_tabLevel.value(m_curTab, 0);
}

/*!
 * \brief 当前页签对应的识别组
 */
int CustomerModePage::curGroup() const
{
    return m_tabGroup.value(m_curTab, 0);
}

/*!
 * \brief 刷新左侧规则：按当前识别组已使能的算法动态生成，最多 14 条
 */
void CustomerModePage::refreshRules()
{
    if (m_ruleGrid == NULL) return;

    const int lv = curLevel();
    const int gp = curGroup();

    /* 候选顺序与感度调节保持一致：单色1/单色2/双色1/双色2/形状/长度/大小1/大小2/差分，其后为智能 */
    const int order[] = {
        ARITH_GREY_A, ARITH_GREY_B, ARITH_DISCOLOR_A, ARITH_DISCOLOR_B,
        ARITH_SHAPE, ARITH_SHAPE_LENGTH, ARITH_SCALE, ARITH_SCALE_B, ARITH_CROSS,
        ARITH_INTEL_A, ARITH_INTEL_B, ARITH_INTEL_C, ARITH_INTEL_D
    };
    const int nOrder = sizeof(order) / sizeof(order[0]);

    m_showArith.clear();
    m_showType.clear();
    for (int i = 0; i < nOrder; i++) {
        const int arith = order[i];
        if (myFlow.getArithEnable(lv, gp, arith) != 1) continue;

        /* 0=通用精度 1=智能精度 2=大小A灵敏度 3=大小B灵敏度 4=形状灵敏度 5=长度灵敏度 */
        int type = 0;
        if (arith == ARITH_SCALE) {
            type = 2;
        } else if (arith == ARITH_SCALE_B) {
            type = 3;
        } else if (arith == ARITH_SHAPE) {
            type = 4;
        } else if (arith == ARITH_SHAPE_LENGTH) {
            type = 5;
        } else if (arith >= ARITH_INTEL_A) {
            type = 1;
        }

        m_showArith.append(arith);
        m_showType.append(type);
    }

    m_rulePage = 0;
    for (int r = 0; r < 14; r++) {
        RuleRow& row = m_rules[r];
        if (r >= m_showArith.size()) {
            row.arith = -1;
            continue;
        }

        row.arith = m_showArith[r];
        row.type = m_showType[r];
        row.nameLab->setText(ruleDisplayName(r));

        updateRuleView(r);
    }

    updateRulePage();
}

/*!
 * \brief 规则标题：与感度调节列表的显示文字一致（杂质名 + 算法 + 颜色/模式）
 */
QString CustomerModePage::ruleDisplayName(int row) const
{
    if (row < 0 || row >= m_showArith.size()) return QString();

    const int lv = curLevel();
    const int gp = curGroup();
    const int arith = m_showArith[row];
    const int type = m_showType[row];
    const stu_group_identify& gi = struCnfp.struGroupIdentify[lv][gp];

    const QString sAlgo = myString.sArithmeticName[arith];
    QString sName;
    QString sDetail;

    switch (type) {
    case 0:
        if (arith == ARITH_CROSS) {
            sName = QString::fromLocal8Bit(gi.struCross.sName);
            sDetail = colorText(gi.struCross.nColor);
        } else {
            const int nColor = (arith <= ARITH_GREY_B)
                    ? gi.struGreyColor[arith].nColor / 2
                    : gi.struGreyColor[arith].nDiscolor;
            const int nMode = gi.struGreyColor[arith].nMode;
            sName = QString::fromLocal8Bit(gi.struGreyColor[arith].sName);
            sDetail = (arith <= ARITH_GREY_B) ? colorModeText(2 * nColor + nMode)
                                              : colorPairText(2 * nColor + nMode);
        }
        break;
    case 1:
        sName = QString::fromLocal8Bit(gi.struIntel[arith - ARITH_INTEL_A].sName);
        break;
    case 2:
        sName = QString::fromLocal8Bit(gi.struScale[0].sName);
        sDetail = (gi.struScale[0].nMode == 0) ? myLan.sort_small : myLan.sort_big;
        break;
    case 3:
        sName = QString::fromLocal8Bit(gi.struScale[1].sName);
        sDetail = (gi.struScale[1].nMode == 0) ? myLan.sort_small : myLan.sort_big;
        break;
    case 4:
        sName = QString::fromLocal8Bit(gi.struShape.sName);
        sDetail = (gi.struShape.nMode == 0) ? myLan.sort_circular : myLan.sort_long;
        break;
    case 5:
        sName = QString::fromLocal8Bit(gi.struShape.sLengthName);
        sDetail = (gi.struShape.nLengthMode == 0) ? myLan.sort_short : myLan.sort_long;
        break;
    default:
        break;
    }

    if (sName.isEmpty()) {
        return sAlgo;
    }
    if (sDetail.isEmpty()) {
        return QString("%1 ( %2 )").arg(sName).arg(sAlgo);
    }
    return QString("%1 ( %2 - %3 )").arg(sName).arg(sAlgo).arg(sDetail);
}

/*!
 * \brief 实际值上限：精度类 = 行数×列数；复合 = 灵敏度 1000（0.1% 单位）；大小类 = 传感器满量程；形状/长度 = 0.1% 单位
 */
int CustomerModePage::ruleRawMax(int row) const
{
    if (row < 0 || row >= m_showArith.size()) return 100;

    const int arith = m_showArith[row];
    const int type = m_showType[row];

    /* 形状/长度：参数按 0.1% 存储（0~1000） */
    if (type == 4 || type == 5) {
        return 1000;
    }

    /* 大小算法：灵敏度取传感器满量程，与感度调节页一致 */
    if (type == 2 || type == 3) {
        return (struCnfc.nSensorType == SENSOR_T_2566) ? 4095 : 65535;
    }

    const int lv = curLevel();
    const int gp = curGroup();
    const stu_group_identify& gi = struCnfp.struGroupIdentify[lv][gp];

    int nRow = 0;
    int nColumn = 0;

    /* 复合调整的是精度（灵敏度），0~100.0%，内部按 0.1% 存 */
    if (arith == ARITH_CROSS) {
        return 1000;
    }

    if (type == 1) {
        nRow = gi.struIntel[arith - ARITH_INTEL_A].nRow;
        nColumn = gi.struIntel[arith - ARITH_INTEL_A].nColumn;
    } else {
        nRow = gi.struGreyColor[arith].nRow;
        nColumn = gi.struGreyColor[arith].nColumn;
    }

    const int nMax = nRow * nColumn;
    return (nMax > 0) ? nMax : 100;
}

/*!
 * \brief 滑条上限：统一 100 档，每档 = 最大量程的 1%
 */
int CustomerModePage::ruleSliderMax(int row) const
{
    Q_UNUSED(row);
    return 100;
}

/*!
 * \brief 滑条值 -> 实际值（1 档 = 满量程 1%）
 */
int CustomerModePage::sliderToRaw(int row, int value) const
{
    if (row < 0 || row >= m_showType.size()) return value;

    const int nRawMax = ruleRawMax(row);
    return qRound(value * nRawMax / 100.0);
}

/*!
 * \brief 实际值 -> 滑条值
 */
int CustomerModePage::rawToSlider(int row, int rawValue) const
{
    if (row < 0 || row >= m_showType.size()) return rawValue;

    const int nRawMax = ruleRawMax(row);
    if (nRawMax <= 0) return 0;
    return qRound(rawValue * 100.0 / nRawMax);
}

/*!
 * \brief 当前实际值
 */
int CustomerModePage::ruleRawValue(int row) const
{
    if (row < 0 || row >= m_showArith.size()) return 0;

    const int lv = curLevel();
    const int gp = curGroup();
    const int arith = m_showArith[row];
    const int type = m_showType[row];

    const stu_group_identify& gi = struCnfp.struGroupIdentify[lv][gp];

    if (type == 2) return gi.struScale[0].nValue;
    if (type == 3) return gi.struScale[1].nValue;
    if (type == 4) return (gi.struShape.nMode == 0) ? gi.struShape.nAreaMax : gi.struShape.nAreaMin;
    if (type == 5) return (gi.struShape.nLengthMode == 0) ? gi.struShape.nLengthMin : gi.struShape.nLengthMax;
    if (type == 1) return gi.struIntel[arith - ARITH_INTEL_A].nPercent;
    if (arith == ARITH_CROSS) return gi.struCross.nSens;
    return gi.struGreyColor[arith].nPercent;
}

/*!
 * \brief 按参数刷新该行的滑条与数值
 */
void CustomerModePage::updateRuleView(int row)
{
    if (row < 0 || row >= 14 || m_rules[row].arith < 0) return;

    const int nRaw = ruleRawValue(row);
    int nSliderVal = rawToSlider(row, nRaw);
    if (nSliderVal < 0) nSliderVal = 0;
    if (nSliderVal > ruleSliderMax(row)) nSliderVal = ruleSliderMax(row);

    QSlider* slider = m_rules[row].slider;
    slider->blockSignals(true);
    slider->setRange(0, ruleSliderMax(row));
    slider->setValue(nSliderVal);
    slider->blockSignals(false);

    updateRuleValueView(row, nRaw);
}

/*!
 * \brief 刷新数值显示：格式与感度调节页完全一致
 */
void CustomerModePage::updateRuleValueView(int row, int rawValue)
{
    if (row < 0 || row >= 14 || m_rules[row].arith < 0) return;

    /* 形状/长度、复合在感度调节页显示百分比，其余算法显示原始整数 */
    if (m_showArith.value(row, -1) == ARITH_CROSS) {
        m_rules[row].valLab->setText(QString::number(rawValue / 10.0, 'f', 1) + "%");
    } else if (m_showType.value(row, 0) >= 4) {
        m_rules[row].valLab->setText(QString::number(rawValue / 10.0, 'f', 1) + "%");
    } else {
        m_rules[row].valLab->setText(QString::number(rawValue));
    }
    m_rules[row].slider->setStyleSheet(ruleSliderStyle(m_rules[row].slider->value() == 0));
}

/*!
 * \brief 写入精度并下发（与感度调节页完全一致的后续动作）
 */
void CustomerModePage::applyRuleValue(int row, int value)
{
    if (row < 0 || row >= m_showArith.size()) return;

    const int nSliderMax = ruleSliderMax(row);
    if (value < 0) value = 0;
    if (value > nSliderMax) value = nSliderMax;

    applyRuleRawValue(row, sliderToRaw(row, value));
}

/*!
 * \brief 按实际值写入参数并下发（大小类为灵敏度，其余为精度）
 */
void CustomerModePage::applyRuleRawValue(int row, int rawValue)
{
    if (row < 0 || row >= m_showArith.size()) return;

    const int lv = curLevel();
    const int gp = curGroup();
    const int arith = m_showArith[row];
    const int type = m_showType[row];

    const int nRawMax = ruleRawMax(row);
    if (rawValue < 0) rawValue = 0;
    if (rawValue > nRawMax) rawValue = nRawMax;

    stu_group_identify& gi = struCnfp.struGroupIdentify[lv][gp];
    int nArithSeq = arith;

    if (type == 1) {
        gi.struIntel[arith - ARITH_INTEL_A].nPercent = rawValue;
    } else if (type == 2) {
        gi.struScale[0].nValue = rawValue;
        nArithSeq = ARITH_SCALE;
    } else if (type == 3) {
        gi.struScale[1].nValue = rawValue;
        nArithSeq = ARITH_SCALE_B;
    } else if (type == 4) {
        if (gi.struShape.nMode == 0) {
            gi.struShape.nAreaMax = rawValue;
        } else {
            gi.struShape.nAreaMin = rawValue;
        }
        nArithSeq = ARITH_SHAPE;
    } else if (type == 5) {
        if (gi.struShape.nLengthMode == 0) {
            gi.struShape.nLengthMin = rawValue;
        } else {
            gi.struShape.nLengthMax = rawValue;
        }
        nArithSeq = ARITH_SHAPE_LENGTH;
    } else if (arith == ARITH_CROSS) {
        gi.struCross.nSens = rawValue;
    } else {
        gi.struGreyColor[arith].nPercent = rawValue;
    }

    /* 与感度调节保持一致：先按「参数组合方式」复制到其它识别组，再下发硬件 */
    const int nOldLevel = struGsh.nLevel;
    struGsh.nLevel = lv;
    myFlow.materialCopyAssemble(lv, gp, 0, nArithSeq, 0);
    myFlow.materialResetGroupAssemble(lv, gp, 0, nArithSeq, 0);
    struGsh.nLevel = nOldLevel;

    /* 复制到其它组后重新读取本组显示 */
    refreshRules();
}

/*!
 * \brief 点击数值框：大小类算法直接编辑实际灵敏度值
 */
void CustomerModePage::onRuleValueClicked(int row)
{
    if (row < 0 || row >= m_showType.size()) return;

    const int nType = m_showType[row];
    const int nRawMax = ruleRawMax(row);

    if (nType >= 4 || m_showArith.value(row, -1) == ARITH_CROSS) {
        /* 形状/长度、复合：与感度调节一致，按百分比输入 */
        myInputPanel inputDlg(floatType, 0, 100, ruleRawValue(row) / 10.0);
        if (inputDlg.exec() != QDialog::Accepted) return;
        applyRuleRawValue(row, int(inputDlg.getValue() * 10 + 0.5));
    } else {
        myInputPanel inputDlg(intType, 0, nRawMax, ruleRawValue(row));
        if (inputDlg.exec() != QDialog::Accepted) return;
        applyRuleRawValue(row, int(inputDlg.getValue() + 0.5));
    }
}

/*!
 * \brief 数值框点击事件（大小类算法支持直接编辑实际值）
 */
bool CustomerModePage::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::MouseButtonRelease) {
        if (watched == m_feedValLab) {
            onFeedValueClicked();
            return QWidget::eventFilter(watched, event);
        }

        for (int i = 0; i < 14; i++) {
            if (watched == m_rules[i].valLab) {
                onRuleValueClicked(i);
                break;
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

/*!
 * \brief 滑条松手：下发精度
 */
void CustomerModePage::onRuleSliderReleasedSlt()
{
    QSlider* slider = qobject_cast<QSlider*>(sender());
    if (slider == NULL) return;

    for (int i = 0; i < 14; i++) {
        if (m_rules[i].slider == slider) {
            applyRuleValue(i, slider->value());
            break;
        }
    }
}

/*!
 * \brief 刷新供料速度显示
 */
void CustomerModePage::refreshFeed()
{
    if (m_knob == NULL) return;

    int nValue = struCnfp.struGroupCtrl[0].nFeeder[0] / 10;
    if (nValue < 0) nValue = 0;
    if (nValue > 100) nValue = 100;

    m_knob->setValue(nValue);
    m_feedValLab->setText(QString("%1%").arg(nValue));
}

/*!
 * \brief 供料速度 -1
 */
void CustomerModePage::onFeedMinusClickedSlt()
{
    applyFeedValue(m_knob->getValue() - 1);
}

/*!
 * \brief 供料速度 +1
 */
void CustomerModePage::onFeedPlusClickedSlt()
{
    applyFeedValue(m_knob->getValue() + 1);
}

/*!
 * \brief 供料速度数值框直接编辑（0~100）
 */
void CustomerModePage::onFeedValueClicked()
{
    myInputPanel inputDlg(intType, 0, 100, m_knob->getValue());
    if (inputDlg.exec() != QDialog::Accepted) return;

    applyFeedValue(int(inputDlg.getValue() + 0.5));
}

/*!
 * \brief 设置供料速度：全部供料路统一写入并下发
 */
void CustomerModePage::applyFeedValue(int nValue)
{
    if (nValue < 0) nValue = 0;
    if (nValue > 100) nValue = 100;

    for (int i = 0; i < MAX_FEED; i++) {
        struCnfp.struGroupCtrl[0].nFeeder[i] = nValue * 10;
    }
    myFlow.resetFeeder(0);

    m_knob->setValue(nValue);
    m_feedValLab->setText(QString("%1%").arg(nValue));
}


/*!
 * \brief 切换方案：与「方案管理」页确定流程一致（运行中拦截）
 */
/*!
 * \brief 按页码刷新「当前配置项」行显隐与分页按钮
 */
void CustomerModePage::updateRulePage()
{
    if (m_rulePageLab == NULL) return;

    const int pageSize = 6;                 /* 2 列 × 3 行 */
    const int total = m_showArith.size();
    const int pages = (total > 0) ? ((total + pageSize - 1) / pageSize) : 0;

    if (m_rulePage > pages - 1) m_rulePage = pages - 1;
    if (m_rulePage < 0) m_rulePage = 0;

    for (int r = 0; r < 14; r++) {
        const bool visible = (r < total) && (r / pageSize == m_rulePage);
        m_rules[r].box->setVisible(visible);
    }

    m_rulePageLab->setText(QString("%1 / %2").arg(pages > 0 ? m_rulePage + 1 : 0).arg(pages));
    m_rulePrev->setEnabled(pages > 0 && m_rulePage > 0);
    m_ruleNext->setEnabled(pages > 0 && m_rulePage < pages - 1);
}

/*!
 * \brief 按页码刷新深度学习类别格显隐与分页按钮
 */
void CustomerModePage::updateClsPage()
{
    if (m_clsPageLab == NULL) return;

    const int pageSize = 4;                 /* 2 列 × 2 行 */
    const int pages = (m_clsCount > 0) ? ((m_clsCount + pageSize - 1) / pageSize) : 0;

    if (m_clsPage > pages - 1) m_clsPage = pages - 1;
    if (m_clsPage < 0) m_clsPage = 0;

    for (int i = 0; i < MODEL_MAX_CLS_NUM; i++) {
        const bool visible = (i < m_clsCount) && (i / pageSize == m_clsPage);
        m_cls[i].box->setVisible(visible);
    }

    m_clsPageLab->setText(QString("%1 / %2").arg(pages > 0 ? m_clsPage + 1 : 0).arg(pages));
    m_clsPrev->setEnabled(pages > 0 && m_clsPage > 0);
    m_clsNext->setEnabled(pages > 0 && m_clsPage < pages - 1);
}

/*!
 * \brief 刷新深度学习类别区：模型名 / 类别名 / 精度 / 启用状态
 */
void CustomerModePage::refreshClsRows()
{
    if (m_modelLab == NULL) return;

    const int lv = curLevel();
    const int gp = curGroup();
    const auto& ai = struCnfp.struGroupIdentify[lv][gp].struAi;
    const QString modelId = QString::fromUtf8(ai.modelId);

    m_modelLab->setText(modelId.isEmpty() ? QString("--") : modelId);

    m_clsCount = 0;
    m_clsNames.clear();

    QVector<ModelClsParam> vec;
    if (!modelId.isEmpty()
        && SQLiteMgr::Instance().LoadModelClsParam(modelId, vec)
        && !vec.isEmpty())
    {
        std::sort(vec.begin(), vec.end(),
            [](const ModelClsParam& a, const ModelClsParam& b) {
                return a.cls_id_ < b.cls_id_;
            });

        m_clsCount = qMin(vec.size(), (int)MODEL_MAX_CLS_NUM);
        for (int i = 0; i < m_clsCount; i++) {
            m_clsNames.append(vec[i].cls_name_);
        }
    }

    m_clsPage = 0;
    for (int i = 0; i < MODEL_MAX_CLS_NUM; i++) {
        ClsRow& c = m_cls[i];
        if (i >= m_clsCount) {
            c.box->hide();
            continue;
        }

        const auto& p = ai.struAiClsPara[i];
        const int threshold = qBound(0, (int)p.threshold_, 100);
        const bool on = (p.is_apply_ != 0);

        QString clsText = m_clsNames.at(i).isEmpty()
                          ? cmText(struCnfg.nLang, "类别", "CLASS") + QString::number(i + 1)
                          : m_clsNames.at(i);

        /* 启用了大小判断时，类别名后追加「选大 / 选小」（area_model_: 1=选大 2=选小 0=不启用） */
        if ((int)p.area_model_ == 1) {
            clsText += " " + cmText(struCnfg.nLang, "选大", "BIG");
        }
        else if ((int)p.area_model_ == 2) {
            clsText += " " + cmText(struCnfg.nLang, "选小", "SMALL");
        }
        c.nameLab->setText(clsText);

        {
            QSignalBlocker blocker(c.slider);
            c.slider->setValue(threshold);
        }
        c.valLab->setText(QString::number(threshold));
        c.slider->setStyleSheet(ruleSliderStyle(threshold == 0));

        {
            QSignalBlocker blocker(c.chk);
            c.chk->setChecked(on);
        }
        c.chk->setTechCheckBoxStyle(on);

        c.nameLab->setEnabled(on);
        c.slider->setEnabled(on);
        c.valLab->setEnabled(on);
        c.minusBtn->setEnabled(on);
        c.plusBtn->setEnabled(on);
    }

    updateClsPage();
}

/*!
 * \brief 写入某类别精度（0~100）并同步方案
 */
void CustomerModePage::applyClsValue(int row, int value)
{
    if (row < 0 || row >= m_clsCount) return;

    value = qBound(0, value, 100);

    ClsRow& c = m_cls[row];
    {
        QSignalBlocker blocker(c.slider);
        c.slider->setValue(value);
    }
    c.valLab->setText(QString::number(value));
    c.slider->setStyleSheet(ruleSliderStyle(value == 0));

    const int lv = curLevel();
    const int gp = curGroup();
    struCnfp.struGroupIdentify[lv][gp].struAi.struAiClsPara[row].threshold_ = (quint8)value;

    myFlow.materialCopyAssemble(lv, gp, 0, ARITH_PISTACHIO, 0);
    myFlow.materialResetGroupAssemble(lv, gp, 0, ARITH_PISTACHIO, 0);
}

/*!
 * \brief 写入某类别启用状态并同步方案（未启用时该格控件置灰）
 */
void CustomerModePage::applyClsApply(int row, bool on)
{
    if (row < 0 || row >= m_clsCount) return;

    ClsRow& c = m_cls[row];
    c.chk->setTechCheckBoxStyle(on);
    c.nameLab->setEnabled(on);
    c.slider->setEnabled(on);
    c.valLab->setEnabled(on);
    c.minusBtn->setEnabled(on);
    c.plusBtn->setEnabled(on);

    const int lv = curLevel();
    const int gp = curGroup();
    struCnfp.struGroupIdentify[lv][gp].struAi.struAiClsPara[row].is_apply_ = on;

    myFlow.materialCopyAssemble(lv, gp, 0, ARITH_PISTACHIO, 0);
    myFlow.materialResetGroupAssemble(lv, gp, 0, ARITH_PISTACHIO, 0);
}

/*!
 * \brief 上一页（当前配置项）
 */
void CustomerModePage::onRulePagePrevSlt()
{
    if (m_rulePage > 0) {
        m_rulePage--;
        updateRulePage();
    }
}

/*!
 * \brief 下一页（当前配置项）
 */
void CustomerModePage::onRulePageNextSlt()
{
    m_rulePage++;
    updateRulePage();
}

/*!
 * \brief 上一页（深度学习类别）
 */
void CustomerModePage::onClsPagePrevSlt()
{
    if (m_clsPage > 0) {
        m_clsPage--;
        updateClsPage();
    }
}

/*!
 * \brief 下一页（深度学习类别）
 */
void CustomerModePage::onClsPageNextSlt()
{
    m_clsPage++;
    updateClsPage();
}

void CustomerModePage::onSchemeChangedSlt(int index)
{
    if (index < 0 || index == struCnfg.nProfile) return;

    if (struGsh.bStatFeed == 1) {
        infoWidget->setLabelText(myLan.msg_turn_off_first);
        infoWidget->showSecs();

        m_schemeCombo->blockSignals(true);
        m_schemeCombo->setCurrentIndex(struCnfg.nProfile);
        m_schemeCombo->blockSignals(false);
        return;
    }

    myMessageBox msgBox(MSG_QUES, myLan.cfm_select_current_scheme);
    if (msgBox.exec() != QDialog::Accepted) {
        m_schemeCombo->blockSignals(true);
        m_schemeCombo->setCurrentIndex(struCnfg.nProfile);
        m_schemeCombo->blockSignals(false);
        return;
    }

    infoWidget->setLabelText(myLan.msg_applying);
    infoWidget->delayShow();

    myFlow.saveProfile();

    /* 记录上一方案的启动模式，切换后按新方案检查是否重置 */
    const int nIntMode = struCnfp.nInterfaceBoardMode;
    const int nColorMode = struCnfp.nColorBoardMode;

    struCnfg.nProfile = index;
    myFlow.getProfile();
    myFlow.checkAndResetFPGAMode(nIntMode, nColorMode);
    myFlow.initSendAllParams();

    infoWidget->hide();

    m_curTab = 0;
    /* 下拉项在自身信号回调中重建不安全，延后一拍刷新 */
    QTimer::singleShot(0, this, SLOT(refreshPage()));
}

/*!
 * \brief 刷新仪表盘下方的设备状态监测项
 */
void CustomerModePage::updateDeviceStatus()
{
    if (m_statVal[0] == NULL) return;

    const QString okColor = "color:#5FE3C0;background:transparent;";
    const QString badColor = "color:#FF6B6B;background:transparent;";
    const QString warnColor = "color:#FFB86B;background:transparent;";
    const QString offColor = "color:#5F8EA3;background:transparent;";

    /* 气压 */
    if ((struGsh.bAlarmPressure & 0x02) != 0) {
        m_statVal[0]->setText(QString("● %1").arg(myLan.abnormal));
        m_statVal[0]->setStyleSheet(badColor);
    } else if ((struGsh.bAlarmPressure & 0x01) != 0) {
        m_statVal[0]->setText(QString("● %1").arg(myLan.pressure_not_enough));
        m_statVal[0]->setStyleSheet(badColor);
    } else {
        m_statVal[0]->setText(QString("● %1").arg(myLan.normal));
        m_statVal[0]->setStyleSheet(okColor);
    }

    /* 供料 */
    m_statVal[1]->setText(QString("● %1")
        .arg(struGsh.bStatFeed == MODE_OPEN ? myLan.on : myLan.off));
    m_statVal[1]->setStyleSheet(struGsh.bStatFeed == MODE_OPEN ? warnColor : offColor);

    /* 喷阀 */
    m_statVal[2]->setText(QString("● %1")
        .arg(struGsh.bStatEjectFpga ? myLan.on : myLan.off));
    m_statVal[2]->setStyleSheet(struGsh.bStatEjectFpga ? warnColor : offColor);

    /* 皮带1 */
    m_statVal[3]->setText(QString("● %1")
        .arg(struGsh.bStatBelt[0] ? myLan.on : myLan.off));
    m_statVal[3]->setStyleSheet(struGsh.bStatBelt[0] ? warnColor : offColor);

    /* 温度 */
    if ((struCnfg.nAlarmEnable[ALARM_ID_TEMPERATURE] == 1) && (struGsh.nTemperatureMax > 0)) {
        m_statVal[4]->setText(QString("%1 °C").arg(struGsh.nTemperatureMax, 0, 'f', 1));
        m_statVal[4]->setStyleSheet(
            struGsh.nTemperatureMax >= struCnfg.nTemperatureThreshold ? badColor : okColor);
    } else {
        m_statVal[4]->setText("--");
        m_statVal[4]->setStyleSheet(offColor);
    }

    /* 通信报警 */
    m_statVal[5]->setText(QString("● %1")
        .arg(struGsh.nCommStat == 1 ? myLan.abnormal : myLan.normal));
    m_statVal[5]->setStyleSheet(struGsh.nCommStat == 1 ? badColor : okColor);

    /* U盘 */
    const bool bUsb = cmUsbInserted();
    m_statVal[6]->setText(QString("● %1")
        .arg(bUsb ? cmText(struCnfg.nLang, "已插入", "Inserted")
                  : cmText(struCnfg.nLang, "未插入", "Not Inserted")));
    m_statVal[6]->setStyleSheet(bUsb ? okColor : offColor);

    /* 硬盘剩余空间 */
    QStorageInfo storage("/");
    if (storage.isValid()) {
        const double freeGb = storage.bytesAvailable() / 1024.0 / 1024.0 / 1024.0;
        m_statVal[7]->setText(QString("%1 G").arg(freeGb, 0, 'f', 1));
        m_statVal[7]->setStyleSheet(freeGb < 1.0 ? badColor : okColor);
    } else {
        m_statVal[7]->setText("--");
        m_statVal[7]->setStyleSheet(offColor);
    }
}
