# A 第四阶段 · 阶段问题清单

**记录人：** A（组长）
**日期：** 2026-12-20
**对应阶段：** 第四阶段（通用表单和第一批量表）
**配套文档：** `A_Phase4_Report.md`、`A_Phase4_代码审查记录.md`

---

## 一、问题汇总

| 编号 | 问题 | 类别 | 严重度 | 负责人 | 计划 |
| ---- | ---- | ---- | :----: | ------ | ---- |
| P4-01 | C 分支模块注册顺序错误，真实模块会被占位模块覆盖 | 接口 | 高 | C | 合并前整改 |
| P4-02 | E 分支 module id 与占位模块不一致（`e_neuropsych` vs `scale-neuro`） | 接口 | 高 | E + A | 合并前统一 |
| P4-03 | 统一结果数据库建表脚本与 C 的"每次启动幂等初始化"冲突 | 数据 | 高 | C + A | 第五阶段接入前定案 |
| P4-04 | `IPatientService` 未落地，B 的 PatientStore 与 C 的 Dao 未打通 | 接口 | 中 | B + C | 第五阶段 |
| P4-05 | 文件命名风格不统一（E 下划线 vs 其余驼峰） | 规范 | 低 | E | 后续整改 |
| P4-06 | 头文件保护宏不统一（B/E 缺 `ADS_` 前缀） | 规范 | 低 | B、E | 后续整改 |
| P4-07 | E 分支字符串字面量未用 `QStringLiteral` | 规范 | 低 | E | 后续整改 |
| P4-08 | E 分支 CMake 静态库未在根 CMakeLists 中 add_subdirectory | 构建 | 中 | A | 合并 E 时处理 |
| P4-09 | B-theme 分支 main.cpp 基于旧结构，不可直接合并 | 构建 | 中 | A + B | 只提取主题代码 |
| P4-10 | 项目版本号仍为 0.3.0，未随阶段更新 | 规范 | 低 | A | 第五阶段更新 |
| P4-11 | C 分支患者主键（自增整数）与统一库脱敏标识口径不一致 | 数据 | 中 | C | 第五阶段映射 |
| P4-12 | 量表服务接口 `IAssessmentService` 尚未定义 | 接口 | 中 | C + A | 第五阶段前补充 |

---

## 二、高严重度问题详情

### P4-01 C 分支模块注册顺序错误

- **现象：** C 分支 `src/main.cpp` 在占位模块之前注册 `PatientModule` 和 `ClinicalModule`。
- **影响：** `ModuleRegistry` 同 id 后注册覆盖先注册，占位模块会覆盖真实模块，导致患者管理与临床资料显示为占位页。
- **整改：** 改为先注册全部占位模块，再注册真实模块（与当前 main 一致）；或直接从 main 同步 `registerModules()` 函数。
- **验收：** 合并后启动程序，患者管理与临床资料导航项应显示真实页面而非占位页。

### P4-02 E 分支 module id 与占位模块不一致

- **现象：** `ENeuropsychModule::id()` 返回 `e_neuropsych`，main 中占位模块 id 为 `scale-neuro`。
- **影响：** 占位覆盖机制失效，导航可能出现两个神经心理量表入口。
- **整改：** 统一 id 为 `scale-neuro`，删除或保留占位均可（保留时须确保真实模块在占位之后注册）。
- **验收：** 导航中神经心理量表只有一个入口，且点击后显示 ESS 等真实量表页面。

### P4-03 统一结果数据库建表幂等性冲突

- **现象：** C 的 `DbConnection` 每次启动执行 `schema.sql`，要求幂等；统一库 `sqlite.sql` 为普通 `CREATE TABLE`（STRICT），非幂等且只执行一次。
- **影响：** 若把统一库脚本并入 `schema.sql`，第二次启动即报错。
- **整改：** 本地基础表继续幂等初始化；统一结果表通过一次性迁移建立并记录版本标记。不擅自修改发布包表定义。
- **关联：** 此问题已在 `A_Phase5_Report.md` 中列为第五阶段接入要点。

---

## 三、中严重度问题详情

### P4-04 IPatientService 未落地

- B 用 `PatientStore` 内存实现，C 用 `QVariantMap` + `PatientDao`，均未实现 `IPatientService`。
- 患者数据通路未打通，界面数据与数据库各自独立。
- 建议 C 提供 `SqlPatientService`，B 通过 `context->service<IPatientService>()` 取服务。

### P4-08 E 分支 CMake 静态库未接入

- E 提供 `src/scales/neuropsych/CMakeLists.txt`，根 CMakeLists 未调用。
- 合并 E 时需 `add_subdirectory(src/scales/neuropsych)` 并链接 `e_neuropsych` 目标。

### P4-09 B-theme 分支 main.cpp 过时

- B-theme 的 `main.cpp` 仍为旧结构（直接构造 `MainWindow`），与当前 main 的 `ModuleContext`/`ModuleRegistry` 架构不兼容。
- 只提取 `Theme.h/.cpp` 与 `app.qss` 的主题内容，main.cpp 以当前版本为准。

### P4-11 患者主键口径不一致

- C 的 `t_patient` 用自增整数主键，统一库 `patient_id` 要求脱敏稳定标识。
- 需建立 UUID/脱敏标识映射，不直接用整数主键写入统一库。

### P4-12 IAssessmentService 未定义

- 量表保存走统一服务接口，但接口尚未定义。
- 应在第五阶段量表接入前补充，接口直接面向统一结果数据库的 `scale_response`/`scale_result` 写入。

---

## 四、低严重度问题（规范类）

| 编号 | 问题 | 整改方向 |
| ---- | ---- | -------- |
| P4-05 | E 分支文件命名下划线风格 | 统一为驼峰，与类名一致 |
| P4-06 | 头文件保护宏缺 `ADS_` 前缀 | 统一为 `ADS_<文件名大写>_H` |
| P4-07 | E 分支裸字符串字面量 | 统一用 `QStringLiteral` |
| P4-10 | 版本号仍为 0.3.0 | 提升为 0.4.0，同步 `appconstants.h` |

---

## 五、处理状态说明

- 本清单为第四阶段审查输出，所有问题均记录责任人、严重度和计划阶段。
- 高严重度问题（P4-01～P4-03）为合并或接入前的阻塞项，须在处理完成后方可合并/接入。
- 中低严重度问题可随后续阶段逐步整改，不阻塞第四阶段集成版本。
- 问题关闭状态由各负责人在后续阶段报告中更新。
