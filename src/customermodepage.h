/*!
 * \Copyright   Copyright (C) 2013 Hefei Duyi Optoelectronic Technology Inc.\n
 *              All rights reserved.
 * \file        customermodepage.h
 * \brief       客户模式工作台（方案选择 / 精度调节 / 供料速度）头文件
 * \date        2026.11.27
 */
#ifndef CUSTOMERMODEPAGE_H
#define CUSTOMERMODEPAGE_H

#include <QWidget>
#include <QVector>
#include "common/mypushbutton.h"
#include "common/mylabel.h"
#include "common/mymessagebox.h"
#include "globalparams.h"
#include "globalflow.h"

class QComboBox;
class QSlider;
class QHBoxLayout;
class QGridLayout;
class QShowEvent;
class QHideEvent;
class QEvent;
class QTimer;

/*!
 * \brief 供料速度仪表盘：刻度环 + 270°进度弧 + 圆心面板
 */
class FeedSpeedKnob : public QWidget
{
public:
    explicit FeedSpeedKnob(QWidget* parent = 0);

    void setValue(int value);           //! 设置转速 0~100
    int  getValue() const;

    QSize sizeHint() const;

protected:
    void paintEvent(QPaintEvent* event);

private:
    int m_value;                        //! 当前值 0~100
};

/*!
 * \brief 客户模式工作台页面
 *
 * 页面内所有控件直接读写现有方案参数，与原页面共用同一份数据：
 *  - 方案下拉：与「方案选择」页一致，选中即加载方案并下发；
 *  - 左侧滑条：对应感度调节中的「精度」，按已使能算法动态生成，松手/± 时下发；
 *  - 右侧仪表：对应供料速度，修改后全部供料器统一取值并下发。
 */
class CustomerModePage : public QWidget
{
    Q_OBJECT
public:
    explicit CustomerModePage(QWidget* parent = 0);

public slots:
    void refreshPage();                 //! 进入页面时刷新全部显示

private slots:
    void onSchemeChangedSlt(int index);
    void onRuleSliderReleasedSlt();
    void onFeedMinusClickedSlt();
    void onFeedPlusClickedSlt();
    void onFeedValueClicked();
    void onRulePagePrevSlt();
    void onRulePageNextSlt();
    void onClsPagePrevSlt();
    void onClsPageNextSlt();

protected:
    void showEvent(QShowEvent* event);
    void hideEvent(QHideEvent* event);
    bool eventFilter(QObject* watched, QEvent* event);

private:
    /*! 一条规则行 */
    struct RuleRow
    {
        int arith;                      //! 算法序号
        int type;                       //! 0=通用精度 1=智能精度 2=大小A灵敏度 3=大小B灵敏度
        QWidget* box;                   //! 整行容器
        QLabel* nameLab;                //! 算法名称
        QSlider* slider;                //! 精度滑条
        QLabel* valLab;                 //! 精度数值
        myPushButton* minusBtn;
        myPushButton* plusBtn;
    };

    /*! 一条深度学习类别行 */
    struct ClsRow
    {
        QWidget* box;                   //! 整格容器
        myPushButton* chk;              //! 类别启用勾选
        QLabel* nameLab;                //! 类别名称
        QSlider* slider;                //! 精度滑条
        QLabel* valLab;                 //! 精度数值
        myPushButton* minusBtn;
        myPushButton* plusBtn;
    };

    void createPage();
    void refreshClsRows();              //! 刷新深度学习类别区（模型名 / 类别 / 精度）
    void updateRulePage();              //! 按页码刷新规则行显隐与分页按钮
    void updateClsPage();               //! 按页码刷新类别格显隐与分页按钮
    void applyClsValue(int row, int value);   //! 写入类别精度并同步方案
    void applyClsApply(int row, bool on);     //! 写入类别启用状态并同步方案
    void refreshSchemeCombo();
    void refreshTabBar();
    void refreshRules();
    void refreshFeed();
    void applyFeedValue(int nValue);
    void updateDeviceStatus();          //! 刷新仪表盘下方的设备状态监测项

    void selectTab(int index);
    void applyRuleValue(int row, int value);        //! 按滑条值写入参数并下发
    void applyRuleRawValue(int row, int rawValue);  //! 按实际值写入参数并下发
    void updateRuleView(int row);                   //! 按参数刷新滑条与数值
    void updateRuleValueView(int row, int rawValue);//! 刷新数值显示（格式与感度调节一致）
    void onRuleValueClicked(int row);               //! 点击数值框直接编辑实际值
    QString ruleDisplayName(int row) const;         //! 规则标题（与感度调节列表一致）
    int  ruleRawMax(int row) const;                 //! 实际值上限（精度=行*列，大小=传感器满量程）
    int  ruleRawValue(int row) const;               //! 当前实际值
    int  ruleSliderMax(int row) const;              //! 滑条上限（大小类为 1000，即 0.1% 一档）
    int  sliderToRaw(int row, int value) const;     //! 滑条值 -> 实际值
    int  rawToSlider(int row, int rawValue) const;  //! 实际值 -> 滑条值
    int  curLevel() const;
    int  curGroup() const;

    QComboBox* m_schemeCombo;
    QHBoxLayout* m_tabLay;
    QGridLayout* m_ruleGrid;

    QVector<myPushButton*> m_tabs;      //! 识别组页签
    QVector<int> m_tabLevel;            //! 页签对应的层（第几次）
    QVector<int> m_tabGroup;            //! 页签对应的识别组（前后视）
    int m_curTab;

    RuleRow m_rules[14];                //! 最多显示 14 条规则（2 列 × 7 行，分页每页 6 条）
    QVector<int> m_showArith;           //! 当前显示的算法序号
    QVector<int> m_showType;            //! 当前显示的算法类型

    /* ---- 上卡片分页 ---- */
    QLabel* m_rulePageLab;
    myPushButton* m_rulePrev;
    myPushButton* m_ruleNext;
    int m_rulePage;

    /* ---- 下卡片：深度学习类别（2 列 × 2 行 / 页） ---- */
    QLabel* m_modelLab;
    QLabel* m_clsPageLab;
    myPushButton* m_clsPrev;
    myPushButton* m_clsNext;
    int m_clsPage;
    int m_clsCount;
    QVector<QString> m_clsNames;
    ClsRow m_cls[MODEL_MAX_CLS_NUM];

    FeedSpeedKnob* m_knob;
    QLabel* m_feedValLab;
    QLabel* m_statVal[8];               //! 设备状态监测值
    QTimer* m_statusTimer;              //! 状态刷新定时器（页面可见时运行）
};

#endif // CUSTOMERMODEPAGE_H
