/*!
 * \Copyright   Copyright (C) 2013 Hefei Duyi Optoelectronic Technology Inc.\n
 *              All rights reserved.
 * \file        factoryset.h
 * \brief       彩色机型厂家设置界面头文件
 * \date        2026.11.21
 */
#ifndef FACTORYSET_H
#define FACTORYSET_H

#include <QMainWindow>
#include <QtCore>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QListWidget>
#include <QTime>
#include <QLayout>
#include <QFrame>
#include <QComboBox>

#include "common/globalconfig.h"
#include "common/mypushbutton.h"
#include "common/mymessagebox.h"
#include "common/mywid.h"
#include "setcolorcamera.h"
#include "setmachinemode.h"
#include "common/mono_shared/venderset/lampctrl.h"
#include "fpga.h"
#include "upgradefpga/upgradeprogramwidget.h"
#include "globalparams.h"
#include "globalflow.h"
#include "common/mono_shared/venderset/feederremotectrl.h"
#include "autosiglistwidget.h"
#include "degausstime.h"
#include "throughput.h"
#include "tickmodewidget.h"
#include "setencryt.h"

enum
{
    langMaxNum = 6,
    userModeNum = 3
};

/*!
 * \brief 彩色机型厂家设置界面类
 */
class factorySet : public QMainWindow
{
    Q_OBJECT
public:
    factorySet(QWidget* parent = 0);
    ~factorySet();
    void createFactorySetPage(void);        //! 创建工厂设置界面
    void createSetLanguagePage(void);       //! 创建设置语言界面
    void createAgeingTestPage(void);        //! 创建老化测试界面
    void createOutputTestPage(void);        //! 创建产量测试界面
    void createSetFPGAModePage(void);       //! 创建设置下位机启动模式界面
    void createBacklightPasswordPage(void); //! 创建设置下位机启动模式界面
    void createSetFeederVoltage(void);      //! 创建设置振动器高低电压界面
    void createDegaussTimePage(void);       //! 创建消磁时间设置页面
    void setFPGAModeParams();               //! FPGA模式的初始化
    void setAiParams();                     //! ai参数的初始化
    void createVFDPage();                   //! 变频器的设置页面
    //    void onMachineDecrpt(QString);
private slots:
    void backToFactorySet();
    void onFactoryBackBtnClicked();
    void onSetColorCameraBtnClicked();



    //! 设置语言界面的槽函数
    void onSetLanguageBtnClicked();
    void onLangSureBtnClicked();
    void onLangCancelBtnClicked();

    //! 设置机型按钮的响应函数
    void onSetMachineModeBtnClicked();

    //! 清零累计运行时间的响应函数
    void onClearRunningTimeBtnClicked();

    //! 校准屏幕的响应函数
    void onCalibrationBtnClicked();

    //! 老化测试界面的槽函数
    void onAgeingTestBtnClicked();
    void onAgeingTestSureBtnClicked();
    void onAgeingTestBackBtnClicked();
    void onAgeingTestValueChangedSlt(int value);
    void onAgeingTestFlagChangedSlt(int index);

    //! 产量测试界面的槽函数
    void onOutputTestBtnClicked();
    void onOutputTestPlusBtnClicked();
    void onOutputTestMinusBtnClicked();
    void onOutputTestStartBtnClicked();
    void onOutputTestBackBtnClicked();
    void outputTimeoutSlt();

    //! 转到启动函数
    void onSwitchToCFBtnClicked();

    //! 上位机远程升级函数
    void onUpdateARMBtnClicked();

    //! 下位机远程升级函数
    void onUpdateFPGABtnClicked();

    //! 设置FPGA启动模式界面的槽函数
    void onSetFPGAStartModeBtnClicked();
    void onSetModeSureBtnClicked();
    void onSetModeBackBtnClicked();
    void onIntModeChangedSlt(int index);
    void onColorModeChangedSlt(int index);

    //! 设置使能点亮背光输入密码界面的槽函数
    void onSetBacklightPasswordBtnClicked();
    void onSetBacklightPasswordEnableBtnClicked();
    void onSetNewPasswordClicked();
    void onSetNewPasswordConfirmClicked();
    void onSetBacklightPasswordSureBtnClicked();
    void onSetBacklightPasswordCancelBtnClicked();

    //! 设置振动器高低电压界面的槽函数
    void onSetFeederVolatageBtnClicked();
    void onSetFeederVoltageSureBtnClicked();
    void onSetFeederVoltageBackBtnClicked();
    void onSetFeederVoltageChangedSlt(int index);
    void onAutoFeedEnablePressedSlt();
    void onStatisticEnablePressedSlt();

    //! 灯控设置页面
    void onLampCtrlBtnClicked();

    //! 设置消磁、截断时间页面
    void onDegaussTimeBtnClicked();

    void onDegaussTimeBackBtnClicked();

    //! 料位外接控制
    void onFeederCtrlBtnPressed(void);

    //! 吞吐量页面
    void onThroughPutBtnPressedSlt();

    //! 剔除模式页面
    void onTickModeBtnPressedSlt();

    void onEncryptBtnBtnClickedSlt();

    void onAiEnbaleChxBtnClicked();
    void onAiSetBtnPressedSlt();
    void onImgFetchHeightEditPressedSlt();
    void onImgInferHeightEditPressedSlt();
    void onImgPicHeightEditPressedSlt();
    void onImgVideoHeightEditPressedSlt();
    void onImgSliderHeightEditPressedSlt();
    void onSetAiSureBtnClicked();
    void onSetAiBackBtnClicked();

    /**
     * @brief: 变频器按钮点击响应槽函数
     * @return {*}
     */
    void onVfdSetBtnClickedSlt();
    /**
     * @brief: 变频器界面返回按钮响应槽函数
     * @return {*}
     */
    void onVfdSetBackBtnClickedSlt();

    /**
     * @brief: 变频器界面应用按钮响应槽函数
     * @return {*}
     */
    void onVfdOkBtnClickedSlt();

    /**
     * @brief: 是否使能变频器按钮响应槽函数
     * @return {*}
     */
    void onVfdEnableChxBtnClicked();
    /**
     * @brief: 振动频率按钮响应槽函数
     * @return {*}
     */
    void onVfdFrequencyEdtPressSlt();

    /**
     * @brief: 变频器操作按钮响应槽函数
     * @return {*}
     */
    void onVfdOprBtnClickedSlt();

public slots:
    void factoryUpdateSlt();
    void gotoFirstPageSlt();
    void onStackedWidgetIndexChangedSlt(int index);

signals:
    void goToHomePage();
    void sonIntGoToFirstSig();          // 子界面返回至第一页
    void refreshMachineModeDisplaySig();// 刷新机型设置界面的显示
    void refreshMachineModeDisplaySigMaize();// 刷新机型设置界面的显示
    void hideTitleBtns();               // 隐藏标题栏上的按钮
    void aiEnableChangedSig(bool enable);// 使能AI状态变化，通知操作级别页面刷新AI入口按钮

private:
    /* 标志厂家设置界面不同页面的索引号 */
    enum
    {
        FACTORY_SET_PAGE,           /*!< 厂家设置主界面 */
        SET_COLOR_CAMERA_PAGE,      /*!< 设置彩色相机 */
        SET_LANG_PAGE,              /*!< 设置界面语言 */
        SET_PRODUCT_PAGE,           /*!< 设置机型 */
        AGEING_TEST_PAGE,           /*!< 老化测试 */
        OUTPUT_TEST_PAGE,           /*!< 产量测试 */
        UPDATE_FPGA_PAGE,           /*!< 下位机升级 */
        SET_START_MODE_PAGE,        /*!< 设置启动模式 */
        SET_BACKLIGHT_PASSWORD_PAGE,/*!< 设置背光密码 */
        SET_FEEDER_VOLTAGE,         /*!< 设置振动器电压 */
        LAMP_CTRCL_PAGE,            /*!< 设置灯控 */
        DEGAUSS_TIME_PAGE,          /*!< 设置消磁时间 */
        FEEDER_REMOTE_CONTROL_PAGE, /*!< 振动器外接控制 */
        AUTO_SIG_LIST_PAGE,         /*!< 信号校正参数列表 */
        THROUGH_PUT_PAGE,           /*!< R+通过量测试页面 */
        TICK_MODE_PAGE,             /*!< R+精准剔除参数页面*/
        AI_SET_PAGE,                /*!< ai参数页面*/
        VFD_SET_PAGE                /*!< 变频器设置页面*/
    };

    //! 内嵌语言选择面板（固定区域，不弹新页面；参考 doc/设置页_语言内嵌面板.html）
    QWidget* m_langPanel;
    QList<QPushButton*> m_langItemBtns;     //! 每页固定 10 个语言项
    QLabel* m_langPageLab;
    QPushButton* m_langPrevBtn;
    QPushButton* m_langNextBtn;
    int m_langPage;                         //! 当前页（0 起）
    int m_langSelLang;                      //! 选中的语言号
    QVector<int> m_langOrder;               //! 可选语言号列表

    void createLangPanel();
    void updateLangPage();

    //! 内嵌 TDEMAG 设置面板（固定区域，与语言面板互斥显示）
    QWidget* m_tdemagPanel;
    QLabel* m_tdValueLab[4];                //! 消磁/截断/辅配消磁/辅配截断的数值显示
    QList<QWidget*> m_tdAssistW;            //! 辅配两组控件（按相机使能显隐）
    int m_tdValue[4];
    void createTdemagPanel();
    void updateTdemagPanel();
    void setTdValueLab(int idx);

    //! 内嵌 Init Mode 设置面板（固定区域，与语言/TDEMAG 面板互斥显示）
    QWidget* m_initPanel;
    myMutex* m_initIntGroup;
    myMutex* m_initColorGroup;
    void createInitModePanel();

    //! 内嵌 Old Test 设置面板（固定区域，与其他面板互斥显示）
    QWidget* m_oldTestPanel;
    myMutex* m_oldTestRunGroup;
    myValueBar* m_oldTestFreqBar;
    void createOldTestPanel();

    //! 内嵌 Deep Learning 设置面板（固定区域，与其他面板互斥显示）
    QWidget* m_aiPanel;
    myCustomCheckBox* m_aiEnableChx;
    myLineEdit* m_aiEdit[5];                //! 采集/推理/图像/视频/复选高度
    void createAiPanel();
    void updateAiPanel();

    //! 内嵌 VIB Voltage 设置面板（固定区域，与其他面板互斥显示）
    QWidget* m_vibPanel;
    myMutex* m_vibVoltageGroup;
    myCustomCheckBox* m_vibAutoFeedChx;
    QGroupBox* m_vibOtherGroup;
    void createVibPanel();
    void updateVibPanel();

    //! 内嵌 Screen Saver 设置面板（固定区域，与其他面板互斥显示）
    QWidget* m_pwdPanel;
    myCustomCheckBox* m_pwdEnableChx;
    myLineEdit* m_pwdEdit;
    myLineEdit* m_pwdEditConfirm;
    void createPwdPanel();
    void updatePwdPanel();

    //! 内嵌 Frequency Drive 设置面板（固定区域，与其他面板互斥显示）
    QWidget* m_vfdPanel;
    myCustomCheckBox* m_vfdEnableChx;
    myLineEdit* m_vfdFreqEdit;
    QPushButton* m_vfdOprBtn;               //! 启动/停止变频器
    void createVfdPanel();
    void updateVfdPanel();

    //! 内嵌 Camera 设置面板（四个入口按钮，点击行为与原页面一致）
    QWidget* m_cameraPanel;
    setColorCamera* setColorCameraWidget = NULL;   //! 相机设置页面实例
    void createCameraPanel();

    //! 内嵌 Machine Type 设置面板（固定区域，与其他面板互斥显示）
    QWidget* m_machinePanel;
    setMachineMode* setMachineModeWidget = NULL;   //! 机型设置页面实例（面板数据来源）
    QList<QPushButton*> m_machineChips;     //! 机型卡片（每页 4 个）
    QLabel* m_machinePageLab;
    QPushButton *m_machinePrevBtn, *m_machineNextBtn;
    QLabel* m_machineChVal[4];              //! 1st~4th 通道数
    QFrame* m_machineBar[4][4];             //! 通道细竖条
    QPushButton* m_machineChMinus[4];
    QPushButton* m_machineChPlus[4];
    QComboBox* m_machineRunMode;
    int m_machinePage;
    void createMachinePanel();
    void updateMachinePanel();
    void updateMachinePanelValues();

    //! 内嵌 Test Output（产量查看）面板（最多 12 通道，双排显示）
    QWidget* m_outputPanel;
    QLabel* m_outputLocalLab;               //! 汇总：本次产量
    QLabel* m_outputAllLab;                 //! 汇总：总产量
    QLabel* m_outputHead[2][3];             //! 两组表头：Chute / 本次 / 总产
    QLabel* m_outputChuteNo[12];
    QLabel* m_outputChuteLocal[12];
    QLabel* m_outputChuteAll[12];
    QTimer* m_outputTimer;
    void createOutputPanel();
    void updateOutputPanelValues();

    QStackedWidget* stackedWidget;
    QWidget* factorySetWidget;
    g_Config* config;

    //! 厂家设置主界面
    myPushButton* setColorCameraBtn;
    myPushButton* setLanguageBtn;
    myPushButton* setMachineModeBtn;
    myPushButton* clearRunningTimeBtn;
    myPushButton* calibrationTSBtn;
    myPushButton* ageingTestBtn;
    myPushButton* outPutTestBtn;
    myPushButton* updateARMBtn;
    myPushButton* updateFPGABtn;
    myPushButton* setFPGAStartModeBtn;
    myPushButton* switchToCFBtn;
    myPushButton* setBacklightPasswordBtn;
    myPushButton* setFeederVoltageBtn;
    myPushButton* factorySetBackBtn;
    myPushButton* lampCtrlBtn;
    myPushButton* autoFeedEnable;
    myPushButton* statisticEnable;
    myPushButton* degaussTimeBtn;
    myPushButton* m_feederCtrlBtn;
    myPushButton* m_througPutBtn;
    myPushButton* m_tickModeBtn;

    myPushButton* m_encryptBtn;
    myPushButton* m_setNetWorkBtn;
    myPushButton* m_sysHelpBtn;
    myPushButton* m_sysInfoBtn;

    myPushButton* setAiBtn;

    QGridLayout* upLay;
    QHBoxLayout* downLay;
    QVBoxLayout* mainLay;

    //! 语言设置界面的控件
    QWidget* langWidget;
    QListWidget* langList;
    myPushButton* langSureBtn;
    myPushButton* langCancelBtn;
    quint32 nLangIndex[MAX_LANG];
    QListWidgetItem* items[MAX_LANG];

    //! 老化测试
    QWidget* ageingTestWidget;
    myMutex* runningModeGroup;
    myValueBar* ageingTestValueBar;
    myPushButton* ageingTestSureBtn;
    myPushButton* ageingTestBackBtn;
    quint8 m_nDetectFre;
    quint8 m_nMachineTestFlag;

    //! 产量测试
    QWidget* outputTestWidget;
    myPushButton* outputTestPlusBtn;
    myPushButton* outputTestMinusBtn;
    myPushButton* outputTestStartBtn;
    myPushButton* outputTestBackBtn;
    QSlider* outputTestSlider;
    QLCDNumber* outputTestTimeNum;
    QTimer* outputTestTimer;
    quint8 m_nTestTime;

    //! 下位机启动模式
    QWidget* setFPGAUserModeWidget;
    myMutex* intModeGroup;
    myMutex* colorModeGroup;
    myPushButton* setModeSureBtn;
    myPushButton* setModeBackbtn;
    quint8 m_nIntMode;
    quint8 m_nColorMode;

    //! 设置使能点亮背光密码
    QWidget* setBacklightPasswordWidget;
    myCustomCheckBox* enablePasswordChx;
    myPushButton* setBacklightPasswordSureBtn;
    myPushButton* setBacklightPasswordCancelBtn;
    bool tmpEnablePassword;

    myLabel* newPasswordLabel;
    myLabel* newPasswordConfrimLabel;
    myLineEdit* newPasswordLineEdit;
    myLineEdit* newPasswordConfirmLineEdit;

    QString tmpPassword;
    QString tmpPasswordConfirm;

    //! 设置振动器电压
    QWidget* setFeederVoltageWidget;
    myMutex* feederVoltageGroup;
    myPushButton* setFeederVoltageSureBtn;
    myPushButton* setFeederVoltageBackbtn;
    quint8 m_nFeederVoltage;

    //! FPGA升级
    UpgradeProgramWidget* upgradeFpgaWidget;

    //! 灯控设置
    LampCtrl* pageLampCtrl;

    //! 振动器外接控制
    FeederRemoteCtrl* m_feederCtrlWidget;

    //! 信号校正列表
    autoSigListWidget* m_autoSigListWidget;

    //! 消磁时间
    DegaussTime* m_degaussTimeWidget;

    //! 通过量测试
    Throughput* m_througPutWidget;

    //!剔除模式页面
    tickModeWidget* m_tickModeWidget;

    QWidget* setAiWidget;

    myPushButton* setAiSureBtn;
    myPushButton* setAiBackbtn;
    myCustomCheckBox* aiEnbaleChx;

    //图像高度页面
    QWidget* pageImgHeight;
    myLabel* imgFetchHeightLbl;
    myLineEdit* imgFetchHeightEdit;
    myLabel* imgInferHeightLbl;
    myLineEdit* imgInferHeightEdit;
    myLabel* imgPicHeightLbl;
    myLineEdit* imgPicHeightEdit;
    myLabel* imgVideoHeightLbl;
    myLineEdit* imgVideoHeightEdit;
    myLabel* imgSliderHeightLbl;
    myLineEdit* imgSliderHeightEdit;

    myPushButton* m_pVFDBtn;                  // 变频器按钮
    QWidget* m_pVFDPageWidget;                // 变频器页面
    myCustomCheckBox* m_pVFDEnableCbx;        // 变频器使能选择框
    myLabel* m_pVFDSetFreqLbl;                // 变频器设置频率标签
    myLineEdit* m_pVFDSetFreqLdt;             // 变频器设置频率输入框
    myPushButton* m_pVFDOkBtn;                // 变频器参数确认按钮
    myPushButton* m_pVFDBackBtn;              // 变频器页面返回按钮
    myPushButton* m_pVFDOprBtn;               // 变频器操作按钮
    bool m_bVFDStart{ false };                // 是否运行中
};

#endif // FACTORYSET_H
