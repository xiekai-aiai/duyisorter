/*
 * @Description: 算法设置-AI智能算法页面头文件
 * @version:
 * @Author: xiekai
 * @Date: 2026-09-08 15:23:00
 * @LastEditors: xiekai
 * @LastEditTime: 2026-09-23 13:38:34
 */
#ifndef AI_H
#define AI_H

#include <QMap>
#include <QWidget>
#include "functions.h"
#include <QSqlError>
#include <QSqlQuery>
#include "sortertypes.h"
#include "sftpworker.h"

class QLabel;
class QPushButton;
class QFrame;

 /*!
  * \brief ai参数类
  */
class PageAi : public QWidget
{
    Q_OBJECT

public:
    PageAi(QWidget* parent = 0);
    ~PageAi();
    bool setIntelParams();
    void resetIntelParams();
    void onUploadModel();
    void onDeleteModel();

signals:
    void pageUpdated();

public slots:
    // share
    void createPage();
    void updatePage();
    void layoutPage();
    void updateListWidget();
    void changeCurrentSlt(int index);
    //    void onApplyModeBtnPressed();
    void onCurrentRowChanged(int index);
    void onPrevPageClicked();
    void onNextPageClicked();

private:
    /**
     * @brief: 模型上传
     * @param {ModelInfo&} info
     * @return {*}
     */
    bool modelUpload(const ModelInfo& info);
    /**
     * @brief: 模型应用
     * @param {ModelInfo&} info
     * @return {*}
     */
    bool modelApply(const ModelInfo& info);

    /**
     * @brief: 删除模型
     * @param {ModelInfo&} info
     * @return {*}
     */
    bool modelDelete(const ModelInfo& info);

    /* 刷新卡片头部：识别组徽标 / 数量 / 页码与翻页按钮使能 */
    void refreshCardHeader();

private:
    MyTabBar* tabBar;
    myListWidget* modelListWidget;
    QMap<QString, SftpWorker*> sftp_worker_map;

    /* 模型列表卡片（布局参考 doc/AI模型列表_布局重设计_定稿.html） */
    QFrame*      modelCard{ nullptr };
    QLabel*      groupChip{ nullptr };
    QLabel*      countLabel{ nullptr };
    QLabel*      pageLabel{ nullptr };
    QLabel*      emptyLabel{ nullptr };
    QPushButton* prevPageBtn{ nullptr };
    QPushButton* nextPageBtn{ nullptr };
    int          m_pageIndex{ 0 };      //! 当前页码（0 起）
    int          m_modelTotal{ 0 };     //! 当前识别组模型总数

};

#endif // AI_H
