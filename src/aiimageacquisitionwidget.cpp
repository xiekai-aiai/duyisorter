/*
 * @Description: 图像采集配置卡片
 * @version:
 * @Author: xiekai
 * @Date: 2026-09-17 15:50:40
 */
#include "aiimageacquisitionwidget.h"
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include "mylanguage.h"
#include "mylabel.h"
#include "myinputpanel.h"
#include "configmgr.h"
#include "globalparams.h"
#include "unilog.h"

/* 中英文界面文案：简体/繁体中文用中文，其他语言用英文 */
static QString aiAcqText(const char* zh, const char* en)
{
    return ((struCnfg.nLang == LANG_CHS) || (struCnfg.nLang == LANG_CHT))
        ? QString::fromUtf8(zh) : QString::fromUtf8(en);
}

/* 采集图像 / 开启推理 互斥按钮：选中为亮青实底，未选中为暗底描边 */
static QString acqModeBtnStyle(bool active)
{
    if (active)
    {
        return QStringLiteral(
            "QPushButton { color:#03212C; font-size:15px; font-weight:bold;"
            "  background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
            "    stop:0 #9CF6FF, stop:1 #3FBBD4);"
            "  border:1px solid rgba(198,250,255,230); border-radius:8px; }"
            "QPushButton:pressed {"
            "  background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
            "    stop:0 #6FE2F2, stop:1 #2FA6BE); }");
    }

    return QStringLiteral(
        "QPushButton { color:#9FC6D8; font-size:15px;"
        "  background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "    stop:0 rgba(20,52,72,220), stop:1 rgba(9,28,40,230));"
        "  border:1px solid rgba(79,209,232,82); border-radius:8px; }"
        "QPushButton:hover { border-color:rgba(127,240,255,180); color:#EAFBFF; }"
        "QPushButton:pressed { background:rgba(20,70,96,230); }");
}

AiImageAcquisitionWidget::AiImageAcquisitionWidget(QWidget* parent) : QWidget(parent)
{
    // 标题栏默认不显示
    setWindowFlags(Qt::FramelessWindowHint);

    setObjectName("aiDevCard");
    setAttribute(Qt::WA_StyledBackground, true);
    setStyleSheet(
        "QWidget#aiDevCard {"
        "  border:1px solid rgba(79,209,232,56); border-radius:12px;"
        "  background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "    stop:0 rgba(17,46,64,190), stop:1 rgba(8,24,34,210));"
        "}");

    QVBoxLayout* root = new QVBoxLayout(this);
    root->setContentsMargins(16, 10, 16, 12);
    root->setSpacing(6);

    /* 标题 */
    QLabel* titleLab = new QLabel(myLan.image_acquisition, this);
    titleLab->setStyleSheet("font-size:18px; font-weight:600; color:#DFF4FF; background:transparent;");
    root->addWidget(titleLab);

    /* 内容行：采集图像 / 开启推理（互斥） + 采集张数 */
    QHBoxLayout* rowLay = new QHBoxLayout;
    rowLay->setContentsMargins(0, 0, 0, 0);
    rowLay->setSpacing(10);

    collectImgBtn = new myPushButton(aiAcqText("采集图像", "CAPTURE IMG"), QIcon(), true, true, this);
    collectImgBtn->setFixedSize(128, 40);

    inferBtn = new myPushButton(aiAcqText("开启推理", "INFERENCE"), QIcon(), true, true, this);
    inferBtn->setFixedSize(128, 40);

    myLabel* picNumLbl = new myLabel(aiAcqText("图片采集数量", "IMAGE COUNT"), this);
    picNumLbl->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    QFont picNumFont = picNumLbl->font();
    picNumFont.setPixelSize(15);
    picNumLbl->setFont(picNumFont);

    acqPicNumLineEdt = new myLineEdit(this);
    acqPicNumLineEdt->setReadOnly(true);
    acqPicNumLineEdt->setAlignment(Qt::AlignCenter);
    acqPicNumLineEdt->setFixedSize(96, 40);
    acqPicNumLineEdt->setText(QString::number(ConfigMgr::Instance().GetCollPicNum()));

    rowLay->addWidget(collectImgBtn);
    rowLay->addWidget(inferBtn);
    rowLay->addSpacing(14);
    rowLay->addWidget(picNumLbl, 0, Qt::AlignVCenter);
    rowLay->addWidget(acqPicNumLineEdt);
    rowLay->addStretch();
    root->addLayout(rowLay);

    connect(collectImgBtn, SIGNAL(pressed()), this, SLOT(onModeBtnClicked()));
    connect(inferBtn, SIGNAL(pressed()), this, SLOT(onModeBtnClicked()));
    connect(acqPicNumLineEdt, SIGNAL(pressed()), this, SLOT(onAcqPicNumLineEdtClicked()));

    /* 采集图像与开启推理互斥：配置为采集使能即为采集图像模式 */
    m_bCollectMode = ConfigMgr::Instance().GetEnableAcquisition();
    applyMode(false);
}

void AiImageAcquisitionWidget::applyMode(bool bWriteCfg)
{
    collectImgBtn->setStyleSheet(acqModeBtnStyle(m_bCollectMode));
    inferBtn->setStyleSheet(acqModeBtnStyle(!m_bCollectMode));

    /* 开启推理时不采集图片，采集张数不可编辑 */
    acqPicNumLineEdt->setReadOnly(!m_bCollectMode);
    acqPicNumLineEdt->setPressEnabled(m_bCollectMode);
    if (m_bCollectMode)
    {
        acqPicNumLineEdt->setBasicStyle();
    }
    else
    {
        acqPicNumLineEdt->setStyleSheet(
            "QLineEdit { border:2px solid rgba(79,209,232,40); border-radius:15px;"
            "  color:#5F7F8F; background:rgba(9,26,38,140); }");
    }

    if (bWriteCfg)
    {
        ConfigMgr::Instance().SetEnableAcquisition(m_bCollectMode);
    }
}

void AiImageAcquisitionWidget::onModeBtnClicked()
{
    m_bCollectMode = (sender() == collectImgBtn);
    applyMode(true);

    LOG_INFO_STM("ai acq mode changed, collect image:" << m_bCollectMode);
}

void AiImageAcquisitionWidget::onRefresh()
{
    // 读取配置赋值
    quint16 pic_num = ConfigMgr::Instance().GetCollPicNum();
    acqPicNumLineEdt->setText(QString::number(pic_num));

    m_bCollectMode = ConfigMgr::Instance().GetEnableAcquisition();
    applyMode(false);

    LOG_INFO_STM("ai acquisition num:" << pic_num << ", collect mode:" << m_bCollectMode);
}

void AiImageAcquisitionWidget::onAcqPicNumLineEdtClicked()
{
    /* 开启推理模式下不采集图片，禁止修改张数 */
    if (!m_bCollectMode)
    {
        return;
    }

    myInputPanel inputDlg(intType, 0, 65535, ConfigMgr::Instance().GetCollPicNum());
    int ret = inputDlg.exec();
    if (ret == QDialog::Accepted)
    {
        quint16 pic_num = inputDlg.getValue();
        acqPicNumLineEdt->setText(QString::number(pic_num));
    }
}

void AiImageAcquisitionWidget::onSave()
{
    // 保存配置
    ConfigMgr::Instance().SetEnableAcquisition(m_bCollectMode);
    QString pic_num = acqPicNumLineEdt->text();
    auto ret = ConfigMgr::Instance().SetCollPicNum(pic_num.toUShort());
    LOG_INFO_STM("save ai acquistion num:" << pic_num.toStdString() << " to db:" << ret
        << ", collect image:" << m_bCollectMode);
}
