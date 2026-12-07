/*
 * @Description: 深度学习设备页面（图像采集 + AI板卡磁盘空间）
 * @version:
 * @Author: xiekai
 * @Date: 2026-09-17 19:33:07
 */
#ifndef AIDEVICEWIDGET_H
#define AIDEVICEWIDGET_H

#include <QWidget>
#include <QThread>
#include <QVector>
#include <QMutex>
#include <QListWidget>
#include <QStackedWidget>
#include "mylistwidget.h"
#include "mypushbutton.h"
#include "sftpworker.h"
#include "sortertypes.h"
#include "aidiskinfowidget.h"
#include "aiimageacquisitionwidget.h"

class QLabel;
class QPushButton;
class myValueBox;

class ImageDownloadDialog;

class AiDeviceWidget : public QWidget
{
    Q_OBJECT
public:
    explicit AiDeviceWidget(QWidget* parent = nullptr);
    ~AiDeviceWidget();

signals:
    void backToHomePageSig();

public slots:
    /**
     * @brief: 刷新图像采集配置与 AI 板卡磁盘空间
     * @return {*}
     */
    void onRefresh();

    /**
     * @brief: 磁盘信息刷新完成，更新在线板卡数量
     * @param {int} online 在线板卡数
     * @param {int} total  板卡总数
     * @return {*}
     */
    void onDiskInfoChanged(int online, int total);

    /**
     * @brief: 应用按钮按下槽函数
     * @return {*}
     */
    void onApplyBtnPressed();

    /**
     * @brief: 返回按钮按下槽函数
     * @return {*}
     */
    void onBackBtnPressed();

    /**
     * @brief: 下载按钮按下槽函数
     * @return {*}
     */
    void onDownBtnPressed();

    /**
     * @brief: 下载完成
     * @param {int} idx
     * @param {bool} success
     * @return {*}
     */
    void onDownloadFinished(int idx, bool success);

    /**
     * @brief: 下载进度
     * @param {int} idx
     * @param {int} current
     * @param {int} total
     * @return {*}
     */
    void onProgressChanged(int idx, int current, int total);

protected:
    /* 页面显示时延迟刷新（磁盘查询为同步 UDP，不能在切页事件里阻塞） */
    void showEvent(QShowEvent* event) override;

private:
    void createPage();
    void createCfgCard();
    void loadAiCfg();
    void setBoardType(int idx);     //! 刷新 X5/QW 切换按钮的选中样式
    void destroySftp();

private:
    QVector<QThread*> sftpThreads;              // sftp下载线程
    QVector<SftpWorker*> sftpWorkers;           // sftp下载工作者
    ImageDownloadDialog* progressDlg;           // 下载进度对话框（总进度 + 逐板进度）
    myPushButton* downBtn;                      // 下载按钮
    myPushButton* backBtn;                      // 返回按钮
    myPushButton* applyBtn;                     // 应用按钮
    AiImageAcquisitionWidget* m_acqCard{ nullptr };   // 图像采集卡片
    QWidget* m_cfgCard{ nullptr };                    // 深度学习配置卡片（参数由系统设置页迁入）
    myValueBox* m_cfgBox[4]{ nullptr };               // 采集/智能采集图片/视频预览/复选高度
    QPushButton* m_boardTypeBtn[2]{ nullptr, nullptr }; // AI 板卡类型：X5 / QW（一次/二次同款样式）
    int m_boardTypeIdx{ 0 };                          // 0=X5 1=QW
    AiDiskInfoWidget* m_diskCard{ nullptr };          // AI 板卡磁盘空间卡片
    QLabel* m_onlineLab{ nullptr };                   // 页头：在线板卡数量
    QMutex mutex;
    DownProgressItem downProgressArr[AI_SFTP_DEV_NUM];
};

#endif // AIDEVICEWIDGET_H
