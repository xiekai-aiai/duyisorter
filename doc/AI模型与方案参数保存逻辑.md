# AI 模型算法参数的保存逻辑梳理

> 结论先行：**选用 AI 模型后，方案里保存的是「模型 ID + 每类算法参数 + 色差阈值 + AI 喷阀时间」，模型文件本体和类别名称不在方案里**。
> 模型本体、类别名称/数量存在 `sorter.db` 和 `userdata/model/` 下，方案只引用 modelId。

---

## 一、三类数据的存放位置

| 数据 | 存放位置 | 是否随方案切换 |
|---|---|---|
| 模型 ID（每个识别组选了哪个模型） | 方案文件 `3-14-<层>-<识别组>-17-0` | ✅ 是 |
| 每个类别的算法参数（阈值/是否启用/面积模型/面积阈值） | 方案文件 `3-14-<层>-<识别组>-17-1-<序号>` | ✅ 是 |
| 色差阈值（bg_distance） | 方案文件 `3-14-<层>-<识别组>-17-2` | ✅ 是 |
| AI 固定延迟 / 动态延迟 / 吹气时间 | 方案文件 `3-15-<层>-<剔除组>-63 / 64 / 65` | ✅ 是 |
| AI 总开关 | 方案文件 `3-20` | ✅ 是 |
| 模型本体（.bin/.rknn 等） | `<exe>/userdata/model/<modelId>/` | ❌ 全局共享 |
| 模型名称、类别名称、类别数量、上传/应用标记 | `<exe>/userdata/db/sorter.db` 的 `model_info` / `model_params` 表 | ❌ 全局共享 |

> x86 调试时 `<exe>` = `debug/app`；ARM 板卡 `<exe>` = `/opt/app`。
> 方案文件位于 `APP_PATH/userdata/cnf/20130810120030`（主文件）与 `20130810120030_2`（备份）。

---

## 二、内存中的数据结构

定义在 [globalparams.h](file:///Users/thinklic/Desktop/duyisorter_xinxin3568/src/globalparams.h#L863-L880)：

```cpp
/* 单个类别的算法参数，固定 10 个槽位 */
typedef struct stru_ai_cls_para {
    quint8  cls_id_;           // 类别 id（对应模型里的类别序号）
    quint8  threshold_;        // 类别阈值（置信度）
    bool    is_apply_;         // 该类别是否启用
    quint8  area_model_;       // 面积模型 0 不启用 / 1 选大 / 2 选小
    quint16 area_threshold_;   // 面积阈值
} stu_ai_cls_para;

/* 每个识别组一套 AI 参数 */
typedef struct stru_ai {
    char            modelId[MAX_NAME];                 // AI 模型 ID
    quint8          color_diff_threshold_;             // 色差阈值 0~255
    stu_ai_cls_para struAiClsPara[MODEL_MAX_CLS_NUM];  // MODEL_MAX_CLS_NUM = 10
} stu_ai;
```

挂载位置：`struCnfp.struGroupIdentify[层][识别组].struAi`。
AI 喷阀时间挂在剔除组：`struCnfp.struGroupTick[层][剔除组].aiEjectorDelay / aiEjectorDynamicDelay / aiEjectorBlowTime`。

---

## 三、方案文件里的 AI 键

保存键名在 [paramsprofile.cpp:2520-2560](file:///Users/thinklic/Desktop/duyisorter_xinxin3568/src/params/paramsprofile.cpp#L2520-L2560) 生成，读取在 [L600-L660](file:///Users/thinklic/Desktop/duyisorter_xinxin3568/src/params/paramsprofile.cpp#L600-L660)。

| 键格式 | 含义 | 取值示例 |
|---|---|---|
| `3-20` | AI 总开关 `enableAi` | `true` |
| `3-14-<层>-<识别组>-17-0` | 该识别组使用的模型 ID | `m_20261120_01` |
| `3-14-<层>-<识别组>-17-1-<k>` | 第 k 个类别的参数串，k = 0~9 | `1,3,85,0,0` |
| `3-14-<层>-<识别组>-17-2` | 色差阈值 | `30` |
| `3-15-<层>-<剔除组>-63` | AI 固定延迟（µs 级计数） | `120` |
| `3-15-<层>-<剔除组>-64` | AI 动态延迟 | `40` |
| `3-15-<层>-<剔除组>-65` | AI 吹气时间 | `90` |

> 段号不是二选一：`3-14-<层>-<识别组>-…` 是**识别组**结构 `struGroupIdentify[层][识别组]` 的整段参数（灰度、形选、AI 的 `17-*` 等都在这里）；`3-15-<层>-<剔除组>-…` 是**剔除组**结构 `struGroupTick[层][剔除组]` 的整段参数（喷阀时间、AI 延迟 63/64/65 等）。AI 类别参数永远挂在 `3-14`，不会出现在 `3-15`。

类别参数串的 5 个字段顺序固定（[L2541-L2545](file:///Users/thinklic/Desktop/duyisorter_xinxin3568/src/params/paramsprofile.cpp#L2541-L2545)）：

```
is_apply_, cls_id_, threshold_, area_model_, area_threshold_
```

也就是说：**类别名、类别总数不存方案**，只有"第几个类别（cls_id）用什么参数"。类别名/总数每次从 `sorter.db` 的 `model_params` 读出来与方案参数按 `cls_id` 拼装。

方案文件片段示例：

```ini
[General]
3\20=true

[General]
3\14\0\0\17\0=m_20261120_01
3\14\0\0\17\1\0=1,0,85,0,0
3\14\0\0\17\1\1=1,1,70,2,120
3\14\0\0\17\2=30
3\15\0\0\63=120
3\15\0\0\64=40
3\15\0\0\65=90
```

> QSettings 的 INI 格式里 `-` 会原样保留，实际键形如 `3\15\0\0\64`，上面用连字符只是为了表意；以代码 `QString("%1-%2-%3-%4-%5").arg(3).arg(15)...` 为准。

---

## 四、保存流程

### 1. 触发点

`GlobalFlow::saveProfile()` 是唯一入口，主要调用场景：

| 场景 | 位置 |
|---|---|
| 主界面“保存方案” | [mainwidget.cpp:2966](file:///Users/thinklic/Desktop/duyisorter_xinxin3568/src/mainwidget.cpp#L2966)、[2703](file:///Users/thinklic/Desktop/duyisorter_xinxin3568/src/mainwidget.cpp#L2703) |
| 方案管理（新建/复制/重命名/删除/切换） | [manageschemepage.cpp:269/347/615/647](file:///Users/thinklic/Desktop/duyisorter_xinxin3568/src/manageschemepage.cpp#L269) |
| 新建方案 | [managenewscheme.cpp:133/147](file:///Users/thinklic/Desktop/duyisorter_xinxin3568/src/rgb/managenewscheme.cpp#L133) |
| 出厂设置、机型设置、FPGA 参数 | factoryset.cpp / setmachinemode.cpp / fpga.cpp |
| 客户模式页保存 | customermodepage.cpp:1599 |
| 参数复制（整机/单组） | copymajorparams.cpp |

### 2. 写入过程

`saveProfile()` → `saveProfileSetting(fileName)`：

1. 先写临时副本 `_t_struCnfp` 做对比（增量写），只有值变化才 `setValue`，减少写盘；
2. 依次写机型、识别组、剔除组、AI 各键；
3. 写完后与备份 `_2` 轮转，并把 `cnf.params_status` 置为正常；
4. 写失败会重试 3 次，仍失败则把状态置为 `SCHEME_FILE_ERROR`（4），下次开机启动页会报“方案参数文件异常”，现在有自愈逻辑（见 [paramsprofile.cpp:3442-3457](file:///Users/thinklic/Desktop/duyisorter_xinxin3568/src/params/paramsprofile.cpp#L3442-L3457)）。

### 3. 读取过程（开机 / 切换方案）

`getProfile()` → `getProfileSetting()`：

- `3-20` → `struCnfp.enableAi`（[L67](file:///Users/thinklic/Desktop/duyisorter_xinxin3568/src/params/paramsprofile.cpp#L67)）
- `-17-0` → `struAi.modelId`（按长度拷贝，带 `'\0'` 保护，[L606-L620](file:///Users/thinklic/Desktop/duyisorter_xinxin3568/src/params/paramsprofile.cpp#L606-L620)）
- `-17-1-k` → 按逗号拆 5 段 → `struAiClsPara[k]`；缺省时把 10 个槽位重置为 `cls_id_=k, threshold_=0, is_apply_=false`
- `-17-2` → `color_diff_threshold_`
- `3-15-x-y-63/64/65` → `struGroupTick[x][y].aiEjector*`

---

## 五、模型本体与类别元数据（不在方案里）

### 1. sorter.db

| 表 | 字段 | 用途 |
|---|---|---|
| `model_info` | `modelId`(UNIQUE)、`modelName`、`isApply`、`isUpload` | 模型列表；`isApply=1` 表示当前应用到设备 |
| `model_params` | `modelId`、`clsId`、`clsName`、`level`、`identifyGroup`、`threshold`、`isApply`、`areaModel`、`areaThreshold` | 模型的类别清单与**训练时**的默认参数 |

现已有 `UNIQUE(modelId, clsId)` 约束 + `idx_model_params_uniq`，并且：
- 下载/导入入库前先 `DelModelClsParam(modelId)` 再插入（[aimodelset.cpp:1086](file:///Users/thinklic/Desktop/duyisorter_xinxin3568/src/aimodelset.cpp#L1086)）；
- 查询按 `ORDER BY clsId`；
- 组包下发前按 `cls_id` 去重兜底。见 [sqlitemgr.cpp:37-87](file:///Users/thinklic/Desktop/duyisorter_xinxin3568/src/sqlitemgr.cpp#L37-L87)。

### 2. 模型文件

`<exe>/userdata/model/<modelId>/` 下是实际推理文件（[aihelper.cpp:42-46](file:///Users/thinklic/Desktop/duyisorter_xinxin3568/src/aihelper.cpp#L42-L46)）。

### 3. 两者的关系

```
方案文件（每个识别组）              sorter.db / 模型目录
  modelId  ────────────────►  model_info.modelId → modelName
  cls_id + 阈值/启用/面积  ──►  model_params(modelId, clsId) → clsName、类别数量
  color_diff_threshold_
  aiEjector*（按剔除组）
```

- 方案只存"用哪个模型 + 每类怎么调"，同一模型可被多个方案/多个识别组复用；
- 若方案里的 modelId 在 `sorter.db` 中已不存在（模型被删），类别页会取不到类别清单，需要重新选择模型。

---

## 六、下发到 AI 板卡时用的是哪些值

| 参数 | 下发时机 | 数据来源 |
|---|---|---|
| 模型 ID（切换模型） | 类别页选模型 / 应用方案 | 方案 `-17-0` |
| 类别阈值、启用、面积模型、面积阈值 | 类别页“应用” | 方案 `-17-1-k`（内存 `struAiClsPara`） |
| 色差阈值 | 类别页改色差阈值 | 方案 `-17-2` |
| AI 固定延迟 / 动态延迟 / 吹气时间 | 吹气时间页“应用” / 方案切换 / 开机自检 | 方案 `3-15-*-63/64/65` |

开机自检只下发推理高度、像素参数和**喷阀时间**（现在已补 `initEjectorDelayPara()`），类别阈值等仍由方案切换或页面“应用”触发。

---

## 七、注意事项

1. **类别数上限 10**：方案里固定 10 个槽位（`MODEL_MAX_CLS_NUM`），第 11 个类别放不进方案，`updateModeParaInfo()` 会打日志并拒绝。
2. **按 cls_id 匹配，不按下标**：老方案里 `cls_id_` 可能是默认顺序，读取时先按 cls_id 找，找不到再回退按下标（兼容旧方案）。
3. **类别名不存方案**：改模型里类别名，方案里的参数不会丢，但显示名会跟着变。
4. **方案与模型是弱引用**：删模型不会清理方案里的 modelId，只会导致该组加载不出类别。
5. **AI 喷阀时间按剔除组**：一次/二次页签各存各的，只改一个页签会出现“部分板卡参数没变”的现象（属正常）。
6. **方案落盘失败**：`params_status=4` 会持续到下一次保存成功，启动页会提示；现在开机读方案时会自愈一次。

---

## 八、快速验证

```bash
# 1. 看方案里 AI 键（板卡）
grep -iE "17|63|64|65|^3\\\\20" /opt/app/userdata/cnf/20130810120030 | head -30

# 2. 看模型的类别清单（板卡）
sqlite3 /opt/app/userdata/db/sorter.db \
  "select modelId,clsId,clsName,threshold,isApply,areaModel,areaThreshold from model_params order by modelId,clsId;"

# 3. 看当前应用的模型
sqlite3 /opt/app/userdata/db/sorter.db "select modelId,modelName,isApply from model_info;"

# 4. 日志里确认保存/加载
grep -E "save profile settring|get profile settring" /opt/app/userdata/log/sorter.log | tail -5
```
