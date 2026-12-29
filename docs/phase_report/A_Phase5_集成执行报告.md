# A_Phase5_集成执行报告

**负责人：** A（组长）
**阶段：** 第五阶段 — 神经心理及复杂量表（统一结果数据库接入与复杂量表集成）
**日期：** 2026-12-23
**版本：** v0.5.0-phase5
**阶段版本标签：** `v0.5.0-phase5`
**配套文档：** `A_Phase4_Report.md`、`A_Phase4_代码审查记录.md`、`A_Phase4_阶段问题清单.md`、`A_Phase5_Report.md`（口径调整背景）、`A_Phase5_接口检查报告.md`、`A_Phase5_字段映射核对记录.md`、`A_Phase5_统一库验收清单.md`
**说明：** 本报告记录 A 在第五阶段的实际执行结果，不修改 A 此前提交的任何阶段报告；未提交的 `A_Phase5_Report.md` 保留原样，作为统一结果数据库口径调整的背景说明。

---

## 一、本阶段分工与交付状态

按 `docs/project-overview/分工.md` 与《第四、五阶段任务安排与注意事项》第五阶段 A 行：

| 分工项 | 交付状态 | 对应交付物 / 落实位置 |
| ------ | -------- | --------------------- |
| 复杂量表集成 | ✅ 已完成第五阶段集成版本 | 集成 `main` + A 第四阶段文档 + B 表单控件 + C 统一库写入层 + D 临床量表 + E 神经心理与 ESS；版本号 `0.5.0` |
| 模块冲突处理 | ✅ 已处理并验证 | 见 `A_Phase5_接口检查报告.md` 第四节（P4-01/P4-02/P4-03 + 新增 C1/C2/C3） |
| 统一页面风格 | ✅ 已落地 | `src/main.cpp` 启动期加载 `:/styles/app.qss`，覆盖各模块页面 |
| 组织字段映射核对与发布包版本管理 | ✅ 已完成核对 | `A_Phase5_字段映射核对记录.md`；发布包 v1.0.0 与 SHA256 核对 |
| 制定统一库验收清单 | ✅ 已制定 | `A_Phase5_统一库验收清单.md`（V-01～V-29） |
| 接口检查报告 | ✅ 已产出 | `A_Phase5_接口检查报告.md` |
| 字段映射核对记录 | ✅ 已产出 | `A_Phase5_字段映射核对记录.md` |
| 阶段版本标签 | ✅ 已建立 | `v0.5.0-phase5`（对应 `CMakeLists.txt` 0.5.0、`appconstants.h` 0.5.0-phase5） |

---

## 二、各分支第四、五阶段新提交核查摘要

同步远端后共检查 7 条分支，其中 B-form-controls、D 已合入 main；本轮新增核查重点是 C 与 E 的新提交：

| 成员 | 新提交 | 核查结论 |
| ---- | ------ | -------- |
| A | `98fdaf2` 第四阶段三份交付物 | 交付齐全，已并入集成版本；基于旧 main，只取文档 |
| B | `53334b3` 通用表单控件与字段类型适配 | 已并入 main，103 规则 + 12 交互测试通过 |
| C | `195c5c3` 统一结果库写入层 | 60 + 24 项自测通过，`verify-sqlite.sql` 零问题行；`main.cpp` 注册顺序错误未修复，集成时未采用 |
| D | `677ddab` / `1e12bce` 临床资料与首批量表 | 已并入 main，20 例 424 断言通过；第五阶段临床模块待补 |
| E | `e86c739` 模块 id 统一、`2602f77` ESS 统一答案适配层 | 9 例适配自测通过；合并 main 时误删 D 的 21 个临床文件与 CMake 目标，集成时只提取神经心理模块 |

详细核对见 `A_Phase5_接口检查报告.md`。

---

## 三、集成版本构成与冲突处理

### 3.1 集成原则

以 `main`（含 B 通用表单、D 临床量表、A 框架与统一库口径文档）为基线，按模块边界定向合入：

- 从 A 取第四阶段三份审查交付物；
- 从 C 取 `src/data/`、`resources/dict/field_mapping.csv`、阶段报告与自测输出；
- 从 E 仅取 `src/scales/neuropsych/`、`tests/data/ess_cases.json` 与 E 数据字典更新，**不取 E 回退的 `src/scales/clinical/`**；
- `src/main.cpp` 与 `CMakeLists.txt` 以 main 为准，做纯追加式集成。

### 3.2 关键冲突与整改

1. **P4-01（C 模块注册顺序）**：C 分支仍把真实模块置于占位之前，会被占位覆盖。保留 main 的正确顺序，并在其后追加 `ENeuropsychModule`。
2. **P4-02（E 模块 id）**：E 已修复为 `scale-neuro`；保留占位注册并由真实模块覆盖，导航中神经心理量表仅一个入口。
3. **P4-03（统一库建表幂等性）**：`scale_schema.sql` 独立保存、不并入 `schema.sql`；在 `main.cpp` 启动时调用 `ScaleStore::installUnifiedSchema()`，按"两表均已存在则跳过"实现一次性安装。
4. **新增 C1/C2（E 合并丢失 D 临床代码）**：E 相对 main 删除 `ClinicalRecordStore`、`scaleform/` 全套及对应 CMake 目标共 3591 行。集成以 main 的临床代码为准，仅提取 E 的神经心理模块与 CMake 追加段。
5. **新增 C3（统一页面风格）**：main 原有 `app.qss` 已编译进资源但未加载，启动时显式加载，统一各模块样式。
6. **P4-10（版本号）**：`CMakeLists.txt` 由 0.3.0 提升为 0.5.0，`appconstants.h` 同步为 `0.5.0-phase5`，建立阶段标签。

---

## 四、构建与验证结果

**构建：** Qt 6.12.1 mingw_64 + Ninja 全量构建通过，14 个可执行目标全部生成，含 `ADScaleSystem` 与全部成员自测程序。

| 自测目标 | 结果 |
| -------- | ---- |
| `DbSelfTest`（C 第三阶段） | 60/60 通过 |
| `ScaleStoreSelfTest`（C 第四五阶段） | 24/24 通过 |
| `EssAnswerSelfTest`（E 适配层） | 9/9 通过 |
| `ADScaleFormsTest`（B 规则） | 103/103 通过 |
| `ADScaleFormsUiTest`（B 交互） | 12/12 通过 |
| `ADScaleRulesTest` / `ADScaleUiTest` | 53/53、33/33 通过 |
| `GeneralInfoSelfTest`（D 一般资料） | 21/21 通过 |
| `ScaleFormSelfTest`（D 临床量表） | 20 例 / 424 断言通过 |

**启动与统一库实测：** `QT_QPA_PLATFORM=offscreen` 启动 `ADScaleSystem.exe` 8 秒无崩溃、无异常输出；应用数据目录自动生成 `adscale.sqlite`，含基础表、`t_scale_session`/`t_scale_draft_result` 本地扩展表与 STRICT 的 `scale_response`/`scale_result`；重复启动未重复建表。开发机 Qt SQL 插件 SQLite 版本支持 STRICT/JSON；发布包 `verify-sqlite.sql` 独立连接执行结果为 `ISSUE_ROWS=0`。

---

## 五、交付文件清单

```text
docs/phase_report/A_Phase4_Report.md                 # A 第四阶段报告（自 A 分支并入）
docs/phase_report/A_Phase4_代码审查记录.md           # A 第四阶段代码审查记录（并入）
docs/phase_report/A_Phase4_阶段问题清单.md           # A 第四阶段问题清单（并入）
docs/phase_report/A_Phase5_Report.md                 # 统一库口径调整背景（未改动原草稿）
docs/phase_report/A_Phase5_集成执行报告.md           # 本报告
docs/phase_report/A_Phase5_接口检查报告.md           # 第五阶段接口检查报告
docs/phase_report/A_Phase5_字段映射核对记录.md       # 字段映射核对记录
docs/phase_report/A_Phase5_统一库验收清单.md         # 统一库验收清单
CMakeLists.txt                                       # 0.5.0，集成 C/E 目标与资源
src/main.cpp                                         # 注册 E 模块、加载全局样式、一次性安装统一表
src/common/appconstants.h                            # 0.5.0-phase5
src/data/                                            # C 数据层（自 C 分支并入）
src/scales/neuropsych/                               # E 神经心理模块与 ESS 适配层（自 E 分支并入）
resources/dict/field_mapping.csv                     # C 字段映射基线表（943 行）
```

---

## 六、阶段结论与后续计划

**结论：通过（有条件）。**

- A 第四、第五阶段规定的交付物齐全；第五阶段集成版本可构建、可启动、全部自测通过，统一结果表一次性安装与幂等保护在启动流程中实际生效；
- C/E 新提交的质量问题（C 注册顺序、E 合并丢失 D 临床代码）已由 A 在集成层拦截并修正，未把冲突带入集成版本；
- 统一库发布包 v1.0.0 与 943 字段映射核对通过，`verify-sqlite.sql` 独立连接零问题行。

**第六阶段待闭环事项：**

1. `field_mapping.csv` 的 `internal_code` / `internal_label` 由 D/E 回填（D、E）；
2. D 补齐情景选择题、化验检查、生物标记物、诊断与预计随访时间模块（D）；
3. E 补齐其余 12 个神经心理量表页面，单题计时留本地扩展表（E）；
4. `IPatientService` 落地与患者主键到统一库脱敏标识的映射（B、C）；
5. `IAssessmentService` 封装与 B 控件层 → C `ScaleStore` 的端到端直连测试（A、B、C）；
6. 目标部署环境实测 Qt SQL 插件 SQLite 版本，并按验收清单复跑独立连接验收（C、A）。
