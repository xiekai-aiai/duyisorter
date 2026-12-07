/*!
* \Copyright   Copyright (C) 2013 Hefei Duyi Optoelectronic Technology Inc.\n
*              All rights reserved.
* \file        statusinfopage.cpp
* \brief       系统状态信息界面源文件
*              子页面包括系统信息、报警信息、版本信息、远程控制、设置时间及版权信息。
* \date        2026.11.21
*/
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sys/time.h>
#include <time.h>
#include <QtNetwork>
#include <QSettings>
#include <QFile>
#include <QTextStream>
#include <QDir>
#include <QCoreApplication>
#include <QFontDatabase>
#include "statusinfopage.h"
#include "src/qdatabase.h"
#include "unilog.h"
#include "configmgr.h"
#include "cmdworker.h"
#include "cmdudpmanager.h"
#include "aihelper.h"
#include "common/mymessagebox.h"

/*!
 * \brief 中英文界面文案：简体/繁体中文用中文，其他语言用英文
 */
static QString uiText(int lang, const char* zh, const char* en)
{
    return ((lang == LANG_CHS) || (lang == LANG_CHT)) ? QString::fromUtf8(zh)
                                                     : QString::fromUtf8(en);
}

// 无线网卡名: xinxin 板卡 WiFi 实际枚举为 p2p0, yangchuang 板卡为 wlan0
// 由 DuySorter.pro 在 FACTORY=xinxin 时定义 BOARD_WIFI_IFACE_P2P0
#ifdef BOARD_WIFI_IFACE_P2P0
#define WIFI_IFACE_NAME "p2p0"
#else
#define WIFI_IFACE_NAME "wlan0"
#endif

StatusInfoPage::StatusInfoPage(QWidget* parent) :
    QWidget(parent)
{
    config = g_Config::getInstance();

    // 状态列表
    listWidget = new myListWidget();
    listWidget->setViewMode(QListView::IconMode);
    listWidget->setIconSize(QSize(ICON_WID, ICON_HEI));
    listWidget->setMovement(QListView::Static);
    listWidget->setFixedWidth(BTN_WIDTH);

    for (int i = 0; i < 10; i++)
    {
        statusListItem[i] = new myListWidgetItem(QString(""), QIcon(), QSize());
        statusListItem[i]->setSizeHint(QSize(100, 50));
        listWidget->addItem(statusListItem[i]);
    }

    // 默认选中第一列
    listWidget->setCurrentRow(0);
    stackedWidget = new QStackedWidget();

    // 一般状态页面
    pageGeneral = new QWidget();
    stackedWidget->addWidget(pageGeneral);
    CreateGeneralPage();

    // 数据中心页面
    pageStatistic = new QWidget();
    stackedWidget->addWidget(pageStatistic);

    // 报警设置页面
    pageAlarm = new QWidget();
    stackedWidget->addWidget(pageAlarm);
    CreateSetAlarmPage();

    // 系统时间页面
    pageSystemTime = new QWidget();
    stackedWidget->addWidget(pageSystemTime);
    CreateSystemTimePage();

    // 软件版本页面
    pageSoftwareVersion = new QWidget();
    stackedWidget->addWidget(pageSoftwareVersion);
    CreateSoftwareVersionPage();

    // 设置网络页面
    pageSetNetwork = new QWidget();
    stackedWidget->addWidget(pageSetNetwork);
    CreateSetNetworkPage();

    // 帮助文档页面
    pageHowTo = new QWidget();
    stackedWidget->addWidget(pageHowTo);
    CreateGetHowToWidget();

    // 系统信息页面
    pageInformation = new QWidget();
    stackedWidget->addWidget(pageInformation);
    CreateInfomationPage();

    // 一键自动校正页面
    pageAutoCalibrate = new QWidget();
    stackedWidget->addWidget(pageAutoCalibrate);
    CreateAutoCalibratePage();

    // 联系我们页面
    pageContactUs = new QWidget();
    stackedWidget->addWidget(pageContactUs);
    CreateConnectUsPage();

    leftBtn = new myPushButton(myLan.recheck, myIcon.Action_Refresh);
    /* 图标默认 40x40 与按钮同高，会盖住 9-slice 边框并挤压文字，缩到内容区内 */
    leftBtn->setIconSize(QSize(24, 24));
    leftBtn->hide();
    cancelBtn = new myPushButton(myLan.back, myIcon.Action_Back);
    /* 网口复位：串口1 逐个相机板下发 0x0112，放在返回按钮左侧 */
    resetBtn = new myPushButton(uiText(struCnfg.nLang, "复位", "RESET"), QIcon());

    /* 尺寸限制 */
    listWidget->setMaximumWidth(LCD_WIDTH / 5);
    listWidget->setMinimumWidth(LCD_WIDTH / 5);
    listWidget->setViewMode(QListView::IconMode);
    listWidget->setStyleSheet(
        "QListWidget { background-color: transparent; }"
        "QListWidget::item { color: white; }"
        "QListWidget::item:selected { color: white; }"
    );

    leftBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    cancelBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));
    resetBtn->setFixedSize(QSize(BTN_WIDTH, BTN_HEIGHT));

    /* 整体页面布局 */
    QHBoxLayout* backHBLayout = new QHBoxLayout();
    backHBLayout->addWidget(leftBtn);
    horizontalSpacer = new QSpacerItem(10, BTN_HEIGHT, QSizePolicy::Expanding, QSizePolicy::Fixed);
    backHBLayout->addItem(horizontalSpacer);
    backHBLayout->addWidget(resetBtn);
    backHBLayout->addWidget(cancelBtn);
    backHBLayout->setContentsMargins(0, 0, 0, 0);

    QVBoxLayout* statusInfoPageVBLayout = new QVBoxLayout();
    statusInfoPageVBLayout->addWidget(stackedWidget);
    statusInfoPageVBLayout->addLayout(backHBLayout);

    QHBoxLayout* statusInfoPageHBLayout = new QHBoxLayout(this);
    statusInfoPageHBLayout->addWidget(listWidget);
    statusInfoPageHBLayout->setSpacing(10);
    statusInfoPageHBLayout->addLayout(statusInfoPageVBLayout);
    setLayout(statusInfoPageHBLayout);

    // 槽函数
    connect(leftBtn, SIGNAL(pressed()), this, SLOT(onLeftBtnClickedSlt()));
    connect(cancelBtn, SIGNAL(pressed()), this, SLOT(onCancelBtnClickedSlt()));
    connect(resetBtn, SIGNAL(pressed()), this, SLOT(onResetBtnClickedSlt()));
    connect(listWidget, SIGNAL(currentRowChanged(int)), this, SLOT(onListWidgetRowChangedSlt(int)));

    timer = new QTimer(this);
    connect(timer, SIGNAL(timeout()), this, SLOT(TimeOutSlt()));

    // 启动时无线网卡刚被 mystart.sh 拉起，等几秒让网卡 ready 再自动连接
    QTimer::singleShot(5000, this, SLOT(autoConnectWifi()));
    m_wifiAutoRetryCount = 0;
    // 连接/挂起状态显式初始化（未初始化的 bool 会让连接状态判断随机）
    m_wifiConnecting = false;
    m_pendingSsid.clear();
    m_pendingPassword.clear();
    m_lastWifiIp.clear();
}

void StatusInfoPage::TimeOutSlt()
{
    updateGeneralPage();
    updateAiRunStatus();
    updateDateTime();
}

void StatusInfoPage::updateAiRunStatus()
{
    LOG_INFO_STM("update ai status, tab count:" << statusTabBar->count()
        << ", tab index:" << statusTabBar->currentIndex() << ", list:"
        << listWidget->currentRow());

    // 如果当前页面不是AI状态页面，则不处理
    if ((listWidget->currentRow() != 0) || (statusTabBar->currentIndex() != 1))
    {
        return;
    }

    /* 上一次查询还没结束（等待应答期间事件循环仍在跑，定时器会再次进来）：
       直接返回，避免多轮请求叠加把板卡压到超时 */
    if (m_aiQuerying)
    {
        return;
    }
    m_aiQuerying = true;

    QVector<AiStatusInfo> status_vec = GetAiStatus();

    /* 请求超时/解析失败的板卡不更新显示：沿用上一次的有效数值，避免误显示为 0 */
    for (int i = 0; i < status_vec.size(); i++)
    {
        if (status_vec.at(i).valid_ || (i >= m_aiStatusVec.size()))
        {
            continue;
        }
        status_vec[i] = m_aiStatusVec.at(i);
    }

    m_aiStatusVec = status_vec;
    refreshAiStatusLabels();

    m_aiQuerying = false;
}

/*!
 * \brief 按当前页刷新 AI 状态表（每页 6 通道，最多 12 通道）
 */
void StatusInfoPage::refreshAiStatusLabels()
{
    if (m_aiChHead[0] == NULL || m_aiPageLab == NULL)
    {
        return;
    }

    /* 通道总数：status_vec 每通道前后视各一条 */
    int col_num = m_aiStatusVec.size() / 2;
    if (col_num > 12)
    {
        col_num = 12;
    }

    m_aiChPages = qMax(1, (col_num + 5) / 6);
    if (m_aiPage > m_aiChPages - 1)
    {
        m_aiPage = m_aiChPages - 1;
    }
    if (m_aiPage < 0)
    {
        m_aiPage = 0;
    }

    for (int c = 0; c < 6; c++)
    {
        int ch = m_aiPage * 6 + c;
        bool has_data = (ch < col_num);

        /* 表头通道号与可用状态 */
        m_aiChHead[c]->setText(QString::number(ch + 1));
        m_aiChHead[c]->setStyleSheet(has_data ? "color:#DFF4FF;" : "color:#2C4756;");

        QStringList col_info;
        if (has_data)
        {
            col_info = GetAiStatusColInfo(m_aiStatusVec, ch);
        }

        for (int r = 0; r < aiStatusLabels.size(); r++)
        {
            myLabel* lbl = aiStatusLabels[r][c + 1];
            if (has_data)
            {
                /* col_info[0] 为通道号，指标从下标 1 开始 */
                lbl->setText(col_info.value(r + 1));
                lbl->setStyleSheet("color:#EAFBFF;");
            }
            else
            {
                /* 无数据的通道置灰显示 */
                lbl->setText("-");
                lbl->setStyleSheet("color:#2C4756;");
            }
        }
    }

    m_aiPageLab->setText(QString("%1 / %2").arg(m_aiPage + 1).arg(m_aiChPages));
    m_aiPrevBtn->setEnabled(m_aiPage > 0);
    m_aiNextBtn->setEnabled(m_aiPage < m_aiChPages - 1);
}

void StatusInfoPage::updateAll()
{
    updateListWidget();
    updateGeneralPage();
    updateAiRunStatus();
    updateSetAlarmPageSlt();
    versionUpdateCamera();
    versionUpdateCtrl();
    versionUpdateInterface();
    versionUpdateUSBFirmware();
    versionUpdateLightSrc();
    refreshVersionView();
    updateDateTime();
    updateSetNetworkPageSlt();
    setExpireTime();
    timer->start(1000);
}

void StatusInfoPage::updateListWidget()
{
    // 清空listWidget控件
    listWidget->clear();
    listIndex.clear();

    // 清空堆栈页面管理器
    stackedWidget->removeWidget(pageGeneral);
    stackedWidget->removeWidget(pageStatistic);
    stackedWidget->removeWidget(pageAlarm);
    stackedWidget->removeWidget(pageSystemTime);
    stackedWidget->removeWidget(pageSoftwareVersion);
    stackedWidget->removeWidget(pageSetNetwork);
    stackedWidget->removeWidget(pageInformation);
    stackedWidget->removeWidget(pageAutoCalibrate);
    stackedWidget->removeWidget(pageHowTo);
    stackedWidget->removeWidget(pageContactUs);
    stackedWidget->removeWidget(pageStatistic);

    // 根据机型及系统加密状态填充内容
    if (LCD_WIDTH == 640)
    {
        for (int i = 0; i < 10; i++)
        {
            statusListItem[i] = new myListWidgetItem(QString(""), QIcon(), QSize(100, 58));
        }
    }
    else
    {
        for (int i = 0; i < 10; i++)
        {
            statusListItem[i] = new myListWidgetItem(QString(""), QIcon(), QSize(BTN_WIDTH, ICON_HEI * 2));
        }
    }

    /* 系统信息页左侧导航图标：同一套矢量图导出的两态 PNG
       常态灰蓝(#9FC4D2)、选中/悬停青色(#45D2E4)，透明背景 */
    struct SystemIconMaker
    {
        static QIcon make(const QString& name)
        {
            QIcon icon;
            icon.addFile(QString(":/res/png/system_info/%1_normal.png").arg(name), QSize(), QIcon::Normal);
            icon.addFile(QString(":/res/png/system_info/%1_active.png").arg(name), QSize(), QIcon::Active);
            icon.addFile(QString(":/res/png/system_info/%1_active.png").arg(name), QSize(), QIcon::Selected);
            return icon;
        }
    };

    statusListItem[STATUS_INDEX_INFO]->setText(myLan.system_stat);
    statusListItem[STATUS_INDEX_INFO]->setIcon(SystemIconMaker::make("status"));
    statusListItem[STATUS_INDEX_STATISTIC]->setText(myLan.big_data);
    statusListItem[STATUS_INDEX_STATISTIC]->setIcon(myIcon.Message_Info);
    statusListItem[STATUS_INDEX_ALARM]->setText(myLan.alarm_set);;
    statusListItem[STATUS_INDEX_ALARM]->setIcon(SystemIconMaker::make("monitor"));
    statusListItem[STATUS_INDEX_TIME]->setText(myLan.system_time);
    statusListItem[STATUS_INDEX_TIME]->setIcon(SystemIconMaker::make("time"));
    statusListItem[STATUS_INDEX_VERSION]->setText(myLan.software_version);
    statusListItem[STATUS_INDEX_VERSION]->setIcon(SystemIconMaker::make("version"));
    statusListItem[STATUS_INDEX_NETWORK]->setText(myLan.network_config);
    statusListItem[STATUS_INDEX_NETWORK]->setIcon(SystemIconMaker::make("network"));
    statusListItem[STATUS_INDEX_HELP]->setText(myLan.howto);
    statusListItem[STATUS_INDEX_HELP]->setIcon(myIcon.Message_Help);
    statusListItem[STATUS_INDEX_COPYRIGHT]->setText(myLan.information);
    statusListItem[STATUS_INDEX_COPYRIGHT]->setIcon(myIcon.Message_Info);
    statusListItem[STATUS_INDEX_AUTO]->setText(myLan.auto_calibrate);
    statusListItem[STATUS_INDEX_AUTO]->setIcon(myIcon.Chart_Line);
    statusListItem[STATUS_INDEX_CONNECT]->setText(myLan.device_info);
    statusListItem[STATUS_INDEX_CONNECT]->setIcon(SystemIconMaker::make("device"));

    {
        listWidget->addItem(statusListItem[STATUS_INDEX_INFO]);
        listIndex.append(STATUS_INDEX_INFO);
        stackedWidget->addWidget(pageGeneral);
        listWidget->addItem(statusListItem[STATUS_INDEX_STATISTIC]);
        listIndex.append(STATUS_INDEX_STATISTIC);
        stackedWidget->addWidget(pageStatistic);//数据中心
        listWidget->addItem(statusListItem[STATUS_INDEX_ALARM]);
        listIndex.append(STATUS_INDEX_ALARM);
        stackedWidget->addWidget(pageAlarm);
        listWidget->addItem(statusListItem[STATUS_INDEX_VERSION]);
        listIndex.append(STATUS_INDEX_VERSION);
        stackedWidget->addWidget(pageSoftwareVersion);
        //        if (paramDelayCode.ena != 0xAA) {
        //            listWidget->addItem(statusListItem[STATUS_INDEX_TIME]);
        //            listIndex.append(STATUS_INDEX_TIME);
        //            stackedWidget->addWidget(pageSystemTime);
        //        }
        //        if (struGsh.nAuthenticationLevel != AUTHENTICATION_LEVEL_OPERATOR) {
        listWidget->addItem(statusListItem[STATUS_INDEX_TIME]);
        listIndex.append(STATUS_INDEX_TIME);
        stackedWidget->addWidget(pageSystemTime);
        //        }
        listWidget->addItem(statusListItem[STATUS_INDEX_NETWORK]);
        listIndex.append(STATUS_INDEX_NETWORK);
        stackedWidget->addWidget(pageSetNetwork);
        listWidget->addItem(statusListItem[STATUS_INDEX_HELP]);
        listIndex.append(STATUS_INDEX_HELP);
        stackedWidget->addWidget(pageHowTo);
        listWidget->addItem(statusListItem[STATUS_INDEX_COPYRIGHT]);
        listIndex.append(STATUS_INDEX_COPYRIGHT);
        stackedWidget->addWidget(pageInformation);
        listWidget->addItem(statusListItem[STATUS_INDEX_CONNECT]);
        listIndex.append(STATUS_INDEX_CONNECT);
        stackedWidget->addWidget(pageContactUs);
    }

    for (int i = 0; i < 10; i++)
    {
        statusListItem[i]->setHidden(true);
    }

    statusListItem[STATUS_INDEX_INFO]->setHidden(false);
    statusListItem[STATUS_INDEX_ALARM]->setHidden(false);

    statusListItem[STATUS_INDEX_VERSION]->setHidden(false);
    statusListItem[STATUS_INDEX_NETWORK]->setHidden(false);

    statusListItem[STATUS_INDEX_TIME]->setHidden(false);
    statusListItem[STATUS_INDEX_CONNECT]->setHidden(false);


    // 默认选中第一列
    listWidget->setCurrentRow(0);
}

void StatusInfoPage::setLeftBtnStatus()
{
    if (listWidget->currentRow() == -1)
        return;

    switch (listIndex[listWidget->currentRow()])
    {
    case STATUS_INDEX_INFO:
        if (statusTabBar->currentIndex() > STATISTIC_INDEX_STATUS
            && statusTabBar->currentIndex() < STATISTIC_INDEX_CONFIG)
        {
            leftBtn->show();
        }
        else
        {
            leftBtn->hide();
        }
        break;
    case STATUS_INDEX_VERSION:
        leftBtn->show();
        break;
    case STATUS_INDEX_AUTO:
        leftBtn->setText(myLan.auto_calibrate);
        leftBtn->show();
        break;
    case STATUS_INDEX_HELP:
        leftBtn->show();
        break;
    case STATUS_INDEX_NETWORK:
        leftBtn->hide();
        break;
    case STATUS_INDEX_CONNECT:
        leftBtn->hide();
        break;
    default:
        leftBtn->hide();
        break;
    }
}

/**
 *  返回主界面
 */
void StatusInfoPage::onCancelBtnClickedSlt()
{
    //    webview->stop();
    timer->stop();
    close();
    emit goToHomePageSig();
}

/**
 *  网口复位：串口1 逐个相机板下发 0x0112（参数 1=复位）
 */
void StatusInfoPage::onResetBtnClickedSlt()
{
    const int level = struGsh.nLevel;
    const int unit_total = struCnfg.struLevelInfo[level].nUnitLevelTotal;

    LOG_INFO_STM("send net reset cmd(0x" << QString::number(CMD_AI_NET_RESET, 16).toStdString()
        << ") to every camera board via com1, level:" << level << ", unit total:" << unit_total);

    /* 逐个相机板轮流下发：单元地址取 nUnitId[i]，arg5=1 表示执行复位 */
    for (int i = 0; i < unit_total; i++)
    {
        const int unit_addr = struCnfg.struLevelInfo[level].nUnitId[i];
        MySerial.com1Write(CMD_AI_NET_RESET, UNIT, level, unit_addr, 0, 0, 0, 0, 1, 1);
        myFlow.msleep(20);      // 板间留间隔，避免串口连续帧拥塞
    }

    myMessageBox msgBox(MSG_INFO,
        uiText(struCnfg.nLang, "网口复位指令已发送", "Net reset command sent"), this);
    msgBox.exec();
}

/*!
 * \brief StatusInfoPage::onListWidgetRowChangedSlt
 * \param nIndex
 */
void StatusInfoPage::onListWidgetRowChangedSlt(int nIndex)
{
    //! 设置左侧按钮状态
    setLeftBtnStatus();

    //! 切换页面
    stackedWidget->setCurrentIndex(nIndex);

    /* 版本查询页：每次进入都重新检测全部板卡，不沿用上一次的状态 */
    if ((nIndex >= 0) && (nIndex < listIndex.size())
        && (listIndex[nIndex] == STATUS_INDEX_VERSION))
    {
        refreshVersionDetection();
    }
}

void StatusInfoPage::onStatusTabChanged(int index)
{
    LOG_INFO_STM("status info page idx:" << index << ", myTab count:" << statusTabBar->count()
        << ", now idx:" << statusTabBar->currentIndex());
    generalInfoGroup->hide();
    aiInfoGroup->hide();
    cameraRefBox->hide();
    timeStatisticGroup->hide();
    statisticEnable->hide();
    serverGroup->hide();
    leftBtn->hide();

    switch (index)
    {
    case STATISTIC_INDEX_STATUS:
        generalInfoGroup->show();
        break;
    case STATISTIC_INDEX_LOG:  // 现在修改为AI检测状态 
        aiInfoGroup->show();
        break;
    case STATISTIC_INDEX_BACKGROUND:
        //        webview->show();
        leftBtn->show();
        break;
    case STATISTIC_INDEX_IDENTIFY:
        //        webview->show();
        leftBtn->show();
        break;
    case STATISTIC_INDEX_HISTOGRAM:
        //        webview->show();
        leftBtn->show();
        break;
    case STATISTIC_INDEX_EJECT_TIMES:
        //        webview->show();
        leftBtn->show();
        break;
    case STATISTIC_INDEX_CONFIG:
        statisticEnable->show();
        timeStatisticGroup->show();
        serverGroup->show();
        break;
    default:
        break;
    }
    if ((index >= 2) && (index != statusTabBar->count() - 1))
    {
        infoWidget->setLabelText(myLan.msg_applying);
        infoWidget->delayShow();
        updateStatisticPage(index);
        infoWidget->hide();
    }
}

void StatusInfoPage::onCameraHRefChangedSlt(int num)
{
    int tmp = struCnfp.nCameraRef;

    if (tmp % 2 == 1)
    {
        tmp -= 1;
    }

    struCnfp.nCameraRef = tmp + ((num - 1) % 2);

    LOG_INFO_STM("ref:" << struCnfp.nCameraRef);
}

void StatusInfoPage::onCameraVRefChangedSlt(int num)
{
    struCnfp.nCameraRef = (num - 1) * 2;
    LOG_TRACE_STM("ref:" << struCnfp.nCameraRef);
}

void StatusInfoPage::onTimeHistogramStaisticLineEditPressed()
{
    myInputPanel* inputDlg = new myInputPanel(intType, 1, 180, struCnfp.nHistogramQueryTime);

    inputDlg->setTitle(timeHistogramStaisticLineEdit->text());

    if (inputDlg->exec() == QDialog::Accepted)
    {
        timeHistogramStaisticLineEdit->setText(inputDlg->getText());
        struCnfp.nHistogramQueryTime = inputDlg->getText().toInt();
    }
}

void StatusInfoPage::ontimeMaterialStaisticLineEditPressed()
{
    myInputPanel* inputDlg = new myInputPanel(intType, 1, 180, struCnfp.nMaterialQueryInterval);

    inputDlg->setTitle(timeMaterialStaisticLineEdit->text());

    if (inputDlg->exec() == QDialog::Accepted)
    {
        timeMaterialStaisticLineEdit->setText(inputDlg->getText());
        struCnfp.nMaterialQueryInterval = inputDlg->getText().toInt();
    }
}

void StatusInfoPage::onServerLineEditPressed()
{
    QString server;
    myInputMethod inputDlg(myLan.server, myString.sServer);
    if (inputDlg.exec() == QDialog::Accepted)
    {
        // get input value
        server = inputDlg.getText();
        serverLineEdit->setText(server);

        // save to global param
        myString.sServer = server;
        // save to config file
        myFlow.saveServerSetting();
    }
}

void StatusInfoPage::onLeftBtnClickedSlt()
{
    if (listWidget->currentRow() == -1)
        return;

    switch (listIndex[listWidget->currentRow()])
    {
    case STATUS_INDEX_INFO:
        updateStatisticPage(statusTabBar->currentIndex());
        break;
    case STATUS_INDEX_VERSION:
        refreshVersionDetection();
        break;
    case STATUS_INDEX_AUTO:
        autoCalibrateSignal();
        break;
    case STATUS_INDEX_COPYRIGHT:
        getHowToHelp();
        break;
    case STATUS_INDEX_NETWORK:
        break;
    case STATUS_INDEX_HELP:
        reloadHowTo();
        break;
    default:
        break;
    }
}

/*!
 * \brief 版本查询：重新检测相机 / 接口 / 控制板 / 恒流源 / AI 板并刷新显示
 *        进入版本页和点击“重新检测”都会走这里，不沿用历史检测状态
 */
void StatusInfoPage::refreshVersionDetection()
{
    infoWidget->setLabelText(myLan.msg_require_version);
    infoWidget->delayShow();

    myFlow.initCommunication();       // 相机板、接口板、控制板、恒流源、USB 固件
    myFlow.initAiCommunication();     // AI 板卡版本

    infoWidget->delayHide();
    emit updateVersionSig();
}

/**********************************************************************************/
/**
 *  创建一般状态页面
 */
void StatusInfoPage::CreateGeneralPage()
{
    QString str = "";

    //! 本次运行时间
    thisRunLabel = new myLabel(str);
    thisRunLabel->setMaximumHeight(30);

    //! 累计运行时间
    totalRunLabel = new myLabel(str);
    totalRunLabel->setMaximumHeight(30);

    //! 本次加工时间
    thisFeedRunLabel = new myLabel(str);
    thisFeedRunLabel->setMaximumHeight(30);

    //! 累计加工时间
    totalFeedRunLabel = new myLabel(str);
    totalFeedRunLabel->setMaximumHeight(30);

    //! 本次下料气压报警次数
    m_thisPressureAlarmLabel = new myLabel(str);
    m_thisPressureAlarmLabel->setMaximumHeight(30);

    //! 累计气压报警次数
    m_totalPressAlarmLabel = new myLabel(str);
    m_totalPressAlarmLabel->setMaximumHeight(30);

    //! 供料状态
    feedLabel = new myLabel(str);
    feedLabel->setMaximumHeight(30);

    //! 喷阀状态
    ejectLabel = new myLabel(str);
    ejectLabel->setMaximumHeight(30);

    //! 气压报警
    pressLabel = new myLabel(str);
    pressLabel->setMaximumHeight(30);

    //! 风机报警
    blowerLabel = new myLabel(str);
    blowerLabel->setMaximumHeight(30);

    //! 灯报警
    lampLabel = new myLabel(str);
    lampLabel->setMaximumHeight(30);

    //! 皮带状态
    beltStatus[0] = new myLabel(str);
    beltStatus[0]->setMaximumHeight(30);

    beltStatus[1] = new myLabel(str);
    beltStatus[1]->setMaximumHeight(30);

    //! 料位报警
    m_feedAlarmLabel = new myLabel(str);
    m_feedAlarmLabel->setMaximumHeight(30);

    //! 通信报警
    m_commAlarmLabel = new myLabel(str);
    m_commAlarmLabel->setMaximumHeight(30);

    //! 温度监控
    m_temperatureLabel = new myLabel(str);
    m_temperatureLabel->setMaximumHeight(30);

    //! 从设备通信报警
    m_slaveCommAlarmLabel = new myLabel(str);
    m_slaveCommAlarmLabel->setMaximumHeight(30);

    // 检测状态：科技感卡片布局（Runtime / Pressure Alarm / Machine Status）
    const QString genCardStyle = QStringLiteral(
        "QWidget#genCard {"
        "  border:1px solid rgba(79,209,232,56); border-radius:10px;"
        "  background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "    stop:0 rgba(10,30,46,150), stop:1 rgba(6,18,30,205));"
        "}");
    const QString genBoxStyle = QStringLiteral(
        "QWidget#genBox {"
        "  border:1px solid rgba(79,209,232,31); border-radius:8px;"
        "  background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "    stop:0 rgba(12,34,50,140), stop:1 rgba(7,20,32,190));"
        "}");

    QFont genTitleFont = config->getFont();
    genTitleFont.setPixelSize(21);
    QFont genSubFont = config->getFont();
    genSubFont.setPixelSize(10);
    genSubFont.setLetterSpacing(QFont::AbsoluteSpacing, 2);
    QFont genKeyFont = config->getFont();
    genKeyFont.setPixelSize(12);
    genKeyFont.setLetterSpacing(QFont::AbsoluteSpacing, 2);
    QFont genCapFont = config->getFont();
    genCapFont.setPixelSize(13);
    QFont genMetricFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    genMetricFont.setPixelSize(28);
    QFont genCounterFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    genCounterFont.setPixelSize(34);
    QFont genChipFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    genChipFont.setPixelSize(15);
    QFont genTileKeyFont = config->getFont();
    genTileKeyFont.setPixelSize(14);
    QFont genTileValFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    genTileValFont.setPixelSize(20);

    generalInfoGroup = new myGroupBox(QString(""), pageGeneral);
    generalInfoGroup->setStyleSheet(
        "QGroupBox { border:none; background:transparent; margin:0px; padding:0px; }");
    generalVBLayout = new QVBoxLayout(generalInfoGroup);
    generalVBLayout->setContentsMargins(0, 0, 0, 0);
    generalVBLayout->setSpacing(12);

    /* 卡片：标题 + 副标题，内容布局通过 outLay 返回 */
    auto makeCard = [&](const QString& title, const QString& sub, QVBoxLayout** outLay) -> QWidget* {
        QWidget* card = new QWidget(generalInfoGroup);
        card->setObjectName("genCard");
        card->setAttribute(Qt::WA_StyledBackground, true);
        card->setStyleSheet(genCardStyle);

        QVBoxLayout* cardLay = new QVBoxLayout(card);
        cardLay->setContentsMargins(14, 8, 14, 10);
        cardLay->setSpacing(6);

        QHBoxLayout* titleLay = new QHBoxLayout;
        titleLay->setContentsMargins(0, 0, 0, 0);
        titleLay->setSpacing(10);

        QLabel* titleLab = new QLabel(title, card);
        titleLab->setFont(genTitleFont);
        titleLab->setStyleSheet("color:#DFF4FF; background:transparent; border:none;");

        QLabel* subLab = new QLabel(sub, card);
        subLab->setFont(genSubFont);
        subLab->setStyleSheet("color:#5F8EA3; background:transparent; border:none;");

        titleLay->addWidget(titleLab);
        titleLay->addWidget(subLab);
        titleLay->addStretch();
        cardLay->addLayout(titleLay);

        *outLay = cardLay;
        return card;
    };

    /* 第一行：运行时间 + 气压报警 */
    QHBoxLayout* genRow1 = new QHBoxLayout;
    genRow1->setContentsMargins(0, 0, 0, 0);
    genRow1->setSpacing(12);

    QVBoxLayout* rtLay = NULL;
    QWidget* rtCard = makeCard(uiText(struCnfg.nLang, "运行时间", "Runtime"),
                               uiText(struCnfg.nLang, "累计计时", "MACHINE TIMERS"), &rtLay);

    auto makeMetric = [&](const QString& key, myLabel* valLab) -> QWidget* {
        QWidget* box = new QWidget(rtCard);
        box->setObjectName("genBox");
        box->setAttribute(Qt::WA_StyledBackground, true);
        box->setStyleSheet(genBoxStyle);

        QVBoxLayout* lay = new QVBoxLayout(box);
        lay->setContentsMargins(12, 6, 12, 6);
        lay->setSpacing(2);

        QLabel* keyLab = new QLabel(key, box);
        keyLab->setFont(genKeyFont);
        keyLab->setStyleSheet("color:#6FA0B8; background:transparent; border:none;");

        valLab->setParent(box);
        valLab->setMaximumHeight(100);
        valLab->setFont(genMetricFont);
        valLab->setStyleSheet("color:#EAFBFF; background:transparent; border:none;");

        lay->addWidget(keyLab);
        lay->addWidget(valLab);
        return box;
    };

    QGridLayout* rtGrid = new QGridLayout;
    rtGrid->setContentsMargins(0, 0, 0, 0);
    rtGrid->setSpacing(10);
    rtGrid->addWidget(makeMetric(myLan.this_run, thisRunLabel), 0, 0);
    rtGrid->addWidget(makeMetric(myLan.total_run, totalRunLabel), 0, 1);
    rtGrid->addWidget(makeMetric(myLan.this_feed_run, thisFeedRunLabel), 1, 0);
    rtGrid->addWidget(makeMetric(myLan.total_feed_run, totalFeedRunLabel), 1, 1);
    rtLay->addLayout(rtGrid, 1);

    QVBoxLayout* pLay = NULL;
    QWidget* pCard = makeCard(myLan.pressure_alarm,
                              uiText(struCnfg.nLang, "报警计数", "COUNTERS"), &pLay);
    pCard->setFixedWidth(300);

    auto makeCounter = [&](myLabel* valLab, const QString& cap) -> QWidget* {
        QWidget* box = new QWidget(pCard);
        QHBoxLayout* lay = new QHBoxLayout(box);
        lay->setContentsMargins(0, 0, 0, 0);
        lay->setSpacing(12);

        valLab->setParent(box);
        valLab->setMaximumHeight(60);
        valLab->setFont(genCounterFont);
        valLab->setStyleSheet("color:#EAFBFF; background:transparent; border:none;");

        QLabel* capLab = new QLabel(cap, box);
        capLab->setFont(genCapFont);
        capLab->setStyleSheet("color:#9FC6D8; background:transparent; border:none;");

        lay->addWidget(valLab);
        lay->addWidget(capLab, 0, Qt::AlignBottom);
        lay->addStretch();
        return box;
    };
    pLay->addWidget(makeCounter(m_thisPressureAlarmLabel, myLan.this_pressure_alarm_times));
    pLay->addWidget(makeCounter(m_totalPressAlarmLabel, myLan.total_pressure_alarm));

    QWidget* genDivider = new QWidget(pCard);
    genDivider->setFixedHeight(1);
    genDivider->setAttribute(Qt::WA_StyledBackground, true);
    genDivider->setStyleSheet("background:qlineargradient(x1:0,y1:0,x2:1,y2:0,"
                              "stop:0 rgba(79,209,232,90), stop:1 rgba(79,209,232,10));"
                              "border:none;");
    pLay->addWidget(genDivider);

    /* 报警状态行：气压 / 风机 / 灯 */
    auto makeAlarmRow = [&](const QString& key, myLabel* chipLab, QWidget** rowOut) -> QWidget* {
        QWidget* row = new QWidget(pCard);
        QHBoxLayout* lay = new QHBoxLayout(row);
        lay->setContentsMargins(0, 0, 0, 0);
        lay->setSpacing(8);

        QLabel* keyLab = new QLabel(key, row);
        keyLab->setFont(genKeyFont);
        keyLab->setStyleSheet("color:#6FA0B8; background:transparent; border:none;");

        chipLab->setParent(row);
        chipLab->setFont(genChipFont);
        chipLab->setAlignment(Qt::AlignCenter);
        chipLab->setFixedHeight(30);
        chipLab->setMaximumHeight(30);
        chipLab->setMinimumWidth(120);

        lay->addWidget(keyLab);
        lay->addStretch();
        lay->addWidget(chipLab);

        *rowOut = row;
        return row;
    };
    pLay->addWidget(makeAlarmRow(myLan.pressure_alarm, pressLabel, &m_pressRow));
    pLay->addWidget(makeAlarmRow(myLan.blower_alarm, blowerLabel, &m_blowerRow));
    pLay->addWidget(makeAlarmRow(myLan.lamp_alarm, lampLabel, &m_lampRow));
    pLay->addStretch();

    genRow1->addWidget(rtCard, 1);
    genRow1->addWidget(pCard, 0);
    generalVBLayout->addLayout(genRow1);

    /* 第二行：机器状态 4x2 */
    QVBoxLayout* stLay = NULL;
    QWidget* stCard = makeCard(uiText(struCnfg.nLang, "设备状态", "Machine Status"),
                               uiText(struCnfg.nLang, "实时", "LIVE"), &stLay);

    auto makeTile = [&](const QString& key, myLabel* valLab) -> QWidget* {
        QWidget* tile = new QWidget(stCard);
        tile->setObjectName("genBox");
        tile->setAttribute(Qt::WA_StyledBackground, true);
        tile->setStyleSheet(genBoxStyle);

        QVBoxLayout* lay = new QVBoxLayout(tile);
        lay->setContentsMargins(12, 8, 12, 8);
        lay->setSpacing(6);

        QLabel* keyLab = new QLabel(key, tile);
        keyLab->setFont(genTileKeyFont);
        keyLab->setStyleSheet("color:#9FC6D8; background:transparent; border:none;");

        valLab->setParent(tile);
        valLab->setMaximumHeight(40);
        valLab->setFont(genTileValFont);
        valLab->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        valLab->setStyleSheet("color:#5F8EA3; background:transparent; border:none;");

        lay->addWidget(keyLab);
        lay->addWidget(valLab);
        return tile;
    };

    QGridLayout* stGrid = new QGridLayout;
    stGrid->setContentsMargins(0, 0, 0, 0);
    stGrid->setHorizontalSpacing(10);
    stGrid->setVerticalSpacing(10);
    stGrid->addWidget(makeTile(myLan.feed_stat, feedLabel), 0, 0);
    stGrid->addWidget(makeTile(myLan.eject_stat, ejectLabel), 0, 1);
    stGrid->addWidget(makeTile(myLan.belt_1_status, beltStatus[0]), 0, 2);
    stGrid->addWidget(makeTile(myLan.belt_2_status, beltStatus[1]), 0, 3);
    stGrid->addWidget(makeTile(myLan.level_stat, m_feedAlarmLabel), 1, 0);
    stGrid->addWidget(makeTile(myLan.communication_alarm, m_commAlarmLabel), 1, 1);
    stGrid->addWidget(makeTile(myLan.temperature, m_temperatureLabel), 1, 2);
    stGrid->addWidget(makeTile(uiText(struCnfg.nLang, "从站通信", "Slave Comm"),
                               m_slaveCommAlarmLabel), 1, 3);

    for (int t = 0; t < 4; t++)
    {
        stGrid->setColumnStretch(t, 1);
    }
    stLay->addLayout(stGrid, 1);
    generalVBLayout->addWidget(stCard, 1);

    // AI状态
    const QStringList ROW_LABELS = {
        myLan.ai_front_discard_num,
        myLan.ai_rear_discard_num,
        myLan.ai_front_infer_cost,
        myLan.ai_rear_infer_cost,
        myLan.ai_front_delay_num,
        myLan.ai_rear_delay_num
    };


    aiInfoGroup = new myGroupBox(myLan.ai_status_info);
    aiInfoGroup->setObjectName("aiGroup");
    /* 科技感外框：深色渐变 + 青色细边 */
    aiInfoGroup->setStyleSheet(QStringLiteral(
        "QGroupBox#aiGroup {"
        "  border:1px solid rgba(79,209,232,56); border-radius:10px;"
        "  margin-top:18px; padding-top:8px;"
        "  background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "    stop:0 rgba(10,30,46,184), stop:1 rgba(6,18,30,217));"
        "}"
        "QGroupBox#aiGroup::title {"
        "  subcontrol-origin: margin; subcontrol-position: top left;"
        "  left:14px; padding:0 6px; color:#DFF4FF; font-size:22px;"
        "}"
        "QLabel#aiHeader {"
        "  color:#A8D6E8; font-size:13px; letter-spacing:3px; padding-bottom:4px;"
        "  background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "    stop:0 rgba(24,72,98,140), stop:1 rgba(12,38,56,90));"
        "  border-bottom:1px solid rgba(79,209,232,90);"
        "}"
        "QLabel#aiChHead {"
        "  color:#DFF4FF; font-size:17px;"
        "  background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "    stop:0 rgba(24,72,98,140), stop:1 rgba(12,38,56,90));"
        "  border-bottom:1px solid rgba(79,209,232,90);"
        "  border-left:1px solid rgba(79,209,232,26);"
        "}"
        "QLabel#aiLabel {"
        "  color:#CFE6F2; font-size:18px;"
        "  border-bottom:1px solid rgba(79,209,232,16);"
        "}"
        "QLabel#aiVal {"
        "  color:#EAFBFF; font-size:22px;"
        "  border-left:1px solid rgba(79,209,232,20);"
        "  border-bottom:1px solid rgba(79,209,232,16);"
        "}"));

    QVBoxLayout* aiGroupVLayout = new QVBoxLayout(aiInfoGroup);
    aiGroupVLayout->setContentsMargins(10, 4, 10, 8);
    aiGroupVLayout->setSpacing(4);

    /* 翻页：< 1 / 2 > */
    const QString aiPageBtnStyle = QStringLiteral(
        "QPushButton { border:1px solid rgba(79,209,232,120); border-radius:5px;"
        "  color:#CFE8F6; background:rgba(12,32,48,180); font-size:16px; }"
        "QPushButton:pressed { background:rgba(79,209,232,60); color:#FFFFFF; }"
        "QPushButton:disabled { color:#3A5A6A; border-color:rgba(79,209,232,40); }");

    /* 触摸屏 kiosk 下不设置 PointingHandCursor：
       板卡光标主题缺该形状时，X11 会回退成默认的黑色 X 光标，
       点按翻页按钮就会冒出一个黑 X，看起来像控件画错 */
    m_aiPrevBtn = new QPushButton("<", aiInfoGroup);
    m_aiPrevBtn->setFixedSize(40, 30);
    m_aiPrevBtn->setFocusPolicy(Qt::NoFocus);
#if defined(__aarch64__) || defined(__arm__)
    m_aiPrevBtn->setCursor(Qt::BlankCursor);
#else
    m_aiPrevBtn->setCursor(Qt::PointingHandCursor);
#endif
    m_aiPrevBtn->setStyleSheet(aiPageBtnStyle);

    m_aiPageLab = new QLabel(QString("1 / 1"), aiInfoGroup);
    m_aiPageLab->setFixedWidth(64);
    m_aiPageLab->setAlignment(Qt::AlignCenter);
    m_aiPageLab->setStyleSheet("color:#9FC6D8; background:transparent; font-size:15px;");

    m_aiNextBtn = new QPushButton(">", aiInfoGroup);
    m_aiNextBtn->setFixedSize(40, 30);
    m_aiNextBtn->setFocusPolicy(Qt::NoFocus);
#if defined(__aarch64__) || defined(__arm__)
    m_aiNextBtn->setCursor(Qt::BlankCursor);
#else
    m_aiNextBtn->setCursor(Qt::PointingHandCursor);
#endif
    m_aiNextBtn->setStyleSheet(aiPageBtnStyle);

    QHBoxLayout* aiPagerLayout = new QHBoxLayout;
    aiPagerLayout->setContentsMargins(0, 0, 0, 0);
    aiPagerLayout->addStretch();
    aiPagerLayout->addWidget(m_aiPrevBtn);
    aiPagerLayout->addWidget(m_aiPageLab);
    aiPagerLayout->addWidget(m_aiNextBtn);
    aiGroupVLayout->addLayout(aiPagerLayout);

    aiGridLayout = new QGridLayout;
    aiGridLayout->setContentsMargins(0, 0, 0, 0);
    aiGridLayout->setHorizontalSpacing(8);
    aiGridLayout->setVerticalSpacing(6);
    aiGroupVLayout->addLayout(aiGridLayout);

    //! 字号放大：指标 18px，数值 22px 等宽（每页 6 通道，空间充足）
    QFont ai_label_font = g_Config::getInstance()->getFont();
    ai_label_font.setPixelSize(18);
    QFont ai_value_font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    ai_value_font.setPixelSize(22);

    /* 表头：Chute + 6 个通道号 */
    myLabel* chLbl = new myLabel(myLan.chute);
    chLbl->setObjectName("aiHeader");
    chLbl->setFont(ai_label_font);
    chLbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    chLbl->setMinimumWidth(150);
    aiGridLayout->addWidget(chLbl, 0, 0);

    for (int c = 0; c < 6; c++)
    {
        m_aiChHead[c] = new myLabel(QString::number(c + 1));
        m_aiChHead[c]->setObjectName("aiChHead");
        m_aiChHead[c]->setFont(ai_label_font);
        m_aiChHead[c]->setAlignment(Qt::AlignCenter);
        m_aiChHead[c]->setMinimumWidth(60);
        aiGridLayout->addWidget(m_aiChHead[c], 0, c + 1);
    }

    /* 6 项指标行 */
    aiStatusLabels.resize(ROW_LABELS.size());
    for (int r = 0; r < ROW_LABELS.size(); ++r)
    {
        myLabel* lbl = new myLabel(ROW_LABELS[r]);
        lbl->setObjectName("aiLabel");
        lbl->setFont(ai_label_font);
        lbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        lbl->setMinimumWidth(150);
        aiGridLayout->addWidget(lbl, r + 1, 0);
        aiStatusLabels[r].append(lbl);

        for (int c = 0; c < 6; c++)
        {
            myLabel* val = new myLabel(QString("-"));
            val->setObjectName("aiVal");
            val->setFont(ai_value_font);
            val->setAlignment(Qt::AlignCenter);
            val->setMinimumWidth(60);
            aiGridLayout->addWidget(val, r + 1, c + 1);
            aiStatusLabels[r].append(val);
        }
    }

    aiGridLayout->setColumnStretch(0, 0);
    //! 数值列等分剩余宽度
    for (int c = 1; c <= 6; c++)
    {
        aiGridLayout->setColumnStretch(c, 1);
    }

    connect(m_aiPrevBtn, &QPushButton::clicked, this, [this]() {
        if (m_aiPage > 0)
        {
            m_aiPage--;
            refreshAiStatusLabels();
        }
    });
    connect(m_aiNextBtn, &QPushButton::clicked, this, [this]() {
        if (m_aiPage < m_aiChPages - 1)
        {
            m_aiPage++;
            refreshAiStatusLabels();
        }
    });

    refreshAiStatusLabels();


    /* 构建参考相机的布局 */
    statisticEnable = new MyCheckBox(myLan.value_added, struCnfg.nStatisticEnable);
    statisticEnable->setMaximumWidth(BTN_WIDTH * 2);

    cameraVRef = new myValueBar(1, 10, 1, 5, 1);  // 相机行
    cameraHRef = new myValueBar(1, 4, 1, 2, 1);   // 相机列

    cameraVRef->hideFastChangeBtns();
    cameraVRef->setValue(struCnfp.nCameraRef / 2 + 1);
    cameraHRef->hide();

    cameraRefBox = new myGroupBox(myLan.chute);
    QHBoxLayout* cameraVRefHLayout = new QHBoxLayout(cameraRefBox);
    cameraVRefHLayout->addWidget(cameraVRef);

    myLabel* timeMaterialStaisticLabel = new myLabel(myLan.identify + "(s)");
    myLabel* timeHistogramStaisticLabel = new myLabel(myLan.material + "(s)");
    timeMaterialStaisticLabel->setFont(g_Config::getInstance()->getFont());
    timeHistogramStaisticLabel->setFont(g_Config::getInstance()->getFont());
    timeMaterialStaisticLineEdit = new myLineEdit(QString("%1").arg(struCnfp.nMaterialQueryInterval));
    timeHistogramStaisticLineEdit = new myLineEdit(QString("%1").arg(struCnfp.nHistogramQueryTime));

    timeStatisticGroup = new myGroupBox(myLan.time_statistic);
    QGridLayout* timeStatisticLayout = new QGridLayout(timeStatisticGroup);
    timeStatisticLayout->addWidget(timeMaterialStaisticLabel, 0, 0);
    timeStatisticLayout->addWidget(timeMaterialStaisticLineEdit, 0, 1);
    timeStatisticLayout->addWidget(timeHistogramStaisticLabel, 1, 0);
    timeStatisticLayout->addWidget(timeHistogramStaisticLineEdit, 1, 1);

    myLabel* serverLabel = new myLabel(myLan.server);
    serverLineEdit = new myLineEdit(myString.sServer);
    serverGroup = new myGroupBox(myLan.server);
    QHBoxLayout* serverLayout = new QHBoxLayout(serverGroup);
    serverLayout->addWidget(serverLabel);
    serverLayout->addWidget(serverLineEdit);

    statusTabBar = new MyTabBar();
    /* 科技风线框页签：常态暗色线框 / 悬停实心高亮 / 选中亮青描边（同“一次前视”按钮） */
    statusTabBar->setStyleSheet(QStringLiteral(
        "QTabBar { background: transparent; }"
        "QTabBar::tab {"
        "  min-height: %1; min-width: 100;"
        "  border-width: 8px 14px 8px 14px; border-style: solid; border-color: transparent;"
        "  border-image: url(:/res/png2/sidelist/btn_line_normal.png) 8 14 8 14 stretch stretch;"
        "  color: #9FD0E0; margin-right: 8px;"
        "}"
        "QTabBar::tab:hover {"
        "  border-width: 8px 16px 8px 16px; border-style: solid; border-color: transparent;"
        "  border-image: url(:/res/png2/button/btn_pressed.png) 8 16 8 16 stretch stretch;"
        "  color: #FFFFFF;"
        "}"
        "QTabBar::tab:selected {"
        "  border-image: url(:/res/png2/sidelist/btn_line_active.png) 8 14 8 14 stretch stretch;"
        "  color: #FFFFFF;"
        "}").arg(LCD_HEIGHT == 768 ? 50 : 35));
    statusTabBar->setDrawBase(false);
    statusTabBar->addTab(myLan.state);
    statusTabBar->addTab(myLan.ai_det_status);

    LOG_TRACE_STM("myLan.state:" << myLan.state.toStdString() << ",myLan.state_info:" << myLan.state_info.toStdString());

    QVBoxLayout* statusVBLayout = new QVBoxLayout(pageGeneral);
    statusVBLayout->addWidget(statusTabBar);
    statusVBLayout->addWidget(generalInfoGroup);
    statusVBLayout->addWidget(aiInfoGroup);
    statusVBLayout->addWidget(statisticEnable);
    statusVBLayout->addWidget(cameraRefBox);
    statusVBLayout->addWidget(timeStatisticGroup);
    statusVBLayout->addWidget(serverGroup);

    statisticEnable->hide();
    cameraRefBox->hide();
    timeStatisticGroup->hide();
    serverGroup->hide();
    aiInfoGroup->hide();

    connect(cameraHRef, SIGNAL(valueChanged(int)), this, SLOT(onCameraHRefChangedSlt(int)));
    connect(cameraVRef, SIGNAL(valueChanged(int)), this, SLOT(onCameraVRefChangedSlt(int)));
    connect(statusTabBar, SIGNAL(currentChanged(int)), this, SLOT(onStatusTabChanged(int)));
    connect(timeHistogramStaisticLineEdit, SIGNAL(pressed()), this, SLOT(onTimeHistogramStaisticLineEditPressed()));
    connect(timeMaterialStaisticLineEdit, SIGNAL(pressed()), this, SLOT(ontimeMaterialStaisticLineEditPressed()));
    connect(serverLineEdit, SIGNAL(pressed()), this, SLOT(onServerLineEditPressed()));
    connect(statisticEnable, SIGNAL(pressed()), this, SLOT(onStatisticEnablePressedSlt()));
}

void StatusInfoPage::updateGeneralPage()
{
    QString str;

    /* 状态文字颜色：正常 / 异常 / 运行 / 停止 */
    const QString genOkStyle = "color:#5FE3C0; background:transparent; border:none;";
    const QString genBadStyle = "color:#FF6B6B; background:transparent; border:none;";
    const QString genWarnStyle = "color:#FFB86B; background:transparent; border:none;";
    const QString genOffStyle = "color:#5F8EA3; background:transparent; border:none;";

    /* 报警胶囊样式 */
    const QString genChipOk = "color:#DFFFF7; background:rgba(95,227,192,18);"
                              "border:1px solid rgba(95,227,192,115); border-radius:6px;";
    const QString genChipBad = "color:#FFB3B3; background:rgba(255,107,107,18);"
                               "border:1px solid rgba(255,107,107,115); border-radius:6px;";

    /* 本次/累计运行时间（时:分:秒） */
    thisRunLabel->setText(QString("%1:%2:%3")
        .arg(struGsh.nCounter / 3600, 2, 10, QChar('0'))
        .arg((struGsh.nCounter % 3600) / 60, 2, 10, QChar('0'))
        .arg(struGsh.nCounter % 60, 2, 10, QChar('0')));
    totalRunLabel->setText(QString("%1:%2:%3")
        .arg(struCnfg.nCounter / 3600, 2, 10, QChar('0'))
        .arg((struCnfg.nCounter % 3600) / 60, 2, 10, QChar('0'))
        .arg(struCnfg.nCounter % 60, 2, 10, QChar('0')));

    /* 本次/累计加工时间 */
    thisFeedRunLabel->setText(QString("%1:%2:%3")
        .arg(struGsh.nFeedCounter / 3600, 2, 10, QChar('0'))
        .arg((struGsh.nFeedCounter % 3600) / 60, 2, 10, QChar('0'))
        .arg(struGsh.nFeedCounter % 60, 2, 10, QChar('0')));
    totalFeedRunLabel->setText(QString("%1:%2:%3")
        .arg(struCnfg.nFeedCounter / 3600, 2, 10, QChar('0'))
        .arg((struCnfg.nFeedCounter % 3600) / 60, 2, 10, QChar('0'))
        .arg(struCnfg.nFeedCounter % 60, 2, 10, QChar('0')));

    /* 气压报警次数 */
    m_thisPressureAlarmLabel->setText(QString::number(struGsh.nTotalAlarmPreTimes));
    m_thisPressureAlarmLabel->setStyleSheet(struGsh.nTotalAlarmPreTimes > 0 ? genWarnStyle : genOkStyle);

    m_totalPressAlarmLabel->setText(QString::number(struCnfg.nPressureAlarmCount));
    m_totalPressAlarmLabel->setStyleSheet(struCnfg.nPressureAlarmCount > 0 ? genWarnStyle : genOkStyle);

    /* 供料状态 */
    feedLabel->setText(struGsh.bStatFeed ? myLan.on : myLan.off);
    feedLabel->setStyleSheet(struGsh.bStatFeed ? genWarnStyle : genOffStyle);

    /* 喷阀状态 */
    ejectLabel->setText(struGsh.bStatEjectFpga ? myLan.on : myLan.off);
    ejectLabel->setStyleSheet(struGsh.bStatEjectFpga ? genWarnStyle : genOffStyle);

    /* 气压报警 */
    if ((struGsh.bAlarmPressure & 0x02) != 0)
    {
        pressLabel->setText(myLan.abnormal);
        pressLabel->setStyleSheet(genChipBad);
    }
    else if ((struGsh.bAlarmPressure & 0x01) != 0)
    {
        pressLabel->setText(myLan.pressure_not_enough);
        pressLabel->setStyleSheet(genChipBad);
    }
    else
    {
        pressLabel->setText(myLan.normal);
        pressLabel->setStyleSheet(genChipOk);
    }

    /* 风机报警 */
    blowerLabel->setText(struGsh.bAlarmBlower ? myLan.abnormal : myLan.normal);
    blowerLabel->setStyleSheet(struGsh.bAlarmBlower ? genChipBad : genChipOk);

    /* 灯报警 */
    lampLabel->setText(struGsh.bAlarmLamp ? myLan.abnormal : myLan.normal);
    lampLabel->setStyleSheet(struGsh.bAlarmLamp ? genChipBad : genChipOk);

    /* 皮带状态 */
    beltStatus[0]->setText(struGsh.bStatBelt[0] ? myLan.on : myLan.off);
    beltStatus[0]->setStyleSheet(struGsh.bStatBelt[0] ? genWarnStyle : genOffStyle);

    beltStatus[1]->setText(struGsh.bStatBelt[1] ? myLan.on : myLan.off);
    beltStatus[1]->setStyleSheet(struGsh.bStatBelt[1] ? genWarnStyle : genOffStyle);

    /* 料位报警 */
    if (struGsh.nAlarmLevel)
    {
        str = "";
        for (int i = 0; i < MAX_GROUP_TICK; i++)
        {
            switch (struGsh.nAlarmLevelGroup[i])
            {
            case ALARM_LEVEL_EMPTY:
                str += QString("%1 %2  ").arg(myString.sTickGroupName[0][i]).arg(myLan.level_empty_alarm);
                break;
            default:
                break;
            }
        }
        m_feedAlarmLabel->setText(str.isEmpty() ? myLan.abnormal : str);
        m_feedAlarmLabel->setStyleSheet(genBadStyle);
    }
    else
    {
        m_feedAlarmLabel->setText(myLan.normal);
        m_feedAlarmLabel->setStyleSheet(genOkStyle);
    }

    /* 通信报警 */
    if (struGsh.nCommStat == 1)
    {
        m_commAlarmLabel->setText(myLan.abnormal);
        m_commAlarmLabel->setStyleSheet(genBadStyle);
    }
    else
    {
        m_commAlarmLabel->setText(myLan.normal);
        m_commAlarmLabel->setStyleSheet(genOkStyle);
    }

    /* 温度监控：未使能温度报警时显示 -- */
    if ((struCnfg.nAlarmEnable[ALARM_ID_TEMPERATURE] == 1) && (struGsh.nTemperatureMax > 0))
    {
        m_temperatureLabel->setText(QString("%1 °C").arg(struGsh.nTemperatureMax, 0, 'f', 1));
        if (struGsh.nTemperatureMax >= struCnfg.nTemperatureThreshold)
        {
            m_temperatureLabel->setStyleSheet(genBadStyle);
        }
        else
        {
            m_temperatureLabel->setStyleSheet(genOkStyle);
        }
    }
    else
    {
        m_temperatureLabel->setText("--");
        m_temperatureLabel->setStyleSheet(genOffStyle);
    }

    /* 气压/风机/灯报警行：未使能时隐藏整行 */
    if (m_pressRow != NULL)
    {
        m_pressRow->setVisible(struCnfg.nAlarmEnable[ALARM_ID_PRESSURE] != 0);
    }
    if (m_blowerRow != NULL)
    {
        m_blowerRow->setVisible(struCnfg.nAlarmEnable[ALARM_ID_BLOWER] != 0);
    }
    if (m_lampRow != NULL)
    {
        m_lampRow->setVisible(struCnfg.nAlarmEnable[ALARM_ID_LAMP] != 0);
    }

    /* 从设备通信报警 */
    if (struCnfg.nAlarmEnable[ALARM_ID_SLAVE_COMM])
    {
        if (struGsh.bAlarmSlaveComm == 1)
        {
            m_slaveCommAlarmLabel->setText(myLan.abnormal);
            m_slaveCommAlarmLabel->setStyleSheet(genBadStyle);
        }
        else
        {
            m_slaveCommAlarmLabel->setText(myLan.normal);
            m_slaveCommAlarmLabel->setStyleSheet(genOkStyle);
        }
    }
    else
    {
        m_slaveCommAlarmLabel->setText("--");
        m_slaveCommAlarmLabel->setStyleSheet(genOffStyle);
    }
}

/**********************************************************************************/
/**
 *  创建设置报警页面
 */
void StatusInfoPage::CreateSetAlarmPage()
{
    /* 页面布局 */
    alarmSignalMapper = new QSignalMapper(pageAlarm);
    QVBoxLayout* alarmPageVBLayout = new QVBoxLayout(pageAlarm);

    for (int i = 0; i < MAX_ALARM; i++)
    {
        alarmEnableBtn[i] = new myCustomCheckBox(getAlarmName(i), false);
        // 温度报警时添加阈值设定
        if (i == ALARM_ID_TEMPERATURE)
        {
            temperatureThreshold = new myLineEdit("0 °C");
            temperatureThreshold->setMaximumHeight(BTN_HEIGHT);
            connect(temperatureThreshold, SIGNAL(pressed()), this, SLOT(setTemperatureThreshold()));

            QHBoxLayout* alarmTemperature = new QHBoxLayout;
            alarmTemperature->addWidget(alarmEnableBtn[i]);
            alarmTemperature->addWidget(temperatureThreshold);
            alarmPageVBLayout->addLayout(alarmTemperature);
        }
        else
        {
            alarmPageVBLayout->addWidget(alarmEnableBtn[i]);
        }
        alarmSignalMapper->setMapping(alarmEnableBtn[i], i);
        connect(alarmEnableBtn[i], SIGNAL(pressed()), alarmSignalMapper, SLOT(map()));
    }

    /* 槽函数 */
    connect(alarmSignalMapper, SIGNAL(mapped(int)), this, SLOT(getAlarmIndex(int)));
}

/*!
 * \brief StatusInfoPage::getAlarmList
 *        获取报警使能列表
 * \return
 */
QList<int> StatusInfoPage::getAlarmList()
{
    QList<int> list;

    // 默认报警列表
    list << ALARM_ID_PRESSURE << ALARM_ID_BLOWER;

    return list;
}

/*!
 * \brief StatusInfoPage::getAlarmName
 *        获取报警使能文本
 * \param type
 * \return
 */
QString StatusInfoPage::getAlarmName(int type)
{
    QString text = myLan.enable;
    switch (type)
    {
    case ALARM_ID_PRESSURE:
        text = myLan.enable_press_alarm;
        break;
    case ALARM_ID_BLOWER:
        text = myLan.enable_blower_alarm;
        break;
    case ALARM_ID_LAMP:
        text = myLan.enable_lamp_alarm;
        break;
    case ALARM_ID_BELT:
        text = myLan.enable_belt_status;
        break;
    case ALARM_ID_TEMPERATURE:
        text = myLan.enable_temperature_alarm;
        break;
    case ALARM_ID_SLAVE_COMM:
        text = myLan.enable_communication_alarm;
        break;
    default:
        break;
    }
    return text;
}

/*!
 * \brief StatusInfoPage::setTemperatureThreshold
 *        温度报警阈值设定
 */
void StatusInfoPage::setTemperatureThreshold()
{
    myInputPanel inputDlg(intType, 0, 200, struCnfg.nTemperatureThreshold);

    if (inputDlg.exec() == QDialog::Accepted)
    {
        struCnfg.nTemperatureThreshold = inputDlg.getText().toInt();
        QString text = QString("%1 °C").arg(inputDlg.getText());
        temperatureThreshold->setText(text);
    }
}

/*!
 * \brief StatusInfoPage::updateSetAlarmPageSlt
 *        刷新报警设置页面
 */
void StatusInfoPage::updateSetAlarmPageSlt()
{
    // 默认隐藏所有报警使能
    for (int i = 0; i < MAX_ALARM; i++)
    {
        alarmEnableBtn[i]->hide();
    }

    // 默认隐藏所有报警阈值
    temperatureThreshold->setText(QString("%1 °C").arg(struCnfg.nTemperatureThreshold));
    temperatureThreshold->hide();

    // 根据机型放开报警使能
    QList<int> list = getAlarmList();
    for (int i = 0; i < list.size(); i++)
    {
        int index = list[i];
        alarmEnableBtn[index]->show();

        // 更新当前报警使能勾选状态
        if (struCnfg.nAlarmEnable[index])
        {
            alarmEnableBtn[index]->setChecked(true);
            if (index == ALARM_ID_TEMPERATURE)
            {
                temperatureThreshold->show();
            }
        }
        else
        {
            alarmEnableBtn[index]->setChecked(false);
            if (index == ALARM_ID_TEMPERATURE)
            {
                temperatureThreshold->hide();
            }
        }
    }
}

/*!
 * \brief StatusInfoPage::getAlarmIndex
 *        响应报警使能按钮设置
 * \param index
 */
void StatusInfoPage::getAlarmIndex(int index)
{
    //取消气压报警需要输入密码
    if (struCnfg.nAlarmEnable[index])
    {
        myInputPanel inputDlg(passwdType, 0, 0, 0);
        int ret = inputDlg.exec();
        if (ret == QDialog::Accepted)
        {
            QString str = inputDlg.getText();
            if (str == "002690")
            {
                struCnfg.nAlarmEnable[index] = !struCnfg.nAlarmEnable[index];
                alarmEnableBtn[index]->setChecked(struCnfg.nAlarmEnable[index]);
                LOG_INFO_STM("alarm:" << getAlarmName(index).toStdString() << ", status:" << myLan.off.toStdString());
            }
            else
            {
                alarmEnableBtn[index]->setChecked(struCnfg.nAlarmEnable[index]);
                infoWidget->setLabelText(myLan.msg_password_error);
                infoWidget->showSecs();
            }
        }
        else
        {
            alarmEnableBtn[index]->setChecked(struCnfg.nAlarmEnable[index]);
        }
    }
    else
    {
        struCnfg.nAlarmEnable[index] = !struCnfg.nAlarmEnable[index];
        if (struCnfg.nAlarmEnable[index])
        {
            alarmEnableBtn[index]->setChecked(true);
            if (index == ALARM_ID_TEMPERATURE)
            {
                temperatureThreshold->show();
            }
        }
        else
        {
            alarmEnableBtn[index]->setChecked(false);
            if (index == ALARM_ID_TEMPERATURE)
            {
                temperatureThreshold->hide();
            }
        }
        LOG_INFO_STM("alarm:" << getAlarmName(index).toStdString() << ", status:" << myLan.on.toStdString());
    }
    printf("index:%d    value:%d\n", index, struCnfg.nAlarmEnable[index]);
    fflush(0);
}

/**********************************************************************************/
/**
 *  创建系统时间页面
 */
void StatusInfoPage::CreateSystemTimePage()
{
    gridLayout = new QGridLayout(pageSystemTime);
    gridLayout->setHorizontalSpacing(50);
    gridLayout->setContentsMargins(20, 90, 40, 90);

    timeSignalMapper = new QSignalMapper(pageSystemTime);

    for (int i = 0; i < 6;i++)
    {
        dateLabel[i] = new myLabel("", pageSystemTime);
        dateLbe[i] = new myLineEdit("", pageSystemTime);
        switch (i)
        {
        case 0:
            dateLabel[i]->setText(myLan.year);
            break;
        case 1:
            dateLabel[i]->setText(myLan.month);
            break;
        case 2:
            dateLabel[i]->setText(myLan.day);
            break;
        case 3:
            dateLabel[i]->setText(myLan.hour);
            break;
        case 4:
            dateLabel[i]->setText(myLan.minute);
            break;
        case 5:
            dateLabel[i]->setText(myLan.sec);
            break;
        default:
            break;
        }

        dateLbe[i]->setReadOnly(true);
        dateLbe[i]->setMaximumHeight(BTN_HEIGHT);
        if (i < 3)
        {
            gridLayout->addWidget(dateLabel[i], i / 3, i % 3, 1, 1, Qt::AlignCenter);
            gridLayout->addWidget(dateLbe[i], i / 3 + 1, i % 3, 1, 1);
        }
        else
        {
            gridLayout->addWidget(dateLabel[i], i / 3 + 1, i % 3, 1, 1, Qt::AlignCenter);
            gridLayout->addWidget(dateLbe[i], i / 3 + 2, i % 3, 1, 1);
        }

        timeSignalMapper->setMapping(dateLbe[i], i);
        connect(dateLbe[i], SIGNAL(pressed()), timeSignalMapper, SLOT(map()));
    }

    updateDateTime();
    connect(timeSignalMapper, SIGNAL(mapped(int)), this, SLOT(getTimeIndex(int)));
}

void StatusInfoPage::updateDateTime()
{
    QString str;
    QDateTime dateTime = QDateTime::currentDateTime();

    data[0] = dateTime.date().year();
    data[1] = dateTime.date().month();
    data[2] = dateTime.date().day();
    data[3] = dateTime.time().hour();
    data[4] = dateTime.time().minute();
    data[5] = dateTime.time().second();

    for (int i = 0; i < 6;i++)
    {
        str = QString("%1").arg(data[i]);
        dateLbe[i]->setText(str);
    }
}

void StatusInfoPage::setDateTime(int y, int m, int d, int h, int min, int sec)
{
#ifdef Q_OS_UNIX
    char time[64];
    sprintf(time, "date -s \"%04d-%02d-%02d %02d:%02d:%02d\"", y, m, d, h, min, sec);
    system(time);
    popen("hwclock -w", "r");
#endif
}

void StatusInfoPage::getTimeIndex(int index)
{
    int ret;
    QString str;
    int nMin, nMax;
    switch (index)
    {
    case 0://year
        nMin = 1;
        nMax = 2049;
        break;
    case 1://month
        nMin = 1;
        nMax = 12;
        break;
    case 2://day
        nMin = 1;
        nMax = 31;
        break;
    case 3://hour
        nMin = 0;
        nMax = 23;
        break;
    case 4://mintue
        nMin = 0;
        nMax = 59;
        break;
    case 5://second
        nMin = 0;
        nMax = 59;
        break;
    }

    myInputPanel inputDlg(intType, nMin, nMax, data[index]);
    ret = inputDlg.exec();

    if (ret == QDialog::Accepted)
    {
        data[index] = inputDlg.getValue();
        str = QString("%1").arg(data[index]);
        dateLbe[index]->setText(str);
        setDateTime(data[0], data[1], data[2], data[3], data[4], data[5]);
    }
}
/**********************************************************************************/
/**
 *  创建软件版本页面
 */
void StatusInfoPage::CreateSoftwareVersionPage()
{
    int i, j;

    /* 旧版本控件仅作为数据源，创建后全部隐藏 */
    screenListGroup = new myGroupBox(myLan.screen, pageSoftwareVersion);
    screenListLayout = new QGridLayout(screenListGroup);
    screenListLabel = new QLabel;
    screenListLabel->setStyleSheet("color:white");
    screenListLabel->setAlignment(Qt::AlignCenter);
    screenListLabel->setFont(config->getFont(DEFAULT_FONT_SIZE));
    screenListLayout->addWidget(screenListLabel);
    //    screenListLabel->setText(QString("%1_%2").arg(PLATFORM_NAME).arg(myString.sAppVersion));
    screenListLabel->setText(QString("%1").arg("V1.00"));


    /* 接口板 */
    interfaceBoardListGroup = new myGroupBox(myLan.interface_board, pageSoftwareVersion);
    interfaceListLayout = new QGridLayout(interfaceBoardListGroup);

    /* 控制板 */
    ctrlBoardListGroup = new myGroupBox(myLan.control_board, pageSoftwareVersion);
    controlListLayout = new QGridLayout(ctrlBoardListGroup);

    /* 相机板  */
    cameraBoardListGroup = new myGroupBox(myLan.color_board, pageSoftwareVersion);
    cameraListLayout = new QGridLayout(cameraBoardListGroup);

    cameraBoardListGroup->setStyleSheet("background-color:transparent");
        /* 恒流源板 */
    m_lightSrcGroup = new myGroupBox(myLan.light_src_board, pageSoftwareVersion);
    m_lightSrcLay = new QGridLayout(m_lightSrcGroup);

    for (i = 0; i < MAX_LIGHT_SOURCE; i++)
    {
        for (j = 0; j < 2; j++)
        {
            m_lightSrcLabel[i][j] = new QLabel;
            m_lightSrcLabel[i][j]->setAlignment(Qt::AlignCenter);
            m_lightSrcLabel[i][j]->setFont(config->getFont());
            m_lightSrcLay->addWidget(m_lightSrcLabel[i][j], i % 2, i / 2 + i / 2 + j);
        }
    }

    for (i = 0; i < MAX_INT + 1; i++)
    {
        for (j = 0; j < 2; j++)
        {
            interfaceListLabel[i][j] = new QLabel;
            interfaceListLabel[i][j]->setStyleSheet("color:white");
            interfaceListLabel[i][j]->setFont(config->getFont(DEFAULT_FONT_SIZE));
            interfaceListLabel[i][j]->setAlignment(Qt::AlignCenter);
            interfaceListLayout->addWidget(interfaceListLabel[i][j], i, j);
        }
    }

    for (i = 0; i < MAX_CTRL; i++)
    {
        for (j = 0; j < 2; j++)
        {
            controlListLabel[i][j] = new QLabel;
            controlListLabel[i][j]->setStyleSheet("color:white");
            controlListLabel[i][j]->setAlignment(Qt::AlignCenter);
            controlListLabel[i][j]->setFont(config->getFont(DEFAULT_FONT_SIZE));
            controlListLayout->addWidget(controlListLabel[i][j], i, j);
        }
    }

    /* 2.09及之后版本使用文本编辑框显示版本（针对2014.11.24之后的FPGA定版程序）*/
    m_textEdit = new QTextEdit();
    m_textEdit->setStyleSheet("color:white; background:transparent; border:none;");
    m_textEdit->setFont(config->getFont());
    m_textEdit->setReadOnly(true);
    m_textEdit->setWordWrapMode(QTextOption::NoWrap);
    m_textEdit->setFrameStyle(QFrame::NoFrame);
    cameraListLayout->addWidget(m_textEdit);

    for (i = 0; i < SUM_SHOW_ROW_NUM; i++)
    {
        for (j = 0; j < SUM_SHOW_COLUMN_NUM; j++)
        {
            cameraListLabel[i][j] = new QLabel;
            cameraListLabel[i][j]->setStyleSheet("color:white");
            cameraListLabel[i][j]->setFont(config->getFont(DEFAULT_FONT_SIZE));
            cameraListLabel[i][j]->setAlignment(Qt::AlignHCenter);
        }
    }

    /* 旧控件全部隐藏：仅作为版本数据来源 */
    screenListGroup->hide();
    interfaceBoardListGroup->hide();
    ctrlBoardListGroup->hide();
    cameraBoardListGroup->hide();
    m_lightSrcGroup->hide();

    /* ---------------- 新版科技感布局（参考总览页） ---------------- */
    const QString verCardStyle = QStringLiteral(
        "QWidget#verCard {"
        "  border:1px solid rgba(79,209,232,56); border-radius:10px;"
        "  background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "    stop:0 rgba(10,30,46,150), stop:1 rgba(6,18,30,205));"
        "}");

    const QString verStatStyle = QStringLiteral(
        "QWidget#verStat {"
        "  border:1px solid rgba(79,209,232,46); border-radius:8px;"
        "  background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "    stop:0 rgba(12,34,50,184), stop:1 rgba(7,20,32,220));"
        "}");

    const QString verPageBtnStyle = QStringLiteral(
        "QPushButton { border:1px solid rgba(79,209,232,120); border-radius:5px;"
        "  color:#CFE8F6; background:rgba(12,32,48,180); font-size:16px; }"
        "QPushButton:pressed { background:rgba(79,209,232,60); color:#FFFFFF; }"
        "QPushButton:disabled { color:#3A5A6A; border-color:rgba(79,209,232,40); }");

    const QString verHeadStyle = QStringLiteral(
        "color:#CFE6F2;"
        "background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "  stop:0 rgba(24,72,98,140), stop:1 rgba(12,38,56,90));"
        "border-bottom:1px solid rgba(79,209,232,90);"
        "border-left:1px solid rgba(79,209,232,26);");

    QVBoxLayout* verPageLayout = new QVBoxLayout(pageSoftwareVersion);
    verPageLayout->setContentsMargins(2, 2, 2, 2);
    verPageLayout->setSpacing(10);

    /* 顶部统计条：软件版本 + 相机/AI/控制板检测汇总 */
    QHBoxLayout* verStatsLayout = new QHBoxLayout;
    verStatsLayout->setContentsMargins(0, 0, 0, 0);
    verStatsLayout->setSpacing(10);

    QFont verStatKeyFont = config->getFont();
    verStatKeyFont.setPixelSize(12);
    verStatKeyFont.setLetterSpacing(QFont::AbsoluteSpacing, 2);
    QFont verStatValFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    verStatValFont.setPixelSize(26);

    QLabel** verStatVals[4] = { &m_verSwLab, &m_verCamStatLab,
                                &m_verAiStatLab, &m_verCtrlStatLab };
    QString verStatKeys[4] = { myLan.software_version, myLan.color_board,
                               QString("AI"), myLan.control_board };

    for (int s = 0; s < 4; s++)
    {
        QWidget* statBox = new QWidget(pageSoftwareVersion);
        statBox->setObjectName("verStat");
        statBox->setAttribute(Qt::WA_StyledBackground, true);
        statBox->setStyleSheet(verStatStyle);
        statBox->setFixedHeight(82);

        QVBoxLayout* statLay = new QVBoxLayout(statBox);
        statLay->setContentsMargins(14, 8, 14, 8);
        statLay->setSpacing(2);

        QLabel* keyLab = new QLabel(verStatKeys[s], statBox);
        keyLab->setFont(verStatKeyFont);
        keyLab->setStyleSheet("color:#6FA0B8; background:transparent; border:none;");

        QLabel* valLab = new QLabel(QString("--"), statBox);
        valLab->setFont(verStatValFont);
        valLab->setStyleSheet("color:#EAFBFF; background:transparent; border:none;");
        *verStatVals[s] = valLab;

        statLay->addWidget(keyLab);
        statLay->addWidget(valLab);
        verStatsLayout->addWidget(statBox, (s == 0) ? 13 : 10);
    }

    /* 主体：左相机/AI 矩阵 + 右控制板 */
    QHBoxLayout* verMainLayout = new QHBoxLayout;
    verMainLayout->setContentsMargins(0, 0, 0, 0);
    verMainLayout->setSpacing(10);

    QWidget* verLeftCard = new QWidget(pageSoftwareVersion);
    verLeftCard->setObjectName("verCard");
    verLeftCard->setAttribute(Qt::WA_StyledBackground, true);
    verLeftCard->setStyleSheet(verCardStyle);

    QVBoxLayout* verLeftLay = new QVBoxLayout(verLeftCard);
    verLeftLay->setContentsMargins(14, 6, 14, 8);
    verLeftLay->setSpacing(0);

    QHBoxLayout* verLeftTitleLay = new QHBoxLayout;
    verLeftTitleLay->setContentsMargins(0, 0, 0, 0);
    verLeftTitleLay->setSpacing(10);

    QLabel* verLeftTitle = new QLabel(QString("%1 / AI").arg(myLan.color_board), verLeftCard);
    verLeftTitle->setStyleSheet("color:#DFF4FF; font-size:22px; background:transparent; border:none;");

    QLabel* verLeftSub = new QLabel(uiText(struCnfg.nLang, "固件版本", "FIRMWARE VERSION"), verLeftCard);
    verLeftSub->setStyleSheet("color:#5F8EA3; font-size:11px; letter-spacing:2px;"
                              "background:transparent; border:none;");

    m_verPrevBtn = new QPushButton("<", verLeftCard);
    m_verPrevBtn->setFixedSize(40, 30);
    m_verPrevBtn->setCursor(Qt::PointingHandCursor);
    m_verPrevBtn->setStyleSheet(verPageBtnStyle);

    m_verPageLab = new QLabel(QString("1 / 1"), verLeftCard);
    m_verPageLab->setFixedWidth(64);
    m_verPageLab->setAlignment(Qt::AlignCenter);
    m_verPageLab->setStyleSheet("color:#9FC6D8; background:transparent; border:none; font-size:14px;");

    m_verNextBtn = new QPushButton(">", verLeftCard);
    m_verNextBtn->setFixedSize(40, 30);
    m_verNextBtn->setCursor(Qt::PointingHandCursor);
    m_verNextBtn->setStyleSheet(verPageBtnStyle);

    verLeftTitleLay->addWidget(verLeftTitle);
    verLeftTitleLay->addWidget(verLeftSub);
    verLeftTitleLay->addStretch();
    verLeftTitleLay->addWidget(m_verPrevBtn);
    verLeftTitleLay->addWidget(m_verPageLab);
    verLeftTitleLay->addWidget(m_verNextBtn);
    verLeftLay->addLayout(verLeftTitleLay);

    /* 版本矩阵 */
    QGridLayout* verMatrixLay = new QGridLayout;
    verMatrixLay->setContentsMargins(0, 8, 0, 0);
    verMatrixLay->setHorizontalSpacing(8);
    verMatrixLay->setVerticalSpacing(4);

    QFont verHeadFont = config->getFont();
    verHeadFont.setPixelSize(16);
    /* Chute 列标题比其他列大 2 号 */
    QFont verChuteHeadFont = config->getFont();
    verChuteHeadFont.setPixelSize(18);
    verChuteHeadFont.setBold(true);
    QFont verNoFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    verNoFont.setPixelSize(20);
    QFont verChipFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    verChipFont.setPixelSize(15);

    QString verHeads[5] = { myLan.chute, myLan.front_view, myLan.rear_view,
                            QString("AI %1").arg(myLan.front_view),
                            QString("AI %1").arg(myLan.rear_view) };

    for (int c = 0; c < 5; c++)
    {
        QLabel* headLab = new QLabel(verHeads[c], verLeftCard);
        headLab->setFont((c == 0) ? verChuteHeadFont : verHeadFont);
        headLab->setFixedHeight(38);
        headLab->setAlignment((c == 0) ? (Qt::AlignLeft | Qt::AlignVCenter)
                                       : Qt::AlignCenter);
        headLab->setStyleSheet(verHeadStyle);
        verMatrixLay->addWidget(headLab, 0, c);
    }
    verMatrixLay->setColumnMinimumWidth(0, 70);
    for (int c = 1; c < 5; c++)
    {
        verMatrixLay->setColumnStretch(c, 1);
    }

    for (int r = 0; r < 6; r++)
    {
        m_verChuteNo[r] = new QLabel("--", verLeftCard);
        m_verChuteNo[r]->setFont(verNoFont);
        m_verChuteNo[r]->setFixedHeight(56);
        m_verChuteNo[r]->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        m_verChuteNo[r]->setStyleSheet("color:#2C4756; padding-left:10px;"
                                       "background:transparent; border:none;");
        verMatrixLay->addWidget(m_verChuteNo[r], r + 1, 0);

        for (int k = 0; k < 4; k++)
        {
            QLabel* chip = new QLabel("-", verLeftCard);
            chip->setFont(verChipFont);
            chip->setFixedHeight(40);
            chip->setMinimumWidth(90);
            chip->setAlignment(Qt::AlignCenter);
            chip->setStyleSheet("color:#2C4756; border:1px solid rgba(79,209,232,22);"
                                "border-radius:6px; background:rgba(10,26,38,90);");
            m_verChip[r][k] = chip;
            verMatrixLay->addWidget(chip, r + 1, k + 1);
        }
    }

    verLeftLay->addLayout(verMatrixLay);
    verLeftLay->addStretch();

    /* 右侧控制板 */
    QWidget* verRightCard = new QWidget(pageSoftwareVersion);
    verRightCard->setObjectName("verCard");
    verRightCard->setAttribute(Qt::WA_StyledBackground, true);
    verRightCard->setStyleSheet(verCardStyle);
    verRightCard->setFixedWidth(300);

    QVBoxLayout* verRightLay = new QVBoxLayout(verRightCard);
    verRightLay->setContentsMargins(14, 6, 14, 8);
    verRightLay->setSpacing(0);

    QHBoxLayout* verRightTitleLay = new QHBoxLayout;
    verRightTitleLay->setContentsMargins(0, 0, 0, 0);
    verRightTitleLay->setSpacing(10);

    QLabel* verRightTitle = new QLabel(myLan.control_board, verRightCard);
    verRightTitle->setStyleSheet("color:#DFF4FF; font-size:22px; background:transparent; border:none;");

    QLabel* verRightSub = new QLabel(uiText(struCnfg.nLang, "版本", "VERSION"), verRightCard);
    verRightSub->setStyleSheet("color:#5F8EA3; font-size:11px; letter-spacing:2px;"
                               "background:transparent; border:none;");

    verRightTitleLay->addWidget(verRightTitle);
    verRightTitleLay->addWidget(verRightSub);
    verRightTitleLay->addStretch();
    verRightLay->addLayout(verRightTitleLay);

    QGridLayout* verCtrlLay = new QGridLayout;
    verCtrlLay->setContentsMargins(0, 8, 0, 0);
    verCtrlLay->setHorizontalSpacing(8);
    verCtrlLay->setVerticalSpacing(4);

    QLabel* verCtrlHeadName = new QLabel(uiText(struCnfg.nLang, "控制板", "CTRL"), verRightCard);
    verCtrlHeadName->setFont(verHeadFont);
    verCtrlHeadName->setFixedHeight(38);
    verCtrlHeadName->setStyleSheet(verHeadStyle);
    verCtrlLay->addWidget(verCtrlHeadName, 0, 0);

    QLabel* verCtrlHeadVer = new QLabel(uiText(struCnfg.nLang, "版本", "VERSION"), verRightCard);
    verCtrlHeadVer->setFont(verHeadFont);
    verCtrlHeadVer->setFixedHeight(38);
    verCtrlHeadVer->setAlignment(Qt::AlignCenter);
    verCtrlHeadVer->setStyleSheet(verHeadStyle);
    verCtrlLay->addWidget(verCtrlHeadVer, 0, 1);

    for (int r = 0; r < 6; r++)
    {
        m_verCtrlName[r] = new QLabel("--", verRightCard);
        m_verCtrlName[r]->setFont(verNoFont);
        m_verCtrlName[r]->setFixedHeight(56);
        m_verCtrlName[r]->setStyleSheet("color:#2C4756; padding-left:6px;"
                                        "background:transparent; border:none;");
        verCtrlLay->addWidget(m_verCtrlName[r], r + 1, 0);

        m_verCtrlVer[r] = new QLabel("-", verRightCard);
        m_verCtrlVer[r]->setFont(verChipFont);
        m_verCtrlVer[r]->setFixedHeight(40);
        m_verCtrlVer[r]->setAlignment(Qt::AlignCenter);
        m_verCtrlVer[r]->setStyleSheet("color:#2C4756; border:1px solid rgba(79,209,232,22);"
                                       "border-radius:6px; background:rgba(10,26,38,90);");
        verCtrlLay->addWidget(m_verCtrlVer[r], r + 1, 1);
    }
    verCtrlLay->setColumnMinimumWidth(0, 90);
    verCtrlLay->setColumnStretch(1, 1);

    verRightLay->addLayout(verCtrlLay);
    verRightLay->addStretch();

    verMainLayout->addWidget(verLeftCard, 1);
    verMainLayout->addWidget(verRightCard, 0);

    verPageLayout->addLayout(verStatsLayout);
    verPageLayout->addLayout(verMainLayout, 1);

    connect(m_verPrevBtn, &QPushButton::clicked, this, [this]() {
        if (m_verPage > 0)
        {
            m_verPage--;
            refreshVersionView();
        }
    });
    connect(m_verNextBtn, &QPushButton::clicked, this, [this]() {
        if (m_verPage < m_verPages - 1)
        {
            m_verPage++;
            refreshVersionView();
        }
    });

    /* 槽函数 */
    connect(this, SIGNAL(updateVersionSig()), this, SLOT(updateVersionResultSlt()));
}

/*!
 * \brief 刷新版本页：解析相机版本定宽文本 + 读取控制板版本标签
 */
void StatusInfoPage::refreshVersionView()
{
    if ((m_verChuteNo[0] == NULL) || (m_verPageLab == NULL) || (m_textEdit == NULL))
    {
        return;
    }

    /* 1. 解析 versionUpdateCameraCF() 生成的定宽文本：首行为表头 */
    m_verData.clear();
    QStringList lines = m_textEdit->toPlainText().split('\n');
    for (int r = 1; r < lines.size(); r++)
    {
        const QString& line = lines.at(r);
        if (line.trimmed().isEmpty())
        {
            continue;
        }

        QStringList row;
        row << line.mid(3, 6).trimmed();    // 通道号
        row << line.mid(10, 24).trimmed();  // 前视
        row << line.mid(34, 24).trimmed();  // 后视
        row << line.mid(58, 24).trimmed();  // AI 前
        row << line.mid(82, 24).trimmed();  // AI 后
        m_verData.append(row);
    }

    int totalRows = m_verData.size();
    m_verPages = qMax(1, (totalRows + 5) / 6);
    if (m_verPage > m_verPages - 1)
    {
        m_verPage = m_verPages - 1;
    }
    if (m_verPage < 0)
    {
        m_verPage = 0;
    }

    const QString chipOk = QStringLiteral(
        "color:#DFFFF7; border:1px solid rgba(95,227,192,115); border-radius:6px;"
        "background:rgba(95,227,192,18);");
    const QString chipBad = QStringLiteral(
        "color:#FFB3B3; border:1px solid rgba(255,107,107,115); border-radius:6px;"
        "background:rgba(255,107,107,18);");
    const QString chipOff = QStringLiteral(
        "color:#2C4756; border:1px solid rgba(79,209,232,22); border-radius:6px;"
        "background:rgba(10,26,38,90);");

    /* 2. 填充当前页矩阵 */
    for (int r = 0; r < 6; r++)
    {
        int idx = m_verPage * 6 + r;
        bool hasRow = (idx < totalRows);

        m_verChuteNo[r]->setText(hasRow
            ? QString("%1").arg(m_verData.at(idx).at(0).toInt(), 2, 10, QChar('0'))
            : QString("--"));
        m_verChuteNo[r]->setStyleSheet(hasRow
            ? "color:#EAFBFF; padding-left:10px; background:transparent; border:none;"
            : "color:#2C4756; padding-left:10px; background:transparent; border:none;");

        for (int k = 0; k < 4; k++)
        {
            QString ver = hasRow ? m_verData.at(idx).at(k + 1) : QString();
            QLabel* chip = m_verChip[r][k];

            if (ver.isEmpty())
            {
                /* 该列未启用或当前页无通道 */
                chip->setText("-");
                chip->setStyleSheet(chipOff);
            }
            else if (ver == QString("NULL"))
            {
                chip->setText(uiText(struCnfg.nLang, "无", "NULL"));
                chip->setStyleSheet(chipBad);
            }
            else
            {
                chip->setText(ver);
                chip->setStyleSheet(chipOk);
            }
        }
    }

    /* 3. 统计条：相机 / AI 板检测数量（跨全部页） */
    int camTotal = 0, camOk = 0, aiTotal = 0, aiOk = 0;
    for (int r = 0; r < totalRows; r++)
    {
        const QStringList& row = m_verData.at(r);
        for (int k = 1; k <= 4; k++)
        {
            const QString& ver = row.at(k);
            if (ver.isEmpty())
            {
                continue;
            }

            if (k <= 2)
            {
                camTotal++;
                if (ver != QString("NULL"))
                {
                    camOk++;
                }
            }
            else
            {
                aiTotal++;
                if (ver != QString("NULL"))
                {
                    aiOk++;
                }
            }
        }
    }

    m_verSwLab->setText(screenListLabel->text());
    m_verSwLab->setStyleSheet("color:#EAFBFF; background:transparent; border:none;");

    struct StatItem
    {
        QLabel* lab;
        int ok;
        int total;
    };
    StatItem statItems[3] = {
        { m_verCamStatLab, camOk, camTotal },
        { m_verAiStatLab, aiOk, aiTotal },
        { m_verCtrlStatLab, 0, 0 }
    };

    /* 4. 控制板：填充右卡并统计 */
    int ctrlTotal = 0, ctrlOk = 0;
    for (int i = 0; i < 6; i++)
    {
        bool enabled = (i < MAX_CTRL) && (i < struCnfg.nCtrlBoardTotal);
        m_verCtrlName[i]->setVisible(enabled);
        m_verCtrlVer[i]->setVisible(enabled);
        if (!enabled)
        {
            continue;
        }

        m_verCtrlName[i]->setText(QString("CTRL-%1").arg(i + 1, 2, 10, QChar('0')));
        m_verCtrlName[i]->setStyleSheet("color:#EAFBFF; padding-left:6px;"
                                        "background:transparent; border:none;");

        QString ver = controlListLabel[i][1]->text().trimmed();
        ctrlTotal++;

        if (ver.isEmpty() || (ver == QString("NULL")))
        {
            m_verCtrlVer[i]->setText(uiText(struCnfg.nLang, "无", "NULL"));
            m_verCtrlVer[i]->setStyleSheet(chipBad);
        }
        else
        {
            m_verCtrlVer[i]->setText(ver);
            m_verCtrlVer[i]->setStyleSheet(chipOk);
            ctrlOk++;
        }
    }

    statItems[2].ok = ctrlOk;
    statItems[2].total = ctrlTotal;

    for (int s = 0; s < 3; s++)
    {
        QLabel* lab = statItems[s].lab;
        if (statItems[s].total <= 0)
        {
            lab->setText("--");
            lab->setStyleSheet("color:#5F8EA3; background:transparent; border:none;");
            continue;
        }

        lab->setText(QString("%1 / %2")
            .arg(statItems[s].ok, 2, 10, QChar('0'))
            .arg(statItems[s].total, 2, 10, QChar('0')));
        lab->setStyleSheet(QString("color:%1; background:transparent; border:none;")
            .arg((statItems[s].ok >= statItems[s].total) ? "#5FE3C0" : "#FF6B6B"));
    }

    /* 5. 翻页状态 */
    m_verPageLab->setText(QString("%1 / %2").arg(m_verPage + 1).arg(m_verPages));
    m_verPrevBtn->setEnabled(m_verPage > 0);
    m_verNextBtn->setEnabled(m_verPage < m_verPages - 1);
}


/* 隐藏某一列 */
void StatusInfoPage::hideColumn(int index)
{
    for (int i = 0; i < SUM_SHOW_ROW_NUM; i++)
    {
        cameraListLabel[i][index - 1]->hide();
    }
}

/* 显示某一列 */
void StatusInfoPage::showColumn(int index)
{
    for (int i = 0; i < SUM_SHOW_ROW_NUM; i++)
    {
        cameraListLabel[i][index - 1]->show();
    }
}

/***
 *
 * 获取用户模式代号
 * --- 参数说明 ---
 * 1.nVer:大版本号，判断是否为工厂模式
 *
********************/
void StatusInfoPage::getVersionMaterialType(int nVer, int nVal, char* materialType)
{
    /* 用户模式代号显示为数字，直接将数字转化为字符*/
    if (((nVer >> 4) & 0xF) == 0xF)
    {
        sprintf(materialType, "F");
    }
    else
    {
        sprintf(materialType, "%d", nVal);
    }
    return;
}

/* 更新控制板版本信息 */
void StatusInfoPage::versionUpdateCtrl()
{
    int i, j;

    for (i = 0; i < MAX_CTRL; i++)
    {
        for (j = 0; j < 2; j++)
        {
            controlListLabel[i][j]->show();
        }
    }
    for (i = 0; i < struCnfg.nCtrlBoardTotal; i++)
    {
        controlListLabel[i][0]->setText(QString("%1").arg(i + 1));

        if ((struGsh.struVer.sControl[i][0] != 255) && (struGsh.struVer.sControl[i][1] != 255))
        {
            //              controlListLabel[i][1]->setText(QString("V%1.0%2").arg(struGsh.struVer.sControl[i][1])
            //                      .arg(struGsh.struVer.sControl[i][0]));
            controlListLabel[i][1]->setText(QString("V1.00"));
            controlListLabel[i][1]->setStyleSheet("color:white");
        }
        else
        {
            controlListLabel[i][1]->setText("NULL");
            controlListLabel[i][1]->setStyleSheet("color:red");
        }
    }
    for (i = struCnfg.nCtrlBoardTotal; i < MAX_CTRL; i++)
    {
        for (j = 0; j < 2; j++)
        {
            controlListLabel[i][j]->hide();
        }
    }
}

/* 更新接口板版本信息 */
void StatusInfoPage::versionUpdateInterface()
{
    int i, j;
    char materialType[8];
    memset(materialType, 0, sizeof(materialType));

    for (i = 0; i < MAX_INT; i++)
    {
        for (j = 0; j < 2; j++)
        {
            interfaceListLabel[i][j]->show();
        }
    }

    for (i = 0; i < struCnfg.nInterfaceBoardTotal; i++)
    {
        interfaceListLabel[i][0]->setText(QString("%1").arg(i + 1));
        if ((struGsh.struVer.sInterface[i][0] != 255) && (struGsh.struVer.sInterface[i][1] != 255))
        {
            getVersionMaterialType(struGsh.struVer.sInterface[i][1],
                struGsh.struVer.sInterface[i][2],
                materialType);
            QString str;
            //                str.sprintf("50%02d%02d%02d_V%d.%02d_%s",
            //                        struGsh.struVer.sInterface[i][5],
            //                        struGsh.struVer.sInterface[i][4],
            //                        struGsh.struVer.sInterface[i][3],
            //                        struGsh.struVer.sInterface[i][1]&0x0F,
            //                        struGsh.struVer.sInterface[i][0],
            //                        materialType);
            //                interfaceListLabel[i][1]->setText(str);
            interfaceListLabel[i][1]->setText(QString("V1.00"));
            interfaceListLabel[i][1]->setStyleSheet("color:white");
        }
        else
        {
            interfaceListLabel[i][1]->setText("NULL");
            interfaceListLabel[i][1]->setStyleSheet("color:red");
        }
    }

    for (i = struCnfg.nInterfaceBoardTotal; i < MAX_INT; i++)
    {
        for (j = 0; j < 2; j++)
        {
            interfaceListLabel[i][j]->hide();
        }
    }
}

/*!
 * \brief USB固件版本信息
 */
void StatusInfoPage::versionUpdateUSBFirmware()
{
    interfaceListLabel[MAX_INT][0]->setText("USB");
    if (struGsh.struVer.nUsbFirmware == 1)
    {
        interfaceListLabel[MAX_INT][1]->setText("V1.00");
        interfaceListLabel[MAX_INT][1]->setStyleSheet("color:white");
    }
    else if (struGsh.struVer.nUsbFirmware == 2)
    {
        interfaceListLabel[MAX_INT][1]->setText("V2.00");
        interfaceListLabel[MAX_INT][1]->setStyleSheet("color:white");
    }
    else
    {
        interfaceListLabel[MAX_INT][1]->setText("NULL");
        interfaceListLabel[MAX_INT][1]->setStyleSheet("color:red");
    }
}
void StatusInfoPage::versionUpdateCameraLD4()
{
    /*
        struGsh.struVer.sUnit[0][0][0] = buf[17];//小版本
        struGsh.struVer.sUnit[0][0][1] = buf[16];//大版本
        struGsh.struVer.sUnit[0][0][2] = buf[15];//用户模式代号
        struGsh.struVer.sUnit[0][0][3] = buf[14];//物料编码7-8
        struGsh.struVer.sUnit[0][0][4] = buf[13];//物料编码5-6
        struGsh.struVer.sUnit[0][0][5] = buf[12];//物料编码3-4
    *   显示：物料编码+大版本+小版本+用户模式
    */

    QString str;
    str.sprintf("%-s\t%-22s\t%-22s\t%-22s\t%s\n", qPrintable(myLan.chute), qPrintable(myLan.upper_master_view), qPrintable(myLan.lower_master_view),
        qPrintable(myLan.upper_slave_view), qPrintable(myLan.lower_slave_view));

    for (int i = 0; i < (struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal + 2) / 4; i++)
    {
        char materialType[8] = "\0";
        QString strChuteVerTmp[4];
        getVersionMaterialType(struGsh.struVer.sUnit[ONE_LEVEL][i * 2][1],
            struGsh.struVer.sUnit[ONE_LEVEL][i * 2][2],
            materialType);
        if (struGsh.struVer.sUnit[ONE_LEVEL][i * 2][1] == 255)
        {
            strChuteVerTmp[0].sprintf("%s", "NULL                        ");
        }
        else
        {
            strChuteVerTmp[0].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                struGsh.struVer.sUnit[ONE_LEVEL][i * 2][5],
                struGsh.struVer.sUnit[ONE_LEVEL][i * 2][4],
                struGsh.struVer.sUnit[ONE_LEVEL][i * 2][3],
                struGsh.struVer.sUnit[ONE_LEVEL][i * 2][1] & 0x0F,
                struGsh.struVer.sUnit[ONE_LEVEL][i * 2][0],
                materialType);
        }

        getVersionMaterialType(struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][1],
            struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][2],
            materialType);
        if (struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][1] == 255)
        {
            strChuteVerTmp[1].sprintf("%s", "NULL                        ");
        }
        else
        {
            strChuteVerTmp[1].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][5],
                struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][4],
                struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][3],
                struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][1] & 0x0F,
                struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][0],
                materialType);
        }

        if (i != (struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal + 2) / 4 - 1)
        {
            getVersionMaterialType(struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + (struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal + 2) / 2][1],
                struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + (struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal + 2) / 2][2],
                materialType);
            if (struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + (struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal + 2) / 2][1] == 255)
            {
                strChuteVerTmp[2].sprintf("%s", "NULL                        ");
            }
            else
            {
                strChuteVerTmp[2].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                    struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + (struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal + 2) / 2][5],
                    struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + (struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal + 2) / 2][4],
                    struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + (struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal + 2) / 2][3],
                    struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + (struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal + 2) / 2][1] & 0x0F,
                    struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + (struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal + 2) / 2][0],
                    materialType);
            }

            getVersionMaterialType(struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + (struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal + 2) / 2 + 1][1],
                struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + (struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal + 2) / 2 + 1][2],
                materialType);
            if (struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + (struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal + 2) / 2 + 1][1] == 255)
            {
                strChuteVerTmp[3].sprintf("%s", "NULL                        ");
            }
            else
            {
                strChuteVerTmp[3].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                    struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + (struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal + 2) / 2 + 1][5],
                    struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + (struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal + 2) / 2 + 1][4],
                    struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + (struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal + 2) / 2 + 1][3],
                    struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + (struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal + 2) / 2 + 1][1] & 0x0F,
                    struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + (struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal + 2) / 2 + 1][0],
                    materialType);
            }
        }

        QString strTmp;
        strTmp.sprintf("   %d\t%s\t%s\t%s\t%s\n",
            i + 1,//通道从1计数
            qPrintable(strChuteVerTmp[0]),
            qPrintable(strChuteVerTmp[1]),
            qPrintable(strChuteVerTmp[2]),
            qPrintable(strChuteVerTmp[3]));
        str += strTmp;
    }
    m_textEdit->setText(str);
}
/* 更新RSC机型前置板版本 */
void StatusInfoPage::versionUpdateCameraRSC()
{
    QString tmpStr, frontStr, rearStr, assistFrontStr, assistRearStr;
    QString str;

    /* str1:电路板类型  str2:物料号高8位  str3:物料号低8位  str4:小版本号*/
    char str1[2], str2[2], str3[2], str4[2];

    //! 辅配前置板
    int nUnitTotal = struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal;

    if (struCnfg.bAssitCameraEnable)
    {
        str = QString("%1\t%2\t\t%3\t\t%4  %5\n").arg(myLan.chute).arg(myLan.front_view).arg(myLan.rear_view).arg(myLan.front_view + myLan.config_assist).arg(myLan.rear_view + myLan.config_assist);
    }
    else
    {
        str = QString("%1\t\t%2\t\t%3\n").arg(myLan.chute).arg(myLan.front_view).arg(myLan.rear_view);
    }
    for (int i = 0; i < nUnitTotal / 2; i++)
    {
        char materialType[8] = "\0";
        getVersionMaterialType(struGsh.struVer.sUnit[ONE_LEVEL][i * 2][1],
            struGsh.struVer.sUnit[ONE_LEVEL][i * 2][2],
            materialType);
        if (struGsh.struVer.sUnit[ONE_LEVEL][i * 2][0] == 255
            || struGsh.struVer.sUnit[ONE_LEVEL][i * 2][1] == 255)
        {
            frontStr = "NULL";
        }
        else
        {
            sprintf(str1, "%02d", struGsh.struVer.sUnit[ONE_LEVEL][i * 2][5]);
            sprintf(str2, "%02d", struGsh.struVer.sUnit[ONE_LEVEL][i * 2][4]);
            sprintf(str3, "%02d", struGsh.struVer.sUnit[ONE_LEVEL][i * 2][3]);
            sprintf(str4, "%02d", struGsh.struVer.sUnit[ONE_LEVEL][i * 2][0]);
            frontStr = QString("50%1%2%3_V%4.%5_%6")
                .arg(str1)
                .arg(str2)
                .arg(str3)
                .arg(struGsh.struVer.sUnit[ONE_LEVEL][i * 2][1] & 0x0F)
                .arg(str4)
                .arg(materialType);
        }
        getVersionMaterialType(struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][1],
            struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][2],
            materialType);
        if (struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][0] == 255
            || struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][1] == 255)
        {
            rearStr = "\tNULL";
        }
        else
        {
            sprintf(str1, "%02d", struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][5]);
            sprintf(str2, "%02d", struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][4]);
            sprintf(str3, "%02d", struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][3]);
            sprintf(str4, "%02d", struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][0]);
            rearStr = QString("50%1%2%3_V%4.%5_%6")
                .arg(str1)
                .arg(str2)
                .arg(str3)
                .arg(struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][1] & 0x0F)
                .arg(str4)
                .arg(materialType);
        }

        assistFrontStr = "--\t ";

        assistRearStr = "  --";
        if (struCnfg.bAssitCameraEnable)
        {
            tmpStr = QString("%1\t%2\t%3\t\t%4   %5\n").arg(i + 1).arg(frontStr).arg(rearStr).arg(assistFrontStr).arg(assistRearStr);
        }
        else
        {
            tmpStr = QString("%1\t\t%2\t%3\n").arg(i + 1).arg(frontStr).arg(rearStr);
        }
        str += tmpStr;
    }
    m_textEdit->setText(str);
}

/* 更新TD机型前置板版本 */
void StatusInfoPage::versionUpdateCameraTD()
{
    QString str;

    if (struCnfg.nLevelTotal == 3)
    {
        if (struCnfg.struLevelInfo[0].nViewTotal == 1 && struCnfg.struLevelInfo[1].nViewTotal == 1
            && struCnfg.struLevelInfo[2].nViewTotal == 1)
        {
            str.sprintf("%-10s\t%-22s\t%-22s\t%s  \n", qPrintable(myLan.chute), qPrintable(myLan.upper_layer),
                qPrintable(myLan.mid_layer), qPrintable(myLan.lower_layer)); // 通道 上层/中层/下层
            for (int i = 0; i < struCnfg.struLevelInfo[0].nUnitLevelTotal; i++)
            {
                char materialType[8] = "\0";
                QString strChuteVerTmp[3];// 上层、中层、下层

                for (int j = 0; j < struCnfg.nLevelTotal; j++)
                {
                    getVersionMaterialType(struGsh.struVer.sUnit[j][i][1],
                        struGsh.struVer.sUnit[j][i][2],
                        materialType);
                    if (struGsh.struVer.sUnit[j][i][1] == 255)
                    {
                        strChuteVerTmp[j].sprintf("%s", "NULL");
                    }
                    else
                    {
                        strChuteVerTmp[j].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                            struGsh.struVer.sUnit[j][i][5],
                            struGsh.struVer.sUnit[j][i][4],
                            struGsh.struVer.sUnit[j][i][3],
                            struGsh.struVer.sUnit[j][i][1] & 0x0F,
                            struGsh.struVer.sUnit[j][i][0],
                            materialType);
                    }
                }

                QString strTmp;
                strTmp.sprintf("   %-10d\t%-22s\t%-22s\t%s  \n",
                    i + 1,//通道从1计数
                    qPrintable(strChuteVerTmp[0]),
                    qPrintable(strChuteVerTmp[1]),
                    qPrintable(strChuteVerTmp[2]));

                str += strTmp;
            }
        }

        if (struCnfg.struLevelInfo[0].nViewTotal == 2 && struCnfg.struLevelInfo[1].nViewTotal == 1
            && struCnfg.struLevelInfo[2].nViewTotal == 1)
        {
            str.sprintf("%-10s\t%-22s\t%-22s\t%-22s\t%s  \n", qPrintable(myLan.chute), qPrintable(myLan.upper + "-" + myLan.front),
                qPrintable(myLan.upper + "-" + myLan.rear), qPrintable(myLan.mid_layer), qPrintable(myLan.lower_layer)); // 通道 上前/上后/中层/下层
            char materialType[8] = "\0";
            QString strChuteVerTmp[4];//上前/上后/中层/下层

            for (int i = 0; i < struCnfg.struLevelInfo[1].nUnitLevelTotal; i++)
            {
                getVersionMaterialType(struGsh.struVer.sUnit[0][i * 2][1],
                    struGsh.struVer.sUnit[0][i * 2][2],
                    materialType);
                if (struGsh.struVer.sUnit[0][i * 2][1] == 255)
                {
                    strChuteVerTmp[0].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[0].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[0][i * 2][5],
                        struGsh.struVer.sUnit[0][i * 2][4],
                        struGsh.struVer.sUnit[0][i * 2][3],
                        struGsh.struVer.sUnit[0][i * 2][1] & 0x0F,
                        struGsh.struVer.sUnit[0][i * 2][0],
                        materialType);
                }

                getVersionMaterialType(struGsh.struVer.sUnit[0][i * 2 + 1][1],
                    struGsh.struVer.sUnit[0][i * 2 + 1][2],
                    materialType);
                if (struGsh.struVer.sUnit[0][i * 2 + 1][1] == 255)
                {
                    strChuteVerTmp[1].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[1].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[0][i * 2 + 1][5],
                        struGsh.struVer.sUnit[0][i * 2 + 1][4],
                        struGsh.struVer.sUnit[0][i * 2 + 1][3],
                        struGsh.struVer.sUnit[0][i * 2 + 1][1] & 0x0F,
                        struGsh.struVer.sUnit[0][i * 2 + 1][0],
                        materialType);
                }

                for (int j = 1; j < struCnfg.nLevelTotal; j++)
                {
                    getVersionMaterialType(struGsh.struVer.sUnit[j][i][1],
                        struGsh.struVer.sUnit[j][i][2],
                        materialType);
                    if (struGsh.struVer.sUnit[j][i][1] == 255)
                    {
                        strChuteVerTmp[j + 1].sprintf("%s", "NULL");
                    }
                    else
                    {
                        strChuteVerTmp[j + 1].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                            struGsh.struVer.sUnit[j][i][5],
                            struGsh.struVer.sUnit[j][i][4],
                            struGsh.struVer.sUnit[j][i][3],
                            struGsh.struVer.sUnit[j][i][1] & 0x0F,
                            struGsh.struVer.sUnit[j][i][0],
                            materialType);
                    }
                }

                QString strTmp;
                strTmp.sprintf("   %-10d\t%-22s\t%-22s\t%-22s\t%s  \n",
                    i + 1,//通道从1计数
                    qPrintable(strChuteVerTmp[0]),
                    qPrintable(strChuteVerTmp[1]),
                    qPrintable(strChuteVerTmp[2]),
                    qPrintable(strChuteVerTmp[3]));

                str += strTmp;

            }
        }

        if (struCnfg.struLevelInfo[0].nViewTotal == 1 && struCnfg.struLevelInfo[1].nViewTotal == 2
            && struCnfg.struLevelInfo[2].nViewTotal == 1)
        {
            str.sprintf("%-10s\t%-22s\t%-22s\t%-22s\t%s  \n", qPrintable(myLan.chute), qPrintable(myLan.upper_layer),
                qPrintable(myLan.mid + "-" + myLan.front), qPrintable(myLan.mid + "-" + myLan.rear),
                qPrintable(myLan.lower_layer)); // 通道 上层/中前/中后/下层
            char materialType[8] = "\0";
            QString strChuteVerTmp[4];//上层/中前/中后/下层
            for (int i = 0; i < struCnfg.struLevelInfo[0].nUnitLevelTotal;i++)
            {
                getVersionMaterialType(struGsh.struVer.sUnit[1][i * 2][1],
                    struGsh.struVer.sUnit[1][i * 2][2],
                    materialType);
                if (struGsh.struVer.sUnit[1][i * 2][1] == 255)
                {
                    strChuteVerTmp[1].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[1].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[1][i * 2][5],
                        struGsh.struVer.sUnit[1][i * 2][4],
                        struGsh.struVer.sUnit[1][i * 2][3],
                        struGsh.struVer.sUnit[1][i * 2][1] & 0x0F,
                        struGsh.struVer.sUnit[1][i * 2][0],
                        materialType);
                }

                getVersionMaterialType(struGsh.struVer.sUnit[1][i * 2 + 1][1],
                    struGsh.struVer.sUnit[1][i * 2 + 1][2],
                    materialType);
                if (struGsh.struVer.sUnit[1][i * 2 + 1][1] == 255)
                {
                    strChuteVerTmp[2].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[2].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[1][i * 2 + 1][5],
                        struGsh.struVer.sUnit[1][i * 2 + 1][4],
                        struGsh.struVer.sUnit[1][i * 2 + 1][3],
                        struGsh.struVer.sUnit[1][i * 2 + 1][1] & 0x0F,
                        struGsh.struVer.sUnit[1][i * 2 + 1][0],
                        materialType);
                }

                getVersionMaterialType(struGsh.struVer.sUnit[0][i][1],
                    struGsh.struVer.sUnit[0][i][2],
                    materialType);
                if (struGsh.struVer.sUnit[0][i][1] == 255)
                {
                    strChuteVerTmp[0].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[0].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[0][i][5],
                        struGsh.struVer.sUnit[0][i][4],
                        struGsh.struVer.sUnit[0][i][3],
                        struGsh.struVer.sUnit[0][i][1] & 0x0F,
                        struGsh.struVer.sUnit[0][i][0],
                        materialType);
                }

                getVersionMaterialType(struGsh.struVer.sUnit[2][i][1],
                    struGsh.struVer.sUnit[2][i][2],
                    materialType);
                if (struGsh.struVer.sUnit[2][i][1] == 255)
                {
                    strChuteVerTmp[3].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[3].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[2][i][5],
                        struGsh.struVer.sUnit[2][i][4],
                        struGsh.struVer.sUnit[2][i][3],
                        struGsh.struVer.sUnit[2][i][1] & 0x0F,
                        struGsh.struVer.sUnit[2][i][0],
                        materialType);
                }

                QString strTmp;
                strTmp.sprintf("   %-10d\t%-22s\t%-22s\t%-22s\t%s  \n",
                    i + 1,//通道从1计数
                    qPrintable(strChuteVerTmp[0]),
                    qPrintable(strChuteVerTmp[1]),
                    qPrintable(strChuteVerTmp[2]),
                    qPrintable(strChuteVerTmp[3]));

                str += strTmp;
            }
        }

        if (struCnfg.struLevelInfo[0].nViewTotal == 1 && struCnfg.struLevelInfo[1].nViewTotal == 1
            && struCnfg.struLevelInfo[2].nViewTotal == 2)
        {
            str.sprintf("%-10s\t%-22s\t%-22s\t%-22s\t%s  \n", qPrintable(myLan.chute), qPrintable(myLan.upper_layer),
                qPrintable(myLan.mid_layer), qPrintable(myLan.lower + "-" + myLan.front),
                qPrintable(myLan.lower + "-" + myLan.rear)); // 通道 上层/中层/下前/下后
            char materialType[8] = "\0";
            QString strChuteVerTmp[4];//上层/中层/下前/下后
            for (int i = 0; i < struCnfg.struLevelInfo[0].nUnitLevelTotal;i++)
            {
                getVersionMaterialType(struGsh.struVer.sUnit[2][i * 2][1],
                    struGsh.struVer.sUnit[2][i * 2][2],
                    materialType);
                if (struGsh.struVer.sUnit[2][i * 2][1] == 255)
                {
                    strChuteVerTmp[2].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[2].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[2][i * 2][5],
                        struGsh.struVer.sUnit[2][i * 2][4],
                        struGsh.struVer.sUnit[2][i * 2][3],
                        struGsh.struVer.sUnit[2][i * 2][1] & 0x0F,
                        struGsh.struVer.sUnit[2][i * 2][0],
                        materialType);
                }

                getVersionMaterialType(struGsh.struVer.sUnit[2][i * 2 + 1][1],
                    struGsh.struVer.sUnit[2][i * 2 + 1][2],
                    materialType);
                if (struGsh.struVer.sUnit[2][i * 2 + 1][1] == 255)
                {
                    strChuteVerTmp[3].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[3].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[2][i * 2 + 1][5],
                        struGsh.struVer.sUnit[2][i * 2 + 1][4],
                        struGsh.struVer.sUnit[2][i * 2 + 1][3],
                        struGsh.struVer.sUnit[2][i * 2 + 1][1] & 0x0F,
                        struGsh.struVer.sUnit[2][i * 2 + 1][0],
                        materialType);
                }

                getVersionMaterialType(struGsh.struVer.sUnit[0][i][1],
                    struGsh.struVer.sUnit[0][i][2],
                    materialType);
                if (struGsh.struVer.sUnit[0][i][1] == 255)
                {
                    strChuteVerTmp[0].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[0].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[0][i][5],
                        struGsh.struVer.sUnit[0][i][4],
                        struGsh.struVer.sUnit[0][i][3],
                        struGsh.struVer.sUnit[0][i][1] & 0x0F,
                        struGsh.struVer.sUnit[0][i][0],
                        materialType);
                }

                getVersionMaterialType(struGsh.struVer.sUnit[1][i][1],
                    struGsh.struVer.sUnit[1][i][2],
                    materialType);
                if (struGsh.struVer.sUnit[1][i][1] == 255)
                {
                    strChuteVerTmp[1].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[1].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[1][i][5],
                        struGsh.struVer.sUnit[1][i][4],
                        struGsh.struVer.sUnit[1][i][3],
                        struGsh.struVer.sUnit[1][i][1] & 0x0F,
                        struGsh.struVer.sUnit[1][i][0],
                        materialType);
                }

                QString strTmp;
                strTmp.sprintf("   %-10d\t%-22s\t%-22s\t%-22s\t%s  \n",
                    i + 1,//通道从1计数
                    qPrintable(strChuteVerTmp[0]),
                    qPrintable(strChuteVerTmp[1]),
                    qPrintable(strChuteVerTmp[2]),
                    qPrintable(strChuteVerTmp[3]));

                str += strTmp;
            }
        }

        if (struCnfg.struLevelInfo[0].nViewTotal == 2 && struCnfg.struLevelInfo[1].nViewTotal == 2
            && struCnfg.struLevelInfo[2].nViewTotal == 1)
        {
            str.sprintf("%-10s\t%-22s\t%-22s\t%-22s\t%-22s\t%s  \n", qPrintable(myLan.chute), qPrintable(myLan.upper + "-" + myLan.front),
                qPrintable(myLan.upper + "-" + myLan.rear), qPrintable(myLan.mid + '-' + myLan.front),
                qPrintable(myLan.mid + "-" + myLan.rear), qPrintable(myLan.lower_layer)); // 通道 上前/上后/中前/中后/下层
            char materialType[8] = "\0";
            QString strChuteVerTmp[5];//上前/上后/中前/中后/下层
            for (int i = 0; i < struCnfg.struLevelInfo[2].nUnitLevelTotal;i++)
            {
                getVersionMaterialType(struGsh.struVer.sUnit[0][i * 2][1],
                    struGsh.struVer.sUnit[0][i * 2][2],
                    materialType);
                if (struGsh.struVer.sUnit[0][i * 2][1] == 255)
                {
                    strChuteVerTmp[0].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[0].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[0][i * 2][5],
                        struGsh.struVer.sUnit[0][i * 2][4],
                        struGsh.struVer.sUnit[0][i * 2][3],
                        struGsh.struVer.sUnit[0][i * 2][1] & 0x0F,
                        struGsh.struVer.sUnit[0][i * 2][0],
                        materialType);
                }

                getVersionMaterialType(struGsh.struVer.sUnit[0][i * 2 + 1][1],
                    struGsh.struVer.sUnit[0][i * 2 + 1][2],
                    materialType);
                if (struGsh.struVer.sUnit[0][i * 2 + 1][1] == 255)
                {
                    strChuteVerTmp[1].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[1].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[0][i * 2 + 1][5],
                        struGsh.struVer.sUnit[0][i * 2 + 1][4],
                        struGsh.struVer.sUnit[0][i * 2 + 1][3],
                        struGsh.struVer.sUnit[0][i * 2 + 1][1] & 0x0F,
                        struGsh.struVer.sUnit[0][i * 2 + 1][0],
                        materialType);
                }

                getVersionMaterialType(struGsh.struVer.sUnit[1][i * 2][1],
                    struGsh.struVer.sUnit[1][i * 2][2],
                    materialType);
                if (struGsh.struVer.sUnit[1][i * 2][1] == 255)
                {
                    strChuteVerTmp[2].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[2].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[1][i * 2][5],
                        struGsh.struVer.sUnit[1][i * 2][4],
                        struGsh.struVer.sUnit[1][i * 2][3],
                        struGsh.struVer.sUnit[1][i * 2][1] & 0x0F,
                        struGsh.struVer.sUnit[1][i * 2][0],
                        materialType);
                }

                getVersionMaterialType(struGsh.struVer.sUnit[1][i * 2 + 1][1],
                    struGsh.struVer.sUnit[1][i * 2 + 1][2],
                    materialType);
                if (struGsh.struVer.sUnit[1][i * 2 + 1][1] == 255)
                {
                    strChuteVerTmp[3].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[3].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[1][i * 2 + 1][5],
                        struGsh.struVer.sUnit[1][i * 2 + 1][4],
                        struGsh.struVer.sUnit[1][i * 2 + 1][3],
                        struGsh.struVer.sUnit[1][i * 2 + 1][1] & 0x0F,
                        struGsh.struVer.sUnit[1][i * 2 + 1][0],
                        materialType);
                }

                getVersionMaterialType(struGsh.struVer.sUnit[2][i][1],
                    struGsh.struVer.sUnit[2][i][2],
                    materialType);
                if (struGsh.struVer.sUnit[2][i][1] == 255)
                {
                    strChuteVerTmp[4].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[4].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[2][i][5],
                        struGsh.struVer.sUnit[2][i][4],
                        struGsh.struVer.sUnit[2][i][3],
                        struGsh.struVer.sUnit[2][i][1] & 0x0F,
                        struGsh.struVer.sUnit[2][i][0],
                        materialType);
                }

                QString strTmp;

                strTmp.sprintf("   %-10d\t%-22s\t%-22s\t%-22s\t%-22s\t%s  \n",
                    i + 1,//通道从1计数
                    qPrintable(strChuteVerTmp[0]),
                    qPrintable(strChuteVerTmp[1]),
                    qPrintable(strChuteVerTmp[2]),
                    qPrintable(strChuteVerTmp[3]),
                    qPrintable(strChuteVerTmp[4]));

                str += strTmp;

            }

        }

        if (struCnfg.struLevelInfo[0].nViewTotal == 2 && struCnfg.struLevelInfo[1].nViewTotal == 1
            && struCnfg.struLevelInfo[2].nViewTotal == 2)
        {
            str.sprintf("%-10s\t%-22s\t%-22s\t%-22s\t%-22s\t%s  \n", qPrintable(myLan.chute), qPrintable(myLan.upper + "-" + myLan.front),
                qPrintable(myLan.upper + "-" + myLan.rear), qPrintable(myLan.mid_layer),
                qPrintable(myLan.lower + "-" + myLan.front), qPrintable(myLan.lower + "-" + myLan.rear)); // 通道 上前/上后/中层/下前/下后
            char materialType[8] = "\0";
            QString strChuteVerTmp[5];//上前/上后/中层/下前/下后
            for (int i = 0; i < struCnfg.struLevelInfo[1].nUnitLevelTotal;i++)
            {
                getVersionMaterialType(struGsh.struVer.sUnit[0][i * 2][1],
                    struGsh.struVer.sUnit[0][i * 2][2],
                    materialType);
                if (struGsh.struVer.sUnit[0][i * 2][1] == 255)
                {
                    strChuteVerTmp[0].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[0].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[0][i * 2][5],
                        struGsh.struVer.sUnit[0][i * 2][4],
                        struGsh.struVer.sUnit[0][i * 2][3],
                        struGsh.struVer.sUnit[0][i * 2][1] & 0x0F,
                        struGsh.struVer.sUnit[0][i * 2][0],
                        materialType);
                }

                getVersionMaterialType(struGsh.struVer.sUnit[0][i * 2 + 1][1],
                    struGsh.struVer.sUnit[0][i * 2 + 1][2],
                    materialType);
                if (struGsh.struVer.sUnit[0][i * 2 + 1][1] == 255)
                {
                    strChuteVerTmp[1].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[1].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[0][i * 2 + 1][5],
                        struGsh.struVer.sUnit[0][i * 2 + 1][4],
                        struGsh.struVer.sUnit[0][i * 2 + 1][3],
                        struGsh.struVer.sUnit[0][i * 2 + 1][1] & 0x0F,
                        struGsh.struVer.sUnit[0][i * 2 + 1][0],
                        materialType);
                }

                getVersionMaterialType(struGsh.struVer.sUnit[2][i * 2][1],
                    struGsh.struVer.sUnit[2][i * 2][2],
                    materialType);
                if (struGsh.struVer.sUnit[2][i * 2][1] == 255)
                {
                    strChuteVerTmp[3].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[3].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[2][i * 2][5],
                        struGsh.struVer.sUnit[2][i * 2][4],
                        struGsh.struVer.sUnit[2][i * 2][3],
                        struGsh.struVer.sUnit[2][i * 2][1] & 0x0F,
                        struGsh.struVer.sUnit[2][i * 2][0],
                        materialType);
                }

                getVersionMaterialType(struGsh.struVer.sUnit[2][i * 2 + 1][1],
                    struGsh.struVer.sUnit[2][i * 2 + 1][2],
                    materialType);
                if (struGsh.struVer.sUnit[2][i * 2 + 1][1] == 255)
                {
                    strChuteVerTmp[4].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[4].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[2][i * 2 + 1][5],
                        struGsh.struVer.sUnit[2][i * 2 + 1][4],
                        struGsh.struVer.sUnit[2][i * 2 + 1][3],
                        struGsh.struVer.sUnit[2][i * 2 + 1][1] & 0x0F,
                        struGsh.struVer.sUnit[2][i * 2 + 1][0],
                        materialType);
                }

                getVersionMaterialType(struGsh.struVer.sUnit[1][i][1],
                    struGsh.struVer.sUnit[1][i][2],
                    materialType);
                if (struGsh.struVer.sUnit[1][i][1] == 255)
                {
                    strChuteVerTmp[2].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[2].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[1][i][5],
                        struGsh.struVer.sUnit[1][i][4],
                        struGsh.struVer.sUnit[1][i][3],
                        struGsh.struVer.sUnit[1][i][1] & 0x0F,
                        struGsh.struVer.sUnit[1][i][0],
                        materialType);
                }

                QString strTmp;

                strTmp.sprintf("   %-10d\t%-22s\t%-22s\t%-22s\t%-22s\t%s  \n",
                    i + 1,//通道从1计数
                    qPrintable(strChuteVerTmp[0]),
                    qPrintable(strChuteVerTmp[1]),
                    qPrintable(strChuteVerTmp[2]),
                    qPrintable(strChuteVerTmp[3]),
                    qPrintable(strChuteVerTmp[4]));

                str += strTmp;

            }

        }

        if (struCnfg.struLevelInfo[0].nViewTotal == 1 && struCnfg.struLevelInfo[1].nViewTotal == 2
            && struCnfg.struLevelInfo[2].nViewTotal == 2)
        {
            str.sprintf("%-10s\t%-22s\t%-22s\t%-22s\t%-22s\t%s  \n", qPrintable(myLan.chute), qPrintable(myLan.upper_layer),
                qPrintable(myLan.mid + "-" + myLan.front), qPrintable(myLan.mid + "-" + myLan.rear),
                qPrintable(myLan.lower + "-" + myLan.front), qPrintable(myLan.lower + "-" + myLan.rear)); // 通道 上层/中前/中后/下前/下后
            char materialType[8] = "\0";
            QString strChuteVerTmp[5];//上层/中前/中后/下前/下后
            for (int i = 0; i < struCnfg.struLevelInfo[0].nUnitLevelTotal;i++)
            {
                getVersionMaterialType(struGsh.struVer.sUnit[1][i * 2][1],
                    struGsh.struVer.sUnit[1][i * 2][2],
                    materialType);
                if (struGsh.struVer.sUnit[1][i * 2][1] == 255)
                {
                    strChuteVerTmp[1].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[1].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[1][i * 2][5],
                        struGsh.struVer.sUnit[1][i * 2][4],
                        struGsh.struVer.sUnit[1][i * 2][3],
                        struGsh.struVer.sUnit[1][i * 2][1] & 0x0F,
                        struGsh.struVer.sUnit[1][i * 2][0],
                        materialType);
                }

                getVersionMaterialType(struGsh.struVer.sUnit[1][i * 2 + 1][1],
                    struGsh.struVer.sUnit[1][i * 2 + 1][2],
                    materialType);
                if (struGsh.struVer.sUnit[1][i * 2 + 1][1] == 255)
                {
                    strChuteVerTmp[2].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[2].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[1][i * 2 + 1][5],
                        struGsh.struVer.sUnit[1][i * 2 + 1][4],
                        struGsh.struVer.sUnit[1][i * 2 + 1][3],
                        struGsh.struVer.sUnit[1][i * 2 + 1][1] & 0x0F,
                        struGsh.struVer.sUnit[1][i * 2 + 1][0],
                        materialType);
                }

                getVersionMaterialType(struGsh.struVer.sUnit[2][i * 2][1],
                    struGsh.struVer.sUnit[2][i * 2][2],
                    materialType);
                if (struGsh.struVer.sUnit[2][i * 2][1] == 255)
                {
                    strChuteVerTmp[3].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[3].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[2][i * 2][5],
                        struGsh.struVer.sUnit[2][i * 2][4],
                        struGsh.struVer.sUnit[2][i * 2][3],
                        struGsh.struVer.sUnit[2][i * 2][1] & 0x0F,
                        struGsh.struVer.sUnit[2][i * 2][0],
                        materialType);
                }

                getVersionMaterialType(struGsh.struVer.sUnit[2][i * 2 + 1][1],
                    struGsh.struVer.sUnit[2][i * 2 + 1][2],
                    materialType);
                if (struGsh.struVer.sUnit[2][i * 2 + 1][1] == 255)
                {
                    strChuteVerTmp[4].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[4].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[2][i * 2 + 1][5],
                        struGsh.struVer.sUnit[2][i * 2 + 1][4],
                        struGsh.struVer.sUnit[2][i * 2 + 1][3],
                        struGsh.struVer.sUnit[2][i * 2 + 1][1] & 0x0F,
                        struGsh.struVer.sUnit[2][i * 2 + 1][0],
                        materialType);
                }

                getVersionMaterialType(struGsh.struVer.sUnit[0][i][1],
                    struGsh.struVer.sUnit[0][i][2],
                    materialType);
                if (struGsh.struVer.sUnit[0][i][1] == 255)
                {
                    strChuteVerTmp[0].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[0].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[0][i][5],
                        struGsh.struVer.sUnit[0][i][4],
                        struGsh.struVer.sUnit[0][i][3],
                        struGsh.struVer.sUnit[0][i][1] & 0x0F,
                        struGsh.struVer.sUnit[0][i][0],
                        materialType);
                }

                QString strTmp;

                strTmp.sprintf("   %-10d\t%-22s\t%-22s\t%-22s\t%-22s\t%s  \n",
                    i + 1,//通道从1计数
                    qPrintable(strChuteVerTmp[0]),
                    qPrintable(strChuteVerTmp[1]),
                    qPrintable(strChuteVerTmp[2]),
                    qPrintable(strChuteVerTmp[3]),
                    qPrintable(strChuteVerTmp[4]));

                str += strTmp;

            }

        }

        if (struCnfg.struLevelInfo[0].nViewTotal == 2 && struCnfg.struLevelInfo[1].nViewTotal == 2
            && struCnfg.struLevelInfo[2].nViewTotal == 2)
        {
            str.sprintf("%-10s\t%-22s\t%-22s\t%-22s\t%-22s\t%-22s\t%s  \n", qPrintable(myLan.chute),
                qPrintable(myLan.upper + "-" + myLan.front), qPrintable(myLan.upper + "-" + myLan.rear),
                qPrintable(myLan.mid + "-" + myLan.front), qPrintable(myLan.mid + "-" + myLan.rear),
                qPrintable(myLan.lower + "-" + myLan.front), qPrintable(myLan.lower + "-" + myLan.rear)); // 通道 上前/上后/中前/中后/下前/下后
            char materialType[8] = "\0";
            QString strChuteVerTmp[6];//上前/上后/中前/中后/下前/下后
            QString strTmp;
            for (int i = 0; i < struCnfg.struLevelInfo[0].nUnitLevelTotal / 2;i++)
            {
                for (int j = 0; j < struCnfg.nLevelTotal; j++)
                {

                    getVersionMaterialType(struGsh.struVer.sUnit[j][i * 2][1],
                        struGsh.struVer.sUnit[j][i * 2][2],
                        materialType);
                    if (struGsh.struVer.sUnit[j][i * 2][1] == 255)
                    {
                        strChuteVerTmp[2 * j].sprintf("%s", "NULL");
                    }
                    else
                    {
                        strChuteVerTmp[2 * j].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                            struGsh.struVer.sUnit[j][i * 2][5],
                            struGsh.struVer.sUnit[j][i * 2][4],
                            struGsh.struVer.sUnit[j][i * 2][3],
                            struGsh.struVer.sUnit[j][i * 2][1] & 0x0F,
                            struGsh.struVer.sUnit[j][i * 2][0],
                            materialType);
                    }
                    getVersionMaterialType(struGsh.struVer.sUnit[j][i * 2 + 1][1],
                        struGsh.struVer.sUnit[j][i * 2 + 1][2],
                        materialType);
                    if (struGsh.struVer.sUnit[j][i * 2 + 1][1] == 255)
                    {
                        strChuteVerTmp[2 * j + 1].sprintf("%s", "NULL");
                    }
                    else
                    {
                        strChuteVerTmp[2 * j + 1].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                            struGsh.struVer.sUnit[j][i * 2 + 1][5],
                            struGsh.struVer.sUnit[j][i * 2 + 1][4],
                            struGsh.struVer.sUnit[j][i * 2 + 1][3],
                            struGsh.struVer.sUnit[j][i * 2 + 1][1] & 0x0F,
                            struGsh.struVer.sUnit[j][i * 2 + 1][0],
                            materialType);
                    }

                }
                strTmp.sprintf("   %-10d\t%-22s\t%-22s\t%-22s\t%-22s\t%-22s\t%s  \n",
                    i + 1,//通道从1计数
                    qPrintable(strChuteVerTmp[0]),
                    qPrintable(strChuteVerTmp[1]),
                    qPrintable(strChuteVerTmp[2]),
                    qPrintable(strChuteVerTmp[3]),
                    qPrintable(strChuteVerTmp[4]),
                    qPrintable(strChuteVerTmp[5]));

                str += strTmp;
            }

        }


    }
    else
    {

        if (struCnfg.struLevelInfo[0].nViewTotal == 1 && struCnfg.struLevelInfo[1].nViewTotal == 1)
        {
            str.sprintf("%-10s\t%-22s\t%s  \n", qPrintable(myLan.chute), qPrintable(myLan.upper_layer),
                qPrintable(myLan.lower_layer)); // 通道 上层/下层
            for (int i = 0; i < struCnfg.struLevelInfo[0].nUnitLevelTotal; i++)
            {
                char materialType[8] = "\0";
                QString strChuteVerTmp[2];// 上层下层

                for (int j = 0; j < struCnfg.nLevelTotal; j++)
                {
                    getVersionMaterialType(struGsh.struVer.sUnit[j][i][1],
                        struGsh.struVer.sUnit[j][i][2],
                        materialType);
                    if (struGsh.struVer.sUnit[j][i][1] == 255)
                    {
                        strChuteVerTmp[j].sprintf("%s", "NULL");
                    }
                    else
                    {
                        strChuteVerTmp[j].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                            struGsh.struVer.sUnit[j][i][5],
                            struGsh.struVer.sUnit[j][i][4],
                            struGsh.struVer.sUnit[j][i][3],
                            struGsh.struVer.sUnit[j][i][1] & 0x0F,
                            struGsh.struVer.sUnit[j][i][0],
                            materialType);
                    }
                }
                QString strTmp;

                strTmp.sprintf("   %-10d\t%-22s\t%s  \n",
                    i + 1,//通道从1计数
                    qPrintable(strChuteVerTmp[0]),
                    qPrintable(strChuteVerTmp[1]));

                str += strTmp;
            }
        }

        if (struCnfg.struLevelInfo[0].nViewTotal == 2 && struCnfg.struLevelInfo[1].nViewTotal == 1)
        {
            str.sprintf("%-10s\t%-22s\t%-22s\t%s  \n", qPrintable(myLan.chute), qPrintable(myLan.upper + "-" + myLan.front),
                qPrintable(myLan.upper + "-" + myLan.rear), qPrintable(myLan.lower_layer)); // 通道 上前/上后/下层
            char materialType[8] = "\0";
            QString strChuteVerTmp[3];//上前/上后/下层
            for (int i = 0; i < struCnfg.struLevelInfo[1].nUnitLevelTotal;i++)
            {
                getVersionMaterialType(struGsh.struVer.sUnit[0][i * 2][1],
                    struGsh.struVer.sUnit[0][i * 2][2],
                    materialType);
                if (struGsh.struVer.sUnit[0][i * 2][1] == 255)
                {
                    strChuteVerTmp[0].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[0].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[0][i * 2][5],
                        struGsh.struVer.sUnit[0][i * 2][4],
                        struGsh.struVer.sUnit[0][i * 2][3],
                        struGsh.struVer.sUnit[0][i * 2][1] & 0x0F,
                        struGsh.struVer.sUnit[0][i * 2][0],
                        materialType);
                }

                getVersionMaterialType(struGsh.struVer.sUnit[0][i * 2 + 1][1],
                    struGsh.struVer.sUnit[0][i * 2 + 1][2],
                    materialType);
                if (struGsh.struVer.sUnit[0][i * 2 + 1][1] == 255)
                {
                    strChuteVerTmp[1].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[1].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[0][i * 2 + 1][5],
                        struGsh.struVer.sUnit[0][i * 2 + 1][4],
                        struGsh.struVer.sUnit[0][i * 2 + 1][3],
                        struGsh.struVer.sUnit[0][i * 2 + 1][1] & 0x0F,
                        struGsh.struVer.sUnit[0][i * 2 + 1][0],
                        materialType);
                }

                for (int j = 1; j < struCnfg.nLevelTotal; j++)
                {
                    getVersionMaterialType(struGsh.struVer.sUnit[j][i][1],
                        struGsh.struVer.sUnit[j][i][2],
                        materialType);
                    if (struGsh.struVer.sUnit[j][i][1] == 255)
                    {
                        strChuteVerTmp[j + 1].sprintf("%s", "NULL");
                    }
                    else
                    {
                        strChuteVerTmp[j + 1].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                            struGsh.struVer.sUnit[j][i][5],
                            struGsh.struVer.sUnit[j][i][4],
                            struGsh.struVer.sUnit[j][i][3],
                            struGsh.struVer.sUnit[j][i][1] & 0x0F,
                            struGsh.struVer.sUnit[j][i][0],
                            materialType);
                    }
                }
                QString strTmp;

                strTmp.sprintf("   %-10d\t%-22s\t%-22s\t%s  \n",
                    i + 1,//通道从1计数
                    qPrintable(strChuteVerTmp[0]),
                    qPrintable(strChuteVerTmp[1]),
                    qPrintable(strChuteVerTmp[2]));

                str += strTmp;

            }

        }

        if (struCnfg.struLevelInfo[0].nViewTotal == 1 && struCnfg.struLevelInfo[1].nViewTotal == 2)
        {
            str.sprintf("%-10s\t%-22s\t%-22s\t%s  \n", qPrintable(myLan.chute), qPrintable(myLan.upper_layer),
                qPrintable(myLan.lower + "-" + myLan.front), qPrintable(myLan.lower + "-" + myLan.rear)); // 通道 上层/下前/下后
            char materialType[8] = "\0";
            QString strChuteVerTmp[4];//上层/下前/下后
            for (int i = 0; i < struCnfg.struLevelInfo[0].nUnitLevelTotal;i++)
            {
                getVersionMaterialType(struGsh.struVer.sUnit[1][i * 2][1],
                    struGsh.struVer.sUnit[1][i * 2][2],
                    materialType);
                if (struGsh.struVer.sUnit[1][i * 2][1] == 255)
                {
                    strChuteVerTmp[1].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[1].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[1][i * 2][5],
                        struGsh.struVer.sUnit[1][i * 2][4],
                        struGsh.struVer.sUnit[1][i * 2][3],
                        struGsh.struVer.sUnit[1][i * 2][1] & 0x0F,
                        struGsh.struVer.sUnit[1][i * 2][0],
                        materialType);
                }

                getVersionMaterialType(struGsh.struVer.sUnit[1][i * 2 + 1][1],
                    struGsh.struVer.sUnit[1][i * 2 + 1][2],
                    materialType);
                if (struGsh.struVer.sUnit[1][i * 2 + 1][1] == 255)
                {
                    strChuteVerTmp[2].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[2].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[1][i * 2 + 1][5],
                        struGsh.struVer.sUnit[1][i * 2 + 1][4],
                        struGsh.struVer.sUnit[1][i * 2 + 1][3],
                        struGsh.struVer.sUnit[1][i * 2 + 1][1] & 0x0F,
                        struGsh.struVer.sUnit[1][i * 2 + 1][0],
                        materialType);
                }

                getVersionMaterialType(struGsh.struVer.sUnit[0][i][1],
                    struGsh.struVer.sUnit[0][i][2],
                    materialType);
                if (struGsh.struVer.sUnit[0][i][1] == 255)
                {
                    strChuteVerTmp[0].sprintf("%s", "NULL");
                }
                else
                {
                    strChuteVerTmp[0].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                        struGsh.struVer.sUnit[0][i][5],
                        struGsh.struVer.sUnit[0][i][4],
                        struGsh.struVer.sUnit[0][i][3],
                        struGsh.struVer.sUnit[0][i][1] & 0x0F,
                        struGsh.struVer.sUnit[0][i][0],
                        materialType);
                }

                QString strTmp;

                strTmp.sprintf("   %-10d\t%-22s\t%-22s\t%s  \n",
                    i + 1,//通道从1计数
                    qPrintable(strChuteVerTmp[0]),
                    qPrintable(strChuteVerTmp[1]),
                    qPrintable(strChuteVerTmp[2]));

                str += strTmp;

            }

        }

        if (struCnfg.struLevelInfo[0].nViewTotal == 2 && struCnfg.struLevelInfo[1].nViewTotal == 2)
        {
            str.sprintf("%-10s\t%-22s\t%-22s\t%-22s\t%s  \n", qPrintable(myLan.chute),
                qPrintable(myLan.upper + "-" + myLan.front), qPrintable(myLan.upper + "-" + myLan.rear),
                qPrintable(myLan.lower + "-" + myLan.front), qPrintable(myLan.lower + "-" + myLan.rear)); // 通道 上前/上后/下前/下后
            char materialType[8] = "\0";
            QString strChuteVerTmp[4];//上前/上后/下前/下后
            QString strTmp;
            for (int i = 0; i < struCnfg.struLevelInfo[0].nUnitLevelTotal / 2;i++)
            {
                for (int j = 0; j < struCnfg.nLevelTotal; j++)
                {

                    getVersionMaterialType(struGsh.struVer.sUnit[j][i * 2][1],
                        struGsh.struVer.sUnit[j][i * 2][2],
                        materialType);
                    if (struGsh.struVer.sUnit[j][i * 2][1] == 255)
                    {
                        strChuteVerTmp[2 * j].sprintf("%s", "NULL");
                    }
                    else
                    {
                        strChuteVerTmp[2 * j].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                            struGsh.struVer.sUnit[j][i * 2][5],
                            struGsh.struVer.sUnit[j][i * 2][4],
                            struGsh.struVer.sUnit[j][i * 2][3],
                            struGsh.struVer.sUnit[j][i * 2][1] & 0x0F,
                            struGsh.struVer.sUnit[j][i * 2][0],
                            materialType);
                    }

                    getVersionMaterialType(struGsh.struVer.sUnit[j][i * 2 + 1][1],
                        struGsh.struVer.sUnit[j][i * 2 + 1][2],
                        materialType);
                    if (struGsh.struVer.sUnit[j][i * 2 + 1][1] == 255)
                    {
                        strChuteVerTmp[2 * j + 1].sprintf("%s", "NULL");
                    }
                    else
                    {
                        strChuteVerTmp[2 * j + 1].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                            struGsh.struVer.sUnit[j][i * 2 + 1][5],
                            struGsh.struVer.sUnit[j][i * 2 + 1][4],
                            struGsh.struVer.sUnit[j][i * 2 + 1][3],
                            struGsh.struVer.sUnit[j][i * 2 + 1][1] & 0x0F,
                            struGsh.struVer.sUnit[j][i * 2 + 1][0],
                            materialType);
                    }

                }

                strTmp.sprintf("   %-10d\t%-22s\t%-22s\t%-22s\t%s  \n",
                    i + 1,//通道从1计数
                    qPrintable(strChuteVerTmp[0]),
                    qPrintable(strChuteVerTmp[1]),
                    qPrintable(strChuteVerTmp[2]),
                    qPrintable(strChuteVerTmp[3]));

                str += strTmp;

            }

        }
    }


    m_textEdit->setText(str);

}

/* 更新LD机型前置板版本 */
void StatusInfoPage::versionUpdateCameraLD()
{
    QString str;
    /* 通道 相机 只有一层 */
    str.sprintf("%-10s\t%-18s\t\n", qPrintable(myLan.chute), qPrintable(myLan.color_camera));

    for (int i = 0; i < struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal; i++)
    {
        char materialType[8] = "\0";
        QString strChuteVerTmp;

        getVersionMaterialType(struGsh.struVer.sUnit[ONE_LEVEL][i][1],
            struGsh.struVer.sUnit[ONE_LEVEL][i][2],
            materialType);
        if (struGsh.struVer.sUnit[ONE_LEVEL][i][1] == 255)
        {
            strChuteVerTmp.sprintf("%s", "NULL");
        }
        else
        {
            strChuteVerTmp.sprintf("50%02d%02d%02d_V%d.%02d_%s",
                struGsh.struVer.sUnit[ONE_LEVEL][i][5],
                struGsh.struVer.sUnit[ONE_LEVEL][i][4],
                struGsh.struVer.sUnit[ONE_LEVEL][i][3],
                struGsh.struVer.sUnit[ONE_LEVEL][i][1] & 0x0F,
                struGsh.struVer.sUnit[ONE_LEVEL][i][0],
                materialType);
        }

        QString strTmp;
        strTmp.sprintf("   %-7d\t%s\n",
            i + 1,//通道从1计数
            qPrintable(strChuteVerTmp));
        str += strTmp;
    }
    m_textEdit->setText(str);
}

/* 更新LDS机型前置板版本 */
void StatusInfoPage::versionUpdateCameraLDS()
{
    QString str;
    str.sprintf("%-10s\t%-18s\t%s\n", qPrintable(myLan.chute), qPrintable(myLan.upper_layer),
        qPrintable(myLan.lower_layer));//通道 上层 下层

    for (int i = 0; i < struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal; i++)
    {
        char materialType[8] = "\0";
        QString strChuteVerTmp[2];// 上层、下层

        for (int j = 0; j < struCnfg.nLevelTotal; j++)
        {
            getVersionMaterialType(struGsh.struVer.sUnit[j][i][1],
                struGsh.struVer.sUnit[j][i][2],
                materialType);
            if (struGsh.struVer.sUnit[j][i][1] == 255)
            {
                strChuteVerTmp[j].sprintf("%s", "NULL");
            }
            else
            {
                strChuteVerTmp[j].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                    struGsh.struVer.sUnit[j][i][5],
                    struGsh.struVer.sUnit[j][i][4],
                    struGsh.struVer.sUnit[j][i][3],
                    struGsh.struVer.sUnit[j][i][1] & 0x0F,
                    struGsh.struVer.sUnit[j][i][0],
                    materialType);
            }
        }

        QString strTmp;
        strTmp.sprintf("   %-7d\t%-18s\t%s\n",
            i + 1,//通道从1计数
            qPrintable(strChuteVerTmp[0]),
            qPrintable(strChuteVerTmp[1]));
        str += strTmp;
    }
    m_textEdit->setText(str);
}

void StatusInfoPage::versionUpdateCameraLDS2()
{
    QString str;    //通道 上层前 上层后 下层前 下层后
    str.sprintf("%-10s\t%-18s\t%-18s\t%-18s\t%s\n", qPrintable(myLan.chute), qPrintable(myLan.upper_layer + "-" + myLan.upper),
        qPrintable(myLan.upper_layer + "-" + myLan.lower), qPrintable(myLan.lower_layer + "-" + myLan.upper), qPrintable(myLan.lower_layer + "-" + myLan.lower));

    for (int i = 0; i < struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal / 2; i++)
    {
        char materialType[8] = "\0";
        QString strChuteVerTmp[4];// 上层前 上层后 下层前 下层后
        for (int j = 0; j < 4; j++)
        {
            getVersionMaterialType(struGsh.struVer.sUnit[j / 2][i * 2 + j % 2][1],
                struGsh.struVer.sUnit[j / 2][i * 2 + j % 2][2],
                materialType);
            if (struGsh.struVer.sUnit[j / 2][i * 2 + j % 2][1] == 255)
            {
                strChuteVerTmp[j].sprintf("%s", "NULL");
            }
            else
            {
                strChuteVerTmp[j].sprintf("50%02d%02d%02d_V%d.%02d_%s",
                    struGsh.struVer.sUnit[j / 2][i * 2 + j % 2][5],
                    struGsh.struVer.sUnit[j / 2][i * 2 + j % 2][4],
                    struGsh.struVer.sUnit[j / 2][i * 2 + j % 2][3],
                    struGsh.struVer.sUnit[j / 2][i * 2 + j % 2][1] & 0x0F,
                    struGsh.struVer.sUnit[j / 2][i * 2 + j % 2][0],
                    materialType);
            }
        }

        QString strTmp;
        strTmp.sprintf("   %-7d\t%-18s\t%-18s\t%-18s\t%s\n",
            i + 1,//通道从1计数
            qPrintable(strChuteVerTmp[0]),
            qPrintable(strChuteVerTmp[1]),
            qPrintable(strChuteVerTmp[2]),
            qPrintable(strChuteVerTmp[3]));
        str += strTmp;
    }
    m_textEdit->setText(str);
}

/* 更新CF机型前置板版本 */
void StatusInfoPage::versionUpdateCameraCF()
{
    QString str;

    constexpr int WIDTH_MIN_IDX = 6;
    constexpr int WIDTH_MAX_IDX = 24;
    str = myLan.chute.leftJustified(WIDTH_MIN_IDX, QChar(' '));

    if (struCnfe.nDerivedDevType & 0x0001)
    {
        str += myLan.front_view.leftJustified(WIDTH_MAX_IDX, QChar(' '));
    }
    if (struCnfe.nDerivedDevType & 0x0002)
    {
        str += myLan.rear_view.leftJustified(WIDTH_MAX_IDX, QChar(' '));
    }

    /* AI 列是否显示：方案启用 AI，或开机自检开启（check_ai），二者满足其一即查询/显示 AI 版本 */
    const bool showAiVer = struCnfp.enableAi || myFlow.isAiCheckEnabled();

    if (showAiVer)
    {
        QString tmp1 = "AI" + myLan.front_view;
        str += tmp1.leftJustified(WIDTH_MAX_IDX, QChar(' '));
        QString tmp2 = "AI" + myLan.rear_view;
        str += tmp2.leftJustified(WIDTH_MAX_IDX, QChar(' '));
    }

    if ((struCnfe.nDerivedDevType & 0x01000100) == 0x01000100)
    {
        QString tmp1 = myLan.infra + "-" + myLan.front;
        str += tmp1.leftJustified(WIDTH_MAX_IDX, QChar(' '));
    }
    if ((struCnfe.nDerivedDevType & 0x01000200) == 0x01000200)
    {
        QString tmp1 = myLan.infra + "-" + myLan.rear;
        str += tmp1.leftJustified(WIDTH_MAX_IDX, QChar(' '));
    }
    str += "\n";

    int versionFlag = 0;

    if (struCnfc.nSensorPixelLevel[0] == SENSOR_PIXELS_1024)
    {
        versionFlag = 0;

    }
    else  if (struCnfc.nSensorPixelLevel[0] == SENSOR_PIXELS_2048)
    {
        versionFlag = 1;
    }

    for (int i = 0; i < struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal / 2; i++)
    {
        char materialType[8] = "\0";
        QString strChuteVerTmp[4];   // 前视、后视、红外-前、红外-后

        getVersionMaterialType(struGsh.struVer.sUnit[ONE_LEVEL][i * 2][1],
            struGsh.struVer.sUnit[ONE_LEVEL][i * 2][2],
            materialType);
        if (struGsh.struVer.sUnit[ONE_LEVEL][i * 2][1] == 255)
        {
            strChuteVerTmp[0] = QString("NULL").leftJustified(WIDTH_MAX_IDX, QChar(' '));

        }
        else
        {
            if (versionFlag == 0)
            {
                strChuteVerTmp[0] = QString("V1.00_1").leftJustified(WIDTH_MAX_IDX, QChar(' '));
            }
            if (versionFlag == 1)
            {
                strChuteVerTmp[0] = QString("V1.00_2").leftJustified(WIDTH_MAX_IDX, QChar(' '));
            }

        }

        getVersionMaterialType(struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][1],
            struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][2],
            materialType);
        if (struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][1] == 255)
        {
            strChuteVerTmp[1] = QString("NULL").leftJustified(WIDTH_MAX_IDX, QChar(' '));

        }
        else
        {
            if (versionFlag == 0)
            {
                strChuteVerTmp[1] = QString("V1.00_1").leftJustified(WIDTH_MAX_IDX, QChar(' '));
            }
            if (versionFlag == 1)
            {
                strChuteVerTmp[1] = QString("V1.00_2").leftJustified(WIDTH_MAX_IDX, QChar(' '));
            }
        }



        QString strTmp;
        if (!(struCnfe.nDerivedDevType & 0x0001))
        {
            strChuteVerTmp[0] = QString("").leftJustified(WIDTH_MAX_IDX, QChar(' '));
        }
        if (!(struCnfe.nDerivedDevType & 0x0002))
        {
            strChuteVerTmp[1] = QString("").leftJustified(WIDTH_MAX_IDX, QChar(' '));
        }
        if ((struCnfe.nDerivedDevType & 0x01000100) != 0x01000100)
        {
            strChuteVerTmp[2] = QString("").leftJustified(WIDTH_MAX_IDX, QChar(' '));
        }
        if ((struCnfe.nDerivedDevType & 0x01000200) != 0x01000200)
        {
            strChuteVerTmp[3] = QString("").leftJustified(WIDTH_MAX_IDX, QChar(' '));
        }

        if (showAiVer)
        {
            int ai_idx = i * 2;
            LOG_INFO_STM("i:" << ai_idx << ", ai version:" << struGsh.aiResult[ai_idx].toStdString()
                << ", i + 1:" << ai_idx + 1 << ", ai version:" << struGsh.aiResult[ai_idx + 1].toStdString());
            if (struGsh.aiResult[ai_idx] == QString(""))
            {
                strChuteVerTmp[2] = QString("NULL").leftJustified(WIDTH_MAX_IDX, QChar(' '));
            }
            else
            {
                strChuteVerTmp[2] = struGsh.aiResult[ai_idx].leftJustified(WIDTH_MAX_IDX, QChar(' '));
            }

            if (struGsh.aiResult[ai_idx + 1] == QString(""))
            {
                strChuteVerTmp[3] = QString("NULL").leftJustified(WIDTH_MAX_IDX, QChar(' '));
            }
            else
            {
                strChuteVerTmp[3] = struGsh.aiResult[ai_idx + 1].leftJustified(WIDTH_MAX_IDX, QChar(' '));
            }
        }

        str += QString("   %1 %2%3%4%5\n")
            .arg(QString::number(i + 1).leftJustified(WIDTH_MIN_IDX, ' '))
            .arg(strChuteVerTmp[0])     // 前视
            .arg(strChuteVerTmp[1])     // 后视
            .arg(strChuteVerTmp[2])     // AI前
            .arg(strChuteVerTmp[3]);    // AI后

    }
    m_textEdit->setText(str);
}

/* 更新LD2机型前置板版本 */
void StatusInfoPage::versionUpdateCameraLD2()
{
    QString str;
    str.sprintf("%-10s\t%-18s\t%s\n", qPrintable(myLan.chute), qPrintable(myLan.upper_view),
        qPrintable(myLan.lower_view));  // 上视、下视

    for (int i = 0; i < struCnfg.struLevelInfo[ONE_LEVEL].nUnitLevelTotal / 2; i++)
    {
        char materialType[8] = "\0";
        QString strChuteVerTmp[3];          // 上视、下视、红外

        getVersionMaterialType(struGsh.struVer.sUnit[ONE_LEVEL][i * 2][1],
            struGsh.struVer.sUnit[ONE_LEVEL][i * 2][2],
            materialType);
        if (struGsh.struVer.sUnit[ONE_LEVEL][i * 2][1] == 255)
        {
            strChuteVerTmp[0].sprintf("%s", "NULL");
        }
        else
        {
            strChuteVerTmp[0].sprintf("50%02d%02d%02d_V%d.%02d_%s", // 上视
                struGsh.struVer.sUnit[ONE_LEVEL][i * 2][5],
                struGsh.struVer.sUnit[ONE_LEVEL][i * 2][4],
                struGsh.struVer.sUnit[ONE_LEVEL][i * 2][3],
                struGsh.struVer.sUnit[ONE_LEVEL][i * 2][1] & 0x0F,
                struGsh.struVer.sUnit[ONE_LEVEL][i * 2][0],
                materialType);
        }

        getVersionMaterialType(struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][1],
            struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][2],
            materialType);
        if (struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][1] == 255)
        {
            strChuteVerTmp[1].sprintf("%s", "NULL");
        }
        else
        {
            strChuteVerTmp[1].sprintf("50%02d%02d%02d_V%d.%02d_%s", // 下视
                struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][5],
                struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][4],
                struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][3],
                struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][1] & 0x0F,
                struGsh.struVer.sUnit[ONE_LEVEL][i * 2 + 1][0],
                materialType);
        }


        QString strTmp;
        strTmp.sprintf("   %-7d\t%-18s\t%s\n",
            i + 1,     // 通道从1计数
            qPrintable(strChuteVerTmp[0]),
            qPrintable(strChuteVerTmp[1]));
        str += strTmp;
    }
    m_textEdit->setText(str);
}

/* 更新前置板版本 */
void StatusInfoPage::versionUpdateCamera()
{
    versionUpdateCameraCF();
}

/* 恒流源板版本信息 */
void StatusInfoPage::versionUpdateLightSrc()
{
    for (int i = 0; i < struCnfg.nLampAINum; i++)
    {
        m_lightSrcLabel[i][0]->show();
        m_lightSrcLabel[i][1]->show();
        m_lightSrcLabel[i][0]->setText(QString("%1").arg(i + 1));

        /** 若恒流源板未使用则显示"--" */
        if (struCnfg.nCurSrcBoradLampNum[i] == 0)
        {
            m_lightSrcLabel[i][1]->setText("--");
            m_lightSrcLabel[i][1]->setStyleSheet("color:white");
        }
        else if ((struGsh.struVer.sLightSrc[i][0] != 255) && (struGsh.struVer.sLightSrc[i][1] != 255))
        {
            m_lightSrcLabel[i][1]->setText(QString("V%1.0%2").arg(struGsh.struVer.sLightSrc[i][1])
                .arg(struGsh.struVer.sLightSrc[i][0]));
            m_lightSrcLabel[i][1]->setStyleSheet("color:white");
        }
        else
        {
            m_lightSrcLabel[i][1]->setText("NULL");
            m_lightSrcLabel[i][1]->setStyleSheet("color:red");
        }
    }

    for (int i = struCnfg.nLampAINum; i < MAX_LIGHT_SOURCE; i++)
    {
        m_lightSrcLabel[i][0]->hide();
        m_lightSrcLabel[i][1]->hide();
    }
}

/* 更新版本查询结果 */
void StatusInfoPage::updateVersionResultSlt()
{
    versionUpdateInterface();

    versionUpdateUSBFirmware();

    versionUpdateCtrl();

    versionUpdateCamera();

    versionUpdateLightSrc();

    refreshVersionView();
}

void StatusInfoPage::updateStatisticPage(int index)
{
    JsonObject option;
    JsonObject data;
    JsonArray array;
    int step = 2;
    int range = 0;
    QString type("line");

    switch (index)
    {
    case STATISTIC_INDEX_LOG:
        //        pageLogger->updateText();
        return;
    case STATISTIC_INDEX_BACKGROUND:
        // 清灰前
        for (int color = 0; color < 3; color++)
        {
            array.clear();
            for (int i = 0; i < struCnfc.nSensorPixelLevel[ONE_LEVEL]; i++)
            {
                if (i * 3 >= struGsh.struStatisticInfo.bgBeforeWipeStatistic.size())
                {
                    break;
                }
                array << struGsh.struStatisticInfo.bgBeforeWipeStatistic.at(i * 3 + color);
            }
            QString index = QString("1st_%1").arg(color + 1);
            data[index] = array;
        }
        // 清灰后
        for (int color = 0; color < 3; color++)
        {
            array.clear();
            for (int i = 0; i < struCnfc.nSensorPixelLevel[ONE_LEVEL]; i++)
            {
                if (i * 3 >= struGsh.struStatisticInfo.bgAfterWipeStatistic.size())
                {
                    break;
                }
                array << struGsh.struStatisticInfo.bgAfterWipeStatistic.at(i * 3 + color);
            }
            QString index = QString("2nd_%1").arg(color + 1);
            data[index] = array;
        }
        range = struCnfc.nSensorPixelLevel[ONE_LEVEL];
        break;
    case STATISTIC_INDEX_IDENTIFY:
#if DEF_VERSION_STATISTIC == 1
        step = 8;
#endif
        array.clear();
        for (int i = step; i < struGsh.struStatisticInfo.materialStatistic.size(); i += step)
        {
            quint64 tmp = 0;
            for (int j = 0; j < step; j++)
            {
                tmp += ((quint64)struGsh.struStatisticInfo.materialStatistic.at(i + j)) << ((step - 1 - j) * 8);
            }
            array << tmp;
        }
        range = 50;
        type = QString("%1").arg("bar");
        data["bad_point"] = array;
        break;
    case STATISTIC_INDEX_HISTOGRAM:
        step = 4;
        for (int color = 0; color < 3; color++)
        {
            array.clear();
            int base = color * struGsh.struStatisticInfo.histogramStatistic.size() / 3;
            for (int i = 0; i < struGsh.struStatisticInfo.histogramStatistic.size() / 3; i += step)
            {
                quint64 tmp = 0;
                for (int j = 0; j < step; j++)
                {
                    tmp += ((quint64)struGsh.struStatisticInfo.histogramStatistic.at(i + j + base)) << ((step - 1 - j) * 8);
                }
                array << tmp;
            }
            QString index = QString("%1").arg(color + 1);
            data[index] = array;
        }
        range = 256;
        break;
    case STATISTIC_INDEX_EJECT_TIMES:
#if DEF_VERSION_STATISTIC == 1
        step = 4;
#endif
        for (int front_rear = 0; front_rear < 2; front_rear++)
        {
            array.clear();
            int base = front_rear * struGsh.struStatisticInfo.ejectStatistic.size() / 2;
            for (int i = 0; i < struGsh.struStatisticInfo.ejectStatistic.size() / 2; i += step)
            {
                quint64 tmp = 0;
                for (int j = 0; j < step; j++)
                {
                    tmp += ((quint64)struGsh.struStatisticInfo.ejectStatistic.at(i + j + base)) << ((step - 1 - j) * 8);
                }
                array << tmp;
            }
            QString index = QString("%1").arg(front_rear + 1);
            data[index] = array;
        }
        type = QString("%1").arg("bar");
        range = 60;
        break;
    case STATISTIC_INDEX_CONFIG:
        cameraVRef->setValue(struCnfp.nCameraRef / 2);
        timeHistogramStaisticLineEdit->setText(QString("%1").arg(struCnfp.nHistogramQueryTime));
        timeMaterialStaisticLineEdit->setText(QString("%1").arg(struCnfp.nMaterialQueryInterval));
        return;
    default:
        return;
    }

    // chart data
    option["range"] = range;
    option["data"] = data;
    option["type"] = type;
    option["level"] = struCnfg.nCurCapLevel;
    option["unit"] = struCnfg.nCurCapUnit;
    QString script = QString("refreshData('%1')").arg(QJson::serializeStr(option));
    qDebug() << script;
    //    webview->page()->mainFrame()->evaluateJavaScript(script);
}


/**
 *  创建远程控制页面
 */
void StatusInfoPage::CreateSetNetworkPage()
{
    /* page init */
        /* tab widget */
    remoteTabBar = new QTabBar();
    remoteTabBar->setFont(config->getFont());
    /* 科技风线框页签：与系统状态页页签保持一致 */
    remoteTabBar->setStyleSheet(QStringLiteral(
        "QTabBar { background: transparent; }"
        "QTabBar::tab {"
        "  min-height: %1; min-width: 180;"
        "  border-width: 8px 14px 8px 14px; border-style: solid; border-color: transparent;"
        "  border-image: url(:/res/png2/sidelist/btn_line_normal.png) 8 14 8 14 stretch stretch;"
        "  color: #9FD0E0; margin-right: 8px;"
        "}"
        "QTabBar::tab:hover {"
        "  border-width: 8px 16px 8px 16px; border-style: solid; border-color: transparent;"
        "  border-image: url(:/res/png2/button/btn_pressed.png) 8 16 8 16 stretch stretch;"
        "  color: #FFFFFF;"
        "}"
        "QTabBar::tab:selected {"
        "  border-image: url(:/res/png2/sidelist/btn_line_active.png) 8 14 8 14 stretch stretch;"
        "  color: #FFFFFF;"
        "}").arg(LCD_HEIGHT == 768 ? 45 : 32));
    remoteTabBar->setDrawBase(false);
    remoteTabBar->addTab(myLan.local_host);
    remoteTabBar->addTab(myLan.remote_control);
    if (struGsh.bIsMC)
    {    //! 仅MC机型显示设置短信页面
        remoteTabBar->addTab(myLan.set_sms);
    }
    remoteTabBar->addTab("WIFI");


    /* stacked Widget */
    remoteStackedWidget = new QStackedWidget(pageSetNetwork);

    /* network config */
    pageNetConfig = new MyNetConfig();
    remoteStackedWidget->addWidget(pageNetConfig);

    /* remote control */
    pageRemoteControl = new MyRemoteControl();
    remoteStackedWidget->addWidget(pageRemoteControl);

    pageWifiSet = new QWidget(this);
    remoteStackedWidget->addWidget(pageWifiSet);
    createPageWifiWidget();

    if (struGsh.bIsMC)
    {
        /* 设置短信 */
        m_pageSetSms = new SetSms();
        remoteStackedWidget->addWidget(m_pageSetSms);
    }
    else
    {
        /* big data */
        pageBigData = new MyBigData();
        remoteStackedWidget->addWidget(pageBigData);

    }

    //! 从设备列表
    m_pageSlaveList = new MySlaveList;
    remoteStackedWidget->addWidget(m_pageSlaveList);

    /* page update */
    connect(remoteTabBar, SIGNAL(currentChanged(int)), this, SLOT(onStackedIndexChangedSlt(int)));

    /* page layout */
    QVBoxLayout* mainLayout = new QVBoxLayout(pageSetNetwork);
    mainLayout->setContentsMargins(10, 0, 10, 0);
    mainLayout->addWidget(remoteTabBar);
    mainLayout->addWidget(remoteStackedWidget);
}

void StatusInfoPage::createPageWifiWidget()
{
    ycprocess = new QProcess(this);
    connect(ycprocess, SIGNAL(readyReadStandardOutput()), this, SLOT(result()));
    connect(ycprocess, SIGNAL(readyReadStandardError()), this, SLOT(result()));
    // wifi.sh 跑完后（无论成功失败）启动 DHCP IP 轮询
    connect(ycprocess, SIGNAL(finished(int, QProcess::ExitStatus)),
        this, SLOT(onWifiProcessFinished(int, QProcess::ExitStatus)));

    // 扫描专用 QProcess：iwlist scan 耗时数秒，必须异步，
    // 且不能复用 ycprocess（连接流程正在用它）
    m_wifiScanProcess = new QProcess(this);
    connect(m_wifiScanProcess, SIGNAL(finished(int, QProcess::ExitStatus)),
        this, SLOT(onWifiScanFinished(int, QProcess::ExitStatus)));

    // wifi IP 轮询定时器：3 秒一次，最多 60 次
    m_wifiIpPollTimer = new QTimer(this);
    m_wifiIpPollTimer->setInterval(3000);
    m_wifiPollCountdown = 0;
    connect(m_wifiIpPollTimer, SIGNAL(timeout()), this, SLOT(onWifiIpPollTimeout()));

    ssidLabel = new myLabel("SSID");
    ssidComboBox = new MyComboBox();
    //    ssidComboBox->setEditable(true);
    ssidComboBox->setFixedHeight(BTN_HEIGHT);
    ssidComboBox->setSizePolicy(QSizePolicy(QSizePolicy::Minimum, QSizePolicy::Minimum));
    ssidComboBox->setFont(config->getFont(DEFAULT_FONT_SIZE));
    /* 深色底 + 白字，与页面其余控件统一（覆盖 MyComboBox 默认浅灰样式） */
    ssidComboBox->setStyleSheet(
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
        "}"
        "QComboBox QAbstractItemView::item { min-height: 40px; }");

    passWordLabel = new myLabel(myLan.password);
    passWordLineEdit = new myLineEdit();
    //    ssidComboBox->setFixedSize(BTN_WIDTH*3, BTN_HEIGHT);
    //    ssidComboBox->view()->setFixedWidth(passWordLineEdit->width());
    passWordLineEdit->setFixedSize(BTN_WIDTH * 3, BTN_HEIGHT);
    passWordLineEdit->setFont(config->getFont());
    wifiScanBtn = new myPushButton("SCAN", QIcon());
    wifiConnectBtn = new myPushButton(myLan.connect, QIcon());
    wifiDisconnectBtn = new myPushButton(myLan.disconnect, QIcon());
    wifiDisconnectBtn->setEnabled(false);
    wifiScanBtn->setFixedSize(BTN_WIDTH, BTN_HEIGHT);
    wifiConnectBtn->setFixedSize(BTN_WIDTH, BTN_HEIGHT);
    wifiDisconnectBtn->setFixedSize(BTN_WIDTH, BTN_HEIGHT);

    connectResultEdit = new QTextEdit();
    connectResultEdit->setFont(config->getFont());
    connectResultEdit->setReadOnly(true);
    connectResultEdit->setWordWrapMode(QTextOption::NoWrap);
    /* 深色底 + 白字日志区（覆盖默认白底黑字） */
    connectResultEdit->setStyleSheet(
        "QTextEdit {"
        "  background-color: #0A1A26; color: #FFFFFF;"
        "  border: 1px solid #2A5B6E; border-radius: 4px;"
        "  selection-background-color: rgba(69, 210, 228, 0.30);"
        "  selection-color: #FFFFFF;"
        "}");

    wifiAddrLabel = new myLabel("WIFI " + myLan.ip_address);
    wifiAddrLineEdit = new myLineEdit("0.0.0.0");
    wifiAddrLineEdit->setFixedHeight(BTN_HEIGHT);

    QVBoxLayout* mainLay = new QVBoxLayout(pageWifiSet);
    QGridLayout* upLayout = new QGridLayout;
    QHBoxLayout* downLay = new QHBoxLayout;

    upLayout->addWidget(ssidLabel, 0, 0, 1, 1);
    upLayout->addWidget(ssidComboBox, 0, 1, 1, 1);
    upLayout->addWidget(passWordLabel, 1, 0, 1, 1);
    upLayout->addWidget(passWordLineEdit, 1, 1, 1, 1);
    upLayout->addWidget(wifiAddrLabel, 2, 0, 1, 1);
    upLayout->addWidget(wifiAddrLineEdit, 2, 1, 1, 1);
    upLayout->addWidget(connectResultEdit, 3, 0, 1, 2);
    downLay->addWidget(wifiConnectBtn, 1);
    downLay->addWidget(wifiScanBtn, 1);
    downLay->addWidget(wifiDisconnectBtn, 1);
    downLay->setContentsMargins(0, 5, 0, 0);
    downLay->setSpacing(150);
    mainLay->addLayout(upLayout, 2);
    mainLay->addLayout(downLay, 1);
    mainLay->setContentsMargins(10, 0, 10, 20);
    connect(wifiScanBtn, SIGNAL(pressed()), this, SLOT(onWifiScanBtnPressed()));
    connect(wifiConnectBtn, SIGNAL(pressed()), this, SLOT(onWifiConnectBtnPressed()));
    connect(wifiDisconnectBtn, SIGNAL(pressed()), this, SLOT(onWifiDisonnectBtnPressed()));
    connect(passWordLineEdit, SIGNAL(pressed()), this, SLOT(onPassWordLineEditPressed()));

    // 用户在 ssidComboBox 里切换选中的 SSID → 自动填密码框（known 里存过的）
    connect(ssidComboBox, SIGNAL(currentTextChanged(QString)),
        this, SLOT(onSsidComboTextChanged(QString)));

    // 预填：wifi.cnf [known] 的历史 SSID → 下拉框；[last] 的 SSID → 选中 + 自动填密码
    reloadSsidCombo();
}

void StatusInfoPage::onPassWordLineEditPressed()
{
    myInputMethod inputDlg("wifi" + myLan.password, passWordLineEdit->text());
    if (inputDlg.exec() == QDialog::Accepted)
    {
        passWordLineEdit->setText(inputDlg.getText());
        struGsh.wifiPassWord = passWordLineEdit->text();
    }
}
void StatusInfoPage::result()
{
    QString abc = ycprocess->readAllStandardOutput();
    connectResultEdit->append(abc.trimmed());
    QString efg = ycprocess->readAllStandardError();
    if (efg.length() > 1)connectResultEdit->append(efg.trimmed());
}

void StatusInfoPage::onWifiScanBtnPressed()
{
    // 原来用 system() 同步跑 iwlist（要数秒）会把 UI 卡死；
    // 改为独立 QProcess 异步执行，结果在 onWifiScanFinished 里解析填充
    if (m_wifiScanProcess->state() != QProcess::NotRunning)
    {
        connectResultEdit->append("[SCAN] scanning in progress, please wait...");
        return;
    }
    connectResultEdit->append("[SCAN] scanning WiFi...");
    // ip link set / iwlist scan 都需要 CAP_NET_ADMIN, 普通用户会报
    // "Operation not permitted", 所以两段命令都走 sudo
    m_wifiScanProcess->start("sh", QStringList() << "-c"
        << QString("sudo -n ip link set %1 up 2>/dev/null; sudo -n iwlist %1 scan | grep 'ESSID:' | cut -d'\"' -f2")
           .arg(WIFI_IFACE_NAME));
}

// 扫描异步完成：把新 SSID 追加到下拉框（不清空、不打乱当前选中）
void StatusInfoPage::onWifiScanFinished(int exitCode, QProcess::ExitStatus /*exitStatus*/)
{
    QString out = QString::fromLocal8Bit(m_wifiScanProcess->readAllStandardOutput());
    QString cur = ssidComboBox->currentText();
    int added = 0;
    foreach(const QString & raw, out.split('\n'))
    {
        QString ssid = raw.trimmed();
        if (ssid.isEmpty()) continue;
        ssid = convertHexInString(ssid);    // 中文 SSID 在 iwlist 输出里是 \xNN 转义
        if (ssid.isEmpty() || ssidComboBox->findText(ssid) >= 0) continue;
        ssidComboBox->addItem(ssid);
        added++;
    }

    // 空列表添加第一项时 Qt 会自动选中它并触发 currentTextChanged；
    // 若原来已有选中项，这里兜底恢复，避免被扫描结果顶掉
    int idx = cur.isEmpty() ? -1 : ssidComboBox->findText(cur);
    if (idx >= 0 && idx != ssidComboBox->currentIndex())
    {
        ssidComboBox->blockSignals(true);
        ssidComboBox->setCurrentIndex(idx);
        ssidComboBox->blockSignals(false);
    }
    connectResultEdit->append(QString("[SCAN] done (exit=%1), %2 new SSID(s)")
        .arg(exitCode).arg(added));
}

// 将十六进制字符串转换为字节
char StatusInfoPage::hexToByte(const QString& hex)
{
    bool ok;
    return static_cast<char>(hex.toInt(&ok, 16));
}

// 处理包含英文和 0x 十六进制的 QString
QString StatusInfoPage::convertHexInString(const QString& input)
{
    QString result = input;
    // 定义正则表达式来匹配 \x 开头的十六进制部分
    QRegularExpression regex("\\\\x([0-9A-Fa-f]{2})");
    auto matches = regex.globalMatch(input);

    QByteArray byteArray;
    while (matches.hasNext())
    {
        auto match = matches.next();
        QString hexPart = match.captured(1);
        char byte = hexToByte(hexPart);
        byteArray.append(byte);
        result.replace(match.captured(), "");
    }

    // 假设使用 GBK 编码进行转换
    QString chinese = QString::fromLocal8Bit(byteArray);
    result.append(chinese);
    return result;
}

// 函数用于将包含 0x 的十六进制字符串转换为汉字
QString StatusInfoPage::hexStringToChinese(const QString& hexString)
{
    // 去除所有的 0x
    QString cleanHex = hexString;
    cleanHex.remove("0x");

    // 将十六进制字符串转换为字节数组
    QByteArray byteArray;
    for (int i = 0; i < cleanHex.length(); i += 2)
    {
        QString hexByte = cleanHex.mid(i, 2);
        bool ok;
        char byte = static_cast<char>(hexByte.toInt(&ok, 16));
        if (ok)
        {
            byteArray.append(byte);
        }
    }

    // 使用 UTF - 8 编码将字节数组转换为 QString
    return QString::fromUtf8(byteArray);
}

void StatusInfoPage::onWifiConnectBtnPressed()
{
    if (!ssidComboBox->currentText().isEmpty())
    {
        // 手动连接：清零自动重试计数（避免之后又自动连回别的网络）
        m_wifiAutoRetryCount = 0;
        connectResultEdit->clear();
        QString ssid = ssidComboBox->currentText();
        QString password = passWordLineEdit->text();

        // 自动连接还在跑时 ycprocess->start() 会静默失败，先把旧的停掉
        if (ycprocess->state() != QProcess::NotRunning)
        {
            ycprocess->kill();
            ycprocess->waitForFinished(2000);
        }
        // 直接用参数数组启动，不经过字符串拆分和引号解析：
        // 字符串形式（尤其带单引号）会把引号当字面参数传给 wifi.sh → 连接失败
        ycprocess->start("./wifi.sh", QStringList() << "-i" << WIFI_IFACE_NAME
            << "-s" << ssid << "-p" << password);
        wifiDisconnectBtn->setEnabled(true);

        // 先存内存，等真正拿到 IP 再覆盖写 wifi.cnf
        struGsh.wifiSsid = ssid;
        struGsh.wifiPassWord = password;
        m_wifiConnecting = true;
        m_pendingSsid = ssid;
        m_pendingPassword = password;

        // 清旧 IP 显示，等 DHCP 轮询到新 IP 再刷新
        wifiAddrLineEdit->setText("...");
        m_lastWifiIp.clear();
    }
    else
    {
        qDebug() << "wifi ssid  is empty";
    }

}
void StatusInfoPage::onWifiDisonnectBtnPressed()
{
    stopWifiIpPoll();
    m_wifiConnecting = false;     // 放弃挂起的连接，不写 cnf
    m_pendingSsid.clear();
    m_pendingPassword.clear();
    m_wifiAutoRetryCount = 0;     // 手动断开 → 自动连接重试也清零
    // 桌面 NetworkManager 管理着无线网卡, 断开要走 nmcli;
    // 直接 kill wpa_supplicant 是 NM 的 root 进程, 普通用户无权且会打乱 NM 状态
    QByteArray disconnectCmd = QString("sudo -n nmcli device disconnect %1 >/dev/null 2>&1"
                                       " || sudo -n killall -15 wpa_supplicant 2>/dev/null")
                               .arg(WIFI_IFACE_NAME).toLocal8Bit();
    system(disconnectCmd.constData());
    wifiAddrLineEdit->setText("0.0.0.0");
    m_lastWifiIp.clear();
    wifiDisconnectBtn->setEnabled(false);
}

// ════════════════════════════════════════════════════════════
// wifi.sh 完成回调（wpa_supplicant + udhcpc 跑完了）
// 无论成功还是失败，都尝试启动 DHCP IP 轮询
// ════════════════════════════════════════════════════════════
void StatusInfoPage::onWifiProcessFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    qDebug() << "wifi.sh exitCode =" << exitCode;
    if (exitStatus == QProcess::CrashExit)
    {
        // 被 kill（例如用户点 Connect 强制重启 wifi.sh）→ 不算连接失败，不报错不重试
        m_wifiConnecting = false;
        m_pendingSsid.clear();
        m_pendingPassword.clear();
        qDebug() << "[wifi] wifi.sh killed, ignore";
        return;
    }
    if (exitCode == 0)
    {
        connectResultEdit->append("[OK] wifi.sh done, starting IP polling...");
        startWifiIpPoll();
        // 一次成功 → 重置自动连接重试计数
        m_wifiAutoRetryCount = 0;
    }
    else
    {
        connectResultEdit->append("[FAIL] wifi.sh returned non-zero, connect failed");
        wifiDisconnectBtn->setEnabled(false);
        // 连接失败 → 放弃挂起的 cnf 写入（密码错了 / ssid 错了都不会被存进去）
        m_wifiConnecting = false;
        m_pendingSsid.clear();
        m_pendingPassword.clear();

        // 自动连接触发的失败 → 1 秒后重试（最多 3 次）
        if (m_wifiAutoRetryCount > 0 && m_wifiAutoRetryCount < 3)
        {
            qDebug() << "[wifi autoconfig] will retry in 1s ("
                << m_wifiAutoRetryCount << "/3)";
            QTimer::singleShot(1000, this, SLOT(autoConnectWifi()));
        }
    }
}

// ════════════════════════════════════════════════════════════
// IP 轮询定时器：每 3s 查一次无线网卡 IP
// 1) 有 IP 且和上次不同 → 更新 UI
// 2) 有 IP 且稳定 3 次 → 停止轮询（DHCP 大概率稳定了）
// 3) 60 次都没 IP → 超时停轮询
// ════════════════════════════════════════════════════════════
void StatusInfoPage::onWifiIpPollTimeout()
{
    QString curIp = getVpnIpAddress();
    m_wifiPollCountdown--;

    if (!curIp.isEmpty() && curIp != m_lastWifiIp)
    {
        wifiAddrLineEdit->setText(curIp);
        m_lastWifiIp = curIp;
        qDebug() << "[wifi poll] got IP =" << curIp
            << "（剩余" << m_wifiPollCountdown << "次）";

        // 第一次拿到 IP → 才算真正连接成功，覆盖写 wifi.cnf
        if (m_wifiConnecting)
        {
            markWifiConnectedSuccess();
        }
    }
    else if (!curIp.isEmpty())
    {
        // IP 稳定，不用再刷
    }
    else
    {
        qDebug() << "[wifi poll] no IP yet, remain"
            << m_wifiPollCountdown << "times";
    }

    if (m_wifiPollCountdown <= 0)
    {
        stopWifiIpPoll();
        // 只有真实连接流程（手动/自动）超时才提示；进页面刷新显示的短轮询
        // 查不到 IP 是正常情况（本来就没连），不要误报 DHCP 失败
        if (curIp.isEmpty() && m_wifiConnecting)
        {
            connectResultEdit->append("[TIMEOUT] no IP obtained, DHCP may have a problem");
            m_wifiConnecting = false;
            m_pendingSsid.clear();
            m_pendingPassword.clear();

            // 自动连接触发的 IP 超时 → 1 秒后重试（最多 3 次）
            if (m_wifiAutoRetryCount > 0 && m_wifiAutoRetryCount < 3)
            {
                qDebug() << "[wifi autoconfig] IP timeout, retry in 1s ("
                    << m_wifiAutoRetryCount << "/3)";
                QTimer::singleShot(1000, this, SLOT(autoConnectWifi()));
            }
        }
    }
}

// 真正连上了（拿到 IP 了）→ 存 known（追加一条历史）+ 更新 last.success
void StatusInfoPage::markWifiConnectedSuccess()
{
    if (m_pendingSsid.isEmpty()) return;
    saveKnownWifi(m_pendingSsid, m_pendingPassword);   // 追加到 known 库
    saveLastSuccess(m_pendingSsid);                     // 刷新自动连接候选
    connectResultEdit->append("[SAVED] written to wifi.cnf");
    m_wifiConnecting = false;
    m_pendingSsid.clear();
    m_pendingPassword.clear();
}

void StatusInfoPage::startWifiIpPoll()
{
    m_wifiPollCountdown = 60;   // 3s × 60 = 3min
    m_lastWifiIp.clear();
    m_wifiIpPollTimer->start();
    qDebug() << "wifi IP poll START";
}

void StatusInfoPage::stopWifiIpPoll()
{
    if (m_wifiIpPollTimer) m_wifiIpPollTimer->stop();
    m_wifiPollCountdown = 0;
    qDebug() << "wifi IP poll STOP";
}

// ════════════════════════════════════════════════════════════
// wifi.cnf —— QSettings INI 格式
//   [known]  ssid = password    （所有成功连过的 SSID → 密码映射）
//   [last]   ssid = xxx         （最近一次成功，启动时只自动连这个）
// 多 SSID → 用户在扫描列表选 SSID 时，密码框自动填
// 启动只看 [last]，避免遍历 known 里所有历史逐个尝试
// ════════════════════════════════════════════════════════════
void StatusInfoPage::buildWifiCnfPath()
{
    if (m_wifiCnfPath.isEmpty())
    {
        QDir dir(QCoreApplication::applicationDirPath() + "/cnf");
        if (!dir.exists()) dir.mkpath(".");
        m_wifiCnfPath = dir.filePath("wifi.cnf");
    }
}

// 把一个 SSID+密码追加到 known（如果已存过同一个 SSID 就覆盖密码）
void StatusInfoPage::saveKnownWifi(const QString& ssid, const QString& password)
{
    if (ssid.isEmpty()) return;
    buildWifiCnfPath();
    QSettings s(m_wifiCnfPath, QSettings::IniFormat);
    s.beginGroup("known");
    s.setValue(ssid, password);
    s.endGroup();
    s.sync();
    qDebug() << "saveKnownWifi:" << ssid;
}

// 查 known 里有没有这个 SSID，返回密码；没存过返回 ""
QString StatusInfoPage::lookupKnownPassword(const QString& ssid)
{
    if (ssid.isEmpty()) return "";
    buildWifiCnfPath();
    QSettings s(m_wifiCnfPath, QSettings::IniFormat);
    s.beginGroup("known");
    QString pwd = s.value(ssid).toString();
    s.endGroup();
    return pwd;
}

// 存 [last] 组：记录最近一次成功连接的 SSID（启动自动连用）
void StatusInfoPage::saveLastSuccess(const QString& ssid)
{
    if (ssid.isEmpty()) return;
    buildWifiCnfPath();
    QSettings s(m_wifiCnfPath, QSettings::IniFormat);
    s.beginGroup("last");
    s.setValue("ssid", ssid);
    s.endGroup();
    s.sync();
    qDebug() << "saveLastSuccess:" << ssid;
}

// 读 [last] 的 SSID，再去 known 查密码；没存过返回 false
bool StatusInfoPage::readLastSuccess(QString& outSsid, QString& outPassword)
{
    buildWifiCnfPath();
    QSettings s(m_wifiCnfPath, QSettings::IniFormat);
    s.beginGroup("last");
    outSsid = s.value("ssid").toString();
    s.endGroup();
    if (outSsid.isEmpty()) return false;
    outPassword = lookupKnownPassword(outSsid);
    return !outPassword.isEmpty();
}

// 用 wifi.cnf [known] 的历史 SSID 补齐下拉框，并恢复选中 [last] 的 SSID；
// 只追加不删除（扫描结果保留），重进页面不会打乱已有选择。
// 注意非可编辑 QComboBox 的 setCurrentText 对列表里没有的项是静默无效的，
// 所以必须先 addItem 再 setCurrentIndex。
void StatusInfoPage::reloadSsidCombo()
{
    QString lastSsid, lastPwd;
    bool hasLast = readLastSuccess(lastSsid, lastPwd);

    buildWifiCnfPath();
    QSettings s(m_wifiCnfPath, QSettings::IniFormat);
    s.beginGroup("known");
    QStringList knownList = s.childKeys();
    s.endGroup();

    QString cur = ssidComboBox->currentText();

    ssidComboBox->blockSignals(true);   // 批量填充期间不触发"自动填密码"
    foreach(const QString & ssid, knownList)
    {
        if (!ssid.isEmpty() && ssidComboBox->findText(ssid) < 0)
            ssidComboBox->addItem(ssid);
    }
    if (hasLast && ssidComboBox->findText(lastSsid) < 0)
        ssidComboBox->addItem(lastSsid);

    // 优先选中上次成功连接的；没有就保持当前选中
    int idx = hasLast ? ssidComboBox->findText(lastSsid) : -1;
    if (idx < 0 && !cur.isEmpty()) idx = ssidComboBox->findText(cur);
    if (idx >= 0) ssidComboBox->setCurrentIndex(idx);
    ssidComboBox->blockSignals(false);

    // 同步选中项的密码到密码框 + struGsh（进页面/点 Connect 直接可用）
    QString sel = ssidComboBox->currentText();
    if (!sel.isEmpty())
    {
        QString pwd = lookupKnownPassword(sel);
        if (!pwd.isEmpty())
        {
            passWordLineEdit->setText(pwd);
            struGsh.wifiPassWord = pwd;
        }
        struGsh.wifiSsid = sel;
    }
}

// 用户在 ssidComboBox 里切换选中项 → 如果 known 里存过，自动填密码框
void StatusInfoPage::onSsidComboTextChanged(const QString& ssid)
{
    if (ssid.isEmpty()) return;
    QString pwd = lookupKnownPassword(ssid);
    if (!pwd.isEmpty())
    {
        if (passWordLineEdit->text() != pwd)
        {
            passWordLineEdit->setText(pwd);
        }
        qDebug() << "onSsidComboTextChanged:" << ssid
            << "(known password filled)";
    }
}

bool StatusInfoPage::isWifiAlreadyConnected()
{
    // 有 IP 就算连上了，省得重复起 wpa_supplicant
    return !getVpnIpAddress().isEmpty();
}

// ════════════════════════════════════════════════════════════
// 启动自动连接（从 StatusInfoPage 构造函数末尾 QTimer::singleShot 触发）
// ════════════════════════════════════════════════════════════
void StatusInfoPage::autoConnectWifi()
{
#if defined(__aarch64__)
    QString ssid, password;
    // 只自动连最近一次成功的（[last] 组），不遍历 known 里所有历史
    if (!readLastSuccess(ssid, password))
    {
        qDebug() << "[wifi autoconfig] no last.success in wifi.cnf, skip";
        return;
    }
    if (isWifiAlreadyConnected())
    {
        qDebug() << "[wifi autoconfig] wifi iface already has IP, skip";
        return;
    }
    // 最多 3 次，每次间隔 1 秒
    if (m_wifiAutoRetryCount >= 3)
    {
        qDebug() << "[wifi autoconfig] retry exceeded (3), give up";
        m_wifiAutoRetryCount = 0;   // 清零，下次启动再来
        return;
    }
    QStringList args;
    args << "-i" << WIFI_IFACE_NAME << "-s" << ssid << "-p" << password;
    qDebug() << "[wifi autoconfig] try" << (m_wifiAutoRetryCount + 1) << "/3:"
        << "./wifi.sh" << args;
    m_wifiConnecting = true;
    m_pendingSsid = ssid;
    m_pendingPassword = password;
    m_wifiAutoRetryCount++;
    ycprocess->start("./wifi.sh", args);
#else
    qDebug() << "[wifi autoconfig] x86 dev, skip";
#endif
}

void StatusInfoPage::updateSetNetworkPageSlt()
{
    /* trigger to index first page */
    if (remoteTabBar->currentIndex() != 0)
        remoteTabBar->setCurrentIndex(0);

    /* update  remote control config */
    pageNetConfig->getHostAddress();

    //! 根据主从屏模式刷新TabBar显示
    int nMax = 4;
    if (remoteTabBar->count() == nMax)
    {
        if (struCnfg.nRunMode != MODE_RUN_MASTER)
        {
            remoteTabBar->removeTab(nMax - 1);
        }
    }
    else
    {
        if (struCnfg.nRunMode == MODE_RUN_MASTER)
        {
            remoteTabBar->addTab(myLan.slave_list);
        }
    }
    m_pageSlaveList->refreshDisplay();
}

/**********************************************************************************/
/**
 *  创建系统信息页面
 */
void StatusInfoPage::CreateInfomationPage()
{
    QString infoStr;
    if (struCnfe.nEnableBeanMachine == 1)
    {
        infoStr.sprintf("Version %s_%s_%d-BEAN, Compiled on %s %s",
            PLATFORM_NAME,
            myString.sAppVersion.toLocal8Bit().constData(),
            myString.sAppSVN.toInt(),
            __DATE__, __TIME__);
    }
    else
    {
        infoStr.sprintf("Version %s_%s_%d, Compiled on %s %s",
            PLATFORM_NAME,
            myString.sAppVersion.toLocal8Bit().constData(),
            myString.sAppSVN.toInt(),
            __DATE__, __TIME__);
    }
    infoLabel = new myLabel(infoStr, pageInformation);
    infoLabel->setGeometry(QRect(20, 20, pageInformation->width(), 100));

    QVBoxLayout* mainLayout = new QVBoxLayout(pageInformation);
    mainLayout->addWidget(infoLabel);
    mainLayout->addStretch(1);
}

/* 加载帮助文档 */
void StatusInfoPage::getHowToHelp()
{

}

QStringList StatusInfoPage::GetAiStatusColInfo(const QVector<AiStatusInfo>& status_vec, int col_no)
{
    QStringList ret_list;
    // 通道
    ret_list.append(QString::number(col_no + 1));
    // 前视丢包数
    ret_list.append(QString::number(status_vec[col_no * 2].discard_num_));
    // 后视丢包数
    ret_list.append(QString::number(status_vec[col_no * 2 + 1].discard_num_));
    // 前视推理耗时（固定两位小数）
    ret_list.append(QString::number(status_vec[col_no * 2].ai_cost_ / 1000.0, 'f', 2));
    // 后视推理耗时（固定两位小数）
    ret_list.append(QString::number(status_vec[col_no * 2 + 1].ai_cost_ / 1000.0, 'f', 2));
    // 前视延迟超时数
    ret_list.append(QString::number(status_vec[col_no * 2].timeout_num_));
    // 后视延迟超时数
    ret_list.append(QString::number(status_vec[col_no * 2 + 1].timeout_num_));
    return ret_list;
}

QVector<AiStatusInfo> StatusInfoPage::GetAiStatus()
{
    QVector<AiStatusInfo> status_vec;

    QByteArray request = cmdworker::AiStatusRequest();
    for (int idx = 0; idx < struCnfg.struLevelInfo[struGsh.nLevel].nUnitLevelTotal; idx++)
    {
        QByteArray response;
        AiStatusInfo status_info;
        QString ip = ai_helper::GetAiIpByIndex(idx);
        bool ok = CmdUdpManager::instance().onSendCommand(QHostAddress(ip), AI_UPD_CMD_PORT, request,
            response, AI_STATUS_RESPONSE_TIMEOUT);

        if (!ok)
        {
            status_info.valid_ = false;    // 本板本次无应答，展示时沿用上次数值
            status_vec.append(status_info);
            LOG_ERROR_STM("ai status opr index:" << idx << " ip:" << ip.toStdString() << " send command failed! requst body:" << request.toHex(' ').toUpper().toStdString());
            continue;
        }

        CmdPackage cmd_pkg;
        ok = cmdworker::ParseCmdPkg(response, cmd_pkg);
        if (!ok)
        {
            status_info.valid_ = false;    // 应答解析失败，同样保留上次显示值
            status_vec.append(status_info);
            LOG_ERROR_STM("ai status opr index:" << idx << " ip:" << ip.toStdString() << " parse resonpse failed! request body:" << request.toHex(' ').toUpper().toStdString()
                << ", response body:" << response.toHex(' ').toUpper().toStdString());
            continue;
        }

        status_info = cmdworker::AiStatusResponse(cmd_pkg);
        LOG_INFO_STM("index:" << idx << " ip:" << ip.toStdString() << ",ai status opr send command:" << request.toHex(' ').toUpper().toStdString() << ", response:"
            << response.toHex(' ').toUpper().toStdString());

        status_vec.append(status_info);
    }

    return status_vec;
}

QString StatusInfoPage::getVpnIpAddress()
{
    QProcess process;
    // 使用 sh -c 来执行包含管道的命令
    process.start("sh", QStringList() << "-c"
        << QString("ip addr show %1 | grep 'inet ' | awk '{print $2}' | cut -d/ -f1").arg(WIFI_IFACE_NAME));
    // ⚠️ 默认 waitForFinished 超时 30 秒，网卡驱动没 ready 时会把 UI 主线程卡死
    //    查 IP 正常只需几百毫秒，给 3 秒余量足够
    if (!process.waitForFinished(3000))
    {
        qDebug() << "getVpnIpAddress: timeout (3s), wifi iface may not be ready";
        process.kill();
        return "";
    }

    if (process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0)
    {
        QString output = process.readAllStandardOutput();
        output = output.simplified(); // 去除前后空格
        return output;
    }
    else
    {
        // 处理命令执行失败的情况
        QString error = process.readAllStandardError();
        qDebug() << "Command execution failed:" << error;
        return "";
    }

}

/* 切换页索引变化 */
void StatusInfoPage::onStackedIndexChangedSlt(int index)
{
    remoteStackedWidget->setCurrentIndex(index);

    if (struGsh.bIsMC && index == 2)
    {
        m_pageSetSms->refreshDisplay();
    }
    if (index == 2)
    {
        // 下拉框：用 wifi.cnf 补齐历史 SSID，并恢复选中上次成功连接的
        // （原来的 clear() 会把预填的 SSID 连同列表一起清掉；
        //   且 setCurrentText 对列表里没有的项是静默无效的，SSID 也就显示不出来）
        reloadSsidCombo();

        // 连接流程进行中（wpa 关联 / 等 DHCP）不要打断：不动挂起状态、不重启轮询。
        // 否则"拿到 IP 后写 wifi.cnf"会丢，而且 9 秒短轮询会误报"DHCP 有问题"
        bool connecting = (ycprocess->state() != QProcess::NotRunning) || m_wifiConnecting;
        if (!connecting)
        {
            // 只是进页面刷新 IP 显示：最多查 3 次，查不到不算连接失败
            startWifiIpPoll();
            m_wifiPollCountdown = 3;
        }
    }


}

/* 页面切至第一页 */
void StatusInfoPage::gotoFirstPageSlt()
{
    listWidget->setCurrentRow(0);
    stackedWidget->setCurrentIndex(0);
    statusTabBar->setCurrentIndex(0);
}

/**
 *   创建联系我们页面
 */

void StatusInfoPage::CreateConnectUsPage()
{
    QString strMachine, strEngineer, strMachineID;

    qrCodeLabel = new myLabel("");
    if (LCD_HEIGHT == 480)
    {
        qrCodeLabel->setFixedSize(150, 150);
    }
    else
    {
        qrCodeLabel->setFixedSize(300, 300);
    }
    qrCodeLabel->setPixmap(QPixmap(":res/png/QRCode.png").scaled(qrCodeLabel->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));

    QSqlQuery sql_query;

    QString machineNo;
    QString encyStatus;
    QString encyCode;
    QString encyDays;
    QString encyTime;
    QString strEncyInfo;
    sql_query.exec("SELECT * FROM sfio limit 1;");
    bool isShowExpireTime = false;
    while (sql_query.next())
    {
        isShowExpireTime = true;
        machineNo = sql_query.value(0).toString();
        encyStatus = sql_query.value(1).toString();
        encyCode = sql_query.value(2).toString();
        encyDays = sql_query.value(3).toString();
        encyTime = sql_query.value(4).toDateTime().toString("yyyy-MM-dd");
        if (encyStatus == "0")
        {
            QDateTime encyptDays = QDateTime::fromString(encyTime, "yyyy-MM-dd").addDays(encyDays.toInt());
            strEncyInfo = QString("%1%2").arg(" ").arg(encyptDays.toString("yyyy-MM-dd"));
        }
    }

    strMachine = QString("%1%2").arg(myLan.salesperson).arg(" :");
    strEngineer = QString("%1%2").arg(myLan.telephone).arg(" :");
    strMachineID = QString("%1%2").arg(myLan.device_id).arg(" :");

    machineLbe = new myLineEdit(struCnfg.MachineInfo);
    machineLbe->setMaximumHeight(BTN_HEIGHT);
    machineLbe->setMinimumWidth(BTN_WIDTH * 3);
    engineerLbe = new myLineEdit(struCnfg.EngineerInfo);
    engineerLbe->setMaximumHeight(BTN_HEIGHT);
    machineIDLbe = new myLineEdit(struCnfg.MachineIDInfo);
    machineIDLbe->setMaximumHeight(BTN_HEIGHT);

    expireTimeLbe = new myLineEdit(strEncyInfo);
    expireTimeLbe->setMaximumHeight(BTN_HEIGHT);
    expireTimeLbe->setReadOnly(true);

    machineLabel = new myLabel(strMachine);
    engineerLabel = new myLabel(strEngineer);
    machineIDLabel = new myLabel(strMachineID);

    expireTimeLabel = new myLabel(myLan.expiration_time + " :");

    setinfoBtn = new myPushButton("", myIcon.Message_Warning);
    setinfoBtn->setFixedSize(QSize(BTN_WIDTH / 3, BTN_HEIGHT));
    setinfoBtn->hide();

    machineInfoLayout = new QGridLayout(pageContactUs);
    machineInfoLayout->setContentsMargins(80, 50, 100, 250);

    //    machineInfoLayout->addWidget(qrCodeLabel,0,0,1,2,Qt::AlignCenter);
    //    machineInfoLayout->addWidget(machineIDLabel, 1, 0, 1, 1);
    //    machineInfoLayout->addWidget(machineIDLbe, 1, 1, 1, 1);
    machineInfoLayout->addWidget(machineLabel, 2, 0, 1, 1);
    machineInfoLayout->addWidget(machineLbe, 2, 1, 1, 1);
    machineInfoLayout->addWidget(engineerLabel, 3, 0, 1, 1);
    machineInfoLayout->addWidget(engineerLbe, 3, 1, 1, 1);

    if (isShowExpireTime)
    {
        machineInfoLayout->addWidget(expireTimeLabel, 4, 0, 1, 1);
        machineInfoLayout->addWidget(expireTimeLbe, 4, 1, 1, 1);
    }

    connect(setinfoBtn, SIGNAL(pressed()), this, SLOT(setinfo()));

    connect(machineLbe, SIGNAL(pressed()), this, SLOT(setMachineInfo()));
    connect(engineerLbe, SIGNAL(pressed()), this, SLOT(setEngineerInfo()));
    connect(machineIDLbe, SIGNAL(pressed()), this, SLOT(setMachineIDInfo()));
}

void StatusInfoPage::setExpireTime()
{
    QString machineNo;
    QString encyStatus;
    QString encyCode;
    QString encyDays;
    QString encyTime;
    QString strEncyInfo;
    QSqlQuery sql_query;
    sql_query.exec("SELECT * FROM sfio limit 1;");
    while (sql_query.next())
    {
        machineNo = sql_query.value(0).toString();
        encyStatus = sql_query.value(1).toString();
        encyCode = sql_query.value(2).toString();
        encyDays = sql_query.value(3).toString();
        encyTime = sql_query.value(4).toDateTime().toString("yyyy-MM-dd");
        if (encyStatus == "0")
        {
            QDateTime encyptDays = QDateTime::fromString(encyTime, "yyyy-MM-dd").addDays(encyDays.toInt());
            strEncyInfo = QString("%1%2").arg(" ").arg(encyptDays.toString("yyyy-MM-dd"));
        }
    }
    machineInfoLayout->addWidget(expireTimeLabel, 4, 0, 1, 1);
    machineInfoLayout->addWidget(expireTimeLbe, 4, 1, 1, 1);
    expireTimeLbe->setText(strEncyInfo);
}

void StatusInfoPage::setinfo()
{
    int ret1 = QDialog::Accepted;
    if (ret1 == QDialog::Accepted)
    {
        myInputPanel inputDlg(passwdType, 0, 0, 0);
        int ret2 = inputDlg.exec();
        if (ret2 == QDialog::Accepted)
        {
            QString str = inputDlg.getText();
            if (str == "002009")
            {
                machineLbe->setPressEnabled(1);
                engineerLbe->setPressEnabled(1);
                machineIDLbe->setPressEnabled(1);
            }
            else
            {
                infoWidget->setLabelText(myLan.msg_password_error);
                infoWidget->delayShow();
                myFlow.sleep(1);
                infoWidget->hide();
            }
        }
    }
}

void StatusInfoPage::setMachineInfo()
{
    QString strmachineinfo = strmachineinfo.fromLatin1(struCnfg.MachineInfo);
    myInputMethod inputmachineinfoPanel(myLan.vendor_info, strmachineinfo);
    int ret = inputmachineinfoPanel.exec();
    if (ret == QDialog::Accepted)
    {
        QString strNewmachineinfo = inputmachineinfoPanel.getText();
        int length = strNewmachineinfo.length();
        if (length > 63)
        {
            myMessageBox msgBox(MSG_WARN, myLan.msg_length_exceed_limit);
            ret = msgBox.exec();
        }
        else
        {
            strcpy(struCnfg.MachineInfo, strNewmachineinfo.toLocal8Bit().constData());
        }
        machineLbe->setText(struCnfg.MachineInfo);
    }
}

void StatusInfoPage::setEngineerInfo()
{
    QString strengineerinfo = strengineerinfo.fromLatin1(struCnfg.EngineerInfo);
    myInputMethod inputengineerinfoPanel(myLan.engineer_info, strengineerinfo);
    int ret = inputengineerinfoPanel.exec();
    if (ret == QDialog::Accepted)
    {
        QString  strNewengineerinfo = inputengineerinfoPanel.getText();
        int length = strNewengineerinfo.length();
        if (length > 63)
        {
            myMessageBox msgBox(MSG_WARN, myLan.msg_length_exceed_limit);
            ret = msgBox.exec();
        }
        else
        {
            strcpy(struCnfg.EngineerInfo, strNewengineerinfo.toLocal8Bit().constData());
        }
        engineerLbe->setText(struCnfg.EngineerInfo);
    }
}

void StatusInfoPage::setMachineIDInfo()
{
    QString strmachine_idinfo = strmachine_idinfo.fromLatin1(struCnfg.MachineIDInfo);
    myInputMethod inputmachine_idinfoPanel(myLan.devId, strmachine_idinfo);
    int ret = inputmachine_idinfoPanel.exec();
    if (ret == QDialog::Accepted)
    {
        QString strNewmachine_idinfo = inputmachine_idinfoPanel.getText();
        int length = strNewmachine_idinfo.length();
        if (length > 63)
        {
            myMessageBox msgBox(MSG_WARN, myLan.msg_length_exceed_limit);
            ret = msgBox.exec();
        }
        else
        {
            strcpy(struCnfg.MachineIDInfo, strNewmachine_idinfo.toLocal8Bit().constData());
        }
        machineIDLbe->setText(struCnfg.MachineIDInfo);
    }
}

/* 响应大数据功能使能按钮 */
void StatusInfoPage::onStatisticEnablePressedSlt()
{
    if (statisticEnable->isChecked())
    {
        struCnfg.nStatisticEnable = 1;
    }
    else
    {
        struCnfg.nStatisticEnable = 0;
    }
    statusTabBar->setCurrentIndex(statusTabBar->count() - 1);
}

/**
 *  创建一键自动校正页面 （仅适用于T1机型）
 */
void StatusInfoPage::CreateAutoCalibratePage()
{
    QString infoStr;

    /*
    infoStr.sprintf("自动校正会影响色选效果，请谨慎操作!\n"
                    "请确保按以下步骤进行：\n"
                    "1、确保分选室玻璃干净透明。\n"
                    "2、确保背景板干净无异物。\n"
                    "3、将背景板从蓝色面翻转至白色面。\n"
                    "4、点击自动校正按钮开始一键校正, 等待校正完成。\n"
                    "5、将背景板从白色面翻转至蓝色面。\n"
                    "6、校正结束。");
    */
    infoStr = QString("%1\n\n%2\n%3\n%4\n%5\n%6\n%7")
        .arg(myLan.auto_calibrate_tips)
        .arg(myLan.auto_calibrate_step1)
        .arg(myLan.auto_calibrate_step2)
        .arg(myLan.auto_calibrate_step3)
        .arg(myLan.auto_calibrate_step4)
        .arg(myLan.auto_calibrate_step5)
        .arg(myLan.auto_calibrate_step6);


    autoLabel = new myLabel(infoStr, pageAutoCalibrate);

    QVBoxLayout* mainLayout = new QVBoxLayout(pageAutoCalibrate);
    mainLayout->addWidget(autoLabel);
}

/* 一键自动校正 */
void StatusInfoPage::autoCalibrateSignal()
{
    myMessageBox* msgBox = new myMessageBox(MSG_QUES, myLan.auto_calibrate_step3);
    int ret = msgBox->exec();
    if (ret == QDialog::Accepted)
    {
        infoWidget->setLabelText(myLan.msg_auto_calibrating);
        infoWidget->delayShow();

        /* start auto calibration */
        for (int i = 0; i < struCnfg.struLevelInfo[struGsh.nLevel].nUnitLevelTotal; i++)
        {//校正系数获取
            int nUnitAddr = struCnfg.struLevelInfo[struGsh.nLevel].nUnitId[i];
            MySerial.com1Write(CMD_UNIT_CAMERA, UNIT, struGsh.nLevel, nUnitAddr, 0, 1,
                200, 200, 200, 3);
        }
        myFlow.sleep(2);
        for (int i = 0; i < struCnfg.struLevelInfo[struGsh.nLevel].nUnitLevelTotal; i++)
        {//校正系数保存
            int nUnitAddr = struCnfg.struLevelInfo[struGsh.nLevel].nUnitId[i];
            MySerial.com1Write(CMD_UNIT_CAMERA, UNIT, struGsh.nLevel, nUnitAddr, 0, 3,
                200, 200, 200, 3);
        }
        infoWidget->hide();

        msgBox = new myMessageBox(MSG_QUES, myLan.auto_calibrate_step5);
        msgBox->exec();
    }
}

/* howto page test */
void StatusInfoPage::CreateGetHowToWidget()
{
    /* page init */
//    helpview = new QWebView(pageHowTo);
//    helpview->setUrl(QUrl::fromLocalFile("/userdata/help/index.html"));

//    QVBoxLayout *mainLay = new QVBoxLayout(pageHowTo);
//    mainLay->addWidget(helpview);
}

/* 响应获取系统帮助按钮 */
void StatusInfoPage::reloadHowTo()
{
    QTime time;
    time.start();

    //    helpview->setUrl(QUrl::fromLocalFile("/userdata/help/index.html"));
}

/*!
 * \brief StatusInfoPage::sendAlarmSms
 *        有报警时发送提示短信
 */
void StatusInfoPage::sendAlarmSms()
{
    m_pageSetSms->sendAlarmSms();
}

/*!
 * \brief StatusInfoPage::updateAlarmStatus
 *        更新报警状态
 */
void StatusInfoPage::updateAlarmStatus()
{
    m_pageSetSms->updateAlarmStatus();
}


qint64 StatusInfoPage::getQByteArrayMax(QByteArray a, int byteNum)
{
    quint64 max = 0;
    quint64 tmp = 0;

    if (byteNum > 8)
    {
        return -1;
    }

    if (a.size() >= byteNum)
    {
        for (int i = 0; i < a.size(); i += byteNum)
        {
            tmp = 0;
            for (int j = byteNum - 1; j >= 0; j--)
            {
                tmp += ((quint64)a.at(i + j) << (8 * (byteNum - 1 - j)));
            }
            if (max < tmp)
            {
                max = tmp;
            }
        }
    }

    return max;
}
