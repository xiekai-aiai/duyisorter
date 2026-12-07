/*
 * @Description: AI板卡磁盘空间卡片（表格 + 翻页）
 * @version:
 * @Author: xiekai
 * @Date: 2026-09-10 18:19:48
 */

#ifndef AIDISKINFOWIDGET_H
#define AIDISKINFOWIDGET_H

#include <QMap>
#include <QVector>
#include <QWidget>

class QLabel;
class QPushButton;

/*!
 * \brief AI 板卡磁盘空间卡片：标题 + 表格 + 说明 + 汇总，板卡超过一页时翻页
 */
class AiDiskInfoWidget : public QWidget
{
    Q_OBJECT
public:
    explicit AiDiskInfoWidget(QWidget* parent = nullptr);

signals:
    /*!
     * @brief: 磁盘信息刷新完成
     * @param {int} online 在线（查询成功）板卡数
     * @param {int} total  板卡总数
     */
    void diskInfoChanged(int online, int total);

public slots:
    /*!
     * @brief: 查询磁盘空间并刷新表格
     */
    void onRefresh();

    /*!
     * @brief: 上一页
     */
    void onPrevPage();

    /*!
     * @brief: 下一页
     */
    void onNextPage();

protected:
    /* 卡片高度变化时按可用高度重算每页行数（页面新增配置区后高度会变小） */
    void resizeEvent(QResizeEvent* event) override;

private:
    struct DiskRow
    {
        QLabel* idx{ nullptr };
        QLabel* dev{ nullptr };
        QLabel* ip{ nullptr };
        QLabel* size{ nullptr };
        QLabel* status{ nullptr };
    };

    void createPage();
    void showPage(int page);
    void updatePager();
    void updateSummary(int online, int lowSpace);
    static QString formatSpace(quint32 spaceMb, bool online);

    /*!
     * @brief: 根据相机数量，逐台查询 AI 板卡磁盘空间
     * @return {*} 板卡序号(从1开始) -> 剩余空间(M)，查询失败为 0
     */
    QMap<int, quint32> GetDiskInfo();

private:
    QVector<DiskRow> m_rows;            // 固定行数的表格行，数据不足时隐藏
    QMap<int, quint32> m_diskMap;       // 板卡序号 -> 剩余空间(M)
    int m_nPage{ 0 };                   // 当前页，从 0 开始
    int m_nPageCount{ 1 };              // 总页数
    int m_rowsPerPage{ 2 };             // 每页行数（按卡片高度自适应）
    QLabel* m_pageLab{ nullptr };       // 页码 "x / y"
    QPushButton* m_prevBtn{ nullptr };  // 上一页
    QPushButton* m_nextBtn{ nullptr };  // 下一页
    QLabel* m_sumLeft{ nullptr };       // 汇总：台数/在线数
    QLabel* m_sumRight{ nullptr };      // 汇总：剩余合计/空间不足
};

#endif // AIDISKINFOWIDGET_H
