/*
 * @Description: AI交互的类型定义文件
 * @version:
 * @Author: xiekai
 * @Date: 2026-09-11 15:26:28
 * @LastEditors: xiekai
 * @LastEditTime: 2026-12-09 09:44:17
 */
#ifndef SORTERTYPES_H
#define SORTERTYPES_H

#include <QString>
#include <QVector>
#include "globalparams.h"

 // 最大接收缓冲区(4M)
#define MAX_SOCKET_RCV_BUFFER 33554432

// 本地发送udp命令端口
#define SELF_UPD_CMD_PORT 19900
// 本地接受图片数据端口
#define SELF_UPD_VIDEO_PORT 19196

// 相机像素宽
#define CAM_PIXEL_WIDTH 1020

// AI设备接收udp命令端口
#define AI_UPD_CMD_PORT 9193
// AI响应超时时间
#define AI_RESPONSE_TIMEOUT 3000
// AI状态查询超时时间：状态页按秒轮询，单板只需看即时值，超时过长会拖慢整轮并造成请求叠加
#define AI_STATUS_RESPONSE_TIMEOUT 800
// AI设备第一个IP地址
#define AI_DEV_ONE_IP 126
// AI设备IP信息
#define AI_DEV_IP_FORMAT "192.168.4.%1"
// AI板卡用户名
#define AI_DEV_USER "root"
// AI板卡密码
#define AI_DEV_PWD "linaro"

// AI板卡响应失败
#define AI_RESPONSE_FAILED 0
// AI板卡响应成功
#define AI_RESPONSE_SUCCESS 1

// AI板卡SFTP采集图片目录
#define AI_DEV_IMG_ACQ_PATH "/ftp/image/"

// AI模型上传路径
#define AI_DEV_MODEL_PATH "/ftp/model/"


// 下载设备数量
#define AI_SFTP_DEV_NUM 2

// 兆
#define SPACEMB (1024 * 1024)

// 最小空间200MB
#define MIN_DOWN_SPACITY 200

// 变频器地址
#define VFD_ADDR 0x01
// 变频器写命令地址
#define VFD_WRITE_ADDR 0x06
// 变频器读命令地址
#define VFD_READ_ADDR 0x03
// 变频器启停寄存器地址
#define VFD_START_STOP_ADDR 0x2000
// 变频器频率寄存器地址
#define VFD_FREQUENCY_ADDR 0x2001
// 继电器启动命令
#define VFD_START_CMD 0x05
// 继电器停止命令
#define VFD_STOP_CMD 0x06

 // A类包包头和包尾
#define PKGA_HEAD0 0xA5
#define PKGA_HEAD1 0x5A
#define PKGA_TAIL0 0xFF
#define PKGA_TAIL1 0xFF

// 包头长度
#define IMG_PACKAGE_HEAD_LEN 4
// 数据包包头
#define IMG_PACKAGE_HEAD0 0xAA
#define IMG_PACKAGE_HEAD1 0xAA
#define IMG_PACKAGE_HEAD2 0xAA
#define IMG_PACKAGE_HEAD3 0xAA

// 最小A类包长度
#define MIN_PKGA_LEN 12

// 喷阀模型
#define MODEL_VAVLE_AI 0x01                    // AI模式
#define MODEL_VALVE_TRADITIONAL 0x02           // 传统喷阀模型

// 清灰
#define CLEAN_DUST_START_FLAG 1                // 开始清灰
#define CLEAN_DUST_STOP_FLAG 2                 // 停止清灰

// A类包编码
// 命令编码
#define CMD_CODE_COLLECT 0x0001                // 采集命令
#define CMD_CODE_GET_VERSION 0x0002            // 获取版本号命令
#define CMD_CODE_PIXEL 0x0003                  // 像元信息
#define CMD_CODE_MODEL_APPLY 0x0004            // 模型应用命令
#define CMD_CODE_MODEL_PARAM 0x0005            // 模型参数命令
#define CMD_CODE_DISK_SPACE 0x0006             // 磁盘空间命令
#define CMD_CODE_INFER 0x0007                  // 推理命令
#define CMD_CODE_IMG_PARAM 0x0008              // 图像参数命令
#define CMD_CODE_JETS_PARAM 0x0009             // 喷嘴参数命令
#define CMD_CODE_START_FIXED 0x000A            // 启动定检
#define CMD_CODE_STOP_FIXED 0x000B             // 停止定检
#define CMD_CODE_START_ORDER 0x000C            // 启动顺检
#define CMD_CODE_STOP_ORDER 0x000D             // 停止顺检
#define CMD_CODE_VALVE_MODE 0x000E             // 喷阀模式命令
#define CMD_CODE_VIWE 0x000F                   // 预览命令
#define CMD_CODE_EMULATE 0x0010                // 仿真命令
#define CMD_CODE_IP_MODIFY 0x0011              // ip修改命令
#define CMD_CODE_AREA_SELECT 0x0012            // 面积选择命令
#define CMD_CODE_AI_STATUS 0x0013              // AI状态命令
#define CMD_CODE_VIEW_NEW 0x0014               // 新预览命令
#define CMD_CODE_CLEAN_DUST 0x0015             // 清灰命令

// 命令长度
#define CMD_LEN_COLLECT 3                     // 采集命令
#define CMD_LEN_GET_VERSION 0                 // 获取版本号命令
#define CMD_LEN_PIXEL 6                       // 像元信息
#define CMD_LEN_DISK_SPACE 0                  // 磁盘空间命令
#define CMD_LEN_INFER 1                       // 推理命令
#define CMD_LEN_MODEL_PARAM 2                 // 模型参数
#define CMD_LEN_MODEL_PARAM_AREA 5            // 带面积的模型参数
#define CMD_LEN_IMG_PARAM 10                  // 图像参数命令
#define CMD_LEN_JETS_PARAM 6                  // 喷阀参数命令
#define CMD_LEN_START_FIXED 4                 // 启动定检
#define CMD_LEN_STOP_FIXED 2                  // 停止定检
#define CMD_LEN_START_ORDER 4                 // 启动顺检
#define CMD_LEN_STOP_ORDER 2                  // 停止顺检
#define CMD_LEN_VALVE_MODE 1                  // 喷阀模式命令
#define CMD_LEN_VIWE 1                        // 预览命令
#define CMD_LEN_IP_MODIFY 13                  // ip修改命令
#define CMD_LEN_AREA_SELECT 4                 // 面积选择命令
#define CMD_LEN_VIWE_NEW 1                    // 新预览命令
#define CMD_LEN_CLEAN_DUST 1                  // 清灰命令

// 错误编码
#define CMD_CODE_FAIL 0                       // 错误编码
#define CMD_CODE_SUCCESS 1                    // 成功编码

#define GROUP_NAME_AI "AI"                    // AI分组名称
#define GROUP_NAME_VFD "VFD"                  // 变频器分组名称

// AI状态错误码
#define AI_STATUS_ERR_NONE 0                   // 正常
#define AI_STATUS_ERR_DATA 1                   // 无数据
#define AI_STATUS_ERR_PKG  2                   // 第一个包序号异常

// 命令包信息
typedef struct __cmd_package_
{
    quint16 addr_;                             // 模块地址
    quint16 cmd_;                              // 命令编码
    quint16 cmd_len_;                          // 命令长度
    QByteArray cmd_data_;                      // 命令数据
    quint16 crc_;                              // crc校验数据
} CmdPackage;

// AI服务的版本号
typedef struct __version_info_
{
    QString version_;                          // 版本信息
} VersionInfo;

// AI服务器的磁盘空间
typedef struct __ai_space_
{
    quint32 space_;                            // 磁盘空间，单位M
} SpaceInfo;

// AI状态信息
typedef struct __ai_status_info_
{
    bool valid_{ true };                       // 本次应答是否有效：超时/解析失败为 false，展示时保留上次数值
    quint32 discard_num_{ 0 };                 // 丢包数量
    quint16 ai_cost_{ 0 };                     // AI耗时，单位微秒
    quint32 timeout_num_{ 0 };                 // 超时数量
    quint8 err_code_{ 0 };                     // 错误码，0：正常 1：无数据 2：第一个包序号异常
} AiStatusInfo;

// 图像采集参数
typedef struct __img_collect_param_
{
    quint8 start_;                             // 启动标识 0：停止 1：启动
    quint16 num_;                              // 采集张数
} ImgCollectParam;

// AI通用响应信息
typedef struct __ai_comm_response_
{
    quint8 code_;                              // 0： 失败 1： 成功
} AiCommResponse;

// 像元信息
typedef struct __ai_pixel_info_
{
    quint8 type_;                              // 像元类型
    quint8 cam_no_;                            // 相机编号
    quint16 begin_pixel_;                      // 起始像元
    quint16 end_pixel_;                        // 结束像元
} AiPixelInfo;

// 模型参数
typedef struct __model_param_
{
    quint8 cls_id_;                            // 模型分类ID
    quint8 threshold_;                         // 阈值, 取值范围0~100
    quint8 area_model_;                        // 面积模式
    quint16 area_threshold_;                   // 面积阈值
} ModelParam;

// 模型应用
typedef struct __model_apply_
{
    QString model_name_;                       // 模型名称
} ModelApply;

// 图像推理
typedef struct __img_infer_param_
{
    quint8 start_;                             // 启动标识 0：停止 1：启动
} ImgInferParam;


// 图像高度参数
typedef struct __img_height_param_
{
    quint16 infer_height_;                     // 推理图像高度
    quint16 collect_height_;                   // 采集图像高度
    quint16 img_view_height_;                  // 图像显示高度
    quint16 video_view_height_;                // 视频显示高度
    quint16 sliding_step_;                     // 滑动步长高度, 0表示不采用滑动步长
} ImgHeightParam;

// 喷阀参数
typedef struct __jets_param_
{
    quint8 jets_num_;                          // 喷嘴数
    quint8 blow_time_;                         // 吹气时间(0.1 ms)
    quint16 fixed_delay_;                      // 固定延时时间(0.1 ms)
    quint16 dynamics_delay_;                   // 动态延时时间(0.1 ms)
} JetsParam;

// 定检参数
typedef struct __fixed_check_param_
{
    quint8 valve_no_;                          // 定检喷阀编号
    quint8 injector_no_;                       // 喷嘴编号
    quint16 interval_;                         // 定检间隔时间(ms)
} FixedCheckParam;

// 顺检参数
typedef struct __order_check_param_
{
    quint8 valve_no_;                         // 顺检喷阀编号
    quint8 injector_no_;                      // 起始喷嘴编号
    quint16 interval_;                        // 定检间隔时间(ms)
} OrderCheckParam;

// 仿真参数
typedef struct __emulate_param_
{
    QString model_name_;                      // 模型名称
    QString img_name_;                        // 图像路径
} EmulateParam;

// 目标信息
typedef struct __obj_info_
{
    quint8 cls_id_;                           // 类别
    quint8 score_;                            // 得分
    quint16 x_;
    quint16 y_;
    quint16 w_;
    quint16 h_;
} ObjInfo;

// 仿真结果
typedef struct __emulate_res_info_
{
    quint8 pic_len_;                          // 图片名称长度
    QString pic_name_;                        // 图片名称
    quint8 code_;                             // 0： 失败 1： 成功
    QVector<ObjInfo> obj_infos_;              // 目标信息
} EmulateResInfo;

// 图片视频预览参数
typedef struct __view_param_
{
    quint8 flag_;                             // 0: 图片预览 1: 启动视频预览 2: 停止视频预览
} ViewParam;

// 面积参数
typedef struct __area_param_
{
    quint16 min_area_;                        // 最小面积
    quint16 bg_distance_;                     // 背景距离阈值
} AreaParam;

// 喷阀模式
typedef struct __valve_mode_param_
{
    quint8 mode_;                             // 喷阀模式 1: AI 2: 传统 3: AI+传统
} ValveModeParam;


typedef struct __ai_cfg_info_
{
    quint16 infer_height_{ 0 };               // 推理图像高度
    quint16 collect_height_{ 0 };             // 采集图像高度
    quint16 img_view_height_{ 0 };            // 图像显示高度
    quint16 video_view_height_{ 0 };          // 视频显示高度
    quint16 sliding_step_{ 0 };               // 滑动步长高度, 0表示不采用滑动步长
} AiCfgInfo;

typedef struct __time_cfg_info_
{
    bool enable_spray_valve_{ false };        // 是否开启喷阀
    quint8 trad_blow_time_{ 0 };              // 传统吹气时间
    quint16 trad_delay_time_{ 0 };            // 传统延迟时间
    quint8 jets_num_{ 0 };                    // 喷嘴数
    quint8 blow_time_{ 0 };                   // 吹气时间(0.1 ms)
    quint16 fixed_delay_{ 0 };                // 固定延时时间(0.1 ms)
    quint16 dynamics_delay_{ 0 };             // 动态延时时间(0.1 ms)
} TimeCfgInfo;

typedef struct __config_item__
{
    int id;
    QString group_name_;                      // 分组名称
    QString param_name_;                      // 参数名称
    QString param_value_;                     // 参数值
} ConfigItem;

// 下载进度
typedef struct __down_progress_item_
{
    int idx_{ 0 };                            // 索引
    int current_num_;                         // 当前下载数量
    int total_num_;                           // 总体下载数量
    bool finished_{ false };                  // 下载是否完成
    bool success_{ false };                   // 下载是否成功
} DownProgressItem;

// 模型信息
typedef struct __model_info__
{
    quint32 id_;                            // 数据库自增id
    QString model_id_;                      // 模型id
    QString model_name_;                    // 模型名称
    bool is_apply_;                         // 是否应用
    bool is_upload_;                        // 是否已经上传
} ModelInfo;

// 模型的类别参数
typedef struct __model_cls_param_
{
    QString model_id_;                      // 模型id
    quint8 cls_id_;                         // 类别id
    QString cls_name_;                      // 类别名称
    quint16 level_;                         // 层
    quint16 identify_grp_;                  // 识别分组
    quint8 threshold_;                      // 类别阈值
    bool is_apply_;                         // 是否应用
    quint8 area_model_;                     // 面积模型(0: 不开启 1: 选大 2: 选小)
    quint16 area_threshold_;                // 面积阈值
} ModelClsParam;

typedef struct __clean_dust_param_
{
    quint8 flag_;                           // 1: 启动清灰 2: 停止清灰
} CleanDustParam;

typedef struct __vfd_cfg_info_
{
    bool enable_;                           // 是否使能变频器       
    float frequency_;                       // 振动频率
} VfdCfgInfo;

#endif // SORTERTYPES_H
