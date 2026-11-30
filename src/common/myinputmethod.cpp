/*!
 * \Copyright   Copyright (C) 2013 Hefei Duyi Optoelectronic Technology Inc.\n
 *              All rights reserved.
 * \file        myinputmethod.h.cpp
 * \brief       中英文输入框控件源文件
 * \date        2026.11.21
 */
#include "myinputmethod.h"
#include "mylanguage.h"
#include <QTimer>

myInputMethod::myInputMethod(QString titleText, QString inputText, QWidget *parent)
    : QDialog(parent)
{
    strTitle = titleText;
    strInput = inputText;
    strPinyin = "";
    kbType = KB_NORM;

    createButtons();
    signalMapper = new QSignalMapper(this);

    // 信号槽
    for (int i=0; i<37; i++){
        signalMapper->setMapping(button[i], i);
        connect(button[i], SIGNAL(pressed()), signalMapper, SLOT(map()));
    }
    connect(signalMapper, SIGNAL(mapped(int)), this, SLOT(sendChar(int)));

    connect(buttonC3, SIGNAL(pressed()), this, SLOT(buttonC3Function()));
    connect(buttonC4, SIGNAL(pressed()), this, SLOT(buttonC4Function()));
    connect(buttonC5, SIGNAL(pressed()), this, SLOT(buttonC5Function()));
    connect(buttonC6, SIGNAL(pressed()), this, SLOT(buttonC6Function()));
    connect(delBtn, SIGNAL(pressed()),this,SLOT(onDelBtnClicked()));
    connect(methodBtn,SIGNAL(pressed()), this, SLOT(changeInputMethod()));
    connect(font_1,SIGNAL(pressed()),this,SLOT(chineseSelectFont()));
    connect(font_2,SIGNAL(pressed()),this,SLOT(chineseSelectFont()));
    connect(font_3,SIGNAL(pressed()),this,SLOT(chineseSelectFont()));
    connect(font_4,SIGNAL(pressed()),this,SLOT(chineseSelectFont()));
    connect(font_5,SIGNAL(pressed()),this,SLOT(chineseSelectFont()));
    connect(font_6,SIGNAL(pressed()),this,SLOT(chineseSelectFont()));
    connect(font_7,SIGNAL(pressed()),this,SLOT(chineseSelectFont()));
    connect(listUp,SIGNAL(pressed()),this,SLOT(pageUp()));
    connect(listDown,SIGNAL(pressed()),this,SLOT(pageDown()));
}

/**
 * @brief myInputMethod::~myInputMethod
 */
myInputMethod::~myInputMethod()
{
    
}

/**
 * @brief myInputMethod::getText
 * @return
 */
QString myInputMethod::getText()
{
    return textLbe->text();
}
/**
 * @brief myInputMethod::setTitle
 * @param text
 */
void myInputMethod::setTitle(QString text)
{
    titleLabel->setText(text);
}

void myInputMethod::setType(int type)
{
    if (type == KB_DC){
//        listUp->setHidden(true);
//        listDown->setHidden(true);
//        methodBtn->setHidden(true);
//        enableDelayCodeInfo->hide();

//        font_1->setHidden(true);
//        font_2->setHidden(true);
//        font_3->setHidden(true);
//        font_4->setHidden(true);
//        font_5->setHidden(true);
//        font_6->setHidden(true);
//        font_7->setHidden(true);
        listUp->setHidden(false);
        listDown->setHidden(false);
        methodBtn->setHidden(false);
        enableDelayCodeInfo->hide();

        font_1->setHidden(false);
        font_2->setHidden(false);
        font_3->setHidden(false);
        font_4->setHidden(false);
        font_5->setHidden(false);
        font_6->setHidden(false);
        font_7->setHidden(false);

    }else {
        listUp->setHidden(false);
        listDown->setHidden(false);
        methodBtn->setHidden(false);
        enableDelayCodeInfo->hide();

        font_1->setHidden(false);
        font_2->setHidden(false);
        font_3->setHidden(false);
        font_4->setHidden(false);
        font_5->setHidden(false);
        font_6->setHidden(false);
        font_7->setHidden(false);
    }

    kbType = KB_DC;
}

/**
 * @brief myInputMethod::showEnableDelayCodeCbx
 * 使能加密提醒按钮
 */
void myInputMethod::showEnableDelayCodeCbx(bool isChecked)
{
    enableDelayCodeInfo->show();
    enableDelayCodeInfo->setChecked(isChecked);
}

/**
 * @brief myInputMethod::createButtons
 * 初始化
 */
void myInputMethod::createButtons(void)
{
    method = english;
    strText = strInput;

    // ⭐ 嵌套在另一个 QDialog 的 exec() 里触发 → 加 X11Bypass 绕过 WM Z-order
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
#if defined(Q_OS_LINUX)
                    | Qt::X11BypassWindowManagerHint
#endif
                   );

    kw = LCD_WIDTH;
    kh = LCD_CONTENT_HEIGTH - 2;
    this->setGeometry(QRect(0, LCD_TITLE_HEIGHT + 1, kw, kh));
    this->setMinimumSize(50, 50);
    this->setFocusPolicy(Qt::NoFocus);

//    setStyleSheet(g_style1);

    /* 深色科技风底板：不再使用浅色 inputMethodBack.png 贴图 */
    setStyleSheet("QDialog{"
                  "background:qlineargradient(x1:0,y1:0,x2:1,y2:1,"
                  "stop:0 rgba(26,66,92,250),stop:1 rgba(8,24,36,252));"
                  "border:1px solid rgba(79,209,232,140);}");

    // Laypout principal vertical
    mainVerticalLayout = new QVBoxLayout(this);
    mainVerticalLayout->setSpacing(10);
    mainVerticalLayout->setContentsMargins(20, 20, 20, 20);

    // Layout Horizontal title -----------------------------------------------
    titleLabel = new myLabel(strTitle, this);
    titleLabel->setMaximumHeight(60);
    titleLabel->setStyleSheet("QLabel{background:transparent;border:none;"
                              "color:#EAFBFF;font-size:19px;font-weight:600;}");
    enableDelayCodeInfo = new myCustomCheckBox("启用加密提醒功能",false);
    enableDelayCodeInfo->setMaximumHeight(60);
    enableDelayCodeInfo->hide();
    horizontalLayout_0 = new QHBoxLayout();
    horizontalLayout_0->addWidget(titleLabel,1,Qt::AlignCenter);
    horizontalLayout_0->addWidget(enableDelayCodeInfo);
    mainVerticalLayout->addLayout(horizontalLayout_0);

    // Layout Horizontal 1 -----------------------------------------------
    delBtn = new myPushButton("", QIcon(":/res/png/inputDel.png"),this);
    delBtn->setFixedSize(140, 72);
    delBtn->setIconSize(QSize(62, 62));
    delBtn->setFocusPolicy(Qt::NoFocus);
    textLbe = new myLineEdit(strInput, this);
    textLbe->setMinimumHeight(72);
    textLbe->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    textLbe->setStyleSheet("QLineEdit{color:#EAFBFF;font-size:30px;font-weight:600;"
                           "background:qlineargradient(x1:0,y1:0,x2:0,y2:1,"
                           "stop:0 rgba(27,110,140,87),stop:1 #04131D);"
                           "border:1px solid rgba(79,233,255,100);border-radius:8px;"
                           "padding:0 16px;}");

    horizontalLayout_1 = new QHBoxLayout();
    horizontalLayout_1->setSpacing(10);
    horizontalLayout_1->addWidget(textLbe);
    horizontalLayout_1->addWidget(delBtn);
    mainVerticalLayout->addLayout(horizontalLayout_1);

    // Layout Horizontal 2 -----------------------------------------------
    listUp   = new myPushButton("",QIcon(":/res/png2/new_icon/kb_arrow_left.png"),this);
    listDown = new myPushButton("",QIcon(":/res/png2/new_icon/kb_arrow_right.png"),this);
    methodBtn = new myPushButton("",QIcon(":/res/png2/keyborad/switch.png"),this);
    /* 顶部三个图标键固定为方形，尺寸与图标一致，避免挤占候选字显示格 */
    listUp->setFixedSize(BTN_HEIGHT + 26, BTN_HEIGHT + 26);
    listDown->setFixedSize(BTN_HEIGHT + 26, BTN_HEIGHT + 26);
    methodBtn->setFixedSize(BTN_HEIGHT + 26, BTN_HEIGHT + 26);
    listUp->setIconSize(QSize(36, 36));
    listDown->setIconSize(QSize(36, 36));
    methodBtn->setIconSize(QSize(38, 38));
    pinyin    = new myLineEdit(tr(""), this);
    pinyin->hide();
    methodBtn->setFocusPolicy(Qt::NoFocus);
    delBtn->setFocusPolicy(Qt::NoFocus);
    textLbe->setFocusPolicy(Qt::NoFocus);
    listUp->setFocusPolicy(Qt::NoFocus);
    listDown->setFocusPolicy(Qt::NoFocus);
    pinyin->setFocusPolicy(Qt::NoFocus);

    font_1    = new myPushButton(tr(""), QIcon(), this);
    font_2    = new myPushButton(tr(""), QIcon(), this);
    font_3    = new myPushButton(tr(""), QIcon(), this);
    font_4    = new myPushButton(tr(""), QIcon(), this);
    font_5    = new myPushButton(tr(""), QIcon(), this);
    font_6    = new myPushButton(tr(""), QIcon(), this);
    font_7    = new myPushButton(tr(""), QIcon(), this);

    font_1->setMinimumWidth(30);
    font_2->setMinimumWidth(30);
    font_3->setMinimumWidth(30);
    font_4->setMinimumWidth(30);
    font_5->setMinimumWidth(30);
    font_6->setMinimumWidth(30);
    font_7->setMinimumWidth(30);
    horizontalLayout_2 = new QHBoxLayout();
    horizontalLayout_2->setSpacing(10);
    horizontalLayout_2->addWidget(listUp);
    horizontalLayout_2->addWidget(font_1);
    horizontalLayout_2->addWidget(font_2);
    horizontalLayout_2->addWidget(font_3);
    horizontalLayout_2->addWidget(font_4);
    horizontalLayout_2->addWidget(font_5);
    horizontalLayout_2->addWidget(font_6);
    horizontalLayout_2->addWidget(font_7);
    horizontalLayout_2->addWidget(listDown);
    horizontalLayout_2->addWidget(methodBtn);
    mainVerticalLayout->addLayout(horizontalLayout_2);

    for(int i=0; i < 37; i++) {
        button.append(new myPushButton(".", QIcon(), this));
        button[i]->setFocusPolicy(Qt::NoFocus);
    }

    // Layout Horizontal 3-----------------------------------------------
    horizontalLayout_3 = new QHBoxLayout();
    horizontalLayout_3->setSpacing(10);

    for (int i = 0; i < 10; i++) {
        horizontalLayout_3->addWidget(button[i]);
    }

    mainVerticalLayout->addLayout(horizontalLayout_3);

    // Layout Horizontal 4 -----------------------------------------------
    horizontalLayout_4 = new QHBoxLayout();
    horizontalLayout_4->setSpacing(10);

    for(int i=10; i < 20; i++) {
        horizontalLayout_4->addWidget(button[i]);
    }

    mainVerticalLayout->addLayout(horizontalLayout_4);

    // Layout Horizontal 5 -----------------------------------------------
    horizontalLayout_5 = new QHBoxLayout();
    horizontalLayout_5->setSpacing(10);
    horizontalLayout_5->setContentsMargins(button[0]->width()/2, 0, button[0]->width()/2, 0);

    for(int i=20; i < 29; i++)
    {
        horizontalLayout_5->addWidget(button[i]);
    }

    mainVerticalLayout->addLayout(horizontalLayout_5);

    // Layout Horizontal 6 -----------------------------------------------
    horizontalLayout_6 = new QHBoxLayout();
    horizontalLayout_6->setContentsMargins(button[0]->width(), 0, button[0]->width(), 0);
    horizontalLayout_6->setSpacing(10);

    horizontalSpacer = new QSpacerItem(10, 20, QSizePolicy::Fixed, QSizePolicy::Minimum);
    horizontalLayout_6->addItem(horizontalSpacer);

    for(int i=29; i < 37; i++) {
        horizontalLayout_6->addWidget(button[i]);
    }

    horizontalSpacer_2 = new QSpacerItem(10, 20, QSizePolicy::Fixed, QSizePolicy::Minimum);
    horizontalLayout_6->addItem(horizontalSpacer_2);

    mainVerticalLayout->addLayout(horizontalLayout_6);

    // Layout Horizontal 7 -----------------------------------------------
    horizontalLayout_7 = new QHBoxLayout();
    horizontalLayout_7->setSpacing(30);

    //确定按钮
    buttonC5 = new myPushButton(myLan.ok, QIcon(),this);
    buttonC5->setFocusPolicy(Qt::NoFocus);

    //字母与符号切换
    buttonC3 = new myPushButton("", QIcon(), this);
    buttonC3->setText(QString(".?123"));
    horizontalLayout_7->addWidget(buttonC3);

    //空格
    buttonC4 = new myPushButton(myLan.space, QIcon(), this);
    horizontalLayout_7->addWidget(buttonC4);

    //取消按钮
    buttonC6 = new myPushButton(myLan.cancel, QIcon(), this);
    horizontalLayout_7->addWidget(buttonC6);
    horizontalLayout_7->addWidget(buttonC5);
    buttonC6->setFocusPolicy(Qt::NoFocus);


    mainVerticalLayout->addLayout(horizontalLayout_7);

    displayAlphabet();

    // ── 键盘配色：与数字输入面板一致（深青渐变色键 + 青描边，确定为主按钮） ──
    const QString keyStyle = QStringLiteral(
        "QPushButton { text-align: center; outline: none;"
        " color: #E8FAFF; font-size: 22px; font-weight: 600;"
        " background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "   stop:0 rgba(24,64,88,235), stop:1 rgba(9,28,42,240));"
        " border: 1px solid rgba(79,233,255,56); border-radius: 6px; padding: 0px; }"
        "QPushButton:hover { border: 1px solid rgba(127,240,255,178); color: #FFFFFF; }"
        "QPushButton:pressed { background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "  stop:0 rgba(36,98,128,240), stop:1 rgba(12,40,58,240)); }"
        "QPushButton:disabled { color: #4E6E7C; border: 1px solid rgba(79,233,255,26); }");

    const QString funcStyle = QStringLiteral(
        "QPushButton { color: #CFEAF6; font-size: 20px;"
        " background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "   stop:0 rgba(18,50,70,242), stop:1 rgba(8,24,36,242));"
        " border: 1px solid rgba(79,233,255,71); border-radius: 6px; padding: 0px; }"
        "QPushButton:hover { border: 1px solid rgba(127,240,255,158); color: #FFFFFF; }"
        "QPushButton:pressed { background: rgba(24,64,88,242); }");

    const QString okStyle = QStringLiteral(
        "QPushButton { color: #04222E; font-size: 20px; font-weight: bold;"
        " background: qlineargradient(x1:0,y1:0,x2:0,y2:1, stop:0 #C8FAFF, stop:1 #4FD1E8);"
        " border: 1px solid #C8FAFF; border-radius: 6px; padding: 0px; }"
        "QPushButton:hover { border: 1px solid #EFFFFF; }"
        "QPushButton:pressed { background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "  stop:0 #8CF3FF, stop:1 #2AB5D2); }");

    for (int i = 0; i < button.count(); i++) {
        button[i]->setStyleSheet(keyStyle);
    }
    for (myPushButton *fb : {delBtn, methodBtn, buttonC3, buttonC4, buttonC6,
                             font_1, font_2, font_3, font_4, font_5, font_6, font_7}) {
        fb->setStyleSheet(funcStyle);
    }
    buttonC5->setStyleSheet(okStyle);

    /* 左右翻页：透明底，仅保留新绘制的青色箭头 */
    const QString arrowStyle = QStringLiteral(
        "QPushButton { background: transparent; border: none; padding: 0px; }"
        "QPushButton:hover { background: rgba(127,240,255,26);"
        "  border: 1px solid rgba(127,240,255,110); border-radius: 6px; }"
        "QPushButton:pressed { background: rgba(127,240,255,51);"
        "  border: 1px solid rgba(127,240,255,110); border-radius: 6px; }");
    listUp->setStyleSheet(arrowStyle);
    listDown->setStyleSheet(arrowStyle);

    //中文输入法不使能
    enableInputMethod();
    updateMethodIcon();
    currentPage = 0;
    pageCount = 0;
    findNothing = true;

    return;
}
/**
 * @brief myInputMethod::enableInputMethod
 * 输入法使能
 */
void myInputMethod::enableInputMethod()
{
    if (method == english) {
        pinyin->setEnabled(false);
        listUp->setEnabled(false);
        font_1->setEnabled(false);
        font_2->setEnabled(false);
        font_3->setEnabled(false);
        font_4->setEnabled(false);
        font_5->setEnabled(false);
        listDown->setEnabled(false);
        methodBtn->setEnabled(true);
    }
    else if (method == chinese){
        pinyin->setEnabled(true);
        methodBtn->setEnabled(true);
        font_1->setEnabled(true);
        font_2->setEnabled(true);
        font_3->setEnabled(true);
        font_4->setEnabled(true);
        font_5->setEnabled(true);
        listDown->setEnabled(true);
        listUp->setEnabled(true);
    }
}
/**
 * @brief myInputMethod::getDelayCodeInfoValue
 * @return
 * 加密提醒功能使能获取
 */
int myInputMethod::getDelayCodeInfoValue()
{
    if (enableDelayCodeInfo->getChecked())
    {
        return 1;
    }
    else {
        return 0;
    }
}

/**
 * @brief myInputMethod::displayAlphabet
 * 显示大写字母
 */
void myInputMethod::displayAlphabet(void)
{
    unsigned char *key;

    unsigned char qwertyUpper[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9', '0','Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', 'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', 'Z', 'X', 'C', 'V', 'B', 'N', 'M', '-'};
    key = qwertyUpper;


    for(int i=0; i < 37; i++)
    {
       button[i]->setText(QChar::fromLatin1(key[i]));
    }

    return;
}

/**
 * @brief myInputMethod::displayLowercase
 * 显示小写字母（与 displayAlphabet 对应）
 */
void myInputMethod::displayLowercase(void)
{
    unsigned char qwertyLower[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9', '0','q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', 'z', 'x', 'c', 'v', 'b', 'n', 'm', '-'};

    for(int i=0; i < 37; i++)
    {
       button[i]->setText(QChar::fromLatin1(qwertyLower[i]));
    }

    return;
}
/**
 * @brief myInputMethod::displayNumber
 * 显示字母
 */
void myInputMethod::displayNumber(void)
{
    unsigned short int number[] = {'[', ']', '{', '}', '#', '%', '^', '*', '|', '=', '_', '/', ':', ';', '(', ')', '+', '&', '@', '"', '.', ',', '?', '!', '\\', '%', '<', '>', '$',0x20ac,0x00B2,39,' ',' ',' ',' ',' '};

    for(int i=0; i < 37; i++)
    {
        if(number[i] != '&')
        {
            button[i]->setText(QChar(number[i]));
        }
        else
        {
            button[i]->setText(QString(QChar(number[i]))+QString(QChar(number[i])));
        }
    }

    return;
}
/**
 * @brief myInputMethod::displaySpecialChar
 * 显示特殊字符
 */
void myInputMethod::displaySpecialChar(void)
{
    unsigned char SpecialChar[] = {'[', ']', '{', '}', '#', '%', '^', '*', '+', '=', '_', '\\', '|', '~', '<', '>', '$', ' ', ' ', ' ', '.', ',', '?', '!', '\'', ' '};

    for(int i=0; i < 26; i++)
    {
        button[i]->setText(QChar::fromLatin1(SpecialChar[i]));
    }

    return;
}

/**
 * @brief myInputMethod::buttonC3Function
 * 字母与特殊字符的切换
 */
void myInputMethod::buttonC3Function(void)
{
    QString cur = buttonC3->text();
    if(cur == QString(".?123"))         // ABC → abc
    {
        displayLowercase();
        buttonC3->setText(QString("ABC"));
    }
    else if(cur == QString("ABC"))      // abc → .?123
    {
        pinyin->setEnabled(false);
        listUp->setEnabled(false);
        font_1->setEnabled(false);
        font_2->setEnabled(false);
        font_3->setEnabled(false);
        font_4->setEnabled(false);
        font_5->setEnabled(false);
        listDown->setEnabled(false);
        methodBtn->setEnabled(false);

        buttonC3->setText(QString("abc"));
        displayNumber();
    }
    else                                // .?123 → ABC（大写）
    {
        enableInputMethod();
        buttonC3->setText(QString(".?123"));
        displayAlphabet();
    }

    updateMethodIcon();
    return;
}
/**
 * @brief myInputMethod::buttonC4Function
 * 空格
 */
void myInputMethod::buttonC4Function(void)
{
    QString str;
    str = textLbe->text();
    str += " ";
    textLbe->setText(str);
}
/**
 * @brief myInputMethod::buttonC5Function
 * 确定按钮
 */
void myInputMethod::buttonC5Function(void)
{
    accept();
}
/**
 * @brief myInputMethod::buttonC6Function
 * 取消按钮
 */
void myInputMethod::buttonC6Function(void)
{
    reject();
}
/**
 * @brief myInputMethod::sendChar
 * @param indexOfCharToSend
 * 所按按钮上面的字符
 */
void myInputMethod::sendChar(int indexOfCharToSend)
{
    if(buttonC3->text() == QString(".?123"))
    {
        if (method == chinese) {
            if (indexOfCharToSend > 9) {
                if(kbType != KB_DC){
                    pinyin->insert(button[indexOfCharToSend]->text().toLower());
                    strPinyin = pinyin->text();
                    transPy(strPinyin);
                    textLbe->setText(strText+strPinyin);
                }else{
                    textLbe->insert(button[indexOfCharToSend]->text().toLower());
                    strText = textLbe->text();
                }
            }
            else {
                textLbe->insert(button[indexOfCharToSend]->text());
                strText = textLbe->text();
            }
        }
        else {
            textLbe->insert(button[indexOfCharToSend]->text());
            strText = textLbe->text();
        }
    }
    else {
         textLbe->insert(button[indexOfCharToSend]->text());
         strText = textLbe->text();
    }

    return;
}
/**
 * @brief myInputMethod::onDelBtnClicked
 * 删除输入
 * 当中文输入法启用时，拼音内有输入时，删除拼音，否则删除汉字
 */
void myInputMethod::onDelBtnClicked()
{
    if (strPinyin == "") {
        strText.remove(strText.length()-1,strText.length());
        textLbe->setText(strText);
    }
    else {
        strPinyin = pinyin->text();
        strPinyin.remove(strPinyin.length()-1,strPinyin.length());
        pinyin->setText(strPinyin);
        textLbe->setText(strText+strPinyin);
        transPy(strPinyin);
    }
}
/**
 * @brief myInputMethod::changeInputMethod
 * 输入法切换
 */
void myInputMethod::changeInputMethod()
{
    /* 三态循环：中文 → 英文大写 → 英文小写 → 中文 */
    if (method == chinese)
    {
        /* 中文 → 英文大写 */
        method = english;
        this->clear(true);
        textLbe->setText(strText+strPinyin);
        transPy(strPinyin);
        displayAlphabet();
        buttonC3->setText(QString(".?123"));
    }
    else if (buttonC3->text() == QString("ABC"))
    {
        /* 英文小写 → 中文 */
        method = chinese;
        strPinyin.clear();
        displayAlphabet();
        buttonC3->setText(QString(".?123"));
    }
    else
    {
        /* 英文大写 → 英文小写 */
        displayLowercase();
        buttonC3->setText(QString("ABC"));
    }
    enableInputMethod();
    updateMethodIcon();
}
/**
 * @brief myInputMethod::updateMethodIcon
 * 语言切换键图标随当前状态变化：中文=中，英文大写=A，英文小写=a
 */
void myInputMethod::updateMethodIcon()
{
    if (methodBtn == NULL) {
        return;
    }

    QString name;
    if (method == chinese) {
        name = QString("cn");
    }
    else if ((buttonC3 != NULL) && (buttonC3->text() == QString("ABC"))) {
        name = QString("lower");
    }
    else {
        name = QString("upper");
    }

    methodBtn->setIcon(QIcon(QString(":/res/png2/keyborad/switch_%1.png").arg(name)));
}
/**
 * @brief myInputMethod::pageUp
 * 汉字列表，上一页
 */
void myInputMethod::pageUp()
{
    currentPage--;
    if(currentPage > -1)
    {
        listDown->setEnabled(true);
        if(currentPage-- == 0)
            listUp->setDisabled(true);
        currentPage++;
        showPage(currentPage);
    }
    else
    {
        currentPage++;
        listUp->setDisabled(true);
    }
}
/**
 * @brief myInputMethod::pageDown
 * 汉字列表，下一页
 */
void myInputMethod::pageDown()
{
    currentPage++;
    if(currentPage < pageCount)
    {
         listUp->setEnabled(true);
         if(currentPage++ == pageCount-1)
            listDown->setDisabled(true);
         currentPage--;
         showPage(currentPage);
     }
    else
    {
        currentPage--;
        listDown->setDisabled(true);
     }
}
/**
 * @brief myInputMethod::chineseSelectFont
 * 选择汉字
 */
void myInputMethod::chineseSelectFont()
{
    QPushButton *btn = (QPushButton*)QObject::sender();
    strText += btn->text();
    textLbe->setText(strText);
    readyCharList.clear();
    this->clear(true);
}
/**
 * @brief myInputMethod::clear
 * @param clearInputString
 * 清除汉字列表
 */
void myInputMethod::clear(bool clearInputString)
{
    if(clearInputString) {
        pinyin->clear();
        strPinyin = pinyin->text();
    }
    font_1->setText("");
    font_2->setText("");
    font_3->setText("");
    font_4->setText("");
    font_5->setText("");
    font_6->setText("");
    font_7->setText("");

}
/**
 * @brief myInputMethod::transPy
 * @param pyInput
 * @return
 * 输入拼音，翻译成汉字
 */
QString myInputMethod::transPy(QString pyInput)
{
    int count = 0;
    QString py = pyInput;
    readyCharList.clear();

    for(unsigned int i = 0; i < sizeof(PY_IdxTable) / sizeof(PY_IdxTable[0]); i++)
    {
        if(py.compare(PY_IdxTable[i].PY) == 0)
        {
            findNothing = false;
            QString txt = PY_IdxTable[i].MB;

            if(txt.contains(","))
            {
                readyCharList = txt.split(",");
                count = readyCharList.count();
            }
            else
            {
                int c;
                count = strlen(PY_IdxTable[i].MB);
                for(c = 0; c < count;)
                {
                    char tt[4] = "";
                    tt[0] = PY_IdxTable[i].MB[c++];
                    tt[1] = PY_IdxTable[i].MB[c++];
                    tt[2] = PY_IdxTable[i].MB[c++];

                   readyCharList += tt;
                }
                count = readyCharList.count();
            }
        }
    }

    if(count%7 == 0)
    {
        pageCount = count/7;
    }
    else
    {
        pageCount = (count/7)+1;
    }


    if(findNothing)
    {
        this->clear(false);
        return NULL;
    }

    listUp->setEnabled(false);
    listDown->setEnabled(true);
    currentPage = 0;
    findNothing = true;
    showPage(currentPage);
    //currentPage = 0;
    return py;
}
/**
 * @brief myInputMethod::showPage
 * @param index
 * 汉字显示列表，每一页
 */
void myInputMethod::showPage(int index)
{
    int n =0;
    QString chinese[7];
    index *= 7;
    while((n < 7) && (readyCharList.count() > index))
    {
        chinese[n] = readyCharList[index];
        n++;
        index++;
    }

    font_1->setText(tr(chinese[0].toUtf8()));
    font_2->setText(tr(chinese[1].toUtf8()));
    font_3->setText(tr(chinese[2].toUtf8()));
    font_4->setText(tr(chinese[3].toUtf8()));
    font_5->setText(tr(chinese[4].toUtf8()));
    font_6->setText(tr(chinese[5].toUtf8()));
    font_7->setText(tr(chinese[6].toUtf8()));
}
