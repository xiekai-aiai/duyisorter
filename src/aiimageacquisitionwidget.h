/*
 * @Description: 图像采集配置卡片
 * @version:
 * @Author: xiekai
 * @Date: 2026-09-10 18:19:48
 */

#ifndef AIIMAGEACQUISITIONWIDGET_H
#define AIIMAGEACQUISITIONWIDGET_H

#include <QWidget>
#include "mylineedit.h"
#include "mycombobox.h"
#include "mypushbutton.h"

class AiImageAcquisitionWidget : public QWidget
{
    Q_OBJECT
public:
    explicit AiImageAcquisitionWidget(QWidget* parent = nullptr);

signals:

public slots:
    /**
     * @brief: 刷新页面配置参数
     * @return {*}
    */
    void onRefresh();

    /**
     * @brief: 保存页面配置
     * @return {*}
    */
    void onSave();

    /**
     * @brief: 采集图像 / 开启推理 互斥按钮点击
     * @return {*}
     */
    void onModeBtnClicked();

    /**
     * @brief: 处理采集张数点击事件
     * @return {*}
     */
    void onAcqPicNumLineEdtClicked();

private:
    /*!
     * @brief: 按当前模式刷新按钮高亮与采集张数可编辑状态
     * @param {bool} bWriteCfg 是否同步写入配置
     */
    void applyMode(bool bWriteCfg);

private:
    myLineEdit* acqPicNumLineEdt;       // 采集张数
    myPushButton* collectImgBtn;        // 采集图像（互斥选项）
    myPushButton* inferBtn;             // 开启推理（互斥选项）
    bool m_bCollectMode{ true };        // true=采集图像，false=开启推理
};

#endif // AIIMAGEACQUISITIONWIDGET_H
