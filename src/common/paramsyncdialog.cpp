/*!
 * \Copyright   Copyright (C) 2013 Hefei Duyi Optoelectronic Technology Inc.\n
 *              All rights reserved.
 * \file        paramsyncdialog.cpp
 * \brief       参数同步进度对话框实现（深色科技风，与模型上传对话框一致）
 * \date        2026.12.01
 */
#include "paramsyncdialog.h"
#include "darktitlebar.h"

#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QScreen>
#include <QStackedWidget>
#include <QVBoxLayout>

ParamSyncDialog::ParamSyncDialog(QWidget* parent, const QString& title, const QStringList& ips) :
    QDialog(parent),
    m_title(0), m_sub(0), m_overallText(0), m_overallPct(0), m_overallBar(0),
    m_chipOk(0), m_chipFail(0), m_chipWait(0), m_hint(0), m_closeBtn(0),
    m_stack(0), m_pageLab(0), m_prevBtn(0), m_nextBtn(0), m_page(0), m_pageCount(1),
    m_ips(ips)
{
    setWindowTitle(title);
    setModal(true);

    /* 按屏幕可用区域约束尺寸，1024x600 / 640x480 屏都能完整显示 */
    const QScreen* scr = (parent != 0) ? parent->screen() : QGuiApplication::primaryScreen();
    const QSize avail = (scr != 0) ? scr->availableSize() : QSize(1024, 600);
    setFixedWidth(qMin(760, avail.width() - 40));
    setWindowFlags((windowFlags() | Qt::CustomizeWindowHint | Qt::WindowTitleHint)
                   & ~Qt::WindowContextHelpButtonHint);
    setStyleSheet(
        "QDialog { background:#0c161c; }"
        "QLabel { color:#cfe3ea; font-size:13px; }"
        "QProgressBar { background:#0a141a; border:1px solid #16303b; border-radius:5px; }"
        "QProgressBar::chunk { background:#22d3ee; border-radius:4px; }"
        "QPushButton { background:#0d1a21; border:1px solid #1e3a4a; color:#cfe3ea;"
        "  padding:8px 22px; border-radius:4px; font-size:13px; }"
        "QPushButton:hover { border-color:#155e6b; color:#22d3ee; }"
        "QPushButton:pressed { background:#12303c; }"
        "QScrollArea { background:transparent; border:none; }"
        "QScrollArea > QWidget > QWidget { background:transparent; }");

    /* ── 标题 ── */
    m_title = new QLabel(title, this);
    QFont tf = m_title->font();
    tf.setPixelSize(17);
    tf.setBold(true);
    m_title->setFont(tf);
    m_title->setStyleSheet("color:#e6f6fa;");

    m_sub = new QLabel("", this);
    m_sub->setStyleSheet("color:#6b8794;font-size:12px;");

    QHBoxLayout* titleLayout = new QHBoxLayout;
    titleLayout->addWidget(m_title);
    titleLayout->addStretch();
    titleLayout->addWidget(m_sub);

    /* ── 总进度 ── */
    m_overallText = new QLabel(QString("总进度 · 0 / %1 块板卡").arg(ips.size()), this);
    m_overallText->setStyleSheet("color:#6b8794;font-size:12px;");

    m_overallPct = new QLabel("0%", this);
    m_overallPct->setStyleSheet("color:#22d3ee;font-size:15px;font-weight:600;");

    QHBoxLayout* overallTop = new QHBoxLayout;
    overallTop->addWidget(m_overallText);
    overallTop->addStretch();
    overallTop->addWidget(m_overallPct);

    m_overallBar = new QProgressBar(this);
    m_overallBar->setRange(0, 100);
    m_overallBar->setValue(0);
    m_overallBar->setTextVisible(false);
    m_overallBar->setFixedHeight(10);

    /* ── 统计 chips ── */
    m_chipOk = new QLabel("● 成功 0", this);
    m_chipOk->setStyleSheet("color:#34d399;font-size:12px;");
    m_chipFail = new QLabel("● 失败 0", this);
    m_chipFail->setStyleSheet("color:#f87171;font-size:12px;");
    m_chipWait = new QLabel("● 等待 0", this);
    m_chipWait->setStyleSheet("color:#6b8794;font-size:12px;");

    QHBoxLayout* chips = new QHBoxLayout;
    chips->addWidget(m_chipOk);
    chips->addSpacing(18);
    chips->addWidget(m_chipFail);
    chips->addSpacing(18);
    chips->addWidget(m_chipWait);
    chips->addStretch();

    /* ── 板卡列表（分页显示，不用滚动条） ── */
    const int PAGE_SIZE = 8;
    const int ROW_HEIGHT = 38;
    m_page = 0;
    m_pageCount = qMax(1, (ips.size() + PAGE_SIZE - 1) / PAGE_SIZE);

    m_stack = new QStackedWidget(this);
    m_stack->setStyleSheet("background:transparent;");

    for (int pageIdx = 0; pageIdx < m_pageCount; pageIdx++)
    {
        QWidget* page = new QWidget(m_stack);
        page->setStyleSheet("background:transparent;");
        QVBoxLayout* rows_layout = new QVBoxLayout(page);
        rows_layout->setContentsMargins(0, 0, 0, 0);
        rows_layout->setSpacing(0);

        const int begin = pageIdx * PAGE_SIZE;
        const int end = qMin(begin + PAGE_SIZE, ips.size());

        for (int idx = begin; idx < end; idx++)
        {
            const QString& ip = ips.at(idx);

            QWidget* row = new QWidget(page);
            row->setStyleSheet("background:transparent;");
            row->setFixedHeight(ROW_HEIGHT);
            QHBoxLayout* hl = new QHBoxLayout(row);
            hl->setContentsMargins(16, 9, 16, 9);
            hl->setSpacing(12);

            RowUi ui;
            ui.dot = new QLabel(row);
            ui.dot->setFixedSize(10, 10);
            ui.dot->setStyleSheet("background:#2c424e;border-radius:5px;");
            ui.ip = new QLabel(ip, row);
            ui.ip->setFixedWidth(150);
            ui.ip->setStyleSheet("color:#cfe3ea;font-family:Consolas,monospace;font-size:13px;");
            ui.stage = new QLabel("等待同步", row);
            ui.stage->setStyleSheet("color:#3f5a66;font-size:12px;");
            ui.bar = new QProgressBar(row);
            ui.bar->setRange(0, 100);
            ui.bar->setValue(0);
            ui.bar->setTextVisible(false);
            ui.bar->setFixedSize(150, 6);
            ui.right = new QLabel("—", row);
            ui.right->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            ui.right->setFixedWidth(150);
            ui.right->setStyleSheet("color:#6b8794;font-size:12px;");
            ui.state = RowWait;

            hl->addWidget(ui.dot);
            hl->addWidget(ui.ip);
            hl->addWidget(ui.stage, 1);
            hl->addWidget(ui.bar);
            hl->addWidget(ui.right);

            rows_layout->addWidget(row);
            m_rows.insert(ip, ui);

            if (idx + 1 < end)
            {
                QFrame* line = new QFrame(page);
                line->setFixedHeight(1);
                line->setStyleSheet("background:#132733;border:none;");
                rows_layout->addWidget(line);
            }
        }
        rows_layout->addStretch();
        m_stack->addWidget(page);
    }
    m_stack->setFixedHeight(PAGE_SIZE * ROW_HEIGHT + PAGE_SIZE);

    /* ── 翻页：< 1 / 3 > ── */
    m_prevBtn = new QPushButton("<", this);
    m_prevBtn->setFixedSize(40, 30);
    m_prevBtn->setFocusPolicy(Qt::NoFocus);
    m_pageLab = new QLabel(this);
    m_pageLab->setAlignment(Qt::AlignCenter);
    m_pageLab->setFixedWidth(64);
    m_pageLab->setStyleSheet("color:#6b8794;font-size:12px;");
    m_nextBtn = new QPushButton(">", this);
    m_nextBtn->setFixedSize(40, 30);
    m_nextBtn->setFocusPolicy(Qt::NoFocus);

    QHBoxLayout* pagerLayout = new QHBoxLayout;
    pagerLayout->setContentsMargins(0, 0, 0, 0);
    pagerLayout->addStretch();
    pagerLayout->addWidget(m_prevBtn);
    pagerLayout->addWidget(m_pageLab);
    pagerLayout->addWidget(m_nextBtn);
    pagerLayout->addStretch();

    connect(m_prevBtn, &QPushButton::clicked, this, [this]() {
        if (m_page > 0)
        {
            m_page--;
            m_stack->setCurrentIndex(m_page);
            updatePager();
        }
    });
    connect(m_nextBtn, &QPushButton::clicked, this, [this]() {
        if (m_page < m_pageCount - 1)
        {
            m_page++;
            m_stack->setCurrentIndex(m_page);
            updatePager();
        }
    });

    const bool multi_page = (m_pageCount > 1);
    m_prevBtn->setVisible(multi_page);
    m_pageLab->setVisible(multi_page);
    m_nextBtn->setVisible(multi_page);
    updatePager();

    /* ── 底部 ── */
    m_hint = new QLabel("", this);
    m_hint->setStyleSheet("color:#3f5a66;font-size:11px;");

    m_closeBtn = new QPushButton("关闭", this);
    m_closeBtn->hide();
    connect(m_closeBtn, &QPushButton::clicked, this, &QDialog::close);

    QHBoxLayout* footer = new QHBoxLayout;
    footer->addWidget(m_hint);
    footer->addStretch();
    footer->addWidget(m_closeBtn);

    QVBoxLayout* main = new QVBoxLayout(this);
    main->setContentsMargins(22, 18, 22, 18);
    main->setSpacing(12);
    main->addLayout(titleLayout);
    main->addLayout(overallTop);
    main->addWidget(m_overallBar);
    main->addLayout(chips);
    main->addWidget(m_stack);
    main->addLayout(pagerLayout);
    main->addLayout(footer);

    DarkTitleBar::apply(this);
}

ParamSyncDialog::~ParamSyncDialog()
{
}

void ParamSyncDialog::setSubText(const QString& text){
    if (m_sub != 0)
    {
        m_sub->setText(text);
    }
}

void ParamSyncDialog::setRowState(const QString& ip, RowState state, const QString& stage, const QString& right)
{
    if (!m_rows.contains(ip))
    {
        return;
    }

    RowUi& ui = m_rows[ip];
    ui.state = state;

    switch (state)
    {
    case RowSyncing:
        ui.dot->setStyleSheet("background:#22d3ee;border-radius:5px;");
        ui.stage->setStyleSheet("color:#22d3ee;font-size:12px;");
        ui.bar->setStyleSheet("QProgressBar { background:#0a141a; border:1px solid #16303b; border-radius:3px; }"
                              "QProgressBar::chunk { background:#22d3ee; border-radius:3px; }");
        ui.bar->setValue(50);
        break;
    case RowOk:
        ui.dot->setStyleSheet("background:#34d399;border-radius:5px;");
        ui.stage->setStyleSheet("color:#34d399;font-size:12px;");
        ui.bar->setStyleSheet("QProgressBar { background:#0a141a; border:1px solid #16303b; border-radius:3px; }"
                              "QProgressBar::chunk { background:#34d399; border-radius:3px; }");
        ui.bar->setValue(100);
        break;
    case RowFail:
        ui.dot->setStyleSheet("background:#f87171;border-radius:5px;");
        ui.stage->setStyleSheet("color:#f87171;font-size:12px;");
        ui.bar->setStyleSheet("QProgressBar { background:#0a141a; border:1px solid #16303b; border-radius:3px; }"
                              "QProgressBar::chunk { background:#f87171; border-radius:3px; }");
        ui.bar->setValue(100);
        break;
    default:
        ui.dot->setStyleSheet("background:#2c424e;border-radius:5px;");
        ui.stage->setStyleSheet("color:#3f5a66;font-size:12px;");
        ui.bar->setValue(0);
        break;
    }

    if (!stage.isEmpty())
    {
        ui.stage->setText(stage);
    }

    if (!right.isEmpty())
    {
        ui.right->setText(right);
        ui.right->setStyleSheet((state == RowFail) ? "color:#f87171;font-size:12px;"
                                                   : "color:#6b8794;font-size:12px;");
    }

    updateSummary();
}

void ParamSyncDialog::updatePager()
{
    if ((m_pageLab == 0) || (m_prevBtn == 0) || (m_nextBtn == 0))
    {
        return;
    }

    m_pageLab->setText(QString("%1 / %2").arg(m_page + 1).arg(qMax(1, m_pageCount)));
    m_prevBtn->setEnabled(m_page > 0);
    m_nextBtn->setEnabled(m_page < m_pageCount - 1);
}

void ParamSyncDialog::updateSummary()
{
    int ok_count = 0;
    int fail_count = 0;
    int wait_count = 0;

    for (QMap<QString, RowUi>::const_iterator it = m_rows.constBegin(); it != m_rows.constEnd(); ++it)
    {
        switch (it.value().state)
        {
        case RowOk:
            ok_count++;
            break;
        case RowFail:
            fail_count++;
            break;
        default:
            wait_count++;
            break;
        }
    }

    const int total = m_rows.size();
    const int done = ok_count + fail_count;
    const int pct = (total > 0) ? (done * 100 / total) : 0;

    if (m_overallText != 0)
    {
        m_overallText->setText(QString("总进度 · %1 / %2 块板卡").arg(done).arg(total));
    }
    if (m_overallPct != 0)
    {
        m_overallPct->setText(QString("%1%").arg(pct));
    }
    if (m_overallBar != 0)
    {
        m_overallBar->setValue(pct);
    }
    if (m_chipOk != 0)
    {
        m_chipOk->setText(QString("● 成功 %1").arg(ok_count));
    }
    if (m_chipFail != 0)
    {
        m_chipFail->setText(QString("● 失败 %1").arg(fail_count));
    }
    if (m_chipWait != 0)
    {
        m_chipWait->setText(QString("● 等待 %1").arg(wait_count));
    }
}

void ParamSyncDialog::finishSync(const QString& title, const QString& hint)
{
    if (m_title != 0)
    {
        m_title->setText(title);
    }
    if (m_hint != 0)
    {
        m_hint->setText(hint);
    }
    if (m_closeBtn != 0)
    {
        m_closeBtn->show();
    }

    updateSummary();
}
