#include "ai.h"
#include "unilog.h"
#include "sqlitemgr.h"
#include "aihelper.h"
#include "cmdworker.h"
#include "cmdudpmanager.h"
#include "common/darktitlebar.h"

#include <QDialog>
#include <QProgressBar>
#include <QScrollArea>
#include <QCheckBox>
#include <QPushButton>
#include <QStyledItemDelegate>
#include <QStyleOptionViewItem>
#include <QPainter>
#include <QFontMetrics>
#include <QAbstractItemView>
#include <QStyle>
#include <QFrame>
#include <QLabel>
#include <QFile>
#include <QFileInfo>
#include <QCryptographicHash>
#include <QRegularExpression>
#include <QCloseEvent>
#include <QTimer>
#include <atomic>
#include <functional>
#include <thread>
#include "sftp_client.h"

namespace {

QString muFormatSize(long long bytes)
{
    if (bytes < 0)
    {
        return "0 B";
    }
    const double kb = 1024.0;
    const double mb = kb * 1024.0;
    if (bytes >= static_cast<long long>(mb))
    {
        return QString::number(bytes / mb, 'f', 1) + " MB";
    }
    if (bytes >= static_cast<long long>(kb))
    {
        return QString::number(bytes / kb, 'f', 0) + " KB";
    }
    return QString::number(bytes) + " B";
}

// 板卡行控件集合
struct MuRowUi
{
    QLabel* dot = nullptr;
    QLabel* ip = nullptr;
    QLabel* stage = nullptr;
    QProgressBar* bar = nullptr;
    QLabel* right = nullptr;
};

/**
 * @brief 模型上传进度对话框（无 Q_OBJECT，仅作 UI 容器）
 *        上传线程通过 QTimer::singleShot(0, dlg, ...) 把更新投递回 UI 线程
 */
class ModelUploadDialog : public QDialog
{
public:
    ModelUploadDialog(QWidget* parent, const QString& modelName, const QStringList& ips)
        : QDialog(parent)
    {
        setWindowTitle("模型上传");
        setModal(true);
        setFixedWidth(780);
        setWindowFlags((windowFlags() | Qt::CustomizeWindowHint | Qt::WindowTitleHint)
                       & ~Qt::WindowContextHelpButtonHint);
        setStyleSheet(
            "QDialog { background:#0c161c; }"
            "QLabel { color:#cfe3ea; font-size:13px; }"
            "QProgressBar { background:#0a141a; border:1px solid #16303b; border-radius:5px; color:transparent; }"
            "QProgressBar::chunk { background:#22d3ee; border-radius:4px; }"
            "QCheckBox { color:#6b8794; font-size:12px; }"
            "QPushButton { background:#0d1a21; border:1px solid #1e3a4a; color:#cfe3ea;"
            "  padding:8px 22px; border-radius:4px; font-size:13px; }"
            "QPushButton:hover { border-color:#155e6b; color:#22d3ee; }"
            "QPushButton:disabled { color:#3f5a66; }"
            "QScrollArea { background:transparent; border:none; }"
            "QScrollArea > QWidget > QWidget { background:transparent; }");

        // ── 标题 ──
        m_title = new QLabel("正在上传模型", this);
        QFont tf = m_title->font();
        tf.setPixelSize(17);
        tf.setBold(true);
        m_title->setFont(tf);
        m_title->setStyleSheet("color:#e6f6fa;");

        m_sub = new QLabel("AI 板卡逐个上传中，请勿断电或退出", this);
        m_sub->setStyleSheet("color:#6b8794;font-size:12px;");

        QHBoxLayout* titleLayout = new QHBoxLayout;
        titleLayout->addWidget(m_title);
        titleLayout->addStretch();
        titleLayout->addWidget(m_sub);

        // ── 模型信息 ──
        QLabel* modelKey = new QLabel("模型", this);
        modelKey->setStyleSheet("color:#6b8794;");
        QLabel* modelVal = new QLabel(modelName, this);
        modelVal->setStyleSheet("color:#22d3ee;font-family:Consolas,monospace;font-size:14px;");
        QHBoxLayout* modelLayout = new QHBoxLayout;
        modelLayout->addWidget(modelKey);
        modelLayout->addWidget(modelVal);
        modelLayout->addStretch();

        // ── 总进度 ──
        m_overallText = new QLabel(QString("总进度 · 0 / %1 块板").arg(ips.size()), this);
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

        m_overallInfo = new QLabel("", this);
        m_overallInfo->setStyleSheet("color:#3f5a66;font-size:12px;");

        // ── 统计 chips ──
        m_chipOk = new QLabel("● 成功 0", this);
        m_chipOk->setStyleSheet("color:#34d399;font-size:12px;");
        m_chipSkip = new QLabel("● 跳过 0", this);
        m_chipSkip->setStyleSheet("color:#6b8794;font-size:12px;");
        m_chipFail = new QLabel("● 失败 0", this);
        m_chipFail->setStyleSheet("color:#f87171;font-size:12px;");
        QHBoxLayout* chips = new QHBoxLayout;
        chips->addWidget(m_chipOk);
        chips->addSpacing(18);
        chips->addWidget(m_chipSkip);
        chips->addSpacing(18);
        chips->addWidget(m_chipFail);
        chips->addStretch();

        // ── 板卡列表 ──
        QWidget* rows = new QWidget;
        rows->setStyleSheet("background:transparent;");
        m_rowsLayout = new QVBoxLayout(rows);
        m_rowsLayout->setContentsMargins(0, 0, 0, 0);
        m_rowsLayout->setSpacing(0);

        for (const QString& ip : ips)
        {
            QWidget* row = new QWidget(rows);
            row->setStyleSheet("background:transparent;");
            QHBoxLayout* hl = new QHBoxLayout(row);
            hl->setContentsMargins(16, 10, 16, 10);
            hl->setSpacing(12);

            MuRowUi ui;
            ui.dot = new QLabel(row);
            ui.dot->setFixedSize(10, 10);
            ui.dot->setStyleSheet("background:#2c424e;border-radius:5px;");
            ui.ip = new QLabel(ip, row);
            ui.ip->setFixedWidth(150);
            ui.ip->setStyleSheet("font-family:Consolas,monospace;font-size:13px;");
            ui.stage = new QLabel("等待中", row);
            ui.stage->setStyleSheet("color:#3f5a66;font-size:12px;");
            ui.bar = new QProgressBar(row);
            ui.bar->setRange(0, 100);
            ui.bar->setValue(0);
            ui.bar->setTextVisible(false);
            ui.bar->setFixedSize(150, 6);
            ui.right = new QLabel("—", row);
            ui.right->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            ui.right->setFixedWidth(140);
            ui.right->setStyleSheet("color:#6b8794;font-size:12px;");

            hl->addWidget(ui.dot);
            hl->addWidget(ui.ip);
            hl->addWidget(ui.stage, 1);
            hl->addWidget(ui.bar);
            hl->addWidget(ui.right);

            m_rowsLayout->addWidget(row);
            m_rows.insert(ip, ui);
        }
        m_rowsLayout->addStretch();

        QScrollArea* scroll = new QScrollArea(this);
        scroll->setWidgetResizable(true);
        scroll->setWidget(rows);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->viewport()->setAutoFillBackground(false);
        scroll->setFixedHeight(qMin(320, 46 * ips.size() + 6));

        // ── 底部按钮 ──
        m_hint = new QLabel("取消后，已上传完成的板卡不会回滚", this);
        m_hint->setStyleSheet("color:#3f5a66;font-size:11px;");

        m_force = new QCheckBox("强制重新上传（忽略检测结果）", this);
        connect(m_force, &QCheckBox::toggled, this, [this](bool checked) {
            m_forceFlag.store(checked);
        });

        m_cancelBtn = new QPushButton("取消上传", this);
        m_cancelBtn->setStyleSheet("QPushButton { border-color:#5b2a2a; color:#f87171;"
                                   " background:rgba(248,113,113,0.06); }");
        connect(m_cancelBtn, &QPushButton::clicked, this, [this] {
            m_cancelFlag.store(true);
            m_cancelBtn->setEnabled(false);
            m_hint->setText("正在取消，请稍候…");
        });

        m_closeBtn = new QPushButton("关闭", this);
        m_closeBtn->hide();
        connect(m_closeBtn, &QPushButton::clicked, this, [this] { close(); });

        m_retryBtn = new QPushButton("重试失败项", this);
        m_retryBtn->setStyleSheet("QPushButton { border-color:#155e6b; color:#22d3ee;"
                                  " background:rgba(34,211,238,0.08); }");
        m_retryBtn->hide();
        connect(m_retryBtn, &QPushButton::clicked, this, [this] {
            m_retryRequested = true;
            close();
        });

        QHBoxLayout* footer = new QHBoxLayout;
        footer->addWidget(m_hint);
        footer->addStretch();
        footer->addWidget(m_force);
        footer->addWidget(m_cancelBtn);
        footer->addWidget(m_closeBtn);
        footer->addWidget(m_retryBtn);

        QVBoxLayout* main = new QVBoxLayout(this);
        main->setContentsMargins(22, 18, 22, 18);
        main->setSpacing(12);
        main->addLayout(titleLayout);
        main->addLayout(modelLayout);
        main->addLayout(overallTop);
        main->addWidget(m_overallBar);
        main->addWidget(m_overallInfo);
        main->addLayout(chips);
        main->addWidget(scroll);
        main->addLayout(footer);

        DarkTitleBar::apply(this);
    }

    // ── 以下方法只允许在 UI 线程调用 ──
    void updateStage(const QString& ip, const QString& text, int kind)
    {
        auto it = m_rows.find(ip);
        if (it == m_rows.end())
        {
            return;
        }
        static const char* colors[] = { "#3f5a66", "#22d3ee", "#34d399", "#f87171" };
        it.value().stage->setText(text);
        it.value().stage->setStyleSheet(QString("color:%1;font-size:12px;")
                                        .arg(colors[qBound(0, kind, 3)]));
        if (kind == 1)
        {
            it.value().dot->setStyleSheet("background:#22d3ee;border-radius:5px;");
        }
    }

    void updateBoardProgress(const QString& ip, int pct, const QString& rightText)
    {
        auto it = m_rows.find(ip);
        if (it == m_rows.end())
        {
            return;
        }
        it.value().bar->setValue(qBound(0, pct, 100));
        it.value().right->setText(rightText);
    }

    void updateOverall(int pct, const QString& info)
    {
        m_overallBar->setValue(qBound(0, pct, 100));
        m_overallPct->setText(QString("%1%").arg(qBound(0, pct, 100)));
        if (!info.isEmpty())
        {
            m_overallInfo->setText(info);
        }
    }

    // result: 0=成功 1=跳过 2=失败
    void markBoardDone(const QString& ip, int result, const QString& msg)
    {
        auto it = m_rows.find(ip);
        if (it == m_rows.end())
        {
            return;
        }
        MuRowUi& ui = it.value();
        if (result == 2)
        {
            ++m_failCount;
            ui.dot->setStyleSheet("background:#f87171;border-radius:5px;");
            ui.stage->setText(msg);
            ui.stage->setStyleSheet("color:#f87171;font-size:12px;");
            ui.right->setText("失败");
            ui.right->setStyleSheet("color:#f87171;font-size:12px;");
        }
        else
        {
            if (result == 0)
            {
                ++m_okCount;
            }
            else
            {
                ++m_skipCount;
            }
            ui.dot->setStyleSheet("background:#34d399;border-radius:5px;");
            ui.bar->setValue(100);
            ui.stage->setText(result == 0 ? "完成" : "已存在，跳过");
            ui.stage->setStyleSheet("color:#34d399;font-size:12px;");
            ui.right->setText(result == 0 ? "上传完成" : "校验一致");
            ui.right->setStyleSheet("color:#34d399;font-size:12px;");
        }
        refreshCounts();
    }

    void onAllFinished(int okCount, int skipCount, int failCount,
                       const QStringList& failedIps, bool cancelled)
    {
        m_okCount = okCount;
        m_skipCount = skipCount;
        m_failCount = failCount;
        m_failedIps = failedIps;
        m_cancelled = cancelled;
        m_busy = false;
        refreshCounts();

        m_force->hide();
        m_cancelBtn->hide();
        m_closeBtn->show();
        if (failCount > 0 && !cancelled)
        {
            m_retryBtn->show();
        }

        if (cancelled)
        {
            m_title->setText("模型上传已取消");
            m_sub->setText("已完成的板卡不受影响");
            m_hint->setText(QString("已完成 %1 块，失败 %2 块")
                            .arg(okCount + skipCount).arg(failCount));
            for (auto it = m_rows.begin(); it != m_rows.end(); ++it)
            {
                if (it.value().stage->text() == "等待中")
                {
                    it.value().stage->setText("已取消");
                }
            }
        }
        else
        {
            m_title->setText("模型上传完成");
            m_sub->setText(failCount > 0 ? "存在失败项，请检查网络后重试" : "全部板卡处理完成");
            m_hint->setText(QString("成功 %1 块，跳过 %2 块，失败 %3 块%4")
                            .arg(okCount).arg(skipCount).arg(failCount)
                            .arg(failedIps.isEmpty() ? "" : "（" + failedIps.join(", ") + "）"));
            m_overallBar->setValue(100);
            m_overallPct->setText("100%");
            m_overallInfo->setText("");
        }
    }

    bool wasCancelled() const { return m_cancelled; }
    QStringList failedIps() const { return m_failedIps; }
    bool retryRequested() const { return m_retryRequested; }

    std::atomic<bool> m_cancelFlag{ false };
    std::atomic<bool> m_forceFlag{ false };

protected:
    // Esc 键会走 reject()，上传中同样转为取消请求，避免对话框被提前销毁
    void reject() override
    {
        if (m_busy)
        {
            m_cancelFlag.store(true);
            m_hint->setText("正在取消，请稍候…");
            return;
        }
        QDialog::reject();
    }

    void closeEvent(QCloseEvent* event) override
    {
        if (m_busy)
        {
            // 上传进行中不允许直接关窗，转为取消请求
            m_cancelFlag.store(true);
            m_hint->setText("正在取消，请稍候…");
            event->ignore();
            return;
        }
        QDialog::closeEvent(event);
    }

private:
    void refreshCounts()
    {
        m_chipOk->setText(QString("● 成功 %1").arg(m_okCount));
        m_chipSkip->setText(QString("● 跳过 %1").arg(m_skipCount));
        m_chipFail->setText(QString("● 失败 %1").arg(m_failCount));
        m_overallText->setText(QString("总进度 · %1 / %2 块板")
                               .arg(m_okCount + m_skipCount + m_failCount)
                               .arg(m_rows.size()));
    }

    QLabel* m_title = nullptr;
    QLabel* m_sub = nullptr;
    QLabel* m_overallText = nullptr;
    QLabel* m_overallPct = nullptr;
    QLabel* m_overallInfo = nullptr;
    QProgressBar* m_overallBar = nullptr;
    QLabel* m_chipOk = nullptr;
    QLabel* m_chipSkip = nullptr;
    QLabel* m_chipFail = nullptr;
    QVBoxLayout* m_rowsLayout = nullptr;
    QLabel* m_hint = nullptr;
    QCheckBox* m_force = nullptr;
    QPushButton* m_cancelBtn = nullptr;
    QPushButton* m_closeBtn = nullptr;
    QPushButton* m_retryBtn = nullptr;

    QMap<QString, MuRowUi> m_rows;
    int m_okCount{ 0 };
    int m_skipCount{ 0 };
    int m_failCount{ 0 };
    bool m_cancelled{ false };
    bool m_busy{ true };
    bool m_retryRequested{ false };
    QStringList m_failedIps;
};

// 线程安全的 UI 更新投递
void muPost(ModelUploadDialog* dlg, std::function<void()> fn)
{
    QTimer::singleShot(0, dlg, fn);
}

// 读取 AI 板远程文件 md5（失败返回空串）
QString muRemoteMd5(SftpClient& cli, const QString& remotePath)
{
    std::string output = cli.exec("md5sum '" + remotePath.toStdString() + "' 2>/dev/null");
    QString text = QString::fromStdString(output).trimmed();
    QRegularExpression re("[0-9a-fA-F]{32}");
    QRegularExpressionMatch match = re.match(text);
    return match.hasMatch() ? match.captured(0).toLower() : QString();
}

/**
 * @brief 上传线程：按 IP 顺序逐块板检测 + 上传
 */
void muRunUpload(ModelUploadDialog* dlg, QString binPath, QString jsonPath, QStringList ips)
{
    const QString binName = QFileInfo(binPath).fileName();
    const QString jsonName = QFileInfo(jsonPath).fileName();
    const QString remoteBin = QString(AI_DEV_MODEL_PATH) + binName;
    const QString remoteJson = QString(AI_DEV_MODEL_PATH) + jsonName;

    const long long binSize = QFileInfo(binPath).size();
    const bool jsonAvailable = QFile::exists(jsonPath);
    const long long jsonSize = jsonAvailable ? QFileInfo(jsonPath).size() : 0;

    QByteArray localBinMd5;
    {
        QFile file(binPath);
        if (file.open(QIODevice::ReadOnly))
        {
            localBinMd5 = QCryptographicHash::hash(file.readAll(), QCryptographicHash::Md5).toHex();
            file.close();
        }
    }

    const int total = ips.size();
    int okCount = 0;
    int skipCount = 0;
    int failCount = 0;
    double finished = 0.0;
    QStringList failed;

    for (int i = 0; i < total; ++i)
    {
        if (dlg->m_cancelFlag.load())
        {
            break;
        }

        const QString ip = ips.at(i);
        muPost(dlg, [dlg, ip] { dlg->updateStage(ip, "连接中…", 1); });
        muPost(dlg, [dlg, i, total, ip] {
            dlg->updateOverall(total > 0 ? int(i * 100.0 / total) : 0, "当前：" + ip);
        });

        SftpClient cli(ip.toStdString(), 22, AI_DEV_USER, AI_DEV_PWD);
        if (!cli.connect())
        {
            ++failCount;
            ++finished;
            failed.append(ip);
            muPost(dlg, [dlg, ip] { dlg->markBoardDone(ip, 2, "连接失败"); });
            continue;
        }

        bool needBin = true;
        bool needJson = jsonAvailable;
        bool binExists = false;

        if (!dlg->m_forceFlag.load())
        {
            muPost(dlg, [dlg, ip] { dlg->updateStage(ip, "检测中…", 1); });

            LIBSSH2_SFTP_ATTRIBUTES attrs;
            binExists = cli.stat_file(remoteBin.toStdString(), attrs);
            if (binExists)
            {
                QString remoteMd5 = muRemoteMd5(cli, remoteBin);
                if (!remoteMd5.isEmpty() && !localBinMd5.isEmpty())
                {
                    needBin = (remoteMd5 != QString::fromLatin1(localBinMd5));
                }
                else
                {
                    needBin = (static_cast<long long>(attrs.filesize) != binSize);
                }
            }

            if (jsonAvailable)
            {
                bool jsonExists = cli.stat_file(remoteJson.toStdString(), attrs);
                needJson = (!jsonExists || static_cast<long long>(attrs.filesize) != jsonSize);
            }
        }

        if (!needBin && !needJson)
        {
            ++skipCount;
            ++finished;
            muPost(dlg, [dlg, ip] { dlg->markBoardDone(ip, 1, "已存在，跳过"); });
            continue;
        }

        if (!needBin)
        {
            muPost(dlg, [dlg, ip] { dlg->updateStage(ip, "模型一致，仅更新 json", 1); });
        }
        else if (binExists)
        {
            muPost(dlg, [dlg, ip] { dlg->updateStage(ip, "已存在但校验不一致，重新上传", 1); });
        }

        bool boardOk = true;
        QString boardErr = "上传失败";

        if (needBin)
        {
            muPost(dlg, [dlg, ip] { dlg->updateStage(ip, "上传 model.bin", 1); });
            int lastPct = -1;
            bool uploadOk = cli.upload(binPath.toStdString(), remoteBin.toStdString(),
                [dlg, ip, &lastPct, &finished, total](long long sent, long long totalBytes) -> bool {
                    if (dlg->m_cancelFlag.load())
                    {
                        return false;
                    }
                    int pct = totalBytes > 0 ? static_cast<int>(sent * 95 / totalBytes) : 95;
                    if (pct != lastPct)
                    {
                        lastPct = pct;
                        QString right = QString("%1 / %2")
                                        .arg(muFormatSize(sent), muFormatSize(totalBytes));
                        muPost(dlg, [dlg, ip, pct, right] {
                            dlg->updateBoardProgress(ip, pct, right);
                            dlg->updateStage(ip, QString("上传 model.bin %1%").arg(pct), 1);
                        });
                        double frac = totalBytes > 0
                                      ? static_cast<double>(sent) / static_cast<double>(totalBytes)
                                      : 1.0;
                        int overall = static_cast<int>((finished + frac * 0.98) * 100.0 / total);
                        muPost(dlg, [dlg, overall, ip] {
                            dlg->updateOverall(qBound(0, overall, 100), "当前：" + ip);
                        });
                    }
                    return true;
                });

            if (!uploadOk)
            {
                boardOk = false;
                boardErr = dlg->m_cancelFlag.load() ? "已取消" : "上传 bin 失败";
            }
        }

        if (boardOk && needJson)
        {
            muPost(dlg, [dlg, ip] { dlg->updateStage(ip, "上传 json", 1); });
            bool uploadOk = cli.upload(jsonPath.toStdString(), remoteJson.toStdString(),
                [dlg](long long, long long) -> bool {
                    return !dlg->m_cancelFlag.load();
                });
            if (!uploadOk)
            {
                boardOk = false;
                boardErr = dlg->m_cancelFlag.load() ? "已取消" : "上传 json 失败";
            }
        }

        cli.disconnect();

        ++finished;
        if (boardOk)
        {
            ++okCount;
            muPost(dlg, [dlg, ip] {
                dlg->updateBoardProgress(ip, 100, "完成");
                dlg->markBoardDone(ip, 0, "完成");
            });
        }
        else
        {
            ++failCount;
            failed.append(ip);
            muPost(dlg, [dlg, ip, boardErr] { dlg->markBoardDone(ip, 2, boardErr); });
        }
    }

    bool cancelled = dlg->m_cancelFlag.load();
    int finalPct = cancelled ? static_cast<int>(finished * 100.0 / total) : 100;
    muPost(dlg, [dlg, finalPct, cancelled] {
        dlg->updateOverall(finalPct, cancelled ? "" : "全部完成");
    });
    muPost(dlg, [dlg, okCount, skipCount, failCount, failed, cancelled] {
        dlg->onAllFinished(okCount, skipCount, failCount, failed, cancelled);
    });
}

/* 模型列表每页条数（与设计稿 doc/AI模型列表_布局重设计_定稿.html 一致） */
const int AI_MODEL_PAGE_SIZE = 4;

/* 模型行绘制：序号 / 文件名 / 大小·时间 / 已应用标签，选中为亮青光带 */
class AiModelRowDelegate : public QStyledItemDelegate
{
public:
    explicit AiModelRowDelegate(QObject* parent = nullptr) : QStyledItemDelegate(parent) {}

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        Q_UNUSED(option);
        Q_UNUSED(index);
        return QSize(100, 58);
    }

    void paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& idx) const override
    {
        if (!idx.isValid())
        {
            return;
        }

        p->save();
        p->setRenderHint(QPainter::Antialiasing, true);

        const bool sel = opt.state & QStyle::State_Selected;
        const bool hov = opt.state & QStyle::State_MouseOver;
        const QRect r = opt.rect.adjusted(0, 0, -1, -1);

        /* ── 行背景 ── */
        if (sel)
        {
            QLinearGradient g(r.left(), 0, r.right(), 0);
            g.setColorAt(0.00, QColor(7, 26, 38, 90));
            g.setColorAt(0.04, QColor(111, 230, 250));
            g.setColorAt(0.48, QColor(185, 247, 255));
            g.setColorAt(0.96, QColor(95, 216, 240));
            g.setColorAt(1.00, QColor(7, 26, 38, 90));
            p->setPen(Qt::NoPen);
            p->setBrush(g);
            p->drawRoundedRect(r, 6, 6);
        }
        else
        {
            QLinearGradient g(0, r.top(), 0, r.bottom());
            g.setColorAt(0, QColor(14, 38, 54, 140));
            g.setColorAt(1, QColor(8, 22, 34, 140));
            p->setPen(QPen(hov ? QColor(127, 240, 255, 128) : QColor(79, 209, 232, 31), 1));
            p->setBrush(g);
            p->drawRoundedRect(r, 6, 6);
        }

        /* ── 数据 ── */
        const QString name    = idx.data(Qt::DisplayRole).toString();
        const QString meta    = idx.data(Qt::UserRole + 1).toString();
        const QString tag     = idx.data(Qt::UserRole + 2).toString();
        const bool    applied = idx.data(Qt::UserRole + 3).toBool();
        const int     seq     = idx.data(Qt::UserRole + 4).toInt();

        const QColor cIdx  = sel ? QColor("#0A4453") : QColor("#5C8CA1");
        const QColor cName = sel ? QColor("#04222C") : QColor("#DDF4FF");
        const QColor cMeta = sel ? QColor("#0D4D5D") : QColor("#6E9CB0");

        QRect rc = r.adjusted(14, 0, -14, 0);
        QRect idxRect(rc.left(), rc.top(), 42, rc.height());
        QRect tagRect(rc.right() - 76, rc.top(), 76, rc.height());
        QRect metaRect(tagRect.left() - 214, rc.top(), 200, rc.height());
        QRect nameRect(idxRect.right() + 16, rc.top(),
                       qMax(40, metaRect.left() - idxRect.right() - 30), rc.height());

        QFont f = opt.font;

        /* 序号 */
        f.setFamily("DejaVu Sans Mono");
        f.setPixelSize(13);
        p->setFont(f);
        p->setPen(cIdx);
        p->drawText(idxRect, Qt::AlignVCenter | Qt::AlignLeft,
                    QString("%1").arg(seq, 2, 10, QChar('0')));

        /* 文件名 */
        f.setPixelSize(16);
        f.setBold(sel);
        p->setFont(f);
        p->setPen(cName);
        const QFontMetrics fm(f);
        p->drawText(nameRect, Qt::AlignVCenter | Qt::AlignLeft,
                    fm.elidedText(name, Qt::ElideMiddle, nameRect.width()));

        /* 大小 · 时间 */
        f.setFamily(opt.font.family());
        f.setPixelSize(13);
        f.setBold(false);
        p->setFont(f);
        p->setPen(cMeta);
        p->drawText(metaRect, Qt::AlignVCenter | Qt::AlignRight, meta);

        /* 已应用 / 未应用 */
        QRect chip = tagRect.adjusted(0, (tagRect.height() - 24) / 2, 0, -(tagRect.height() - 24) / 2);
        QColor chipText, chipBorder, chipBg;
        if (sel)
        {
            chipText   = applied ? QColor("#B9F7FF") : QColor("#06333F");
            chipBorder = QColor(4, 34, 44, 90);
            chipBg     = applied ? QColor("#0B3F4C") : QColor(11, 63, 76, 40);
        }
        else
        {
            chipText   = applied ? QColor("#04303A") : QColor("#7FB3C7");
            chipBorder = QColor(79, 209, 232, 51);
            chipBg     = applied ? QColor("#4FD1B8") : QColor(0, 0, 0, 0);
        }
        p->setPen(applied ? QPen(Qt::NoPen) : QPen(chipBorder, 1));
        p->setBrush(applied ? QBrush(chipBg) : QBrush(Qt::NoBrush));
        p->drawRoundedRect(chip, 4, 4);

        f.setFamily(opt.font.family());
        f.setPixelSize(12);
        p->setFont(f);
        p->setPen(chipText);
        p->drawText(chip, Qt::AlignCenter, tag);

        p->restore();
    }
};

} // namespace

/* 构造智能参数固化页面 */
PageAi::PageAi(QWidget* parent)
    : QWidget(parent)
{
    /* page init */
    createPage();

    /* page update */
    updatePage();

    /* page layout */
    layoutPage();
}

PageAi::~PageAi()
{
    for (auto* worker : sftp_worker_map.values())
    {
        worker->deleteLater();
    }
    sftp_worker_map.clear();
}

void PageAi::onUploadModel()
{
    // 点击上传时，处理模型应用 
    LOG_INFO_STM("upload page ai params! count:" << modelListWidget->count());

    if (modelListWidget->currentItem() == NULL)
    {
        LOG_INFO_STM("modelListWidget current item is null");
        return;
    }

    QString model_name = modelListWidget->currentItem()->text();
    QString model_id = modelListWidget->currentItem()->data(Qt::UserRole).toString();
    LOG_INFO_STM("modelListWidget current item text : " << model_name.toStdString()
        << ", model id:" << model_id.toStdString());

    ModelInfo info;
    info.is_apply_ = false;
    info.is_upload_ = false;
    info.model_id_ = model_id;
    info.model_name_ = model_name;
    if (!modelUpload(info))
    {
        myMessageBox msgBox(MSG_WARN, myLan.mdl_upload_failed);
        msgBox.exec();
        return;
    }

    SQLiteMgr::Instance().UpdateModelInfoUploadFlag(model_id, true);

}

void PageAi::onDeleteModel()
{
    // 点击上传时，处理模型应用 
    LOG_INFO_STM("delete page ai params! count:" << modelListWidget->count());

    if (modelListWidget->currentItem() == NULL)
    {
        LOG_INFO_STM("modelListWidget current item is null");
        return;
    }

    QString model_name = modelListWidget->currentItem()->text();
    QString model_id = modelListWidget->currentItem()->data(Qt::UserRole).toString();
    LOG_INFO_STM("modelListWidget current item text : " << model_name.toStdString()
        << ", model id:" << model_id.toStdString());

    for (int idx = 0; idx < struCnfg.nLevelTotal; idx++)
    {
        for (int idy = 0; idy < struCnfg.struLevelInfo[idx].nIdentifyGroupTotal; idy++)
        {
            if (model_id == QString::fromUtf8(struCnfp.struGroupIdentify[idx][idy].struAi.modelId))
            {
                LOG_INFO_STM("level id:" << idx << ", identify group id:" << idy << " use model id:" << model_id.toStdString() << ", model name:" << model_name.toStdString() << " cannot delete!");
                myMessageBox msgBox(MSG_WARN, myLan.mdl_applying + myLan.mdl_del_failed);
                msgBox.exec();
                return;
            }
        }
    }

    ModelInfo info;
    if (!SQLiteMgr::Instance().LoadModelInfoById(model_id, info))
    {
        return;
    }

    if (!modelDelete(info))
    {
        myMessageBox msgBox(MSG_WARN, myLan.mdl_del_failed);
        msgBox.exec();
        return;
    }

    SQLiteMgr::Instance().DelModelInfo(model_id);
    SQLiteMgr::Instance().DelModelClsParam(model_id);

    emit pageUpdated();
}

/* 应用当前智能参数固化页面设置 */
bool PageAi::setIntelParams()
{
    if (tabBar->currentIndex() < 0)
    {
        LOG_ERROR_STM("tarBar currentIndex [" << tabBar->currentIndex() << "] < 0");
        return false;
    }

    // 点击应用时，处理模型应用 
    LOG_INFO_STM("save page ai params! count:" << modelListWidget->count());
    if (modelListWidget->currentItem() == NULL)
    {
        LOG_INFO_STM("modelListWidget current item is null");
        return false;
    }

    QString model_name = modelListWidget->currentItem()->text();
    QString model_id = modelListWidget->currentItem()->data(Qt::UserRole).toString();
    LOG_INFO_STM("modelListWidget current item text : " << model_name.toStdString()
        << ", model id:" << model_id.toStdString());

    ModelInfo info;
    if (!SQLiteMgr::Instance().LoadModelInfoById(model_id, info))
    {
        myMessageBox msgBox(MSG_WARN, myLan.mdl_load_failed);
        msgBox.exec();
        return false;
    }

    if (!modelUpload(info))
    {
        myMessageBox msgBox(MSG_WARN, myLan.mdl_upload_failed);
        msgBox.exec();
        return false;
    }

    if (!modelApply(info))
    {
        myMessageBox msgBox(MSG_WARN, myLan.mdl_apply_failed);
        msgBox.exec();
        return false;
    }

    SQLiteMgr::Instance().UpdateModelInfoUploadFlag(model_id, true);

    // 更新方案里的AI模型ID
    const char* charArray = model_id.toUtf8().constData();
    strcpy(struCnfp.struGroupIdentify[struGsh.nLevel][tabBar->currentIndex()].struAi.modelId, charArray);

    myFlow.materialCopyAssemble(struGsh.nLevel, tabBar->currentIndex(), 0, ARITH_PISTACHIO, 0);
    myFlow.materialResetGroupAssemble(struGsh.nLevel, tabBar->currentIndex(), 0, ARITH_PISTACHIO, 0);

    LOG_INFO_STM("modelListWidget current item text : " << model_name.toStdString()
        << ", model id:" << model_id.toStdString() << " apply model successful! tabBar currentIndex:" << tabBar->currentIndex());
    return true;
}

/* 重置当前智能参数固化页面设置 */
void PageAi::resetIntelParams()
{
    /* reset page */
    emit pageUpdated();
}

/* 初始化智能参数固化页面 */
void PageAi::createPage()
{
    /* ── 识别组页签：科技风线框按钮（常态线框 / 悬停提亮 / 选中亮青描边） ── */
    tabBar = new MyTabBar();
    tabBar->setExpanding(false);
    tabBar->setDrawBase(false);
    tabBar->setStyleSheet(
        "QTabBar { background: transparent; }"
        "QTabBar::tab {"
        "  min-width: 120px; min-height: 34px;"
        "  padding: 0 20px; margin-right: 10px;"
        "  font-size: 18px; color: #B8D8E4;"
        "  border: 1px solid rgba(79,209,232,77); border-radius: 5px;"
        "  background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "      stop:0 rgba(15,40,56,140), stop:1 rgba(8,22,33,140));"
        "}"
        "QTabBar::tab:hover {"
        "  color: #FFFFFF; border-color: rgba(127,240,255,158);"
        "  background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "      stop:0 rgba(24,66,90,184), stop:1 rgba(10,30,44,184));"
        "}"
        "QTabBar::tab:selected {"
        "  color: #F2FEFF; border: 2px solid #7FF0FF;"
        "  background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "      stop:0 rgba(21,60,86,242), stop:1 rgba(8,28,42,242));"
        "}");

    /* ── 模型卡片：头部（识别组徽标 / 说明 / 数量 / 分页） + 列表 ── */
    modelCard = new QFrame(this);
    modelCard->setObjectName("aiModelCard");
    modelCard->setStyleSheet(
        "QFrame#aiModelCard {"
        "  border: 1px solid rgba(79,209,232,36);"
        "  border-radius: 8px;"
        "  background: qlineargradient(x1:0,y1:0,x2:1,y2:1,"
        "      stop:0 rgba(22,58,82,184), stop:1 rgba(7,22,34,220));"
        "}");

    QWidget* head = new QWidget(modelCard);
    head->setFixedHeight(48);
    QHBoxLayout* headLay = new QHBoxLayout(head);
    headLay->setContentsMargins(16, 0, 12, 0);
    headLay->setSpacing(12);

    groupChip = new QLabel(head);
    groupChip->setFixedHeight(26);
    groupChip->setAlignment(Qt::AlignCenter);
    groupChip->setStyleSheet(
        "QLabel {"
        "  color: #0A2029; font-size: 14px; padding: 0 12px;"
        "  border-radius: 13px;"
        "  background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "      stop:0 #9BF3FF, stop:1 #4FD1E8);"
        "}");

    QLabel* subLabel = new QLabel(tr("识别组模型"), head);
    subLabel->setStyleSheet("QLabel{color:#8FB6C9;font-size:14px;background:transparent;}");

    countLabel = new QLabel(head);
    countLabel->setStyleSheet(
        "QLabel{color:#7FB3C7;font-size:14px;background:transparent;"
        "font-family:\"DejaVu Sans Mono\",monospace;}");

    prevPageBtn = new QPushButton(tr("上一页"), head);
    nextPageBtn = new QPushButton(tr("下一页"), head);
    pageLabel   = new QLabel(head);
    pageLabel->setAlignment(Qt::AlignCenter);
    pageLabel->setMinimumWidth(58);
    pageLabel->setStyleSheet(
        "QLabel{color:#9FD0E0;font-size:14px;background:transparent;"
        "font-family:\"DejaVu Sans Mono\",monospace;}");
    const QString pagerStyle =
        "QPushButton{min-width:86px;height:30px;font-size:14px;color:#BCDDEB;"
        "  border:1px solid rgba(79,209,232,56);border-radius:4px;"
        "  background:qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "      stop:0 rgba(16,42,60,217),stop:1 rgba(7,22,34,217));}"
        "QPushButton:hover{color:#FFFFFF;border-color:rgba(127,240,255,158);}"
        "QPushButton:disabled{color:#3E5A68;border-color:rgba(79,209,232,26);"
        "  background:qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "      stop:0 rgba(11,28,38,153),stop:1 rgba(6,16,24,153));}";
    prevPageBtn->setStyleSheet(pagerStyle);
    nextPageBtn->setStyleSheet(pagerStyle);

    headLay->addWidget(groupChip);
    headLay->addWidget(subLabel);
    headLay->addStretch(1);
    headLay->addWidget(countLabel);
    headLay->addSpacing(8);
    headLay->addWidget(prevPageBtn);
    headLay->addWidget(pageLabel);
    headLay->addWidget(nextPageBtn);

    /* ── 模型列表 ── */
    modelListWidget = new myListWidget(QSize(ICON_WID, ICON_HEI), this);
    modelListWidget->setStyleSheet(
        "QListWidget{background:transparent;border:none;}"
        "QListWidget::item{background:transparent;border:none;}");
    modelListWidget->setFrameStyle(QFrame::NoFrame);
    modelListWidget->setSpacing(6);
    modelListWidget->setMouseTracking(true);
    modelListWidget->setSelectionMode(QAbstractItemView::SingleSelection);
    modelListWidget->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    modelListWidget->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    modelListWidget->setItemDelegate(new AiModelRowDelegate(modelListWidget));

    /* ── 空分组提示 ── */
    emptyLabel = new QLabel(tr("该识别组暂无模型，请先上传"), modelCard);
    emptyLabel->setAlignment(Qt::AlignCenter);
    emptyLabel->setStyleSheet("QLabel{color:#4A6C7E;font-size:15px;background:transparent;}");
    emptyLabel->hide();

    QVBoxLayout* cardLay = new QVBoxLayout(modelCard);
    cardLay->setContentsMargins(0, 0, 0, 10);
    cardLay->setSpacing(0);
    cardLay->addWidget(head);
    cardLay->addWidget(modelListWidget, 1);
    cardLay->addWidget(emptyLabel, 1);

    QGridLayout* mainLayout = new QGridLayout;
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setVerticalSpacing(10);
    mainLayout->addWidget(tabBar, 0, 0, Qt::AlignHCenter);
    mainLayout->addWidget(modelCard, 1, 0);
    mainLayout->setRowStretch(1, 1);

    setLayout(mainLayout);

    connect(modelListWidget, SIGNAL(currentRowChanged(int)), this, SLOT(onCurrentRowChanged(int)));
    connect(tabBar, SIGNAL(currentChanged(int)), this, SLOT(changeCurrentSlt(int)));
    connect(prevPageBtn, SIGNAL(clicked()), this, SLOT(onPrevPageClicked()));
    connect(nextPageBtn, SIGNAL(clicked()), this, SLOT(onNextPageClicked()));
    connect(this, SIGNAL(pageUpdated()), this, SLOT(updatePage()));
}

void PageAi::onCurrentRowChanged(int index)
{
    LOG_INFO_STM("AI onCurrentRowChanged: currentIndex:" << tabBar->currentIndex()
        << " index:" << index << ", modelListWidget count:" << modelListWidget->count());

    int tabIndex = tabBar->currentIndex();
    if (!modelListWidget->count())
    {
        infoWidget->setLabelText(myLan.model_list_blank);
        infoWidget->delayShow();
        myFlow.sleep(3);
        infoWidget->hide();
        return;
    }

    if (modelListWidget->currentItem() == NULL)
    {
        LOG_INFO_STM("modelListWidget current item is null");
        return;
    }

    QString model_name = modelListWidget->currentItem()->text();
    QString model_id = modelListWidget->currentItem()->data(Qt::UserRole).toString();
    LOG_INFO_STM("current model name:" << model_name.toStdString() << ", model id:" << model_id.toStdString());

}


void PageAi::updateListWidget()
{
    LOG_INFO_STM("AI updateListWidget: currentIndex:" << tabBar->currentIndex());
    const int tabIndex = tabBar->currentIndex();
    if (tabIndex < 0)
    {
        return;
    }

    QVector<ModelInfo> model_infos;
    if (!SQLiteMgr::Instance().LoadAllModeInfo(model_infos))
    {
        model_infos.clear();
    }
    m_modelTotal = model_infos.size();

    /* 页码收敛：删除/上传后可能超出范围 */
    const int pageTotal = qMax(1, (m_modelTotal + AI_MODEL_PAGE_SIZE - 1) / AI_MODEL_PAGE_SIZE);
    if (m_pageIndex > pageTotal - 1) m_pageIndex = pageTotal - 1;
    if (m_pageIndex < 0) m_pageIndex = 0;

    const QString appliedId =
        QString::fromUtf8(struCnfp.struGroupIdentify[struGsh.nLevel][tabIndex].struAi.modelId);

    int selRow = -1;
    {
        /* 填充期间屏蔽 currentRowChanged，避免清空与逐条插入时的中间态触发空列表提示 */
        QSignalBlocker blocker(modelListWidget);
        modelListWidget->clear();

        const int start = m_pageIndex * AI_MODEL_PAGE_SIZE;
        for (int idx = start; idx < m_modelTotal && idx < start + AI_MODEL_PAGE_SIZE; idx++)
        {
            const ModelInfo item = model_infos.at(idx);
            auto* row = new myListWidgetItem(QString(), QIcon(), QSize(100, 54));
            row->setData(Qt::UserRole, item.model_id_);
            row->setData(Qt::DisplayRole, item.model_name_);

            /* 文件大小与修改时间：模型文件位于 AI 模型根目录 */
            QString meta;
            QFileInfo fi(ai_helper::GetModelRootPath() + "/" + item.model_name_);
            if (fi.exists())
            {
                meta = QString("%1 MB · %2")
                    .arg(fi.size() / 1024.0 / 1024.0, 0, 'f', 1)
                    .arg(fi.lastModified().toString("yyyy-MM-dd HH:mm"));
            }
            const bool applied = (item.model_id_ == appliedId);
            row->setData(Qt::UserRole + 1, meta);
            row->setData(Qt::UserRole + 2, applied ? tr("已应用") : tr("未应用"));
            row->setData(Qt::UserRole + 3, applied);
            row->setData(Qt::UserRole + 4, idx + 1);      // 组内全局序号

            modelListWidget->addItem(row);
            if (applied)
            {
                selRow = modelListWidget->count() - 1;
            }
        }

        /* 默认选中已应用模型；没有则选中第一条 */
        if (selRow < 0 && modelListWidget->count() > 0)
        {
            selRow = 0;
        }
        modelListWidget->setCurrentRow(selRow);
    }

    refreshCardHeader();
}

/*!
 * \brief 刷新卡片头部：识别组徽标 / 数量 / 页码 / 翻页按钮使能
 */
void PageAi::refreshCardHeader()
{
    if (groupChip == NULL)
    {
        return;
    }

    const int tabIndex = tabBar ? tabBar->currentIndex() : -1;
    groupChip->setText(tabIndex >= 0 ? tabBar->tabText(tabIndex) : QString());

    if (countLabel)
    {
        countLabel->setText(tr("共 %1 个").arg(m_modelTotal));
    }

    const int pageTotal = qMax(1, (m_modelTotal + AI_MODEL_PAGE_SIZE - 1) / AI_MODEL_PAGE_SIZE);
    const bool isEmpty = (m_modelTotal == 0);

    if (pageLabel)
    {
        pageLabel->setText(isEmpty ? QString("0 / 0")
                                   : QString("%1 / %2").arg(m_pageIndex + 1).arg(pageTotal));
    }
    if (prevPageBtn)
    {
        prevPageBtn->setEnabled(!isEmpty && m_pageIndex > 0);
    }
    if (nextPageBtn)
    {
        nextPageBtn->setEnabled(!isEmpty && m_pageIndex < pageTotal - 1);
    }
    if (emptyLabel)
    {
        emptyLabel->setVisible(isEmpty);
    }
    if (modelListWidget)
    {
        modelListWidget->setVisible(!isEmpty);
    }
}

/*!
 * \brief 上一页
 */
void PageAi::onPrevPageClicked()
{
    if (m_pageIndex <= 0)
    {
        return;
    }
    m_pageIndex--;
    updateListWidget();
}

/*!
 * \brief 下一页
 */
void PageAi::onNextPageClicked()
{
    const int pageTotal = qMax(1, (m_modelTotal + AI_MODEL_PAGE_SIZE - 1) / AI_MODEL_PAGE_SIZE);
    if (m_pageIndex >= pageTotal - 1)
    {
        return;
    }
    m_pageIndex++;
    updateListWidget();
}

/* 更新智能参数固化页面 */
void PageAi::updatePage()
{
    /* update tab widget page：重建页签会触发 currentChanged，这里保留刷新前的页码 */
    const int keepPage = m_pageIndex;
    updateTabBar(tabBar, true, false);
    m_pageIndex = keepPage;
    updateListWidget();
}

/* 响应智能参数固化页面tab切换 */
void PageAi::changeCurrentSlt(int index)
{
    Q_UNUSED(index);
    m_pageIndex = 0;        // 切换识别组回到第 1 页
    updateListWidget();
}

/* 布局智能参数固化页面 */
void PageAi::layoutPage()
{

}


bool PageAi::modelUpload(const ModelInfo& info)
{
#if (defined(Q_PROCESSOR_X86_64) || defined(__x86_64__)) && !defined(QT_NO_DEBUG)
    /* x86_64 Debug（PC 端调试）：没有真实 AI 板卡，模型上传直接视为成功，
       保证「上传 / 应用」界面流程可以走通；aarch64 真机 Release 仍走下面的完整校验 */
    LOG_INFO_STM("x86_64 debug build: skip model upload to board, model:"
        << info.model_name_.toStdString() << ", return true");
    return true;
#endif

    if (info.is_upload_)
    {
        LOG_INFO_STM("model:" << info.model_id_.toStdString() << ", model name:" << info.model_name_.toStdString()
            << " uploaded!");
        return true;
    }

    int lastDot = info.model_name_.lastIndexOf('.');
    QString name = (lastDot != -1) ? info.model_name_.left(lastDot) : info.model_name_;

    QString binPath = ai_helper::GetModelRootPath() + "/" + info.model_name_;
    QString jsonPath = ai_helper::GetModelRootPath() + "/" + name + ".json";

    if (!QFile::exists(binPath))
    {
        LOG_ERROR_STM("model file not exist: " << binPath.toStdString());
        QMessageBox::warning(this, myLan.app_warn,
            QString("模型文件不存在：\n%1").arg(binPath));
        return false;
    }

    QStringList ips = getAiIpSet(tabBar).values();
    ips.sort();   // QSet 无序，排序后保证逐板上传顺序稳定
    if (ips.isEmpty())
    {
        LOG_ERROR_STM("no ai board ip found, tab index:" << tabBar->currentIndex());
        return false;
    }

    LOG_INFO_STM("model upload start, model:" << info.model_name_.toStdString()
        << ", board count:" << ips.size());

    // 逐轮上传：失败后若用户点「重试失败项」，仅重传失败的板卡
    QStringList todo = ips;
    bool anyFailed = false;
    bool cancelled = false;

    while (!todo.isEmpty())
    {
        ModelUploadDialog dialog(this, info.model_name_, todo);
        std::thread uploadThread(muRunUpload, &dialog, binPath, jsonPath, todo);
        dialog.exec();
        if (uploadThread.joinable())
        {
            uploadThread.join();
        }

        if (dialog.wasCancelled())
        {
            cancelled = true;
            anyFailed = true;
            break;
        }

        if (dialog.failedIps().isEmpty())
        {
            break;
        }

        anyFailed = true;
        if (dialog.retryRequested())
        {
            todo = dialog.failedIps();
            continue;
        }
        break;
    }

    LOG_INFO_STM("model upload finished, model:" << info.model_name_.toStdString()
        << ", cancelled:" << cancelled << ", anyFailed:" << anyFailed);

    return (!cancelled && !anyFailed);
}

bool PageAi::modelDelete(const ModelInfo& info)
{
    if (info.is_apply_)
    {
        LOG_ERROR_STM("model:" << info.model_id_.toStdString() << ", model name:" << info.model_name_.toStdString()
            << " applyed!");
        return false;
    }

    int lastDot = info.model_name_.lastIndexOf('.');
    QString name = (lastDot != -1) ? info.model_name_.left(lastDot) : info.model_name_;

    QStringList del_lists;
    del_lists.append(AI_DEV_MODEL_PATH + info.model_name_);
    del_lists.append(AI_DEV_MODEL_PATH + name + ".json");

    // 遍历每一层
    for (int idx = 0; idx < struCnfg.nLevelTotal; idx++)
    {
        // 遍历层的每一个相机
        for (int idy = 0; idy < struCnfg.struLevelInfo[idx].nUnitLevelTotal; idy++)
        {
            int cam_id = struCnfg.struLevelInfo[idx].nUnitId[idy];
            QString ip = ai_helper::GetAiIpByIndex(cam_id);
            auto it = sftp_worker_map.find(ip);
            if (sftp_worker_map.end() == it)
            {
                SftpWorker* worker = new SftpWorker(ip, AI_DEV_USER, AI_DEV_PWD);
                it = sftp_worker_map.insert(ip, worker);
            }

            bool ret = it.value()->onDeleteFilesSync(del_lists);
            LOG_INFO_STM("delete file from [" << ip.toStdString() << "] result:" << ret << ", cam id:" << cam_id);
            if (!ret)
            {
                return ret;
            }
        }

    }

    return true;
}

bool PageAi::modelApply(const ModelInfo& info)
{
    LOG_INFO_STM("model apply:" << info.model_name_.toStdString());
    /*
        x86_64 调用模型应用，永远都成功
    */
    #if (defined(Q_PROCESSOR_X86_64) || defined(__x86_64__)) && !defined(QT_NO_DEBUG)
        /* x86_64 Debug（PC 端调试）：没有真实 AI 板卡，模型上传直接视为成功，
        保证「上传 / 应用」界面流程可以走通；aarch64 真机 Release 仍走下面的完整校验 */
        LOG_INFO_STM("x86_64 debug build: skip model apply to board, model:"
            << info.model_name_.toStdString() << ", return true");
        return true;
    #endif

    ModelApply model_apply;
    model_apply.model_name_ = info.model_name_;
    QByteArray request = cmdworker::ModelApplyRequest(model_apply);

    QSet<QString> ipSet = getAiIpSet(tabBar);
    for (const QString& ip : ipSet)
    {
        QByteArray response;
        bool ok = CmdUdpManager::instance().onSendCommand(QHostAddress(ip), AI_UPD_CMD_PORT, request,
            response, AI_RESPONSE_TIMEOUT);

        if (!ok)
        {
            LOG_ERROR_STM("model apply ip:" << ip.toStdString() << " send command failed! requst body:" << request.toHex(' ').toUpper().toStdString());
            return false;
            continue;
        }

        CmdPackage cmd_pkg;
        ok = cmdworker::ParseCmdPkg(response, cmd_pkg);
        if (!ok)
        {
            LOG_ERROR_STM("model apply ip:" << ip.toStdString() << " parse resonpse failed! request body:" << request.toHex(' ').toUpper().toStdString()
                << ", response body:" << response.toHex(' ').toUpper().toStdString());
            return false;
        }

        int code = cmdworker::CommResponse(cmd_pkg).code_;

        if (AI_RESPONSE_SUCCESS != code)
        {
            LOG_ERROR_STM("model apply  ip:" << ip.toStdString() << " send command:" << request.toHex(' ').toUpper().toStdString() << ", response:"
                << response.toHex(' ').toUpper().toStdString() << ", code:" << code);
            return false;
        }

        LOG_INFO_STM("model apply  ip:" << ip.toStdString() << " send command:" << request.toHex(' ').toUpper().toStdString() << ", response:"
            << response.toHex(' ').toUpper().toStdString() << ", code:" << code);
    }

    return true;
}
