#ifndef ARITHENABLE_H
#define ARITHENABLE_H

#include <QWidget>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QFormLayout>
#include <QScrollArea>
#include "functions.h"

/*!
 * \brief 算法图标控件
 * 直接绘制 QPixmap，避免样式表/父控件禁用态把图标渲染成灰度
 */
class AlgoIconWidget : public QWidget
{
public:
    explicit AlgoIconWidget(QWidget* parent = 0) : QWidget(parent) {}

    void setIconPixmap(const QPixmap& pm)
    {
        m_pm = pm;
        update();
    }

protected:
    void paintEvent(QPaintEvent*)
    {
        if (m_pm.isNull())
        {
            return;
        }
        QPainter p(this);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.drawPixmap(0, 0, m_pm);
    }

private:
    QPixmap m_pm;
};

/*!
 * \brief 彩色机型识别参数类
 */
class PageIdentify : public QWidget
{
    Q_OBJECT

public:
    PageIdentify(QWidget *parent = 0);
    ~PageIdentify();

    void setIdentifyParams();
    void resetIdentifyParams();
    int  getMatAssembleMode();
    void setMatAssembleMode();
    int  getArithmeticEnable();
    void setArithmeticEnable();
    QList<int> getMatAssembleModeList();
    QString getMatAssembleModeName(int mode);

signals:
    void pageUpdated();
    void pageChanged(int pageId);
    void sArithmeticChanged(int count);

public slots:
    void resetArithmeticEnable();
    void changePage(int pageId);
    void setMatModeCombo(int index);
    void setArithButton(int btnId);
    void changeCurrentSlt(int index);

    void updateMatModeCombo(int mode);
    void updateArithmeticList();
    void updateArithmeticName();
    void updateArithmeticState();
    void updateArithmeticLayout();

    void createArithmeticList();
    void createPage();
    void updatePage();
    void layoutPage();

private:
    MyTabBar                *tabBar;
    QSignalMapper           *sigBoxMapper;
    QSignalMapper           *sigBtnMapper;
    QVector<MyCheckBox *>   arithmeticBox;
    QVector<myPushButton *> arithmeticBtn;
    QVector<QLabel *>       arithmeticIdxLab;       //! 卡片数字编号
    QVector<AlgoIconWidget *> arithmeticIconLab;    //! 卡片左侧算法图标
    QVector<QLabel *>       arithmeticNameLab;      //! 卡片算法名称
    QVector<QLabel *>       arithmeticDescLab;      //! 卡片右侧简短说明
    myLabel                 *matModeLabel;
    MyComboBox              *matModeCombo;
    QWidget                 *arithmeticGroup;

    QHBoxLayout             *matModeLayout;
    QVector<QFormLayout *>   arithmeticLayout;
    QGridLayout             *gridLayout;

    QVector<int>            arithmeticSeq;

    QVector<MyCheckBox *>   InfParamsBox;
    QVector<myPushButton *> InfParamsBtn;
    QVector<QFormLayout *>  InfParamsLayout;

    int m_nMatMode;
    int m_nArithmeticEnable[MAX_LEVEL][MAX_GROUP_IDTNTIFY][ARITHMETIC_TOTAL];  // 三维：level × group × arith
    bool m_bInitialized;  // 构造完成前为 false，防止 UI setChecked 误触发全量写回 struCnfp
};

#endif // ARITHENABLE_H
