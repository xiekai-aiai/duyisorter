/*!
 * \Copyright   Copyright (C) 2013 Hefei Duyi Optoelectronic Technology Inc.\n
 *              All rights reserved.
 * \file        mylcdnumber.cpp
 * \brief       数字显示控件源文件
 * \date        2026.11.21
 */
#include "mylcdnumber.h"

#include <QMouseEvent>

myLCDNumber::myLCDNumber()
{
}

myLCDNumber::myLCDNumber(int count, float disp, QWidget *parent):
    QLCDNumber(parent)
{
    setDigitCount(count);
    display(disp);
}

void myLCDNumber::mousePressEvent(QMouseEvent *)
{
    emit pressed();
}

/* ═══ 科技风数字值框：与系统设置“消磁时间”面板的数值框外观一致 ═══ */

myValueBox::myValueBox(QWidget *parent)
    : QLabel(parent), m_digitCount(2)
{
    setAlignment(Qt::AlignCenter);
    setStyleSheet(
        "QLabel {"
        "  border: 1px solid rgba(79,209,232,140); border-radius: 6px;"
        "  background: rgba(6,20,32,220);"
        "  color: #8EE9F7; font-size: 16px;"
        "}");
    setMinimumSize(120, 36);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    setText("0");
}

myValueBox::myValueBox(int count, int value, QWidget *parent)
    : QLabel(parent), m_digitCount(count)
{
    setAlignment(Qt::AlignCenter);
    setStyleSheet(
        "QLabel {"
        "  border: 1px solid rgba(79,209,232,140); border-radius: 6px;"
        "  background: rgba(6,20,32,220);"
        "  color: #8EE9F7; font-size: 16px;"
        "}");
    setMinimumSize(120, 36);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    display(value);
}

void myValueBox::display(double value)
{
    setText(QString::number(qRound64(value)));
}

int myValueBox::value() const
{
    return text().toInt();
}

void myValueBox::setDigitCount(int num)
{
    m_digitCount = qMax(1, num);
}

void myValueBox::mousePressEvent(QMouseEvent *event)
{
    emit pressed();
    QLabel::mousePressEvent(event);
}
