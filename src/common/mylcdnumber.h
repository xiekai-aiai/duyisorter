/*!
 * \Copyright   Copyright (C) 2013 Hefei Duyi Optoelectronic Technology Inc.\n
 *              All rights reserved.
 * \file        mylcdnumber.h
 * \brief       数字显示控件头文件
 * \date        2026.11.21
 */
#ifndef MYLCDNUMBER_H
#define MYLCDNUMBER_H

#include <QLCDNumber>
#include <QLabel>

/*!
 * \brief 数字显示控件类
 */
class myLCDNumber : public QLCDNumber
{
    Q_OBJECT

public:
   explicit myLCDNumber();
   explicit myLCDNumber(int count, float disp, QWidget *parent = 0);

protected:
    virtual void mousePressEvent(QMouseEvent *);

signals:
    void pressed();
};

/*!
 * \brief 科技风数字值框类：[ 数值 ]
 *        外观与系统设置“消磁时间”面板一致（青色描边、深色底、青色文字），
 *        点击发出 pressed()，由外部弹输入面板
 */
class myValueBox : public QLabel
{
    Q_OBJECT

public:
    explicit myValueBox(QWidget *parent = 0);
    myValueBox(int count, int value, QWidget *parent = 0);

    void display(double value);     //! 兼容 QLCDNumber::display(double)，四舍五入显示
    int value() const;              //! 兼容 QLCDNumber::value()
    void setDigitCount(int num);    //! 仅记录位数（尺寸由 setFixedSize 控制）

signals:
    void pressed();

protected:
    void mousePressEvent(QMouseEvent *event) override;

private:
    int m_digitCount;
};

#endif // MYLCDNUMBER_H
