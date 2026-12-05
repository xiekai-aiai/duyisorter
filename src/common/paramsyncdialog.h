/*!
 * \Copyright   Copyright (C) 2013 Hefei Duyi Optoelectronic Technology Inc.\n
 *              All rights reserved.
 * \file        paramsyncdialog.h
 * \brief       参数同步进度对话框：逐块显示 AI 板卡参数下发结果
 *              配色/布局与"模型上传"对话框保持一致（深色科技风）
 * \date        2026.12.01
 */
#ifndef PARAMSYNCDIALOG_H
#define PARAMSYNCDIALOG_H

#include <QDialog>
#include <QMap>
#include <QStringList>

class QLabel;
class QProgressBar;
class QPushButton;
class QStackedWidget;

class ParamSyncDialog : public QDialog
{
public:
    enum RowState
    {
        RowWait = 0,    //!< 等待同步
        RowSyncing,     //!< 同步中
        RowOk,          //!< 同步成功
        RowFail         //!< 同步失败
    };

    ParamSyncDialog(QWidget* parent, const QString& title, const QStringList& ips);
    ~ParamSyncDialog();

    /*! 右上角说明文字（如"AI板卡逐个下发中，请勿断电或退出"） */
    void setSubText(const QString& text);

    /*! 更新单块板卡状态：stage 左侧状态文字，right 右侧结果文字 */
    void setRowState(const QString& ip, RowState state, const QString& stage, const QString& right);

    /*! 结束同步：改标题、提示、显示关闭按钮并刷新统计 */
    void finishSync(const QString& title, const QString& hint);

private:
    struct RowUi
    {
        QLabel* dot;
        QLabel* ip;
        QLabel* stage;
        QProgressBar* bar;
        QLabel* right;
        int state;
    };

    void updateSummary();
    void updatePager();

    QLabel* m_title;
    QLabel* m_sub;
    QLabel* m_overallText;
    QLabel* m_overallPct;
    QProgressBar* m_overallBar;
    QLabel* m_chipOk;
    QLabel* m_chipFail;
    QLabel* m_chipWait;
    QLabel* m_hint;
    QPushButton* m_closeBtn;
    QStackedWidget* m_stack;    //!< 板卡列表分页容器（不要滚动条，用翻页按钮）
    QLabel* m_pageLab;          //!< 页码 x / y
    QPushButton* m_prevBtn;     //!< 上一页
    QPushButton* m_nextBtn;     //!< 下一页
    int m_page;                 //!< 当前页（0 基）
    int m_pageCount;            //!< 总页数
    QMap<QString, RowUi> m_rows;
    QStringList m_ips;
};

#endif // PARAMSYNCDIALOG_H
