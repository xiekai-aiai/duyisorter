/*!
 * \Copyright   Copyright (C) 2013 Hefei Duyi Optoelectronic Technology Inc.\n
 *              All rights reserved.
 * \file        myvaluebar.h
 * \brief       数字显示控制控件头文件
 * \date        2026.11.21
 */
#ifndef MYVALUEBAR_H
#define MYVALUEBAR_H

#include <QWidget>
#include <QLayout>
#include "globalconfig.h"
#include "mypushbutton.h"
#include "mylcdnumber.h"
#include "myinputpanel.h"

class QLabel;
class QPushButton;

/*!
 * \brief 数字显示控制控件类
 *        科技风外观：[ - ] [ 数值框 ] [ + ]
 *        （青色描边、深色底、青色数值，与系统设置“消磁时间”面板一致）
 */
class myValueBar : public QWidget
{
    Q_OBJECT

public:
    myValueBar(int min, int max, double slowChgValue, double fastChgValue,
                        double initValue, QWidget *parent = 0);
    myValueBar(double *arr, int arrElementTotal, double initValue, QWidget *parent = 0);
    ~myValueBar();
    void setValue(double value);
    double getValue(void);
    void hideFastChangeBtns(void);
    void setMaxValue(int value);
    void setMinValue(int value);
    void setChgFastValue(int value);
    void setChgValue(int value);
    void hideBtns(void);
    void showBtns(void);
    void setIsPop(bool flag);
    void setDigitalCount(int num);
    void setLcdNumSize(QSize size);
    void setLcdNumPressEnable(bool flag);
    void setEnableChanged(bool flag);       // 设置显示的值可否改变
    void setDigitalCountByMax(void);        // 根据最大值设置lcdNum显示数字的位数

signals:
    void pressed();
    void valueChanged(int);
    void lcdNumPressed();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void onMinusBtnClicked();
    void onPlusBtnClicked();
    void onLcdNumberPressed();

private:
    void initUi();                  //! 创建 [ - ] [ 数值框 ] [ + ]
    void updateValueDisplay();      //! 刷新数值显示
    int displayValue() const;       //! 当前显示值（四舍五入后的整数）

    g_Config *config;
    QPushButton *minusBtn;
    QPushButton *plusBtn;
    QLabel *valueLab;

    double m_value;
    double chgValue;
    double chgFastValue;
    int maxValue;
    int minValue;

    /* 标志是否弹出对话框 */
    bool m_bIsPop;
    bool m_bEnableChanged;
    bool m_bLabPressEnable;         //! 数值框是否响应点击（弹出输入面板）

    /*使能ValueBar的不同功能*/
    int style;              //0,普通的valueBar;1,限定值的valueBar
    double tmpArr[20];      //限定值的数组
    int currentArrSuffix;   //当前数组下标，即ValueBar的当前显示值
    int arrEleTotal;        //限定值个数
};

#endif // MYVALUEBAR_H
