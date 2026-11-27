/*!
 * \Copyright   Copyright (C) 2013 Hefei Duyi Optoelectronic Technology Inc.\n
 *              All rights reserved.
 * \file        factoryset.cpp
 * \brief       彩色机型厂家设置界面源文件
 * \date        2026.11.21
 */
#include "factoryset.h"
#include <QProcess>
#include <QLabel>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include "configmgr.h"
#include "sortertypes.h"
#include "unilog.h"

namespace {

/*! 系统设置页素材目录（约定放在 res/png2/system_setting/ 下） */
const char *kSysSetRes = ":/res/png2/system_setting/";

/*!
 * \brief 套用科技感卡片外观：9-slice 深蓝底框 + 左侧发光亮条 + 图标 + 文字 + 右上角序号
 */
void applySysSetCard(myPushButton *btn, const QString &iconName, int index)
{
    if (!btn)
    {
        return;
    }

    btn->setFixedSize(222, 66);
    btn->setIcon(QIcon(QString(kSysSetRes) + iconName));
    btn->setIconSize(QSize(24, 24));
    btn->setStyleSheet(QString(
        "QPushButton {"
        "  border: none;"
        "  border-image: url(%1card_frame.png) 9 9 9 9 stretch stretch;"
        "  background-image: url(%1card_left_bar.png);"
        "  background-position: left center;"
        "  background-repeat: no-repeat;"
        "  background-size: 6px 60px;"
        "  color: #E2F5FF; font-size: 15px;"
        "  text-align: left;"
        "  padding-left: 16px; padding-right: 8px;"
        "}"
        "QPushButton:hover {"
        "  border-image: url(%1card_frame.png) 9 9 9 9 stretch stretch;"
        "  color: #FFFFFF;"
        "}"
        "QPushButton:pressed {"
        "  border-image: url(%1card_frame.png) 9 9 9 9 stretch stretch;"
        "  color: #FFFFFF;"
        "}"
    ).arg(kSysSetRes));

    //! 右上角序号（与 HTML 设计稿一致）
    if (index > 0)
    {
        QLabel *idx = new QLabel(QString("%1").arg(index, 2, 10, QChar('0')), btn);
        idx->setAttribute(Qt::WA_TransparentForMouseEvents);
        idx->setStyleSheet("color: rgba(120,200,230,90); font-size: 9px; background: transparent;");
        idx->adjustSize();
        idx->move(btn->width() - idx->width() - 8, 6);
        idx->show();
    }
}

/*!
 * \brief 顶栏：左侧发光竖条 + 主标题 + 副标题
 */
QWidget *createSysSetHeader(QWidget *parent)
{
    QWidget *header = new QWidget(parent);
    header->setObjectName("sysSetHeader");
    header->setFixedHeight(62);
    header->setStyleSheet("QWidget#sysSetHeader { border-bottom: 1px solid rgba(79,209,232,64); }");

    QHBoxLayout *lay = new QHBoxLayout(header);
    lay->setContentsMargins(4, 4, 4, 12);
    lay->setSpacing(14);

    QWidget *mark = new QWidget(header);
    mark->setFixedSize(6, 34);
    mark->setStyleSheet("background: qlineargradient(x1:0, y1:0, x2:0, y2:1,"
                        " stop:0 #7FF0FF, stop:1 #2C8FB8); border-radius: 2px;");

    QVBoxLayout *titleLay = new QVBoxLayout;
    titleLay->setSpacing(2);

    QLabel *title = new QLabel(factorySet::tr("系统设置"), header);
    title->setStyleSheet("color: #DFF6FF; font-size: 24px; font-weight: 600; letter-spacing: 3px;");

    QLabel *subTitle = new QLabel(factorySet::tr("系统配置 / 参数面板"), header);
    subTitle->setStyleSheet("color: #5F93B0; font-size: 11px; letter-spacing: 4px;");

    titleLay->addWidget(title);
    titleLay->addWidget(subTitle);

    lay->addWidget(mark);
    lay->addLayout(titleLay);
    lay->addStretch(1);

    return header;
}

} // namespace

factorySet::factorySet(QWidget* parent)
    : QMainWindow(parent)
{
    setGeometry(0, 0, LCD_WIDTH - 20, LCD_HEIGHT - 60);
    setFixedSize(LCD_WIDTH - 20, LCD_HEIGHT - 60);

    config = g_Config::getInstance();
    stackedWidget = new QStackedWidget(this);
    stackedWidget->setGeometry(0, 0, width(), height());

    // 工厂设置界面
    createFactorySetPage();

    // 彩色相机设置界面
    setColorCameraWidget = new setColorCamera;
    stackedWidget->addWidget(setColorCameraWidget);

    // 设置语言界面
    createSetLanguagePage();

    // 设置通用机型界面
    setMachineModeWidget = new setMachineMode;
    stackedWidget->addWidget(setMachineModeWidget);
    connect(setMachineModeWidget, SIGNAL(resetCamera(int)), setColorCameraWidget, SLOT(onDivChannelListResetBtnClicked(int)));

    // 设置老化测试界面
    createAgeingTestPage();

    // 设置产量测试界面
    createOutputTestPage();

    // FPGA升级
    upgradeFpgaWidget = new UpgradeProgramWidget;
    stackedWidget->addWidget(upgradeFpgaWidget);

    // 设置下位机启动模式界面
    createSetFPGAModePage();

    // 创建背光设置界面
    createBacklightPasswordPage();

    // 创建振动器高低电压设置界面
    createSetFeederVoltage();

    // 创建灯控设置页面
    pageLampCtrl = new LampCtrl;
    stackedWidget->addWidget(pageLampCtrl);
    // 消磁时间、截断时间界面
    m_degaussTimeWidget = new DegaussTime;
    stackedWidget->addWidget(m_degaussTimeWidget);

    //! 振动器外接控制
    m_feederCtrlWidget = new FeederRemoteCtrl;
    stackedWidget->addWidget(m_feederCtrlWidget);

    //! 信号校正参数列表
    m_autoSigListWidget = new autoSigListWidget;
    stackedWidget->addWidget(m_autoSigListWidget);

    //! 通过量测试页面
    m_througPutWidget = new Throughput;
    stackedWidget->addWidget(m_througPutWidget);

    //! 精准剔除页面
    m_tickModeWidget = new tickModeWidget;
    stackedWidget->addWidget(m_tickModeWidget);

    //! 设置AI高度参数设置界面
    setAiParams();

    //! 设置变频器参数设置页面
    createVFDPage();

    connect(setColorCameraWidget, SIGNAL(backToMainWindow()), this, SLOT(backToFactorySet()));
    connect(m_degaussTimeWidget, SIGNAL(backToVenderset()), this, SLOT(onDegaussTimeBackBtnClicked()));

    connect(setMachineModeWidget, SIGNAL(backToFactory()), this, SLOT(backToFactorySet()));
    connect(setMachineModeWidget, SIGNAL(backToFactory()), this, SLOT(factoryUpdateSlt()));
    connect(this, SIGNAL(refreshMachineModeDisplaySig()), setMachineModeWidget, SLOT(refreshMachineModeDisplaySlt()));

    connect(upgradeFpgaWidget, SIGNAL(sBackToFactorySetPage()), this, SLOT(backToFactorySet()));
    connect(this, SIGNAL(sonIntGoToFirstSig()), setColorCameraWidget, SLOT(gotoFirstPageSlt()));
    connect(stackedWidget, SIGNAL(currentChanged(int)), this, SLOT(onStackedWidgetIndexChangedSlt(int)));
    connect(pageLampCtrl, SIGNAL(backToHomePageSig()), this, SLOT(backToFactorySet()));
    connect(m_feederCtrlWidget, SIGNAL(backToHomePageSig()), this, SLOT(backToFactorySet()));
    connect(m_autoSigListWidget, SIGNAL(sBackToFactorySetPage()), this, SLOT(backToFactorySet()));
    connect(m_througPutWidget, SIGNAL(backToHomePageSig()), this, SLOT(backToFactorySet()));
    connect(m_tickModeWidget, SIGNAL(backToHomePageSig()), this, SLOT(backToFactorySet()));
}

factorySet::~factorySet()
{
}

void factorySet::createVFDPage()
{
    m_pVFDPageWidget = new QWidget();
    m_pVFDPageWidget->setGeometry(0, 0, stackedWidget->width(), stackedWidget->height());
    stackedWidget->addWidget(m_pVFDPageWidget);

    VfdCfgInfo cfg_info = ConfigMgr::Instance().GetVfdInfo();

    // 是否使能变频器
    m_pVFDEnableCbx = new myCustomCheckBox(myLan.vfd_enable, cfg_info.enable_);
    // 振动频率
    m_pVFDSetFreqLbl = new myLabel(myLan.vfd_frequency, m_pVFDPageWidget);
    m_pVFDSetFreqLdt = new myLineEdit(QString("%1").arg(cfg_info.frequency_), m_pVFDPageWidget);
    m_pVFDSetFreqLdt->setReadOnly(true);
    m_pVFDSetFreqLdt->setFixedSize(BTN_WIDTH + 20, BTN_HEIGHT);
    // 确认按钮
    m_pVFDOkBtn = new myPushButton(myLan.apply, myIcon.Action_Apply);
    m_pVFDOkBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    // 返回按钮
    m_pVFDBackBtn = new myPushButton(myLan.back, myIcon.Action_Back);
    m_pVFDBackBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    // 变频器操作按钮
    m_pVFDOprBtn = new myPushButton(myLan.start, myIcon.Action_Apply);
    m_pVFDOprBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    m_pVFDOprBtn->setIcon(QIcon(":/res/png2/topbar/workStart.png"));

    QVBoxLayout* upLay = new QVBoxLayout;
    QHBoxLayout* downLay = new QHBoxLayout;
    QVBoxLayout* mainLay = new QVBoxLayout(m_pVFDPageWidget);

    // 振动频率布局
    QHBoxLayout* freqLayout = new QHBoxLayout;
    freqLayout->addWidget(m_pVFDSetFreqLbl);
    freqLayout->addWidget(m_pVFDSetFreqLdt);
    freqLayout->addSpacing(300);

    upLay->setContentsMargins(80, 10, 20, 10);
    upLay->addWidget(m_pVFDEnableCbx, Qt::AlignCenter);
    upLay->addLayout(freqLayout);

    downLay->addWidget(m_pVFDOkBtn, Qt::AlignLeft);
    downLay->addStretch();
    downLay->addWidget(m_pVFDOprBtn, Qt::AlignCenter);
    downLay->addStretch();
    downLay->addWidget(m_pVFDBackBtn, Qt::AlignRight);

    mainLay->addStretch();
    mainLay->addLayout(upLay);
    mainLay->addStretch();
    mainLay->addLayout(downLay);

    connect(m_pVFDEnableCbx, SIGNAL(pressed()), this, SLOT(onVfdEnableChxBtnClicked()));
    connect(m_pVFDSetFreqLdt, SIGNAL(pressed()), this, SLOT(onVfdFrequencyEdtPressSlt()));
    connect(m_pVFDBackBtn, SIGNAL(pressed()), this, SLOT(onVfdSetBackBtnClickedSlt()));
    connect(m_pVFDOkBtn, SIGNAL(pressed()), this, SLOT(onVfdOkBtnClickedSlt()));
    connect(m_pVFDOprBtn, SIGNAL(pressed()), this, SLOT(onVfdOprBtnClickedSlt()));
}

void factorySet::setAiParams()
{
    setAiWidget = new QWidget;
    setAiWidget->setGeometry(0, 0, stackedWidget->width(), stackedWidget->height());
    stackedWidget->addWidget(setAiWidget);

    AiCfgInfo ai_cfg_info = ConfigMgr::Instance().GetAiCfgInfo();

    aiEnbaleChx = new myCustomCheckBox(tr("启用深度学习"), struCnfp.enableAi);
    setAiSureBtn = new myPushButton(myLan.apply, myIcon.Action_Apply);
    setAiSureBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    setAiBackbtn = new myPushButton(myLan.back, myIcon.Action_Back);
    setAiBackbtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));

    // 采集高度配置
    imgFetchHeightLbl = new myLabel(myLan.acquisition_height, setAiWidget);
    imgFetchHeightEdit = new myLineEdit(QString("%1").arg(ai_cfg_info.collect_height_), setAiWidget);
    imgFetchHeightEdit->setReadOnly(true);
    imgFetchHeightEdit->setFixedSize(BTN_WIDTH + 20, BTN_HEIGHT);

    // 推理高度配置
    imgInferHeightLbl = new myLabel(myLan.reasoning_height, setAiWidget);
    imgInferHeightEdit = new myLineEdit(QString("%1").arg(ai_cfg_info.infer_height_), setAiWidget);
    imgInferHeightEdit->setReadOnly(true);
    imgInferHeightEdit->setFixedSize(BTN_WIDTH + 20, BTN_HEIGHT);

    // 图像预览高度配置 
    imgPicHeightLbl = new myLabel(myLan.ai_pic_view_h, setAiWidget);
    imgPicHeightEdit = new myLineEdit(QString("%1").arg(ai_cfg_info.img_view_height_), setAiWidget);
    imgPicHeightEdit->setReadOnly(true);
    imgPicHeightEdit->setFixedSize(BTN_WIDTH + 20, BTN_HEIGHT);

    // 视频预览高度配置 
    imgVideoHeightLbl = new myLabel(myLan.ai_video_view_h, setAiWidget);
    imgVideoHeightEdit = new myLineEdit(QString("%1").arg(ai_cfg_info.video_view_height_), setAiWidget);
    imgVideoHeightEdit->setReadOnly(true);
    imgVideoHeightEdit->setFixedSize(BTN_WIDTH + 20, BTN_HEIGHT);

    // 高精度复选高度配置
    imgSliderHeightLbl = new myLabel(myLan.ai_slider_h, setAiWidget);
    imgSliderHeightEdit = new myLineEdit(QString("%1").arg(ai_cfg_info.sliding_step_), setAiWidget);
    imgSliderHeightEdit->setReadOnly(true);
    imgSliderHeightEdit->setFixedSize(BTN_WIDTH + 20, BTN_HEIGHT);

    QVBoxLayout* upLay = new QVBoxLayout;
    QHBoxLayout* downLay = new QHBoxLayout;
    QVBoxLayout* mainLay = new QVBoxLayout(setAiWidget);

    // 图像采集高度布局
    QHBoxLayout* imgFetchHeightHLayout = new QHBoxLayout;
    imgFetchHeightHLayout->addWidget(imgFetchHeightLbl);
    imgFetchHeightHLayout->addWidget(imgFetchHeightEdit);
    imgFetchHeightHLayout->addSpacing(300);

    // 图像推理高度布局
    QHBoxLayout* imgInferHeightHLayout = new QHBoxLayout;
    imgInferHeightHLayout->addWidget(imgInferHeightLbl);
    imgInferHeightHLayout->addWidget(imgInferHeightEdit);
    imgInferHeightHLayout->addSpacing(300);

    // 图像预览高度布局
    QHBoxLayout* imgPicHeightHLayout = new QHBoxLayout;
    imgPicHeightHLayout->addWidget(imgPicHeightLbl);
    imgPicHeightHLayout->addWidget(imgPicHeightEdit);
    imgPicHeightHLayout->addSpacing(300);

    // 图像视频高度布局
    QHBoxLayout* imgVideoHeightHLayout = new QHBoxLayout;
    imgVideoHeightHLayout->addWidget(imgVideoHeightLbl);
    imgVideoHeightHLayout->addWidget(imgVideoHeightEdit);
    imgVideoHeightHLayout->addSpacing(300);

    // 高精度复选高度布局
    QHBoxLayout* imgSliderHeightHLayout = new QHBoxLayout;
    imgSliderHeightHLayout->addWidget(imgSliderHeightLbl);
    imgSliderHeightHLayout->addWidget(imgSliderHeightEdit);
    imgSliderHeightHLayout->addSpacing(300);


    upLay->setContentsMargins(80, 10, 20, 10);
    upLay->addWidget(aiEnbaleChx, Qt::AlignCenter);
    upLay->addLayout(imgFetchHeightHLayout);
    upLay->addLayout(imgInferHeightHLayout);
    upLay->addLayout(imgPicHeightHLayout);
    upLay->addLayout(imgVideoHeightHLayout);
    upLay->addLayout(imgSliderHeightHLayout);


    downLay->addWidget(setAiSureBtn, Qt::AlignLeft);
    downLay->addStretch();
    downLay->addWidget(setAiBackbtn, Qt::AlignRight);
    mainLay->addStretch();
    mainLay->addLayout(upLay);
    mainLay->addStretch();
    mainLay->addLayout(downLay);

    connect(aiEnbaleChx, SIGNAL(pressed()), this, SLOT(onAiEnbaleChxBtnClicked()));
    connect(imgFetchHeightEdit, SIGNAL(pressed()), this, SLOT(onImgFetchHeightEditPressedSlt()));
    connect(imgInferHeightEdit, SIGNAL(pressed()), this, SLOT(onImgInferHeightEditPressedSlt()));
    connect(imgPicHeightEdit, SIGNAL(pressed()), this, SLOT(onImgPicHeightEditPressedSlt()));
    connect(imgVideoHeightEdit, SIGNAL(pressed()), this, SLOT(onImgVideoHeightEditPressedSlt()));
    connect(imgSliderHeightEdit, SIGNAL(pressed()), this, SLOT(onImgSliderHeightEditPressedSlt()));
    connect(setAiSureBtn, SIGNAL(pressed()), this, SLOT(onSetAiSureBtnClicked()));
    connect(setAiBackbtn, SIGNAL(pressed()), this, SLOT(onSetAiBackBtnClicked()));
}

void factorySet::onVfdOkBtnClickedSlt()
{
    VfdCfgInfo cfg_info;
    cfg_info.enable_ = m_pVFDEnableCbx->getChecked();
    cfg_info.frequency_ = m_pVFDSetFreqLdt->text().toFloat();
    ConfigMgr::Instance().SetVfdInfo(cfg_info);
    // 更新变频器振动频率
    myFlow.chgVFDFreq();
}

void factorySet::onVfdOprBtnClickedSlt()
{
    if (1 == struGsh.bStatFeed)
    {
        LOG_WARN_STM("==== feeding, so ignore it!==================");
        return;
    }

    LOG_INFO_STM("struGsh.bStatFeed:" << struGsh.bStatFeed << ", m_bVFDStart:" << m_bVFDStart);
    // 下发变频器操作指令
    if (m_bVFDStart)
    {
        // 停止变频器
        myFlow.operatorVFG(false);
        m_pVFDOprBtn->setText(myLan.start);
        m_pVFDOprBtn->setIcon(QIcon(":/res/png2/topbar/workStart.png"));
        m_bVFDStart = false;
    }
    else
    {
        // 启动变频器
        myFlow.operatorVFG(true);
        m_pVFDOprBtn->setText(myLan.stop);
        m_pVFDOprBtn->setIcon(QIcon(":/res/png2/topbar/workStop.png"));
        m_bVFDStart = true;
    }
}

void factorySet::onSetAiSureBtnClicked()
{
    AiCfgInfo cfg_info;
    struCnfp.enableAi = aiEnbaleChx->getChecked();
    cfg_info.collect_height_ = imgFetchHeightEdit->text().toShort();
    cfg_info.infer_height_ = imgInferHeightEdit->text().toShort();
    cfg_info.img_view_height_ = imgPicHeightEdit->text().toShort();
    cfg_info.video_view_height_ = imgVideoHeightEdit->text().toShort();
    cfg_info.sliding_step_ = imgSliderHeightEdit->text().toShort();
    ConfigMgr::Instance().SetAiCfgInfo(cfg_info);

    emit aiEnableChangedSig(struCnfp.enableAi);
    myFlow.initUdpImagPara();
}

void factorySet::onSetAiBackBtnClicked()
{
    stackedWidget->setCurrentIndex(FACTORY_SET_PAGE);
}

void factorySet::onAiEnbaleChxBtnClicked()
{
    LOG_INFO_STM("ai enable:" << aiEnbaleChx->getChecked());
    struCnfp.enableAi = aiEnbaleChx->getChecked();

    // 及时通知操作级别页面显隐AI入口按钮
    emit aiEnableChangedSig(struCnfp.enableAi);
}

void factorySet::onImgFetchHeightEditPressedSlt()
{
    myInputPanel inputDlg(intType, 0, 65535, ConfigMgr::Instance().GetAiCfgInfo().collect_height_);
    int ret = inputDlg.exec();
    if (ret == QDialog::Accepted)
    {
        quint16 value = inputDlg.getValue();
        QString str = QString("%1").arg(value);
        imgFetchHeightEdit->setText(str);
    }
}

void factorySet::onImgInferHeightEditPressedSlt()
{
    myInputPanel inputDlg(intType, 0, 65535, ConfigMgr::Instance().GetAiCfgInfo().infer_height_);
    int ret = inputDlg.exec();
    if (ret == QDialog::Accepted)
    {
        quint16 value = inputDlg.getValue();
        QString str = QString("%1").arg(value);
        imgInferHeightEdit->setText(str);
    }
}

void factorySet::onImgPicHeightEditPressedSlt()
{
    myInputPanel inputDlg(intType, 0, 65535, ConfigMgr::Instance().GetAiCfgInfo().img_view_height_);
    int ret = inputDlg.exec();
    if (ret == QDialog::Accepted)
    {
        quint16 value = inputDlg.getValue();
        QString str = QString("%1").arg(value);
        imgPicHeightEdit->setText(str);
    }
}

void factorySet::onImgVideoHeightEditPressedSlt()
{
    myInputPanel inputDlg(intType, 0, 65535, ConfigMgr::Instance().GetAiCfgInfo().video_view_height_);
    int ret = inputDlg.exec();
    if (ret == QDialog::Accepted)
    {
        quint16 value = inputDlg.getValue();
        QString str = QString("%1").arg(value);
        imgVideoHeightEdit->setText(str);
    }
}

void factorySet::onImgSliderHeightEditPressedSlt()
{
    myInputPanel inputDlg(intType, 0, 65535, ConfigMgr::Instance().GetAiCfgInfo().sliding_step_);
    int ret = inputDlg.exec();
    if (ret == QDialog::Accepted)
    {
        quint16 value = inputDlg.getValue();
        int fetch_h = imgFetchHeightEdit->text().toShort();
        int inf_h = imgInferHeightEdit->text().toShort();
        // 高精度复选高度必须小于等于采集高度或推理高度最小值的一般
        int sld_h = qMin(fetch_h, inf_h) / 2;
        value = (value > sld_h) ? sld_h : value;
        QString str = QString("%1").arg(value);
        imgSliderHeightEdit->setText(str);
    }
}

/* 生成工厂设置界面 */
void factorySet::createFactorySetPage()
{
    factorySetWidget = new QWidget(stackedWidget);
    factorySetWidget->setGeometry(0, 0, stackedWidget->width(), stackedWidget->height());
    factorySetWidget->setFixedSize(LCD_WIDTH - 20, LCD_HEIGHT - 80);


    upLay = new QGridLayout;
    downLay = new QHBoxLayout;
    mainLay = new QVBoxLayout(factorySetWidget);

    setColorCameraBtn = new myPushButton(QString(myLan.camera_new), QIcon(), true, true);
    //    setColorCameraBtn = new myPushButton("相机参数", QIcon(), true, true);

    setLanguageBtn = new myPushButton(myLan.language, QIcon(), true, true);
    //    setLanguageBtn = new myPushButton("语言设定", QIcon(), true, true);

    setAiBtn = new myPushButton(tr("深度学习设置"), QIcon(), true, true);

    clearRunningTimeBtn = new myPushButton(myLan.clear_running_time, QIcon(), true, true);
    ageingTestBtn = new myPushButton(QString(myLan.old_test), QIcon(), true, true);
    updateARMBtn = new myPushButton(myLan.upgrade_screen, QIcon(), true, true);
    setFPGAStartModeBtn = new myPushButton(myLan.init_mode, QIcon(), true, true);

    setMachineModeBtn = new myPushButton(QString(myLan.set_machine), QIcon(), true, true);

    //    setMachineModeBtn = new myPushButton("机型设定", QIcon(), true, true);

    calibrationTSBtn = new myPushButton(myLan.ts_calibrate, QIcon(), true, true);
    //    calibrationTSBtn = new myPushButton("触摸屏校正", QIcon(), true, true);


    outPutTestBtn = new myPushButton(myLan.throughput_test, QIcon(), true, true);
    updateFPGABtn = new myPushButton(myLan.upgrade_fpga, QIcon(), true, true);
    setBacklightPasswordBtn = new myPushButton(myLan.set_screensaver, QIcon(), true, true);

    setFeederVoltageBtn = new myPushButton(QString(myLan.set_vib_voltage), QIcon(), true, true);

    //    setFeederVoltageBtn = new myPushButton("振动器电压", QIcon(), true, true);

    factorySetBackBtn = new myPushButton(myLan.back, QIcon(), true, true);
    lampCtrlBtn = new myPushButton(QString(myLan.setLight), QIcon(), true, true);
    degaussTimeBtn = new myPushButton(QString(myLan.tdemag), QIcon(), true, true);
    m_feederCtrlBtn = new myPushButton(myLan.feeder_remote_control, QIcon(), true, true);
    m_througPutBtn = new myPushButton(QString(myLan.test_output), QIcon(), true, true);
    m_tickModeBtn = new myPushButton(myLan.tick_mode, QIcon(), true, true);

    m_setNetWorkBtn = new myPushButton(myLan.network, QIcon(), true, true);
    m_sysHelpBtn = new myPushButton(myLan.help, QIcon(), true, true);
    m_sysInfoBtn = new myPushButton(myLan.device, QIcon(), true, true);

    setAiBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));

    m_pVFDBtn = new myPushButton(myLan.vfd_name, QIcon(), true, true);
    m_pVFDBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));

    //设备加密
    m_encryptBtn = new myPushButton(myLan.encrypt, QIcon(), true, true);
    setColorCameraBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    setLanguageBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    clearRunningTimeBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    ageingTestBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    updateARMBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    setFPGAStartModeBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    setMachineModeBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    calibrationTSBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    outPutTestBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    updateFPGABtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    setBacklightPasswordBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    setFeederVoltageBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    factorySetBackBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    lampCtrlBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    degaussTimeBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    m_feederCtrlBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    m_througPutBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    m_tickModeBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));

    m_encryptBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    m_setNetWorkBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    m_sysHelpBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    m_sysInfoBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));

    /* 科技感卡片：12 个功能按钮统一改为 9-slice 底框 + 左侧图标 + 文字左对齐
       素材约定目录 res/png2/system_setting/（见 doc 下的素材生成指令） */
    applySysSetCard(setColorCameraBtn,       "icon_camera.png",       1);
    applySysSetCard(setMachineModeBtn,       "icon_machine.png",      2);
    applySysSetCard(setLanguageBtn,          "icon_language.png",     3);
    applySysSetCard(calibrationTSBtn,        "icon_calibrate.png",    4);
    applySysSetCard(degaussTimeBtn,          "icon_tdemag.png",       5);
    applySysSetCard(setFPGAStartModeBtn,     "icon_initmode.png",     6);
    applySysSetCard(m_througPutBtn,          "icon_testoutput.png",   7);
    applySysSetCard(ageingTestBtn,           "icon_oldtest.png",      8);
    applySysSetCard(setBacklightPasswordBtn, "icon_screensaver.png",  9);
    applySysSetCard(setFeederVoltageBtn,     "icon_vib.png",         10);
    applySysSetCard(setAiBtn,                "icon_deeplearning.png", 11);
    applySysSetCard(m_pVFDBtn,               "icon_frequency.png",   12);

    /* 返回按钮：同款 9-slice 底框 */
    factorySetBackBtn->setStyleSheet(QString(
        "QPushButton { border: none;"
        "  border-image: url(%1back_button.png) 7 7 7 7 stretch stretch;"
        "  color: #CFEFFF; font-size: 14px; }"
        "QPushButton:hover { color: #FFFFFF; }"
    ).arg(kSysSetRes));

    upLay->setContentsMargins(20, 26, 20, 20);
    upLay->setHorizontalSpacing(20);
    upLay->setVerticalSpacing(18);

    factoryUpdateSlt();

    downLay->addStretch();
    downLay->addWidget(factorySetBackBtn, Qt::AlignRight);
    //! 顶部标题栏（科技感重设计）
    mainLay->addWidget(createSysSetHeader(factorySetWidget));
    mainLay->addLayout(upLay);
    mainLay->addStretch();
    mainLay->addLayout(downLay);
    stackedWidget->addWidget(factorySetWidget);

    /* 本页所有按钮字体统一调小一号（需在按钮加入布局、挂到本页后再设置） */
    QFont pageBtnFont = config->getFont(DEFAULT_FONT_SIZE);
    pageBtnFont.setPixelSize(pageBtnFont.pixelSize() - 2);
    foreach (myPushButton *btn, factorySetWidget->findChildren<myPushButton *>()) {
        btn->setFont(pageBtnFont);
    }

    /* 设置不同按键的响应函数 */
    connect(factorySetBackBtn, SIGNAL(pressed()), this, SLOT(onFactoryBackBtnClicked()));
    connect(setColorCameraBtn, SIGNAL(pressed()), this, SLOT(onSetColorCameraBtnClicked()));
    connect(setLanguageBtn, SIGNAL(pressed()), this, SLOT(onSetLanguageBtnClicked()));
    connect(setMachineModeBtn, SIGNAL(pressed()), this, SLOT(onSetMachineModeBtnClicked()));
    connect(clearRunningTimeBtn, SIGNAL(pressed()), this, SLOT(onClearRunningTimeBtnClicked()));
    connect(calibrationTSBtn, SIGNAL(pressed()), this, SLOT(onCalibrationBtnClicked()));
    connect(ageingTestBtn, SIGNAL(pressed()), this, SLOT(onAgeingTestBtnClicked()));
    connect(outPutTestBtn, SIGNAL(pressed()), this, SLOT(onOutputTestBtnClicked()));
    connect(updateARMBtn, SIGNAL(pressed()), this, SLOT(onUpdateARMBtnClicked()));
    connect(updateFPGABtn, SIGNAL(pressed()), this, SLOT(onUpdateFPGABtnClicked()));
    connect(setFPGAStartModeBtn, SIGNAL(pressed()), this, SLOT(onSetFPGAStartModeBtnClicked()));
    connect(setFeederVoltageBtn, SIGNAL(pressed()), this, SLOT(onSetFeederVolatageBtnClicked()));
    connect(setBacklightPasswordBtn, SIGNAL(pressed()), this, SLOT(onSetBacklightPasswordBtnClicked()));
    connect(lampCtrlBtn, SIGNAL(pressed()), this, SLOT(onLampCtrlBtnClicked()));
    connect(degaussTimeBtn, SIGNAL(pressed()), this, SLOT(onDegaussTimeBtnClicked()));
    connect(m_feederCtrlBtn, SIGNAL(pressed()), this, SLOT(onFeederCtrlBtnPressed()));
    connect(m_througPutBtn, SIGNAL(pressed()), this, SLOT(onThroughPutBtnPressedSlt()));      //吞吐量按钮
    connect(m_tickModeBtn, SIGNAL(pressed()), this, SLOT(onTickModeBtnPressedSlt()));
    connect(setAiBtn, SIGNAL(pressed()), this, SLOT(onAiSetBtnPressedSlt()));
    connect(m_encryptBtn, SIGNAL(pressed()), this, SLOT(onEncryptBtnBtnClickedSlt()));
    connect(m_pVFDBtn, SIGNAL(pressed()), this, SLOT(onVfdSetBtnClickedSlt()));

    //! 创建内嵌设置面板（默认隐藏，点对应卡片时在页面底部展开）
    createLangPanel();
    createTdemagPanel();
    createInitModePanel();
    createOldTestPanel();
    createAiPanel();
    createVibPanel();
    createPwdPanel();
    createVfdPanel();
    createMachinePanel();
    createCameraPanel();
    createOutputPanel();

    //! 点击其它卡片或面板内按钮时收起产量面板
    foreach (myPushButton *btn, factorySetWidget->findChildren<myPushButton *>()) {
        if (btn != m_througPutBtn) {
            connect(btn, &QPushButton::pressed, this, [this]() {
                if (m_outputPanel && m_outputPanel->isVisible()) {
                    m_outputPanel->hide();
                    m_outputTimer->stop();
                }
            });
        }
    }
}

void factorySet::factoryUpdateSlt()
{
    switch (struCnfe.nMachine)
    {
    case MACHINE_CF:
    case MACHINE_CG:
    {
        //                qDebug()<<"AuthenticationLevel"<<struGsh.nAuthenticationLevel<<endl;
        upLay->addWidget(setColorCameraBtn, 0, 0);
        upLay->addWidget(setMachineModeBtn, 0, 1);
        upLay->addWidget(setLanguageBtn, 0, 2);
        upLay->addWidget(calibrationTSBtn, 0, 3);
        upLay->addWidget(degaussTimeBtn, 1, 0);
        upLay->addWidget(setFPGAStartModeBtn, 1, 1);
        upLay->addWidget(m_througPutBtn, 1, 2);
        upLay->addWidget(ageingTestBtn, 1, 3);
        upLay->addWidget(setBacklightPasswordBtn, 2, 0);
        upLay->addWidget(setFeederVoltageBtn, 2, 1);
        //                  upLay->addWidget(lampCtrlBtn, 2, 3);
        upLay->addWidget(setAiBtn, 2, 2);
        upLay->addWidget(m_pVFDBtn, 2, 3);

        upLay->addWidget(updateARMBtn, 3, 0);
        upLay->addWidget(updateFPGABtn, 3, 1);
        upLay->addWidget(m_encryptBtn, 3, 2);
        upLay->addWidget(m_sysHelpBtn, 3, 3);

        upLay->addWidget(m_setNetWorkBtn, 4, 0);
        upLay->addWidget(m_sysInfoBtn, 4, 1);

        if (struGsh.nAuthenticationLevel == 1)
        {
            setColorCameraBtn->show();
            setMachineModeBtn->show();
            setLanguageBtn->show();
            m_througPutBtn->show();
            ageingTestBtn->show();
            calibrationTSBtn->show();
            setBacklightPasswordBtn->show();
            setFeederVoltageBtn->show();
            degaussTimeBtn->show();
            lampCtrlBtn->show();
            setFPGAStartModeBtn->show();
            setAiBtn->show();
            m_pVFDBtn->show();

            updateARMBtn->hide();
            updateFPGABtn->hide();
            m_setNetWorkBtn->hide();
            m_sysHelpBtn->hide();
            m_sysInfoBtn->hide();
            m_encryptBtn->hide();
        }
        if (struGsh.nAuthenticationLevel == 2)
        {

            setColorCameraBtn->hide();
            setMachineModeBtn->hide();
            setLanguageBtn->hide();
            m_througPutBtn->hide();
            ageingTestBtn->hide();
            calibrationTSBtn->hide();
            setBacklightPasswordBtn->hide();
            setFeederVoltageBtn->hide();
            degaussTimeBtn->hide();
            lampCtrlBtn->hide();
            setFPGAStartModeBtn->hide();
            setAiBtn->hide();
            m_pVFDBtn->hide();

            updateARMBtn->show();
            updateFPGABtn->show();
            m_setNetWorkBtn->show();
            m_sysHelpBtn->show();
            m_sysInfoBtn->show();
            m_encryptBtn->show();
        }

        lampCtrlBtn->hide();
        m_setNetWorkBtn->hide();
        m_sysInfoBtn->hide();
        //                m_encryptBtn->hide();

        //                upLay->addWidget(setMachineModeBtn, 0, 0);
        //                upLay->addWidget(setFPGAStartModeBtn, 0, 1);
        //                upLay->addWidget(setColorCameraBtn, 1, 0);
        //                upLay->addWidget(setLanguageBtn, 1, 1);
        //                upLay->addWidget(setFeederVoltageBtn, 2, 0);
        //                upLay->addWidget(degaussTimeBtn, 2, 1);
        //                upLay->addWidget(m_througPutBtn, 3, 0);
        //                upLay->addWidget(ageingTestBtn, 3, 1);
        //                upLay->addWidget(updateARMBtn, 4, 0);
        //                upLay->addWidget(updateFPGABtn, 4, 1);
        //                upLay->addWidget(calibrationTSBtn, 5, 0);
        //                upLay->addWidget(setBacklightPasswordBtn, 5, 1);
        //                upLay->addWidget(m_encryptBtn, 6, 0);

    }
    break;
    default:
        break;
    }
}

/* 生成语言设置界面 */
void factorySet::createSetLanguagePage()
{
    langWidget = new QWidget;
    langWidget->setGeometry(0, 0, stackedWidget->width(), stackedWidget->height());

    QHBoxLayout* upLay = new QHBoxLayout;
    QHBoxLayout* downLay = new QHBoxLayout;
    QVBoxLayout* mainLay = new QVBoxLayout(langWidget);

    langList = new QListWidget(langWidget);
    langList->setIconSize(QSize(ICON_WID, ICON_HEI));
    langList->setMinimumWidth(500);

    for (int i = 0; i < MAX_LANG; i++)
    {
        items[i] = new QListWidgetItem;
        items[i]->setFont(config->getFont(DEFAULT_FONT_SIZE));
        items[i]->setSizeHint(QSize(50, 60));
        langList->addItem(items[i]);
    }

    langSureBtn = new myPushButton(myLan.apply, myIcon.Action_Apply);
    langCancelBtn = new myPushButton(myLan.back, myIcon.Action_Back);
    langSureBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    langCancelBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));

    upLay->setContentsMargins(0, 25, 0, 10);
    upLay->addStretch();
    upLay->addWidget(langList);
    upLay->addStretch();
    downLay->addWidget(langSureBtn, Qt::AlignLeft);
    downLay->addStretch();
    downLay->addWidget(langCancelBtn, Qt::AlignRight);
    mainLay->addLayout(upLay);
    mainLay->addLayout(downLay);

    stackedWidget->addWidget(langWidget);

    connect(langCancelBtn, SIGNAL(pressed()), this, SLOT(onLangCancelBtnClicked()));
    connect(langSureBtn, SIGNAL(pressed()), this, SLOT(onLangSureBtnClicked()));
}

/* 老化测试界面 */
void factorySet::createAgeingTestPage()
{
    ageingTestWidget = new QWidget;
    ageingTestWidget->setGeometry(0, 0, width(), height());
    m_nMachineTestFlag = (struGsh.bFlagMachinetest == 0) ? 0 : 1;
    m_nDetectFre = struGsh.nSelfExamineFre;

    int groupWidth = 320;
    int groupHeight = 140;

    QHBoxLayout* upLay = new QHBoxLayout;
    QHBoxLayout* midLay = new QHBoxLayout;
    QHBoxLayout* downLay = new QHBoxLayout;
    QVBoxLayout* mainLay = new QVBoxLayout(ageingTestWidget);

    runningModeGroup = new myMutex(Qt::Vertical, m_nMachineTestFlag, ageingTestWidget);
    runningModeGroup->setNum(2);
    runningModeGroup->setTitle(myLan.run_mode);
    runningModeGroup->setLabelText(myLan.normal, myLan.run_test);
    runningModeGroup->setMinimumSize(QSize(groupWidth, groupHeight));
    /* 深色背景文字统一白色 */
    runningModeGroup->setStyleSheet(QStringLiteral("QLabel { color: #FFFFFF; background: transparent; } QGroupBox { color: #FFFFFF; }"));
    
    QGroupBox* ageingTestFre = new QGroupBox(myLan.run_fre, ageingTestWidget);
    ageingTestFre->setFont(config->getFont());
    ageingTestFre->setMinimumSize(QSize(groupWidth, groupHeight));
    /* 深色背景文字统一白色 */
    ageingTestFre->setStyleSheet(QStringLiteral("QGroupBox { color: #FFFFFF; }"));
    QHBoxLayout* groupLay = new QHBoxLayout(ageingTestFre);
    ageingTestValueBar = new myValueBar(0, 255, 1, 10, m_nDetectFre, ageingTestFre);
    groupLay->addWidget(ageingTestValueBar);

    ageingTestSureBtn = new myPushButton(myLan.apply, myIcon.Action_Apply);
    ageingTestSureBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    ageingTestBackBtn = new myPushButton(myLan.back, myIcon.Action_Back);
    ageingTestBackBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));

    upLay->addStretch();
    upLay->addWidget(runningModeGroup);
    upLay->addStretch();
    midLay->addStretch();
    midLay->addWidget(ageingTestFre);
    midLay->addStretch();
    downLay->addWidget(ageingTestSureBtn, Qt::AlignLeft);
    downLay->addStretch();
    downLay->addWidget(ageingTestBackBtn, Qt::AlignRight);
    mainLay->addSpacing(20);
    mainLay->addLayout(upLay);
    if (LCD_WIDTH == 640)
        mainLay->addSpacing(20);
    else
        mainLay->addSpacing(50);

    mainLay->addLayout(midLay);
    mainLay->addSpacing(20);
    mainLay->addLayout(downLay);

    connect(ageingTestSureBtn, SIGNAL(pressed()), this, SLOT(onAgeingTestSureBtnClicked()));
    connect(ageingTestBackBtn, SIGNAL(pressed()), this, SLOT(onAgeingTestBackBtnClicked()));
    connect(ageingTestValueBar, SIGNAL(valueChanged(int)), this, SLOT(onAgeingTestValueChangedSlt(int)));
    connect(runningModeGroup, SIGNAL(indexChanged(int)), this, SLOT(onAgeingTestFlagChangedSlt(int)));
    stackedWidget->addWidget(ageingTestWidget);
}

/* 生成产量测试界面 */
void factorySet::createOutputTestPage()
{
    outputTestWidget = new QWidget;
    outputTestWidget->setGeometry(0, 0, stackedWidget->width(), stackedWidget->height());

    QHBoxLayout* upLay = new QHBoxLayout;
    QHBoxLayout* midLay = new QHBoxLayout;
    QHBoxLayout* downLay = new QHBoxLayout;
    QVBoxLayout* mainLay = new QVBoxLayout(outputTestWidget);

    int groupWidth = 400;
    int groupHeight = 100;

    QGroupBox* testTimeGroup = new QGroupBox(myLan.test_time, outputTestWidget);
    testTimeGroup->setFont(config->getFont());
    testTimeGroup->setMinimumSize(QSize(groupWidth, groupHeight));
    QGridLayout* testTimeLayout = new QGridLayout;

    QSize btnSize = config->getBtnSize(SMALL_BTN_SIZE);
    outputTestMinusBtn = new myPushButton(myIcon.Action_Minus, btnSize);
    outputTestPlusBtn = new myPushButton(myIcon.Action_Plus, btnSize);
    outputTestMinusBtn->setTechAdjustStyle(false);
    outputTestPlusBtn->setTechAdjustStyle(true);

    outputTestSlider = new QSlider(Qt::Horizontal);
    outputTestSlider->setFixedSize(QSize(300, 40));
    outputTestSlider->setSliderPosition(5);
    outputTestSlider->setRange(0, 99);
    outputTestSlider->setValue(10);
    outputTestSlider->setStyleSheet("QSlider::groove:horizontal{border: 1px solid #999999;height: 45px; background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #B1B1B1, stop:1 #c4c4c4);     margin: 2px 0; }  QSlider::handle:horizontal {background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #b4b4b4, stop:1 #8f8f8f);     border: 1px solid #5c5c5c;     width: 45px;     margin: -2px 0;border-radius: 3px; }");
    outputTestTimeNum = new QLCDNumber(2);
    outputTestTimeNum->setFixedSize(QSize(60, 45));
    outputTestTimeNum->display(10);
    testTimeLayout->addWidget(outputTestMinusBtn, 0, 0, 1, 1);
    testTimeLayout->addWidget(outputTestSlider, 0, 1, 1, 5);
    testTimeLayout->addWidget(outputTestPlusBtn, 0, 6, 1, 1);
    testTimeLayout->addWidget(outputTestTimeNum, 0, 7, 1, 1);
    testTimeGroup->setLayout(testTimeLayout);

    outputTestStartBtn = new myPushButton(myLan.start, myIcon.Media_Start);
    outputTestStartBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    outputTestBackBtn = new myPushButton(myLan.back, myIcon.Action_Back);
    outputTestBackBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));

    upLay->addStretch();
    upLay->addWidget(testTimeGroup);
    upLay->addStretch();
    midLay->addStretch();
    midLay->addWidget(outputTestStartBtn);
    midLay->addStretch();
    downLay->addStretch();
    downLay->addWidget(outputTestBackBtn);
    mainLay->addStretch();
    mainLay->addLayout(upLay);
    mainLay->addLayout(midLay);
    mainLay->addStretch();
    mainLay->addLayout(downLay);

    stackedWidget->addWidget(outputTestWidget);

    connect(outputTestSlider, SIGNAL(valueChanged(int)), outputTestTimeNum, SLOT(display(int)));
    connect(outputTestStartBtn, SIGNAL(pressed()), this, SLOT(onOutputTestStartBtnClicked()));
    connect(outputTestBackBtn, SIGNAL(pressed()), this, SLOT(onOutputTestBackBtnClicked()));
    connect(outputTestMinusBtn, SIGNAL(pressed()), this, SLOT(onOutputTestMinusBtnClicked()));
    connect(outputTestPlusBtn, SIGNAL(pressed()), this, SLOT(onOutputTestPlusBtnClicked()));
}

/* 生成下位机启动模式设置界面 */
void factorySet::createSetFPGAModePage()
{
    setFPGAUserModeWidget = new QWidget;
    setFPGAUserModeWidget->setGeometry(0, 0, stackedWidget->width(), stackedWidget->height());
    setFPGAModeParams();

    QHBoxLayout* upLay = new QHBoxLayout;
    QHBoxLayout* downLay = new QHBoxLayout;
    QVBoxLayout* mainLay = new QVBoxLayout(setFPGAUserModeWidget);
    int groupHei = 300;

    intModeGroup = new myMutex(Qt::Vertical, m_nIntMode, setFPGAUserModeWidget);
    intModeGroup->setContentsMargins(1, 1, 1, 1);
    intModeGroup->setLabelText(myLan.mode_1, myLan.mode_2, myLan.mode_3);
    intModeGroup->setTitle(myLan.interface_board);
    intModeGroup->setMinimumHeight(groupHei);
    /* 选中标记改用对号图标，与算法设置页勾选框一致 */
    intModeGroup->setCheckIndicator(true);
    /* 深色背景文字统一白色 */
    intModeGroup->setStyleSheet(QStringLiteral("QLabel { color: #FFFFFF; background: transparent; } QGroupBox { color: #FFFFFF; }"));

    colorModeGroup = new myMutex(Qt::Vertical, m_nColorMode, setFPGAUserModeWidget);
    colorModeGroup->setContentsMargins(1, 1, 1, 1);
    colorModeGroup->setLabelText(myLan.mode_1, myLan.mode_2, myLan.mode_3);
    colorModeGroup->setTitle(myLan.color_board);
    colorModeGroup->setMinimumHeight(groupHei);
    /* 选中标记改用对号图标，与算法设置页勾选框一致 */
    colorModeGroup->setCheckIndicator(true);
    /* 深色背景文字统一白色 */
    colorModeGroup->setStyleSheet(QStringLiteral("QLabel { color: #FFFFFF; background: transparent; } QGroupBox { color: #FFFFFF; }"));

    setModeSureBtn = new myPushButton(myLan.apply, myIcon.Action_Apply);
    setModeSureBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    setModeBackbtn = new myPushButton(myLan.back, myIcon.Action_Back);
    setModeBackbtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));

    upLay->addWidget(intModeGroup);
    upLay->addSpacing(10);
    upLay->addWidget(colorModeGroup);
    upLay->addSpacing(10);
    downLay->addWidget(setModeSureBtn, Qt::AlignLeft);
    downLay->addStretch();
    downLay->addWidget(setModeBackbtn, Qt::AlignRight);
    mainLay->addStretch();
    mainLay->addLayout(upLay);
    mainLay->addStretch();
    mainLay->addLayout(downLay);

    connect(setModeSureBtn, SIGNAL(pressed()), this, SLOT(onSetModeSureBtnClicked()));
    connect(setModeBackbtn, SIGNAL(pressed()), this, SLOT(onSetModeBackBtnClicked()));
    connect(intModeGroup, SIGNAL(indexChanged(int)), this, SLOT(onIntModeChangedSlt(int)));
    connect(colorModeGroup, SIGNAL(indexChanged(int)), this, SLOT(onColorModeChangedSlt(int)));

    stackedWidget->addWidget(setFPGAUserModeWidget);
}

/* FPGA模式参数的设置 */
void factorySet::setFPGAModeParams()
{
    //除以2是因为模式的索引号0、1、2对应的参数为1、2、4
    m_nIntMode = struCnfp.nInterfaceBoardMode / 2;
    m_nColorMode = struCnfp.nColorBoardMode / 2;
}

/* 响应子界面返回主界面的操作 */
void factorySet::backToFactorySet()
{
    stackedWidget->setCurrentIndex(FACTORY_SET_PAGE);
    factoryUpdateSlt();
}

/* 响应厂家设置界面的返回按钮　*/
void factorySet::onFactoryBackBtnClicked()
{
    myFlow.updateOnoff(1);
    emit goToHomePage();
}

/* 响应厂家设置界面的设置彩色相机按钮　*/
/*!
 * \brief Camera 卡片：在页面底部展开四个入口按钮面板（再次点击收起）
 */
void factorySet::onSetColorCameraBtnClicked()
{
    if (!m_cameraPanel)
    {
        return;
    }

    //! 再次点击 Camera 卡片则收起
    if (m_cameraPanel->isVisible())
    {
        m_cameraPanel->hide();
        return;
    }

    //! 各内嵌面板互斥
    m_langPanel->hide();
    m_tdemagPanel->hide();
    m_initPanel->hide();
    m_oldTestPanel->hide();
    m_aiPanel->hide();
    m_vibPanel->hide();
    m_pwdPanel->hide();
    m_vfdPanel->hide();
    m_machinePanel->hide();

    m_cameraPanel->show();
    m_cameraPanel->raise();
}

/* 响应厂家设置界面的设置语言按钮　*/
void factorySet::onSetLanguageBtnClicked()
{
    if (!m_langPanel)
    {
        return;
    }

    //! 再次点击 Language 卡片则收起面板
    if (m_langPanel->isVisible())
    {
        m_langPanel->hide();
        return;
    }

    //! 首次展开时构建可选语言列表（沿用原语言页的数据源）
    if (m_langOrder.isEmpty())
    {
        struCnfe.nLangList[0] = 20;
        for (int i = 0; i < 20; i++)
        {
            struCnfe.nLangList[i + 1] = i + 1;
        }
        for (int i = 0; i < struCnfe.nLangList[0] && i < MAX_LANG; i++)
        {
            m_langOrder.append(struCnfe.nLangList[i + 1]);
        }
    }

    //! 各内嵌面板互斥：展开语言面板时收起其余面板
    m_tdemagPanel->hide();
    m_initPanel->hide();
    m_oldTestPanel->hide();
    m_aiPanel->hide();
    m_vibPanel->hide();
    m_pwdPanel->hide();
    m_vfdPanel->hide();
    m_machinePanel->hide();
    m_cameraPanel->hide();

    m_langPage = 0;
    m_langSelLang = struCnfg.nLang;
    updateLangPage();

    //! 固定在页面底部展开，不再切换 stackedWidget 页面
    m_langPanel->show();
    m_langPanel->raise();
}

/* 响应语言设置界面的确认按钮 */
void factorySet::onLangSureBtnClicked()
{
    int oldLang = struCnfg.nLang;
    int newLang = nLangIndex[langList->currentRow()];

    if (newLang != oldLang)
    {
        myMessageBox mesBox(MSG_QUES, myLan.cfm_change_language);
        int ret = mesBox.exec();
        if (ret == QDialog::Accepted)
        {
            struCnfg.nLang = newLang;
            myFlow.setLang();
            myFlow.saveCamera();
            myFlow.saveGlobal();
            myFlow.saveProfile();
            system("./myrestart.sh");
        }

        return;
    }
    stackedWidget->setCurrentIndex(FACTORY_SET_PAGE);
}

/* 响应语言设置界面的取消按钮　*/
void factorySet::onLangCancelBtnClicked()
{
    stackedWidget->setCurrentIndex(FACTORY_SET_PAGE);
}

/*!
 * \brief 创建内嵌语言选择面板（固定区域；参考 doc/设置页_语言内嵌面板.html）
 *        面板默认隐藏，点击 Language 卡片时在页面底部展开，不切换页面；
 *        每页 10 项（5 列 × 2 行），左右翻页按钮替代滑条，适配触摸屏。
 */
void factorySet::createLangPanel()
{
    const int kPerPage = 10;
    //! 左右与上方卡片网格对齐：卡片区左右边距各 20px
    const int panelW = LCD_WIDTH - 20 - 40;
    const int panelH = 250;
    const int panelX = 20;
    const int panelY = factorySetWidget->height() - 84 - panelH;

    m_langPage = 0;
    m_langSelLang = struCnfg.nLang;

    m_langPanel = new QWidget(factorySetWidget);
    m_langPanel->setObjectName("langPanel");
    m_langPanel->setGeometry(panelX, panelY, panelW, panelH);
    m_langPanel->setStyleSheet(
        "QWidget#langPanel {"
        "  border: 1px solid rgba(79,209,232,89);"
        "  border-radius: 10px;"
        "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1,"
        "    stop:0 rgba(14,38,58,240), stop:1 rgba(8,22,36,245));"
        "}");

    QLabel *title = new QLabel("LANGUAGE SELECTION", m_langPanel);
    title->setGeometry(20, 10, 320, 20);
    title->setStyleSheet("color:#5F9FBE; font-size:11px; letter-spacing:3px; background:transparent;");

    m_langPageLab = new QLabel("1 / 1", m_langPanel);
    m_langPageLab->setGeometry(panelW - 130, 10, 110, 20);
    m_langPageLab->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_langPageLab->setStyleSheet("color:#8FD4F0; font-size:12px; background:transparent;");

    const int itemW = (panelW - 40 - 4 * 12) / 5;
    const int itemH = 56;
    for (int i = 0; i < kPerPage; i++)
    {
        QPushButton *btn = new QPushButton(m_langPanel);
        btn->setGeometry(20 + (i % 5) * (itemW + 12), 36 + (i / 5) * (itemH + 10), itemW, itemH);
        btn->setIconSize(QSize(26, 18));
        btn->setCheckable(true);
        btn->setStyleSheet(
            "QPushButton {"
            "  border: 1px solid rgba(79,209,232,46); border-radius: 8px;"
            "  background: qlineargradient(x1:0,y1:0,x2:1,y2:1,"
            "    stop:0 rgba(22,48,70,217), stop:1 rgba(12,30,47,230));"
            "  color: #CFE8F6; font-size: 14px; text-align: left; padding-left: 10px;"
            "}"
            "QPushButton:checked {"
            "  border: 1px solid #4FD1E8; color: #FFFFFF;"
            "  background: qlineargradient(x1:0,y1:0,x2:1,y2:1,"
            "    stop:0 rgba(30,86,116,217), stop:1 rgba(13,45,66,230));"
            "}");
        connect(btn, &QPushButton::clicked, this, [this, i]() {
            const int idx = m_langPage * 10 + i;
            if (idx >= 0 && idx < m_langOrder.size())
            {
                m_langSelLang = m_langOrder.at(idx);
            }
            for (int k = 0; k < m_langItemBtns.size(); ++k)
            {
                m_langItemBtns[k]->setChecked(k == i);
            }
        });
        m_langItemBtns.append(btn);
    }

    //! 左右翻页按钮（触摸友好，不使用滑条）
    const QString pgStyle =
        "QPushButton {"
        "  border: 1px solid rgba(79,209,232,115); border-radius: 7px;"
        "  background: qlineargradient(x1:0,y1:0,x2:1,y2:1,"
        "    stop:0 rgba(24,52,76,230), stop:1 rgba(13,33,51,230));"
        "  color: #CFEFFF; font-size: 15px;"
        "}"
        "QPushButton:disabled { color: rgba(140,170,190,90); border-color: rgba(79,209,232,40); }";

    m_langPrevBtn = new QPushButton("<", m_langPanel);
    m_langPrevBtn->setGeometry(20, panelH - 46, 52, 34);
    m_langPrevBtn->setStyleSheet(pgStyle);
    connect(m_langPrevBtn, &QPushButton::clicked, this, [this]() {
        if (m_langPage > 0)
        {
            --m_langPage;
            updateLangPage();
        }
    });

    m_langNextBtn = new QPushButton(">", m_langPanel);
    m_langNextBtn->setGeometry(80, panelH - 46, 52, 34);
    m_langNextBtn->setStyleSheet(pgStyle);
    connect(m_langNextBtn, &QPushButton::clicked, this, [this]() {
        const int pages = (m_langOrder.size() + 9) / 10;
        if (m_langPage + 1 < pages)
        {
            ++m_langPage;
            updateLangPage();
        }
    });

    const QString actStyle =
        "QPushButton {"
        "  border: 1px solid rgba(79,209,232,115); border-radius: 7px;"
        "  background: qlineargradient(x1:0,y1:0,x2:1,y2:1,"
        "    stop:0 rgba(24,52,76,230), stop:1 rgba(13,33,51,230));"
        "  color: #CFEFFF; font-size: 13px; letter-spacing: 1px;"
        "}";

    QPushButton *cancelBtn = new QPushButton("CANCEL", m_langPanel);
    cancelBtn->setGeometry(panelW - 16 - 110 - 12 - 110, panelH - 46, 110, 34);
    cancelBtn->setStyleSheet(actStyle);
    connect(cancelBtn, &QPushButton::clicked, this, [this]() { m_langPanel->hide(); });

    QPushButton *applyBtn = new QPushButton("APPLY", m_langPanel);
    applyBtn->setGeometry(panelW - 16 - 110, panelH - 46, 110, 34);
    applyBtn->setStyleSheet(actStyle
        + "QPushButton { border: 1px solid #4FD1E8; color: #FFFFFF; font-weight: 600; }");
    connect(applyBtn, &QPushButton::clicked, this, [this]() {
        if (m_langSelLang == struCnfg.nLang)
        {
            m_langPanel->hide();
            return;
        }
        myMessageBox mesBox(MSG_QUES, myLan.cfm_change_language);
        if (mesBox.exec() != QDialog::Accepted)
        {
            return;
        }
        struCnfg.nLang = m_langSelLang;
        myFlow.setLang();
        myFlow.saveCamera();
        myFlow.saveGlobal();
        myFlow.saveProfile();
        system("./myrestart.sh");
    });

    m_langPanel->hide();
}

/*!
 * \brief 刷新语言面板当前页：语言名、国旗、选中态、页码与翻页按钮可用状态
 */
void factorySet::updateLangPage()
{
    const int pages = (m_langOrder.size() + 9) / 10;
    m_langPageLab->setText(QString("%1 / %2").arg(m_langPage + 1).arg(qMax(1, pages)));
    m_langPrevBtn->setEnabled(m_langPage > 0);
    m_langNextBtn->setEnabled(m_langPage + 1 < pages);

    for (int i = 0; i < m_langItemBtns.size(); ++i)
    {
        const int idx = m_langPage * 10 + i;
        QPushButton *btn = m_langItemBtns.at(i);
        if (idx >= m_langOrder.size())
        {
            btn->hide();
            continue;
        }
        const int langNo = m_langOrder.at(idx);
        btn->show();
        btn->setText(myFlow.getLanguageListName(langNo, false));
        btn->setIcon(myFlow.getLanguageListIcon(langNo));
        btn->setChecked(langNo == m_langSelLang);
    }
}

/*!
 * \brief 创建内嵌 TDEMAG 设置面板（固定区域，与语言面板同位置互斥显示）
 *        两列布局：左列消磁/截断时间，右列辅配消磁/截断（使能辅配相机时显示）
 */
void factorySet::createTdemagPanel()
{
    const int panelW = LCD_WIDTH - 20 - 40;
    const int panelH = 250;
    const int panelX = 20;
    const int panelY = factorySetWidget->height() - 84 - panelH;

    m_tdemagPanel = new QWidget(factorySetWidget);
    m_tdemagPanel->setObjectName("tdemagPanel");
    m_tdemagPanel->setGeometry(panelX, panelY, panelW, panelH);
    m_tdemagPanel->setStyleSheet(
        "QWidget#tdemagPanel {"
        "  border: 1px solid rgba(79,209,232,89);"
        "  border-radius: 10px;"
        "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1,"
        "    stop:0 rgba(14,38,58,240), stop:1 rgba(8,22,36,245));"
        "}");

    QLabel *title = new QLabel(QString(myLan.tdemag).toUpper(), m_tdemagPanel);
    title->setGeometry(20, 10, 320, 20);
    title->setStyleSheet("color:#5F9FBE; font-size:11px; letter-spacing:3px; background:transparent;");

    QLabel *chanLab = new QLabel("1st", m_tdemagPanel);
    chanLab->setGeometry(panelW - 90, 8, 70, 22);
    chanLab->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    chanLab->setStyleSheet("color:#8FD4F0; font-size:13px; background:transparent;");

    const QString stepStyle =
        "QPushButton {"
        "  border: 1px solid rgba(79,209,232,115); border-radius: 7px;"
        "  background: qlineargradient(x1:0,y1:0,x2:1,y2:1,"
        "    stop:0 rgba(24,52,76,230), stop:1 rgba(13,33,51,230));"
        "  color: #CFEFFF; font-size: 18px;"
        "}";

    const int rowY[2] = {44, 120};
    const int colX[2] = {20, 500};

    for (int i = 0; i < 4; i++)
    {
        const int x = colX[i / 2];
        const int y = rowY[i % 2];

        QLabel *name = new QLabel(m_tdemagPanel);
        name->setGeometry(x, y, 190, 36);
        name->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        name->setStyleSheet("color:#CFE8F6; font-size:14px; background:transparent;");
        switch (i)
        {
        case 0:  name->setText(myLan.degauss_time + "(ms)"); break;
        case 1:  name->setText(myLan.truncation_time + "(ms)"); break;
        case 2:  name->setText(myLan.config_assist + myLan.degauss_time + "(ms)"); break;
        default: name->setText(myLan.config_assist + myLan.truncation_time + "(ms)"); break;
        }

        QPushButton *minusBtn = new QPushButton("-", m_tdemagPanel);
        minusBtn->setGeometry(x + 196, y, 40, 36);
        minusBtn->setStyleSheet(stepStyle);
        connect(minusBtn, &QPushButton::clicked, this, [this, i]() {
            const int mins[4] = {1, 4, 1, 4};
            int v = m_tdValue[i] - 1;
            if (v < mins[i])
            {
                v = mins[i];
            }
            m_tdValue[i] = v;
            setTdValueLab(i);
        });

        m_tdValueLab[i] = new QLabel("0.0", m_tdemagPanel);
        m_tdValueLab[i]->setGeometry(x + 244, y, 120, 36);
        m_tdValueLab[i]->setAlignment(Qt::AlignCenter);
        m_tdValueLab[i]->setStyleSheet(
            "QLabel {"
            "  border: 1px solid rgba(79,209,232,140); border-radius: 6px;"
            "  background: rgba(6,20,32,220);"
            "  color: #8EE9F7; font-size: 16px;"
            "}");

        QPushButton *plusBtn = new QPushButton("+", m_tdemagPanel);
        plusBtn->setGeometry(x + 372, y, 40, 36);
        plusBtn->setStyleSheet(stepStyle);
        connect(plusBtn, &QPushButton::clicked, this, [this, i]() {
            const int maxs[4] = {12, 60, 12, 60};
            int v = m_tdValue[i] + 1;
            if (v > maxs[i])
            {
                v = maxs[i];
            }
            m_tdValue[i] = v;
            setTdValueLab(i);
        });

        //! 辅配两组（i>=2）按相机使能显隐，统一收集便于切换
        if (i >= 2)
        {
            m_tdAssistW << name << minusBtn << m_tdValueLab[i] << plusBtn;
        }
    }

    const QString actStyle =
        "QPushButton {"
        "  border: 1px solid rgba(79,209,232,115); border-radius: 7px;"
        "  background: qlineargradient(x1:0,y1:0,x2:1,y2:1,"
        "    stop:0 rgba(24,52,76,230), stop:1 rgba(13,33,51,230));"
        "  color: #CFEFFF; font-size: 13px; letter-spacing: 1px;"
        "}";

    QPushButton *cancelBtn = new QPushButton("CANCEL", m_tdemagPanel);
    cancelBtn->setGeometry(panelW - 16 - 110 - 12 - 110, panelH - 46, 110, 34);
    cancelBtn->setStyleSheet(actStyle);
    connect(cancelBtn, &QPushButton::clicked, this, [this]() { m_tdemagPanel->hide(); });

    QPushButton *applyBtn = new QPushButton("APPLY", m_tdemagPanel);
    applyBtn->setGeometry(panelW - 16 - 110, panelH - 46, 110, 34);
    applyBtn->setStyleSheet(actStyle
        + "QPushButton { border: 1px solid #4FD1E8; color: #FFFFFF; font-weight: 600; }");
    connect(applyBtn, &QPushButton::clicked, this, [this]() {
        struCnfp.struGroupTick[struGsh.nLevel][0].nEjectDegauss = m_tdValue[0];
        struCnfp.struGroupTick[struGsh.nLevel][0].nEjectTruncation = m_tdValue[1];
        struCnfp.struGroupTick[struGsh.nLevel][0].nAssistEjectDegauss = m_tdValue[2];
        struCnfp.struGroupTick[struGsh.nLevel][0].nAssistEjectTruncation = m_tdValue[3];
        //! 与原有消磁页一致：写回参数后立即重新下发喷阀时序
        myFlow.resetEjectTime();
        m_tdemagPanel->hide();
    });

    m_tdemagPanel->hide();
}

/*!
 * \brief 从参数结构刷新 TDEMAG 面板（每次打开面板时调用）
 */
void factorySet::updateTdemagPanel()
{
    m_tdValue[0] = struCnfp.struGroupTick[struGsh.nLevel][0].nEjectDegauss;
    m_tdValue[1] = struCnfp.struGroupTick[struGsh.nLevel][0].nEjectTruncation;
    m_tdValue[2] = struCnfp.struGroupTick[struGsh.nLevel][0].nAssistEjectDegauss;
    m_tdValue[3] = struCnfp.struGroupTick[struGsh.nLevel][0].nAssistEjectTruncation;

    for (int i = 0; i < 4; i++)
    {
        setTdValueLab(i);
    }

    //! 辅配相机未使能时隐藏辅配两组
    const bool assistOn = (struCnfg.bAssitCameraEnable != 0);
    for (int i = 0; i < m_tdAssistW.size(); ++i)
    {
        m_tdAssistW.at(i)->setVisible(assistOn);
    }
}

/*!
 * \brief 按 0.1ms 精度刷新单个数值标签
 */
void factorySet::setTdValueLab(int idx)
{
    if (idx < 0 || idx > 3 || !m_tdValueLab[idx])
    {
        return;
    }
    m_tdValueLab[idx]->setText(QString::number(m_tdValue[idx] / 10.0, 'f', 1));
}

/*!
 * \brief 创建内嵌 Init Mode 设置面板（固定区域，与语言/TDEMAG 面板互斥显示）
 *        两组单选项：Interface（接口板模式）/ Camera（相机板模式），复用 myMutex
 */
void factorySet::createInitModePanel()
{
    const int panelW = LCD_WIDTH - 20 - 40;
    const int panelH = 250;
    const int panelX = 20;
    const int panelY = factorySetWidget->height() - 84 - panelH;

    m_initPanel = new QWidget(factorySetWidget);
    m_initPanel->setObjectName("initModePanel");
    m_initPanel->setGeometry(panelX, panelY, panelW, panelH);
    m_initPanel->setStyleSheet(
        "QWidget#initModePanel {"
        "  border: 1px solid rgba(79,209,232,89);"
        "  border-radius: 10px;"
        "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1,"
        "    stop:0 rgba(14,38,58,240), stop:1 rgba(8,22,36,245));"
        "}");

    QLabel *title = new QLabel(QString(myLan.init_mode).toUpper(), m_initPanel);
    title->setGeometry(20, 10, 320, 20);
    title->setStyleSheet("color:#5F9FBE; font-size:11px; letter-spacing:3px; background:transparent;");

    const QString grpStyle = QStringLiteral(
        "QLabel { color: #FFFFFF; background: transparent; font-size: 14px; } "
        "QGroupBox { color: #FFFFFF; font-size: 14px; }");

    //! 接口板模式
    m_initIntGroup = new myMutex(Qt::Vertical, m_nIntMode, m_initPanel);
    m_initIntGroup->setGeometry(20, 34, 450, 160);
    m_initIntGroup->setContentsMargins(1, 1, 1, 1);
    m_initIntGroup->setLabelText(myLan.mode_1, myLan.mode_2, myLan.mode_3);
    m_initIntGroup->setTitle(myLan.interface_board);
    m_initIntGroup->setCheckIndicator(true);
    m_initIntGroup->setStyleSheet(grpStyle);
    connect(m_initIntGroup, SIGNAL(indexChanged(int)), this, SLOT(onIntModeChangedSlt(int)));

    //! 相机板模式
    m_initColorGroup = new myMutex(Qt::Vertical, m_nColorMode, m_initPanel);
    m_initColorGroup->setGeometry(494, 34, 450, 160);
    m_initColorGroup->setContentsMargins(1, 1, 1, 1);
    m_initColorGroup->setLabelText(myLan.mode_1, myLan.mode_2, myLan.mode_3);
    m_initColorGroup->setTitle(myLan.color_board);
    m_initColorGroup->setCheckIndicator(true);
    m_initColorGroup->setStyleSheet(grpStyle);
    connect(m_initColorGroup, SIGNAL(indexChanged(int)), this, SLOT(onColorModeChangedSlt(int)));

    const QString actStyle =
        "QPushButton {"
        "  border: 1px solid rgba(79,209,232,115); border-radius: 7px;"
        "  background: qlineargradient(x1:0,y1:0,x2:1,y2:1,"
        "    stop:0 rgba(24,52,76,230), stop:1 rgba(13,33,51,230));"
        "  color: #CFEFFF; font-size: 13px; letter-spacing: 1px;"
        "}";

    QPushButton *cancelBtn = new QPushButton("CANCEL", m_initPanel);
    cancelBtn->setGeometry(panelW - 16 - 110 - 12 - 110, panelH - 40, 110, 34);
    cancelBtn->setStyleSheet(actStyle);
    connect(cancelBtn, &QPushButton::clicked, this, [this]() { m_initPanel->hide(); });

    QPushButton *applyBtn = new QPushButton("APPLY", m_initPanel);
    applyBtn->setGeometry(panelW - 16 - 110, panelH - 40, 110, 34);
    applyBtn->setStyleSheet(actStyle
        + "QPushButton { border: 1px solid #4FD1E8; color: #FFFFFF; font-weight: 600; }");
    connect(applyBtn, &QPushButton::clicked, this, [this]() {
        //! 复用原有确认与下发流程（确认框 → 保存 → resetFPGAMode → 重启通信）
        onSetModeSureBtnClicked();
        m_initPanel->hide();
    });

    m_initPanel->hide();
}

/*!
 * \brief 创建内嵌 Old Test 设置面板（固定区域，与其他面板互斥显示）
 *        左侧 Running Mode（Normal / Self-check），右侧 Self-check Rate 数值条
 */
void factorySet::createOldTestPanel()
{
    const int panelW = LCD_WIDTH - 20 - 40;
    const int panelH = 250;
    const int panelX = 20;
    const int panelY = factorySetWidget->height() - 84 - panelH;

    m_oldTestPanel = new QWidget(factorySetWidget);
    m_oldTestPanel->setObjectName("oldTestPanel");
    m_oldTestPanel->setGeometry(panelX, panelY, panelW, panelH);
    m_oldTestPanel->setStyleSheet(
        "QWidget#oldTestPanel {"
        "  border: 1px solid rgba(79,209,232,89);"
        "  border-radius: 10px;"
        "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1,"
        "    stop:0 rgba(14,38,58,240), stop:1 rgba(8,22,36,245));"
        "}");

    QLabel *title = new QLabel(QString(myLan.old_test).toUpper(), m_oldTestPanel);
    title->setGeometry(20, 10, 320, 20);
    title->setStyleSheet("color:#5F9FBE; font-size:11px; letter-spacing:3px; background:transparent;");

    const QString grpStyle = QStringLiteral(
        "QLabel { color: #FFFFFF; background: transparent; font-size: 14px; } "
        "QGroupBox { color: #FFFFFF; font-size: 14px; }");

    //! 运行模式：Normal / Self-check
    m_oldTestRunGroup = new myMutex(Qt::Vertical, m_nMachineTestFlag, m_oldTestPanel);
    m_oldTestRunGroup->setGeometry(20, 34, 450, 160);
    m_oldTestRunGroup->setNum(2);
    m_oldTestRunGroup->setTitle(myLan.run_mode);
    m_oldTestRunGroup->setLabelText(myLan.normal, myLan.run_test);
    m_oldTestRunGroup->setStyleSheet(grpStyle);
    connect(m_oldTestRunGroup, SIGNAL(indexChanged(int)), this, SLOT(onAgeingTestFlagChangedSlt(int)));

    //! 自检频率数值条
    QGroupBox* freGroup = new QGroupBox(myLan.run_fre, m_oldTestPanel);
    freGroup->setGeometry(494, 34, 450, 160);
    freGroup->setStyleSheet(QStringLiteral("QGroupBox { color: #FFFFFF; font-size: 14px; }"));
    QHBoxLayout* freLay = new QHBoxLayout(freGroup);
    m_oldTestFreqBar = new myValueBar(0, 255, 1, 10, m_nDetectFre, freGroup);
    freLay->addWidget(m_oldTestFreqBar);
    connect(m_oldTestFreqBar, SIGNAL(valueChanged(int)), this, SLOT(onAgeingTestValueChangedSlt(int)));

    const QString actStyle =
        "QPushButton {"
        "  border: 1px solid rgba(79,209,232,115); border-radius: 7px;"
        "  background: qlineargradient(x1:0,y1:0,x2:1,y2:1,"
        "    stop:0 rgba(24,52,76,230), stop:1 rgba(13,33,51,230));"
        "  color: #CFEFFF; font-size: 13px; letter-spacing: 1px;"
        "}";

    QPushButton *cancelBtn = new QPushButton("CANCEL", m_oldTestPanel);
    cancelBtn->setGeometry(panelW - 16 - 110 - 12 - 110, panelH - 40, 110, 34);
    cancelBtn->setStyleSheet(actStyle);
    connect(cancelBtn, &QPushButton::clicked, this, [this]() { m_oldTestPanel->hide(); });

    QPushButton *applyBtn = new QPushButton("APPLY", m_oldTestPanel);
    applyBtn->setGeometry(panelW - 16 - 110, panelH - 40, 110, 34);
    applyBtn->setStyleSheet(actStyle
        + "QPushButton { border: 1px solid #4FD1E8; color: #FFFFFF; font-weight: 600; }");
    connect(applyBtn, &QPushButton::clicked, this, [this]() {
        //! 复用原有确定逻辑：写回 struGsh 自检频率与整机测试标志
        onAgeingTestSureBtnClicked();
        m_oldTestPanel->hide();
    });

    m_oldTestPanel->hide();
}

/*!
 * \brief 创建内嵌 Deep Learning 设置面板（固定区域，与其他面板互斥显示）
 *        使能勾选框 + 采集/推理/图像/视频/复选高度
 */
void factorySet::createAiPanel()
{
    const int panelW = LCD_WIDTH - 20 - 40;
    const int panelH = 250;
    const int panelX = 20;
    const int panelY = factorySetWidget->height() - 84 - panelH;

    m_aiPanel = new QWidget(factorySetWidget);
    m_aiPanel->setObjectName("aiPanel");
    m_aiPanel->setGeometry(panelX, panelY, panelW, panelH);
    m_aiPanel->setStyleSheet(
        "QWidget#aiPanel {"
        "  border: 1px solid rgba(79,209,232,89);"
        "  border-radius: 10px;"
        "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1,"
        "    stop:0 rgba(14,38,58,240), stop:1 rgba(8,22,36,245));"
        "}");

    QLabel *title = new QLabel(QString(tr("深度学习设置")).toUpper(), m_aiPanel);
    title->setGeometry(20, 10, 320, 20);
    title->setStyleSheet("color:#5F9FBE; font-size:11px; letter-spacing:3px; background:transparent;");

    //! 启用深度学习
    m_aiEnableChx = new myCustomCheckBox(tr("启用深度学习"), struCnfp.enableAi, CB_STYLE_APPLY, m_aiPanel);
    m_aiEnableChx->setGeometry(20, 34, 420, BTN_HEIGHT);
    m_aiEnableChx->setStyleSheet("QLabel { color: #FFFFFF; background: transparent; font-size: 14px; }");

    const QString labStyle = QStringLiteral("QLabel { color: #FFFFFF; background: transparent; font-size: 14px; }");
    const int colX[2] = {20, 494};
    const int rowY[5] = {78, 116, 154, 78, 116};
    const QString labText[5] = {
        myLan.acquisition_height,
        myLan.reasoning_height,
        myLan.ai_pic_view_h,
        myLan.ai_video_view_h,
        myLan.ai_slider_h
    };

    for (int i = 0; i < 5; i++)
    {
        const int x = colX[(i < 3) ? 0 : 1];

        myLabel *lab = new myLabel(labText[i], m_aiPanel);
        lab->setGeometry(x, rowY[i], 190, 34);
        lab->setStyleSheet(labStyle);

        m_aiEdit[i] = new myLineEdit(m_aiPanel);
        m_aiEdit[i]->setGeometry(x + 196, rowY[i], 150, 34);
        m_aiEdit[i]->setReadOnly(true);

        connect(m_aiEdit[i], &myLineEdit::pressed, this, [this, i]() {
            myInputPanel inputDlg(intType, 0, 65535, m_aiEdit[i]->text().toInt());
            if (inputDlg.exec() != QDialog::Accepted)
            {
                return;
            }
            int value = static_cast<int>(inputDlg.getValue());
            //! 复选高度不得大于采集/推理高度较小值的一半
            if (i == 4)
            {
                int sld_h = qMin(m_aiEdit[0]->text().toInt(), m_aiEdit[1]->text().toInt()) / 2;
                value = (value > sld_h) ? sld_h : value;
            }
            m_aiEdit[i]->setText(QString("%1").arg(value));
        });
    }

    const QString actStyle =
        "QPushButton {"
        "  border: 1px solid rgba(79,209,232,115); border-radius: 7px;"
        "  background: qlineargradient(x1:0,y1:0,x2:1,y2:1,"
        "    stop:0 rgba(24,52,76,230), stop:1 rgba(13,33,51,230));"
        "  color: #CFEFFF; font-size: 13px; letter-spacing: 1px;"
        "}";

    QPushButton *cancelBtn = new QPushButton("CANCEL", m_aiPanel);
    cancelBtn->setGeometry(panelW - 16 - 110 - 12 - 110, panelH - 40, 110, 34);
    cancelBtn->setStyleSheet(actStyle);
    connect(cancelBtn, &QPushButton::clicked, this, [this]() { m_aiPanel->hide(); });

    QPushButton *applyBtn = new QPushButton("APPLY", m_aiPanel);
    applyBtn->setGeometry(panelW - 16 - 110, panelH - 40, 110, 34);
    applyBtn->setStyleSheet(actStyle
        + "QPushButton { border: 1px solid #4FD1E8; color: #FFFFFF; font-weight: 600; }");
    connect(applyBtn, &QPushButton::clicked, this, [this]() {
        AiCfgInfo cfg_info;
        struCnfp.enableAi = m_aiEnableChx->getChecked();
        cfg_info.collect_height_ = m_aiEdit[0]->text().toShort();
        cfg_info.infer_height_ = m_aiEdit[1]->text().toShort();
        cfg_info.img_view_height_ = m_aiEdit[2]->text().toShort();
        cfg_info.video_view_height_ = m_aiEdit[3]->text().toShort();
        cfg_info.sliding_step_ = m_aiEdit[4]->text().toShort();
        ConfigMgr::Instance().SetAiCfgInfo(cfg_info);

        emit aiEnableChangedSig(struCnfp.enableAi);
        myFlow.initUdpImagPara();
        m_aiPanel->hide();
    });

    m_aiPanel->hide();
}

/*!
 * \brief 同步当前 Deep Learning 参数到内嵌面板控件
 */
void factorySet::updateAiPanel()
{
    AiCfgInfo ai_cfg_info = ConfigMgr::Instance().GetAiCfgInfo();

    m_aiEnableChx->setChecked(struCnfp.enableAi);
    m_aiEdit[0]->setText(QString("%1").arg(ai_cfg_info.collect_height_));
    m_aiEdit[1]->setText(QString("%1").arg(ai_cfg_info.infer_height_));
    m_aiEdit[2]->setText(QString("%1").arg(ai_cfg_info.img_view_height_));
    m_aiEdit[3]->setText(QString("%1").arg(ai_cfg_info.video_view_height_));
    m_aiEdit[4]->setText(QString("%1").arg(ai_cfg_info.sliding_step_));
}

/*!
 * \brief 创建内嵌 VIB Voltage 设置面板（固定区域，与其他面板互斥显示）
 *        Low / High 电压选择 + 智能供料勾选框
 */
void factorySet::createVibPanel()
{
    const int panelW = LCD_WIDTH - 20 - 40;
    const int panelH = 250;
    const int panelX = 20;
    const int panelY = factorySetWidget->height() - 84 - panelH;

    m_vibPanel = new QWidget(factorySetWidget);
    m_vibPanel->setObjectName("vibPanel");
    m_vibPanel->setGeometry(panelX, panelY, panelW, panelH);
    m_vibPanel->setStyleSheet(
        "QWidget#vibPanel {"
        "  border: 1px solid rgba(79,209,232,89);"
        "  border-radius: 10px;"
        "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1,"
        "    stop:0 rgba(14,38,58,240), stop:1 rgba(8,22,36,245));"
        "}");

    QLabel *title = new QLabel(QString(myLan.set_vib_voltage).toUpper(), m_vibPanel);
    title->setGeometry(20, 10, 320, 20);
    title->setStyleSheet("color:#5F9FBE; font-size:11px; letter-spacing:3px; background:transparent;");

    const QString grpStyle = QStringLiteral(
        "QLabel { color: #FFFFFF; background: transparent; font-size: 14px; } "
        "QGroupBox { color: #FFFFFF; font-size: 14px; }");

    //! 振动器电压：Low / High
    m_vibVoltageGroup = new myMutex(Qt::Vertical, struCnfg.nFeederVoltage, m_vibPanel);
    m_vibVoltageGroup->setGeometry(20, 34, 450, 160);
    m_vibVoltageGroup->setNum(2);
    m_vibVoltageGroup->setTitle(myLan.feeder_voltage);
    m_vibVoltageGroup->setLabelText(myLan.feeder_voltage_low, myLan.feeder_voltage_high);
    m_vibVoltageGroup->setCheckIndicator(true);
    m_vibVoltageGroup->setStyleSheet(grpStyle);

    //! 智能供料（科技风勾选框，替代原有的皮肤按钮）
    m_vibOtherGroup = new QGroupBox(myLan.other, m_vibPanel);
    m_vibOtherGroup->setGeometry(494, 34, 450, 160);
    m_vibOtherGroup->setStyleSheet(grpStyle);
    QHBoxLayout* otherLay = new QHBoxLayout(m_vibOtherGroup);
    otherLay->setContentsMargins(24, 24, 16, 8);
    m_vibAutoFeedChx = new myCustomCheckBox(myLan.feeder_AI,
                                            struCnfp.autoFeedEnablePageFlag == 1,
                                            CB_STYLE_APPLY, m_vibOtherGroup);
    otherLay->addWidget(m_vibAutoFeedChx);
    otherLay->addStretch();

    const QString actStyle =
        "QPushButton {"
        "  border: 1px solid rgba(79,209,232,115); border-radius: 7px;"
        "  background: qlineargradient(x1:0,y1:0,x2:1,y2:1,"
        "    stop:0 rgba(24,52,76,230), stop:1 rgba(13,33,51,230));"
        "  color: #CFEFFF; font-size: 13px; letter-spacing: 1px;"
        "}";

    QPushButton *cancelBtn = new QPushButton("CANCEL", m_vibPanel);
    cancelBtn->setGeometry(panelW - 16 - 110 - 12 - 110, panelH - 40, 110, 34);
    cancelBtn->setStyleSheet(actStyle);
    connect(cancelBtn, &QPushButton::clicked, this, [this]() { m_vibPanel->hide(); });

    QPushButton *applyBtn = new QPushButton("APPLY", m_vibPanel);
    applyBtn->setGeometry(panelW - 16 - 110, panelH - 40, 110, 34);
    applyBtn->setStyleSheet(actStyle
        + "QPushButton { border: 1px solid #4FD1E8; color: #FFFFFF; font-weight: 600; }");
    connect(applyBtn, &QPushButton::clicked, this, [this]() {
        struCnfg.nFeederVoltage = m_vibVoltageGroup->getCurrentIndex();
        MySerial.com2Write(CMD_CTRL_FEED_VOLTAGE, CTRL_GENERAL, 0, 0, 0, 0, 0, struCnfg.nFeederVoltage, 3);
        MySerial.com2Write(CMD_CTRL_FEED_VOLTAGE, CTRL_GENERAL, 1, 0, 0, 0, 0, struCnfg.nFeederVoltage, 3);
        struCnfp.autoFeedEnablePageFlag = m_vibAutoFeedChx->getChecked() ? 1 : 0;
        m_vibPanel->hide();
    });

    m_vibPanel->hide();
}

/*!
 * \brief 同步当前 VIB Voltage 参数到内嵌面板控件
 */
void factorySet::updateVibPanel()
{
    m_vibVoltageGroup->setCurrentIndex(struCnfg.nFeederVoltage);
    m_vibAutoFeedChx->setChecked(struCnfp.autoFeedEnablePageFlag == 1);

    //! 智能供料仅 CF 机型或豆类机可见
    const bool showOther = (struCnfe.nMachine == MACHINE_CF) || (struCnfe.nEnableBeanMachine == 1);
    m_vibOtherGroup->setVisible(showOther);
}

/*!
 * \brief 创建内嵌 Screen Saver 设置面板（固定区域，与其他面板互斥显示）
 *        屏保使能勾选框 + 新密码/确认密码
 */
void factorySet::createPwdPanel()
{
    const int panelW = LCD_WIDTH - 20 - 40;
    const int panelH = 250;
    const int panelX = 20;
    const int panelY = factorySetWidget->height() - 84 - panelH;

    m_pwdPanel = new QWidget(factorySetWidget);
    m_pwdPanel->setObjectName("pwdPanel");
    m_pwdPanel->setGeometry(panelX, panelY, panelW, panelH);
    m_pwdPanel->setStyleSheet(
        "QWidget#pwdPanel {"
        "  border: 1px solid rgba(79,209,232,89);"
        "  border-radius: 10px;"
        "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1,"
        "    stop:0 rgba(14,38,58,240), stop:1 rgba(8,22,36,245));"
        "}");

    QLabel *title = new QLabel(QString(tr("设置屏保")).toUpper(), m_pwdPanel);
    title->setGeometry(20, 10, 320, 20);
    title->setStyleSheet("color:#5F9FBE; font-size:11px; letter-spacing:3px; background:transparent;");

    //! 使能屏保
    m_pwdEnableChx = new myCustomCheckBox(tr("使能屏保"),
                                          struCnfg.nEnableBacklightPassword != 0,
                                          CB_STYLE_APPLY, m_pwdPanel);
    m_pwdEnableChx->setGeometry(20, 34, 420, BTN_HEIGHT);
    m_pwdEnableChx->setStyleSheet("QLabel { color: #FFFFFF; background: transparent; font-size: 14px; }");
    connect(m_pwdEnableChx, &myCustomCheckBox::pressed, this, [this]() {
        const bool en = m_pwdEnableChx->getChecked();
        m_pwdEdit->setEnabled(en);
        m_pwdEditConfirm->setEnabled(en);
        if (!en)
        {
            tmpPassword.clear();
            tmpPasswordConfirm.clear();
            m_pwdEdit->setText("");
            m_pwdEditConfirm->setText("");
        }
    });

    const QString labStyle = QStringLiteral("QLabel { color: #FFFFFF; background: transparent; font-size: 14px; }");

    //! 输入新密码
    myLabel *newPwdLab = new myLabel(tr("请输入新密码"), m_pwdPanel);
    newPwdLab->setGeometry(20, 90, 190, 34);
    newPwdLab->setStyleSheet(labStyle);
    m_pwdEdit = new myLineEdit(m_pwdPanel);
    m_pwdEdit->setGeometry(216, 90, 150, 34);
    m_pwdEdit->setReadOnly(true);

    //! 确认新密码
    myLabel *confirmPwdLab = new myLabel(tr("请确认新密码"), m_pwdPanel);
    confirmPwdLab->setGeometry(494, 90, 190, 34);
    confirmPwdLab->setStyleSheet(labStyle);
    m_pwdEditConfirm = new myLineEdit(m_pwdPanel);
    m_pwdEditConfirm->setGeometry(690, 90, 150, 34);
    m_pwdEditConfirm->setReadOnly(true);

    connect(m_pwdEdit, &myLineEdit::pressed, this, [this]() {
        tmpPassword.clear();
        myInputPanel inputDlg(passwdType, 0, 0, 0);
        if (inputDlg.exec() != QDialog::Accepted)
        {
            return;
        }
        tmpPassword = inputDlg.getText();
        QString strPassword;
        for (int i = 0; i < tmpPassword.size(); i++)
        {
            strPassword += "*";
        }
        m_pwdEdit->setText(strPassword);
    });

    connect(m_pwdEditConfirm, &myLineEdit::pressed, this, [this]() {
        tmpPasswordConfirm.clear();
        myInputPanel inputDlg(passwdType, 0, 0, 0);
        if (inputDlg.exec() != QDialog::Accepted)
        {
            return;
        }
        tmpPasswordConfirm = inputDlg.getText();
        QString strPassword;
        for (int i = 0; i < tmpPasswordConfirm.size(); i++)
        {
            strPassword += "*";
        }
        m_pwdEditConfirm->setText(strPassword);
    });

    const QString actStyle =
        "QPushButton {"
        "  border: 1px solid rgba(79,209,232,115); border-radius: 7px;"
        "  background: qlineargradient(x1:0,y1:0,x2:1,y2:1,"
        "    stop:0 rgba(24,52,76,230), stop:1 rgba(13,33,51,230));"
        "  color: #CFEFFF; font-size: 13px; letter-spacing: 1px;"
        "}";

    QPushButton *cancelBtn = new QPushButton("CANCEL", m_pwdPanel);
    cancelBtn->setGeometry(panelW - 16 - 110 - 12 - 110, panelH - 40, 110, 34);
    cancelBtn->setStyleSheet(actStyle);
    connect(cancelBtn, &QPushButton::clicked, this, [this]() { m_pwdPanel->hide(); });

    QPushButton *applyBtn = new QPushButton("APPLY", m_pwdPanel);
    applyBtn->setGeometry(panelW - 16 - 110, panelH - 40, 110, 34);
    applyBtn->setStyleSheet(actStyle
        + "QPushButton { border: 1px solid #4FD1E8; color: #FFFFFF; font-weight: 600; }");
    connect(applyBtn, &QPushButton::clicked, this, [this]() {
        if (tmpPassword != tmpPasswordConfirm)
        {
            infoWidget->setLabelText(myLan.msg_password_error);
            infoWidget->delayShow();
            myFlow.sleep(3);
            infoWidget->hide();

            tmpPassword.clear();
            tmpPasswordConfirm.clear();
            m_pwdEdit->setText("");
            m_pwdEditConfirm->setText("");
            return;
        }

        if (tmpPassword.size() > 0)
        {
            sprintf(struCnfg.sBacklightPassword, "%s", tmpPassword.toLatin1().data());
        }
        tmpPassword.clear();
        tmpPasswordConfirm.clear();

        struCnfg.nEnableBacklightPassword = m_pwdEnableChx->getChecked() ? 1 : 0;
        m_pwdPanel->hide();
    });

    m_pwdPanel->hide();
}

/*!
 * \brief 同步当前 Screen Saver 参数到内嵌面板控件
 */
void factorySet::updatePwdPanel()
{
    const bool en = (struCnfg.nEnableBacklightPassword != 0);
    m_pwdEnableChx->setChecked(en);
    m_pwdEdit->setEnabled(en);
    m_pwdEditConfirm->setEnabled(en);
    m_pwdEdit->clear();
    m_pwdEditConfirm->clear();
    tmpPassword.clear();
    tmpPasswordConfirm.clear();
}

/*!
 * \brief 创建内嵌 Frequency Drive 设置面板（固定区域，与其他面板互斥显示）
 *        变频器使能 + 振动频率 + 启动/停止
 */
void factorySet::createVfdPanel()
{
    const int panelW = LCD_WIDTH - 20 - 40;
    const int panelH = 250;
    const int panelX = 20;
    const int panelY = factorySetWidget->height() - 84 - panelH;

    m_vfdPanel = new QWidget(factorySetWidget);
    m_vfdPanel->setObjectName("vfdPanel");
    m_vfdPanel->setGeometry(panelX, panelY, panelW, panelH);
    m_vfdPanel->setStyleSheet(
        "QWidget#vfdPanel {"
        "  border: 1px solid rgba(79,209,232,89);"
        "  border-radius: 10px;"
        "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1,"
        "    stop:0 rgba(14,38,58,240), stop:1 rgba(8,22,36,245));"
        "}");

    QLabel *title = new QLabel(QString(myLan.vfd_name).toUpper(), m_vfdPanel);
    title->setGeometry(20, 10, 320, 20);
    title->setStyleSheet("color:#5F9FBE; font-size:11px; letter-spacing:3px; background:transparent;");

    VfdCfgInfo cfg_info = ConfigMgr::Instance().GetVfdInfo();

    //! 使能变频器
    m_vfdEnableChx = new myCustomCheckBox(myLan.vfd_enable, cfg_info.enable_,
                                          CB_STYLE_APPLY, m_vfdPanel);
    m_vfdEnableChx->setGeometry(20, 34, 520, BTN_HEIGHT);
    m_vfdEnableChx->setStyleSheet("QLabel { color: #FFFFFF; background: transparent; font-size: 14px; }");

    //! 振动频率
    myLabel *freqLab = new myLabel(myLan.vfd_frequency, m_vfdPanel);
    freqLab->setGeometry(20, 90, 190, 34);
    freqLab->setStyleSheet(QStringLiteral("QLabel { color: #FFFFFF; background: transparent; font-size: 14px; }"));

    m_vfdFreqEdit = new myLineEdit(QString("%1").arg(cfg_info.frequency_), m_vfdPanel);
    m_vfdFreqEdit->setGeometry(216, 90, 150, 34);
    m_vfdFreqEdit->setReadOnly(true);
    connect(m_vfdFreqEdit, &myLineEdit::pressed, this, [this]() {
        myInputPanel inputDlg(floatType, 0, 50, ConfigMgr::Instance().GetVfdInfo().frequency_);
        if (inputDlg.exec() != QDialog::Accepted)
        {
            return;
        }
        float value = inputDlg.getValue();
        //! 限制最小振动频率为 35Hz
        value = (value < 35) ? 35 : value;
        m_vfdFreqEdit->setText(QString("%1").arg(value));
    });

    const QString actStyle =
        "QPushButton {"
        "  border: 1px solid rgba(79,209,232,115); border-radius: 7px;"
        "  background: qlineargradient(x1:0,y1:0,x2:1,y2:1,"
        "    stop:0 rgba(24,52,76,230), stop:1 rgba(13,33,51,230));"
        "  color: #CFEFFF; font-size: 13px; letter-spacing: 1px;"
        "}";

    //! 启动/停止变频器（左下）
    m_vfdOprBtn = new QPushButton(m_bVFDStart ? myLan.stop : myLan.start, m_vfdPanel);
    m_vfdOprBtn->setGeometry(16, panelH - 40, 130, 34);
    m_vfdOprBtn->setStyleSheet(actStyle);
    connect(m_vfdOprBtn, &QPushButton::clicked, this, [this]() {
        if (1 == struGsh.bStatFeed)
        {
            LOG_WARN_STM("==== feeding, so ignore it!==================");
            return;
        }

        if (m_bVFDStart)
        {
            //! 停止变频器
            myFlow.operatorVFG(false);
            m_vfdOprBtn->setText(myLan.start);
            m_bVFDStart = false;
        }
        else
        {
            //! 启动变频器
            myFlow.operatorVFG(true);
            m_vfdOprBtn->setText(myLan.stop);
            m_bVFDStart = true;
        }
    });

    QPushButton *cancelBtn = new QPushButton("CANCEL", m_vfdPanel);
    cancelBtn->setGeometry(panelW - 16 - 110 - 12 - 110, panelH - 40, 110, 34);
    cancelBtn->setStyleSheet(actStyle);
    connect(cancelBtn, &QPushButton::clicked, this, [this]() {
        //! 与旧页面返回一致：离开时停止变频器
        if (m_bVFDStart)
        {
            myFlow.operatorVFG(false);
            m_bVFDStart = false;
        }
        m_vfdPanel->hide();
    });

    QPushButton *applyBtn = new QPushButton("APPLY", m_vfdPanel);
    applyBtn->setGeometry(panelW - 16 - 110, panelH - 40, 110, 34);
    applyBtn->setStyleSheet(actStyle
        + "QPushButton { border: 1px solid #4FD1E8; color: #FFFFFF; font-weight: 600; }");
    connect(applyBtn, &QPushButton::clicked, this, [this]() {
        VfdCfgInfo vfd_cfg_info;
        vfd_cfg_info.enable_ = m_vfdEnableChx->getChecked();
        vfd_cfg_info.frequency_ = m_vfdFreqEdit->text().toFloat();
        ConfigMgr::Instance().SetVfdInfo(vfd_cfg_info);
        //! 更新变频器振动频率
        myFlow.chgVFDFreq();

        //! 面板收起即离开设置，停止变频器
        if (m_bVFDStart)
        {
            myFlow.operatorVFG(false);
            m_bVFDStart = false;
        }
        m_vfdPanel->hide();
    });

    m_vfdPanel->hide();
}

/*!
 * \brief 同步当前 Frequency Drive 参数到内嵌面板控件
 */
void factorySet::updateVfdPanel()
{
    VfdCfgInfo cfg_info = ConfigMgr::Instance().GetVfdInfo();

    m_vfdEnableChx->setChecked(cfg_info.enable_);
    m_vfdFreqEdit->setText(QString("%1").arg(cfg_info.frequency_));
    m_vfdOprBtn->setText(m_bVFDStart ? myLan.stop : myLan.start);
}

/*!
 * \brief 创建 Machine Type 内嵌设置面板
 *        左侧机型卡片（每页 4 个 + 翻页），右侧 1st~4th 实际通道数，底部运行模式
 */
void factorySet::createMachinePanel()
{
    const int panelW = 964;
    const int panelH = 250;

    m_machinePage = 0;

    m_machinePanel = new QWidget(factorySetWidget);
    m_machinePanel->setObjectName("machinePanel");
    m_machinePanel->setGeometry(20, factorySetWidget->height() - 84 - panelH, panelW, panelH);
    m_machinePanel->setStyleSheet(
        "QWidget#machinePanel {"
        "  border: 1px solid rgba(79,209,232,89);"
        "  border-radius: 10px;"
        "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1,"
        "    stop:0 rgba(14,38,58,240), stop:1 rgba(8,22,36,245));"
        "}");

    //! 标题
    QLabel* title = new QLabel(QString("MACHINE TYPE"), m_machinePanel);
    title->setGeometry(20, 10, 300, 18);
    title->setStyleSheet("color:#5F9FBE; font-size:11px; letter-spacing:3px; background:transparent;");

    //! 左右分隔线
    QFrame* line = new QFrame(m_machinePanel);
    line->setGeometry(380, 34, 1, 158);
    line->setStyleSheet("background: rgba(79,209,232,41); border:none;");

    //! 左侧机型卡片（2 × 2，每页 4 个）
    const char* chipStyle =
        "QPushButton {"
        "  border: 1px solid rgba(79,209,232,115); border-radius: 7px;"
        "  background: qlineargradient(x1:0, y1:0, x2:1, y2:1,"
        "    stop:0 rgba(22,48,70,220), stop:1 rgba(12,30,47,230));"
        "  color: #CFE8F6; font-size: 12px; text-align: left; padding-left: 12px;"
        "}"
        "QPushButton:checked {"
        "  border: 1px solid #4FD1E8; color: #FFFFFF; font-weight: 600;"
        "  background: qlineargradient(x1:0, y1:0, x2:1, y2:1,"
        "    stop:0 rgba(30,86,116,230), stop:1 rgba(13,45,66,235));"
        "}";

    for (int i = 0; i < 4; i++)
    {
        QPushButton* chip = new QPushButton(m_machinePanel);
        chip->setCheckable(true);
        chip->setCursor(Qt::PointingHandCursor);
        chip->setGeometry(20 + (i % 2) * 181, 36 + (i / 2) * 44, 171, 36);
        chip->setStyleSheet(chipStyle);
        chip->hide();
        m_machineChips.append(chip);

        connect(chip, &QPushButton::clicked, this, [this, i]() {
            if (!setMachineModeWidget) {
                return;
            }
            int row = m_machinePage * 4 + i;
            setMachineModeWidget->selectMachineSpec(row);
            updateMachinePanelValues();
        });
    }

    //! 翻页按钮
    const char* pgStyle =
        "QPushButton {"
        "  border: 1px solid rgba(79,209,232,115); border-radius: 6px;"
        "  background: qlineargradient(x1:0, y1:0, x2:1, y2:1,"
        "    stop:0 rgba(24,52,76,230), stop:1 rgba(13,33,51,230));"
        "  color: #CFEFFF; font-size: 13px;"
        "}"
        "QPushButton:disabled { color:#46697C; border-color: rgba(79,209,232,51); }";

    m_machinePrevBtn = new QPushButton("<", m_machinePanel);
    m_machinePrevBtn->setGeometry(20, 128, 52, 28);
    m_machinePrevBtn->setStyleSheet(pgStyle);

    m_machinePageLab = new QLabel("1 / 1", m_machinePanel);
    m_machinePageLab->setGeometry(80, 128, 44, 28);
    m_machinePageLab->setAlignment(Qt::AlignCenter);
    m_machinePageLab->setStyleSheet("color:#8FD4F0; font-size:11px; background:transparent;");

    m_machineNextBtn = new QPushButton(">", m_machinePanel);
    m_machineNextBtn->setGeometry(132, 128, 52, 28);
    m_machineNextBtn->setStyleSheet(pgStyle);

    connect(m_machinePrevBtn, &QPushButton::clicked, this, [this]() {
        if (m_machinePage > 0) {
            m_machinePage--;
            updateMachinePanelValues();
        }
    });
    connect(m_machineNextBtn, &QPushButton::clicked, this, [this]() {
        m_machinePage++;
        updateMachinePanelValues();
    });

    //! 右侧分区标题
    QLabel* chTitle = new QLabel(QString("EJECTOR CHANNELS  ·  64-CH STEP"), m_machinePanel);
    chTitle->setGeometry(396, 32, 400, 14);
    chTitle->setStyleSheet("color:#4D7F9B; font-size:10px; letter-spacing:1px; background:transparent;");

    //! 1st ~ 4th 通道行
    const char* ordText[4] = { "1st", "2nd", "3rd", "4th" };
    const int colX[2] = { 396, 672 };
    const int rowY[2] = { 52, 96 };

    const char* adjStyle =
        "QPushButton {"
        "  border: 1px solid rgba(79,209,232,128); border-radius: 6px;"
        "  color: #8EE9F7; font-size: 16px;"
        "  background: qlineargradient(x1:0, y1:0, x2:1, y2:1,"
        "    stop:0 rgba(20,46,68,230), stop:1 rgba(11,28,44,230));"
        "}"
        "QPushButton:disabled { color:#46697C; border-color: rgba(79,209,232,51); }";

    for (int i = 0; i < 4; i++)
    {
        int x = colX[i / 2];
        int y = rowY[i % 2];

        QLabel* ord = new QLabel(QString(ordText[i]), m_machinePanel);
        ord->setGeometry(x, y, 42, 32);
        ord->setStyleSheet("color:#8FD4F0; font-size:13px; background:transparent;");

        //! 数值框：左侧细竖条 + 右侧通道数
        QWidget* box = new QWidget(m_machinePanel);
        box->setGeometry(x + 48, y, 140, 32);
        box->setStyleSheet("background: rgba(9,24,38,217);"
                           " border: 1px solid rgba(79,209,232,56); border-radius: 6px;");

        for (int k = 0; k < 4; k++)
        {
            QFrame* bar = new QFrame(box);
            bar->setGeometry(10 + k * 7, 8, 3, 16);
            bar->setStyleSheet("background:#DFF6FF; border-radius:1px; border:none;");
            bar->hide();
            m_machineBar[i][k] = bar;
        }

        m_machineChVal[i] = new QLabel("0", box);
        m_machineChVal[i]->setGeometry(62, 0, 48, 32);
        m_machineChVal[i]->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_machineChVal[i]->setStyleSheet("color:#E8F6FF; font-size:16px; font-weight:600; background:transparent;");

        QLabel* unit = new QLabel("CH", box);
        unit->setGeometry(112, 0, 20, 32);
        unit->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        unit->setStyleSheet("color:#5F9FBE; font-size:9px; background:transparent;");

        m_machineChMinus[i] = new QPushButton("-", m_machinePanel);
        m_machineChMinus[i]->setGeometry(x + 192, y + 1, 30, 30);
        m_machineChMinus[i]->setStyleSheet(adjStyle);

        m_machineChPlus[i] = new QPushButton("+", m_machinePanel);
        m_machineChPlus[i]->setGeometry(x + 228, y + 1, 30, 30);
        m_machineChPlus[i]->setStyleSheet(adjStyle);

        connect(m_machineChMinus[i], &QPushButton::clicked, this, [this, i]() {
            if (setMachineModeWidget) {
                setMachineModeWidget->onChuteMinusBtnClicked(i);
                updateMachinePanelValues();
            }
        });
        connect(m_machineChPlus[i], &QPushButton::clicked, this, [this, i]() {
            if (setMachineModeWidget) {
                setMachineModeWidget->onChutePlusBtnClicked(i);
                updateMachinePanelValues();
            }
        });
    }

    //! 运行模式
    QLabel* runLab = new QLabel(myLan.run_mode, m_machinePanel);
    runLab->setGeometry(396, 146, 110, 32);
    runLab->setStyleSheet("color:#E2F5FF; font-size:13px; background:transparent;");

    m_machineRunMode = new QComboBox(m_machinePanel);
    m_machineRunMode->setGeometry(510, 146, 210, 32);
    m_machineRunMode->setStyleSheet(
        "QComboBox {"
        "  background-color: #0E2233; color: #FFFFFF;"
        "  border: 1px solid #2A5B6E; border-radius: 4px;"
        "  padding-left: 10px; padding-right: 30px;"
        "}"
        "QComboBox:hover, QComboBox:focus { border-color: #45D2E4; }"
        "QComboBox::drop-down {"
        "  subcontrol-origin: padding; subcontrol-position: center right;"
        "  width: 28px; border: none;"
        "}"
        "QComboBox::down-arrow { image: url(:/res/png2/algo/algo_arrow.png); width: 14px; height: 14px; }"
        "QComboBox QAbstractItemView {"
        "  background-color: #0E2233; color: #FFFFFF;"
        "  border: 1px solid #2A5B6E; outline: none;"
        "  selection-background-color: rgba(69, 210, 228, 0.30);"
        "  selection-color: #FFFFFF;"
        "}");

    connect(m_machineRunMode, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
            this, [this](int index) {
        if (setMachineModeWidget && index >= 0) {
            setMachineModeWidget->setRunModeValue(m_machineRunMode->itemData(index).toInt());
        }
    });

    //! 底部按钮
    const char* btnStyle =
        "QPushButton {"
        "  border: 1px solid rgba(79,209,232,115); border-radius: 7px;"
        "  background: qlineargradient(x1:0, y1:0, x2:1, y2:1,"
        "    stop:0 rgba(24,52,76,230), stop:1 rgba(13,33,51,230));"
        "  color: #CFEFFF; font-size: 13px; letter-spacing: 1px;"
        "}"
        "QPushButton#machineApply {"
        "  border: 1px solid #4FD1E8; color: #FFFFFF; font-weight: 600;"
        "}";

    QPushButton* cancelBtn = new QPushButton(QString("CANCEL"), m_machinePanel);
    cancelBtn->setGeometry(712, 210, 110, 34);
    cancelBtn->setStyleSheet(btnStyle);

    QPushButton* applyBtn = new QPushButton(QString("APPLY"), m_machinePanel);
    applyBtn->setObjectName("machineApply");
    applyBtn->setGeometry(834, 210, 110, 34);
    applyBtn->setStyleSheet(btnStyle);

    connect(cancelBtn, &QPushButton::clicked, this, [this]() {
        //! 取消：从配置重新加载，丢弃未应用的改动
        if (setMachineModeWidget) {
            setMachineModeWidget->refreshMachineModeDisplaySlt();
        }
        m_machinePanel->hide();
    });
    connect(applyBtn, &QPushButton::clicked, this, [this]() {
        if (setMachineModeWidget) {
            setMachineModeWidget->onSureBtnClicked();
        }
        m_machinePanel->hide();
    });

    updateMachinePanelValues();
    m_machinePanel->hide();
}

/*!
 * \brief 打开 Machine Type 面板前：从配置重新加载并同步控件
 */
void factorySet::updateMachinePanel()
{
    if (setMachineModeWidget)
    {
        setMachineModeWidget->refreshMachineModeDisplaySlt();
    }

    int cur = setMachineModeWidget ? setMachineModeWidget->getCurrentMachineSpec() : 0;
    m_machinePage = cur / 4;
    updateMachinePanelValues();
}

/*!
 * \brief 刷新 Machine Type 面板显示（机型卡片 / 通道数 / 运行模式）
 */
void factorySet::updateMachinePanelValues()
{
    if (!m_machinePanel) {
        return;
    }

    //! 机型卡片
    QStringList specs = setMachineModeWidget ? setMachineModeWidget->getMachineSpecList() : QStringList();
    int cur = setMachineModeWidget ? setMachineModeWidget->getCurrentMachineSpec() : 0;

    int pages = (specs.size() + 3) / 4;
    pages = pages < 1 ? 1 : pages;
    m_machinePage = m_machinePage < 0 ? 0 : m_machinePage;
    m_machinePage = m_machinePage >= pages ? pages - 1 : m_machinePage;

    m_machinePageLab->setText(QString("%1 / %2").arg(m_machinePage + 1).arg(pages));
    m_machinePrevBtn->setEnabled(m_machinePage > 0);
    m_machineNextBtn->setEnabled(m_machinePage < pages - 1);

    for (int i = 0; i < m_machineChips.size(); i++)
    {
        int row = m_machinePage * 4 + i;
        if (row < specs.size())
        {
            m_machineChips[i]->setText(specs.at(row));
            m_machineChips[i]->setVisible(true);
            m_machineChips[i]->setChecked(row == cur);
        }
        else
        {
            m_machineChips[i]->setVisible(false);
        }
    }

    //! 1st ~ 4th 通道数
    for (int i = 0; i < 4; i++)
    {
        int ch = setMachineModeWidget ? setMachineModeWidget->getChuteChannel(i) : 0;
        bool enable = setMachineModeWidget ? setMachineModeWidget->isChuteChannelEnabled(i) : false;

        m_machineChVal[i]->setText(QString::number(ch));
        m_machineChMinus[i]->setEnabled(enable);
        m_machineChPlus[i]->setEnabled(enable);

        int bars = ch / 64;
        bars = bars > 4 ? 4 : bars;
        bars = bars < 0 ? 0 : bars;
        for (int k = 0; k < 4; k++)
        {
            m_machineBar[i][k]->setVisible(k < bars);
        }
    }

    //! 运行模式
    if (setMachineModeWidget && m_machineRunMode)
    {
        QStringList names = setMachineModeWidget->getRunModeNames();
        QList<int> values = setMachineModeWidget->getRunModeValues();
        int runValue = setMachineModeWidget->getRunModeValue();

        m_machineRunMode->blockSignals(true);
        m_machineRunMode->clear();
        for (int i = 0; i < names.size() && i < values.size(); i++)
        {
            m_machineRunMode->addItem(names.at(i), values.at(i));
        }
        int index = m_machineRunMode->findData(runValue);
        if (index != -1)
        {
            m_machineRunMode->setCurrentIndex(index);
        }
        m_machineRunMode->blockSignals(false);
    }
}


/*!
 * \brief 创建 Camera 内嵌设置面板：四个入口按钮，点击后的行为与原相机页一致
 */
void factorySet::createCameraPanel()
{
    const int panelW = 964;
    const int panelH = 250;

    m_cameraPanel = new QWidget(factorySetWidget);
    m_cameraPanel->setObjectName("cameraPanel");
    m_cameraPanel->setGeometry(20, factorySetWidget->height() - 84 - panelH, panelW, panelH);
    m_cameraPanel->setStyleSheet(
        "QWidget#cameraPanel {"
        "  border: 1px solid rgba(79,209,232,89);"
        "  border-radius: 10px;"
        "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1,"
        "    stop:0 rgba(14,38,58,240), stop:1 rgba(8,22,36,245));"
        "}");

    QLabel* title = new QLabel(QString("CAMERA"), m_cameraPanel);
    title->setGeometry(20, 10, 300, 18);
    title->setStyleSheet("color:#5F9FBE; font-size:11px; letter-spacing:3px; background:transparent;");

    QLabel* subTitle = new QLabel(QString("SELECT A CONFIGURATION · ORIGINAL CAMERA PAGES"), m_cameraPanel);
    subTitle->setGeometry(20, 30, 600, 14);
    subTitle->setStyleSheet("color:#3F6C86; font-size:9px; letter-spacing:1px; background:transparent;");

    const QString btnTexts[4] = {
        myLan.color_calibrate,
        myLan.channel_divide,
        myLan.sensor,
        myLan.color_lens_params
    };

    const char* btnStyle =
        "QPushButton {"
        "  border: 1px solid rgba(79,209,232,115); border-radius: 9px;"
        "  background: qlineargradient(x1:0, y1:0, x2:1, y2:1,"
        "    stop:0 rgba(24,52,76,230), stop:1 rgba(13,33,51,235));"
        "  color: #E2F5FF; font-size: 15px;"
        "}"
        "QPushButton:hover { border: 1px solid #4FD1E8; color: #FFFFFF; }"
        "QPushButton:pressed {"
        "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1,"
        "    stop:0 rgba(30,86,116,235), stop:1 rgba(13,45,66,235));"
        "}";

    for (int i = 0; i < 4; i++)
    {
        QPushButton* btn = new QPushButton(btnTexts[i], m_cameraPanel);
        btn->setGeometry(20 + i * 235, 92, 219, 70);
        btn->setStyleSheet(btnStyle);
        btn->setCursor(Qt::PointingHandCursor);

        connect(btn, &QPushButton::clicked, this, [this, i]() {
            if (!setColorCameraWidget)
            {
                return;
            }

            //! 与原进入相机页一致：主配信号 + 停止校准命令
            struGsh.bIsAssist = false;
            myFlow.updateOnoff(0);

            m_cameraPanel->hide();
            stackedWidget->setCurrentIndex(SET_COLOR_CAMERA_PAGE);

            switch (i)
            {
            case 0: setColorCameraWidget->panelOpenCalibration(); break;
            case 1: setColorCameraWidget->panelOpenDivChannel();  break;
            case 2: setColorCameraWidget->panelOpenSensor();      break;
            case 3: setColorCameraWidget->panelOpenLens();        break;
            default: break;
            }
        });
    }

    m_cameraPanel->hide();
}

/*!
 * \brief Machine Type 卡片：在页面底部展开内嵌设置面板（再次点击收起）
 */
void factorySet::onSetMachineModeBtnClicked()
{
    if (!m_machinePanel)
    {
        return;
    }

    //! 再次点击 Machine Type 卡片则收起
    if (m_machinePanel->isVisible())
    {
        m_machinePanel->hide();
        return;
    }

    //! 各内嵌面板互斥
    m_langPanel->hide();
    m_tdemagPanel->hide();
    m_initPanel->hide();
    m_oldTestPanel->hide();
    m_aiPanel->hide();
    m_vibPanel->hide();
    m_pwdPanel->hide();
    m_vfdPanel->hide();
    m_cameraPanel->hide();

    updateMachinePanel();
    m_machinePanel->show();
    m_machinePanel->raise();
}

/* 响应厂家设置界面的清零累计运行时间按钮　*/
void factorySet::onClearRunningTimeBtnClicked()
{
    myMessageBox* mesBox = new myMessageBox(MSG_QUES, myLan.cfm_clear_time);
    int ret = mesBox->exec();
    if (ret == QDialog::Accepted)
    {
        struCnfg.nCounter = 0;
    }
}
/* 响应厂家设置界面的清零累计运行时间按钮　*/
void factorySet::onSwitchToCFBtnClicked()
{
    myMessageBox* mesBox = new myMessageBox(MSG_QUES, "确定启动CF程序");
    int ret = mesBox->exec();
    if (ret == QDialog::Accepted)
        system("/app/startcf.sh -d");
}

/* 响应厂家设置界面的校准触摸屏按钮　*/
void factorySet::onCalibrationBtnClicked()
{
    myMessageBox* mesBox = new myMessageBox(MSG_QUES, myLan.cfm_ts_calibrate);
    int ret = mesBox->exec();
    if (ret == QDialog::Accepted)
    {
        char cmd[64];
        sprintf(cmd, "rm /etc/pointercal");
        system(cmd);
        sprintf(cmd, "rm /userdata/images-335x/pointercal");
        system(cmd);
        myFlow.msleep(10);
        sprintf(cmd, "reboot");
        system(cmd);
    }
}

/* 响应厂家设置界面的老化测试按钮　*/
void factorySet::onAgeingTestBtnClicked()
{
    if (!m_oldTestPanel)
    {
        return;
    }

    //! 再次点击 Old Test 卡片则收起
    if (m_oldTestPanel->isVisible())
    {
        m_oldTestPanel->hide();
        return;
    }

    //! 各内嵌面板互斥
    m_langPanel->hide();
    m_tdemagPanel->hide();
    m_initPanel->hide();
    m_aiPanel->hide();
    m_vibPanel->hide();
    m_pwdPanel->hide();
    m_vfdPanel->hide();
    m_machinePanel->hide();
    m_cameraPanel->hide();

    //! 同步当前参数到面板控件
    m_nDetectFre = struGsh.nSelfExamineFre;
    m_nMachineTestFlag = (struGsh.bFlagMachinetest == 0) ? 0 : 1;
    m_oldTestRunGroup->setCurrentIndex(m_nMachineTestFlag);
    m_oldTestFreqBar->setValue(m_nDetectFre);

    m_oldTestPanel->show();
    m_oldTestPanel->raise();
}

/* 响应老化测试界面的确定按钮　*/
void factorySet::onAgeingTestSureBtnClicked()
{
    struGsh.nSelfExamineFre = m_nDetectFre;
    struGsh.bFlagMachinetest = (m_nMachineTestFlag == 0) ? 0 : 2;

    stackedWidget->setCurrentIndex(FACTORY_SET_PAGE);
}

/* 响应老化测试界面的返回按钮　*/
void factorySet::onAgeingTestBackBtnClicked()
{
    stackedWidget->setCurrentIndex(FACTORY_SET_PAGE);
}

/* 响应老化测试界面测试频率变化的情况 */
void factorySet::onAgeingTestValueChangedSlt(int value)
{
    m_nDetectFre = value;
}

/* 响应老化测试界面整机状态变化的情况 */
void factorySet::onAgeingTestFlagChangedSlt(int index)
{
    m_nMachineTestFlag = index;
}

/* 响应厂家设置界面的产量测试按钮　*/
void factorySet::onOutputTestBtnClicked()
{
    outputTestTimeNum->display(10);
    outputTestSlider->setValue(10);
    stackedWidget->setCurrentIndex(OUTPUT_TEST_PAGE);
}

/* 响应产量测试界面的增加按钮　*/
void factorySet::onOutputTestPlusBtnClicked()
{
    int tmp = outputTestTimeNum->value();
    if (tmp < 99)
    {
        outputTestTimeNum->display(tmp + 1);
        outputTestSlider->setValue(tmp + 1);
    }
}

/* 响应产量测试界面的减少按钮　*/
void factorySet::onOutputTestMinusBtnClicked()
{
    int tmp = outputTestTimeNum->value();
    if (tmp > 1)
    {
        outputTestTimeNum->display(tmp - 1);
        outputTestSlider->setValue(tmp - 1);
    }
}

/* 响应产量测试界面的开始按钮　*/
void factorySet::onOutputTestStartBtnClicked()
{
    infoWidget->setLabelText(myLan.msg_testing);
    infoWidget->delayShow();
    myFlow.onOff();
    outputTestTimer = new QTimer;
    connect(outputTestTimer, SIGNAL(timeout()), this, SLOT(outputTimeoutSlt()));
    outputTestTimer->start(1000 * outputTestTimeNum->value());
}

/* 响应产量测试界面的返回按钮 */
void factorySet::onOutputTestBackBtnClicked()
{
    stackedWidget->setCurrentIndex(FACTORY_SET_PAGE);
}

/* 响应厂家设置界面的升级上位机程序按钮　*/
void factorySet::onUpdateARMBtnClicked()
{
    myMessageBox* mesBox = new myMessageBox(MSG_QUES, myLan.cfm_upgrade_screen);
    int ret = mesBox->exec();
    if (ret == QDialog::Accepted)
    {
        QProcess* process = new QProcess;
        QStringList strList;

        //! MC机型升级仅显示英文
        if (struGsh.bIsMC)
        {
            strList << "-eng";
        }

        strList << "-qws" << "-display" << "VNC:LinuxFB";

#ifdef Q_OS_UNIX
        //        process->startDetached("./MyUpdate", strList);
        system("killall DuySorter");
#endif
    }
}

/* 响应厂家设置界面的升级下位机程序按钮　*/
void factorySet::onUpdateFPGABtnClicked()
{
    myMessageBox* mesBox = new myMessageBox(MSG_QUES, myLan.cfm_upgrade_fpga);
    int ret = mesBox->exec();
    if (ret == QDialog::Accepted)
    {
#ifdef Q_OS_UNIX
        emit hideTitleBtns();
#endif
        upgradeFpgaWidget->refreshDisplay();
        stackedWidget->setCurrentIndex(UPDATE_FPGA_PAGE);
    }
}

/* 响应厂家设置界面的设置下位机启动模式按钮　*/
void factorySet::onSetFPGAStartModeBtnClicked()
{
    if (!m_initPanel)
    {
        return;
    }

    //! 再次点击 Init Mode 卡片则收起
    if (m_initPanel->isVisible())
    {
        m_initPanel->hide();
        return;
    }

    //! 各内嵌面板互斥
    m_langPanel->hide();
    m_tdemagPanel->hide();
    m_oldTestPanel->hide();
    m_aiPanel->hide();
    m_vibPanel->hide();
    m_pwdPanel->hide();
    m_vfdPanel->hide();
    m_machinePanel->hide();
    m_cameraPanel->hide();

    //! 同步当前参数到面板单选项
    setFPGAModeParams();
    m_initIntGroup->setCurrentIndex(m_nIntMode);
    m_initColorGroup->setCurrentIndex(m_nColorMode);

    m_initPanel->show();
    m_initPanel->raise();
}

/* 响应设置用户模式界面下确认按钮　*/
void factorySet::onSetModeSureBtnClicked()
{
    myMessageBox msgBox(MSG_QUES, myLan.msg_change_init_mode);
    int ret = msgBox.exec();

    if (ret == QDialog::Accepted)
    {
        infoWidget->setLabelText(myLan.msg_applying);
        infoWidget->delayShow();

        if (m_nIntMode == 0)
        {
            struCnfp.nInterfaceBoardMode = 1;
        }
        else
        {
            struCnfp.nInterfaceBoardMode = m_nIntMode * 2;
        }

        if (m_nColorMode == 0)
        {
            struCnfp.nColorBoardMode = 1;
        }
        else
        {
            struCnfp.nColorBoardMode = m_nColorMode * 2;
        }

        myFlow.saveProfile();
        myFlow.saveCamera();
        myFlow.saveGlobal();

        myFlow.resetFPGAMode();
        myFlow.sleep(10);

        myFlow.initSerial();            // 初始化串口设备
        myFlow.initMachineType();		// 初始化机器类型
        myFlow.initCommunication();
        myFlow.initSendAllParams();
        infoWidget->hide();
        stackedWidget->setCurrentIndex(FACTORY_SET_PAGE);
    }
}

/* 响应设置用户模式界面下取消按钮　*/
void factorySet::onSetModeBackBtnClicked()
{
    stackedWidget->setCurrentIndex(FACTORY_SET_PAGE);
}

/* 响应设置用户模式界面下接口板模式变化的情况 */
void factorySet::onIntModeChangedSlt(int index)
{
    m_nIntMode = index;
}

/* 响应设置用户模式界面下彩色相机板模式变化的情况 */
void factorySet::onColorModeChangedSlt(int index)
{
    m_nColorMode = index;
}

/* 减少剩余的测试时间 */
void factorySet::outputTimeoutSlt()
{
    outputTestTimer->stop();
    myFlow.onOff();
    infoWidget->hide();
}

void factorySet::createBacklightPasswordPage()
{
    setBacklightPasswordWidget = new QWidget;
    setBacklightPasswordWidget->setGeometry(0, 0, stackedWidget->width(), stackedWidget->height());

    QHBoxLayout* upLay = new QHBoxLayout;
    QGridLayout* midLay = new QGridLayout;
    QHBoxLayout* downLay = new QHBoxLayout;
    QVBoxLayout* mainLay = new QVBoxLayout(setBacklightPasswordWidget);

    enablePasswordChx = new myCustomCheckBox(myLan.enable_screensaver, false);

    newPasswordLabel = new myLabel(myLan.input_screensaver_password, setBacklightPasswordWidget);
    newPasswordConfrimLabel = new myLabel(myLan.confirm_screensaver_password, setBacklightPasswordWidget);

    newPasswordLineEdit = new myLineEdit("", setBacklightPasswordWidget);
    newPasswordConfirmLineEdit = new myLineEdit("", setBacklightPasswordWidget);

    newPasswordLineEdit->setReadOnly(true);
    newPasswordConfirmLineEdit->setReadOnly(true);

    newPasswordLineEdit->setMinimumHeight(BTN_HEIGHT);
    newPasswordConfirmLineEdit->setMinimumHeight(BTN_HEIGHT);

    setBacklightPasswordSureBtn = new myPushButton(myLan.ok, myIcon.Action_Apply);
    setBacklightPasswordSureBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    setBacklightPasswordCancelBtn = new myPushButton(myLan.cancel, myIcon.Action_Cancel);
    setBacklightPasswordCancelBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));

    upLay->addStretch();
    upLay->addWidget(enablePasswordChx);
    upLay->addStretch();

    midLay->addWidget(newPasswordLabel, 0, 0, 1, 1, Qt::AlignRight);
    midLay->addWidget(newPasswordLineEdit, 0, 1, 1, 1, Qt::AlignLeft);

    midLay->addWidget(newPasswordConfrimLabel, 1, 0, 1, 1, Qt::AlignRight);
    midLay->addWidget(newPasswordConfirmLineEdit, 1, 1, 1, 1, Qt::AlignLeft);

    downLay->addWidget(setBacklightPasswordSureBtn, Qt::AlignLeft);
    downLay->addStretch();
    downLay->addWidget(setBacklightPasswordCancelBtn, Qt::AlignRight);

    mainLay->addStretch();
    mainLay->addLayout(upLay);

    mainLay->addStretch();
    mainLay->addLayout(midLay);

    mainLay->addStretch();
    mainLay->addLayout(downLay);

    connect(setBacklightPasswordSureBtn, SIGNAL(pressed()), this, SLOT(onSetBacklightPasswordSureBtnClicked()));
    connect(setBacklightPasswordCancelBtn, SIGNAL(pressed()), this, SLOT(onSetBacklightPasswordCancelBtnClicked()));
    connect(enablePasswordChx, SIGNAL(pressed()), this, SLOT(onSetBacklightPasswordEnableBtnClicked()));

    connect(newPasswordLineEdit, SIGNAL(pressed()), this, SLOT(onSetNewPasswordClicked()));
    connect(newPasswordConfirmLineEdit, SIGNAL(pressed()), this, SLOT(onSetNewPasswordConfirmClicked()));

    stackedWidget->addWidget(setBacklightPasswordWidget);
}

void factorySet::onSetNewPasswordClicked()
{
    tmpPassword.clear();
    QString strPassword = "";
    myInputPanel inputDlg(passwdType, 0, 0, 0);
    int ret = inputDlg.exec();
    if (ret == QDialog::Accepted)
    {
        tmpPassword = inputDlg.getText();
        for (int i = 0; i < tmpPassword.size(); i++)
        {
            strPassword += "*";
        }
    }
    newPasswordLineEdit->setText(strPassword);
}

void factorySet::onSetNewPasswordConfirmClicked()
{
    tmpPasswordConfirm.clear();
    QString strPassword = "";
    myInputPanel inputDlg(passwdType, 0, 0, 0);
    int ret = inputDlg.exec();
    if (ret == QDialog::Accepted)
    {
        tmpPasswordConfirm = inputDlg.getText();
        for (int i = 0; i < tmpPasswordConfirm.size(); i++)
        {
            strPassword += "*";
        }
    }
    newPasswordConfirmLineEdit->setText(strPassword);
}

/*!
 * \brief Screen Saver 卡片：在页面底部展开内嵌设置面板（再次点击收起）
 */
void factorySet::onSetBacklightPasswordBtnClicked()
{
    if (!m_pwdPanel)
    {
        return;
    }

    //! 再次点击 Screen Saver 卡片则收起
    if (m_pwdPanel->isVisible())
    {
        m_pwdPanel->hide();
        return;
    }

    //! 各内嵌面板互斥
    m_langPanel->hide();
    m_tdemagPanel->hide();
    m_initPanel->hide();
    m_oldTestPanel->hide();
    m_aiPanel->hide();
    m_vibPanel->hide();
    m_vfdPanel->hide();
    m_machinePanel->hide();
    m_cameraPanel->hide();

    updatePwdPanel();
    m_pwdPanel->show();
    m_pwdPanel->raise();
}

void factorySet::onSetBacklightPasswordEnableBtnClicked()
{
    tmpEnablePassword = !tmpEnablePassword;

    if (tmpEnablePassword)
    {
        newPasswordLineEdit->setEnabled(true);
        newPasswordConfirmLineEdit->setEnabled(true);
    }
    else
    {
        newPasswordLineEdit->setEnabled(false);
        newPasswordConfirmLineEdit->setEnabled(false);
        QString strPassword = "";

        tmpPassword.clear();
        tmpPasswordConfirm.clear();
        for (int i = 0; i < tmpPasswordConfirm.size(); i++)
        {
            strPassword += "*";
        }
        newPasswordConfirmLineEdit->setText(strPassword);

        strPassword.clear();
        for (int i = 0; i < tmpPassword.size(); i++)
        {
            strPassword += "*";
        }
        newPasswordLineEdit->setText(strPassword);
    }
}

void factorySet::onSetBacklightPasswordSureBtnClicked()
{
    QString strPassword = "";

    if (tmpPassword != tmpPasswordConfirm)
    {
        infoWidget->setLabelText(myLan.msg_password_error);
        infoWidget->delayShow();
        myFlow.sleep(3);
        infoWidget->hide();

        tmpPassword.clear();
        tmpPasswordConfirm.clear();
        for (int i = 0; i < tmpPasswordConfirm.size(); i++)
        {
            strPassword += "*";
        }
        newPasswordConfirmLineEdit->setText(strPassword);

        strPassword.clear();
        for (int i = 0; i < tmpPassword.size(); i++)
        {
            strPassword += "*";
        }
        newPasswordLineEdit->setText(strPassword);
        return;
    }
    else
    {
        if (tmpPassword.size() > 0)
        {
            sprintf(struCnfg.sBacklightPassword, "%s", tmpPassword.toLatin1().data());
        }
        tmpPassword.clear();
        tmpPasswordConfirm.clear();

        struCnfg.nEnableBacklightPassword = tmpEnablePassword;
        stackedWidget->setCurrentIndex(FACTORY_SET_PAGE);
    }
}

void factorySet::onSetBacklightPasswordCancelBtnClicked()
{
    stackedWidget->setCurrentIndex(FACTORY_SET_PAGE);
}

/* 生成设置振动器高低电压界面 */
void factorySet::createSetFeederVoltage()
{
    setFeederVoltageWidget = new QWidget;
    setFeederVoltageWidget->setGeometry(0, 0, stackedWidget->width(), stackedWidget->height());

    QVBoxLayout* upLay = new QVBoxLayout;
    QHBoxLayout* downLay = new QHBoxLayout;
    QVBoxLayout* mainLay = new QVBoxLayout(setFeederVoltageWidget);
    int groupWid = 400;
    int groupHei = 200;

    feederVoltageGroup = new myMutex(Qt::Vertical, struCnfg.nFeederVoltage, setFeederVoltageWidget);
    feederVoltageGroup->setNum(2);
    feederVoltageGroup->setContentsMargins(1, 1, 1, 1);
    feederVoltageGroup->setLabelText(myLan.feeder_voltage_low, myLan.feeder_voltage_high);
    feederVoltageGroup->setTitle(myLan.feeder_voltage);
    feederVoltageGroup->setFixedSize(groupWid, groupHei);
    /* 深色背景文字统一白色 */
    feederVoltageGroup->setStyleSheet(QStringLiteral("QLabel { color: #FFFFFF; background: transparent; } QGroupBox { color: #FFFFFF; }"));

    autoFeedEnable = new myPushButton("", QIcon(), setFeederVoltageWidget);
    autoFeedEnable->setFixedSize(config->getBtnSize(SMALL_BTN_SIZE));
    myLabel* autoFeedLabel = new myLabel(myLan.feeder_AI, setFeederVoltageWidget);
    autoFeedLabel->setFixedSize(config->getBtnSize(DEFAULT_BTN_SIZE));
    if (struCnfp.autoFeedEnablePageFlag == 1)
    {
        autoFeedEnable->setIcon(myIcon.Action_Apply);
    }
    else
    {
        autoFeedEnable->setIcon(QIcon());
    }

    statisticEnable = new myPushButton("", QIcon(), setFeederVoltageWidget);
    statisticEnable->setFixedSize(config->getBtnSize(SMALL_BTN_SIZE));
    myLabel* statisticLabel = new myLabel(myLan.bigData, setFeederVoltageWidget);
    statisticLabel->setFixedSize(config->getBtnSize(DEFAULT_BTN_SIZE));
    if (struCnfg.nStatisticEnable == 1)
    {
        statisticEnable->setIcon(myIcon.Action_Apply);
    }
    statisticLabel->hide();
    statisticEnable->hide();

    QGroupBox* otherGroup = new QGroupBox(myLan.other);
    otherGroup->setFont(config->getFont());
    otherGroup->setMinimumWidth(groupWid);
    /* 深色背景文字统一白色 */
    otherGroup->setStyleSheet(QStringLiteral("QLabel { color: #FFFFFF; background: transparent; } QGroupBox { color: #FFFFFF; }"));
    QGridLayout* otherLayout = new QGridLayout(otherGroup);

    if ((struCnfe.nMachine == MACHINE_CF) || (struCnfe.nEnableBeanMachine == 1))
    {
        otherLayout->addWidget(autoFeedEnable, 0, 0, Qt::AlignHCenter);
        otherLayout->addWidget(autoFeedLabel, 0, 1, Qt::AlignHCenter);
        autoFeedEnable->show();
        otherGroup->show();
    }
    else
    {
        autoFeedEnable->hide();
        otherGroup->hide();
    }

    otherLayout->addWidget(statisticEnable, 1, 0, Qt::AlignHCenter);
    otherLayout->addWidget(statisticLabel, 1, 1, Qt::AlignHCenter);

    setFeederVoltageSureBtn = new myPushButton(myLan.apply, myIcon.Action_Apply);
    setFeederVoltageSureBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    setFeederVoltageBackbtn = new myPushButton(myLan.back, myIcon.Action_Back);
    setFeederVoltageBackbtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));

    /* 功能特点：点击即生效 */
    setFeederVoltageSureBtn->hide();
    upLay->addWidget(feederVoltageGroup, 0, Qt::AlignHCenter);
    upLay->addWidget(otherGroup, 0, Qt::AlignHCenter);

    downLay->addWidget(setFeederVoltageSureBtn, Qt::AlignLeft);
    downLay->addStretch();
    downLay->addWidget(setFeederVoltageBackbtn, Qt::AlignRight);
    mainLay->addStretch();
    mainLay->addLayout(upLay);
    mainLay->addStretch();
    mainLay->addLayout(downLay);

    connect(setFeederVoltageSureBtn, SIGNAL(pressed()), this, SLOT(onSetFeederVoltageSureBtnClicked()));
    connect(setFeederVoltageBackbtn, SIGNAL(pressed()), this, SLOT(onSetFeederVoltageBackBtnClicked()));
    connect(feederVoltageGroup, SIGNAL(indexChanged(int)), this, SLOT(onSetFeederVoltageChangedSlt(int)));
    connect(autoFeedEnable, SIGNAL(pressed()), this, SLOT(onAutoFeedEnablePressedSlt()));
    connect(statisticEnable, SIGNAL(pressed()), this, SLOT(onStatisticEnablePressedSlt()));

    stackedWidget->addWidget(setFeederVoltageWidget);
}

/*!
 * \brief VIB Voltage 卡片：在页面底部展开内嵌设置面板（再次点击收起）
 */
void factorySet::onSetFeederVolatageBtnClicked()
{
    if (!m_vibPanel)
    {
        return;
    }

    //! 再次点击 VIB Voltage 卡片则收起
    if (m_vibPanel->isVisible())
    {
        m_vibPanel->hide();
        return;
    }

    //! 各内嵌面板互斥
    m_langPanel->hide();
    m_tdemagPanel->hide();
    m_initPanel->hide();
    m_oldTestPanel->hide();
    m_aiPanel->hide();
    m_pwdPanel->hide();
    m_vfdPanel->hide();
    m_machinePanel->hide();
    m_cameraPanel->hide();

    updateVibPanel();
    m_vibPanel->show();
    m_vibPanel->raise();
}

/* 响应设置振动器高低电压界面下确认按钮　*/
void factorySet::onSetFeederVoltageSureBtnClicked()
{
    MySerial.com2Write(CMD_CTRL_FEED_VOLTAGE, CTRL_GENERAL, 0, 0, 0, 0, 0, struCnfg.nFeederVoltage, 3);
    MySerial.com2Write(CMD_CTRL_FEED_VOLTAGE, CTRL_GENERAL, 1, 0, 0, 0, 0, struCnfg.nFeederVoltage, 3);
    stackedWidget->setCurrentIndex(FACTORY_SET_PAGE);
}

/* 响应设置振动器高低电压界面下取消按钮　*/
void factorySet::onSetFeederVoltageBackBtnClicked()
{
    stackedWidget->setCurrentIndex(FACTORY_SET_PAGE);
}

/* 响应设置振动器高低电压界面下电压变化的情况 */
void factorySet::onSetFeederVoltageChangedSlt(int index)
{
    struCnfg.nFeederVoltage = index;
    MySerial.com2Write(CMD_CTRL_FEED_VOLTAGE, CTRL_GENERAL, 0, 0, 0, 0, 0, struCnfg.nFeederVoltage, 3);
    MySerial.com2Write(CMD_CTRL_FEED_VOLTAGE, CTRL_GENERAL, 1, 0, 0, 0, 0, struCnfg.nFeederVoltage, 3);
}

/* 智能供料使能按钮 */
void factorySet::onAutoFeedEnablePressedSlt()
{
    if (struCnfp.autoFeedEnablePageFlag == 0)
    {
        struCnfp.autoFeedEnablePageFlag = 1;
        autoFeedEnable->setIcon(myIcon.Action_Apply);
    }
    else
    {
        struCnfp.autoFeedEnablePageFlag = 0;
        autoFeedEnable->setIcon(QIcon());
    }
}

void factorySet::onStatisticEnablePressedSlt()
{
    if (struCnfg.nStatisticEnable == 0)
    {
        struCnfg.nStatisticEnable = 1;
        statisticEnable->setIcon(myIcon.Action_Apply);
    }
    else
    {
        struCnfg.nStatisticEnable = 0;
        statisticEnable->setIcon(QIcon());
    }
}

/* 进入灯控设置页面*/
void factorySet::onLampCtrlBtnClicked()
{
    pageLampCtrl->refreshDisplay();
    stackedWidget->setCurrentIndex(LAMP_CTRCL_PAGE);
}

/* 响应消磁时间页面按钮 */
void factorySet::onDegaussTimeBtnClicked()
{
    if (!m_tdemagPanel)
    {
        return;
    }

    //! 再次点击 TDEMAG 卡片则收起
    if (m_tdemagPanel->isVisible())
    {
        m_tdemagPanel->hide();
        return;
    }

    //! 各内嵌面板互斥：展开 TDEMAG 时收起其余面板
    m_langPanel->hide();
    m_initPanel->hide();
    m_oldTestPanel->hide();
    m_aiPanel->hide();
    m_vibPanel->hide();
    m_pwdPanel->hide();
    m_vfdPanel->hide();
    m_machinePanel->hide();
    m_cameraPanel->hide();

    updateTdemagPanel();
    m_tdemagPanel->show();
    m_tdemagPanel->raise();
}

/* 响应消磁时间界面设置返回按钮 */
void factorySet::onDegaussTimeBackBtnClicked()
{
    stackedWidget->setCurrentIndex(FACTORY_SET_PAGE);
}

/*!
 * \brief 响应料位外接控制按钮
 */
void factorySet::onFeederCtrlBtnPressed()
{
    m_feederCtrlWidget->refreshDisplay();
    stackedWidget->setCurrentIndex(FEEDER_REMOTE_CONTROL_PAGE);
}

/*!
 * \brief 创建内嵌 Test Output（产量查看）面板：仅包含产量表、汇总行与两个按钮
 */
void factorySet::createOutputPanel()
{
    const int panelW = LCD_WIDTH - 20 - 40;
    const int panelH = 250;

    m_outputPanel = new QWidget(factorySetWidget);
    m_outputPanel->setObjectName("outputPanel");
    m_outputPanel->setGeometry(20, factorySetWidget->height() - 84 - panelH, panelW, panelH);
    m_outputPanel->setStyleSheet(
        "QWidget#outputPanel {"
        "  border: 1px solid rgba(79,209,232,89); border-radius: 10px;"
        "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1,"
        "    stop:0 rgba(14,38,58,240), stop:1 rgba(8,22,36,245));"
        "}"
        "QWidget#outputPanel QLabel { background: transparent; }");
    m_outputPanel->hide();

    QLabel* title = new QLabel(tr("产量测试"), m_outputPanel);
    title->setGeometry(20, 6, 300, 16);
    title->setStyleSheet("color:#5F9FBE; font-size:11px; letter-spacing:3px;");

    /* 两组表头（每排 6 通道，共 12 通道，字体放大便于查看） */
    const int nGroupX[2] = { 20, 520 };
    const QString headTexts[3] = { myLan.chute, tr("本次产量(kg)"), tr("总产量(kg)") };
    const int nHeadX[3] = { 0, 64, 232 };
    const int nHeadW[3] = { 56, 160, 160 };
    for (int g = 0; g < 2; g++)
    {
        for (int h = 0; h < 3; h++)
        {
            m_outputHead[g][h] = new QLabel(headTexts[h], m_outputPanel);
            m_outputHead[g][h]->setGeometry(nGroupX[g] + nHeadX[h], 26, nHeadW[h], 18);
            m_outputHead[g][h]->setAlignment(Qt::AlignCenter);
            m_outputHead[g][h]->setStyleSheet("color:#CFEFF5; font-size:13px; font-weight:600;");
        }
    }

    /* 12 个通道行（每排 6 行 × 2 列）：始终显示，超出实际通道数的行置灰 */
    for (int i = 0; i < 12; i++)
    {
        const int x = nGroupX[i / 6];
        const int y = 48 + (i % 6) * 22;

        m_outputChuteNo[i] = new QLabel(QString::number(i + 1), m_outputPanel);
        m_outputChuteNo[i]->setGeometry(x, y, 56, 20);
        m_outputChuteNo[i]->setAlignment(Qt::AlignCenter);
        m_outputChuteNo[i]->setStyleSheet("color:#DFF4FF; font-size:15px; font-weight:600;");

        m_outputChuteLocal[i] = new QLabel(QString("0"), m_outputPanel);
        m_outputChuteLocal[i]->setGeometry(x + 64, y, 160, 20);
        m_outputChuteLocal[i]->setAlignment(Qt::AlignCenter);
        m_outputChuteLocal[i]->setStyleSheet(
            "color:#EAFBFF; background: rgba(9,24,38,179);"
            " border: 1px solid rgba(79,209,232,60); border-radius: 4px; font-size:15px;");

        m_outputChuteAll[i] = new QLabel(QString("0"), m_outputPanel);
        m_outputChuteAll[i]->setGeometry(x + 232, y, 160, 20);
        m_outputChuteAll[i]->setAlignment(Qt::AlignCenter);
        m_outputChuteAll[i]->setStyleSheet(
            "color:#EAFBFF; background: rgba(9,24,38,179);"
            " border: 1px solid rgba(79,209,232,60); border-radius: 4px; font-size:15px;");
    }

    /* 汇总行 */
    QLabel* sumTag = new QLabel(tr("汇总产量(kg)"), m_outputPanel);
    sumTag->setGeometry(20, 184, 260, 20);
    sumTag->setAlignment(Qt::AlignCenter);
    sumTag->setStyleSheet("color:#CFEFF5; font-size:13px;");

    m_outputLocalLab = new QLabel(QString("0"), m_outputPanel);
    m_outputLocalLab->setGeometry(300, 184, 180, 20);
    m_outputLocalLab->setAlignment(Qt::AlignCenter);
    m_outputLocalLab->setStyleSheet("color:#FFFFFF; font-size:18px; font-weight:600;");

    m_outputAllLab = new QLabel(QString("0"), m_outputPanel);
    m_outputAllLab->setGeometry(620, 184, 180, 20);
    m_outputAllLab->setAlignment(Qt::AlignCenter);
    m_outputAllLab->setStyleSheet("color:#FFFFFF; font-size:18px; font-weight:600;");

    /* 按钮：Back 与其左侧的 Test Settings */
    myPushButton* testSetBtn = new myPushButton(tr("产量测试设置"),
                                                myIcon.Action_Configure, m_outputPanel);
    testSetBtn->setFixedSize(200, 36);
    testSetBtn->setIconSize(QSize(16, 16));
    testSetBtn->setButtonFont(config->getFont(FONT_SIZE_12));
    testSetBtn->move(panelW - 130 - 12 - 200, panelH - 44);
    connect(testSetBtn, &QPushButton::pressed, this, [this]() {
        m_outputPanel->hide();
        m_outputTimer->stop();
        stackedWidget->setCurrentIndex(THROUGH_PUT_PAGE);
        m_througPutWidget->openTestSettings();
    });

    myPushButton* closeBtn = new myPushButton(myLan.back, myIcon.Action_Back, m_outputPanel);
    closeBtn->setFixedSize(110, 36);
    closeBtn->move(panelW - 130, panelH - 44);
    connect(closeBtn, &QPushButton::pressed, this, [this]() {
        m_outputPanel->hide();
        m_outputTimer->stop();
    });

    m_outputTimer = new QTimer(this);
    connect(m_outputTimer, &QTimer::timeout, this, &factorySet::updateOutputPanelValues);
}

/*!
 * \brief 刷新产量面板（与吞吐量页面同一数据源，1s 周期；最多 12 通道双排显示）
 */
void factorySet::updateOutputPanelValues()
{
    int nChute = struCnfg.struLevelInfo[0].nUnitLevelTotal / 2;
    if (nChute < 1)
    {
        nChute = 1;
    }
    if (nChute > 12)
    {
        nChute = 12;
    }

    /* 通道行样式：有效通道高亮，超出实际通道数的行置灰 */
    const QString chuteOn = "color:#DFF4FF; font-size:15px; font-weight:600;";
    const QString chuteOff = "color:#2C4756; font-size:15px; font-weight:600;";
    const QString valOn = "color:#EAFBFF; background: rgba(9,24,38,179);"
                          " border: 1px solid rgba(79,209,232,60); border-radius: 4px; font-size:15px;";
    const QString valOff = "color:#2C4756; background: rgba(9,24,38,90);"
                           " border: 1px solid rgba(79,209,232,16); border-radius: 4px; font-size:15px;";

    quint64 localSum = 0;
    quint64 allSum = 0;
    for (int i = 0; i < 12; i++)
    {
        bool on = (i < nChute);
        m_outputChuteNo[i]->setStyleSheet(on ? chuteOn : chuteOff);
        m_outputChuteLocal[i]->setStyleSheet(on ? valOn : valOff);
        m_outputChuteAll[i]->setStyleSheet(on ? valOn : valOff);

        if (on)
        {
            m_outputChuteLocal[i]->setText(QString::number(struGsh.nThroughtPut[i]));
            m_outputChuteAll[i]->setText(QString::number(struCnfg.nThroughtPut[i]));
            localSum += struGsh.nThroughtPut[i];
            allSum += struCnfg.nThroughtPut[i];
        }
        else
        {
            m_outputChuteLocal[i]->setText(QString("--"));
            m_outputChuteAll[i]->setText(QString("--"));
        }
    }

    /* 两组表头始终显示（12 通道全量展示） */
    for (int h = 0; h < 3; h++)
    {
        m_outputHead[1][h]->setVisible(true);
    }

    m_outputLocalLab->setText(QString::number(localSum));
    m_outputAllLab->setText(QString::number(allSum));
}

/*!
 * \brief 吞吐量页面Slt
 */
void factorySet::onThroughPutBtnPressedSlt()
{
    if (!m_outputPanel)
    {
        return;
    }

    //! 再次点击 Test Output 卡片则收起
    if (m_outputPanel->isVisible())
    {
        m_outputPanel->hide();
        m_outputTimer->stop();
        return;
    }

    //! 各内嵌面板互斥
    m_langPanel->hide();
    m_tdemagPanel->hide();
    m_initPanel->hide();
    m_oldTestPanel->hide();
    m_aiPanel->hide();
    m_vibPanel->hide();
    m_pwdPanel->hide();
    m_vfdPanel->hide();
    m_cameraPanel->hide();
    m_machinePanel->hide();

    updateOutputPanelValues();
    m_outputPanel->show();
    m_outputPanel->raise();
    m_outputTimer->start(1000);
}

/*!
 * \brief 剔除模式页面Slt
 */
void factorySet::onTickModeBtnPressedSlt()
{
    stackedWidget->setCurrentIndex(TICK_MODE_PAGE);
    m_tickModeWidget->updatePage();
}

/*!
 * \brief Deep Learning 卡片：在页面底部展开内嵌设置面板（再次点击收起）
 */
void factorySet::onAiSetBtnPressedSlt()
{
    if (!m_aiPanel)
    {
        return;
    }

    //! 再次点击 Deep Learning 卡片则收起
    if (m_aiPanel->isVisible())
    {
        m_aiPanel->hide();
        return;
    }

    //! 各内嵌面板互斥：展开 Deep Learning 时收起其余面板
    m_langPanel->hide();
    m_tdemagPanel->hide();
    m_initPanel->hide();
    m_oldTestPanel->hide();
    m_vibPanel->hide();
    m_pwdPanel->hide();
    m_vfdPanel->hide();
    m_machinePanel->hide();
    m_cameraPanel->hide();

    updateAiPanel();
    m_aiPanel->show();
    m_aiPanel->raise();
}

/*!
 * \brief Frequency Drive 卡片：在页面底部展开内嵌设置面板（再次点击收起）
 */
void factorySet::onVfdSetBtnClickedSlt()
{
    if (!m_vfdPanel)
    {
        return;
    }

    //! 再次点击 Frequency Drive 卡片则收起
    if (m_vfdPanel->isVisible())
    {
        m_vfdPanel->hide();
        return;
    }

    //! 各内嵌面板互斥
    m_langPanel->hide();
    m_tdemagPanel->hide();
    m_initPanel->hide();
    m_oldTestPanel->hide();
    m_aiPanel->hide();
    m_vibPanel->hide();
    m_pwdPanel->hide();
    m_machinePanel->hide();
    m_cameraPanel->hide();

    updateVfdPanel();
    m_vfdPanel->show();
    m_vfdPanel->raise();
}

void factorySet::onVfdSetBackBtnClickedSlt()
{
    if (m_bVFDStart)
    {
        // 停止变频器
        myFlow.operatorVFG(false);
        m_pVFDOprBtn->setText(myLan.start);
        m_pVFDOprBtn->setIcon(QIcon(":/res/png2/topbar/workStart.png"));
        m_bVFDStart = false;
    }

    stackedWidget->setCurrentIndex(FACTORY_SET_PAGE);
}

/* 页面切至第一页 */
void factorySet::gotoFirstPageSlt()
{
    stackedWidget->setCurrentIndex(0);
    emit sonIntGoToFirstSig();
}

/* 响应当前页面索引发生变化的情况 */
void factorySet::onStackedWidgetIndexChangedSlt(int index)
{
    QString title;
    switch (index)
    {
    case FACTORY_SET_PAGE:
        title = QString("%1").arg(myLan.factory_set);
        break;
    case SET_COLOR_CAMERA_PAGE:
        title = QString("%1 > %2").arg(myLan.factory_set).arg(myLan.color_camera);
        break;
    case SET_LANG_PAGE:
        title = QString("%1 > %2").arg(myLan.factory_set).arg(myLan.language);
        break;
    case SET_PRODUCT_PAGE:
        title = QString("%1 > %2").arg(myLan.factory_set).arg(myLan.product);
        break;
    case AGEING_TEST_PAGE:
        title = QString("%1 > %2").arg(myLan.factory_set).arg(myLan.run_test);
        break;
    case OUTPUT_TEST_PAGE:
        title = QString("%1 > %2").arg(myLan.factory_set).arg(myLan.throughput_test);
        break;
    case UPDATE_FPGA_PAGE:
        title = QString("%1 > %2").arg(myLan.factory_set).arg(myLan.upgrade_fpga);
        break;
    case SET_START_MODE_PAGE:
        title = QString("%1 > %2").arg(myLan.factory_set).arg(myLan.init_mode);
        break;
    case SET_BACKLIGHT_PASSWORD_PAGE:
        title = QString("%1 > %2").arg(myLan.factory_set).arg(myLan.set_screensaver);
        break;
    case SET_FEEDER_VOLTAGE:
        title = QString("%1 > %2").arg(myLan.factory_set).arg(myLan.feeder_voltage);
        break;
    case LAMP_CTRCL_PAGE:
        title = QString("%1 > %2").arg(myLan.factory_set).arg(myLan.lamp_control);
        break;
    case DEGAUSS_TIME_PAGE:
        title = QString("%1 > %2").arg(myLan.factory_set).arg(myLan.degauss_time);
        break;
    case AUTO_SIG_LIST_PAGE:
        title = QString("%1 > %2").arg(myLan.factory_set).arg(myLan.auto_set + myLan.init_autoSig);
        break;
    case THROUGH_PUT_PAGE:
        title = QString("%1 > %2").arg(myLan.factory_set).arg(myLan.throughput_test);
        break;
    case TICK_MODE_PAGE:
        title = QString("%1 > %2").arg(myLan.factory_set).arg("剔除模式");
        break;
    case AI_SET_PAGE:
        title = QString("%1 > %2").arg(myLan.factory_set).arg("AI " + myLan.set);
        break;
    case VFD_SET_PAGE:
        title = QString("%1 > %2").arg(myLan.factory_set).arg(myLan.vfd_name);
        break;
    default:
        break;
    }
    titleLabel->setText(title);
}

/*!
  * \brief 设备加密模块slt
  */
void factorySet::onEncryptBtnBtnClickedSlt()
{
    //    qDebug()<<"yes"<<flush;
    setEncryt dlg;
    int ret = dlg.exec();
    //     if (ret == QDialog::Accepted) {

    //     }
}

void factorySet::onVfdEnableChxBtnClicked()
{
    LOG_INFO_STM("vfd enable:" << m_pVFDEnableCbx->getChecked());
}

void factorySet::onVfdFrequencyEdtPressSlt()
{
    myInputPanel inputDlg(floatType, 0, 50, ConfigMgr::Instance().GetVfdInfo().frequency_);
    int ret = inputDlg.exec();
    if (ret == QDialog::Accepted)
    {
        float value = inputDlg.getValue();
        // 限制最小振动频率为35HZ
        value = (value < 35) ? 35 : value;
        QString str = QString("%1").arg(value);
        m_pVFDSetFreqLdt->setText(str);
    }
}

