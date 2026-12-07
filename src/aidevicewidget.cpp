#include "aidevicewidget.h"
#include <QGridLayout>
#include <QDir>
#include <QDateTime>
#include <QMutexLocker>
#include <QStorageInfo>
#include <QTimer>
#include <QDialog>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QShowEvent>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QSettings>
#include "unilog.h"
#include "aihelper.h"
#include "sortertypes.h"
#include "mylanguage.h"
#include "globalparams.h"
#include "common/mywid.h"
#include "mypushbutton.h"
#include "mylistwidgetitem.h"
#include "aidiskinfowidget.h"
#include "aiimageacquisitionwidget.h"
#include "configmgr.h"
#include "globalflow.h"
#include "common/myinputpanel.h"
#include "common/mylcdnumber.h"

/**
 * 图像下载进度对话框：总进度 + 逐块 AI 板卡进度
 * 下载仍是多板并行，这里只做展示；逐板进度来自 SftpWorker 的文件数进度。
 */
class ImageDownloadDialog : public QDialog
{
public:
    explicit ImageDownloadDialog(QWidget* parent = nullptr) : QDialog(parent)
    {
        setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
        setWindowModality(Qt::WindowModal);
        setFixedSize(720, 348);

        setStyleSheet(
            "QDialog { background:#0c161c; }"
            "QLabel { color:#cfe3ea; font-family:'Microsoft YaHei'; }"
            "QProgressBar { background:#0a141a; border:1px solid #16303b; border-radius:5px; }"
            "QProgressBar::chunk { background:#22d3ee; border-radius:4px; }"
            "QPushButton { background:#0d1a21; border:1px solid #1e3a4a; border-radius:4px;"
            "              color:#cfe3ea; font-size:13px; font-family:'Microsoft YaHei'; }"
            "QPushButton:hover { border-color:#155e6b; color:#22d3ee; }");

        QVBoxLayout* root = new QVBoxLayout(this);
        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(0);

        // ── 标题栏 ──
        QWidget* head = new QWidget(this);
        head->setAttribute(Qt::WA_StyledBackground, true);
        head->setFixedHeight(44);
        head->setStyleSheet("background:#0d1a21;");
        QHBoxLayout* headLay = new QHBoxLayout(head);
        headLay->setContentsMargins(20, 0, 12, 0);
        QLabel* title = new QLabel(tr("图像下载"), head);
        title->setStyleSheet("font-size:15px; font-weight:600; color:#e6f6fa;");
        QPushButton* closeBtn = new QPushButton(QStringLiteral("×"), head);
        closeBtn->setFixedSize(24, 24);
        closeBtn->setStyleSheet(
            "QPushButton { border:none; background:transparent; color:#6b8794; font-size:16px; }"
            "QPushButton:hover { background:#16222c; color:#cfe3ea; }");
        connect(closeBtn, &QPushButton::clicked, this, &QDialog::hide);
        headLay->addWidget(title);
        headLay->addStretch();
        headLay->addWidget(closeBtn);
        root->addWidget(head);

        QFrame* headLine = new QFrame(this);
        headLine->setFrameShape(QFrame::HLine);
        headLine->setFixedHeight(1);
        headLine->setStyleSheet("background:#16303b; border:none;");
        root->addWidget(headLine);

        // ── 主体 ──
        QWidget* body = new QWidget(this);
        QVBoxLayout* bl = new QVBoxLayout(body);
        bl->setContentsMargins(24, 18, 24, 14);
        bl->setSpacing(0);

        QHBoxLayout* totalRow = new QHBoxLayout;
        QLabel* totalTitle = new QLabel(tr("总进度"), body);
        totalTitle->setStyleSheet("font-size:12px; color:#6b8794;");
        m_totalPct = new QLabel(QStringLiteral("0%"), body);
        m_totalPct->setStyleSheet("font-size:16px; font-weight:600; color:#22d3ee; font-family:Consolas;");
        totalRow->addWidget(totalTitle);
        totalRow->addStretch();
        totalRow->addWidget(m_totalPct);
        bl->addLayout(totalRow);

        m_totalBar = new QProgressBar(body);
        m_totalBar->setRange(0, 100);
        m_totalBar->setValue(0);
        m_totalBar->setTextVisible(false);
        m_totalBar->setFixedHeight(10);
        bl->addSpacing(8);
        bl->addWidget(m_totalBar);
        bl->addSpacing(16);

        for (int idx = 0; idx < AI_SFTP_DEV_NUM; ++idx)
        {
            BoardRow br;
            QWidget* row = new QWidget(body);
            QHBoxLayout* rl = new QHBoxLayout(row);
            rl->setContentsMargins(0, 0, 0, 0);
            rl->setSpacing(10);

            br.dot = new QLabel(row);
            br.dot->setFixedSize(10, 10);
            br.dot->setStyleSheet("background:#2c424e; border-radius:5px;");

            br.name = new QLabel(QString("AI 板卡 %1 · %2")
                                 .arg(idx + 1)
                                 .arg(ai_helper::GetAiIpByIndex(idx)), row);
            br.name->setFixedWidth(190);
            br.name->setStyleSheet("font-size:12px; color:#cfe3ea;");

            br.bar = new QProgressBar(row);
            br.bar->setRange(0, 100);
            br.bar->setValue(0);
            br.bar->setTextVisible(false);
            br.bar->setFixedHeight(6);

            br.right = new QLabel(tr("等待中"), row);
            br.right->setFixedWidth(90);
            br.right->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            br.right->setStyleSheet("font-size:11px; color:#6b8794;");

            rl->addWidget(br.dot);
            rl->addWidget(br.name);
            rl->addWidget(br.bar, 1);
            rl->addWidget(br.right);
            bl->addWidget(row);
            bl->addSpacing(10);
            m_rows.append(br);
        }

        m_result = new QLabel(body);
        m_result->setVisible(false);
        m_result->setStyleSheet("font-size:12px; font-weight:600;");
        bl->addWidget(m_result);
        root->addWidget(body);

        QFrame* footLine = new QFrame(this);
        footLine->setFrameShape(QFrame::HLine);
        footLine->setFixedHeight(1);
        footLine->setStyleSheet("background:#16303b; border:none;");
        root->addWidget(footLine);

        // ── 底部 ──
        QWidget* foot = new QWidget(this);
        foot->setAttribute(Qt::WA_StyledBackground, true);
        QHBoxLayout* fl = new QHBoxLayout(foot);
        fl->setContentsMargins(24, 12, 24, 14);
        m_hint = new QLabel(tr("正在从 AI 板卡下载图像…"), foot);
        m_hint->setStyleSheet("font-size:11px; color:#3f5a66;");
        QPushButton* okBtn = new QPushButton(tr("关闭"), foot);
        okBtn->setFixedSize(100, 34);
        connect(okBtn, &QPushButton::clicked, this, &QDialog::hide);
        fl->addWidget(m_hint);
        fl->addStretch();
        fl->addWidget(okBtn);
        root->addWidget(foot);
    }

    void reset()
    {
        m_totalBar->setValue(0);
        m_totalPct->setText(QStringLiteral("0%"));
        for (int i = 0; i < m_rows.size(); ++i)
        {
            BoardRow& br = m_rows[i];
            br.bar->setValue(0);
            br.bar->setStyleSheet(QString());
            br.dot->setStyleSheet("background:#2c424e; border-radius:5px;");
            br.right->setText(tr("等待中"));
            br.right->setStyleSheet("font-size:11px; color:#6b8794;");
        }
        m_result->hide();
        m_hint->setText(tr("正在从 AI 板卡下载图像…"));
    }

    void setOverall(int value)
    {
        value = qBound(0, value, 100);
        m_totalBar->setValue(value);
        m_totalPct->setText(QString::number(value) + "%");
    }

    void setBoardProgress(int idx, int current, int total)
    {
        if (idx < 0 || idx >= m_rows.size())
        {
            return;
        }
        BoardRow& br = m_rows[idx];
        const int pct = (total > 0) ? (current * 100 / total) : 0;
        br.bar->setValue(pct);
        br.dot->setStyleSheet("background:#22d3ee; border-radius:5px;");
        br.right->setText((total > 0)
            ? tr("%1/%2 张").arg(current).arg(total)
            : tr("等待中"));
        br.right->setStyleSheet("font-size:11px; color:#6b8794;");
    }

    void setBoardFinished(int idx, bool success)
    {
        if (idx < 0 || idx >= m_rows.size())
        {
            return;
        }
        BoardRow& br = m_rows[idx];
        br.bar->setValue(100);
        br.bar->setStyleSheet(success
            ? "QProgressBar::chunk { background:#34d399; border-radius:4px; }"
            : "QProgressBar::chunk { background:#f87171; border-radius:4px; }");
        br.dot->setStyleSheet(success
            ? "background:#34d399; border-radius:5px;"
            : "background:#f87171; border-radius:5px;");
        br.right->setText(success ? tr("完成") : tr("失败"));
        br.right->setStyleSheet(success
            ? "font-size:11px; color:#34d399;"
            : "font-size:11px; color:#f87171;");
    }

    void showResult(bool allSuccess)
    {
        setOverall(100);
        m_result->setText(allSuccess ? tr("Download Finished!") : tr("Download Failed!"));
        m_result->setStyleSheet(allSuccess
            ? "font-size:12px; font-weight:600; color:#34d399;"
            : "font-size:12px; font-weight:600; color:#f87171;");
        m_result->setVisible(true);
        m_hint->setText(tr("对话框将在 3 秒后自动关闭"));
    }

private:
    struct BoardRow
    {
        QLabel* dot{ nullptr };
        QLabel* name{ nullptr };
        QProgressBar* bar{ nullptr };
        QLabel* right{ nullptr };
    };

    QProgressBar* m_totalBar{ nullptr };
    QLabel* m_totalPct{ nullptr };
    QLabel* m_result{ nullptr };
    QLabel* m_hint{ nullptr };
    QVector<BoardRow> m_rows;
};


/* 中英文界面文案：简体/繁体中文用中文，其他语言用英文 */
static QString aiDevText(const char* zh, const char* en)
{
    return ((struCnfg.nLang == LANG_CHS) || (struCnfg.nLang == LANG_CHT))
        ? QString::fromUtf8(zh) : QString::fromUtf8(en);
}

/* 页头在线状态胶囊：全部在线为绿色，否则橙色 */
static QString chipStyle(bool allOnline)
{
    if (allOnline)
    {
        return QStringLiteral(
            "QLabel { font-size:12px; color:#8BF3D6; border:1px solid rgba(139,243,214,115);"
            " background:rgba(139,243,214,26); border-radius:14px; padding:4px 12px; }");
    }

    return QStringLiteral(
        "QLabel { font-size:12px; color:#FFC46B; border:1px solid rgba(255,196,107,102);"
        " background:rgba(255,196,107,26); border-radius:14px; padding:4px 12px; }");
}

/*!
 * \brief 构建单页布局：页头 + 图像采集卡片 + AI 板卡磁盘空间卡片 + 底部按钮
 */
void AiDeviceWidget::createPage()
{
    QVBoxLayout* root = new QVBoxLayout(this);
    root->setContentsMargins(20, 4, 20, 14);
    root->setSpacing(12);

    /* ---------- 页头 ---------- */
    QHBoxLayout* headLay = new QHBoxLayout;
    headLay->setContentsMargins(4, 0, 4, 0);
    headLay->setSpacing(12);

    QLabel* titleLab = new QLabel(aiDevText("深度学习设备", "DEEP LEARNING DEVICE"), this);
    titleLab->setStyleSheet("font-size:22px; font-weight:600; color:#EAFBFF;"
                            " letter-spacing:1px; background:transparent;");

    m_onlineLab = new QLabel(aiDevText("AI 板卡在线 -- / --", "AI BOARD ONLINE -- / --"), this);
    m_onlineLab->setFixedHeight(28);
    m_onlineLab->setStyleSheet(chipStyle(true));

    headLay->addWidget(titleLab);
    headLay->addStretch();
    headLay->addWidget(m_onlineLab, 0, Qt::AlignVCenter);
    root->addLayout(headLay);

    /* ---------- 图像采集卡片 ---------- */
    m_acqCard = new AiImageAcquisitionWidget(this);
    m_acqCard->setFixedHeight(96);
    root->addWidget(m_acqCard);

    /* ---------- 深度学习配置卡片（参数由系统设置页迁入） ---------- */
    createCfgCard();
    root->addWidget(m_cfgCard);

    /* ---------- AI 板卡磁盘空间卡片（表格，可翻页） ---------- */
    m_diskCard = new AiDiskInfoWidget(this);
    root->addWidget(m_diskCard, 1);

    /* ---------- 底部按钮：应用 / 图像下载 / 返回 ---------- */
    applyBtn = new myPushButton(myLan.apply, QIcon(""), true, true, this);
    applyBtn->setFont(g_Config::getInstance()->getFont(DEFAULT_FONT_SIZE));
    applyBtn->setFixedSize(178, 46);

    downBtn = new myPushButton(myLan.download_image, QIcon(""), true, true, this);
    downBtn->setFont(g_Config::getInstance()->getFont(DEFAULT_FONT_SIZE));
    downBtn->setFixedSize(222, 46);

    backBtn = new myPushButton(myLan.back, QIcon(""), true, true, this);
    backBtn->setFont(g_Config::getInstance()->getFont(DEFAULT_FONT_SIZE));
    backBtn->setFixedSize(178, 46);

    QHBoxLayout* btnLay = new QHBoxLayout;
    btnLay->setContentsMargins(0, 0, 0, 0);
    btnLay->setSpacing(0);
    btnLay->addWidget(applyBtn);
    btnLay->addStretch();
    btnLay->addWidget(downBtn);
    btnLay->addStretch();
    btnLay->addWidget(backBtn);
    root->addLayout(btnLay);
}

/*!
 * \brief 深度学习配置卡片：采集/推理/图像/视频/复选高度
 *        参数编辑功能由系统设置“深度学习设置”面板迁入，底部“应用”统一落库并下发
 */
void AiDeviceWidget::createCfgCard()
{
    m_cfgCard = new QWidget(this);
    m_cfgCard->setObjectName("aiCfgCard");
    m_cfgCard->setAttribute(Qt::WA_StyledBackground, true);
    m_cfgCard->setFixedHeight(140);
    m_cfgCard->setStyleSheet(
        "QWidget#aiCfgCard {"
        "  border:1px solid rgba(79,209,232,56); border-radius:12px;"
        "  background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "    stop:0 rgba(17,46,64,190), stop:1 rgba(8,24,34,210));"
        "}");

    QVBoxLayout* root = new QVBoxLayout(m_cfgCard);
    root->setContentsMargins(16, 10, 16, 12);
    root->setSpacing(8);

    /* 标题 + 提示 */
    QHBoxLayout* headLay = new QHBoxLayout;
    headLay->setContentsMargins(0, 0, 0, 0);
    headLay->setSpacing(8);

    QLabel* titleLab = new QLabel(aiDevText("深度学习配置", "DEEP LEARNING CONFIG"), m_cfgCard);
    titleLab->setStyleSheet("font-size:18px; font-weight:600; color:#DFF4FF; background:transparent;");

    QLabel* tipLab = new QLabel(aiDevText("修改后点击底部“应用”下发",
                                          "TAKE EFFECT AFTER APPLY"), m_cfgCard);
    tipLab->setStyleSheet("font-size:12px; color:#6B8794; background:transparent;");

    headLay->addWidget(titleLab);
    headLay->addStretch();
    headLay->addWidget(tipLab, 0, Qt::AlignVCenter);
    root->addLayout(headLay);

    /* 参数区：每个参数一行（左文字、右数值框），3 列 + 2 列 */
    QGridLayout* grid = new QGridLayout;
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(26);
    grid->setVerticalSpacing(10);

    const QString cfgNames[4] = {
        myLan.acquisition_height,                                       // 采集高度
        aiDevText("智能采集图片高度", "SMART CAPTURE H"),               // 原“图片高度”
        aiDevText("视频预览高度", "VIDEO PREVIEW H"),                   // 原“视频高度”
        myLan.ai_slider_h                                               // 复选高度
    };

    for (int i = 0; i < 4; i++)
    {
        const int row = i / 3;
        const int col = i % 3;

        QWidget* field = new QWidget(m_cfgCard);

        QHBoxLayout* fieldLay = new QHBoxLayout(field);
        fieldLay->setContentsMargins(0, 0, 0, 0);
        fieldLay->setSpacing(10);

        QLabel* lab = new QLabel(cfgNames[i], field);
        lab->setFixedWidth(112);
        lab->setStyleSheet("font-size:13px; color:#9CC9DD; background:transparent;");

        m_cfgBox[i] = new myValueBox(field);
        m_cfgBox[i]->setFixedHeight(34);

        fieldLay->addWidget(lab, 0, Qt::AlignVCenter);
        fieldLay->addWidget(m_cfgBox[i], 1);

        grid->addWidget(field, row, col);

        //! 点击数值框弹输入面板（与系统设置页一致：0~65535，复选高度受采集高度限制）
        connect(m_cfgBox[i], &myValueBox::pressed, this, [this, i]() {
            myInputPanel inputDlg(intType, 0, 65535, m_cfgBox[i]->value());
            if (inputDlg.exec() != QDialog::Accepted)
            {
                return;
            }

            int value = static_cast<int>(inputDlg.getValue());
            if (i == 3)
            {
                //! 复选高度不得大于采集高度的一半
                int sld_h = m_cfgBox[0]->value() / 2;
                value = (value > sld_h) ? sld_h : value;
            }

            m_cfgBox[i]->display(value);
            LOG_INFO_STM("ai cfg changed, index:" << i << " value:" << value);
        });
    }

    /* AI 板卡类型：x5 / qw（切换按钮，保存到 DuySorter.conf [AIDevice] AI_DEVICE_TYPE） */
    QWidget* boardField = new QWidget(m_cfgCard);

    QHBoxLayout* boardLay = new QHBoxLayout(boardField);
    boardLay->setContentsMargins(0, 0, 0, 0);
    boardLay->setSpacing(10);

    QLabel* boardLab = new QLabel(aiDevText("AI 板卡类型", "BOARD TYPE"), boardField);
    boardLab->setFixedWidth(112);
    boardLab->setStyleSheet("font-size:13px; color:#9CC9DD; background:transparent;");

    boardLay->addWidget(boardLab, 0, Qt::AlignVCenter);

    //! 与“一次/二次”相同的科技风切换按钮，固定尺寸保证底边描边完整显示
    for (int i = 0; i < 2; i++)
    {
        m_boardTypeBtn[i] = new QPushButton((i == 0) ? "X5" : "QW", boardField);
        m_boardTypeBtn[i]->setFixedSize(86, 32);
        m_boardTypeBtn[i]->setCursor(Qt::PointingHandCursor);
        connect(m_boardTypeBtn[i], &QPushButton::clicked, this, [this, i]() {
            setBoardType(i);
        });
        boardLay->addWidget(m_boardTypeBtn[i], 0, Qt::AlignVCenter);
    }

    boardLay->addStretch();

    grid->addWidget(boardField, 1, 1);

    root->addLayout(grid);
    root->addStretch();
}

/*!
 * \brief 刷新 X5/QW 切换按钮样式（选中/未选中）
 */
void AiDeviceWidget::setBoardType(int idx)
{
    m_boardTypeIdx = (idx == 1) ? 1 : 0;

    for (int i = 0; i < 2; i++)
    {
        const bool selected = (m_boardTypeIdx == i);
        m_boardTypeBtn[i]->setStyleSheet(QString(
            "QPushButton {"
            "  border-width: 6px 12px 6px 12px; border-style: solid; border-color: transparent;"
            "  border-image: url(%1) 6 12 6 12 stretch stretch;"
            "  color: %2; font-size: 13px; padding: 0px;"
            "}"
            "QPushButton:hover {"
            "  border-image: url(:/res/png2/button/btn_pressed.png) 6 12 6 12 stretch stretch;"
            "  color: #FFFFFF;"
            "}")
            .arg(selected ? QStringLiteral(":/res/png2/sidelist/btn_line_active.png")
                          : QStringLiteral(":/res/png2/sidelist/btn_line_normal.png"),
                 selected ? QStringLiteral("#FFFFFF") : QStringLiteral("#B8D8E4")));
    }
}

/*!
 * \brief 从本地配置读取深度学习参数，回填到配置卡片
 */
void AiDeviceWidget::loadAiCfg()
{
    if (m_cfgBox[0] == nullptr)
    {
        return;
    }

    AiCfgInfo ai_cfg_info = ConfigMgr::Instance().GetAiCfgInfo();
    m_cfgBox[0]->display(ai_cfg_info.collect_height_);      // 采集高度
    m_cfgBox[1]->display(ai_cfg_info.img_view_height_);     // 智能采集图片高度
    m_cfgBox[2]->display(ai_cfg_info.video_view_height_);   // 视频预览高度
    m_cfgBox[3]->display(ai_cfg_info.sliding_step_);        // 复选高度

    // AI 板卡类型：0=x5，1=qw
    setBoardType((g_strAiBoardType == AI_BOARD_TYPE_QW) ? 1 : 0);
}

AiDeviceWidget::AiDeviceWidget(QWidget* parent) : QWidget(parent)
{
    // 标题栏默认不显示
    setWindowFlags(Qt::FramelessWindowHint);

    setGeometry(0, 0, LCD_WIDTH - 20, LCD_HEIGHT - 60);
    setFixedSize(LCD_WIDTH - 20, LCD_HEIGHT - 60);
    this->setAutoFillBackground(true);

    QPalette palette;
    QPixmap pixmap(":/res/png/back_deep_clear.png");
    pixmap = pixmap.scaled(this->size());
    palette.setBrush(backgroundRole(), QBrush(pixmap));
    this->setPalette(palette);


    /* 单页结构：页头 + 图像采集卡片 + AI 板卡磁盘空间卡片 + 底部按钮 */
    createPage();

    /* 图像采集配置读本地配置，不需要等待网络 */
    if (m_acqCard)
    {
        m_acqCard->onRefresh();
    }

    /* 深度学习参数同样读本地配置，避免首帧显示 0 */
    loadAiCfg();

    // note: 图像采集下载，目前只下载通道1的前后视
    for (int idx = 0; idx < AI_SFTP_DEV_NUM; idx++)
    {
        QThread* th = new QThread(this);
        SftpWorker* worker = new SftpWorker(ai_helper::GetAiIpByIndex(idx), AI_DEV_USER, AI_DEV_PWD);
        worker->moveToThread(th);

        // 下载完成
        connect(worker, &SftpWorker::allDownloadCompleted,
            this,
            [this, idx](bool success) {
                onDownloadFinished(idx, success);
            }
        );

        // 下载进度
        connect(worker, &SftpWorker::progressChanged,
            this,
            [this, idx](int current, int total) {
                onProgressChanged(idx, current, total);
            }
        );

        // 线程结束
        connect(th, &QThread::finished,
            worker,
            &QObject::deleteLater);

        th->start();

        sftpThreads.append(th);
        sftpWorkers.append(worker);
    }

    progressDlg = new ImageDownloadDialog(this);
    progressDlg->hide();

    LOG_INFO_STM("ai device page created");

    connect(applyBtn, SIGNAL(pressed()), this, SLOT(onApplyBtnPressed()));
    connect(downBtn, SIGNAL(pressed()), this, SLOT(onDownBtnPressed()));
    connect(backBtn, SIGNAL(pressed()), this, SLOT(onBackBtnPressed()));
    connect(m_diskCard, SIGNAL(diskInfoChanged(int, int)), this, SLOT(onDiskInfoChanged(int, int)));
}


AiDeviceWidget::~AiDeviceWidget()
{
    destroySftp();
}

void AiDeviceWidget::destroySftp()
{
    for (int idx = 0; idx < sftpThreads.size(); idx++)
    {
        if (sftpThreads[idx])
        {
            continue;
        }

        if (sftpThreads[idx]->isRunning())
        {
            sftpThreads[idx]->quit();
            sftpThreads[idx]->wait();
        }

        sftpThreads[idx] = nullptr;
        sftpWorkers[idx] = nullptr;
    }
    sftpThreads.clear();
    sftpWorkers.clear();
}

void AiDeviceWidget::onRefresh()
{
    loadAiCfg();

    if (m_acqCard)
    {
        m_acqCard->onRefresh();
    }

    if (m_diskCard)
    {
        m_diskCard->onRefresh();
    }
}

void AiDeviceWidget::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);

    /* 磁盘空间需逐台同步查询，等页面先绘制一帧再刷新，避免切页时白屏 */
    QTimer::singleShot(120, this, [this]() { onRefresh(); });
}

void AiDeviceWidget::onDiskInfoChanged(int online, int total)
{
    if (m_onlineLab == nullptr)
    {
        return;
    }

    m_onlineLab->setText(aiDevText("AI 板卡在线 %1 / %2", "AI BOARD ONLINE %1 / %2")
        .arg(online).arg(total));
    m_onlineLab->setStyleSheet(chipStyle(total > 0 && online == total));
}

void AiDeviceWidget::onApplyBtnPressed()
{
    /* 深度学习参数（采集/智能采集图片/视频预览/复选高度 + 板卡类型）落库并下发 */
    if (m_cfgBox[0] != nullptr)
    {
        AiCfgInfo cfg_info = ConfigMgr::Instance().GetAiCfgInfo();
        cfg_info.collect_height_ = m_cfgBox[0]->value();
        //! 推理高度已从界面移除，沿用配置中原有值
        cfg_info.img_view_height_ = m_cfgBox[1]->value();
        cfg_info.video_view_height_ = m_cfgBox[2]->value();
        cfg_info.sliding_step_ = m_cfgBox[3]->value();
        ConfigMgr::Instance().SetAiCfgInfo(cfg_info);

        //! AI 板卡类型：保存到 DuySorter.conf 的 [AIDevice] 段（0=x5，1=qw）
        const QString board_type = (m_boardTypeIdx == 1)
                                   ? AI_BOARD_TYPE_QW : AI_BOARD_TYPE_X5;
        if (board_type != g_strAiBoardType)
        {
            g_strAiBoardType = board_type;

            QSettings setting(CNF_MY, QSettings::IniFormat);
            setting.beginGroup("AIDevice");
            setting.setValue("AI_DEVICE_TYPE", board_type);
            setting.endGroup();
            setting.sync();

            LOG_INFO_STM("ai board type changed to:" << board_type.toStdString());
        }

        QStringList failed_devices = myFlow.initUdpImagPara();
        LOG_INFO_STM("ai cfg applied, collect h:" << cfg_info.collect_height_
            << ", pic h:" << cfg_info.img_view_height_
            << ", video h:" << cfg_info.video_view_height_
            << ", sliding step:" << cfg_info.sliding_step_
            << ", board type:" << g_strAiBoardType.toStdString()
            << ", failed dev num:" << failed_devices.size());
    }

    /* 图像采集配置落库，同时刷新一次磁盘空间 */
    if (m_acqCard)
    {
        m_acqCard->onSave();
    }

    if (m_diskCard)
    {
        m_diskCard->onRefresh();
    }
}

void AiDeviceWidget::onBackBtnPressed()
{
    emit backToHomePageSig();
}

void AiDeviceWidget::onDownloadFinished(int idx, bool success)
{
    if (idx < 0 || idx >= AI_SFTP_DEV_NUM)
    {
        LOG_ERROR_STM("progress idx error:" << idx);
        return;
    }

    QMutexLocker locker(&mutex);
    downProgressArr[idx].finished_ = true;
    downProgressArr[idx].success_ = success;

    progressDlg->setBoardFinished(idx, success);

    bool all_finished = true;
    bool all_success = true;
    for (int idx = 0; idx < AI_SFTP_DEV_NUM; idx++)
    {
        if (!downProgressArr[idx].finished_)
        {
            all_finished = false;
            break;
        }

        all_success = all_success && downProgressArr[idx].success_;
    }

    LOG_INFO_STM("idx :" << idx << ", success:" << success << ", all finished:" << all_finished << ", all success:" << all_success);

    if (all_finished)
    {
        progressDlg->showResult(all_success);

        QTimer::singleShot(3000, progressDlg, [this]() {
            progressDlg->hide();
            });

        // 下载按钮可用
        downBtn->setEnabled(true);
    }

}

void AiDeviceWidget::onProgressChanged(int idx, int current, int total)
{
    if (idx < 0 || idx >= AI_SFTP_DEV_NUM)
    {
        LOG_ERROR_STM("progress idx error:" << idx << ", current:" << current << ", total:" << total);
        return;
    }

    LOG_TRACE_STM("idx:" << idx << ", current:" << current << ", total:" << total);

    int all_total = 0;
    int all_current = 0;

    QMutexLocker locker(&mutex);
    downProgressArr[idx].current_num_ = current;
    downProgressArr[idx].total_num_ = total;
    for (int i = 0; i < AI_SFTP_DEV_NUM; i++)
    {
        all_total += downProgressArr[i].total_num_;
        all_current += downProgressArr[i].current_num_;
    }

    int value = (all_total == 0) ? (100) : (all_current * 100 / all_total);
    progressDlg->setBoardProgress(idx, current, total);
    progressDlg->setOverall(value);
}

void AiDeviceWidget::onDownBtnPressed()
{
    QString img_dir = ai_helper::GetAcqImgRootPath();
    QStorageInfo storage(img_dir);
    if (storage.isValid() && storage.isReady())
    {
        qint64 total = storage.bytesTotal() / SPACEMB;
        qint64 available = storage.bytesAvailable() / SPACEMB;
        qint64 free = storage.bytesFree() / SPACEMB;
        LOG_INFO_STM("path:" << img_dir.toStdString() << " total:" << total
            << " MB, availabel:" << available << " MB, free:" << free << " MB");
        if (free < MIN_DOWN_SPACITY)
        {
            LOG_ERROR_STM("path:" << img_dir.toStdString() << " spacity[" << free << "] MB < " << MIN_DOWN_SPACITY << " MB");
            QMessageBox::warning(this, myLan.app_warn, myLan.disk_space_insufficent);
            return;
        }
    }

    // 下载操作
    for (int idx = 0; idx < AI_SFTP_DEV_NUM; idx++)
    {
        downProgressArr[idx].idx_ = idx;
        downProgressArr[idx].current_num_ = 0;
        downProgressArr[idx].total_num_ = 0;
        downProgressArr[idx].finished_ = false;
    }

    LOG_INFO_STM("onDownBtnPressed start download image...");

    progressDlg->reset();
    progressDlg->setOverall(0);
    progressDlg->show();   // 调试时屏蔽下载进度弹窗，后台下载仍进行
    progressDlg->raise();
    QString downDir = QDateTime::currentDateTime().toString("yyyyMMddhhmmss");
    QString downPath = img_dir + "/" + downDir;
    if (!QDir().mkpath(downPath))
    {
        LOG_ERROR_STM("mkdir downPath:" << downPath.toStdString() << " failed!");
    }

    for (int idx = 0; idx < sftpWorkers.size(); idx++)
    {
        QMetaObject::invokeMethod(
            sftpWorkers[idx],
            "onDownloadRemoteDir",
            Qt::QueuedConnection,
            Q_ARG(QString, AI_DEV_IMG_ACQ_PATH),
            Q_ARG(QString, downPath));
    }

    // 下载按钮先不可用
    downBtn->setEnabled(false);
}
