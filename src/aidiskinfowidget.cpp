/*
 * @Description: AI板卡磁盘空间卡片（表格 + 翻页）
 * @version:
 * @Author: xiekai
 * @Date: 2026-09-10 18:19:48
 */
#include "aidiskinfowidget.h"
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QResizeEvent>
#include <QVBoxLayout>
#include "aihelper.h"
#include "cmdworker.h"
#include "cmdudpmanager.h"
#include "globalparams.h"
#include "mylanguage.h"
#include "sortertypes.h"
#include "unilog.h"

/* 每页显示的板卡行数（上限，实际按卡片高度自适应） */
#define AI_DISK_ROWS_PER_PAGE   6
/* 剩余空间不足阈值（M） */
#define AI_DISK_LOW_SPACE       1024
/* 表格行高 */
#define AI_DISK_ROW_HEIGHT      42

/* 中英文界面文案：简体/繁体中文用中文，其他语言用英文 */
static QString aiDiskText(const char* zh, const char* en)
{
    return ((struCnfg.nLang == LANG_CHS) || (struCnfg.nLang == LANG_CHT))
        ? QString::fromUtf8(zh) : QString::fromUtf8(en);
}

/* 状态胶囊配色：ok=正常，warn=空间不足，bad=通信失败 */
static QString statusStyle(bool ok, bool warn)
{
    QString color = ok ? "#8BF3D6" : (warn ? "#FFC46B" : "#FF6B6B");
    QString border = ok ? "rgba(139,243,214,80)" : (warn ? "rgba(255,196,107,90)" : "rgba(255,107,107,90)");
    QString bg = ok ? "rgba(139,243,214,20)" : (warn ? "rgba(255,196,107,20)" : "rgba(255,107,107,20)");

    return QString("QLabel { color:%1; border:1px solid %2; background:%3;"
                   " border-radius:13px; font-size:12px; }").arg(color, border, bg);
}

AiDiskInfoWidget::AiDiskInfoWidget(QWidget* parent) : QWidget(parent)
{
    setWindowFlags(Qt::FramelessWindowHint);
    createPage();
}

void AiDiskInfoWidget::createPage()
{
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
    root->setSpacing(8);

    /* ---------- 标题行：标题 + 翻页 ---------- */
    QHBoxLayout* titleLay = new QHBoxLayout;
    titleLay->setContentsMargins(0, 0, 0, 0);
    titleLay->setSpacing(10);

    QLabel* titleLab = new QLabel(aiDiskText("AI 板卡磁盘空间", "AI Board Disk Space"), this);
    titleLab->setStyleSheet("font-size:18px; font-weight:600; color:#DFF4FF; background:transparent;");

    titleLay->addWidget(titleLab);
    titleLay->addStretch();

    const QString pagerBtnStyle = QStringLiteral(
        "QPushButton { border:1px solid rgba(79,209,232,82); border-radius:6px;"
        "  background:rgba(10,28,42,220); color:#9FC6D8; font-size:15px; padding:0; }"
        "QPushButton:hover { border-color:rgba(127,240,255,180); color:#EAFBFF; }"
        "QPushButton:pressed { background:rgba(20,70,96,230); }"
        "QPushButton:disabled { border-color:rgba(79,209,232,36); color:#3E5A68;"
        "  background:rgba(10,28,42,110); }");

    m_prevBtn = new QPushButton(QStringLiteral("‹"), this);
    m_prevBtn->setFixedSize(30, 26);
    m_prevBtn->setStyleSheet(pagerBtnStyle);
    m_prevBtn->setFocusPolicy(Qt::NoFocus);

    m_pageLab = new QLabel(QStringLiteral("1 / 1"), this);
    m_pageLab->setFixedWidth(64);
    m_pageLab->setAlignment(Qt::AlignCenter);
    m_pageLab->setStyleSheet("font-family:Consolas; font-size:12px; color:#9FC6D8; background:transparent;");

    m_nextBtn = new QPushButton(QStringLiteral("›"), this);
    m_nextBtn->setFixedSize(30, 26);
    m_nextBtn->setStyleSheet(pagerBtnStyle);
    m_nextBtn->setFocusPolicy(Qt::NoFocus);

    titleLay->addWidget(m_prevBtn);
    titleLay->addWidget(m_pageLab);
    titleLay->addWidget(m_nextBtn);
    root->addLayout(titleLay);

    /* ---------- 表格 ---------- */
    QGridLayout* grid = new QGridLayout;
    grid->setContentsMargins(0, 2, 0, 0);
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(0);
    grid->setColumnMinimumWidth(0, 56);
    grid->setColumnStretch(1, 105);
    grid->setColumnStretch(2, 115);
    grid->setColumnStretch(3, 90);
    grid->setColumnMinimumWidth(4, 120);

    const QString headStyle = "font-size:11px; color:#6E93A6; background:transparent;";
    const QString heads[5] = { QStringLiteral("#"),
                               aiDiskText("AI 设备", "AI DEVICE"),
                               QStringLiteral("IP"),
                               aiDiskText("剩余空间", "FREE SPACE"),
                               aiDiskText("状态", "STATUS") };
    for (int c = 0; c < 5; c++)
    {
        QLabel* head = new QLabel(heads[c], this);
        head->setFixedHeight(30);
        head->setStyleSheet(headStyle);
        head->setAlignment((c == 3) ? (Qt::AlignRight | Qt::AlignVCenter)
                                    : (Qt::AlignLeft | Qt::AlignVCenter));
        if (c == 3)
        {
            head->setContentsMargins(0, 0, 20, 0);
        }
        grid->addWidget(head, 0, c);
    }

    for (int i = 0; i < AI_DISK_ROWS_PER_PAGE; i++)
    {
        DiskRow row;

        row.idx = new QLabel(this);
        row.idx->setFixedHeight(AI_DISK_ROW_HEIGHT);
        row.idx->setStyleSheet("font-family:Consolas; font-size:13px; color:#5F8EA3;"
                               " background:transparent;");
        row.idx->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

        row.dev = new QLabel(this);
        row.dev->setFixedHeight(AI_DISK_ROW_HEIGHT);
        row.dev->setStyleSheet("font-size:14px; color:#DCEEF5; background:transparent;");
        row.dev->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

        row.ip = new QLabel(this);
        row.ip->setFixedHeight(AI_DISK_ROW_HEIGHT);
        row.ip->setStyleSheet("font-family:Consolas; font-size:13px; color:#9FC6D8;"
                              " background:transparent;");
        row.ip->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

        row.size = new QLabel(this);
        row.size->setFixedHeight(AI_DISK_ROW_HEIGHT);
        row.size->setStyleSheet("font-family:Consolas; font-size:15px; color:#EAFBFF;"
                                " background:transparent;");
        row.size->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        row.size->setContentsMargins(0, 0, 20, 0);

        row.status = new QLabel(this);
        row.status->setFixedSize(92, 26);
        row.status->setAlignment(Qt::AlignCenter);

        grid->addWidget(row.idx, i + 1, 0);
        grid->addWidget(row.dev, i + 1, 1);
        grid->addWidget(row.ip, i + 1, 2);
        grid->addWidget(row.size, i + 1, 3);
        grid->addWidget(row.status, i + 1, 4, Qt::AlignLeft | Qt::AlignVCenter);

        /* 未刷新前先隐藏，避免出现空白行 */
        row.idx->hide();
        row.dev->hide();
        row.ip->hide();
        row.size->hide();
        row.status->hide();

        m_rows.append(row);
    }
    root->addLayout(grid);
    root->addStretch();

    /* ---------- 汇总 ---------- */
    QHBoxLayout* sumLay = new QHBoxLayout;
    sumLay->setContentsMargins(0, 2, 0, 0);
    sumLay->setSpacing(8);

    m_sumLeft = new QLabel(this);
    m_sumLeft->setStyleSheet("font-size:12px; color:#6E93A6; background:transparent;");

    m_sumRight = new QLabel(this);
    m_sumRight->setTextFormat(Qt::RichText);
    m_sumRight->setStyleSheet("font-size:12px; color:#6E93A6; background:transparent;");
    m_sumRight->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    sumLay->addWidget(m_sumLeft);
    sumLay->addStretch();
    sumLay->addWidget(m_sumRight);
    root->addLayout(sumLay);

    connect(m_prevBtn, SIGNAL(clicked()), this, SLOT(onPrevPage()));
    connect(m_nextBtn, SIGNAL(clicked()), this, SLOT(onNextPage()));
}

void AiDiskInfoWidget::onRefresh()
{
    m_diskMap = GetDiskInfo();

    const int total = m_diskMap.size();
    int online = 0;
    int lowSpace = 0;
    for (auto it = m_diskMap.constBegin(); it != m_diskMap.constEnd(); ++it)
    {
        if (it.value() > 0)
        {
            online++;
            if (it.value() < AI_DISK_LOW_SPACE)
            {
                lowSpace++;
            }
        }
    }

    m_nPageCount = qMax(1, (total + m_rowsPerPage - 1) / m_rowsPerPage);
    if (m_nPage > m_nPageCount - 1)
    {
        m_nPage = m_nPageCount - 1;
    }
    if (m_nPage < 0)
    {
        m_nPage = 0;
    }

    showPage(m_nPage);
    updatePager();
    updateSummary(online, lowSpace);

    LOG_INFO_STM("ai disk total:" << total << ", online:" << online << ", low:" << lowSpace
        << ", page:" << (m_nPage + 1) << "/" << m_nPageCount);

    emit diskInfoChanged(online, total);
}

void AiDiskInfoWidget::showPage(int page)
{
    const int total = m_diskMap.size();
    const int start = page * m_rowsPerPage;

    for (int i = 0; i < m_rows.size(); i++)
    {
        DiskRow& row = m_rows[i];
        const int seq = start + i + 1;                      // 板卡序号从 1 开始
        const bool valid = (i < m_rowsPerPage) && (seq <= total);

        row.idx->setVisible(valid);
        row.dev->setVisible(valid);
        row.ip->setVisible(valid);
        row.size->setVisible(valid);
        row.status->setVisible(valid);
        if (!valid)
        {
            continue;
        }

        const quint32 space = m_diskMap.value(seq, 0);
        const bool online = (space > 0);

        row.idx->setText(QString("%1").arg(seq, 2, 10, QChar('0')));
        row.dev->setText(QString("AI ") + aiDiskText("板卡", "BOARD") + QString(" %1").arg(seq));
        row.ip->setText(ai_helper::GetAiIpByIndex(seq - 1));
        row.size->setText(formatSpace(space, online));

        if (!online)
        {
            row.status->setText(aiDiskText("● 通信失败", "● OFFLINE"));
            row.status->setStyleSheet(statusStyle(false, false));
        }
        else if (space < AI_DISK_LOW_SPACE)
        {
            row.status->setText(aiDiskText("● 空间不足", "● LOW SPACE"));
            row.status->setStyleSheet(statusStyle(false, true));
        }
        else
        {
            row.status->setText(aiDiskText("● 正常", "● NORMAL"));
            row.status->setStyleSheet(statusStyle(true, false));
        }
    }
}

void AiDiskInfoWidget::updatePager()
{
    m_pageLab->setText(QString("%1 / %2").arg(m_nPage + 1).arg(m_nPageCount));
    m_prevBtn->setEnabled(m_nPage > 0);
    m_nextBtn->setEnabled(m_nPage < m_nPageCount - 1);
}

void AiDiskInfoWidget::updateSummary(int online, int lowSpace)
{
    const int total = m_diskMap.size();

    m_sumLeft->setText(aiDiskText("共 %1 台 · 在线 %2 台", "TOTAL %1 · ONLINE %2")
        .arg(total).arg(online));

    quint64 sumMb = 0;
    for (auto it = m_diskMap.constBegin(); it != m_diskMap.constEnd(); ++it)
    {
        sumMb += it.value();
    }

    QString warnPart;
    if (lowSpace > 0)
    {
        warnPart = QString(" <span style=\"color:#FFC46B;\">· %1</span>")
            .arg(aiDiskText("%1 台空间不足", "%1 LOW SPACE").arg(lowSpace));
    }

    m_sumRight->setText(QString("%1 <span style=\"font-family:Consolas; font-size:14px;"
                                " color:#EAFBFF;\">%2</span>%3")
        .arg(aiDiskText("剩余合计", "FREE TOTAL"),
             formatSpace(static_cast<quint32>(qMin<quint64>(sumMb, 0xFFFFFFFFu)), true),
             warnPart));
}

QString AiDiskInfoWidget::formatSpace(quint32 spaceMb, bool online)
{
    if (!online)
    {
        return QStringLiteral("--");
    }

    if (spaceMb >= 1024)
    {
        return QString("%1 G").arg(spaceMb / 1024.0, 0, 'f', 1);
    }

    return QString("%1 M").arg(spaceMb);
}

void AiDiskInfoWidget::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);

    if (m_rows.isEmpty())
    {
        return;
    }

    /* 卡片固定结构高度：上下边距 + 标题行 + 表头 + 汇总 + 间距 */
    const int chrome = 22 + 26 + 8 + 30 + 8 + 20;
    int rows = (height() - chrome) / AI_DISK_ROW_HEIGHT;
    rows = qBound(2, rows, AI_DISK_ROWS_PER_PAGE);
    if (rows == m_rowsPerPage)
    {
        return;
    }

    m_rowsPerPage = rows;

    const int total = m_diskMap.size();
    m_nPageCount = qMax(1, (total + m_rowsPerPage - 1) / m_rowsPerPage);
    m_nPage = qBound(0, m_nPage, m_nPageCount - 1);

    showPage(m_nPage);
    updatePager();
}

void AiDiskInfoWidget::onPrevPage()
{
    if (m_nPage > 0)
    {
        m_nPage--;
        showPage(m_nPage);
        updatePager();
    }
}

void AiDiskInfoWidget::onNextPage()
{
    if (m_nPage < m_nPageCount - 1)
    {
        m_nPage++;
        showPage(m_nPage);
        updatePager();
    }
}

QMap<int, quint32> AiDiskInfoWidget::GetDiskInfo()
{
    QMap<int, quint32> disk_map;

    LOG_INFO_STM("level:" << struGsh.nLevel << " view:" << struCnfg.struLevelInfo[struGsh.nLevel].nViewTotal
        << ", num:" << struCnfg.struLevelInfo[struGsh.nLevel].nUnitLevelTotal);

    int cam_num = struCnfg.struLevelInfo[struGsh.nLevel].nUnitLevelTotal;

    // 获取磁盘信息
    QByteArray request = cmdworker::DiskSpaceRequest();

    // 相机和AI板卡一一对应，编译所有AI板卡
    for (int idx = 0; idx < cam_num; ++idx)
    {
        QString ip = ai_helper::GetAiIpByIndex(idx);

        QByteArray response;
        bool ok = CmdUdpManager::instance().onSendCommand(QHostAddress(ip), AI_UPD_CMD_PORT, request,
            response, AI_RESPONSE_TIMEOUT);
        if (!ok)
        {
            LOG_ERROR_STM("Get Ai device index:" << idx << " ip:" << ip.toStdString() << " disk space failed! request body:" << request.toHex(' ').toUpper().toStdString());
            disk_map.insert(idx + 1, 0);
            continue;
        }

        CmdPackage cmd_pkg;
        ok = cmdworker::ParseCmdPkg(response, cmd_pkg);
        if (!ok)
        {
            LOG_ERROR_STM("Get AI device index:" << idx << " ip:" << ip.toStdString() << " disk space parse failed! request body:" << request.toHex(' ').toUpper().toStdString()
                << ", response body:" << response.toHex(' ').toUpper().toStdString());
            disk_map.insert(idx + 1, 0);
            continue;
        }

        LOG_INFO_STM("AI device index:" << idx << " ip:" << ip.toStdString() << " disk space:" << cmdworker::DiskSpaceResponse(cmd_pkg).space_);
        disk_map.insert(idx + 1, cmdworker::DiskSpaceResponse(cmd_pkg).space_);
    }
    return disk_map;
}
