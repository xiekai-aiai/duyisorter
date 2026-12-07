/*!
 * \Copyright   Copyright (C) 2013 Hefei Duyi Optoelectronic Technology Inc.\n
 *              All rights reserved.
 * \file        myvaluebar.cpp
 * \brief       数字显示控制控件源文件
 * \date        2026.11.21
 */
#include "myvaluebar.h"

#include <QDialog>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>

/*!
 * \brief 步进按钮样式：与系统设置“消磁时间”面板的 +/- 按钮一致
 *        青色描边 + 深色渐变底 + 青色符号
 */
static QString stepBtnStyle()
{
    return QString(
        "QPushButton {"
        "  border: 1px solid rgba(79,209,232,115); border-radius: 7px;"
        "  background: qlineargradient(x1:0,y1:0,x2:1,y2:1,"
        "    stop:0 rgba(24,52,76,230), stop:1 rgba(13,33,51,230));"
        "  color: #CFEFFF; font-size: 18px; padding: 0px;"
        "}"
        "QPushButton:pressed { background: rgba(38,92,116,235); }"
        "QPushButton:disabled { color: rgba(207,239,255,80);"
        "  border-color: rgba(79,209,232,45); }");
}

/*!
 * \brief 数值框样式：与系统设置“消磁时间”面板的数值框一致
 */
static QString valueLabStyle()
{
    return QString(
        "QLabel {"
        "  border: 1px solid rgba(79,209,232,140); border-radius: 6px;"
        "  background: rgba(6,20,32,220);"
        "  color: #8EE9F7; font-size: 16px;"
        "}");
}

myValueBar::myValueBar(int min, int max, double slowChgValue, double fastChgValue, double initValue, QWidget *parent)
    :QWidget(parent)
{
    config = g_Config::getInstance();

    m_bIsPop = true;
    m_bEnableChanged = true;
    m_bLabPressEnable = true;
    minValue = min;
    maxValue = max;
    chgValue = slowChgValue;
    chgFastValue = fastChgValue;
    style = 0;
    m_value = initValue;

    initUi();
    setDigitalCountByMax();
    updateValueDisplay();
}

myValueBar::myValueBar(double *arr, int arrElementTotal, double initValue, QWidget *parent)
    :QWidget(parent)
{
    config = g_Config::getInstance();

    m_bIsPop = true;    //禁用Lcd编辑
    m_bEnableChanged = true;
    m_bLabPressEnable = true;
    style = 1;
    currentArrSuffix = 0;
    arrEleTotal = arrElementTotal;

    maxValue = arr[0];
    minValue = arr[0];

    for (int i = 0; i < arrEleTotal; i++) {
        tmpArr[i] = arr[i];
        if ((initValue - tmpArr[i]) < 0.000001 && (initValue - tmpArr[i]) > -0.000001)  {
            currentArrSuffix = i;
        }
        minValue = (minValue < tmpArr[i]) ? minValue  : tmpArr[i];
        maxValue = (maxValue < tmpArr[i]) ? tmpArr[i] : maxValue;
    }

    chgValue = 1;
    chgFastValue = 1;
    m_value = initValue;

    initUi();
    setDigitalCountByMax();
    updateValueDisplay();
}

myValueBar::~myValueBar()
{
}

/*!
 * \brief 构建控件外观：[ - ] [ 数值框 ] [ + ]
 */
void myValueBar::initUi()
{
    minusBtn = new QPushButton("-", this);
    minusBtn->setFixedSize(40, 36);
    minusBtn->setStyleSheet(stepBtnStyle());
    minusBtn->setFocusPolicy(Qt::NoFocus);

    plusBtn = new QPushButton("+", this);
    plusBtn->setFixedSize(40, 36);
    plusBtn->setStyleSheet(stepBtnStyle());
    plusBtn->setFocusPolicy(Qt::NoFocus);

    valueLab = new QLabel(this);
    valueLab->setFixedSize(120, 36);
    valueLab->setAlignment(Qt::AlignCenter);
    valueLab->setStyleSheet(valueLabStyle());
    valueLab->installEventFilter(this);

    QHBoxLayout *lay = new QHBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(8);
    lay->addStretch(1);
    lay->addWidget(minusBtn);
    lay->addWidget(valueLab);
    lay->addWidget(plusBtn);
    lay->addStretch(1);

    connect(minusBtn, SIGNAL(pressed()), this, SLOT(onMinusBtnClicked()));
    connect(plusBtn, SIGNAL(pressed()), this, SLOT(onPlusBtnClicked()));
}

/*!
 * \brief 当前显示值：与实际显示一致，四舍五入为整数
 */
int myValueBar::displayValue() const
{
    return (int)qRound64(m_value);
}

/*!
 * \brief 刷新数值框显示
 */
void myValueBar::updateValueDisplay()
{
    if (valueLab) {
        valueLab->setText(QString::number(displayValue()));
    }
}

/* 设置当前的值(浮点型) */
void myValueBar::setValue(double value)
{
    m_value = value;
    updateValueDisplay();
}

/* 获取当前的值(浮点型) */
double myValueBar::getValue()
{
    return displayValue();
}

/* 隐藏快速变化按钮：新外观没有快调按钮，保留接口兼容调用方 */
void myValueBar::hideFastChangeBtns()
{
}

/* 设置最大值 */
void myValueBar::setMaxValue(int value)
{
    maxValue = value;
    setDigitalCountByMax();
}

/* 设置最小值 */
void myValueBar::setMinValue(int value)
{
    minValue = value;
}

/* 设置加速增加/减少的幅度 */
void myValueBar::setChgFastValue(int value)
{
    chgFastValue = value;
}

/* 设置增加/减少的幅度 */
void myValueBar::setChgValue(int value)
{
    chgValue = value;
}

/* 隐藏调整按钮 */
void myValueBar::hideBtns()
{
    minusBtn->hide();
    plusBtn->hide();
}

/* 显示隐藏按钮 */
void myValueBar::showBtns()
{
    minusBtn->show();
    plusBtn->show();
}

/* 设置是否弹出对话框 */
void myValueBar::setIsPop(bool flag)
{
    m_bIsPop = flag;
}

/* 设置数字显示框显示的位数 */
void myValueBar::setDigitalCount(int num)
{
    if (valueLab) {
        /* 数值框宽度按位数微调，保证长数字不拥挤 */
        valueLab->setFixedWidth(qMax(120, num * 22 + 60));
    }
}

/* 设置显示数字的尺寸 */
void myValueBar::setLcdNumSize(QSize size)
{
    if (valueLab) {
        valueLab->setFixedSize(size);
    }
}

void myValueBar::setLcdNumPressEnable(bool flag)
{
    m_bLabPressEnable = flag;
}

/* 设置显示的值可否改变 */
void myValueBar::setEnableChanged(bool flag)
{
    m_bEnableChanged = flag;
    minusBtn->setEnabled(flag);
    plusBtn->setEnabled(flag);
}

/* 根据最大值设置lcdNum显示数字的位数 */
void myValueBar::setDigitalCountByMax()
{
    int count = 1;
    if (maxValue < 10)
        count = 1;
    else if (maxValue < 100)
        count = 2;
    else if (maxValue < 1000)
        count = 3;
    else
        count = 4;

    setDigitalCount(count);
}

/* 响应减少按钮 */
void myValueBar::onMinusBtnClicked()
{
    double tmp = displayValue();
    if (style == 0) {
        if(tmp >= minValue+chgValue){
            tmp -= chgValue;
            if(tmp > -0.000001 && tmp < 0.000001) {
                m_value = 0;
            } else {
                m_value = tmp;
            }
        }
    } else if (style == 1){
        for (int i = 0; i < arrEleTotal; i++) {
            if ((tmp - tmpArr[i]) < 0.000001 && (tmp - tmpArr[i]) > -0.000001)  {
                currentArrSuffix = i;
                break;
            }
        }
        if (currentArrSuffix > 0) {
            m_value = tmpArr[--currentArrSuffix];
        }
    }

    updateValueDisplay();
    emit valueChanged(displayValue());
}

/* 响应增加按钮 */
void myValueBar::onPlusBtnClicked()
{
    double tmp = displayValue();
    if (style == 0) {
        if(tmp <= maxValue-chgValue){
            tmp += chgValue;
            if(tmp > -0.000001 && tmp < 0.000001) {
                m_value = 0;
            } else {
                m_value = tmp;
            }
        }
    } else if (style == 1){
        for (int i = 0; i < arrEleTotal; i++) {
            if ((tmp - tmpArr[i]) < 0.000001 && (tmp - tmpArr[i]) > -0.000001)  {
                currentArrSuffix = i;
                break;
            }
        }
        if (currentArrSuffix < arrEleTotal - 1) {
            m_value = tmpArr[++currentArrSuffix];
        }
    }

    updateValueDisplay();
    emit valueChanged(displayValue());
}

/* 响应数值框被按下的事件 */
void myValueBar::onLcdNumberPressed()
{
    if(!m_bEnableChanged || !m_bLabPressEnable)
        return;

    if(m_bIsPop) {
        int tmp = displayValue();
        myInputPanel inputDlg(intType, minValue, maxValue, tmp);
        int ret = inputDlg.exec();
        if(ret == QDialog::Accepted){
            m_value = inputDlg.getValue();
            updateValueDisplay();
            emit valueChanged(displayValue());
        }
    } else {
        emit lcdNumPressed();
    }
}

/*!
 * \brief 数值框点击：QLabel 没有 pressed 信号，用事件过滤器转发
 */
bool myValueBar::eventFilter(QObject *watched, QEvent *event)
{
    if ((watched == valueLab) && (event->type() == QEvent::MouseButtonPress)) {
        onLcdNumberPressed();
        return true;
    }

    return QWidget::eventFilter(watched, event);
}
