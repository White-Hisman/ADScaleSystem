# A 第五阶段 · 接口检查报告

**检查人：** A（组长）  
**检查日期：** 2026-12-23  
**对应阶段：** 第四、五阶段（集成检查与模块冲突处理）  
**基线：** `origin/main` @ `899fade`，并同步检查 `origin/A`、`origin/B-form-controls`、`origin/B-patient-ui`、`origin/B-theme`、`origin/C`、`origin/D`、`origin/E`  
**构建环境：** Qt 6.12.1 mingw_64 / GNU 15.1.0 / CMake / Ninja（Windows）

---

## 一、检查范围与方法

检查所有分支在第四、五阶段的新提交内容，对照 `docs/system-design/模块接口说明.md`、`docs/project-overview/分工.md`、`docs/requirements/各阶段验收标准.md` 与《AD 量表统一结果数据库 v1.0.0》：

1. 静态核对各分支提交清单、模块 `IModule` 实现、注册顺序、服务契约与 CMake 集成；
2. 在独立工作树对各成员分支分别构建与运行自测；
3. 以 main 为基线做跨分支集成，逐项处理冲突，并对集成版本做全量构建、自测与启动验证。

---

## 二、各分支新提交核查结果

| 分支 / 提交                       | 阶段内容                                                                            | 构建与自测                                     | 核查结论                                                                 |
| ----------------------------- | ------------------------------------------------------------------------------- | ----------------------------------------- | -------------------------------------------------------------------- |
| `A` @ `98fdaf2`               | 第四阶段三份交付物（报告、代码审查记录、阶段问题清单）                                                     | 文档类，main 强制重编译通过                          | ✅ 交付齐全；基于旧 main，合并时只取三份文档                                            |
| `B-patient-ui` @ `296e02e`    | 第三阶段患者管理四页与查询界面                                                                 | 已并入 main                                  | ✅ 无需再合并                                                              |
| `B-theme` @ `47a71c6`         | 主题令牌与全局样式表                                                                      | 未单独构建                                     | ⚠️ `main.cpp` 为旧结构不可合并；主题能力已由 B 的 `app.qss` + `Theme.h/.cpp` 进入 main |
| `B-form-controls` @ `53334b3` | 第四、五阶段字典驱动通用表单控件、8 种 `value_type`、分页/计时/进度/复杂表格、13 态答案模型                        | 103/103 规则测试、12/12 交互测试通过                 | ✅ 已并入 main；产出 `ScaleResultRow`，不直接访问数据库                              |
| `C` @ `195c5c3`（含 `f88dea3`）  | 第四、五阶段统一库写入层 `ScaleStore`、一次性建表脚本、943 行字段映射基线、`DbSelfTest`/`ScaleStoreSelfTest` | 60/60 + 24/24 通过；`verify-sqlite.sql` 零问题行 | ✅ 数据层达标；⚠️ `src/main.cpp` 仍保留 P4-01 错误注册顺序，不采用                       |
| `D` @ `677ddab` / `1e12bce`   | 第四阶段一般资料、既往史、个人史、SCD-Q9、HAMD、HAMA 数据驱动表单与 20 例自测                                | 20 例 / 424 断言通过                           | ✅ 已并入 main；第五阶段情景/化验/生物标记物/诊断尚未交付                                    |
| `E` @ `2602f77`（含 `e86c739`）  | 修复模块 id 为 `scale-neuro`；ESS 页面、`EssAnswerAdapter` 与 9 例适配自测                     | 9/9 通过，可独立构建                              | ✅ ESS 适配层达标；❌ 合并 main 时误删 D 的临床量表代码与 CMake 目标，不可整分支合并                |

---

## 三、接口一致性核查

| 接口 / 契约                   | 核查结果                                                                                                                                                                                    |
| ------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `IModule` 实现              | `PatientModule`（`patient`）、`ClinicalModule`（`scale-clinical`）、`ENeuropsychModule`（`scale-neuro`）均实现全部纯虚函数；E 已按 P4-02 把 `e_neuropsych` 统一为 `scale-neuro`                                 |
| 模块注册覆盖机制                  | `ModuleRegistry` 同 id 后注册覆盖先注册。main 的"占位在前、真实在后"正确；C 分支把真实模块置于占位之前（P4-01 未修复），集成时保留 main 顺序并追加 E 的真实模块，导航中神经心理量表仅一个入口                                                                   |
| 服务契约 `servicecontracts.h` | `IPatientService` 仍未落地（P4-04 遗留），界面侧继续使用 `DemoPatientService` / `PatientStore`；`IAssessmentService` 尚未定义（P4-12 遗留），由 C 的 `ScaleStore` 提供等价写入能力，第六阶段统一封装                                 |
| B ↔ E 答案接口                | `EssAnswerAdapter` 直接消费 B 的 `FieldDictionary` / `ScaleAnswerSheet` / `ScaleResultRow`，字段编码 `situations[q1..q8].response` 与字典一致，9 例往返与异常校验通过                                             |
| B ↔ C 数据接口                | B 产出 `ScaleResultRow`（含 `answer_state`、`option_code`、合法 JSON 或 NULL），C 的 `ScaleStore` 以 `ScaleResultRecord` 写入统一表；两侧字段语义一致，尚未做自动化直连测试，列为第六阶段联调项                                         |
| C 统一库接口                   | `installUnifiedSchema` / `saveDraft` / `submitResponse` / `correctResponse` / `voidResponse` / `loadSession` / `listResults` 齐备；草稿只写本地扩展表，正式生效同事务写主表与明细，更正按预期旧 revision 更新确认 1 行后删旧明细重写 |
| D 临床接口                    | 六页表单与 `ClinicalRecordStore` 本地演示存储运行正常；尚未接入 `ScaleStore`，D 侧 JSON 不作为统一库导入文件                                                                                                            |

---

## 四、冲突处理记录

| 编号    | 问题                                                                                         | 处理方式                                                                                                                        |
| ----- | ------------------------------------------------------------------------------------------ | --------------------------------------------------------------------------------------------------------------------------- |
| P4-01 | C 分支 `src/main.cpp` 注册顺序错误，真实模块会被占位模块覆盖                                                    | 不采用 C 的 `main.cpp`，保留 main 的"占位在前、真实在后"，并在其后追加 `ENeuropsychModule`                                                          |
| P4-02 | E 分支 module id 与占位模块不一致                                                                    | E 已自行修复为 `scale-neuro`；集成时保留 `scale-neuro` 占位注册，由真实模块覆盖，导航顺序与 id 口径一致                                                       |
| P4-03 | 统一库 `sqlite.sql` 非幂等，与 C 每次启动执行 `schema.sql` 冲突                                            | 保持 `scale_schema.sql` 独立、不并入 `schema.sql`；由 `ScaleStore::installUnifiedSchema()` 在启动时按"两表均已存在则跳过"一次性安装                      |
| 新增 C1 | E 分支合并 main 时误删 D 的 `ClinicalRecordStore` 与 `scaleform/` 全套文件（21 个临床文件，3591 行）及对应 CMake 目标 | 不整分支合并 E；以 main 的 `src/scales/clinical/` 为准，仅提取 E 的 `src/scales/neuropsych/`、`tests/data/ess_cases.json` 与 E 数据字典更新         |
| 新增 C2 | E 的 CMakeLists 删除了 D 的 `SCALEFORM_SOURCES`、`ScaleFormDemo`、`ScaleFormSelfTest`             | 以 main 的 CMakeLists 为基线，纯追加 C 的 `DATA_SOURCES`/`Qt::Sql`/资源/自测目标与 E 的 `add_subdirectory`/`e_neuropsych`/`EssAnswerSelfTest` |
| 新增 C3 | main 虽将 `app.qss` 编入资源，但启动时未加载，跨模块页面风格不统一                                                  | 在 `src/main.cpp` 启动期加载 `:/styles/app.qss`，统一患者管理、临床资料、神经心理与通用表单控件风格                                                         |
| P4-10 | 版本号仍为 0.3.0                                                                                | `CMakeLists.txt` 提升为 `0.5.0`，`appconstants.h` 同步为 `0.5.0-phase5`，打阶段版本标签 `v0.5.0-phase5`                                    |



---

## 五、集成版本构建与测试验证

在 `D:/2026/ADScaleSystem` 主工作区完成集成后，用 CMake + Ninja 全量构建，**14 个可执行目标全部生成**：`ADScaleSystem`、`ADScalePatientDemo`、`ADScaleFormsDemo`、`ScaleFormDemo`、`GeneralInfoDemo`、`DbSelfTest`、`ScaleStoreSelfTest`、`EssAnswerSelfTest`、`ADScaleFormsTest`、`ADScaleFormsUiTest`、`ADScaleRulesTest`、`ADScaleUiTest`、`GeneralInfoSelfTest`、`ScaleFormSelfTest`。

| 测试目标                  | 结果                          |
| --------------------- | --------------------------- |
| `DbSelfTest`          | ✅ 60 项通过，0 失败               |
| `ScaleStoreSelfTest`  | ✅ 24 项通过，0 失败               |
| `EssAnswerSelfTest`   | ✅ 9 例通过，0 失败                |
| `ADScaleFormsTest`    | ✅ 103 项通过，0 失败              |
| `ADScaleRulesTest`    | ✅ 53 项通过，0 失败               |
| `GeneralInfoSelfTest` | ✅ 8 例页面 + 13 项年龄边界，21/21 通过 |
| `ScaleFormSelfTest`   | ✅ 20 例通过，424 断言通过，0 失败      |
| `ADScaleFormsUiTest`  | ✅ 12/12 通过                  |
| `ADScaleUiTest`       | ✅ 33/33 通过                  |

**启动验证：** `QT_QPA_PLATFORM=offscreen` 启动 `ADScaleSystem.exe` 持续 8 秒无崩溃、无异常输出；应用数据目录下 `adscale.sqlite` 自动生成，含本地基础表、本地扩展表 `t_scale_session`/`t_scale_draft_result` 与 STRICT 统一结果表 `scale_response`/`scale_result`；重复启动未重复建表，一次性安装幂等保护生效。

---

## 六、结论与遗留问题

**结论：接口检查通过，集成版本可作为第五阶段基线。**

遗留问题（均不阻塞本阶段集成，须在第六阶段联调闭环）：

1. P4-04 `IPatientService` 未落地，患者数据界面与数据库通路未打通（B + C）；
2. P4-12 `IAssessmentService` 未定义，需在 `ScaleStore` 之上封装统一量表服务（A + C）；
3. B 的 `ScaleResultRow` 与 C 的 `ScaleStore` 尚未做直连端到端测试（A + B + C）；
4. D 第五阶段模块（情景/化验/生物标记物/诊断）与 E 其余 12 个神经心理量表页面待补（D、E）；
5. `field_mapping.csv` 的 `internal_code` / `internal_label` 待 D/E 回填（D、E）。
