/*!
 * \Copyright   Copyright (C) 2013 Hefei Duyi Optoelectronic Technology Inc.\n
 *              All rights reserved.
 * \file        myinputmethod.h
 * \brief       中英文输入框控件头文件
 * \date        2026.11.21
 */
#ifndef MYINPUTMETHOD_H
#define MYINPUTMETHOD_H

#include <QtGui>
#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>

#include "mypinyin.h"
#include "mypushbutton.h"
#include "mylabel.h"
#include "mylineedit.h"
#include "mycustomcheckbox.h"

#define KB_NORM   0
#define KB_DC     1

enum inputMethod {
    chinese,
    english};

/*!
 * \brief 中英文输入框控件类
 */
class myInputMethod : public QDialog
{
    Q_OBJECT
    
public:
    myInputMethod(QString titleText, QString inputText ,QWidget *parent = 0);
    ~myInputMethod();
    QString getText(void);
    void setTitle(QString text);
    void setType(int type);
    void showEnableDelayCodeCbx(bool isChecked);
    int  getDelayCodeInfoValue(); /*!<< 加密码提醒使能标志*/

private slots:
    void createButtons(void);   //创建按钮
    void displayAlphabet(void); //显示字母
    void displayLowercase(void); //显示小写字母
    void displayNumber(void);   //显示数字
    void displaySpecialChar(void);//显示特殊符号
    void sendChar(int indexOfCharToSend);//打印所按的符号
    void changeInputMethod();  //更换输入法类型english or chinese
    void chineseSelectFont();  //汉字选择
    void pageUp();             //上一页
    void pageDown();           //下一页
    void clear(bool clearInputString);//清零
    void enableInputMethod();   //输入法使能
    void updateMethodIcon();    //切换键图标随语言/大小写变化

    void onDelBtnClicked(void); //删除字符
    void buttonC3Function(void);//字母与数字切换
    void buttonC4Function(void);//空格
    void buttonC5Function(void);//确定
    void buttonC6Function(void);//取消


private:
    QWidget *parentWidget;
    QString     strTitle;
    QString     strInput;

    myLabel     *titleLabel; //文字显示区
    myCustomCheckBox *enableDelayCodeInfo;
    QLineEdit   *textLbe;    //文字显示区
    myPushButton *delBtn;    //删除按钮

    myPushButton *listUp;    //上一页面
    myLineEdit   *pinyin;    //拼音显示区
    myPushButton *font_1;    //汉字1
    myPushButton *font_2;    //汉字2
    myPushButton *font_3;    //汉字3
    myPushButton *font_4;    //汉字4
    myPushButton *font_5;    //汉字5
    myPushButton *font_6;    //汉字6
    myPushButton *font_7;    //汉字7
    myPushButton *listDown;  //下一页
    myPushButton *methodBtn; //中英文切换按钮

    QString strPinyin;
    QString strText;
    QStringList inputCharList;
    QString transPy(QString pyInput);   //转换成汉字

    bool findNothing;                   //此字是否存在
    inputMethod method;                 //输入法模式
    int flagKey;
    int currentPage;                    //当前页面

    QStringList readyCharList;          //显示汉字列表
    void showPage(int index);           //显示页面
    int pageCount;                      //页面数

    int kbType;

    /* Boutons et signalMapper */
    QSignalMapper *signalMapper;
    QSignalMapper *signalMapper2;

    QVector<myPushButton *> button;      //26个字母

    myPushButton *buttonC3;              //字母与拼音切换
    myPushButton *buttonC4;              //空格
    myPushButton *buttonC5;              //OK
    myPushButton *buttonC6;              //取消

    //布局界面
    QWidget *verticalLayoutWidget;
    QVBoxLayout *mainVerticalLayout;

    QHBoxLayout *horizontalLayout_0;
    QHBoxLayout *horizontalLayout_1;
    QHBoxLayout *horizontalLayout_2;
    QHBoxLayout *horizontalLayout_3;
    QHBoxLayout *horizontalLayout_4;
    QHBoxLayout *horizontalLayout_5;
    QHBoxLayout *horizontalLayout_6;
    QHBoxLayout *horizontalLayout_7;

    QSpacerItem *horizontalSpacer;
    QSpacerItem *horizontalSpacer_2;

    int kw; // Keyboard custom width
    int kh; // Keyboard custom height

};

#endif // MYINPUTMETHOD_H
