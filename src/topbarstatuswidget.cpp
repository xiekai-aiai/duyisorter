#include "topbarstatuswidget.h"

#include <QPainter>
#include <QFile>
#include <QCoreApplication>
#include <QFont>
#include <QFontMetrics>
#include <QLinearGradient>
#include <QString>
#include <QtMath>

#include "globalparams.h"
#include "mylanguage.h"

/* 素材目录：状态图标在 topbar_anim2，分段条/顶栏底色在 topbar_anim */
#define TOPBAR_ASSET_DIR2  ":/res/png2/topbar_anim2/"
#define TOPBAR_ASSET_DIR   ":/res/png2/topbar_anim/"

/* 状态区布局参数（1024x768 基准）
   状态区只覆盖“开始工作”按钮左侧，按钮与时钟由主界面真实控件显示 */
#define STATUS_LEFT        18       // 状态图标左边距
#define STATUS_ICON_SIZE   26       // 状态图标尺寸
#define STATUS_ICON_GAP    12       // 图标与文字间距
#define STATUS_RIGHT_GAP   16       // 呼吸灯右边距
#define STATUS_FALLBACK_W  600      // 未取到按钮位置时的兜底宽度
#define WORK_RIGHT_GAP     12       // 状态区与“开始工作”按钮的间距
#define LAMP_RADIUS        5        // 呼吸灯灯芯半径
#define LAMP_GLOW_RADIUS   10       // 呼吸灯光晕半径
#define LAMP_TEXT_GAP      14       // 文字与呼吸灯间距

//////////////////////////////// TopBarStatusWidget ////////////////////////////////

TopBarStatusWidget::TopBarStatusWidget(QWidget* parent)
    : QWidget(parent),
      m_running(false),
      m_fade(0),
      m_fade_target(0),
      m_phase(0),
      m_work_button(0)
{
    setFixedHeight(TOPBAR_STATUS_HEIGHT);

    m_state_normal  = loadAsset(TOPBAR_ASSET_DIR2, "stateNormal.png");
    m_state_alarm   = loadAsset(TOPBAR_ASSET_DIR2, "stateAlarm.png");
    m_topbar_bg     = loadAsset(TOPBAR_ASSET_DIR, "topbarBg.png");

    // 正常态图标素材是绿色的，这里按 alpha 重新着色成白色，与白色“正常运行”文字统一
    if (!m_state_normal.isNull())
    {
        m_state_normal_white = QPixmap(m_state_normal.size());
        m_state_normal_white.fill(Qt::transparent);
        QPainter icon_painter(&m_state_normal_white);
        icon_painter.drawPixmap(0, 0, m_state_normal);
        icon_painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        icon_painter.fillRect(m_state_normal_white.rect(), Qt::white);
        icon_painter.end();
    }

    m_anim_timer.setInterval(80);
    connect(&m_anim_timer, SIGNAL(timeout()), this, SLOT(onAnimTimeout()));

    hide();
}

void TopBarStatusWidget::setWorkButton(QWidget* button)
{
    m_work_button = button;
}

void TopBarStatusWidget::setRunning(bool running)
{
    if (m_running == running)
    {
        return;
    }

    m_running = running;

    if (running)
    {
        // 状态区只占“开始工作”按钮左侧区域，按钮和时钟保持空闲态位置不动
        if (m_work_button != 0 && parentWidget() != 0)
        {
            QWidget* row = m_work_button->parentWidget();
            if (row != 0)
            {
                const QPoint row_pos = row->mapTo(parentWidget(), QPoint(0, 0));
                const QPoint btn_pos = m_work_button->mapTo(parentWidget(), QPoint(0, 0));

                int right = btn_pos.x() - WORK_RIGHT_GAP;
                if (right < row_pos.x() + 200)
                {
                    right = row_pos.x() + STATUS_FALLBACK_W;
                }
                setGeometry(row_pos.x(), row_pos.y(),
                            right - row_pos.x(), row->height());
            }
        }

        // 顶栏不再轮询 AI 板卡，异常描述恒为空，只显示正常态
        m_alarm_text.clear();
        m_phase = 0;
        m_fade = 0;
        m_fade_target = 255;

        m_anim_timer.start();

        show();
        raise();
        update();
    }
    else
    {
        m_fade_target = 0;
        m_anim_timer.start();
    }
}

void TopBarStatusWidget::onAnimTimeout()
{
    if (m_fade < m_fade_target)
    {
        m_fade = qMin(m_fade_target, m_fade + 48);
        update();
    }
    else if (m_fade > m_fade_target)
    {
        m_fade = qMax(m_fade_target, m_fade - 48);
        update();

        if (m_fade <= 0)
        {
            m_anim_timer.stop();
            hide();
            return;
        }
    }
    else if (!m_running)
    {
        // 已完全淡出，停止刷新
        m_anim_timer.stop();
        hide();
        return;
    }

    if (m_running && m_fade >= m_fade_target)
    {
        ++m_phase;
        update();
    }
}

QPixmap TopBarStatusWidget::loadAsset(const QString& dir, const QString& name) const
{
    const QString res_path = dir + name;
    if (QFile::exists(res_path))
    {
        return QPixmap(res_path);
    }

    // 兼容素材未打进qrc时，从可执行文件同级的res目录读取
    const QString disk_path = QCoreApplication::applicationDirPath()
                              + "/res/png2/" + dir.section('/', -2, -2) + "/" + name;
    if (QFile::exists(disk_path))
    {
        return QPixmap(disk_path);
    }

    return QPixmap();
}

void TopBarStatusWidget::paintEvent(QPaintEvent*)
{
    if (m_fade <= 0)
    {
        return;
    }

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.setOpacity(qBound(0, m_fade, 255) / 255.0);

    // 背景与主界面使用同一张背景图、同一取样位置，盖住左侧工具按钮且无割裂感
    bool bg_painted = false;
    if (parentWidget() != 0)
    {
        const QPixmap parent_bg = parentWidget()->palette()
                                  .brush(parentWidget()->backgroundRole()).texture();
        if (!parent_bg.isNull() && parent_bg.size() == parentWidget()->size())
        {
            painter.drawPixmap(rect(), parent_bg, geometry());
            bg_painted = true;
        }
    }

    if (!bg_painted)
    {
        if (!m_topbar_bg.isNull())
        {
            painter.drawPixmap(rect(), m_topbar_bg);
        }
        else
        {
            QLinearGradient bg(0, 0, 0, height());
            bg.setColorAt(0.0, QColor(4, 16, 28));
            bg.setColorAt(1.0, QColor(8, 26, 40));
            painter.fillRect(rect(), bg);
        }
    }

    drawStatus(painter);
}

void TopBarStatusWidget::drawStatus(QPainter& painter) const
{
    const bool alarm = !m_alarm_text.isEmpty();
    // 正常态：图标与“正常运行”文字统一白色；异常态保持红色
    const QColor accent = alarm ? QColor(255, 79, 94) : QColor(255, 255, 255);

    // 状态图标与文字整体在高度上居中，与“开始工作”按钮中心对齐
    const int center_y = height() / 2;
    const QRect icon_rect(STATUS_LEFT, center_y - STATUS_ICON_SIZE / 2,
                          STATUS_ICON_SIZE, STATUS_ICON_SIZE);
    const QPixmap& icon = alarm ? m_state_alarm
                                : (m_state_normal_white.isNull() ? m_state_normal : m_state_normal_white);
    if (!icon.isNull())
    {
        painter.drawPixmap(icon_rect, icon);
    }
    else
    {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(accent, 2));
        painter.drawRoundedRect(icon_rect.adjusted(1, 1, -1, -1), 4, 4);

        if (alarm)
        {
            painter.drawLine(icon_rect.center().x(), icon_rect.top() + 7,
                             icon_rect.center().x(), icon_rect.bottom() - 11);
            painter.setBrush(accent);
            painter.setPen(Qt::NoPen);
            painter.drawEllipse(QPointF(icon_rect.center().x(), icon_rect.bottom() - 6), 1.6, 1.6);
        }
        else
        {
            painter.drawLine(icon_rect.left() + 7, icon_rect.center().y(),
                             icon_rect.center().x() - 1, icon_rect.bottom() - 8);
            painter.drawLine(icon_rect.center().x() - 1, icon_rect.bottom() - 8,
                             icon_rect.right() - 6, icon_rect.top() + 8);
        }
    }

    // 状态文字：顶栏只显示“正常运行”，AI 丢包/超时等明细改在 AI 状态页面按需查询
    const bool chinese = (struCnfg.nLang == LANG_CHS || struCnfg.nLang == LANG_CHT);
    const QString text = alarm ? m_alarm_text
                               : (chinese ? myLan.normal + QString::fromUtf8("运行") : myLan.normal);

    const int text_left = icon_rect.right() + 1 + STATUS_ICON_GAP;

    // 呼吸灯固定在状态区右端（紧邻“开始工作”按钮），文字宽度需要让出灯位
    const int lamp_center_x = width() - STATUS_RIGHT_GAP - LAMP_GLOW_RADIUS;
    const int text_width = qMax(0, lamp_center_x - LAMP_GLOW_RADIUS - LAMP_TEXT_GAP - text_left);

    // 异常描述可能较长，18px 放不下时自动降到 15px，仍放不下再省略
    int pixel_size = 18;
    QFont text_font = font();
    text_font.setPixelSize(pixel_size);
    text_font.setBold(true);
    QFontMetrics text_metrics(text_font);
    if (alarm && text_metrics.horizontalAdvance(text) > text_width)
    {
        pixel_size = 15;
        text_font.setPixelSize(pixel_size);
        text_metrics = QFontMetrics(text_font);
    }

    painter.setFont(text_font);
    painter.setPen(accent);
    painter.drawText(QRect(text_left, center_y - 15, text_width, 30),
                     Qt::AlignLeft | Qt::AlignVCenter,
                     text_metrics.elidedText(text, Qt::ElideRight, text_width));

    drawBreathLamp(painter, lamp_center_x, center_y);
}

/* 呼吸灯：正常绿色、异常红色，亮度按正弦缓慢起伏（不做跑马灯流动） */
void TopBarStatusWidget::drawBreathLamp(QPainter& painter, int center_x, int center_y) const
{
    const bool alarm = !m_alarm_text.isEmpty();
    const QColor color = alarm ? QColor(255, 79, 94) : QColor(53, 224, 138);

    const double phase = (m_phase % 24) * 2.0 * 3.14159265358979 / 24.0;   // 80ms * 24 ≈ 1.9s 一个呼吸周期
    const double breath = 0.25 + 0.75 * (0.5 + 0.5 * qSin(phase));

    painter.setPen(Qt::NoPen);

    // 外圈光晕
    QColor glow = color;
    glow.setAlphaF(0.20 * breath);
    painter.setBrush(glow);
    painter.drawEllipse(QPointF(center_x, center_y), LAMP_GLOW_RADIUS, LAMP_GLOW_RADIUS);

    // 灯芯
    QColor core = color;
    core.setAlphaF(breath);
    painter.setBrush(core);
    painter.drawEllipse(QPointF(center_x, center_y), LAMP_RADIUS, LAMP_RADIUS);
}
