/*!
 * \Copyright   Copyright (C) 2013 Hefei Duyi Optoelectronic Technology Inc.\n
 *              All rights reserved.
 * \file        setfeed.cpp
 * \brief       黑白机型设置供料量界面源文件。
 * \date        2026.11.21
 */
#include "setfeed.h"
#include <QFrame>
#include <QSlider>
#include <QSignalBlocker>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QtMath>
#include "unilog.h"

/* ---------------- 供料速度页样式（科技风卡片） ---------------- */

/*! 卡片外观：off = 未接入的供料器，整卡置灰 */
static QString feedCardStyle(bool off)
{
    if (off) {
        return QString("QFrame#feedCard{background:rgba(9,24,36,120);"
                       "border:1px dashed rgba(79,209,232,28);border-radius:8px;}");
    }
    return QString("QFrame#feedCard{"
                   "background:qlineargradient(x1:0,y1:0,x2:1,y2:1,"
                   "stop:0 rgba(20,54,74,200),stop:1 rgba(6,18,28,235));"
                   "border:1px solid rgba(79,233,255,41);border-radius:8px;}");
}

/*! 供料器名称 */
static QString feedNameStyle(bool on, int fontPx = 20)
{
    return QString("QLabel{background:transparent;border:none;"
                   "font-size:%1px;font-weight:600;color:%2;}")
            .arg(fontPx)
            .arg(on ? "#F0FDFF" : "#5F7F8F");
}

/*! 供料量数值框（点击可直接编辑） */
static QString feedValueStyle(bool off, int fontPx = 19)
{
    if (off) {
        return QString("QLineEdit{color:#5F7F8F;font-size:%1px;font-weight:bold;"
                       "font-family:\"DejaVu Sans Mono\",monospace;"
                       "background:rgba(6,18,28,140);"
                       "border:1px dashed rgba(79,233,255,30);border-radius:6px;padding:0;}")
                .arg(fontPx);
    }
    return QString("QLineEdit{color:#7FF0FF;font-size:%1px;font-weight:bold;"
                   "font-family:\"DejaVu Sans Mono\",monospace;"
                   "background:rgba(4,16,24,220);"
                   "border:1px solid rgba(79,233,255,83);border-radius:6px;padding:0;}")
            .arg(fontPx);
}

/*! 供料量滑条：可拖动，轨道与进度条外观一致 */
static QString feedSliderStyle(bool off)
{
    if (off) {
        return QString("QSlider::groove:horizontal{height:10px;border-radius:5px;"
                       "background:rgba(7,26,38,120);"
                       "border:1px solid rgba(79,233,255,20);}"
                       "QSlider::sub-page:horizontal{background:rgba(95,127,143,110);"
                       "border-radius:5px;}"
                       "QSlider::handle:horizontal{width:24px;height:24px;margin:-8px 0;"
                       "border-radius:12px;background:#40525C;"
                       "border:1px solid rgba(127,240,255,20);}");
    }
    return QString("QSlider::groove:horizontal{height:10px;border-radius:5px;"
                   "background:rgba(7,26,38,240);"
                   "border:1px solid rgba(79,233,255,36);}"
                   "QSlider::sub-page:horizontal{border-radius:5px;"
                   "background:qlineargradient(x1:0,y1:0,x2:1,y2:0,"
                   "stop:0 #13657F,stop:0.6 #38C8E8,stop:1 #8CF3FF);}"
                   "QSlider::handle:horizontal{width:24px;height:24px;margin:-8px 0;"
                   "border-radius:12px;"
                   "background:qradialgradient(cx:0.35,cy:0.3,radius:0.8,"
                   "fx:0.35,fy:0.3,stop:0 #FFFFFF,stop:0.6 #7FF0FF,stop:1 #2A8FB0);}");
}

setFeedPage::setFeedPage(QWidget* parent) :
    QWidget(parent)
{
    setFixedSize(LCD_WIDTH - BTN_WIDTH + 80, LCD_HEIGHT - 140);
    m_nPreIndex = FEED_MAIN_PAGE;

    /* 供料组起止默认值，避免未调用 getFeedGroupIndex() 前读到未初始化数据 */
    for (int i = 0; i < 4; i++)
    {
        feedStart[i] = 0;
        feedEnd[i] = 0;
    }

    createMainPage();

    feedSeparatePage = new QWidget();
    stackedWidget->addWidget(feedSeparatePage);
    CreateFeedSeparateWidget();

    feedMainPage = new QWidget();
    stackedWidget->addWidget(feedMainPage);
    CreatFeedMainWidget();

    feedEnablePage = new QWidget();
    stackedWidget->addWidget(feedEnablePage);
    CreateFeedEnableWidget();

    m_feedCtrlPage = new FeedCtrl();
    stackedWidget->addWidget(m_feedCtrlPage);

    m_feedSetPage = new paramSetAlone();
    stackedWidget->addWidget(m_feedSetPage);

    connect(this, SIGNAL(hideOneKeyFeedSig()), m_feedCtrlPage, SLOT(hideOneKeyFeedSlt()));
    connect(this, SIGNAL(showOneKeyFeedSig()), m_feedCtrlPage, SLOT(showOneKeyFeedSlt()));
}

/* 创建主页面 */
void setFeedPage::createMainPage()
{
    QVBoxLayout* mainLay = new QVBoxLayout(this);
    QHBoxLayout* downLay = new QHBoxLayout;
    stackedWidget = new QStackedWidget();
    stackedWidget->setFixedSize(width(), height() - BTN_HEIGHT - 45);

    m_feedCtrlBtn = new myPushButton(myLan.feeder_control, QIcon());
    //! 英文 "Level Control" 比中文长：按钮加宽、字号缩小一档，保证文字完整显示
    m_feedCtrlBtn->setFixedSize(BTN_WIDTH + 60, BTN_HEIGHT);
    m_feedCtrlBtn->setButtonFont(g_Config::getInstance()->getFont(FONT_SIZE_16));

    /* 供料组合设置：只显示齿轮图标，去掉按钮底板 */
    m_feedSetBtn = new myPushButton("", QIcon(":/res/png2/setting_gear.png"), true, true, this);
    m_feedSetBtn->setFixedSize(40, 40);
    m_feedSetBtn->setStyleSheet("QPushButton{background:transparent;border:none;}"
                                "QPushButton:hover{background:transparent;}"
                                "QPushButton:pressed{background:transparent;}");
    QString timeStr = QString("%1(s)").arg(myLan.detect_wait);
    m_waitTimeLbl = new myLabel(timeStr);
    m_waitTimeLbl->setFixedSize(BTN_WIDTH, BTN_HEIGHT);
    m_waitTimeNum = new myLCDNumber(3, struCnfg.nFeederCtrlWaitTime);
    m_waitTimeNum->setFixedSize(100, BTN_HEIGHT);
    m_waitTimeLbl->hide();
    m_waitTimeNum->hide();

    m_backBtn = new myPushButton(myLan.back, myIcon.Action_Back);
    m_backBtn->setFixedSize(BTN_WIDTH, BTN_HEIGHT);

    connect(m_feedCtrlBtn, SIGNAL(clicked()), this, SLOT(onFeedCtrlBtnPressed()));
    connect(m_feedSetBtn, SIGNAL(clicked()), this, SLOT(onFeedSetBtnPressed()));
    connect(m_backBtn, SIGNAL(pressed()), this, SLOT(onBackBtnPressed()));
    connect(stackedWidget, SIGNAL(currentChanged(int)), this, SLOT(onStakedWidgetIndexChangedSlt(int)));
    connect(m_waitTimeNum, SIGNAL(pressed()), this, SLOT(onWaitTimePressed()));

    downLay->addWidget(m_waitTimeLbl);
    downLay->addWidget(m_waitTimeNum);
    downLay->addWidget(m_feedSetBtn, 1, Qt::AlignLeft);
    downLay->addWidget(m_feedCtrlBtn, 1, Qt::AlignLeft);
    downLay->addStretch(0);
    downLay->addWidget(m_backBtn);
    mainLay->addWidget(stackedWidget);
    mainLay->addLayout(downLay);
}

/* 创建独立供料量页面：12 路科技风卡片（3 列 × 4 行），未接入的整卡置灰 */
void setFeedPage::CreateFeedSeparateWidget(void)
{
    feederSeparateSignalMapper = new QSignalMapper(this);

    QGridLayout* mainLay = new QGridLayout(feedSeparatePage);
    mainLay->setContentsMargins(26, 14, 26, 10);
    mainLay->setHorizontalSpacing(16);
    mainLay->setVerticalSpacing(14);

    for (int i = 0; i < MAX_FEED; i++)
    {
        QFrame* card = new QFrame(feedSeparatePage);
        card->setObjectName("feedCard");
        card->setStyleSheet(feedCardStyle(false));

        QVBoxLayout* cardLay = new QVBoxLayout(card);
        cardLay->setContentsMargins(12, 8, 12, 8);
        cardLay->setSpacing(8);

        /* 上行：供料器名称 + 供料量数值（点击数值弹输入面板） */
        QHBoxLayout* topLay = new QHBoxLayout();
        topLay->setSpacing(8);

        feedNameSeparateRS[i] = new myLabel(QString("%1 %2").arg(myLan.feeder).arg(i + 1), card);
        feedNameSeparateRS[i]->setStyleSheet(feedNameStyle(true));
        topLay->addWidget(feedNameSeparateRS[i]);
        topLay->addStretch(1);

        feedLbeSeparateRS[i] = new myLineEdit(
                    QString("%1%").arg(struCnfp.struGroupCtrl[0].nFeeder[i] * 0.1), card);
        feedLbeSeparateRS[i]->setReadOnly(true);
        feedLbeSeparateRS[i]->setAlignment(Qt::AlignCenter);
        feedLbeSeparateRS[i]->setFixedSize(82, 36);
        feedLbeSeparateRS[i]->setStyleSheet(feedValueStyle(false));
        topLay->addWidget(feedLbeSeparateRS[i]);

        cardLay->addLayout(topLay);

        /* 下行：-1 / 可拖动滑条 / +1 */
        QHBoxLayout* botLay = new QHBoxLayout();
        botLay->setSpacing(8);

        myPushButton* minusBtn = new myPushButton(QString(), QIcon(), card);
        minusBtn->setFixedSize(38, 34);
        minusBtn->setTechAdjustStyle(false);

        QSlider* slider = new QSlider(Qt::Horizontal, card);
        slider->setRange(0, 100);
        slider->setSingleStep(1);
        slider->setPageStep(1);
        slider->setValue(qBound(0, qRound(struCnfp.struGroupCtrl[0].nFeeder[i] * 0.1), 100));
        slider->setFixedHeight(28);
        slider->setStyleSheet(feedSliderStyle(false));

        myPushButton* plusBtn = new myPushButton(QString(), QIcon(), card);
        plusBtn->setFixedSize(38, 34);
        plusBtn->setTechAdjustStyle(true);

        botLay->addWidget(minusBtn);
        botLay->addWidget(slider, 1);
        botLay->addWidget(plusBtn);
        cardLay->addLayout(botLay);

        m_feedCard[i] = card;
        m_feedSlider[i] = slider;
        m_feedMinusBtn[i] = minusBtn;
        m_feedPlusBtn[i] = plusBtn;

        connect(minusBtn, &QPushButton::clicked, this, [this, i]() { onFeedMinusClickedSlt(i); });
        connect(plusBtn, &QPushButton::clicked, this, [this, i]() { onFeedPlusClickedSlt(i); });
        connect(slider, &QSlider::valueChanged, this,
                [this, i](int nValue) { onSeparateSliderChanged(i, nValue); });
        connect(slider, &QSlider::sliderReleased, this,
                [this, i]() { commitSeparateSlider(i); });

        feederSeparateSignalMapper->setMapping(feedLbeSeparateRS[i], i);
        connect(feedLbeSeparateRS[i], SIGNAL(pressed()), feederSeparateSignalMapper, SLOT(map()));

        mainLay->addWidget(card, i / 3, i % 3);
    }

    for (int c = 0; c < 3; c++) {
        mainLay->setColumnStretch(c, 1);
    }
    for (int r = 0; r < 4; r++) {
        mainLay->setRowStretch(r, 1);
    }

    /* 槽函数 */
    connect(feederSeparateSignalMapper, SIGNAL(mapped(int)), this, SLOT(feederSeparateRSValueChange(int)));
}

/* 创建供料主页面：按次（最多 4 次）四张科技风卡片，2 列 × 2 行 */
void setFeedPage::CreatFeedMainWidget(void)
{
    feederSignalMapper = new QSignalMapper(this);

    QVBoxLayout* mainLay = new QVBoxLayout(feedMainPage);
    mainLay->setContentsMargins(26, 14, 26, 10);
    mainLay->setSpacing(12);

    QGridLayout* gridLay = new QGridLayout();
    gridLay->setContentsMargins(0, 0, 0, 0);
    gridLay->setHorizontalSpacing(18);
    gridLay->setVerticalSpacing(16);

    for (int i = 0; i < 4; i++)
    {
        QFrame* card = new QFrame(feedMainPage);
        card->setObjectName("feedCard");
        card->setStyleSheet(feedCardStyle(false));

        QVBoxLayout* cardLay = new QVBoxLayout(card);
        cardLay->setContentsMargins(18, 14, 18, 14);
        cardLay->setSpacing(20);

        cardLay->addStretch(1);

        /* 上行：第几次供料 + 供料量（点击数值弹输入面板） */
        QHBoxLayout* topLay = new QHBoxLayout();
        topLay->setSpacing(10);

        feedNameRS[i] = new myLabel("", card);
        feedNameRS[i]->setStyleSheet(feedNameStyle(true, 26));
        topLay->addWidget(feedNameRS[i]);
        topLay->addStretch(1);

        feedLbeRS[i] = new myLineEdit("", card);
        feedLbeRS[i]->setReadOnly(true);
        feedLbeRS[i]->setAlignment(Qt::AlignCenter);
        feedLbeRS[i]->setFixedSize(120, 48);
        feedLbeRS[i]->setStyleSheet(feedValueStyle(false, 28));
        topLay->addWidget(feedLbeRS[i]);

        cardLay->addLayout(topLay);

        /* 下行：-1 / 可拖动滑条 / +1 */
        QHBoxLayout* botLay = new QHBoxLayout();
        botLay->setSpacing(10);

        myPushButton* minusBtn = new myPushButton(QString(), QIcon(), card);
        minusBtn->setFixedSize(52, 46);
        minusBtn->setTechAdjustStyle(false);

        QSlider* slider = new QSlider(Qt::Horizontal, card);
        slider->setRange(0, 100);
        slider->setSingleStep(1);
        slider->setPageStep(1);
        slider->setFixedHeight(30);
        slider->setStyleSheet(feedSliderStyle(false));

        myPushButton* plusBtn = new myPushButton(QString(), QIcon(), card);
        plusBtn->setFixedSize(52, 46);
        plusBtn->setTechAdjustStyle(true);

        botLay->addWidget(minusBtn);
        botLay->addWidget(slider, 1);
        botLay->addWidget(plusBtn);
        cardLay->addLayout(botLay);

        cardLay->addStretch(1);

        m_passCard[i] = card;
        m_passSlider[i] = slider;
        m_passMinusBtn[i] = minusBtn;
        m_passPlusBtn[i] = plusBtn;

        connect(minusBtn, &QPushButton::clicked, this, [this, i]() { onPassMinusClickedSlt(i); });
        connect(plusBtn, &QPushButton::clicked, this, [this, i]() { onPassPlusClickedSlt(i); });
        connect(slider, &QSlider::valueChanged, this,
                [this, i](int nValue) { onPassSliderChanged(i, nValue); });
        connect(slider, &QSlider::sliderReleased, this,
                [this, i]() { commitPassSlider(i); });

        /* 使用信号栈方式实现各供料设置 */
        feederSignalMapper->setMapping(feedLbeRS[i], i);
        connect(feedLbeRS[i], SIGNAL(pressed()), feederSignalMapper, SLOT(map()));

        gridLay->addWidget(card, i / 2, i % 2);
    }

    gridLay->setColumnStretch(0, 1);
    gridLay->setColumnStretch(1, 1);
    gridLay->setRowStretch(0, 1);
    gridLay->setRowStretch(1, 1);

    mainLay->addLayout(gridLay, 1);

    /* 使能按钮 */
    feedEnableBtn = new myPushButton(myLan.feedEnable, QIcon());
    feedEnableBtn->setFixedSize(BTN_WIDTH, BTN_HEIGHT);

    QHBoxLayout* bottomLay = new QHBoxLayout();
    bottomLay->addStretch(1);
    bottomLay->addWidget(feedEnableBtn);
    mainLay->addLayout(bottomLay);

    /* 槽函数 */
    connect(feederSignalMapper, SIGNAL(mapped(int)), this, SLOT(feederRSValueChange(int)));
    connect(feedEnableBtn, SIGNAL(pressed()), this, SLOT(onFeedEnableBtnClickedSlt()));
}

/* 创建供料使能页面 */
void setFeedPage::CreateFeedEnableWidget(void)
{
    feedEnableMapper = new QSignalMapper(feedEnablePage);
    feedEnableBox1.clear();
    for (int i = 0; i < MAX_FEED; i++)
    {
        QString strFeed = QString("%1 %2").arg(myLan.feeder).arg(i + 1);
        feedEnableBox1.append(new MyCheckBox(strFeed, this));
    }

    for (int i = 0; i < feedEnableBox1.size();i++)
    {
        /* size policy */
        feedEnableBox1[i]->setFixedSize(BTN_WIDTH, BTN_HEIGHT);

        feedEnableMapper->setMapping(feedEnableBox1[i], i);
        connect(feedEnableBox1[i], SIGNAL(pressed()), feedEnableMapper, SLOT(map()));
    }

    QHBoxLayout* feedEnablePageHBLayout[5];
    QVBoxLayout* mainLay = new QVBoxLayout(feedEnablePage);

    feedEnableAllBtn = new myPushButton(myLan.enable_all, QIcon());
    feedEnableAllBtn->setFixedSize(BTN_WIDTH, BTN_HEIGHT);
    feedDisableAllBtn = new myPushButton(myLan.disable_all, QIcon());
    feedDisableAllBtn->setFixedSize(BTN_WIDTH, BTN_HEIGHT);
    feedDisableAllBtn->setEnabled(false);

    for (int i = 0; i < 4; i++)
    {
        feedEnablePageHBLayout[i] = new QHBoxLayout();
        for (int j = 0; j < 3; j++)
        {
            if (LCD_WIDTH == 1024)
            {
                feedEnablePageHBLayout[i]->setContentsMargins(0, 5, 0, 5);
            }
            else if (LCD_WIDTH == 640)
            {
                feedEnablePageHBLayout[i]->setContentsMargins(0, 15, 0, 15);
            }
            feedEnablePageHBLayout[i]->addWidget(feedEnableBox1[i * 3 + j]);
        }
    }

    feedEnablePageHBLayout[4] = new QHBoxLayout();
    if (LCD_WIDTH == 1024)
    {
        feedEnablePageHBLayout[4]->setContentsMargins(0, 5, 0, 5);
    }
    else if (LCD_WIDTH == 640)
    {
        feedEnablePageHBLayout[4]->setContentsMargins(0, 15, 0, 15);
    }
    feedEnablePageHBLayout[4]->addWidget(feedEnableAllBtn);
    feedEnablePageHBLayout[4]->addWidget(feedEnableBox1[11]);
    feedEnablePageHBLayout[4]->addWidget(feedDisableAllBtn);
    /* 槽函数 */
    connect(feedEnableMapper, SIGNAL(mapped(int)), this, SLOT(feederEnableChange(int)));
    connect(feedEnableAllBtn, SIGNAL(pressed()), this, SLOT(onfeedEnableAllBtnClickedSlt()));
    connect(feedDisableAllBtn, SIGNAL(pressed()), this, SLOT(onfeedDisableAllBtnClickedSlt()));

    for (int j = 0; j < 5; j++)
    {
        mainLay->addLayout(feedEnablePageHBLayout[j]);
    }
}

void setFeedPage::feederRSValueChange(int indexOfFeeder)
{
    if (indexOfFeeder < 0 || indexOfFeeder >= passTotal()) {
        return;
    }

    double nFeeder = struCnfp.struGroupCtrl[0].nFeeder[feedStart[indexOfFeeder]] * 0.1;
    myInputPanel inputDlg(intType, 0, 100, nFeeder);
    if (inputDlg.exec() != QDialog::Accepted) {
        return;
    }

    changePassValue(indexOfFeeder, int(inputDlg.getValue() + 0.5));
}

/* 供料使能 */
void setFeedPage::onFeedEnableBtnClickedSlt(void)
{
    stackedWidget->setCurrentIndex(FEED_ENABLE_PAGE);
    updateFeedEnableState();
}

void setFeedPage::feederEnableChange(int indexOfFeeder)
{
    struCnfp.struGroupCtrl[0].nFeederEnable[indexOfFeeder] = 1 - struCnfp.struGroupCtrl[0].nFeederEnable[indexOfFeeder];
    if (struCnfp.struGroupCtrl[0].nFeederEnable[indexOfFeeder])
    {
        feedEnableBox1[indexOfFeeder]->setChecked(true);
    }
    else
    {
        feedEnableBox1[indexOfFeeder]->setChecked(false);
    }

    updateEnableAllBtnState();
    myFlow.resetFeeder(0);
    LOG_INFO_STM("idx:" << indexOfFeeder << " FeederStatus:" << struCnfp.struGroupCtrl[0].nFeederEnable[indexOfFeeder]);
}

void setFeedPage::onfeedEnableAllBtnClickedSlt(void)
{
    feedEnableAllBtn->setEnabled(false);
    feedDisableAllBtn->setEnabled(true);

    for (int i = 0; i < struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal / 2; i++)
    {
        feedEnableBox1[i]->setChecked(true);
        struCnfp.struGroupCtrl[0].nFeederEnable[i] = 1;
    }

    myFlow.resetFeeder(0);
    for (int i = 0; i < struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal / 2; i++)
    {
        LOG_INFO_STM("idx:" << i << " FeederStatus:" << struCnfp.struGroupCtrl[0].nFeederEnable[i]);
    }
}

void setFeedPage::onfeedDisableAllBtnClickedSlt(void)
{
    feedEnableAllBtn->setEnabled(true);
    feedDisableAllBtn->setEnabled(false);
    for (int i = 0; i < struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal / 2; i++)
    {
        feedEnableBox1[i]->setChecked(false);
        struCnfp.struGroupCtrl[0].nFeederEnable[i] = 0;
    }

    myFlow.resetFeeder(0);
    for (int i = 0; i < struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal / 2; i++)
    {
        LOG_INFO_STM("idx:" << i << " FeederStatus:" << struCnfp.struGroupCtrl[0].nFeederEnable[i]);
    }
}

void setFeedPage::getFeedGroupIndex(void)
{
    for (int i = 0; i < 4; i++)
    {
        if (struCnfg.struLevelInfo[ONE_LEVEL].struTickGroupInfo[i].nUnitSplice[0] == 2
            && struCnfg.struLevelInfo[ONE_LEVEL].struTickGroupInfo[i].nUnitSplice[1] == 2)
        {
            feedStart[i] = struCnfg.struLevelInfo[ONE_LEVEL].struTickGroupInfo[i].nUnitId[2] / 2;
            feedEnd[i] = feedStart[i] + (struCnfg.struLevelInfo[ONE_LEVEL].struTickGroupInfo[i].nUnitCount - 2) / 2 - 1;
        }
        else
        {
            feedStart[i] = struCnfg.struLevelInfo[ONE_LEVEL].struTickGroupInfo[i].nUnitId[0] / 2;
            feedEnd[i] = feedStart[i] + struCnfg.struLevelInfo[ONE_LEVEL].struTickGroupInfo[i].nUnitCount / 2 - 1;
        }
    }
}

void setFeedPage::getFeedValue(int indexOfFeeder, int feedValue)
{
    for (int i = feedStart[indexOfFeeder]; i <= feedEnd[indexOfFeeder]; i++)
    {
        struCnfp.struGroupCtrl[0].nFeeder[i] = feedValue * 10;
    }
}

void setFeedPage::feederSeparateRSValueChange(int indexOfFeeder)
{
    if (indexOfFeeder < 0 || indexOfFeeder >= separateFeedTotal()) {
        return;
    }

    double nFeeder = struCnfp.struGroupCtrl[0].nFeeder[indexOfFeeder] * 0.1;
    myInputPanel inputDlg(intType, 0, 100, nFeeder);
    if (inputDlg.exec() != QDialog::Accepted) {
        return;
    }

    changeSeparateValue(indexOfFeeder, int(inputDlg.getValue() + 0.5));
}

/*! 当前机型的实际供料器数量（沿用原显示逻辑：单位数/2，至少 2 路） */
int setFeedPage::separateFeedTotal() const
{
    int nTotal = struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal / 2;
    if (nTotal < 2) {
        nTotal = 2;
    }
    if (nTotal > MAX_FEED) {
        nTotal = MAX_FEED;
    }
    return nTotal;
}

/*! 写入并下发单路供料量（0~100，内部存 ×10） */
void setFeedPage::changeSeparateValue(int index, int nValue)
{
    if (index < 0 || index >= MAX_FEED) {
        return;
    }
    if (nValue < 0) {
        nValue = 0;
    }
    if (nValue > 100) {
        nValue = 100;
    }

    struCnfp.struGroupCtrl[0].nFeeder[index] = nValue * 10;
    refreshSeparateCard(index);
    myFlow.resetFeeder(0);
    LOG_INFO_STM("idx:" << index << " Feeder:" << struCnfp.struGroupCtrl[0].nFeeder[index]);
}

/*! 刷新单张卡片的数值与滑条 */
void setFeedPage::refreshSeparateCard(int index)
{
    if (index < 0 || index >= MAX_FEED) {
        return;
    }

    const int nVal = struCnfp.struGroupCtrl[0].nFeeder[index];
    const int nPercent = qBound(0, qRound(nVal * 0.1), 100);

    feedLbeSeparateRS[index]->setText(QString("%1%").arg(nVal * 0.1));

    QSignalBlocker blocker(m_feedSlider[index]);   // 避免 setValue 反过来触发下发
    m_feedSlider[index]->setValue(nPercent);
}

/*! 未接入的供料器：整卡置灰、数值显示「—」、按钮与数值都不可调 */
void setFeedPage::setSeparateCardEnabled(int index, bool on)
{
    if (index < 0 || index >= MAX_FEED) {
        return;
    }

    m_feedCard[index]->setStyleSheet(feedCardStyle(!on));
    feedNameSeparateRS[index]->setStyleSheet(feedNameStyle(on));
    feedLbeSeparateRS[index]->setStyleSheet(feedValueStyle(!on));
    feedLbeSeparateRS[index]->setEnabled(on);
    feedLbeSeparateRS[index]->setPressEnabled(on);
    m_feedMinusBtn[index]->setEnabled(on);
    m_feedPlusBtn[index]->setEnabled(on);
    m_feedSlider[index]->setStyleSheet(feedSliderStyle(!on));
    m_feedSlider[index]->setEnabled(on);

    if (on) {
        refreshSeparateCard(index);
    } else {
        feedLbeSeparateRS[index]->setText(QString::fromUtf8("—"));
        QSignalBlocker blocker(m_feedSlider[index]);
        m_feedSlider[index]->setValue(0);
    }
}

/*! 单路 -1（步长 1%） */
void setFeedPage::onFeedMinusClickedSlt(int index)
{
    if (index < 0 || index >= separateFeedTotal()) {
        return;
    }
    const int nCur = qRound(struCnfp.struGroupCtrl[0].nFeeder[index] * 0.1);
    changeSeparateValue(index, nCur - 1);
}

/*! 单路 +1（步长 1%） */
void setFeedPage::onFeedPlusClickedSlt(int index)
{
    if (index < 0 || index >= separateFeedTotal()) {
        return;
    }
    const int nCur = qRound(struCnfp.struGroupCtrl[0].nFeeder[index] * 0.1);
    changeSeparateValue(index, nCur + 1);
}

/*! 拖动滑条：数值实时跟随，松手后再写参数下发 */
void setFeedPage::onSeparateSliderChanged(int index, int nValue)
{
    if (index < 0 || index >= MAX_FEED) {
        return;
    }

    feedLbeSeparateRS[index]->setText(QString("%1%").arg(nValue));

    /* 点击轨道、键盘、滚轮等非拖动操作立即生效 */
    if (!m_feedSlider[index]->isSliderDown()) {
        commitSeparateSlider(index);
    }
}

/*! 写入并下发滑条当前值 */
void setFeedPage::commitSeparateSlider(int index)
{
    if (index < 0 || index >= separateFeedTotal()) {
        return;
    }

    const int nValue = m_feedSlider[index]->value();
    struCnfp.struGroupCtrl[0].nFeeder[index] = nValue * 10;
    feedLbeSeparateRS[index]->setText(QString("%1%").arg(nValue));
    myFlow.resetFeeder(0);
    LOG_INFO_STM("idx:" << index << " Feeder:" << struCnfp.struGroupCtrl[0].nFeeder[index]);
}

/* 进入料位监控页面 */
void setFeedPage::onFeedCtrlBtnPressed()
{
    m_nPreIndex = stackedWidget->currentIndex();
    m_feedCtrlPage->refreshDisplay();
    stackedWidget->setCurrentIndex(FEED_CTRL_PAGE);
}

/* 进入供料组合选择页面 */
void setFeedPage::onFeedSetBtnPressed()
{
    m_nPreIndex = stackedWidget->currentIndex();
    m_feedSetPage->refreshDisplay();
    stackedWidget->setCurrentIndex(FEED_SET_PAGE);
}

/* 点击返回按钮 */
void setFeedPage::onBackBtnPressed()
{
    int nIndex = stackedWidget->currentIndex();

    switch (nIndex)
    {
    case FEED_MAIN_PAGE:
    case FEED_SEPARATE_PAGE:
        emit goToHomePageSig();
        break;
    case FEED_ENABLE_PAGE:
        stackedWidget->setCurrentIndex(FEED_MAIN_PAGE);
        break;
    case FEED_CTRL_PAGE:
        m_feedCtrlPage->stopRefresh();
        stackedWidget->setCurrentIndex(m_nPreIndex);
        break;
    case FEED_SET_PAGE:
        updatePage();
        break;
    default:
        break;
    }
}

/* 切换页索引变化 */
void setFeedPage::onStakedWidgetIndexChangedSlt(int nIndex)
{
    switch (nIndex)
    {
    case FEED_MAIN_PAGE:
    case FEED_SEPARATE_PAGE:
        m_feedCtrlBtn->show();
        m_feedSetBtn->show();
        m_waitTimeLbl->hide();
        m_waitTimeNum->hide();
        break;
    case FEED_CTRL_PAGE:
        m_feedCtrlBtn->hide();
        m_feedSetBtn->hide();
        m_waitTimeLbl->show();
        m_waitTimeNum->show();
        break;
    case FEED_ENABLE_PAGE:
        m_feedCtrlBtn->hide();
        m_feedSetBtn->hide();
        m_waitTimeLbl->hide();
        m_waitTimeNum->hide();
        break;
    case FEED_SET_PAGE:
        m_feedCtrlBtn->hide();
        m_feedSetBtn->hide();
        m_waitTimeLbl->hide();
        m_waitTimeNum->hide();
        break;
    default:
        break;
    }

    switch (nIndex)
    {
    case FEED_MAIN_PAGE:
    case FEED_SEPARATE_PAGE:
        m_backBtn->hide();
        break;
    case FEED_CTRL_PAGE:
    case FEED_ENABLE_PAGE:
    case FEED_SET_PAGE:
        m_backBtn->show();
        break;
    default:
        break;
    }


}

/* 检测等待时间变化 */
void setFeedPage::onWaitTimePressed()
{
    int nVal = struCnfg.nFeederCtrlWaitTime;
    myInputPanel* inputPanel = new myInputPanel(intType, 0, 120, nVal);
    int nRet = inputPanel->exec();

    if (nRet == QDialog::Accepted)
    {
        nVal = inputPanel->getValue();
        if (nVal < 5)
        {
            nVal = 5;
        }
        struCnfg.nFeederCtrlWaitTime = nVal;
        m_waitTimeNum->display(nVal);
    }
}

/** 更新页面状态 */
void setFeedPage::updatePage()
{
    if (struCnfg.nParamSetAlone == 1)
    {
        stackedWidget->setCurrentIndex(FEED_SEPARATE_PAGE);
        updateSeparatePageValue();
    }
    else
    {
        stackedWidget->setCurrentIndex(FEED_MAIN_PAGE);
        getFeedGroupIndex();
        updateMainPageValue();
    }
}

/** 更新独立供料量页面状态：刷新数值 + 未接入的供料器置灰 */
void setFeedPage::updateSeparatePageValue()
{
    const int nTotal = separateFeedTotal();
    for (int i = 0; i < MAX_FEED; i++)
    {
        setSeparateCardEnabled(i, i < nTotal);
    }
    myFlow.resetFeeder(0);
}

/** 更新按次设置供料量页面状态：刷新数值 + 未使用的次数置灰 */
void setFeedPage::updateMainPageValue()
{
    feedNameRS[0]->setText(struGsh.first + myLan.feeder_value);
    feedNameRS[1]->setText(struGsh.second + myLan.feeder_value);
    feedNameRS[2]->setText(struGsh.third + myLan.feeder_value);
    feedNameRS[3]->setText(myLan.fourth + myLan.feeder_value);

    const int nTotal = passTotal();
    for (int i = 0; i < 4; i++)
    {
        setPassCardEnabled(i, i < nTotal);
    }
}

/*! 当前机型的供料次数（1~4） */
int setFeedPage::passTotal() const
{
    const int nFeed = struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal / 2;
    int nTotal = 1;
    for (int i = 0; i < 4; i++)
    {
        nTotal = i + 1;
        if (feedEnd[i] >= nFeed - 1)
        {
            break;
        }
    }
    return nTotal;
}

/*! 刷新按次卡片的数值与滑条 */
void setFeedPage::refreshPassCard(int index)
{
    if (index < 0 || index >= 4) {
        return;
    }

    const int nVal = struCnfp.struGroupCtrl[0].nFeeder[feedStart[index]];
    feedLbeRS[index]->setText(QString("%1%").arg(nVal * 0.1));

    QSignalBlocker blocker(m_passSlider[index]);
    m_passSlider[index]->setValue(qBound(0, qRound(nVal * 0.1), 100));
}

/*! 未使用的次数：整卡置灰、数值显示「—」、滑条与按钮不可调 */
void setFeedPage::setPassCardEnabled(int index, bool on)
{
    if (index < 0 || index >= 4) {
        return;
    }

    m_passCard[index]->setStyleSheet(feedCardStyle(!on));
    feedNameRS[index]->setStyleSheet(feedNameStyle(on, 26));
    feedLbeRS[index]->setStyleSheet(feedValueStyle(!on, 28));
    feedLbeRS[index]->setEnabled(on);
    feedLbeRS[index]->setPressEnabled(on);
    m_passMinusBtn[index]->setEnabled(on);
    m_passPlusBtn[index]->setEnabled(on);
    m_passSlider[index]->setStyleSheet(feedSliderStyle(!on));
    m_passSlider[index]->setEnabled(on);

    if (on) {
        refreshPassCard(index);
    } else {
        feedLbeRS[index]->setText(QString::fromUtf8("—"));
        QSignalBlocker blocker(m_passSlider[index]);
        m_passSlider[index]->setValue(0);
    }
}

/*! 按次写入并下发供料量（整组供料器同值） */
void setFeedPage::changePassValue(int index, int nValue)
{
    if (index < 0 || index >= 4) {
        return;
    }
    if (nValue < 0) {
        nValue = 0;
    }
    if (nValue > 100) {
        nValue = 100;
    }

    getFeedValue(index, nValue);
    refreshPassCard(index);
    myFlow.resetFeeder(0);
    LOG_INFO_STM("pass:" << index << " value:" << nValue);
}

/*! 按次 -1（步长 1%） */
void setFeedPage::onPassMinusClickedSlt(int index)
{
    if (index < 0 || index >= passTotal()) {
        return;
    }
    const int nCur = qRound(struCnfp.struGroupCtrl[0].nFeeder[feedStart[index]] * 0.1);
    changePassValue(index, nCur - 1);
}

/*! 按次 +1（步长 1%） */
void setFeedPage::onPassPlusClickedSlt(int index)
{
    if (index < 0 || index >= passTotal()) {
        return;
    }
    const int nCur = qRound(struCnfp.struGroupCtrl[0].nFeeder[feedStart[index]] * 0.1);
    changePassValue(index, nCur + 1);
}

/*! 拖动按次滑条：数值实时跟随，松手后下发 */
void setFeedPage::onPassSliderChanged(int index, int nValue)
{
    if (index < 0 || index >= 4) {
        return;
    }

    feedLbeRS[index]->setText(QString("%1%").arg(nValue));

    if (!m_passSlider[index]->isSliderDown()) {
        commitPassSlider(index);
    }
}

/*! 写入并下发按次滑条当前值 */
void setFeedPage::commitPassSlider(int index)
{
    if (index < 0 || index >= passTotal()) {
        return;
    }

    changePassValue(index, m_passSlider[index]->value());
}

/** 更新供料使能状态 */
void setFeedPage::updateFeedEnableState()
{
    for (int i = 0; i < MAX_FEED; i++)
    {
        feedEnableBox1[i]->hide();
    }
    for (int i = 0; i < struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal / 2; i++)
    {
        feedEnableBox1[i]->show();
        if (struCnfp.struGroupCtrl[0].nFeederEnable[i])
        {
            feedEnableBox1[i]->setChecked(true);
        }
        else
        {
            feedEnableBox1[i]->setChecked(false);
        }
    }

    updateEnableAllBtnState();
    myFlow.resetFeeder(0);
}

void setFeedPage::updateEnableAllBtnState()
{
    int index = 0;
    for (int i = 0; i < struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal / 2; i++)
    {
        if (struCnfp.struGroupCtrl[0].nFeederEnable[i])
        {
            index++;
        }
    }

    if (index == struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal / 2)
    {
        feedEnableAllBtn->setEnabled(false);
        feedDisableAllBtn->setEnabled(true);
    }
    else if (index == 0)
    {
        feedEnableAllBtn->setEnabled(true);
        feedDisableAllBtn->setEnabled(false);
    }
    else
    {
        feedEnableAllBtn->setEnabled(true);
        feedDisableAllBtn->setEnabled(true);
    }
}
