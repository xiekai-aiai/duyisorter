#ifndef TOPBARSTATUSWIDGET_H
#define TOPBARSTATUSWIDGET_H

#include <QWidget>
#include <QPixmap>
#include <QTimer>
#include <QRect>
#include <QString>

/* 运行态顶部状态栏高度（主界面布局按此高度让位） */
#define TOPBAR_STATUS_HEIGHT 60

/*!
 * \brief 开始工作后的顶部实时状态显示
 * 只覆盖“开始工作”按钮左侧区域，直接显示状态图标、状态文字，
 * 文字右侧（紧邻“开始工作”按钮）是一颗呼吸灯：正常绿色、异常红色；
 * “开始工作”按钮与右侧时钟继续复用主界面的真实控件，位置保持不变
 *
 * 注意：这里不再启动任何线程轮询 AI 板卡状态。
 * AI 状态只在停留在「AI 状态」页面时由 StatusInfoPage 按需查询用于展示，
 * 避免持续占用 AI 板卡（尤其是清微板卡）的通信资源。
 */
class TopBarStatusWidget : public QWidget
{
    Q_OBJECT
public:
    explicit TopBarStatusWidget(QWidget* parent = 0);

    bool isRunning() const { return m_running; }

    /*! 指定主界面“开始工作”按钮，状态区右边界按其位置对齐 */
    void setWorkButton(QWidget* button);

public slots:
    void setRunning(bool running);

protected:
    void paintEvent(QPaintEvent* event);

private slots:
    void onAnimTimeout();

private:
    QPixmap loadAsset(const QString& dir, const QString& name) const;
    void drawStatus(QPainter& painter) const;
    void drawBreathLamp(QPainter& painter, int center_x, int center_y) const;

private:
    bool m_running;             // 是否处于运行态
    int m_fade;                 // 入场/退场透明度 0~255
    int m_fade_target;          // 目标透明度
    int m_phase;                // 呼吸灯相位
    QString m_alarm_text;       // 异常描述，空表示正常

    QTimer m_anim_timer;        // 呼吸灯/淡入淡出动画
    QWidget* m_work_button;     // 主界面“开始工作”按钮，用于确定状态区右边界

    QPixmap m_state_normal;     // stateNormal.png    正常状态图标
    QPixmap m_state_normal_white;   // stateNormal.png 的白色版本（正常态图标/文字统一白色）
    QPixmap m_state_alarm;      // stateAlarm.png     异常状态图标
    QPixmap m_topbar_bg;        // topbarBg.png       顶栏底色
};

#endif // TOPBARSTATUSWIDGET_H
