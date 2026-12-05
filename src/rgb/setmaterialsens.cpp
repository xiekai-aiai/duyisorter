/*!
 * \Copyright   Copyright (C) 2013 Hefei Duyi Optoelectronic Technology Inc.\n
 *              All rights reserved.
 * \file        setmaterialsens.cpp
 * \brief       彩色机型设置灵敏度界面源文件
 * \date        2026.11.21
 */
#include "setmaterialsens.h"
#include "unilog.h"
#include "sqlitemgr.h"
#include "aihelper.h"
#include "cmdworker.h"
#include "cmdudpmanager.h"
#include "common/mymessagebox.h"
#include "common/paramsyncdialog.h"
#include <QStyle>
#include <QApplication>
#include <QPointer>

setMaterialSens::setMaterialSens(QWidget* parent) :
    QWidget(parent)
{
    currentChan = 0;
    currentPage = 0;
    algorithmType = 0;
    colorDiffLbl = 0;
    colorDiffEdit = 0;
    setFixedSize(LCD_WIDTH - 20, LCD_HEIGHT - LCD_TITLE_HEIGHT - LCD_TITLE_HEIGHT - 20);

    /* 本页输入框统一深蓝线框风（lineedit 九宫格三态） */
    setStyleSheet(
        "QLineEdit {"
        "  border-width: 4px 4px 4px 4px;"
        "  border-style: solid;"
        "  border-color: transparent;"
        "  border-image: url(:/res/png2/lineedit/lineedit_normal.png) 4 4 4 4 stretch stretch;"
        "  background: transparent;"
        "  color: #E8F6FF;"
        "  font-size: 18px;"
        "  padding: 0px 6px;"
        "}"
        "QLineEdit:hover {"
        "  border-image: url(:/res/png2/lineedit/lineedit_hover.png) 4 4 4 4 stretch stretch;"
        "}"
        "QLineEdit:focus {"
        "  border-image: url(:/res/png2/lineedit/lineedit_focus.png) 4 4 4 4 stretch stretch;"
        "}"
        "QLineEdit:disabled {"
        "  border-image: url(:/res/png2/lineedit/lineedit_disabled.png) 4 4 4 4 stretch stretch;"
        "  color: #5A7686;"
        "}");

    // 状态列表
    listWidget = new myListWidget;
    listWidget->setFixedWidth(LCD_WIDTH == 640 ? 200 : 216);
    listWidget->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);  // 禁止左右滑条
    listWidget->setViewMode(QListView::ListMode);
    listWidget->setMovement(QListView::Static);
    listWidget->setIconSize(QSize(32, 32));
    listWidget->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    listWidget->setSpacing(0);
    listWidget->setUniformItemSizes(true);  // 所有行高度一致
    listWidget->setStyleSheet(
        "QListWidget {"
        "  background: transparent;"
        "  border: none;"
        "  border-image: url(:/res/png2/sidelist/list_panel.png) 12 12 12 12 stretch stretch;"
        "  padding: 10px 10px;"
        "  outline: none;"
        "}"
        "QListWidget::item {"
        "  background-color: rgba(13, 34, 50, 0.55);"
        "  border: 1px solid #2A5B6E;"
        "  border-radius: 8px;"
        "  color: #DCEEF5;"
        "  font-size: 12px;"
        "  padding: 0px 10px;"
        "}"
        "QListWidget::item:hover {"
        "  background-color: rgba(24, 54, 74, 0.72);"
        "  border: 1px solid #3FA9BF;"
        "  color: #FFFFFF;"
        "}"
        "QListWidget::item:selected {"
        "  background-color: rgba(20, 58, 76, 0.75);"
        "  border: 1px solid #45D2E4;"
        "  color: #FFFFFF;"
        "}"
        "QScrollBar:vertical {"
        "  width: 6px; background: transparent; margin: 6px 0;"
        "}"
        "QScrollBar::handle:vertical {"
        "  background: #2A6076; border-radius: 3px; min-height: 40px;"
        "}"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }"
    );

    // 0: 常规算法
    statusListItem[0] = new myListWidgetItem(myLan.material_general, QIcon(":/res/png2/algo_item/general_list.png"), QSize(190, 56));
    listWidget->addItem(statusListItem[0]);

    // 1: 形选算法
    statusListItem[1] = new myListWidgetItem(myLan.material_shape, QIcon(":/res/png2/algo_item/shape_list.png"), QSize(190, 56));
    listWidget->addItem(statusListItem[1]);

    // 2: 传统智能算法
    statusListItem[2] = new myListWidgetItem(myLan.ai_analysis, QIcon(":/res/png2/algo_item/svm.png"), QSize(190, 56));
    listWidget->addItem(statusListItem[2]);

    // 4： 深度学习（图标与算法设置页右侧一致）
    statusListItem[4] = new myListWidgetItem(tr("深度学习"),
                                             QIcon(":/res/png2/algo_item/dl.png"), QSize(190, 56));
    listWidget->addItem(statusListItem[4]);

    // 列表项字号统一压到 12px，保证「AI智能算法」等长名称完整显示（不省略）
    {
        QFont itemFont = font();
        itemFont.setPixelSize(12);
        for (myListWidgetItem *it : {statusListItem[0], statusListItem[1], statusListItem[2], statusListItem[4]}) {
            if (it) it->setFont(itemFont);
        }
    }

    // 默认选中第一列
    listWidget->setCurrentRow(0);

    QFont font;
    if (LCD_WIDTH == 1024)
    {
        font.setPixelSize(24);
    }
    else
    {
        font.setPixelSize(16);
    }
    myFlow.getArithmeticName();

    tabBar = new MyTabBar(this);
    tabBar->setFont(font);
    for (int i = 0; i < struCnfg.nLevelTotal; i++)
    {
        for (int j = 0; j < struCnfg.struLevelInfo[i].nIdentifyGroupTotal; j++)
        {
            tabBar->insertTab(i * struCnfg.struLevelInfo[i].nIdentifyGroupTotal + j, myString.sIdentifyGroupName[i][j]);
        }
    }
    tabBar->setStyleSheet(
        "QTabBar::tab {"
        "  min-height: 40; min-width: 100;"
        "  border-width: 8px 14px 8px 14px;"
        "  border-style: solid;"
        "  border-color: transparent;"
        "  border-image: url(:/res/png2/sidelist/btn_line_normal.png) 8 14 8 14 stretch stretch;"
        "  color: #B8D8E4;"
        "  padding: 0px;"
        "}"
        "QTabBar::tab:hover {"
        "  border-width: 8px 16px 8px 16px;"
        "  border-style: solid;"
        "  border-color: transparent;"
        "  border-image: url(:/res/png2/button/btn_pressed.png) 8 16 8 16 stretch stretch;"
        "  color: #FFFFFF;"
        "}"
        "QTabBar::tab:selected {"
        "  border-image: url(:/res/png2/sidelist/btn_line_active.png) 8 14 8 14 stretch stretch;"
        "  color: #FFFFFF;"
        "}"
        "QTabBar::scroller { width: 30; }");
    /* 去掉未选中页签下方的基线白线 */
    tabBar->setDrawBase(false);
    stackedWidget = new QStackedWidget(this);

    // 0: 常规算法
    pageGeneral = new QWidget();
    createGeneralPage();

    // 1: 形选算法
    pageShape = new QWidget();
    createShapePage();

    // 2: 传统智能
    pageAI = new QWidget();
    createAIPage();

    // 花生定制算法页面
    pagePeanut = new QWidget();
    createPeanutPage();

    // 西瓜籽定制算法页面
    pageWatermelon = new QWidget();
    createWatermelonPage();

    // 茶叶机型定制算法页面
    pageTea = new QWidget();
    createTeaPage();

    // 4: AI智能
    pageAi = new QWidget();
    createAiPage();

    // 智能保留参数页面
    m_pageAIRsv = new PageReserved();
    m_pageAIRsv->setComponentsHidden(QList<int>() << PageReserved::COMPONENT_TABBAR);

    // 保留算法页面
    m_pageGeneralRsv = new QWidget();
    createRsvPage();

    algorithmType = 0;
    upTabBar();
    updateListWidget();

    // 取消
    cancelBtn = new myPushButton(myLan.back, myIcon.Action_Back);
    cancelBtn->setMaximumSize(QSize(BTN_WIDTH, BTN_HEIGHT - 3));
    cancelBtn->hide();

    // 灵敏度偏置
//    m_sensBiasBtn  = new myPushButton("",myIcon.Action_Configure, true, true, this);
    /* 齿轮入口：常态亮青、操作员级禁用态暗青，保持整体科技主题 */
    QIcon gearIcon;
    gearIcon.addFile(":/res/png2/setting_gear.png", QSize(), QIcon::Normal);
    gearIcon.addFile(":/res/png2/setting_gear_off.png", QSize(), QIcon::Disabled);
    m_sensBiasBtn = new myPushButton("", gearIcon, true, true, this);
    /* 固定尺寸，避免被布局拉伸成整屏线框 */
    m_sensBiasBtn->setFixedSize(72, 72);
    m_sensBiasBtn->setIconSize(QSize(40, 40));
    m_sensBiasBtn->hide();

    /* 底部按钮统一线框风 */
    const QString sensBtnStyle =
        "QPushButton {"
        "  text-align: center; outline: none;"
        "  border-width: 8px 14px 8px 14px; border-style: solid; border-color: transparent;"
        "  border-image: url(:/res/png2/sidelist/btn_line_normal.png) 8 14 8 14 stretch stretch;"
        "  color: #DCEEF5; font-size: 14px; padding: 0px;"
        "}"
        "QPushButton:hover, QPushButton:pressed {"
        "  border-image: url(:/res/png2/sidelist/btn_line_active.png) 8 14 8 14 stretch stretch;"
        "  color: #FFFFFF;"
        "}";
    cancelBtn->setStyleSheet(sensBtnStyle);
    /* 齿轮入口只保留图标本身，不要底框贴图 */
    m_sensBiasBtn->setStyleSheet(
        "QPushButton { background: transparent; border: none; }"
        "QPushButton:hover { background: rgba(56,200,220,0.12); border-radius: 8px; }"
        "QPushButton:pressed { background: rgba(56,200,220,0.22); border-radius: 8px; }");

    // 页面布局
    sensPageGridLayout = new QGridLayout(this);
    sensPageHBLayout1 = new QHBoxLayout();
    sensPageHBLayout1->addWidget(tabBar, 0, Qt::AlignHCenter);
    sensPageGridLayout->addLayout(sensPageHBLayout1, 0, 0, 1, 1);

    sensPageHBLayout2 = new QHBoxLayout();
    sensPageHBLayout2->addWidget(listWidget);
    sensPageHBLayout2->addWidget(stackedWidget);
    sensPageGridLayout->addLayout(sensPageHBLayout2, 1, 0, 1, 1);

    sensPageHBLayout3 = new QHBoxLayout();
    sensPageHBLayout3->addWidget(cancelBtn);
    horizontalSpacer = new QSpacerItem(10, BTN_HEIGHT, QSizePolicy::Expanding, QSizePolicy::Fixed);
    sensPageHBLayout3->addItem(horizontalSpacer);
    sensPageHBLayout3->addWidget(m_sensBiasBtn, 0, Qt::AlignRight | Qt::AlignVCenter);
    sensPageGridLayout->addLayout(sensPageHBLayout3, 2, 0, 1, 1);

    if (LCD_WIDTH == 640)
    {
        sensPageHBLayout1->setMargin(0);
        sensPageHBLayout2->setMargin(0);
        sensPageHBLayout3->setMargin(0);
        sensPageGridLayout->setMargin(0);
    }

    // 槽函数
    connect(cancelBtn, SIGNAL(pressed()), this, SLOT(onCancelBtnClickedSlt()));
    connect(listWidget, SIGNAL(currentRowChanged(int)), stackedWidget, SLOT(setCurrentIndex(int)));
    connect(listWidget, SIGNAL(currentRowChanged(int)), this, SLOT(upTabBar()));
    connect(tabBar, SIGNAL(currentChanged(int)), this, SLOT(updateStackWidget(int)));
    connect(m_sensBiasBtn, SIGNAL(pressed()), this, SLOT(onSensBiasBtnPressed()));
}

void setMaterialSens::createAiPage()
{
    m_sigMapper = new QSignalMapper(this);
    m_sigCheckMapper = new QSignalMapper(this);
    m_sigAreaThresholdMapper = new QSignalMapper(this);
    m_sigAreaModeMapper = new QSignalMapper(this);

    /* ---------------- 与设计稿一致的样式 ---------------- */
    /* 卡片：深底 + 细框 + 圆角 */
    const QString panelStyle = QString(
        "#clsPanel {"
        "  background: qlineargradient(x1:0, y1:0, x2:1, y2:1,"
        "    stop:0 rgba(22, 58, 82, 72%), stop:1 rgba(7, 22, 34, 86%));"
        "  border: 1px solid rgba(79, 209, 232, 14%);"
        "  border-radius: 8px;"
        "}");
    /* 卡片头部：底部一条分隔线 */
    const QString headStyle = QString(
        "#clsHead {"
        "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1,"
        "    stop:0 rgba(19, 52, 74, 55%), stop:1 rgba(10, 28, 40, 25%));"
        "  border: none;"
        "  border-bottom: 1px solid rgba(79, 209, 232, 14%);"
        "}");
    /* 类别行：常态 / 未勾选（暗化） */
    const QString rowStyle = QString(
        "#clsRow {"
        "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1,"
        "    stop:0 rgba(14, 38, 54, 55%), stop:1 rgba(8, 22, 34, 55%));"
        "  border: 1px solid rgba(79, 209, 232, 12%);"
        "  border-radius: 6px;"
        "}"
        "#clsRow:hover {"
        "  border-color: rgba(127, 240, 255, 42%);"
        "}"
        "#clsRow QLabel {"
        "  color: #DDF4FF; font-size: 17px;"
        "}"
        "#clsRow[clsEnabled=\"false\"] {"
        "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1,"
        "    stop:0 rgba(9, 24, 34, 30%), stop:1 rgba(5, 14, 22, 30%));"
        "  border-color: rgba(79, 209, 232, 6%);"
        "}");
    /* 数值输入框：84x34 深底细框 */
    const QString numStyle = QString(
        "QLineEdit {"
        "  border: 1px solid rgba(79, 209, 232, 28%);"
        "  border-radius: 4px;"
        "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1,"
        "    stop:0 rgba(10, 30, 44, 95%), stop:1 rgba(6, 18, 28, 95%));"
        "  color: #EAFBFF; font-size: 16px; padding: 0px 8px;"
        "}"
        "QLineEdit:focus {"
        "  border-color: #7FF0FF;"
        "}"
        "QLineEdit:disabled {"
        "  color: #3E5A68; border-color: rgba(79, 209, 232, 10%);"
        "}");
    /* 线框按钮：常态细线框 / 悬停实心 / 选中亮青描边（与前视/后视页签同款贴图） */
    const QString lineBtnStyle = QString(
        "QPushButton {"
        "  border-width: 8px 12px 8px 12px; border-style: solid; border-color: transparent;"
        "  border-image: url(:/res/png2/sidelist/btn_line_normal.png) 8 12 8 12 stretch stretch;"
        "  color: #BCDDEB; font-size: 14px; padding: 0px; outline: none;"
        "}"
        "QPushButton:hover {"
        "  border-image: url(:/res/png2/button/btn_pressed.png) 8 12 8 12 stretch stretch;"
        "  color: #FFFFFF;"
        "}"
        "QPushButton:disabled {"
        "  border-image: url(:/res/png2/sidelist/btn_line_normal.png) 8 12 8 12 stretch stretch;"
        "  color: #3E5A68;"
        "}");
    const QString modeStyle = lineBtnStyle + QString(
        "QPushButton:checked {"
        "  border-image: url(:/res/png2/sidelist/btn_line_active.png) 8 12 8 12 stretch stretch;"
        "  color: #F2FEFF;"
        "}");
    const QString labelStyle = "QLabel { color: #9FC6D8; font-size: 15px; }";

    /* ---------------- 外层：卡片 ---------------- */
    QVBoxLayout* pageOuterLayout = new QVBoxLayout(pageAi);
    pageOuterLayout->setContentsMargins(0, 0, 0, 0);
    pageOuterLayout->setSpacing(0);

    QWidget* panel = new QWidget(pageAi);
    panel->setObjectName("clsPanel");
    panel->setStyleSheet(panelStyle);
    panel->setAttribute(Qt::WA_StyledBackground, true);
    panel->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    pageOuterLayout->addWidget(panel);

    QVBoxLayout* panelLayout = new QVBoxLayout(panel);
    panelLayout->setContentsMargins(0, 0, 0, 12);
    panelLayout->setSpacing(10);

    /* ---------------- 卡片头部：类别筛选 ｜ 说明 ｜ 共 N 类 ｜ 分页 ---------------- */
    QWidget* headBar = new QWidget(panel);
    headBar->setObjectName("clsHead");
    headBar->setFixedHeight(48);
    headBar->setStyleSheet(headStyle);
    headBar->setAttribute(Qt::WA_StyledBackground, true);

    QHBoxLayout* headLayout = new QHBoxLayout(headBar);
    headLayout->setContentsMargins(16, 0, 16, 0);
    headLayout->setSpacing(12);

    myLabel* chipLbl = new myLabel(tr("类别筛选"), headBar);
    chipLbl->setFixedHeight(26);
    chipLbl->setStyleSheet(
        "QLabel {"
        "  color: #0A2029;"
        "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #9BF3FF, stop:1 #4FD1E8);"
        "  border-radius: 13px; padding: 0px 12px; font-size: 14px;"
        "}");

    /* 色差阈值：类别筛选之后，范围 0~255，调整后立即下发板卡并随方案 AI 参数保存 */
    colorDiffLbl = new myLabel(tr("色差阈值"), headBar);
    colorDiffLbl->setStyleSheet("QLabel { color: #8FB6C9; font-size: 14px; }");

    colorDiffEdit = new myLineEdit(QString::number(
        struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struAi.color_diff_threshold_), headBar);
    colorDiffEdit->setReadOnly(true);
    colorDiffEdit->setFixedSize(64, 32);
    colorDiffEdit->setAlignment(Qt::AlignCenter);
    colorDiffEdit->setStyleSheet(numStyle);
    connect(colorDiffEdit, SIGNAL(pressed()), this, SLOT(setColorDiffThresholdSlt()));

    modelPageCountLbl = new myLabel("共 0 类", headBar);
    modelPageCountLbl->setStyleSheet("QLabel { color: #7FB3C7; font-size: 14px; }");

    modelPagePrevBtn = new myPushButton(tr("上一页"), QIcon(), headBar);
    modelPageNextBtn = new myPushButton(tr("下一页"), QIcon(), headBar);
    modelPagePrevBtn->setFixedSize(96, 32);
    modelPageNextBtn->setFixedSize(96, 32);
    modelPagePrevBtn->setStyleSheet(lineBtnStyle);
    modelPageNextBtn->setStyleSheet(lineBtnStyle);

    modelPageInfoLbl = new myLabel("0 / 0", headBar);
    modelPageInfoLbl->setFixedWidth(64);
    modelPageInfoLbl->setAlignment(Qt::AlignCenter);
    modelPageInfoLbl->setStyleSheet("QLabel { color: #9FD0E0; font-size: 14px; }");

    headLayout->addWidget(chipLbl);
    headLayout->addWidget(colorDiffLbl);
    headLayout->addWidget(colorDiffEdit);
    headLayout->addStretch(1);
    headLayout->addWidget(modelPageCountLbl);
    headLayout->addSpacing(8);
    headLayout->addWidget(modelPagePrevBtn);
    headLayout->addWidget(modelPageInfoLbl);
    headLayout->addWidget(modelPageNextBtn);

    panelLayout->addWidget(headBar);

    /* ---------------- 类别行 ---------------- */
    pageModelParaLayout = new QVBoxLayout();
    pageModelParaLayout->setContentsMargins(12, 0, 12, 0);
    pageModelParaLayout->setSpacing(8);
    panelLayout->addLayout(pageModelParaLayout);
    panelLayout->addStretch(1);

    /* 不启用 / 选大 / 选小：对应 area_model_ 的 0 / 1 / 2（与 sortertypes.h 定义一致） */
    const int modeOrder[3] = { 0, 1, 2 };
    const QString modeText[3] = { tr("不启用"), tr("选大"), tr("选小") };

    for (int i = 0; i < MODEL_MAX_CLS_NUM; i++)
    {
        paraModelRow[i] = new QWidget(panel);
        paraModelRow[i]->setObjectName("clsRow");
        paraModelRow[i]->setStyleSheet(rowStyle);
        paraModelRow[i]->setFixedHeight(62);
        paraModelRow[i]->setAttribute(Qt::WA_Hover, true);
        paraModelRow[i]->setAttribute(Qt::WA_StyledBackground, true);

        paraModelHLayout[i] = new QHBoxLayout(paraModelRow[i]);
        paraModelHLayout[i]->setContentsMargins(14, 0, 14, 0);
        paraModelHLayout[i]->setSpacing(8);

        modelNameCbx[i] = new myCustomCheckBox("", true,
            CB_STYLE_APPLY, paraModelRow[i]);
        modelNameCbx[i]->setFixedSize(220, BTN_HEIGHT);

        thresholdLbl[i] = new myLabel(tr("精度"), paraModelRow[i]);
        thresholdLbl[i]->setStyleSheet(labelStyle);
        thresholdLineEdit[i] = new myLineEdit(QString("%1").arg(""), paraModelRow[i]);
        thresholdLineEdit[i]->setReadOnly(true);
        thresholdLineEdit[i]->setFixedSize(64, 34);
        thresholdLineEdit[i]->setAlignment(Qt::AlignCenter);
        thresholdLineEdit[i]->setStyleSheet(numStyle);

        areaThresholdLbl[i] = new myLabel(tr("面积阈值"), paraModelRow[i]);
        areaThresholdLbl[i]->setStyleSheet(labelStyle);
        areaThresholdLineEdit[i] = new myLineEdit(QString("0"), paraModelRow[i]);
        areaThresholdLineEdit[i]->setReadOnly(true);
        areaThresholdLineEdit[i]->setFixedSize(84, 34);
        areaThresholdLineEdit[i]->setAlignment(Qt::AlignCenter);
        areaThresholdLineEdit[i]->setStyleSheet(numStyle);

        paraModelHLayout[i]->addWidget(modelNameCbx[i]);
        paraModelHLayout[i]->addSpacing(6);
        paraModelHLayout[i]->addStretch(1);
        paraModelHLayout[i]->addWidget(thresholdLbl[i]);
        paraModelHLayout[i]->addWidget(thresholdLineEdit[i]);
        paraModelHLayout[i]->addSpacing(16);
        paraModelHLayout[i]->addWidget(areaThresholdLbl[i]);
        paraModelHLayout[i]->addWidget(areaThresholdLineEdit[i]);
        paraModelHLayout[i]->addSpacing(16);

        /* 选大 / 选小 / 不启用 三个互斥按钮 */
        for (int k = 0; k < 3; k++)
        {
            int mode = modeOrder[k];
            myPushButton* modeBtn = new myPushButton(modeText[k], QIcon(), paraModelRow[i]);
            modeBtn->setCheckable(true);
            modeBtn->setFixedSize(76, 32);
            modeBtn->setStyleSheet(modeStyle);
            areaModeBtn[i][mode] = modeBtn;
            paraModelHLayout[i]->addWidget(modeBtn);
            if (k < 2)
            {
                paraModelHLayout[i]->addSpacing(4);
            }

            m_sigAreaModeMapper->setMapping(modeBtn, i * 10 + mode);
            /* 必须用 clicked：按钮是 checkable，若在 pressed 里 setChecked，
               松开鼠标时 Qt 会把刚选中的按钮再切回未选中，表现为“点了选不中” */
            connect(modeBtn, SIGNAL(clicked()), m_sigAreaModeMapper, SLOT(map()));
        }

        pageModelParaLayout->addWidget(paraModelRow[i]);
        paraModelRow[i]->setVisible(false);

        m_sigCheckMapper->setMapping(modelNameCbx[i], i);
        connect(modelNameCbx[i], SIGNAL(pressed()), m_sigCheckMapper, SLOT(map()));

        m_sigMapper->setMapping(thresholdLineEdit[i], i);
        connect(thresholdLineEdit[i], SIGNAL(pressed()), m_sigMapper, SLOT(map()));

        m_sigAreaThresholdMapper->setMapping(areaThresholdLineEdit[i], i);
        connect(areaThresholdLineEdit[i], SIGNAL(pressed()), m_sigAreaThresholdMapper, SLOT(map()));
    }

    connect(m_sigMapper, SIGNAL(mapped(int)), this, SLOT(setThresholdLineEdit(int)));

    connect(m_sigCheckMapper, SIGNAL(mapped(int)), this, SLOT(setModelNameCbx(int)));

    connect(m_sigAreaThresholdMapper, SIGNAL(mapped(int)), this, SLOT(setAreaThresholdLineEdit(int)));

    connect(m_sigAreaModeMapper, SIGNAL(mapped(int)), this, SLOT(setAreaMode(int)));

    connect(modelPagePrevBtn, SIGNAL(pressed()), this, SLOT(onModelPagePrevSlt()));

    connect(modelPageNextBtn, SIGNAL(pressed()), this, SLOT(onModelPageNextSlt()));

    updateModeParaInfo();
}

void setMaterialSens::updateModeParaInfo()
{
    if (currentChan < 0)
    {
        LOG_INFO_STM("currentChan[" << currentChan << "] < 0");
        modeParaCount = 0;
        updateModelPage();
        return;
    }

    /* 色差阈值随方案(层级/识别分组)刷新 */
    if (colorDiffEdit != 0)
    {
        colorDiffEdit->setText(QString::number(
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struAi.color_diff_threshold_));
    }

    // 获取当前方案对应的模型ID
    QString modelId = QString::fromUtf8(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struAi.modelId);
    LOG_INFO_STM("current level:" << struGsh.nLevel << ", current identify group:" << currentChan << ", modelId:" << modelId.toStdString());

    modeParaCount = 0;
    updateModelPage();

    QVector<ModelClsParam> cls_vec;
    if (!SQLiteMgr::Instance().LoadModelClsParam(modelId, cls_vec))
    {
        LOG_ERROR_STM("failed to load cls param, model id:" << modelId.toStdString());
        return;
    }

    if (cls_vec.empty())
    {
        LOG_ERROR_STM("model id:" << modelId.toStdString() << " have no cls!");
        return;
    }

    /* 数据库行序不可靠：先按 cls_id 从小到大排序，再按 cls_id 去重（同类别只保留首行） */
    std::sort(cls_vec.begin(), cls_vec.end(),
        [](const ModelClsParam& a, const ModelClsParam& b) {
            return a.cls_id_ < b.cls_id_;  // 从小到大
        });

    QVector<ModelClsParam> uniq_vec;
    for (int idx = 0; idx < cls_vec.size(); idx++)
    {
        if (!uniq_vec.isEmpty() && (uniq_vec.last().cls_id_ == cls_vec.at(idx).cls_id_))
        {
            LOG_WARN_STM("duplicate cls id:" << (int)cls_vec.at(idx).cls_id_
                << ", model:" << modelId.toStdString() << ", skip");
            continue;
        }
        uniq_vec.append(cls_vec.at(idx));
    }
    cls_vec = uniq_vec;

    if (cls_vec.size() > MODEL_MAX_CLS_NUM)
    {
        LOG_ERROR_STM("model id:" << modelId.toStdString() << " cls num:" << cls_vec.size() << " > " << MODEL_MAX_CLS_NUM);
        return;
    }

    /* 方案参数按 cls_id 匹配，不再依赖数据库行序，避免阈值/面积错位到别的类别 */
    const stu_ai& ai_param = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struAi;
    for (int idx = 0; idx < cls_vec.size(); idx++)
    {
        ModelClsParam& item = cls_vec[idx];

        const stu_ai_cls_para* saved = 0;
        for (int s = 0; s < MODEL_MAX_CLS_NUM; s++)
        {
            if (ai_param.struAiClsPara[s].cls_id_ == item.cls_id_)
            {
                saved = &ai_param.struAiClsPara[s];
                break;
            }
        }

        /* 兼容旧方案（方案里 cls_id 与数据库对不上）：退回按行序取 */
        if ((saved == 0) && (idx < MODEL_MAX_CLS_NUM))
        {
            saved = &ai_param.struAiClsPara[idx];
        }

        if (saved != 0)
        {
            item.is_apply_ = saved->is_apply_;
            item.threshold_ = saved->threshold_;
            item.area_model_ = saved->area_model_;
            item.area_threshold_ = saved->area_threshold_;
        }
    }

    modeParaCount = cls_vec.size();
    for (int i = 0; i < cls_vec.size(); i++)
    {
        ModelClsParam item = cls_vec.at(i);
        modeParaArr[i] = item;

        modelNameCbx[i]->setCheckBoxName(item.cls_name_);
        modelNameCbx[i]->setChecked(item.is_apply_);
        thresholdLineEdit[i]->setText(QString::number(item.threshold_));
        areaThresholdLineEdit[i]->setText(QString::number(item.area_threshold_));
        int areaMode = (item.area_model_ <= 2) ? item.area_model_ : 0;
        for (int m = 0; m < 3; m++)
        {
            areaModeBtn[i][m]->setChecked(m == areaMode);
        }
        updateClsRowEnable(i);
    }

    updateModelPage();
}

void setMaterialSens::setModelNameCbx(int index)
{
    LOG_TRACE_STM("index:" << index << ", check:" << modelNameCbx[index]->getChecked());
    modeParaArr[index].is_apply_ = modelNameCbx[index]->getChecked();
    updateClsRowEnable(index);
    setModeParaInfo();
}

void setMaterialSens::setThresholdLineEdit(int index)
{
    myInputPanel inputDlg(intType, 0, 100, thresholdLineEdit[index]->text().toInt());
    int ret = inputDlg.exec();
    if (ret == QDialog::Accepted)
    {
        int thresholdNum = inputDlg.getValue();
        QString str = QString("%1").arg(thresholdNum);
        thresholdLineEdit[index]->setText(str);
        modeParaArr[index].threshold_ = thresholdNum;
        setModeParaInfo();
    }
}

/*!
 * \brief 设置类别面积阈值
 */
void setMaterialSens::setAreaThresholdLineEdit(int index)
{
    myInputPanel inputDlg(intType, 0, 65535, areaThresholdLineEdit[index]->text().toInt());
    int ret = inputDlg.exec();
    if (ret == QDialog::Accepted)
    {
        int areaThreshold = inputDlg.getValue();
        areaThresholdLineEdit[index]->setText(QString("%1").arg(areaThreshold));
        modeParaArr[index].area_threshold_ = (quint16)areaThreshold;
        setModeParaInfo();
    }
}

/*!
 * \brief 设置色差阈值(0~255)：组 AreaParam 立即下发板卡，成功后随方案 AI 参数保存
 */
void setMaterialSens::setColorDiffThresholdSlt()
{
    if ((currentChan < 0) || (colorDiffEdit == 0))
    {
        return;
    }

    int value = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struAi.color_diff_threshold_;
    myInputPanel inputDlg(intType, 0, 255, value);
    if (inputDlg.exec() != QDialog::Accepted)
    {
        return;
    }

    int threshold = qBound(0, (int)inputDlg.getValue(), 255);
    colorDiffEdit->setText(QString::number(threshold));

    /* 色差阈值下发：bg_distance_ 填色差阈值，min_area_ 暂未使用固定为 0 */
    AreaParam areaParam;
    areaParam.bg_distance_ = (quint16)threshold;
    areaParam.min_area_ = 0;

    QByteArray request = cmdworker::AreaParamReqeust(areaParam);
    QSet<QString> ipSet = getAiIpSet(tabBar);
    bool success = true;
    for (const QString& ip : ipSet)
    {
        QByteArray response;
        bool ok = CmdUdpManager::instance().onSendCommand(QHostAddress(ip), AI_UPD_CMD_PORT, request,
            response, AI_RESPONSE_TIMEOUT);

        if (!ok)
        {
            success = false;
            LOG_ERROR_STM("color diff threshold opr ip:" << ip.toStdString() << " send command failed! requst body:" << request.toHex(' ').toUpper().toStdString());
            break;
        }

        CmdPackage cmd_pkg;
        ok = cmdworker::ParseCmdPkg(response, cmd_pkg);
        if (!ok)
        {
            success = false;
            LOG_ERROR_STM("color diff threshold opr ip:" << ip.toStdString() << " parse resonpse failed! request body:" << request.toHex(' ').toUpper().toStdString()
                << ", response body:" << response.toHex(' ').toUpper().toStdString());
            break;
        }

        int code = cmdworker::CommResponse(cmd_pkg).code_;
        if (AI_RESPONSE_SUCCESS != code)
        {
            success = false;
            LOG_ERROR_STM("color diff threshold opr ip:" << ip.toStdString() << ", request body:" << request.toHex(' ').toUpper().toStdString()
                << ", response:" << response.toHex(' ').toUpper().toStdString() << ", code:" << code);
            break;
        }

        LOG_INFO_STM("color diff threshold opr ip:" << ip.toStdString() << ", bg distance:" << threshold
            << ", request body:" << request.toHex(' ').toUpper().toStdString() << ", code:" << code);
    }

    /* 下发失败也照样保存到方案 */
    struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struAi.color_diff_threshold_ = (quint8)threshold;
    LOG_INFO_STM("level:" << struGsh.nLevel << ", chan:" << currentChan << ", color diff threshold:" << threshold);

    if (!success)
    {
        /* 统一系统提示样式（深色科技风），参数已保存，下次应用时重新下发 */
        myMessageBox msgBox(MSG_WARN, myLan.mdl_prm_app_failed, this);
        msgBox.exec();
    }
}

/*!
 * \brief 设置类别面积模式：key = 行号 * 10 + area_model_(0 不启用 / 1 选大 / 2 选小)
 */
void setMaterialSens::setAreaMode(int key)
{
    int index = key / 10;
    int mode = key % 10;
    if (index < 0 || index >= modeParaCount)
    {
        return;
    }

    LOG_TRACE_STM("index:" << index << ", area mode:" << mode);
    for (int m = 0; m < 3; m++)
    {
        areaModeBtn[index][m]->setChecked(m == mode);
    }
    modeParaArr[index].area_model_ = (quint8)mode;
    setModeParaInfo();
}

/*!
 * \brief 上一页
 */
void setMaterialSens::onModelPagePrevSlt()
{
    if (modelPageIndex > 0)
    {
        modelPageIndex--;
        updateModelPage();
    }
}

/*!
 * \brief 下一页
 */
void setMaterialSens::onModelPageNextSlt()
{
    int pages = (modeParaCount + modelPageSize - 1) / modelPageSize;
    if (modelPageIndex < pages - 1)
    {
        modelPageIndex++;
        updateModelPage();
    }
}

/*!
 * \brief 按当前页码刷新类别行显示与分页按钮状态
 */
void setMaterialSens::updateModelPage()
{
    int pages = (modeParaCount > 0) ? ((modeParaCount + modelPageSize - 1) / modelPageSize) : 0;

    if (modelPageIndex > pages - 1)
    {
        modelPageIndex = pages - 1;
    }
    if (modelPageIndex < 0)
    {
        modelPageIndex = 0;
    }

    for (int i = 0; i < MODEL_MAX_CLS_NUM; i++)
    {
        bool visible = (i < modeParaCount) && (i / modelPageSize == modelPageIndex);
        paraModelRow[i]->setVisible(visible);
    }

    modelPageCountLbl->setText(tr("共 %1 类").arg(modeParaCount));
    modelPageInfoLbl->setText(QString("%1 / %2").arg(pages > 0 ? (modelPageIndex + 1) : 0).arg(pages));
    modelPagePrevBtn->setEnabled(pages > 0 && modelPageIndex > 0);
    modelPageNextBtn->setEnabled(pages > 0 && modelPageIndex < pages - 1);
}

/*!
 * \brief 类别未勾选时，本行的置信度值/面积阈值/大小判断置灰
 */
void setMaterialSens::updateClsRowEnable(int index)
{
    if (index < 0 || index >= MODEL_MAX_CLS_NUM)
    {
        return;
    }

    bool enable = modeParaArr[index].is_apply_;
    thresholdLbl[index]->setEnabled(enable);
    thresholdLineEdit[index]->setEnabled(enable);
    areaThresholdLbl[index]->setEnabled(enable);
    areaThresholdLineEdit[index]->setEnabled(enable);
    for (int m = 0; m < 3; m++)
    {
        areaModeBtn[index][m]->setEnabled(enable);
    }

    /* 行卡片按勾选状态切换底色（对应设计稿未启用行的暗化） */
    paraModelRow[index]->setProperty("clsEnabled", enable);
    paraModelRow[index]->style()->unpolish(paraModelRow[index]);
    paraModelRow[index]->style()->polish(paraModelRow[index]);
}

void setMaterialSens::setModeParaInfo()
{
    QString modelId = QString::fromUtf8(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struAi.modelId);
    LOG_INFO_STM("current level:" << struGsh.nLevel << ", current identify group:" << currentChan << ",modeId:"
        << modelId.toStdString() << ", modeParaCount:" << modeParaCount);

    // 应用模型参数（按 cls_id 去重，防御数据库里的历史重复行）
    QVector<ModelParam> param_vec;
    QSet<int> sent_cls;
    for (int i = 0; i < modeParaCount; i++)
    {
        if (!modeParaArr[i].is_apply_)
        {
            continue;
        }

        if (sent_cls.contains((int)modeParaArr[i].cls_id_))
        {
            LOG_WARN_STM("duplicate cls id in request:" << (int)modeParaArr[i].cls_id_ << ", skip");
            continue;
        }
        sent_cls.insert((int)modeParaArr[i].cls_id_);

        ModelParam item;
        item.cls_id_ = modeParaArr[i].cls_id_;
        item.threshold_ = modeParaArr[i].threshold_;
        /* 面积选择：不启用/选大/选小 + 面积阈值，需随参数一起下发板卡 */
        item.area_model_ = modeParaArr[i].area_model_;
        item.area_threshold_ = modeParaArr[i].area_threshold_;
        param_vec.append(item);
    }

    /* 同步过程中会调用 processEvents 刷新对话框，这里加个重入保护，避免用户重复点"应用" */
    static bool is_syncing = false;
    if (is_syncing)
    {
        return;
    }
    is_syncing = true;

    QSet<QString> ipSet = getAiIpSet(tabBar);
    /* 带面积字段的参数包（5 字节/类别：类别+阈值+面积阈值+面积模式） */
    QByteArray request = cmdworker::ModelParamRequestByArea(param_vec);

    /* 逐块下发前先按 IP 排序，保证列表与日志顺序稳定（QSet 本身无序） */
    QStringList ipList = ipSet.values();
    ipList.sort();
    const int ipTotal = ipList.size();

    /* 弹出与"模型上传"同风格的深色进度对话框，逐块刷新每块板卡的同步结果 */
    QPointer<ParamSyncDialog> syncDlg;
    if (ipTotal > 0)
    {
        syncDlg = new ParamSyncDialog(this, tr("正在同步模型参数"), ipList);
        syncDlg->setAttribute(Qt::WA_DeleteOnClose);
        syncDlg->setSubText(tr("AI板卡逐个下发中，请勿断电或退出"));
        syncDlg->show();
        syncDlg->raise();
        QApplication::processEvents();
    }
    const bool showSyncList = !syncDlg.isNull();

    /* 单块失败只记录、不中断，保证一台异常不会拖累其余板卡 */
    QStringList failedIps;
    for (int ipIdx = 0; ipIdx < ipTotal; ipIdx++)
    {
        const QString& ip = ipList.at(ipIdx);

        if (!syncDlg.isNull())
        {
            syncDlg->setRowState(ip, ParamSyncDialog::RowSyncing, tr("同步中…"), tr("下发中"));
            QApplication::processEvents();
        }

        QByteArray response;
        bool ok = CmdUdpManager::instance().onSendCommand(QHostAddress(ip), AI_UPD_CMD_PORT, request,
            response, AI_RESPONSE_TIMEOUT);

        if (!ok)
        {
            failedIps << ip;
            if (!syncDlg.isNull())
            {
                syncDlg->setRowState(ip, ParamSyncDialog::RowFail, tr("同步失败"), tr("无响应(超时)"));
            }
            LOG_ERROR_STM("model cls threshold opr  ip:" << ip.toStdString() << " send command failed! requst body:" << request.toHex(' ').toUpper().toStdString());
            continue;
        }

        CmdPackage cmd_pkg;
        ok = cmdworker::ParseCmdPkg(response, cmd_pkg);
        if (!ok)
        {
            failedIps << ip;
            if (!syncDlg.isNull())
            {
                syncDlg->setRowState(ip, ParamSyncDialog::RowFail, tr("同步失败"), tr("响应解析异常"));
            }
            LOG_ERROR_STM("model cls threshold opr ip:" << ip.toStdString() << " parse resonpse failed! request body:" << request.toHex(' ').toUpper().toStdString()
                << ", response body:" << response.toHex(' ').toUpper().toStdString());
            continue;
        }

        int code = cmdworker::CommResponse(cmd_pkg).code_;
        if (AI_RESPONSE_SUCCESS != code)
        {
            failedIps << ip;
            if (!syncDlg.isNull())
            {
                syncDlg->setRowState(ip, ParamSyncDialog::RowFail, tr("同步失败"), tr("返回码%1").arg(code));
            }
            LOG_ERROR_STM("model cls threshold opr ip:" << ip.toStdString() << ",model cls threshold send command:" << request.toHex(' ').toUpper().toStdString() << ", response:"
                << response.toHex(' ').toUpper().toStdString() << ", code:" << code);
            continue;
        }

        if (!syncDlg.isNull())
        {
            syncDlg->setRowState(ip, ParamSyncDialog::RowOk, tr("同步成功"), tr("已下发"));
        }
        LOG_INFO_STM("model cls threshold opr ip:" << ip.toStdString() << ",model cls threshold send command:" << request.toHex(' ').toUpper().toStdString() << ", response:"
            << response.toHex(' ').toUpper().toStdString() << ", code:" << code);
    }

    if (!syncDlg.isNull())
    {
        /* 对话框保持显示，由用户点"关闭"收起 */
        const int okCount = ipTotal - failedIps.size();
        syncDlg->finishSync(failedIps.isEmpty()
                ? tr("模型参数同步完成：%1块板卡全部成功").arg(ipTotal)
                : tr("模型参数同步完成：成功%1块，失败%2块").arg(okCount).arg(failedIps.size()),
            failedIps.isEmpty() ? tr("参数已保存到当前方案")
                                : tr("参数已保存到当前方案，失败板卡可再次应用重试"));
    }

    // 将当前设置的模型分类参数保存到方案中（下发失败也照样保存）
    for (int i = 0; i < modeParaCount; ++i)
    {
        LOG_TRACE_STM("level:" << struGsh.nLevel << ", currentChan:" << currentChan << ",modelId:" << modelId.toStdString() << ", cls id:" << (int)modeParaArr[i].cls_id_ << ", threshold:" << (int)modeParaArr[i].threshold_
            << ", is_apply:" << (int)modeParaArr[i].is_apply_ << ", area_model:" << (int)modeParaArr[i].area_model_
            << ", area_threshold:" << (int)modeParaArr[i].area_threshold_);
        struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struAi.struAiClsPara[i].cls_id_ = modeParaArr[i].cls_id_;
        struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struAi.struAiClsPara[i].threshold_ = modeParaArr[i].threshold_;
        struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struAi.struAiClsPara[i].is_apply_ = modeParaArr[i].is_apply_;
        struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struAi.struAiClsPara[i].area_model_ = modeParaArr[i].area_model_;
        struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struAi.struAiClsPara[i].area_threshold_ = modeParaArr[i].area_threshold_;
    }

    myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_PISTACHIO, 0);
    myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_PISTACHIO, 0);

    if (!showSyncList && !failedIps.isEmpty())
    {
        /* 列表对话框不可用时的兜底提示：参数已经保存进方案，下次应用时会重新下发 */
        failedIps.removeDuplicates();
        myMessageBox msgBox(MSG_WARN,
            QString("%1\n%2\n%3")
                .arg(myLan.mdl_prm_app_failed)
                .arg(tr("参数已保存到方案，以下板卡未更新："))
                .arg(failedIps.join("、")),
            this);
        msgBox.exec();
    }

    is_syncing = false;
}

/**
 * @brief setMaterialSens::onCancelBtnClickedSlt
 */
void setMaterialSens::onCancelBtnClickedSlt()
{
    //! 智能保留界面返回
    if (stackedWidget->currentWidget() == m_pageAIRsv)
    {
        stackedWidget->setCurrentIndex(listWidget->currentRow());
        return;
    }

    emit goToHomePageSig();
}

/**
 * @brief setMaterialSens::updateAll
 * 更新整个页面
 */
void setMaterialSens::updateAll()
{
    updateListWidget();
    updateGeneralList();
    updateAIList();
    updateShapeList();
    updatePeanutList();
    updateWatermelonList();
    updateTeaList();
    updateRsvList();
    algorithmType = 0;
    upTabBar();
    updateSensBiasBtn();
    updateModeParaInfo();
}

/**
 * @brief setMaterialSens::upTabBar
 * 更新tabBar
 */
void setMaterialSens::upTabBar()
{
    for (int i = tabBar->count() - 1; i >= 0;i--)
    {
        tabBar->removeTab(i);
    }

    algorithmType = 0;

    for (int i = 0; i < struCnfg.nLevelTotal; i++)
    {
        for (int j = 0; j < struCnfg.struLevelInfo[i].nIdentifyGroupTotal; j++)
        {
            tabBar->insertTab(i * struCnfg.struLevelInfo[i].nIdentifyGroupTotal + j, myString.sIdentifyGroupName[i][j]);
        }
    }

    int caseValue = struCnfp.nMatAssembleMode;

    if (caseValue == PARAMS_ALL_SEPARATE)
    {             // 单独设置
        for (int i = 0; i < tabBar->count(); i++)
        {
            tabBar->setTabEnabled(i, true);
        }
    }
    else if (caseValue == PARAMS_FRONT_REAR_SAME)
    {    // 前后视相同
        for (int i = 0; i < tabBar->count(); i++)
        {
            if (i % 2 == 0)
            {
                tabBar->setTabEnabled(i, true);
            }
            else
            {
                tabBar->setTabEnabled(i, false);
            }
        }
    }
    else if (caseValue == PARAMS_FIRST_SECOND_SAME)
    { // 一二三次相同
        for (int j = 0; j < struCnfg.nLevelTotal; j++)
        {
            for (int i = 0;i < tabBar->count() / struCnfg.nLevelTotal;i++)
            {
                if (i < 2)
                {
                    tabBar->setTabEnabled(i + j * (tabBar->count() / struCnfg.nLevelTotal), true);
                }
                else
                {
                    tabBar->setTabEnabled(i + j * (tabBar->count() / struCnfg.nLevelTotal), false);
                }
            }
        }
    }
    else if (caseValue == PARAMS_ALL_SAME)
    {          // 所有相同
        for (int i = 0;i < tabBar->count();i++)
        {
            if (i == 0)
            {
                tabBar->setTabEnabled(i, true);
            }
            else
            {
                tabBar->setTabEnabled(i, false);
            }
        }
    }
    tabBar->setCurrentIndex(FIRST_UNIT);
}

/**
 * @brief setMaterialSens::updateListWidget
 * 更新总体算法列表，传统，智能，形状
 */
void setMaterialSens::updateListWidget()
{
    int i;
    bool bFlag = false;

    LOG_INFO_STM("stackedWidget size:" << stackedWidget->count() << ", list widget count:"
        << listWidget->count() << ", ai enable:" << myFlow.getArithEnable(struGsh.nLevel, currentChan, ARITH_PISTACHIO));

    listWidget->clear();
    while (stackedWidget->count() > 0)
    {
        QWidget* widget = stackedWidget->widget(0); // 始终取索引 0
        stackedWidget->removeWidget(widget);        // 从堆栈中移除
    }

    listWidget->setSpacing(10);

    for (i = 0; i < MAX_GENERAL;i++)
    {
        if (myFlow.getArithEnable(struGsh.nLevel, currentChan, i))
        {
            if (struCnfe.nEnableMaizeDoubleView == 1 && (struCnfg.nLang == LANG_CHS))
            {
                statusListItem[0] = new myListWidgetItem("深霉算法", myIcon.Sorter_RGB, QSize(BTN_WIDTH - 20, ICON_WID * 2));
            }
            else
            {
                statusListItem[0] = new myListWidgetItem(myLan.material_general, QIcon(":/res/png2/algo_item/general_list.png"), QSize(BTN_WIDTH - 20, ICON_WID * 2));
            }
            listWidget->addItem(statusListItem[0]);
            stackedWidget->addWidget(pageGeneral);
            LOG_TRACE_STM("general i:" << i << ", alg enable:" << myFlow.getArithEnable(struGsh.nLevel, currentChan, i) << ", struCnfe.nEnableMaizeDoubleView:" << struCnfe.nEnableMaizeDoubleView);
            break;
        }
    }
    for (i = MAX_GENERAL; i < MAX_GENERAL + MAX_SHAPE;i++)
    {
        if (myFlow.getArithEnable(struGsh.nLevel, currentChan, i) == 1 || myFlow.getArithEnable(struGsh.nLevel, currentChan, ARITH_SCALE_B) == 1)
        {
            statusListItem[1] = new myListWidgetItem(myLan.material_shape, QIcon(":/res/png2/algo_item/shape_list.png"), QSize(BTN_WIDTH - 20, ICON_WID * 2));
            listWidget->addItem(statusListItem[1]);
            stackedWidget->addWidget(pageShape);
            LOG_TRACE_STM("shape i:" << i << ", alg enable:" << myFlow.getArithEnable(struGsh.nLevel, currentChan, i)
                << ", ARITH_SCALE_B:" << myFlow.getArithEnable(struGsh.nLevel, currentChan, ARITH_SCALE_B));
            break;
        }
    }
    for (i = ARITH_INTEL_A; i < ARITH_INTEL_A + MAX_AI;i++)
    {

        if (myFlow.getArithEnable(struGsh.nLevel, currentChan, i))
        {
            if (struCnfe.nEnableMaizeDoubleView == 1 && (struCnfg.nLang == LANG_CHS))
            {
                statusListItem[2] = new myListWidgetItem("浅霉算法", myIcon.Sorter_RGB, QSize(BTN_WIDTH - 20, ICON_WID * 2));
            }
            else
            {
                statusListItem[2] = new myListWidgetItem(myLan.ai_analysis, QIcon(":/res/png2/algo_item/svm.png"), QSize(BTN_WIDTH - 20, ICON_WID * 2));
            }
            listWidget->addItem(statusListItem[2]);
            stackedWidget->addWidget(pageAI);
            LOG_TRACE_STM("智能 i:" << i << ",alg enable:" << myFlow.getArithEnable(struGsh.nLevel, currentChan, i) << ",struCnfg.nLang:" << struCnfg.nLang
                << ",struCnfe.nEnableMaizeDoubleView:" << struCnfe.nEnableMaizeDoubleView);
            break;
        }
    }

    //! 仅玉米双视图机型增加智能保留参数
    if (struCnfe.nEnableMaizeDoubleView == 1)
    {
        if (myFlow.getArithEnable(struGsh.nLevel, currentChan, ARITH_RESERVED))
        {
            statusListItem[6] = new myListWidgetItem(myLan.material_reserved, myIcon.Sorter_RGB, QSize(BTN_WIDTH - 20, ICON_WID * 2));
            listWidget->addItem(statusListItem[6]);
            stackedWidget->addWidget(m_pageGeneralRsv);
        }
        if (myFlow.getArithEnable(struGsh.nLevel, currentChan, ARITH_INTEL_A))
        {
            stackedWidget->addWidget(m_pageAIRsv);
        }

        LOG_TRACE_STM("nEnableMaizeDoubleView:" << struCnfe.nEnableMaizeDoubleView << ",myFlow.getArithEnable(struGsh.nLevel, currentChan, ARITH_INTEL_A):"
            << myFlow.getArithEnable(struGsh.nLevel, currentChan, ARITH_INTEL_A) << ",nArithmeticEnable[ARITH_INTEL_A]:" << myFlow.getArithEnable(struGsh.nLevel, currentChan, ARITH_INTEL_A));
    }

    // 实现AI智能
    if (myFlow.getArithEnable(struGsh.nLevel, currentChan, ARITH_PISTACHIO) == 1)
    {
        statusListItem[4] = new myListWidgetItem(tr("深度学习"),
                                                 QIcon(":/res/png2/algo_item/dl.png"), QSize(190, 56));
        listWidget->addItem(statusListItem[4]);
        stackedWidget->addWidget(pageAi);
        LOG_TRACE_STM("myFlow.getArithEnable(struGsh.nLevel, currentChan, ARITH_PISTACHIO):" << myFlow.getArithEnable(struGsh.nLevel, currentChan, ARITH_PISTACHIO));
    }

    if (listWidget->count() > 0)
    {
        listWidget->setCurrentRow(0);
    }

    LOG_INFO_STM("end stackedWidget size:" << stackedWidget->count() << ", list widget count:"
        << listWidget->count());
}
/**
 * @brief setMaterialSens::updateStackWidget
 * @param indexOfUnit
 * 更新整个页面的状态
 */
void setMaterialSens::updateStackWidget(int indexOfUnit)
{
    LOG_TRACE_STM("index of unit:" << indexOfUnit);
    struGsh.nLevel = ONE_LEVEL;
    currentChan = indexOfUnit;

    updateGeneralList();
    updateAIList();
    updateShapeList();
    updatePeanutList();
    updateWatermelonList();
    updateTeaList();
    updateRsvList();
    updateModeParaInfo();

    if (stackedWidget->currentWidget() == m_pageAIRsv)
    {
        m_pageAIRsv->setTabBarIndex(indexOfUnit);
    }
}

/* 响应灵敏度按钮按下事件 */
void setMaterialSens::onSensBiasBtnPressed()
{
    emit goToSensBiasPageSig();
}

/* 刷新灵敏度偏置按钮状态 */
void setMaterialSens::updateSensBiasBtn()
{
    /* 灵敏度偏置按钮的显示开关 */
    bool bNoArith = true;
    /* 若算法列表为空则不显示该按钮 */
    for (int i = 0; i < ARITHMETIC_TOTAL; i++)
    {
        if (myFlow.getArithEnable(struGsh.nLevel, currentChan, i) == 1)
        {
            switch (i)
            {
            case ARITH_GREY_A:
            case ARITH_GREY_B:
            case ARITH_DISCOLOR_A:
            case ARITH_DISCOLOR_B:
            case ARITH_INTEL_A:
            case ARITH_INTEL_B:
            case ARITH_MAIZE:
                bNoArith = false;
                break;
            default:
                break;
            }
            if (!bNoArith)
            {
                break;
            }
        }
    }
    if (bNoArith)
    {
        m_sensBiasBtn->hide();
    }
    else
    {
        m_sensBiasBtn->show();
    }

    if (struGsh.nAuthenticationLevel == AUTHENTICATION_LEVEL_OPERATOR)
    {
        m_sensBiasBtn->setEnabled(false);
    }
    else
    {
        m_sensBiasBtn->setEnabled(true);
    }
}

/**
 * @brief setMaterialSens::createGeneralPage
 * 创建传统算法页面
 */
void setMaterialSens::createGeneralPage()
{
    QString strGeneralSens;
    QString strGeneralRow;
    QString strGeneralPercent;

    generalSignalMapper = new QSignalMapper(pageGeneral);

    for (int i = 0; i < MAX_GENERAL;i++)
    {
        generalSensListCbx[i] = new myGroupBox(myString.sArithmeticName[i], pageGeneral);
        generalSensListCbx[i]->setMaximumHeight(380 / MAX_GENERAL + 15);
        if (struCnfe.nEnableMaizeDoubleView == 1)
        {
            if (i == 0)
            {   //玉米定制深霉加焦糊保留功能，需要增加布局长度
                generalSensListCbx[i]->setMaximumHeight(380 / MAX_GENERAL * 2);
            }
        }

        generalSensLabel[i] = new myLabel(myLan.sensitivity, pageGeneral);
        generalSensLabel[i]->setFixedHeight(30);

        // ARITH_CROSS (差分算法) 用独立的 struCross 结构体，其余 0..3 用 struGreyColor
        if (i == ARITH_CROSS)
        {
            strGeneralSens = QString("%1").arg(struCnfp.struGroupIdentify[0][0].struCross.nSens);
            strGeneralRow = QString("%1").arg(struCnfp.struGroupIdentify[0][0].struCross.nRow);
            strGeneralPercent = QString("%1").arg(struCnfp.struGroupIdentify[0][0].struCross.nPercent);
        }
        else
        {
            strGeneralSens = QString("%1").arg(struCnfp.struGroupIdentify[0][0].struGreyColor[i].nSensMin);
            strGeneralRow = QString("%1").arg(struCnfp.struGroupIdentify[0][0].struGreyColor[i].nRow);
            strGeneralPercent = QString("%1").arg(struCnfp.struGroupIdentify[0][0].struGreyColor[i].nPercent);
        }
        generalSensLbe[i] = new myLineEdit(strGeneralSens, pageGeneral);
        generalSensLbe[i]->setFixedHeight(30);


        generalRowLabel[i] = new myLabel(myLan.scale, pageGeneral);
        generalRowLabel[i]->setFixedHeight(30);


        generalRowLbe[i] = new myLineEdit(strGeneralRow, pageGeneral);
        generalRowLbe[i]->setFixedHeight(30);


        generalPercentLabel[i] = new myLabel(myLan.purity, pageGeneral);
        generalPercentLabel[i]->setFixedHeight(30);


        generalPercentLbe[i] = new myLineEdit(strGeneralPercent, pageGeneral);
        generalPercentLbe[i]->setFixedHeight(30);

        reservedCheckBox[i] = new MyCheckBox(myLan.reserved_burnt);

        /*单个布局*/
        generalHBoxLayout[i] = new QHBoxLayout();
        generalHBoxLayout[i]->addWidget(generalSensLabel[i]);
        generalHBoxLayout[i]->addWidget(generalSensLbe[i]);
        generalHBoxLayout[i]->addSpacing(50);
        generalHBoxLayout[i]->addWidget(generalRowLabel[i]);
        generalHBoxLayout[i]->addWidget(generalRowLbe[i]);
        generalHBoxLayout[i]->addSpacing(50);
        generalHBoxLayout[i]->addWidget(generalPercentLabel[i]);
        generalHBoxLayout[i]->addWidget(generalPercentLbe[i]);
        generalHBoxLayout[i]->setContentsMargins(2, 2, 2, 2);
        generalHBoxLayout[i]->setSpacing(10);
        generalRowLabel[i]->hide();
        generalRowLbe[i]->hide();
        generalVBoxLayout[i] = new QVBoxLayout(generalSensListCbx[i]);
        generalVBoxLayout[i]->addLayout(generalHBoxLayout[i]);
        generalVBoxLayout[i]->addWidget(reservedCheckBox[i]);

        /*信号栈*/
        generalSignalMapper->setMapping(generalSensLbe[i], i * generalSensNum);
        connect(generalSensLbe[i], SIGNAL(pressed()), generalSignalMapper, SLOT(map()));
        generalSignalMapper->setMapping(generalRowLbe[i], i * generalSensNum + 1);
        connect(generalRowLbe[i], SIGNAL(pressed()), generalSignalMapper, SLOT(map()));
        generalSignalMapper->setMapping(generalPercentLbe[i], i * generalSensNum + 2);
        connect(generalPercentLbe[i], SIGNAL(pressed()), generalSignalMapper, SLOT(map()));
        generalSignalMapper->setMapping(reservedCheckBox[i], i * generalSensNum + 3);
        connect(reservedCheckBox[i], SIGNAL(pressed()), generalSignalMapper, SLOT(map()));
    }

    /*整体页面布局*/
    generalMainLayout = new QVBoxLayout(pageGeneral);
    for (int i = 0; i < MAX_GENERAL;i++)
    {
        generalMainLayout->addWidget(generalSensListCbx[i]);
    }
    updateGeneralList();

    /*槽函数*/
    connect(generalSignalMapper, SIGNAL(mapped(int)), this, SLOT(getGeneralIndex(int)));
}

QString setMaterialSens::getColorModeText(int colorMode)
{
    QString text("");
    switch (colorMode)
    {
        //    case 0:
        //        text = "红低";
        //        break;
        //    case 1:
        //        text = "红高";
        //        break;
        //    case 2:
        //        text = "绿低";
        //        break;
        //    case 3:
        //        text = "绿高";
        //        break;
        //    case 4:
        //        text = "蓝低";
        //        break;
        //    case 5:
        //        text = "蓝高";
        //        break;
    case 0:
        text = myLan.red + myLan.lower;
        break;
    case 1:
        text = myLan.red + myLan.upper;
        break;
    case 2:
        text = myLan.green + myLan.lower;
        break;
    case 3:
        text = myLan.green + myLan.upper;
        break;
    case 4:
        text = myLan.blue + myLan.lower;
        break;
    case 5:
        text = myLan.blue + myLan.upper;
        break;
    default:
        text = myLan.unknown;
        break;
    }
    return text;
}

QString setMaterialSens::getColorModeText2(int colorMode)
{
    QString text("");
    switch (colorMode)
    {
        //    case 0:
        //        text = "红<绿";
        //        break;
        //    case 1:
        //        text = "红>绿";
        //        break;
        //    case 2:
        //        text = "红<蓝";
        //        break;
        //    case 3:
        //        text = "红>蓝";
        //        break;
        //    case 4:
        //        text = "绿<蓝";
        //        break;
        //    case 5:
        //        text = "绿>蓝";
        //        break;
    case 0:
        text = myLan.red + "<" + myLan.green;
        break;
    case 1:
        text = myLan.red + ">" + myLan.green;
        break;
    case 2:
        text = myLan.red + "<" + myLan.blue;
        break;
    case 3:
        text = myLan.red + ">" + myLan.blue;
        break;
    case 4:
        text = myLan.green + "<" + myLan.blue;
        break;
    case 5:
        text = myLan.green + ">" + myLan.blue;
        break;
    default:
        text = myLan.unknown;
        break;
    }
    return text;
}

/**
 * @brief setMaterialSens::updateGeneralList
 * 更新传统算法列表
 */
void setMaterialSens::updateGeneralList()
{
    QString strName;
    QString strGeneralList;
    QString strGeneralSens;
    QString strGeneralRow;
    QString strGeneralPercent;
    int color;
    int mode;

    for (int i = 0; i < MAX_GENERAL;i++)
    {
        generalSensListCbx[i]->hide();
        reservedCheckBox[i]->hide();
    }
    for (int i = 0; i < MAX_GENERAL;i++)
    {
        if (myFlow.getArithEnable(struGsh.nLevel, currentChan, i) == 1)
        {
            /*杂质名称*/
            switch (i)
            {
            case 0:
                if (struCnfe.nEnableMaizeDoubleView == 1)
                {
                    if (i == 0)
                    {   //玉米定制深霉加焦糊保留功能
                        reservedCheckBox[i]->show();
                        reservedCheckBox[i]->setChecked(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i].nBurntReservedFlag);
                    }
                }
            case 1:
                color = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i].nColor / 2;
                mode = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i].nMode;
                strGeneralList = QString().fromLocal8Bit(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i].sName);
                //                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i].nMode) {//选亮
                //                    strGeneralList += " ( " + myString.sArithmeticName[i] + " - " + getColorText(color) + myLan.light + " )";
                //                } else {
                //                    strGeneralList += " ( " + myString.sArithmeticName[i] + " - " + getColorText(color) + myLan.dark + " )";
                //                }
                strGeneralList += " ( " + myString.sArithmeticName[i] + " - " + getColorModeText(2 * color + mode) + " )";
                break;
            case 2:
            case 3:
                color = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i].nDiscolor;
                mode = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i].nMode;

                //                switch (color) {
                //                case 0:
                //                    strName = myLan.red_green;
                //                    break;
                //                case 1:
                //                    strName = myLan.red_blue;
                //                    break;
                //                case 2:
                //                    strName = myLan.green_blue;
                //                    break;
                //                default:
                //                    strName = "";
                //                    break;
                //                }
                strGeneralList = QString().fromLocal8Bit(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i].sName);
                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i].nMode)
                {//选亮
                    strGeneralList += " ( " + myString.sArithmeticName[i] + " - " + getColorModeText2(2 * color + mode) + " )";
                }
                else
                {
                    strGeneralList += " ( " + myString.sArithmeticName[i] + " - " + getColorModeText2(2 * color + mode) + " )";
                }
                break;
            case 4:
                color = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCross.nColor;
                strGeneralList = QString().fromLocal8Bit(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCross.sName);
                strGeneralList += " ( " + myString.sArithmeticName[i] + " - " + getColorText(color) + " )";
                break;
            default:
                break;
            }

            if (struCnfe.nEnableMaizeDoubleView == 1)
            {
                if (struCnfg.nLang == LANG_CHS)
                {
                    strGeneralList = QString("%1 (%2)").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[0].sName).arg(myString.sArithmeticName[i]);
                }
            }
            generalSensListCbx[i]->setTitle(strGeneralList);

            /*灵敏度*/
            switch (i)
            {
            case 0://灰度AB
            case 1:
                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i].nMode)
                {//选亮
                    strGeneralSens.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i].nSensMax * 0.1);
                }
                else
                {
                    strGeneralSens.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i].nSensMin * 0.1);
                }
                break;
            case 2://色差AB
            case 3:
                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i].nMode)
                {//选亮
                    strGeneralSens.sprintf("%.2f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i].nSensMax * 0.01);
                }
                else
                {
                    strGeneralSens.sprintf("%.2f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i].nSensMin * 0.01);
                }
                break;
            case 4://差分
                strGeneralSens.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCross.nSens * 0.1);
                break;
            }
            generalSensLbe[i]->setText(strGeneralSens);

            /*行列尺寸及纯度*/
            switch (i)
            {
            case 0://灰度AB
            case 1:
            case 2://色差AB
            case 3:
                strGeneralRow = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i].nRow);
                generalRowLbe[i]->setText(strGeneralRow);

                strGeneralPercent = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i].nPercent);
                generalPercentLbe[i]->setText(strGeneralPercent);
                break;
            case 4://差分
                strGeneralRow = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCross.nRow);
                generalRowLbe[i]->setText(strGeneralRow);

                strGeneralPercent = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCross.nPercent);
                generalPercentLbe[i]->setText(strGeneralPercent);
                break;
            }
            generalSensListCbx[i]->show();
        }
    }
}

/**
 * @brief setMaterialSens::getGeneralIndex
 * @param index
 * 修改各参数值
 */
void setMaterialSens::getGeneralIndex(int index)
{
    int ret;
    inputType type;
    int nMin, nMax;
    double nSens[MAX_GENERAL];
    QString str;

    //灵敏度设置
    if (index % generalSensNum == 0)
    {
        /*灵敏度*/
        switch (index / generalSensNum)
        {
        case 0://灰度AB
        case 1:
            nMin = 0;
            nMax = 100;
            type = floatType;

            if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nMode)
            {//选亮
                nSens[index / generalSensNum] = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nSensMax;
            }
            else
            {
                nSens[index / generalSensNum] = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nSensMin;
            }
            nSens[index / generalSensNum] = nSens[index / generalSensNum] * 0.1;
            break;
        case 2://色差AB
        case 3:
            nMin = 0;
            nMax = 100;
            type = floatType;

            if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nMode)
            {//选亮
                nSens[index / generalSensNum] = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nSensMax;
            }
            else
            {
                nSens[index / generalSensNum] = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nSensMin;
            }
            nSens[index / generalSensNum] = nSens[index / generalSensNum] * 0.01;
            break;
        case 4://差分
            nMin = 0;
            nMax = 100;
            type = floatType;

            nSens[index / generalSensNum] = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCross.nSens * 0.1;
            break;
        default:
            break;
        }

        myInputPanel inputDlg1(type, nMin, nMax, nSens[index / generalSensNum]);
        ret = inputDlg1.exec();
        if (ret == QDialog::Accepted)
        {
            nSens[index / generalSensNum] = inputDlg1.getValue();

            switch (index / generalSensNum)
            {
            case 0:
            case 1://灰度AB
                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nMode)
                {//选亮
                    struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nSensMax = nSens[index / generalSensNum] * 10.0 + 0.5;

                    str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nSensMax * 0.1);
                }
                else
                {
                    struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nSensMin = nSens[index / generalSensNum] * 10.0 + 0.5;
                    str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nSensMin * 0.1);
                }
                break;
            case 2://色差AB
            case 3:
                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nMode)
                {//选亮
                    struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nSensMax = nSens[index / generalSensNum] * 100.0 + 0.5;

                    str.sprintf("%.2f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nSensMax * 0.01);
                }
                else
                {
                    struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nSensMin = nSens[index / generalSensNum] * 100.0 + 0.5;
                    str.sprintf("%.2f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nSensMin * 0.01);
                }
                break;
            case 4://差分算法
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCross.nSens = nSens[index / generalSensNum] * 10;
                str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCross.nSens * 0.1);
                break;
            default:
                break;
            }

            generalSensLbe[index / generalSensNum]->setText(str);

            //参数发送
            myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, index / generalSensNum, 0);
            myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, index / generalSensNum, 0);
        }
    }
    //行数设置
    if (index % generalSensNum == 1)
    {
        double nRow[MAX_GENERAL];
        nRow[index / generalSensNum] = generalRowLbe[index / generalSensNum]->text().toDouble();
        myInputPanel inputDlg2(intType, 1, struGsh.maxRowNumber, nRow[index / generalSensNum]);
        ret = inputDlg2.exec();
        if (ret == QDialog::Accepted)
        {
            nRow[index / generalSensNum] = inputDlg2.getValue();
            switch (index / generalSensNum)
            {
            case 0:
            case 1://灰度AB
            case 2://色差AB
            case 3:
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nRow = nRow[index / generalSensNum];
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nColumn = nRow[index / generalSensNum] * struGsh.rowColumnRelation;

                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nPercent >
                    struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nRow *
                    struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nColumn)
                {
                    struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nPercent
                        = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nRow
                        * struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nColumn;
                    str = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nPercent);
                    generalPercentLbe[index / generalSensNum]->setText(str);
                }
                break;
            case 4://差分算法
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCross.nRow = nRow[index / generalSensNum];
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCross.nColumn = nRow[index / generalSensNum] * struGsh.rowColumnRelation;

                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCross.nPercent >
                    struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCross.nRow *
                    struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCross.nColumn)
                {
                    struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCross.nPercent
                        = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCross.nRow
                        * struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCross.nColumn;
                    str = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCross.nPercent);
                    generalPercentLbe[index / generalSensNum]->setText(str);
                }
                break;
            }

            QString str = QString("%1").arg(nRow[index / generalSensNum]);
            generalRowLbe[index / generalSensNum]->setText(str);

            //参数发送
            myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, index / generalSensNum, 0);
            myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, index / generalSensNum, 0);
        }
    }
    //纯度设置
    if (index % generalSensNum == 2)
    {
        double nPercent[MAX_GENERAL];
        nPercent[index / generalSensNum] = generalPercentLbe[index / generalSensNum]->text().toDouble();
        // ARITH_CROSS (4) 用独立 struCross，其余用 struGreyColor
        int rowColMax;
        if (index / generalSensNum == ARITH_CROSS)
            rowColMax = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCross.nRow
            * struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCross.nColumn;
        else
            rowColMax = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nRow
            * struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nColumn;
        myInputPanel inputDlg3(intType, 1, rowColMax, nPercent[index / generalSensNum]);
        ret = inputDlg3.exec();
        if (ret == QDialog::Accepted)
        {
            nPercent[index / generalSensNum] = inputDlg3.getValue();

            switch (index / generalSensNum)
            {
            case 0:
            case 1://灰度AB
            case 2://色差AB
            case 3:
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nPercent = nPercent[index / generalSensNum];
                break;
            case 4://差分算法
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCross.nPercent = nPercent[index / generalSensNum];
                break;
            }
            QString str = QString("%1").arg(nPercent[index / generalSensNum]);
            generalPercentLbe[index / generalSensNum]->setText(str);

            //参数发送
            myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, index / generalSensNum, 0);
            myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, index / generalSensNum, 0);
        }
    }

    //保留焦糊设置，玉米专用（差分算法 ARITH_CROSS 无此字段，跳过）
    if (index % generalSensNum == 3)
    {
        if (index / generalSensNum != ARITH_CROSS)
        {
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / generalSensNum].nBurntReservedFlag
                = reservedCheckBox[index / generalSensNum]->isChecked();
            myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, index / generalSensNum, 0);
            myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, index / generalSensNum, 0);
        }
    }
    /* 重置延迟时间 */
    myFlow.resetEjectTime();
}

/**
 * @brief setMaterialSens::createShapePage
 * 创建形状算法列表
 */
void setMaterialSens::createShapePage()
{
    shapeSignalMapper = new QSignalMapper(pageShape);

    for (int i = 0; i < MAX_SHAPE + 2;i++)
    {
        if (i == MAX_SHAPE)
        {
            shapeSensListCbx[i] = new myGroupBox(myString.sArithmeticName[ARITH_SCALE_B], pageShape);
        }
        else if (i == MAX_SHAPE + 1)
        {
            shapeSensListCbx[i] = new myGroupBox(myString.sArithmeticName[ARITH_CANDY], pageShape);
            //        } else if(i == MAX_SHAPE+2){
            //            shapeSensListCbx[i] = new myGroupBox(myString.sArithmeticName[ARITH_PISTACHIO], pageShape);
        }
        else
        {
            shapeSensListCbx[i] = new myGroupBox(myString.sArithmeticName[MAX_GENERAL + i], pageShape);
        }
        shapeSensListCbx[i]->setMaximumHeight(380 / (MAX_SHAPE));

        shapeSensLabel[i] = new myLabel(myLan.sensitivity, pageShape);
        shapeSensLbe[i] = new myLineEdit("", pageShape);

        shapeRowLabel[i] = new myLabel(myLan.scale, pageShape);
        shapeRowLbe[i] = new myLineEdit("", pageShape);

        shapePercentLabel[i] = new myLabel(myLan.purity, pageShape);
        shapePercentLbe[i] = new myLineEdit("", pageShape);

        /*页面布局*/
        shapeBoxLayout[i] = new QHBoxLayout(shapeSensListCbx[i]);
        shapeBoxLayout[i]->addWidget(shapeSensLabel[i]);
        shapeBoxLayout[i]->addWidget(shapeSensLbe[i]);
        shapeBoxLayout[i]->addWidget(shapeRowLabel[i]);
        shapeBoxLayout[i]->addWidget(shapeRowLbe[i]);
        shapeBoxLayout[i]->addWidget(shapePercentLabel[i]);
        shapeBoxLayout[i]->addWidget(shapePercentLbe[i]);
        shapeBoxLayout[i]->setContentsMargins(2, 2, 2, 2);
        shapeBoxLayout[i]->setSpacing(10);

        /*消息栈*/
        shapeSignalMapper->setMapping(shapeSensLbe[i], i * 3);
        connect(shapeSensLbe[i], SIGNAL(pressed()), shapeSignalMapper, SLOT(map()));
        shapeSignalMapper->setMapping(shapeRowLbe[i], i * 3 + 1);
        connect(shapeRowLbe[i], SIGNAL(pressed()), shapeSignalMapper, SLOT(map()));
        shapeSignalMapper->setMapping(shapePercentLbe[i], i * 3 + 2);
        connect(shapePercentLbe[i], SIGNAL(pressed()), shapeSignalMapper, SLOT(map()));
    }
    /*整个页面布局*/
    shapeMainLayout = new QVBoxLayout(pageShape);
    for (int i = 0; i < MAX_SHAPE + 2;i++)
    {
        shapeMainLayout->addWidget(shapeSensListCbx[i]);
    }
    /*更新形状算法列表*/
    updateShapeList();
    connect(shapeSignalMapper, SIGNAL(mapped(int)), this, SLOT(getShapeIndex(int)));
}
/**
 * @brief setMaterialSens::updateShapeList
 * 更新形状算法列表
 */
void setMaterialSens::updateShapeList()
{
    QString strName;
    QString strShapeList;
    QString strShapeSens;
    QString strShapeRow;
    QString strShapePercent;
    for (int i = 0; i < MAX_SHAPE + 2;i++)
    {
        shapeSensListCbx[i]->hide();
    }
    for (int i = 0; i < MAX_SHAPE; i++)
    {
        if (myFlow.getArithEnable(struGsh.nLevel, currentChan, MAX_GENERAL + i))
        {
            switch (i)
            {
            case 0:    //! 形状算法
                strShapeList = QString().fromLocal8Bit(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.sName);
                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nMode == 0)
                {
                    strShapeList += " ( " + myString.sArithmeticName[MAX_GENERAL + i] + " - " + myLan.sort_circular + " )";
                }
                else
                {
                    strShapeList += " ( " + myString.sArithmeticName[MAX_GENERAL + i] + " - " + myLan.sort_long + " )";
                }
                shapeSensListCbx[i]->setTitle(strShapeList);

                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nMode == 0)
                {
                    strShapeSens.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nAreaMax * 0.1);
                }
                else
                {
                    strShapeSens.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nAreaMin * 0.1);
                }
                shapeSensLbe[i]->setText(strShapeSens);

                /* 隐藏后面按钮 */
//                shapeRowLabel[i]->setMaximumWidth(pageShape->width()/6);
//                shapeRowLbe[i]->setMaximumWidth(pageShape->width()/6);
                shapeRowLabel[i]->setEnabled(false);
                shapeRowLbe[i]->setEnabled(false);
                shapePercentLabel[i]->setEnabled(false);
                shapePercentLbe[i]->setEnabled(false);
                shapeRowLabel[i]->hide();
                shapeRowLbe[i]->hide();
                shapePercentLabel[i]->hide();
                shapePercentLbe[i]->hide();
                break;
            case 1:    //! 长度算法
                strShapeList = QString().fromLocal8Bit(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.sLengthName);
                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nLengthMode == 0)
                {
                    strShapeList += " ( " + myString.sArithmeticName[MAX_GENERAL + i] + " - " + myLan.sort_short + " )";
                }
                else
                {
                    strShapeList += " ( " + myString.sArithmeticName[MAX_GENERAL + i] + " - " + myLan.sort_long + " )";
                }
                shapeSensListCbx[i]->setTitle(strShapeList);

                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nLengthMode == 0)
                {
                    strShapeSens.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nLengthMin * 0.1);
                }
                else
                {
                    strShapeSens.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nLengthMax * 0.1);
                }
                shapeSensLbe[i]->setText(strShapeSens);

                /* 隐藏后面按钮 */
//                shapeRowLabel[i]->setMaximumWidth(pageShape->width()/6);
//                shapeRowLbe[i]->setMaximumWidth(pageShape->width()/6);
                shapeRowLabel[i]->setEnabled(false);
                shapeRowLbe[i]->setEnabled(false);
                shapePercentLabel[i]->setEnabled(false);
                shapePercentLbe[i]->setEnabled(false);
                shapeRowLabel[i]->hide();
                shapeRowLbe[i]->hide();
                shapePercentLabel[i]->hide();
                shapePercentLbe[i]->hide();
                break;
            case 2:     //! 大小算法
                strShapeList = QString().fromLocal8Bit(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struScale[0].sName);
                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struScale[0].nMode == 0)
                {
                    strShapeList += " ( " + myString.sArithmeticName[MAX_GENERAL + i] + " - " + myLan.sort_small + " )";
                }
                else
                {
                    strShapeList += " ( " + myString.sArithmeticName[MAX_GENERAL + i] + " - " + myLan.sort_big + " )";
                }
                shapeSensListCbx[i]->setTitle(strShapeList);

                strShapeSens = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struScale[0].nValue);
                shapeSensLbe[i]->setText(strShapeSens);

                /* 隐藏后面按钮 */
//                shapeRowLabel[i]->setMaximumWidth(pageShape->width()/6);
//                shapeRowLbe[i]->setMaximumWidth(pageShape->width()/6);
                shapeRowLabel[i]->setEnabled(false);
                shapeRowLbe[i]->setEnabled(false);
                shapePercentLabel[i]->setEnabled(false);
                shapePercentLbe[i]->setEnabled(false);
                shapeRowLabel[i]->hide();
                shapeRowLbe[i]->hide();
                shapePercentLabel[i]->hide();
                shapePercentLbe[i]->hide();
                break;
            case 3:
            case 4:     //! 选芽AB
                strName = QString().fromLocal8Bit(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struBud[i - (ARITH_BUD_1 - ARITH_SHAPE)].sName);
                strShapeList = QString("%1 (%2)").arg(strName).arg(myString.sArithmeticName[MAX_GENERAL + i]);
                shapeSensListCbx[i]->setTitle(strShapeList);

                strShapeSens.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struBud[i - (ARITH_BUD_1 - ARITH_SHAPE)].nArea * 1.0);
                shapeSensLbe[i]->setText(strShapeSens);

                strShapeRow = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struBud[i - (ARITH_BUD_1 - ARITH_SHAPE)].nRow);
                shapeRowLbe[i]->setText(strShapeRow);

                strShapePercent = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struBud[i - (ARITH_BUD_1 - ARITH_SHAPE)].nArea);
                shapePercentLbe[i]->setText(strShapePercent);

                LOG_TRACE_STM("idx:" << MAX_GENERAL + i << ", strName:" << strName.toStdString() << ", aithName:" << myString.sArithmeticName[MAX_GENERAL + i].toStdString()
                    << ", strShapeRow:" << strShapeRow.toStdString() << ", strShapePercent:" << strShapePercent.toStdString());

                /*显示后面按钮*/
                shapeRowLabel[i]->setEnabled(true);
                shapeRowLbe[i]->setEnabled(true);
                shapePercentLabel[i]->setEnabled(false);
                shapePercentLbe[i]->setEnabled(false);
                shapeRowLabel[i]->hide();
                shapeRowLbe[i]->hide();
                shapePercentLabel[i]->hide();
                shapePercentLbe[i]->hide();
                break;
            default:
                break;
            }
            shapeSensListCbx[i]->show();
        }
    }
    if (myFlow.getArithEnable(struGsh.nLevel, currentChan, ARITH_SCALE_B))
    {
        strShapeList = QString().fromLocal8Bit(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struScale[1].sName);
        if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struScale[1].nMode == 0)
        {
            strShapeList += " ( " + myString.sArithmeticName[ARITH_SCALE_B] + " - " + myLan.sort_small + " )";
        }
        else
        {
            strShapeList += " ( " + myString.sArithmeticName[ARITH_SCALE_B] + " - " + myLan.sort_big + " )";
        }
        shapeSensListCbx[5]->setTitle(strShapeList);

        strShapeSens = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struScale[1].nValue);
        shapeSensLbe[5]->setText(strShapeSens);

        /* 隐藏后面按钮 */
//        shapeRowLabel[5]->setMaximumWidth(pageShape->width()/6);
//        shapeRowLbe[5]->setMaximumWidth(pageShape->width()/6);
        shapeRowLabel[5]->setEnabled(false);
        shapeRowLbe[5]->setEnabled(false);
        shapePercentLabel[5]->setEnabled(false);
        shapePercentLbe[5]->setEnabled(false);
        shapeRowLabel[5]->hide();
        shapeRowLbe[5]->hide();
        shapePercentLabel[5]->hide();
        shapePercentLbe[5]->hide();
        shapeSensListCbx[5]->show();
    }

    if (myFlow.getArithEnable(struGsh.nLevel, currentChan, ARITH_CANDY))
    {
        strShapeSens.sprintf("%.1f%%", (255 - struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCandy.nRation1) * 0.392);
        shapeSensLbe[6]->setText(strShapeSens);
        shapeSensLabel[6]->setText(myLan.sensitivity + "1");

        strShapeRow.sprintf("%.1f%%", (255 - struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCandy.nRation2) * 0.392);
        shapeRowLbe[6]->setText(strShapeRow);
        shapeRowLabel[6]->setText(myLan.sensitivity + "2");

        strShapePercent = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCandy.nCycles);
        shapePercentLbe[6]->setText(strShapePercent);
        shapePercentLabel[6]->setText(myLan.scale);

        shapeSensListCbx[6]->show();
    }

    //     if(myFlow.getArithEnable(struGsh.nLevel, currentChan, ARITH_PISTACHIO))
    //    {
    //        strShapeSens = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPistachio.nAreaMin);
    //        shapeSensLbe[7]->setText(strShapeSens);
    //        shapeSensLabel[7]->setText(myLan.area+myLan.min_limit);

    //        strShapeRow = QString("%2").arg(255-struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPistachio.nGrayThreshold_1);
    //        shapeRowLbe[7]->setText(strShapeRow);
    //        shapeRowLabel[7]->setText(myLan.grey+myLan.threshold+"1");

    //        strShapePercent = QString("%2").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPistachio.nGrayThreshold_2);
    //        shapePercentLbe[7]->setText(strShapePercent);
    //        shapePercentLabel[7]->setText(myLan.grey+myLan.threshold+"2");

    //        shapeSensListCbx[7]->show();
    //    }
}


/**
 * @brief setMaterialSens::getShapeIndex
 * @param index
 * 修改形状算法参数
 */
void setMaterialSens::getShapeIndex(int index)
{
    int ret;
    QString str;
    inputType type;
    int nMin, nMax;

    if (index % 3 == 0)
    {
        double nSens[MAX_SHAPE + 2];
        switch (index / 3)
        {
        case 0://形状算法
            if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nMode == 0)
            {
                nSens[index / 3] = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nAreaMax * 0.1;
            }
            else
            {
                nSens[index / 3] = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nAreaMin * 0.1;
            }
            nMin = 0;
            nMax = 100;
            type = floatType;
            break;
        case 1://长度算法
            if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nLengthMode == 0)
            {
                nSens[index / 3] = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nLengthMin * 0.1;
            }
            else
            {
                nSens[index / 3] = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nLengthMax * 0.1;
            }
            nMin = 0;
            nMax = 100;
            type = floatType;
            break;
        case 2:
            nMin = 0;
            if (struCnfc.nSensorType == SENSOR_T_2566)
            {
                nMax = 4095;
            }
            else
            {
                nMax = 65535;
            }
            type = intType;
            nSens[index / 3] = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struScale[0].nValue;
            break;
        case 3: //选芽
        case 4:
            nMin = 0;
            nMax = 100;
            type = floatType;
            nSens[index / 3] = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struBud[index / 3 - (ARITH_BUD_1 - ARITH_SHAPE)].nArea;
            break;
        case 5:
            nMin = 0;
            if (struCnfc.nSensorType == SENSOR_T_2566)
            {
                nMax = 4095;
            }
            else
            {
                nMax = 65535;
            }
            type = intType;
            nSens[index / 3] = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struScale[1].nValue;
            break;
        case 6:   //糖果
            nMin = 0;
            nMax = 100;
            type = floatType;
            nSens[index / 3] = QString().sprintf("%.1f", (255 - struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCandy.nRation1) / 2.55).toDouble();
            break;
            //        case 7:   //开心果
            //            nMin = 0;
            //            nMax = 255;
            //            type = intType;
            //            nSens[index/3] = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPistachio.nAreaMin;
            //            break;
        }

        myInputPanel inputDlg1(type, nMin, nMax, nSens[index / 3]);
        ret = inputDlg1.exec();

        if (ret == QDialog::Accepted)
        {
            nSens[index / 3] = inputDlg1.getValue();
            switch (index / 3)
            {
            case 0://形状算法
                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nMode == 0)
                {
                    struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nAreaMax = nSens[index / 3] * 10;
                    str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nAreaMax * 0.1);
                }
                else
                {
                    struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nAreaMin = nSens[index / 3] * 10;
                    str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nAreaMin * 0.1);
                }
                break;
            case 1://长度算法
                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nLengthMode == 0)
                {
                    struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nLengthMin = nSens[index / 3] * 10;
                    str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nLengthMin * 0.1);
                }
                else
                {
                    struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nLengthMax = nSens[index / 3] * 10;
                    str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nLengthMax * 0.1);
                }
                break;
            case 2://大小算法
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struScale[0].nValue = nSens[index / 3];
                str = QString("%1").arg(nSens[index / 3]);
                break;
            case 3://花生选芽1
            case 4://花生选芽2
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struBud[index / 3 - (ARITH_BUD_1 - ARITH_SHAPE)].nArea = nSens[index / 3];
                str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struBud[index / 3 - (ARITH_BUD_1 - ARITH_SHAPE)].nArea * 1.0);
                break;
            case 5://大小算法B
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struScale[1].nValue = nSens[index / 3];
                str = QString("%1").arg(nSens[index / 3]);
                break;
            case 6://糖果算法
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCandy.nRation1 = (100 - nSens[index / 3]) * 2.55 + 0.5;
                str.sprintf("%.1f%%", (255 - struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCandy.nRation1) * 0.392);
                break;
                //            case 7://开心果算法
                //                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPistachio.nAreaMin = nSens[index/3];
                //                str = QString("%1").arg(nSens[index/3]);
                //                break;
            }
            shapeSensLbe[index / 3]->setText(str);

            //参数发送
            switch (index / 3)
            {
            case 0:
            case 1:
            case 2:
            case 3:
            case 4:
                myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, MAX_GENERAL + index / 3, 0);
                myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, MAX_GENERAL + index / 3, 0);
                break;
            case 5:
                myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_SCALE_B, 0);
                myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_SCALE_B, 0);
                break;
            case 6:
                myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_CANDY, 0);
                myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_CANDY, 0);
                break;
                //            case 7:
                //                myFlow.materialCopyAssemble(struGsh.nLevel      , currentChan, 0, ARITH_PISTACHIO, 0);
                //                myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_PISTACHIO, 0);
                //                break;
            }
        }
    }
    if (index % 3 == 1)
    {
        double nRow[MAX_SHAPE + 2]; // 仅选芽参数A、B使用
        switch (index / 3)
        {
        case 3:
        case 4:
            nMin = 1;
            nMax = struGsh.maxRowNumber;
            type = intType;
            nRow[index / 3] = shapeRowLbe[index / 3]->text().toDouble();
            break;
        case 6:
            nMin = 0;
            nMax = 100;
            type = floatType;
            nRow[index / 3] = QString().sprintf("%.1f", (255 - struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCandy.nRation2) / 2.55).toDouble();
            break;
            //        case 7:
            //            nMin = 0;
            //            nMax = 255;
            //            type = intType;
            //            nRow[index/3] = 255-struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPistachio.nGrayThreshold_1;
            //            break;
        }
        myInputPanel inputDlg2(type, nMin, nMax, nRow[index / 3]);
        ret = inputDlg2.exec();
        if (ret == QDialog::Accepted)
        {
            nRow[index / 3] = inputDlg2.getValue();
            switch (index / 3)
            {
            case 3:
            case 4:
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struBud[index / 3 - (ARITH_BUD_1 - ARITH_SHAPE)].nRow = nRow[index / 3];
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struBud[index / 3 - (ARITH_BUD_1 - ARITH_SHAPE)].nColumn
                    = nRow[index / 3] * struGsh.rowColumnRelation;
                str = QString("%1").arg(nRow[index / 3]);
                break;
            case 6:
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCandy.nRation2 = (100 - nRow[index / 3]) * 2.55 + 0.5;
                str.sprintf("%.1f%%", (255 - struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCandy.nRation2) * 0.392);
                break;
                //            case 7:
                //                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPistachio.nGrayThreshold_1 = 255-nRow[index/3];
                //                str = QString("%1").arg(nRow[index/3]);
                //                break;
            }

            shapeRowLbe[index / 3]->setText(str);

            //参数发送
            switch (index / 3)
            {
            case 3:
            case 4:
                myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, MAX_GENERAL + index / 3, 0);
                myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, MAX_GENERAL + index / 3, 0);
                break;
            case 6:
                myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_CANDY, 0);
                myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_CANDY, 0);
                break;
                //            case 7:
                //                myFlow.materialCopyAssemble(struGsh.nLevel      , currentChan, 0, ARITH_PISTACHIO, 0);
                //                myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_PISTACHIO, 0);
                //                break;
            }
        }
    }
    if (index % 3 == 2)
    { // 仅选芽参数A、B使用
        double nArea[MAX_SHAPE + 2];
        switch (index / 3)
        {
        case 3:
        case 4:
            nMin = 1;
            nMax = struGsh.maxRowNumber * struGsh.maxRowNumber * struGsh.rowColumnRelation;
            type = intType;
            nArea[index / 3] = shapePercentLbe[index / 3]->text().toDouble();
            break;
        case 6:
            nMin = 0;
            nMax = 32;
            type = intType;
            nArea[index / 3] = shapePercentLbe[index / 3]->text().toDouble();
            break;
            //        case 7:
            //            nMin = 0;
            //            nMax = 255;
            //            type = intType;
            //            nArea[index/3] = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPistachio.nGrayThreshold_2;
            //            break;
        }
        myInputPanel inputDlg3(type, nMin, nMax, nArea[index / 3]);
        ret = inputDlg3.exec();
        if (ret == QDialog::Accepted)
        {
            nArea[index / 3] = inputDlg3.getValue();
            switch (index / 3)
            {
            case 3:
            case 4:
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struBud[index / 3 - (ARITH_BUD_1 - ARITH_SHAPE)].nArea = nArea[index / 3];
                str = QString("%1").arg(nArea[index / 3]);
                break;
            case 6:
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struCandy.nCycles = nArea[index / 3];
                str = QString("%1").arg(nArea[index / 3]);
                break;
                //            case 7:
                //                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPistachio.nGrayThreshold_2 = nArea[index/3];
                //                str = QString("%1").arg(nArea[index/3]);
                //                break;
            }

            shapePercentLbe[index / 3]->setText(str);

            //参数发送
            switch (index / 3)
            {
            case 3:
            case 4:
                myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, MAX_GENERAL + index / 3, 0);
                myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, MAX_GENERAL + index / 3, 0);
                break;
            case 6:
                myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_CANDY, 0);
                myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_CANDY, 0);
                break;
                //            case 7:
                //                myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_PISTACHIO, 0);
                //                myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_PISTACHIO, 0);
                //                break;
            }

        }
    }
    /* 重置延迟时间 */
    myFlow.resetEjectTime();
}

/**
 * @brief setMaterialSens::createPeanutPage
 * 创建花生定制算法页面
 */
void setMaterialSens::createPeanutPage()
{
    QString strPeanutSens;
    QString strPeanutRow;
    QString strPeanutPercent;

    peanutSignalMapper = new QSignalMapper(pagePeanut);

    for (int i = 0; i < MAX_PEANUT;i++)
    {
        peanutSensListCbx[i] = new myGroupBox(myString.sArithmeticName[ARITH_PEANUT_A + i], pagePeanut);
        peanutSensListCbx[i]->setMaximumHeight(380 / MAX_PEANUT);

        peanutSensLabel[i] = new myLabel(myLan.sensitivity, pagePeanut);

        strPeanutSens = QString("%1").arg(struCnfp.struGroupIdentify[0][0].struPeanutAbcd[i].nSensMin);
        peanutSensLbe[i] = new myLineEdit(strPeanutSens, pagePeanut);

        peanutRowLabel[i] = new myLabel(myLan.scale, pagePeanut);

        strPeanutRow = QString("%1").arg(struCnfp.struGroupIdentify[0][0].struPeanutAbcd[i].nRow);
        peanutRowLbe[i] = new myLineEdit(strPeanutRow, pagePeanut);

        peanutPercentLabel[i] = new myLabel(myLan.purity, pagePeanut);

        strPeanutPercent = QString("%1").arg(struCnfp.struGroupIdentify[0][0].struPeanutAbcd[i].nPercent);
        peanutPercentLbe[i] = new myLineEdit(strPeanutPercent, pagePeanut);

        /*单个布局*/
        peanutBoxLayout[i] = new QHBoxLayout(peanutSensListCbx[i]);
        peanutBoxLayout[i]->addWidget(peanutSensLabel[i]);
        peanutBoxLayout[i]->addWidget(peanutSensLbe[i]);
        peanutBoxLayout[i]->addWidget(peanutRowLabel[i]);
        peanutBoxLayout[i]->addWidget(peanutRowLbe[i]);
        peanutBoxLayout[i]->addWidget(peanutPercentLabel[i]);
        peanutBoxLayout[i]->addWidget(peanutPercentLbe[i]);
        peanutBoxLayout[i]->setContentsMargins(2, 2, 2, 2);
        peanutBoxLayout[i]->setSpacing(10);

        /*信号栈*/
        peanutSignalMapper->setMapping(peanutSensLbe[i], i * 3);
        connect(peanutSensLbe[i], SIGNAL(pressed()), peanutSignalMapper, SLOT(map()));
        peanutSignalMapper->setMapping(peanutRowLbe[i], i * 3 + 1);
        connect(peanutRowLbe[i], SIGNAL(pressed()), peanutSignalMapper, SLOT(map()));
        peanutSignalMapper->setMapping(peanutPercentLbe[i], i * 3 + 2);
        connect(peanutPercentLbe[i], SIGNAL(pressed()), peanutSignalMapper, SLOT(map()));
    }

    /*整体页面布局*/
    peanutMainLayout = new QVBoxLayout(pagePeanut);
    for (int i = 0; i < MAX_PEANUT;i++)
    {
        peanutMainLayout->addWidget(peanutSensListCbx[i]);
    }
    updatePeanutList();

    /*槽函数*/
    connect(peanutSignalMapper, SIGNAL(mapped(int)), this, SLOT(getPeanutIndex(int)));
}

/**
 * @brief setMaterialSens::updatePeanutList
 * 更新花生定制算法列表
 */
void setMaterialSens::updatePeanutList()
{
    //    QString strName;
    QString strPeanutList;
    QString strPeanutSens;
    QString strPeanutRow;
    QString strPeanutPercent;

    for (int i = 0; i < MAX_PEANUT;i++)
    {
        peanutSensListCbx[i]->hide();
    }
    for (int i = 0; i < MAX_PEANUT;i++)
    {
        if (myFlow.getArithEnable(struGsh.nLevel, currentChan, ARITH_PEANUT_A + i) == 1)
        {
            /*杂质名称*/
            strPeanutList = QString().fromLocal8Bit(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[i].sName);
            if (i == ARITH_PEANUT_B - ARITH_PEANUT_A)
            {
                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[i].nMode)
                {//选亮
                    strPeanutList += " ( " + myString.sArithmeticName[ARITH_PEANUT_A + i] + " - " + myLan.light + " )";
                }
                else
                {
                    strPeanutList += " ( " + myString.sArithmeticName[ARITH_PEANUT_A + i] + " - " + myLan.dark + " )";
                }
            }
            else
            {
                strPeanutList += " ( " + myString.sArithmeticName[ARITH_PEANUT_A + i] + " )";
            }
            peanutSensListCbx[i]->setTitle(strPeanutList);

            /*灵敏度*/
            if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[i].nMode)
            {//选亮
                strPeanutSens.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[i].nSensMax * 0.1);
            }
            else
            {
                strPeanutSens.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[i].nSensMin * 0.1);
            }

            peanutSensLbe[i]->setText(strPeanutSens);

            /*行列尺寸及纯度*/
            strPeanutRow = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[i].nRow);
            peanutRowLbe[i]->setText(strPeanutRow);

            strPeanutPercent = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[i].nPercent);
            peanutPercentLbe[i]->setText(strPeanutPercent);

            peanutSensListCbx[i]->show();
        }
    }
}

/**
 * @brief setMaterialSens::getPeanutIndex
 * @param index
 * 修改花生定制算法各参数值
 */
void setMaterialSens::getPeanutIndex(int index)
{
    int ret;
    inputType type;
    int nMin, nMax;
    double nSens[MAX_PEANUT];
    QString str;

    //灵敏度设置
    if (index % 3 == 0)
    {
        /*灵敏度*/
        nMin = 0;
        nMax = 100;
        type = floatType;

        if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[index / 3].nMode)
        {//选亮
            nSens[index / 3] = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[index / 3].nSensMax;
        }
        else
        {
            nSens[index / 3] = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[index / 3].nSensMin;
        }
        nSens[index / 3] = nSens[index / 3] * 0.1;

        qDebug("nsens = %f", nSens[index / 3]);
        myInputPanel inputDlg1(type, nMin, nMax, nSens[index / 3]);

        ret = inputDlg1.exec();

        if (ret == QDialog::Accepted)
        {
            nSens[index / 3] = inputDlg1.getValue();
            if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[index / 3].nMode)
            {//选亮
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[index / 3].nSensMax = nSens[index / 3] * 10.0 + 0.5;

                str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[index / 3].nSensMax * 0.1);
            }
            else
            {
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[index / 3].nSensMin = nSens[index / 3] * 10.0;
                str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[index / 3].nSensMin * 0.1);
            }

            peanutSensLbe[index / 3]->setText(str);

            //参数发送
            myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_PEANUT_A + index / 3, 0);
            myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_PEANUT_A + index / 3, 0);
        }
    }
    //行数设置
    if (index % 3 == 1)
    {
        double nRow[MAX_PEANUT];
        nRow[index / 3] = peanutRowLbe[index / 3]->text().toDouble();
        myInputPanel inputDlg2(intType, 1, struGsh.maxRowNumber, nRow[index / 3]);
        ret = inputDlg2.exec();
        if (ret == QDialog::Accepted)
        {
            nRow[index / 3] = inputDlg2.getValue();

            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[index / 3].nRow = nRow[index / 3];
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[index / 3].nColumn = nRow[index / 3] * struGsh.rowColumnRelation;

            if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[index / 3].nPercent >
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[index / 3].nRow *
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[index / 3].nColumn)
            {
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[index / 3].nPercent
                    = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[index / 3].nRow
                    * struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[index / 3].nColumn;
                str = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[index / 3].nPercent);
                peanutPercentLbe[index / 3]->setText(str);
            }

            peanutRowLbe[index / 3]->setText(QString("%1").arg(nRow[index / 3]));

            //参数发送
            myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_PEANUT_A + index / 3, 0);
            myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_PEANUT_A + index / 3, 0);
        }
    }
    //纯度设置
    if (index % 3 == 2)
    {
        double nPercent[MAX_PEANUT];
        nPercent[index / 3] = peanutPercentLbe[index / 3]->text().toDouble();
        myInputPanel inputDlg3(intType, 1, struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[index / 3].nRow
            * struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[index / 3].nColumn, nPercent[index / 3]);
        ret = inputDlg3.exec();
        if (ret == QDialog::Accepted)
        {
            nPercent[index / 3] = inputDlg3.getValue();

            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPeanutAbcd[index / 3].nPercent = nPercent[index / 3];

            peanutPercentLbe[index / 3]->setText(QString("%1").arg(nPercent[index / 3]));

            //参数发送
            myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_PEANUT_A + index / 3, 0);
            myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_PEANUT_A + index / 3, 0);
        }
    }
    /* 重置延迟时间 */
    myFlow.resetEjectTime();
}

/**
 * @brief setMaterialSens::createAIPage
 * 创建智能页面
 */
void setMaterialSens::createAIPage()
{
    AISignalMapper = new QSignalMapper(pageAI);
    m_AIRsvSigMap = new QSignalMapper(pageAI);

    QString strAISens;
    QString strAIRow;
    QString strAIPercent;
    QString strAIBalance;
    QString strAIWaterWhite;
    QHBoxLayout* AIHBoxLayout1[MAX_AI] = { NULL };//杂粮智能、比例公用的灵敏度
    QHBoxLayout* AIHBoxLayout[MAX_AI] = { NULL };
    QHBoxLayout* AIRatioHBoxLayout[MAX_AI] = { NULL };

    for (int i = 0; i < MAX_AI;i++)
    {
        AISensListCbx[i] = new myGroupBox(myString.sArithmeticName[ARITH_INTEL_A + i], pageAI);

        AISensLabel[i] = new myLabel(myLan.sensitivity, pageAI);

        strAISens = QString("%1").arg(struCnfp.struGroupIdentify[0][0].struIntel[i].nSens);
        AISensLbe[i] = new myLineEdit(strAISens, pageAI);

        AISensRatioLabel[i] = new myLabel(myLan.sensitivity, pageAI);

        strAISens = QString("%1").arg(struCnfp.struGroupIdentify[0][0].struIntel[i].nSensRatio);
        AISensRatioLbe[i] = new myLineEdit(strAISens, pageAI);

        AIRowLabel[i] = new myLabel("   " + myLan.scale, pageAI);
        strAIRow = QString("%1").arg(struCnfp.struGroupIdentify[0][0].struIntel[i].nRow);
        AIRowLbe[i] = new myLineEdit(strAIRow, pageAI);

        AIPercentLabel[i] = new myLabel(myLan.purity, pageAI);
        strAIPercent = QString("%1").arg(struCnfp.struGroupIdentify[0][0].struIntel[i].nPercent);
        AIPercentLbe[i] = new myLineEdit(strAIPercent, pageAI);
        AIBalanceLabel[i] = new myLabel(myLan.balance, pageAI);

        strAIBalance = QString("%1").arg(struCnfp.struGroupIdentify[0][0].struIntel[i].nEnable);
        AIBalanceLbe[i] = new myLineEdit(strAIBalance, pageAI);

        AIModeBtn[i] = new myPushButton(myLan.sort, QIcon(), pageAI);
        /* 正反选按钮：套用前视/后视模式切换按钮的高亮风格，逻辑不变 */
        AIModeBtn[i]->setModeToggleStyle();
        AIModeTypeBtn[i] = new myPushButton(myLan.general, QIcon(), pageAI);
        AIMelonWhiteLbe[i] = new myLineEdit(strAIWaterWhite, pageAI);
        AIMelonWhiteLabel[i] = new myLabel(myLan.material_watermelon_white_small, pageAI);
        strAIWaterWhite = QString("%1").arg(struCnfp.struGroupIdentify[0][0].struMatMelon.nWhitePropMin);

        AIModeGeneralTypeBtnLabel[i] = new myLabel(myLan.general);
        AIModeRatioTypeBtnLabel[i] = new myLabel(myLan.proportion);
        AIModeGeneralTypeBtn[i] = new myPushButton("", QIcon());
        AIModeRatioTypeBtn[i] = new myPushButton("", QIcon());
        /* 通用/比例勾选指示：统一科技风方形复选框 */
        AIModeGeneralTypeBtn[i]->setTechCheckBoxStyle(false);
        AIModeRatioTypeBtn[i]->setTechCheckBoxStyle(false);
        m_AIRsvBtn[i] = new myPushButton(myLan.reserved, QIcon());
        m_AIRsvBtn[i]->setFixedSize(BTN_WIDTH, BTN_HEIGHT);

        if (LCD_WIDTH == 640)
        {
            AISensLbe[i]->setMaximumWidth(80);
            AIRowLbe[i]->setMaximumWidth(80);
            AIPercentLbe[i]->setMaximumWidth(80);
            AIBalanceLbe[i]->setMaximumWidth(80);
            AIMelonWhiteLbe[i]->setMaximumWidth(80);
            AIModeTypeBtn[i]->setMinimumWidth(30);
            AIModeBtn[i]->setFixedSize(QSize(BTN_HEIGHT, BTN_HEIGHT - 5));
            AIModeGeneralTypeBtn[i]->setFixedSize(QSize(BTN_HEIGHT, BTN_HEIGHT - 3));
            AIModeRatioTypeBtn[i]->setFixedSize(QSize(BTN_HEIGHT, BTN_HEIGHT - 3));
            AISensRatioLbe[i]->setMaximumWidth(80);
        }
        else
        {
            AISensLabel[i]->setFixedSize(BTN_WIDTH - 29, BTN_HEIGHT - 10);
            AISensLbe[i]->setFixedSize(BTN_WIDTH - 22, BTN_HEIGHT - 10);
            AIModeBtn[i]->setMinimumWidth(85);
            AIModeTypeBtn[i]->setMinimumWidth(85);
            AIMelonWhiteLbe[i]->setMinimumWidth(100);
            AIModeGeneralTypeBtn[i]->setFixedSize(QSize(BTN_HEIGHT, BTN_HEIGHT - 2));
            AIModeRatioTypeBtn[i]->setFixedSize(QSize(BTN_HEIGHT, BTN_HEIGHT - 3));
        }

        //! 页面布局
        AIHBoxLayout1[i] = new QHBoxLayout();
        if (myFlow.getProductLineNo() == 0)
        {
            AIHBoxLayout1[i]->addWidget(AISensLabel[i], 0, Qt::AlignLeft);
            AIHBoxLayout1[i]->addWidget(AISensLbe[i], 0, Qt::AlignLeft);
            AIHBoxLayout1[i]->addStretch(0);
        }

        AIHBoxLayout[i] = new QHBoxLayout();
        AIHBoxLayout[i]->addWidget(AIModeGeneralTypeBtn[i], 0, Qt::AlignLeft);
        AIHBoxLayout[i]->addWidget(AIModeGeneralTypeBtnLabel[i], 0, Qt::AlignLeft);

        if (myFlow.getProductLineNo() != 0)
        {
            AIHBoxLayout[i]->addWidget(AISensLabel[i]);
            AIHBoxLayout[i]->addWidget(AISensLbe[i]);
        }

        AIHBoxLayout[i]->addWidget(AIRowLabel[i]);
        AIHBoxLayout[i]->addWidget(AIRowLbe[i]);
        AIHBoxLayout[i]->addWidget(AIPercentLabel[i]);
        AIHBoxLayout[i]->addWidget(AIPercentLbe[i]);
        AIHBoxLayout[i]->addWidget(AIBalanceLabel[i]);
        AIHBoxLayout[i]->addWidget(AIBalanceLbe[i]);
        AIHBoxLayout[i]->addWidget(AIMelonWhiteLabel[i]);
        AIHBoxLayout[i]->addWidget(AIMelonWhiteLbe[i], 1, Qt::AlignLeft);
        AIHBoxLayout[i]->addWidget(AIModeBtn[i], 0, Qt::AlignRight);
        AIHBoxLayout[i]->addWidget(AIModeTypeBtn[i]);
        AIHBoxLayout[i]->setContentsMargins(2, 2, 2, 2);
        AIHBoxLayout[i]->setSpacing(10);

        AIRatioHBoxLayout[i] = new QHBoxLayout();
        AIRatioHBoxLayout[i]->addWidget(AIModeRatioTypeBtn[i], 0, Qt::AlignLeft);
        AIRatioHBoxLayout[i]->addWidget(AIModeRatioTypeBtnLabel[i], 0, Qt::AlignLeft);
        AIRatioHBoxLayout[i]->addSpacing(10);
        AIRatioHBoxLayout[i]->addWidget(AISensRatioLabel[i]);
        AIRatioHBoxLayout[i]->addWidget(AISensRatioLbe[i]);
        AIRatioHBoxLayout[i]->addStretch();
        AIRatioHBoxLayout[i]->addWidget(m_AIRsvBtn[i]);

        AIBoxLayout[i] = new QVBoxLayout(AISensListCbx[i]);
        AIBoxLayout[i]->addLayout(AIHBoxLayout1[i], 0);
        AIBoxLayout[i]->addLayout(AIHBoxLayout[i], 0);
        AIBoxLayout[i]->addLayout(AIRatioHBoxLayout[i]);

        if (myFlow.getProductLineNo() != 0)
        {   //非杂粮机型不显示
            AIModeRatioTypeBtn[i]->hide();
            AIModeRatioTypeBtnLabel[i]->hide();
            AIModeGeneralTypeBtn[i]->hide();
            AIModeGeneralTypeBtnLabel[i]->hide();
            AISensRatioLbe[i]->hide();
        }
        AISensRatioLabel[i]->hide();

        /* 消息栈 */
        AISignalMapper->setMapping(AISensLbe[i], i * aiSensNum);
        connect(AISensLbe[i], SIGNAL(pressed()), AISignalMapper, SLOT(map()));
        AISignalMapper->setMapping(AIRowLbe[i], i * aiSensNum + 1);
        connect(AIRowLbe[i], SIGNAL(pressed()), AISignalMapper, SLOT(map()));
        AISignalMapper->setMapping(AIPercentLbe[i], i * aiSensNum + 2);
        connect(AIPercentLbe[i], SIGNAL(pressed()), AISignalMapper, SLOT(map()));
        AISignalMapper->setMapping(AIBalanceLbe[i], i * aiSensNum + 3);
        connect(AIBalanceLbe[i], SIGNAL(pressed()), AISignalMapper, SLOT(map()));
        AISignalMapper->setMapping(AIMelonWhiteLbe[i], i * aiSensNum + 4);
        connect(AIMelonWhiteLbe[i], SIGNAL(pressed()), AISignalMapper, SLOT(map()));
        AISignalMapper->setMapping(AIModeBtn[i], i * aiSensNum + 5);
        connect(AIModeBtn[i], SIGNAL(pressed()), AISignalMapper, SLOT(map()));
        AISignalMapper->setMapping(AIModeTypeBtn[i], i * aiSensNum + 6);
        connect(AIModeTypeBtn[i], SIGNAL(pressed()), AISignalMapper, SLOT(map()));

        AISignalMapper->setMapping(AIModeGeneralTypeBtn[i], i * aiSensNum + 7);
        connect(AIModeGeneralTypeBtn[i], SIGNAL(clicked()), AISignalMapper, SLOT(map()));
        AISignalMapper->setMapping(AIModeRatioTypeBtn[i], i * aiSensNum + 8);
        connect(AIModeRatioTypeBtn[i], SIGNAL(clicked()), AISignalMapper, SLOT(map()));
        AISignalMapper->setMapping(AISensRatioLbe[i], i * aiSensNum + 9);
        connect(AISensRatioLbe[i], SIGNAL(pressed()), AISignalMapper, SLOT(map()));
        m_AIRsvSigMap->setMapping(m_AIRsvBtn[i], i);
        connect(m_AIRsvBtn[i], SIGNAL(pressed()), m_AIRsvSigMap, SLOT(map()));

        AIModeTypeBtn[i]->hide();   //该按钮暂时未用
    }

    //! 整个页面布局
    AIMainLayout = new QVBoxLayout(pageAI);
    for (int i = 0; i < MAX_AI;i++)
    {
        AIMainLayout->addWidget(AISensListCbx[i]);
    }
    /* 更新智能算法列表 */
    updateAIList();

    /* 槽函数 */
    connect(AISignalMapper, SIGNAL(mapped(int)), this, SLOT(getAIIndex(int)));
    connect(m_AIRsvSigMap, SIGNAL(mapped(int)), this, SLOT(onAIRsvBtnsPressed(int)));
}
/**
 * @brief setMaterialSens::updateAIList
 * 更新智能参数列表
 */
void setMaterialSens::updateAIList()
{
    QString strAIRow;
    QString strAIPercent;
    QString strAIBalance;
    QString strAIWaterWhite;
    int type = 0;

    for (int i = 0; i < MAX_AI; i++)
    {
        AISensListCbx[i]->hide();
    }

    for (int i = 0; i < MAX_AI; i++)
    {
        if (myFlow.getArithEnable(struGsh.nLevel, currentChan, ARITH_INTEL_A + i))
        {
            if (myFlow.getProductLineNo() == 0)
            {
                AISensListCbx[i]->setMinimumHeight(380 / MAX_GENERAL + 75);
                AISensListCbx[i]->setMaximumHeight(380 / MAX_GENERAL + 120);
                if (myFlow.getArithEnable(struGsh.nLevel, currentChan, ARITH_WATERMELON) == 1)
                {
                    AISensListCbx[i]->setMaximumHeight(380 / MAX_GENERAL + 85);
                }
            }
            else
            {
                AISensListCbx[i]->setMaximumHeight(380 / MAX_GENERAL + 15);
            }

            AISensListCbx[i]->setTitle(QString("%1%2%3%4")
                .arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[i].sName)
                .arg(" ( ").arg(myString.sArithmeticName[ARITH_INTEL_A + i]).arg(" )"));

            strAIRow = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[i].nRow);
            AIRowLbe[i]->setText(strAIRow);

            strAIPercent = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[i].nPercent);
            AIPercentLbe[i]->setText(strAIPercent);

            strAIBalance = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[i].nEnable);
            AIBalanceLbe[i]->setText(strAIBalance);

            AIRowLbe[i]->show();

            QString str;
            str = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[i].nSens);
            AISensLbe[i]->setText(str);
            str = QString("%1%").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[i].nSensRatio / 10.0);
            AISensRatioLbe[i]->setText(str);
            type = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[i].nIntelType;
            if (type == 0)
            {
                AIModeGeneralTypeBtn[i]->setTechCheckBoxStyle(true);
                AIModeRatioTypeBtn[i]->setTechCheckBoxStyle(false);
                AIRowLabel[i]->setEnabled(true);
                AIRowLbe[i]->setEnabled(true);
                AIPercentLabel[i]->setEnabled(true);
                AIPercentLbe[i]->setEnabled(true);
                AISensRatioLbe[i]->setEnabled(false);
                AISensRatioLabel[i]->setEnabled(false);
            }
            else if (type == 1)
            {
                AIModeGeneralTypeBtn[i]->setTechCheckBoxStyle(false);
                AIModeRatioTypeBtn[i]->setTechCheckBoxStyle(true);
                AIRowLabel[i]->setEnabled(false);
                AIRowLbe[i]->setEnabled(false);
                AIPercentLabel[i]->setEnabled(false);
                AIPercentLbe[i]->setEnabled(false);
                AISensRatioLbe[i]->setEnabled(true);
                AISensRatioLabel[i]->setEnabled(true);
            }
            switch (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[i].nModeDfl)
            {
            case 0:
                AIModeBtn[i]->setText(myLan.sort);
                break;
            case 1:
                AIModeBtn[i]->setText(myLan.reverse);
                break;
            case -1:
                AIModeBtn[i]->setText(myLan.unused);
                break;
            default:
                AIModeBtn[i]->setText(myLan.sort);
                break;
            }

            strAIWaterWhite.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nWhitePropMin * 0.1);
            AIMelonWhiteLbe[i]->setText(strAIWaterWhite);

            AIMelonWhiteLabel[i]->hide();
            AIMelonWhiteLbe[i]->hide();
            AIBalanceLabel[i]->hide();
            AIBalanceLbe[i]->hide();

            if (myFlow.getProductLineNo() == 0)
            {
                AIModeRatioTypeBtn[i]->show();
                AIModeRatioTypeBtnLabel[i]->show();
                AIModeGeneralTypeBtn[i]->show();
                AIModeGeneralTypeBtnLabel[i]->show();
                AISensRatioLbe[i]->show();
            }

            AIRowLabel[i]->show();
            AIRowLbe[i]->show();
            AIPercentLabel[i]->show();
            AIPercentLbe[i]->show();

            if ((struCnfp.nIntelMode == 1) && (myFlow.getProductLineNo() == 0))
            {
                AIModeBtn[i]->show();
            }
            else
            {
                AIModeBtn[i]->hide();
            }

            if (struCnfe.nEnableMaizeDoubleView == 1)
            {
                m_AIRsvBtn[i]->show();
            }
            else
            {
                m_AIRsvBtn[i]->hide();
            }
            if (myFlow.getProductLineNo() == 0)
            {
                AISensListCbx[0]->setTitle(QString("%1%2%3%4")
                    .arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[0].sName)
                    .arg(" ( ").arg(myString.sArithmeticName[ARITH_INTEL_A]).arg(" )"));
                AISensListCbx[1]->setTitle(QString("%1%2%3%4")
                    .arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[1].sName)
                    .arg(" ( ").arg(myString.sArithmeticName[ARITH_INTEL_B]).arg(" )"));
            }
            AISensListCbx[i]->show();


        }
    }
}

/**
 * @brief setMaterialSens::getAIIndex
 * @param index
 * 修改智能参数
 */
void setMaterialSens::getAIIndex(int index)
{
    int ret, row, col, per, bal;

    LOG_TRACE_STM("-------index:" << index << ", aiSensNum:" << aiSensNum);

    //灵敏度设置
    if (index % aiSensNum == 0)
    {
        double nSens[MAX_AI] = { 0 };
        myInputPanel inputDlg1(intType, 1, 200, AISensLbe[index / aiSensNum]->text().toInt());
        nSens[index / aiSensNum] = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nSens;
        inputDlg1.setValue(nSens[index / aiSensNum]);

        LOG_TRACE_STM("index:" << index << ", AISensLbe[index / aiSensNum]->text().toInt():" << AISensLbe[index / aiSensNum]->text().toInt()
            << ", nSens[index / aiSensNum]:" << nSens[index / aiSensNum]);

        ret = inputDlg1.exec();
        if (ret == QDialog::Accepted)
        {
            nSens[index / aiSensNum] = inputDlg1.getValue();
            QString str;
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nSens = nSens[index / aiSensNum];
            str = QString("%1").arg(nSens[index / aiSensNum]);
            AISensLbe[index / aiSensNum]->setText(str);

            /*参数发送*/
            myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_INTEL_A + index / aiSensNum, 0);
            myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_INTEL_A + index / aiSensNum, 0);
        }
    }
    //行数设置
    if (index % aiSensNum == 1)
    {
        double nRow[MAX_AI];
        nRow[index / aiSensNum] = AIRowLbe[index / aiSensNum]->text().toDouble();
        myInputPanel inputDlg2(intType, 1, struGsh.maxRowNumber, nRow[index / aiSensNum]);
        ret = inputDlg2.exec();
        if (ret == QDialog::Accepted)
        {
            nRow[index / aiSensNum] = inputDlg2.getValue();
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nRow = row = nRow[index / aiSensNum];
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nColumn = col = nRow[index / aiSensNum] * struGsh.rowColumnRelation;
            per = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nPercent;
            bal = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nEnable;
            if (per > row * col)
            {
                per = row * col;
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nPercent = per;
            }

            if (bal > row * col)
            {
                bal = row * col;
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nEnable = bal;
            }

            QString str = QString("%1").arg(nRow[index / aiSensNum]);
            AIRowLbe[index / aiSensNum]->setText(str);

            str = QString("%1").arg(per);
            AIPercentLbe[index / aiSensNum]->setText(str);

            str = QString("%1").arg(bal);
            AIBalanceLbe[index / aiSensNum]->setText(str);

            /*参数发送*/
            myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_INTEL_A + index / aiSensNum, 0);
            myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_INTEL_A + index / aiSensNum, 0);
        }
    }
    //纯度设置
    if (index % aiSensNum == 2)
    {
        double nPercent[MAX_AI];
        nPercent[index / aiSensNum] = AIPercentLbe[index / aiSensNum]->text().toDouble();
        row = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nRow;
        col = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nColumn;
        myInputPanel inputDlg3(intType, 1, row * col, nPercent[index / aiSensNum]);
        ret = inputDlg3.exec();
        if (ret == QDialog::Accepted)
        {
            nPercent[index / aiSensNum] = inputDlg3.getValue();
            QString str = QString("%1").arg(nPercent[index / aiSensNum]);
            AIPercentLbe[index / aiSensNum]->setText(str);

            /*参数发送*/
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nPercent = nPercent[index / aiSensNum];
            myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_INTEL_A + index / aiSensNum, 0);
            myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_INTEL_A + index / aiSensNum, 0);
        }
    }

    // 平衡病斑设置
    if (index % aiSensNum == 3)
    {
        double nBalance[MAX_AI];
        nBalance[index / aiSensNum] = AIBalanceLbe[index / aiSensNum]->text().toDouble();
        row = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nRow;
        col = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nColumn;

        {
            myInputPanel inputDlg4(intType, 1, row * col, nBalance[index / aiSensNum]);
            ret = inputDlg4.exec();
            if (ret == QDialog::Accepted)
            {
                nBalance[index / aiSensNum] = inputDlg4.getValue();
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nEnable = nBalance[index / aiSensNum];
                QString str = QString("%1").arg(nBalance[index / aiSensNum]);
                AIBalanceLbe[index / aiSensNum]->setText(str);

                /*参数发送*/
                myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_INTEL_A + index / aiSensNum, 0);
                myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_INTEL_A + index / aiSensNum, 0);
            }
        }
    }

    // 白区偏小粒灵敏度设置，仅西瓜子机型使用
    if (index % aiSensNum == 4)
    {
        double nPorp[MAX_AI];
        nPorp[index / aiSensNum] = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nWhitePropMin * 0.1;

        myInputPanel inputDlg5(floatType, 0, 100, nPorp[index / aiSensNum]);
        ret = inputDlg5.exec();
        if (ret == QDialog::Accepted)
        {
            nPorp[index / aiSensNum] = inputDlg5.getValue();
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nWhitePropMin = nPorp[index / aiSensNum] * 10;
            QString str;
            str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nWhitePropMin * 0.1);
            AIMelonWhiteLbe[index / aiSensNum]->setText(str);

            /*参数发送*/
            myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_WATERMELON, 0);
            myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_WATERMELON, 0);
        }
    }

    // 正反选设置（多分类下）
    if (index % aiSensNum == 5)
    {
        switch (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nModeDfl)
        {
        case -1:
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nModeDfl = 0;//禁用-->正选
            AIModeBtn[index / aiSensNum]->setText(myLan.sort);
            break;
        case 0:
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nModeDfl = 1;//正选-->反选
            AIModeBtn[index / aiSensNum]->setText(myLan.reverse);
            break;
        case 1:
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nModeDfl = -1;//反选-->禁用
            AIModeBtn[index / aiSensNum]->setText(myLan.unused);
            break;
        default:
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nModeDfl = 0;//正选
            AIModeBtn[index / aiSensNum]->setText(myLan.sort);
            break;
        }

        /*参数发送*/
        myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_INTEL_A + index / aiSensNum, 0);
        myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_INTEL_A + index / aiSensNum, 0);
        myFlow.resetArithmeticEnable();
    }

    // 通用、比例智能设置（多分类下）
    if (index % aiSensNum == 6)
    {
        int type = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nIntelType;
        type = (type == 1) ? 0 : 1;
        struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nIntelType = type;

        QString str;
        if (type == 0)
        {
            str = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nSens);
            AIModeTypeBtn[index / aiSensNum]->setText(myLan.general);
            switch (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nModeDfl)
            {
            case 0:
                AIModeBtn[index / aiSensNum]->setText(myLan.sort);
                break;
            case 1:
                AIModeBtn[index / aiSensNum]->setText(myLan.reverse);
                break;
            case -1:
                AIModeBtn[index / aiSensNum]->setText(myLan.unused);
                break;
            default:
                AIModeBtn[index / aiSensNum]->setText(myLan.sort);
                break;
            }
            AIModeBtn[index / aiSensNum]->show();
            AISensRatioLbe[index / aiSensNum]->setEnabled(false);
            AISensRatioLabel[index / aiSensNum]->setEnabled(false);

            /*参数发送*/
            myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_INTEL_A + index / aiSensNum, 0);
            myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_INTEL_A + index / aiSensNum, 0);
        }
    }

    if (index % aiSensNum == 7)
    {
        LOG_TRACE_STM("nIntelType:" << struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nIntelType);
        if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nIntelType != 0)
        {
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nIntelType = 0;
            AIModeGeneralTypeBtn[index / aiSensNum]->setTechCheckBoxStyle(true);
            AIModeRatioTypeBtn[index / aiSensNum]->setTechCheckBoxStyle(false);


            AIRowLabel[index / aiSensNum]->setEnabled(true);
            AIRowLbe[index / aiSensNum]->setEnabled(true);
            AIPercentLabel[index / aiSensNum]->setEnabled(true);
            AIPercentLbe[index / aiSensNum]->setEnabled(true);
            AISensRatioLbe[index / aiSensNum]->setEnabled(false);
            AISensRatioLabel[index / aiSensNum]->setEnabled(false);

            /*参数发送*/
            myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_INTEL_A + index / aiSensNum, 0);
            myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_INTEL_A + index / aiSensNum, 0);
        }
    }

    if (index % aiSensNum == 8)
    {
        LOG_TRACE_STM("nIntelType:" << struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nIntelType);
        if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nIntelType != 1)
        {
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nIntelType = 1;
            AIModeGeneralTypeBtn[index / aiSensNum]->setTechCheckBoxStyle(false);
            AIModeRatioTypeBtn[index / aiSensNum]->setTechCheckBoxStyle(true);

            AIRowLabel[index / aiSensNum]->setEnabled(false);
            AIRowLbe[index / aiSensNum]->setEnabled(false);
            AIPercentLabel[index / aiSensNum]->setEnabled(false);
            AIPercentLbe[index / aiSensNum]->setEnabled(false);
            AISensRatioLbe[index / aiSensNum]->setEnabled(true);
            AISensRatioLabel[index / aiSensNum]->setEnabled(true);
            /*参数发送*/
            myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_INTEL_A + index / aiSensNum, 0);
            myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_INTEL_A + index / aiSensNum, 0);
        }
    }

    if (index % aiSensNum == 9)
    {
        double nSens[MAX_AI] = { 0 };
        myInputPanel inputDlg1(floatType, 0, 100, struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nSensRatio / 10);
        ret = inputDlg1.exec();
        if (ret == QDialog::Accepted)
        {
            nSens[index / aiSensNum] = inputDlg1.getValue();
            QString str;
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / aiSensNum].nSensRatio = nSens[index / aiSensNum] * 10;
            str = QString("%1%").arg(nSens[index / aiSensNum]);
            AISensRatioLbe[index / aiSensNum]->setText(str);
            /*参数发送*/
            myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_INTEL_A + index / aiSensNum, 0);
            myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_INTEL_A + index / aiSensNum, 0);
        }

    }

    /* 重置延迟时间 */
    myFlow.resetEjectTime();
}

/*!
 * \brief 智能保留参数
 * \param index 智能算法索引
 */
void setMaterialSens::onAIRsvBtnsPressed(int index)
{
    LOG_TRACE_STM("-----------index:" << index);
    m_pageAIRsv->setArithIndex(index + ARITH_INTEL_A);
    m_pageAIRsv->resetReservedParams();                 //发出刷新页面信息信号
    stackedWidget->setCurrentWidget(m_pageAIRsv);
}

/*!
 * \brief 使能其它控件显示
 * \param bEn
 */
void setMaterialSens::setWidgetVisible(bool bEn)
{
    if (bEn)
    {
        tabBar->show();
        listWidget->show();
    }
    else
    {
        tabBar->hide();
        listWidget->hide();
    }
}

/**
 * @brief setMaterialSens::createWatermelonPage
 * 创建西瓜定制算法页面
 */
void setMaterialSens::createWatermelonPage()
{
    watermelonSignalMapper = new QSignalMapper(pageWatermelon);
    watermelonLayout = new QGridLayout(pageWatermelon);

    for (int i = 0; i < MAX_WATERMELON; i++)
    {
        watermelonLabel[i] = new myLabel("");
        watermelonLabel[i]->setMaximumHeight(BTN_HEIGHT);
        watermelonLineEdit[i] = new myLineEdit("");
        watermelonLineEdit[i]->setMaximumHeight(BTN_HEIGHT);

        watermelonSignalMapper->setMapping(watermelonLineEdit[i], i);
        connect(watermelonLineEdit[i], SIGNAL(pressed()), watermelonSignalMapper, SLOT(map()));
    }

    watermelonLabel[0]->setText(myLan.material_watermelon_red_ratio);
    watermelonLabel[1]->setText(myLan.material_watermelon_red_sens);
    watermelonLabel[2]->setText(myLan.material_watermelon_damaged_ratio);
    watermelonLabel[3]->setText(myLan.material_watermelon_damaged_sens);
    watermelonLabel[4]->setText(myLan.material_watermelon_rugged1);
    watermelonLabel[5]->setText(myLan.material_watermelon_rugged_save_white);
    watermelonLabel[6]->setText(myLan.material_watermelon_white_sens);
    watermelonLabel[7]->setText(myLan.material_watermelon_rugged2);
    watermelonLabel[8]->setText(myLan.material_watermelon_rugged_save_black);

    watermelonLineEdit[0]->setText(QString("%1").arg(struCnfp.struGroupIdentify[0][0].struMatMelon.nEdgeRedRatio));
    watermelonLineEdit[1]->setText(QString("%1").arg(struCnfp.struGroupIdentify[0][0].struMatMelon.nEdgeRedSens));
    watermelonLineEdit[2]->setText(QString("%1").arg(struCnfp.struGroupIdentify[0][0].struMatMelon.nEdgeDamagedRatio));
    watermelonLineEdit[3]->setText(QString("%1").arg(struCnfp.struGroupIdentify[0][0].struMatMelon.nEdgeDamagedSens));
    watermelonLineEdit[4]->setText(QString("%1").arg(struCnfp.struGroupIdentify[0][0].struMatMelon.nRugged1Sens));
    watermelonLineEdit[5]->setText(QString("%1").arg(struCnfp.struGroupIdentify[0][0].struMatMelon.nRugged1Save));
    watermelonLineEdit[6]->setText(QString("%1").arg(struCnfp.struGroupIdentify[0][0].struMatMelon.nWhiteSens));
    watermelonLineEdit[7]->setText(QString("%1").arg(struCnfp.struGroupIdentify[0][0].struMatMelon.nRugged2Sens));
    watermelonLineEdit[8]->setText(QString("%1").arg(struCnfp.struGroupIdentify[0][0].struMatMelon.nRugged2Save));


    watermelonLayout->addWidget(watermelonLabel[0], 0, 0, 1, 1, Qt::AlignRight);
    watermelonLayout->addWidget(watermelonLineEdit[0], 0, 1, 1, 1, Qt::AlignLeft);
    watermelonLayout->addWidget(watermelonLabel[1], 0, 2, 1, 1, Qt::AlignRight);
    watermelonLayout->addWidget(watermelonLineEdit[1], 0, 3, 1, 1, Qt::AlignLeft);

    watermelonLayout->addWidget(watermelonLabel[2], 1, 0, 1, 1, Qt::AlignRight);
    watermelonLayout->addWidget(watermelonLineEdit[2], 1, 1, 1, 1, Qt::AlignLeft);
    watermelonLayout->addWidget(watermelonLabel[3], 1, 2, 1, 1, Qt::AlignRight);
    watermelonLayout->addWidget(watermelonLineEdit[3], 1, 3, 1, 1, Qt::AlignLeft);

    watermelonLayout->addWidget(watermelonLabel[4], 2, 0, 1, 1, Qt::AlignRight);
    watermelonLayout->addWidget(watermelonLineEdit[4], 2, 1, 1, 1, Qt::AlignLeft);
    watermelonLayout->addWidget(watermelonLabel[5], 2, 2, 1, 1, Qt::AlignRight);
    watermelonLayout->addWidget(watermelonLineEdit[5], 2, 3, 1, 1, Qt::AlignLeft);
    //    watermelonLayout->addWidget(watermelonLabel[6], 2, 4, 1, 1, Qt::AlignRight);
    //    watermelonLayout->addWidget(watermelonLineEdit[6], 2, 5, 1, 1, Qt::AlignLeft);

    watermelonLayout->addWidget(watermelonLabel[7], 3, 0, 1, 1, Qt::AlignRight);
    watermelonLayout->addWidget(watermelonLineEdit[7], 3, 1, 1, 1, Qt::AlignLeft);
    watermelonLayout->addWidget(watermelonLabel[8], 3, 2, 1, 1, Qt::AlignRight);
    watermelonLayout->addWidget(watermelonLineEdit[8], 3, 3, 1, 1, Qt::AlignLeft);


    updateWatermelonList();

    /*槽函数*/
    connect(watermelonSignalMapper, SIGNAL(mapped(int)), this, SLOT(changeWatermelonValue(int)));
}

/**
 * @brief setMaterialSens::updateWatermelonList
 * 更新西瓜籽定制算法列表
 */
void setMaterialSens::updateWatermelonList()
{
    QString str;

    str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nEdgeRedRatio * 0.1);
    watermelonLineEdit[0]->setText(str);
    str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nEdgeRedSens * 0.1);
    watermelonLineEdit[1]->setText(str);
    str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nEdgeDamagedRatio * 0.1);
    watermelonLineEdit[2]->setText(str);
    str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nEdgeDamagedSens * 0.1);
    watermelonLineEdit[3]->setText(str);
    str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nRugged1Sens * 0.1);
    watermelonLineEdit[4]->setText(str);
    str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nRugged1Save * 0.1);
    watermelonLineEdit[5]->setText(str);
    str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nWhiteSens * 0.1);
    watermelonLineEdit[6]->setText(str);
    str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nRugged2Sens * 0.1);
    watermelonLineEdit[7]->setText(str);
    str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nRugged2Save * 0.1);
    watermelonLineEdit[8]->setText(str);
}

/**
 * @brief setMaterialSens::changeWatermelonValue
 * @param index
 * 修改西瓜子定制算法各参数值
 */
void setMaterialSens::changeWatermelonValue(int index)
{
    double nValue;
    int ret = 0;
    QString str;


    switch (index)
    {
    case 0:
        nValue = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nEdgeRedRatio * 0.1;
        break;
    case 1:
        nValue = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nEdgeRedSens * 0.1;
        break;
    case 2:
        nValue = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nEdgeDamagedRatio * 0.1;
        break;
    case 3:
        nValue = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nEdgeDamagedSens * 0.1;
        break;
    case 4:
        nValue = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nRugged1Sens * 0.1;
        break;
    case 5:
        nValue = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nRugged1Save * 0.1;
        break;
    case 6:
        nValue = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nWhiteSens * 0.1;
        break;
    case 7:
        nValue = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nRugged2Sens * 0.1;
        break;
    case 8:
        nValue = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nRugged2Save * 0.1;
        break;
    default:
        break;
    }

    myInputPanel inputDlg(floatType, 0, 100, nValue);

    ret = inputDlg.exec();

    if (ret == QDialog::Accepted)
    {
        nValue = inputDlg.getValue();

        switch (index)
        {
        case 0:
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nEdgeRedRatio = nValue * 10.0;
            str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nEdgeRedRatio * 0.1);
            break;
        case 1:
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nEdgeRedSens = nValue * 10.0;
            str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nEdgeRedSens * 0.1);
            break;
        case 2:
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nEdgeDamagedRatio = nValue * 10.0;
            str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nEdgeDamagedRatio * 0.1);
            break;
        case 3:
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nEdgeDamagedSens = nValue * 10.0;
            str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nEdgeDamagedSens * 0.1);
            break;
        case 4:
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nRugged1Sens = nValue * 10.0;
            str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nRugged1Sens * 0.1);
            break;
        case 5:
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nRugged1Save = nValue * 10.0;
            str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nRugged1Save * 0.1);
            break;
        case 6:
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nWhiteSens = nValue * 10.0;
            str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nWhiteSens * 0.1);
            break;
        case 7:
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nRugged2Sens = nValue * 10.0;
            str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nRugged2Sens * 0.1);
            break;
        case 8:
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nRugged2Save = nValue * 10.0;
            str.sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struMatMelon.nRugged2Save * 0.1);
            break;
        default:
            break;
        }

        watermelonLineEdit[index]->setText(str);
    }

    myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_WATERMELON, 0);
    myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_WATERMELON, 0);

    /* 重置延迟时间 */
    myFlow.resetEjectTime();
}

/**
 * @brief setMaterialSens::createTeaPage
 * 创建茶叶机型定制灵敏度页面
 */
void setMaterialSens::createTeaPage()
{
    TeaSignalMapper = new QSignalMapper(pageTea);

    for (int i = 0; i < ARITHMETIC_TOTAL; i++)
    {
        TeaSensListCbx[i] = new myGroupBox(myString.sArithmeticName[i], pageTea);
        TeaSensListCbx[i]->setMaximumHeight(LCD_HEIGHT == 768 ? 600 / MAX_GENERAL : 380 / MAX_GENERAL);

        TeaSensLabel[i] = new myLabel(myLan.sensitivity, pageTea);
        TeaSensLbe[i] = new myLineEdit("", pageTea);
        TeaSensLbe[i]->setMaximumSize(BTN_WIDTH, BTN_HEIGHT);

        TeaPercentLabel[i] = new myLabel(myLan.purity, pageTea);
        TeaPercentLbe[i] = new myLineEdit("", pageTea);
        TeaPercentLbe[i]->setMaximumSize(BTN_WIDTH, BTN_HEIGHT);

        TeaBalanceLabel[i] = new myLabel(myLan.balance, pageTea);
        TeaBalanceLbe[i] = new myLineEdit("", pageTea);
        TeaBalanceLbe[i]->setMaximumSize(BTN_WIDTH, BTN_HEIGHT);

        TeaWidthLabel[i] = new myLabel(myLan.mat_width, pageTea);
        TeaWidthLbe[i] = new myLineEdit("", pageTea);
        TeaWidthLbe[i]->setMaximumSize(BTN_WIDTH, BTN_HEIGHT);

        TeaAreaLabel[i] = new myLabel(myLan.area, pageTea);
        TeaAreaLbe[i] = new myLineEdit("", pageTea);
        TeaAreaLbe[i]->setMaximumSize(BTN_WIDTH, BTN_HEIGHT);

        TeaModeBtn[i] = new myPushButton(myLan.sort, QIcon(), pageTea);
        TeaModeBtn[i]->setMaximumSize(BTN_WIDTH, BTN_HEIGHT);

        // 页面布局
        TeaBoxLayout[i] = new QHBoxLayout(TeaSensListCbx[i]);

        TeaBoxLayout[i]->addWidget(TeaSensLabel[i]);
        TeaBoxLayout[i]->addWidget(TeaSensLbe[i]);
        TeaBoxLayout[i]->addStretch();
        TeaBoxLayout[i]->addWidget(TeaPercentLabel[i]);
        TeaBoxLayout[i]->addWidget(TeaPercentLbe[i]);
        TeaBoxLayout[i]->addStretch();
        TeaBoxLayout[i]->addWidget(TeaBalanceLabel[i]);
        TeaBoxLayout[i]->addWidget(TeaBalanceLbe[i]);
        TeaBoxLayout[i]->addStretch();
        TeaBoxLayout[i]->addWidget(TeaWidthLabel[i]);
        TeaBoxLayout[i]->addWidget(TeaWidthLbe[i]);
        TeaBoxLayout[i]->addStretch();
        TeaBoxLayout[i]->addWidget(TeaAreaLabel[i]);
        TeaBoxLayout[i]->addWidget(TeaAreaLbe[i]);
        TeaBoxLayout[i]->addStretch();
        TeaBoxLayout[i]->addWidget(TeaModeBtn[i]);
        TeaBoxLayout[i]->setContentsMargins(10, 5, 10, 5);

        /* 消息栈 */
        TeaSignalMapper->setMapping(TeaSensLbe[i], i * MAX_TEA);
        connect(TeaSensLbe[i], SIGNAL(pressed()), TeaSignalMapper, SLOT(map()));
        TeaSignalMapper->setMapping(TeaPercentLbe[i], i * MAX_TEA + 1);
        connect(TeaPercentLbe[i], SIGNAL(pressed()), TeaSignalMapper, SLOT(map()));
        TeaSignalMapper->setMapping(TeaBalanceLbe[i], i * MAX_TEA + 2);
        connect(TeaBalanceLbe[i], SIGNAL(pressed()), TeaSignalMapper, SLOT(map()));
        TeaSignalMapper->setMapping(TeaWidthLbe[i], i * MAX_TEA + 3);
        connect(TeaWidthLbe[i], SIGNAL(pressed()), TeaSignalMapper, SLOT(map()));
        TeaSignalMapper->setMapping(TeaAreaLbe[i], i * MAX_TEA + 4);
        connect(TeaAreaLbe[i], SIGNAL(pressed()), TeaSignalMapper, SLOT(map()));
        TeaSignalMapper->setMapping(TeaModeBtn[i], i * MAX_TEA + 5);
        connect(TeaModeBtn[i], SIGNAL(pressed()), TeaSignalMapper, SLOT(map()));
    }

    // 整个页面布局
    TeaMainLayout = new QVBoxLayout(pageTea);
    for (int i = 0; i < ARITHMETIC_TOTAL;i++)
    {
        TeaMainLayout->addWidget(TeaSensListCbx[i]);
    }

    /* 更新页面参数*/
    updateTeaList();

    /* 槽函数 */
    connect(TeaSignalMapper, SIGNAL(mapped(int)), this, SLOT(getTeaIndex(int)));
}

/**
 * @brief setMaterialSens::createTeaPage
 * 更新茶叶机型定制灵敏度页面
 */
void setMaterialSens::updateTeaList()
{
    QString name;
    QString title;
    QString text;
    int color;

    for (int i = 0; i < ARITHMETIC_TOTAL; i++)
    {
        TeaPercentLabel[i]->hide();
        TeaPercentLbe[i]->hide();
        TeaBalanceLabel[i]->hide();
        TeaBalanceLbe[i]->hide();
        TeaWidthLabel[i]->hide();
        TeaWidthLbe[i]->hide();
        TeaAreaLabel[i]->hide();
        TeaAreaLbe[i]->hide();
        TeaModeBtn[i]->hide();
        TeaSensListCbx[i]->hide();
    }

    for (int i = 0; i < struCnfe.nArithmeticTotal; i++)
    {
        if (struCnfp.nArithmeticEnableLevel[struGsh.nLevel][i])
        {
            if (i == ARITH_INTEL_B || i == ARITH_INTEL_C || i == ARITH_INTEL_D)
                continue;

            switch (i)
            {
            case ARITH_GREY_A:
            case ARITH_GREY_B:
                /* title */
                color = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i - ARITH_GREY_A].nColor;
                title = QString().fromLocal8Bit(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i - ARITH_GREY_A].sName);
                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i - ARITH_GREY_A].nMode)
                { //选亮
                    title += " ( " + getColorText(color) + " - " + myLan.light + " )";
                    text = QString().sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i - ARITH_GREY_A].nSensMax * 0.1);
                }
                else
                {
                    title += " ( " + getColorText(color) + " - " + myLan.dark + " )";
                    text = QString().sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i - ARITH_GREY_A].nSensMin * 0.1);
                }

                /* sensitivity */
                TeaSensLbe[i]->setText(text);

                /* percent */
                text = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i - ARITH_GREY_A].nPercent);
                //    text = QString("%1").arg(struCnfp.struGroupTick[struGsh.nLevel][currentChan].nBadNum);
                TeaPercentLbe[i]->setText(text);

                TeaPercentLabel[i]->show();
                TeaPercentLbe[i]->show();
                break;
            case ARITH_DISCOLOR_A:
            case ARITH_DISCOLOR_B:
                /* title */
                color = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i - ARITH_GREY_A].nDiscolor;
                switch (color)
                {
                case 0:
                    name = myLan.red_green;
                    break;
                case 1:
                    name = myLan.red_blue;
                    break;
                case 2:
                    name = myLan.green_blue;
                    break;
                default:
                    name = "";
                    break;
                }
                title = QString().fromLocal8Bit(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i - ARITH_GREY_A].sName);
                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i - ARITH_GREY_A].nMode)
                { //选亮
                    title += " ( " + name + " - " + myLan.light + " )";
                    text = QString().sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i - ARITH_GREY_A].nSensMax * 0.1);
                }
                else
                {
                    title += " ( " + name + " - " + myLan.dark + " )";
                    text = QString().sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i - ARITH_GREY_A].nSensMin * 0.1);
                }
                /* sensitivity */
                TeaSensLbe[i]->setText(text);

                /* percent */
                text = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[i - ARITH_GREY_A].nPercent);
                TeaPercentLbe[i]->setText(text);

                TeaPercentLabel[i]->show();
                TeaPercentLbe[i]->show();
                break;
            case ARITH_INTEL_A:
                /* title */
                title = QString("%1").arg(struCnfp.nIntelMode == 1 ? myLan.ai_multi_mode : myLan.ai_class_mode_usual);

                /* sensitivity */
                text = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[i - ARITH_INTEL_A].nSens);
                TeaSensLbe[i]->setText(text);

                /* percent */
                if (struCnfp.struGroupTick[struGsh.nLevel][currentChan].nEnableBalance)
                {
                    text = QString("%1").arg(struCnfp.struGroupTick[struGsh.nLevel][currentChan].nBadNum);
                }
                else
                {
                    text = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[i - ARITH_INTEL_A].nPercent);
                }
                TeaPercentLbe[i]->setText(text);

                /* balance */
                text = QString("%1").arg(struCnfp.struGroupTick[struGsh.nLevel][currentChan].nGoodNum);
                TeaBalanceLbe[i]->setText(text);

                /* width */
                text = QString("%1").arg(struCnfp.struGroupTick[struGsh.nLevel][currentChan].nMatWidth);
                TeaWidthLbe[i]->setText(text);

                /* area */
                text = QString("%1").arg(struCnfp.struGroupTick[struGsh.nLevel][currentChan].nMatArea);
                TeaAreaLbe[i]->setText(text);

                /* mode */
                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[i - ARITH_INTEL_A].nModeDfl)
                {
                    TeaModeBtn[i]->setText(myLan.reverse);
                }
                else
                {
                    TeaModeBtn[i]->setText(myLan.sort);
                }

                /* show & hide */
                TeaPercentLabel[i]->show();
                TeaPercentLbe[i]->show();
                if (struCnfp.struGroupTick[struGsh.nLevel][currentChan].nEnableBalance)
                {
                    TeaBalanceLabel[i]->show();
                    TeaBalanceLbe[i]->show();
                    TeaWidthLabel[i]->show();
                    TeaWidthLbe[i]->show();
                }
                break;
            case ARITH_SCALE:
                /* title */
                title = QString().fromLocal8Bit(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struScale[0].sName);
                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struScale[0].nMode == 0)
                { // 选小
                    title = title + " ( " + myLan.sort_small + " )";
                }
                else
                {
                    title = title + " ( " + myLan.sort_big + " )";
                }

                /* sensitivity */
                text = QString().sprintf("%d", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struScale[0].nValue);
                TeaSensLbe[i]->setText(text);
                break;
            case ARITH_SCALE_B:
                /* title */
                title = QString().fromLocal8Bit(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struScale[1].sName);
                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struScale[1].nMode == 0)
                { // 选小
                    title = title + " ( " + myLan.sort_small + " )";
                }
                else
                {
                    title = title + " ( " + myLan.sort_big + " )";
                }

                /* sensitivity */
                text = QString().sprintf("%d", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struScale[1].nValue);
                TeaSensLbe[i]->setText(text);
                break;
            case ARITH_SHAPE:
                /* title */
                title = QString().fromLocal8Bit(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.sName);
                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nMode == 0)
                { // 选圆
                    title = title + " ( " + myLan.sort_circular + " )";
                    text = QString().sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nAreaMax * 0.1);
                }
                else
                {
                    title = title + " ( " + myLan.sort_long + " )";
                    text = QString().sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nAreaMin * 0.1);
                }
                /* sensitivity */
                TeaSensLbe[i]->setText(text);
                break;
            case ARITH_SHAPE_LENGTH:
                /* title */
                title = QString().fromLocal8Bit(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.sLengthName);
                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nLengthMode == 0)
                { // 选短
                    title = title + " ( " + myLan.sort_short + " )";
                    text = QString().sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nLengthMin * 0.1);
                }
                else
                {
                    title = title + " ( " + myLan.sort_long + " )";
                    text = QString().sprintf("%.1f%%", struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nLengthMax * 0.1);
                }
                /* sensitivity */
                TeaSensLbe[i]->setText(text);
                break;
            case ARITH_SHAPE_POLE_A:
                /* title */
                title = QString().fromLocal8Bit(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPole.sName);
                title = title + " ( " + myLan.material_shape_pole_a + " )";

                /* area */
                text = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPole.nArea);
                TeaSensLbe[i]->setText(text);

                /* area percent */
                text = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPole.nPercent);
                TeaPercentLbe[i]->setText(text);

                /* width min */

                        /* width max */
                text = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPole.nWidthMax);
                TeaBalanceLbe[i]->setText(text);

                TeaPercentLabel[i]->show();
                TeaPercentLbe[i]->show();
                TeaBalanceLabel[i]->show();
                TeaBalanceLbe[i]->show();
                break;
            case ARITH_SHAPE_POLE_B:
                /* title */
                title = QString().fromLocal8Bit(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPole.sPoleName);
                title = title + " ( " + myLan.material_shape_pole_b + " )";

                /* sensitivity */
                text = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPole.nPolePercent);
                TeaSensLbe[i]->setText(text);

                /* width max */
                text = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPole.nPoleWidthMax);
                TeaPercentLbe[i]->setText(text);

                TeaPercentLabel[i]->show();
                TeaPercentLbe[i]->show();
                break;
            case ARITH_SHAPE_SLICE:
                /* title */
                title = QString().fromLocal8Bit(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struSlice.sName);
                title = title + " ( " + myLan.material_shape_slice + " )";

                /* area */
                text = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struSlice.nArea);
                TeaSensLbe[i]->setText(text);
                break;
            case ARITH_SHAPE_LEAF:
                /* title */
                title = QString().fromLocal8Bit(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struLeaf.sName);
                title = title + " ( " + myLan.material_shape_leaf + " )";

                /* width threshold */
                text = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struLeaf.nThreshold);
                TeaSensLbe[i]->setText(text);

                /* width max */
                text = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struLeaf.nWidthMax);
                TeaPercentLbe[i]->setText(text);

                /* percent */
                text = QString("%1").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struLeaf.nPercent);
                TeaBalanceLbe[i]->setText(text);

                TeaPercentLabel[i]->show();
                TeaPercentLbe[i]->show();
                TeaBalanceLabel[i]->show();
                TeaBalanceLbe[i]->show();
                break;
            }

            TeaSensLabel[i]->setText(myLan.sensitivity);
            TeaPercentLabel[i]->setText(myLan.purity);
            TeaBalanceLabel[i]->setText(myLan.balance);
            TeaWidthLabel[i]->setText(myLan.mat_width);
            if (i == ARITH_SHAPE_POLE_A)
            {
                TeaSensLabel[i]->setText(myLan.area);
                TeaBalanceLabel[i]->setText(myLan.max_limit);
            }
            if (i == ARITH_SHAPE_POLE_B)
            {
                TeaPercentLabel[i]->setText(myLan.max_limit);
            }
            if (i == ARITH_SHAPE_SLICE)
            {
                TeaSensLabel[i]->setText(myLan.area);
            }
            if (i == ARITH_SHAPE_LEAF)
            {
                TeaSensLabel[i]->setText(myLan.threshold);
                TeaPercentLabel[i]->setText(myLan.max_limit);
                TeaBalanceLabel[i]->setText(myLan.purity);
            }

            TeaSensListCbx[i]->setTitle(title);
            TeaSensListCbx[i]->show();
        }
    }
}

/**
 * @brief setMaterialSens::getTeaIndex
 * @param index
 * 修改茶叶机型定制页面算法各参数值
 */
void setMaterialSens::getTeaIndex(int index)
{
    inputType nType;
    double nMin, nMax, nValue;
    QString text;

    // 参数一（灵敏度）
    if (index % MAX_TEA == 0)
    {
        /* 灵敏度 */
        switch (index / MAX_TEA)
        {
        case ARITH_GREY_A: // 灰度AB
        case ARITH_GREY_B:
        case ARITH_DISCOLOR_A: // 色差AB
        case ARITH_DISCOLOR_B:
            nMin = 0;
            nMax = 100;
            nType = floatType;

            if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / MAX_TEA - ARITH_GREY_A].nMode)
            { //选亮
                nValue = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / MAX_TEA - ARITH_GREY_A].nSensMax * 0.1;
            }
            else
            {
                nValue = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / MAX_TEA - ARITH_GREY_A].nSensMin * 0.1;
            }
            break;
        case ARITH_INTEL_A: // 智能
            nMin = 1;
            nMax = 200;
            nType = intType;
            nValue = TeaSensLbe[index / MAX_TEA]->text().toDouble();
            break;
        case ARITH_SCALE: // 形状-选大小
        case ARITH_SCALE_B: // 形状-选大小
            nMin = 0;
            if (struCnfc.nSensorType == SENSOR_T_2566)
            {
                nMax = 4095;
            }
            else
            {
                nMax = 65535;
            }
            nType = intType;
            nValue = TeaSensLbe[index / MAX_TEA]->text().toDouble();
            break;
        case ARITH_SHAPE: // 形状-选圆长
            nMin = 0;
            nMax = 100;
            nType = floatType;

            if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nMode == 0)
            { // 选圆
                nValue = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nAreaMax * 0.1;
            }
            else
            {
                nValue = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nAreaMin * 0.1;
            }
            break;
        case ARITH_SHAPE_LENGTH: // 形状-选长短
            nMin = 0;
            nMax = 100;
            nType = floatType;

            if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nLengthMode == 0)
            { // 选短
                nValue = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nLengthMin * 0.1;
            }
            else
            {
                nValue = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nLengthMax * 0.1;
            }
            break;
        case ARITH_SHAPE_POLE_A: // 形状-选粗细
        case ARITH_SHAPE_POLE_B:
            nMin = 0;
            nMax = 255;
            nType = intType;
            nValue = TeaSensLbe[index / MAX_TEA]->text().toDouble();
            break;
        case ARITH_SHAPE_SLICE: // 形状-选片
            nMin = 0;
            nMax = 1023;
            nType = intType;
            nValue = TeaSensLbe[index / MAX_TEA]->text().toDouble();
            break;
        case ARITH_SHAPE_LEAF: // 反选选芽
            nMin = 0;
            nMax = 255;
            nType = intType;
            nValue = TeaSensLbe[index / MAX_TEA]->text().toDouble();
            break;
        default:
            break;
        }

        myInputPanel inputDlg1(nType, nMin, nMax, nValue);
        if (inputDlg1.exec() == QDialog::Accepted)
        {
            nValue = inputDlg1.getValue();

            switch (index / MAX_TEA)
            {
            case ARITH_GREY_A: // 灰度AB
            case ARITH_GREY_B:
            case ARITH_DISCOLOR_A: // 色差AB
            case ARITH_DISCOLOR_B:
                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / MAX_TEA - ARITH_GREY_A].nMode)
                {//选亮
                    struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / MAX_TEA - ARITH_GREY_A].nSensMax = nValue * 10.0 + 0.5;
                }
                else
                {
                    struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / MAX_TEA - ARITH_GREY_A].nSensMin = nValue * 10.0 + 0.5;
                }
                text = QString().sprintf("%.1f%%", nValue);
                break;
            case ARITH_INTEL_A: // 智能
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / MAX_TEA - ARITH_INTEL_A].nSens = nValue;
                text = QString("%1").arg(nValue);
                break;
            case ARITH_SCALE: // 大小
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struScale[0].nValue = nValue;
                text = QString("%1").arg(nValue);
                break;
            case ARITH_SCALE_B: // 大小
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struScale[1].nValue = nValue;
                text = QString("%1").arg(nValue);
                break;
            case ARITH_SHAPE: // 形状
                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nMode == 0)
                {
                    struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nAreaMax = nValue * 10;
                }
                else
                {
                    struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nAreaMin = nValue * 10;
                }
                text = QString().sprintf("%.1f%%", nValue);
                break;
            case ARITH_SHAPE_LENGTH: // 长短
                if (struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nLengthMode == 0)
                {
                    struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nLengthMin = nValue * 10;
                }
                else
                {
                    struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struShape.nLengthMax = nValue * 10;
                }
                text = QString().sprintf("%.1f%%", nValue);
                break;
            case ARITH_SHAPE_POLE_A: // 选杆模式 - 细杆
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPole.nArea = nValue;
                text = QString("%1").arg(nValue);
                break;
            case ARITH_SHAPE_POLE_B: // 选杆模式 - 粗杆
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPole.nPolePercent = nValue;
                text = QString("%1").arg(nValue);
                break;
            case ARITH_SHAPE_SLICE: // 选片
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struSlice.nArea = nValue;
                text = QString("%1").arg(nValue);
                break;
            case ARITH_SHAPE_LEAF: // 反选选芽
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struLeaf.nThreshold = nValue;
                text = QString("%1").arg(nValue);
                break;
            default:
                break;
            }

            TeaSensLbe[index / MAX_TEA]->setText(text);

            /* 参数发送 */
            myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, index / MAX_TEA, 0);
            myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, index / MAX_TEA, 0);
        }
    }

    // 参数二（纯度）
    if (index % MAX_TEA == 1)
    {
        switch (index / MAX_TEA)
        {
        case ARITH_GREY_A:
        case ARITH_GREY_B:
        case ARITH_DISCOLOR_A:
        case ARITH_DISCOLOR_B:
            nMin = 1;
            nMax = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / MAX_TEA - ARITH_GREY_A].nRow *
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / MAX_TEA - ARITH_GREY_A].nColumn;
            nType = intType;
            break;
        case ARITH_SHAPE_POLE_A:
        case ARITH_SHAPE_POLE_B:
            nMin = 0;
            nMax = 255;
            nType = intType;
            break;
        case ARITH_SHAPE_LEAF:
            nMin = 0;
            nMax = 31;
            nType = intType;
            break;
            //        case ARITH_INTEL_A:
            //            nMin = 0;
            //            nMax = 255;
            //            nType = intType;
            //            break;
        case ARITH_INTEL_A:
            nMin = 1;
            nMax = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / MAX_TEA - ARITH_INTEL_A].nRow *
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / MAX_TEA - ARITH_INTEL_A].nColumn;
            nType = intType;
            break;
        default:
            nMin = 1;
            nMax = 128;
            nType = intType;
            break;
        }
        nValue = TeaPercentLbe[index / MAX_TEA]->text().toDouble();
        myInputPanel inputDlg2(nType, nMin, nMax, nValue);
        if (inputDlg2.exec() == QDialog::Accepted)
        {
            nValue = inputDlg2.getValue();
            TeaPercentLbe[index / MAX_TEA]->setText(QString("%1").arg(nValue));

            /* 纯度 */
            switch (index / MAX_TEA)
            {
            case ARITH_GREY_A: // 灰度AB
            case ARITH_GREY_B:
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / MAX_TEA - ARITH_GREY_A].nPercent = nValue;
                myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, index / MAX_TEA, 0);
                myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, index / MAX_TEA, 0);
                break;
            case ARITH_DISCOLOR_A: // 色差AB
            case ARITH_DISCOLOR_B:
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struGreyColor[index / MAX_TEA - ARITH_GREY_A].nPercent = nValue;
                myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, index / MAX_TEA, 0);
                myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, index / MAX_TEA, 0);
                break;
            case ARITH_INTEL_A: // 智能
                if (struCnfp.struGroupTick[struGsh.nLevel][currentChan].nEnableBalance)
                {
                    struCnfp.struGroupTick[struGsh.nLevel][currentChan].nBadNum = nValue;
                    int nUnitAddr;
                    for (int i = 0; i < struCnfg.struLevelInfo[struGsh.nLevel].struTickGroupInfo[currentChan].nUnitCount; i++)
                    {
                        nUnitAddr = myFlow.getTickGroupAddr(struGsh.nLevel, currentChan, i);

                        MySerial.com1Write(CMD_UNIT_BAD_NUM, UNIT, struGsh.nLevel, nUnitAddr, 0,
                            struCnfp.struGroupTick[struGsh.nLevel][currentChan].nMatArea,
                            struCnfp.struGroupTick[struGsh.nLevel][currentChan].nMatWidth,
                            struCnfp.struGroupTick[struGsh.nLevel][currentChan].nGoodNum,
                            struCnfp.struGroupTick[struGsh.nLevel][currentChan].nBadNum, 3);
                    }
                }
                else
                {
                    for (int i = 0; i < MAX_AI; i++)
                    {
                        if (struCnfp.nArithmeticEnableLevel[struGsh.nLevel][ARITH_INTEL_A + i])
                        {
                            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[i].nPercent = nValue;
                            myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_INTEL_A + i, 0);
                            myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_INTEL_A + i, 0);
                        }
                    }
                }
                break;
            case ARITH_SHAPE_POLE_A: // 选杆模式 - 细杆
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPole.nPercent = nValue;
                myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, index / MAX_TEA, 0);
                myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, index / MAX_TEA, 0);
                break;
            case ARITH_SHAPE_POLE_B: // 选杆模式 - 粗杆
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPole.nPoleWidthMax = nValue;
                myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, index / MAX_TEA, 0);
                myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, index / MAX_TEA, 0);
                break;
            case ARITH_SHAPE_LEAF: // 反选选芽
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struLeaf.nWidthMax = nValue;
                myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, index / MAX_TEA, 0);
                myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, index / MAX_TEA, 0);
                break;
            default:
                break;
            }
        }
    }

    // 参数三（平衡病斑）
    if (index % MAX_TEA == 2)
    {
        switch (index / MAX_TEA)
        {
        case ARITH_SHAPE_POLE_A:
            nMin = 0;
            nMax = 31;
            nType = intType;
            break;
        case ARITH_SHAPE_LEAF:
            nMin = 0;
            nMax = 255;
            nType = intType;
            break;
        case ARITH_INTEL_A:
            nMin = 0;
            nMax = 255;
            nType = intType;
            break;
        default:
            break;
        }
        nValue = TeaBalanceLbe[index / MAX_TEA]->text().toDouble();
        myInputPanel inputDlg3(nType, nMin, nMax, nValue);
        if (inputDlg3.exec() == QDialog::Accepted)
        {
            nValue = inputDlg3.getValue();
            TeaBalanceLbe[index / MAX_TEA]->setText(QString("%1").arg(nValue));

            /* 参数发送 */
            switch (index / MAX_TEA)
            {
            case ARITH_INTEL_A:
                struCnfp.struGroupTick[struGsh.nLevel][currentChan].nGoodNum = nValue;
                int nUnitAddr;
                for (int i = 0; i < struCnfg.struLevelInfo[struGsh.nLevel].struTickGroupInfo[currentChan].nUnitCount; i++)
                {
                    nUnitAddr = myFlow.getTickGroupAddr(struGsh.nLevel, currentChan, i);

                    MySerial.com1Write(CMD_UNIT_BAD_NUM, UNIT, struGsh.nLevel, nUnitAddr, 0,
                        struCnfp.struGroupTick[struGsh.nLevel][currentChan].nMatArea,
                        struCnfp.struGroupTick[struGsh.nLevel][currentChan].nMatWidth,
                        struCnfp.struGroupTick[struGsh.nLevel][currentChan].nGoodNum,
                        struCnfp.struGroupTick[struGsh.nLevel][currentChan].nBadNum, 3);
                }
                break;
            case ARITH_SHAPE_POLE_A:
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struPole.nWidthMax = nValue;
                myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, index / MAX_TEA, 0);
                myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, index / MAX_TEA, 0);
                break;
            case ARITH_SHAPE_LEAF:
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struLeaf.nPercent = nValue;
                myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, index / MAX_TEA, 0);
                myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, index / MAX_TEA, 0);
                break;
            default:
                break;
            }
        }
    }

    // 参数四（物料宽度）
    if (index % MAX_TEA == 3)
    {
        nValue = TeaWidthLbe[index / MAX_TEA]->text().toDouble();
        myInputPanel inputDlg4(intType, 0, 255, nValue);
        if (inputDlg4.exec() == QDialog::Accepted)
        {
            nValue = inputDlg4.getValue();
            struCnfp.struGroupTick[struGsh.nLevel][currentChan].nMatWidth = nValue;
            TeaWidthLbe[index / MAX_TEA]->setText(QString("%1").arg(nValue));

            /* 参数发送 */
            int nUnitAddr;
            for (int i = 0; i < struCnfg.struLevelInfo[struGsh.nLevel].struTickGroupInfo[currentChan].nUnitCount; i++)
            {
                nUnitAddr = myFlow.getTickGroupAddr(struGsh.nLevel, currentChan, i);

                MySerial.com1Write(CMD_UNIT_BAD_NUM, UNIT, struGsh.nLevel, nUnitAddr, 0,
                    struCnfp.struGroupTick[struGsh.nLevel][currentChan].nMatArea,
                    struCnfp.struGroupTick[struGsh.nLevel][currentChan].nMatWidth,
                    struCnfp.struGroupTick[struGsh.nLevel][currentChan].nGoodNum,
                    struCnfp.struGroupTick[struGsh.nLevel][currentChan].nBadNum, 3);
            }
        }
    }

    // 参数五（物料尺寸）
    if (index % MAX_TEA == 4)
    {
        nValue = TeaAreaLbe[index / MAX_TEA]->text().toDouble();
        myInputPanel inputDlg5(intType, 0, 255, nValue);
        if (inputDlg5.exec() == QDialog::Accepted)
        {
            nValue = inputDlg5.getValue();
            struCnfp.struGroupTick[struGsh.nLevel][currentChan].nMatArea = nValue;
            TeaAreaLbe[index / MAX_TEA]->setText(QString("%1").arg(nValue));

            /* 参数发送 */
            int nUnitAddr;
            for (int i = 0; i < struCnfg.struLevelInfo[struGsh.nLevel].struTickGroupInfo[currentChan].nUnitCount; i++)
            {
                nUnitAddr = myFlow.getTickGroupAddr(struGsh.nLevel, currentChan, i);

                MySerial.com1Write(CMD_UNIT_BAD_NUM, UNIT, struGsh.nLevel, nUnitAddr, 0,
                    struCnfp.struGroupTick[struGsh.nLevel][currentChan].nMatArea,
                    struCnfp.struGroupTick[struGsh.nLevel][currentChan].nMatWidth,
                    struCnfp.struGroupTick[struGsh.nLevel][currentChan].nGoodNum,
                    struCnfp.struGroupTick[struGsh.nLevel][currentChan].nBadNum, 3);
            }
        }
    }

    // 参数六（正反选设置, 区分多分类及传统智能）
    if (index % MAX_TEA == 5)
    {
        int nModeDfl = struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[index / MAX_TEA - ARITH_INTEL_A].nModeDfl == 1 ? 0 : 1;
        if (nModeDfl)
            TeaModeBtn[index / MAX_TEA]->setText(myLan.reverse);
        else
            TeaModeBtn[index / MAX_TEA]->setText(myLan.sort);

        /* 参数下发 */
        for (int i = 0; i < MAX_AI; i++)
        {
            if (struCnfp.nArithmeticEnableLevel[struGsh.nLevel][i + ARITH_INTEL_A])
            {
                struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struIntel[i].nModeDfl = nModeDfl;
                myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_INTEL_A + i, 0);
                myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_INTEL_A + i, 0);
            }
        }

        myFlow.resetIntelSeq();
    }

    /* 重置延迟时间 */
    myFlow.resetEjectTime();
}

/*!
 * \brief 创建保留算法页面
 */
void setMaterialSens::createRsvPage()
{
    rsvSignalMapper = new QSignalMapper(m_pageGeneralRsv);

    for (int i = 0; i < MAX_RSV;i++)
    {
        rsvSensListCbx[i] = new myGroupBox(QString("%1 (%2)").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struReserved.sName).arg(myString.sArithmeticName[ARITH_RESERVED + i]), m_pageGeneralRsv);
        rsvSensListCbx[i]->setMaximumHeight(380 / MAX_SHAPE);

        rsvThresholdLabel_s[i] = new myLabel(myLan.threshold + " 1", m_pageGeneralRsv);
        rsvThresholdLbe_s[i] = new myLineEdit("", m_pageGeneralRsv);
        rsvThresholdLabe_r[i] = new myLabel(myLan.threshold + " 2", m_pageGeneralRsv);
        rsvThresholdLbe_r[i] = new myLineEdit("", m_pageGeneralRsv);

        rsvRowLabel[i] = new myLabel(myLan.scale, m_pageGeneralRsv);
        rsvRowLbe[i] = new myLineEdit("", m_pageGeneralRsv);

        /*页面布局*/
        rsvBoxLayout[i] = new QHBoxLayout(rsvSensListCbx[i]);
        rsvBoxLayout[i]->addWidget(rsvThresholdLabel_s[i]);
        rsvBoxLayout[i]->addWidget(rsvThresholdLbe_s[i]);
        rsvBoxLayout[i]->addWidget(rsvThresholdLabe_r[i]);
        rsvBoxLayout[i]->addWidget(rsvThresholdLbe_r[i]);
        rsvBoxLayout[i]->addWidget(rsvRowLabel[i]);
        rsvBoxLayout[i]->addWidget(rsvRowLbe[i]);
        rsvBoxLayout[i]->setContentsMargins(2, 2, 2, 2);
        rsvBoxLayout[i]->setSpacing(10);

        /*消息栈*/
        rsvSignalMapper->setMapping(rsvThresholdLbe_s[i], i * 3);
        connect(rsvThresholdLbe_s[i], SIGNAL(pressed()), rsvSignalMapper, SLOT(map()));
        rsvSignalMapper->setMapping(rsvThresholdLbe_r[i], i * 3 + 1);
        connect(rsvThresholdLbe_r[i], SIGNAL(pressed()), rsvSignalMapper, SLOT(map()));
        rsvSignalMapper->setMapping(rsvRowLbe[i], i * 3 + 2);
        connect(rsvRowLbe[i], SIGNAL(pressed()), rsvSignalMapper, SLOT(map()));
    }
    /*整个页面布局*/
    rsvMainLayout = new QVBoxLayout(m_pageGeneralRsv);
    for (int i = 0; i < MAX_RSV;i++)
    {
        rsvMainLayout->addWidget(rsvSensListCbx[i]);
    }
    /*更新形状算法列表*/
    updateRsvList();
    connect(rsvSignalMapper, SIGNAL(mapped(int)), this, SLOT(getRsvIndex(int)));
}

/**
 * @brief setMaterialSens::updateRsvList
 * 更新保留算法页面
 */
void setMaterialSens::updateRsvList()
{
    QString strRsvList;
    QString strThresholdLabel_s;
    QString strThresholdLabel_r;
    QString strRsvRow;

    for (int i = 0; i < MAX_RSV;i++)
    {
        rsvSensListCbx[i]->hide();
    }

    for (int i = 0; i < MAX_RSV;i++)
    {
        if (myFlow.getArithEnable(struGsh.nLevel, currentChan, ARITH_RESERVED + i))
        {
            strRsvList = QString("%1 (%2)").arg(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struReserved.sName).arg(myString.sArithmeticName[ARITH_RESERVED + i]);
            rsvSensListCbx[i]->setTitle(strRsvList);
            rsvThresholdLbe_s[i]->setText(strThresholdLabel_s.setNum(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struReserved.nThreshold_s));
            rsvThresholdLbe_r[i]->setText(strThresholdLabel_r.setNum(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struReserved.nThreshold_r));
            rsvRowLbe[i]->setText(strRsvRow.setNum(struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struReserved.nRow));
        }
        rsvSensListCbx[i]->show();
    }
}

/**
 * @brief setMaterialSens::getRsvList
 * 获取保留算法参数页面
 */
void setMaterialSens::getRsvIndex(int index)
{
    int ret;
    if (index % 3 == 0)
    {
        double arg1[MAX_RSV];
        arg1[index / 3] = rsvThresholdLbe_s[index / 3]->text().toDouble();
        myInputPanel inputDlg2(intType, 0, 255, arg1[index / 3]);

        ret = inputDlg2.exec();
        if (ret == QDialog::Accepted)
        {
            arg1[index / 3] = inputDlg2.getValue();
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struReserved.nThreshold_s = arg1[index / 3];
            rsvThresholdLbe_s[index / 3]->setText(QString("%1").arg(arg1[index / 3]));

            //参数发送
            myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_RESERVED + index / 3, 0);
            myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_RESERVED + index / 3, 0);
        }
    }
    else if (index % 3 == 1)
    {
        double arg2[MAX_RSV];
        arg2[index / 3] = rsvThresholdLbe_r[index / 3]->text().toDouble();
        myInputPanel inputDlg2(intType, 0, 255, arg2[index / 3]);

        ret = inputDlg2.exec();
        if (ret == QDialog::Accepted)
        {
            arg2[index / 3] = inputDlg2.getValue();
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struReserved.nThreshold_r = arg2[index / 3];
            rsvThresholdLbe_r[index / 3]->setText(QString("%1").arg(arg2[index / 3]));

            //参数发送
            myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_RESERVED + index / 3, 0);
            myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_RESERVED + index / 3, 0);
        }
    }
    else if (index % 3 == 2)
    {
        double arg3[MAX_RSV];
        arg3[index / 3] = rsvRowLbe[index / 3]->text().toDouble();
        myInputPanel inputDlg2(intType, 1, 16, arg3[index / 3]);

        ret = inputDlg2.exec();
        if (ret == QDialog::Accepted)
        {
            arg3[index / 3] = inputDlg2.getValue();
            struCnfp.struGroupIdentify[struGsh.nLevel][currentChan].struReserved.nRow = arg3[index / 3];
            rsvRowLbe[index / 3]->setText(QString("%1").arg(arg3[index / 3]));

            //参数发送
            myFlow.materialCopyAssemble(struGsh.nLevel, currentChan, 0, ARITH_RESERVED + index / 3, 0);
            myFlow.materialResetGroupAssemble(struGsh.nLevel, currentChan, 0, ARITH_RESERVED + index / 3, 0);
        }
    }

    /* 重置延迟时间 */
    myFlow.resetEjectTime();
}

/*!
 * \brief 创建RSC机型的灵敏度页面
 */
void setMaterialSens::createPageRSC()
{
    m_scrollArea = new QScrollArea;
    m_scrollArea->setStyleSheet("width: 30");
    m_pageRSC = new QWidget;
    m_scrollArea->setWidget(m_pageRSC);

    QVBoxLayout* mainLay = new QVBoxLayout(m_pageRSC);

    //! 若RSC机型算法列表变化则需更新
    mainLay->addWidget(generalSensListCbx[ARITH_GREY_A]);
    mainLay->addWidget(generalSensListCbx[ARITH_GREY_B]);
    mainLay->addWidget(generalSensListCbx[ARITH_DISCOLOR_A]);
    for (int i = 0; i < MAX_SHAPE + 1; i++)
    {
        mainLay->addWidget(shapeSensListCbx[i]);
    }
    mainLay->addWidget(AISensListCbx[ARITH_INTEL_A - ARITH_INTEL_A]);
    mainLay->addWidget(AISensListCbx[ARITH_INTEL_B - ARITH_INTEL_A]);
}

/*!
 * \brief 刷新RSC机型的灵敏度页面
 */
void setMaterialSens::updatePageRSC()
{
    int nArithNum = 0;
    for (int i = 0; i < struCnfe.nArithmeticTotal; i++)
    {
        switch (i)
        {
        case ARITH_GREY_A:
        case ARITH_GREY_B:
        case ARITH_DISCOLOR_A:
            if (myFlow.getArithEnable(struGsh.nLevel, currentChan, i))
            {
                generalHBoxLayout[i]->setContentsMargins(350, 0, 300, 2);
                generalRowLabel[i]->hide();
                generalRowLbe[i]->hide();
                generalPercentLabel[i]->hide();
                generalPercentLbe[i]->hide();

                generalSensListCbx[i]->show();
                nArithNum++;
            }
            else
            {
                generalSensListCbx[i]->hide();
            }
            break;

        case ARITH_SHAPE:
        case ARITH_SHAPE_LENGTH:
        case ARITH_SCALE:
        case ARITH_BUD_1:
        case ARITH_BUD_2:
            if (myFlow.getArithEnable(struGsh.nLevel, currentChan, i))
            {
                shapeBoxLayout[i - ARITH_SHAPE]->setContentsMargins(350, 0, 300, 2);
                shapeSensListCbx[i - ARITH_SHAPE]->show();
                nArithNum++;
            }
            else
            {
                shapeSensListCbx[i - ARITH_SHAPE]->hide();
            }
            break;

        case ARITH_INTEL_A:
        case ARITH_INTEL_B:
            if (myFlow.getArithEnable(struGsh.nLevel, currentChan, i))
            {
                AIBoxLayout[i - ARITH_INTEL_A]->setContentsMargins(350, 0, 300, 2);
                AIRowLabel[i - ARITH_INTEL_A]->hide();
                AIRowLbe[i - ARITH_INTEL_A]->hide();
                AIPercentLabel[i - ARITH_INTEL_A]->hide();
                AIPercentLbe[i - ARITH_INTEL_A]->hide();
                m_AIRsvBtn[i - ARITH_INTEL_A]->hide();
                AISensListCbx[i - ARITH_INTEL_A]->show();
                nArithNum++;
            }
            else
            {
                AISensListCbx[i - ARITH_INTEL_A]->hide();
            }
            break;

        case ARITH_SCALE_B:
            if (myFlow.getArithEnable(struGsh.nLevel, currentChan, ARITH_SCALE_B))
            {
                shapeBoxLayout[5]->setContentsMargins(350, 0, 300, 2);
                shapeSensListCbx[5]->show();
                nArithNum++;
            }
            else
            {
                shapeSensListCbx[5]->hide();
            }
            break;

        default:
            break;
        }
    }

    switch (struCnfg.nProfileMode[struCnfg.nProfile])
    {
    case RSC_DIFF_POSITIVE_SORT: //异色粒正选(前视隐藏智能A、后视隐藏灰度B)
        if (currentChan % 2 == 1)
        {
            generalSensListCbx[ARITH_GREY_B]->hide();
        }
        else
        {
            AISensListCbx[ARITH_INTEL_A - ARITH_INTEL_A]->hide();
        }
        break;
    case RSC_WHITE_NEGATIVE_SORT:
        if (currentChan % 2 == 0)
        {
            generalSensListCbx[ARITH_GREY_A]->hide();
        }
        break;
    case RSC_YELLOW_WHITE_SORT:  //黄白同选(前视隐藏智能A)
        if (currentChan % 2 == 0)
        {
            AISensListCbx[ARITH_INTEL_A - ARITH_INTEL_A]->hide();
        }
        break;
    }

    int nHei = 120 * nArithNum;
    nHei = (nHei > 480) ? nHei : 480;
    m_pageRSC->setFixedWidth(LCD_WIDTH - 50);
    m_pageRSC->setFixedHeight(nHei);
}
