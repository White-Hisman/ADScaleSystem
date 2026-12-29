# A · 第六阶段统一联调基线与跨成员事项裁定

**裁定人：** A（组长）
**裁定日期：** 2026-12-24
**依据：** 《D 第六阶段联调前组员交付物清单》《B 侧跨成员协调事项清单》、仓库各分支实测差异、`docs/requirements/AD量表统一结果数据库_统一要求.md`、`docs/phase_report/A_Phase5_接口检查报告.md`、`docs/phase_report/A_Phase5_字段映射核对记录.md`

---

## 一、统一联调版本及启动安排（答复 D 清单第一节第 1 项、CO-01、CO-06、CO-24）

### 1.1 三个 A 分支的核查结论

| 分支 / 提交 | 实测内容 | 定位 |
| --- | --- | --- |
| `A@29879b6`（含第五阶段集成 `5dd256b`） | 含 C 数据层（`DbConnection`/`Dao`/`ScaleStore`、两套 SQL）、E 神经心理模块（`src/scales/neuropsych/`、`EssAnswerAdapter`）、`resources/dict/field_mapping.csv`（943 行）、`tests/data/ess_cases.json` 与全部 14 个自测目标；版本号 `0.5.0-phase5` | **唯一完整的集成代码基线** |
| `A-integration@9266362` | 相对 `29879b6` 纯删除 38 个文件、7316 行（仅 CMake 集成说明），无新增能力 | 历史分支，**作废，不作基线** |
| `A-phase6-rectification@1f7d86c` | 基于旧 `main@bf1cc8b`（0.3.0，不含第五阶段集成）反而删去 C/E 实现与 `ess_cases.json`，纯增量只有 `src/services/servicecontracts.h` 中的 `IAssessmentService` 契约与 `分工.md` 的 GDS 归属裁定 | **只取增量，不整分支合并** |

### 1.2 裁定

1. **统一联调基线 = `A@29879b6` + 仅摘取 `1f7d86c` 的两处增量（服务契约、GDS 裁定）+ A 对契约/上下文/字段统计的定稿修订。** A 分支包含本裁定的最新提交即为全组联调的唯一指定提交；A 推送后把提交号同步全员，各成员一律以此提交为合并 base。
2. **`A-integration@9266362`、`A-phase6-rectification@1f7d86c` 停止作为独立合并源**，仅保留历史参考；禁止再把 `1f7d86c` 整分支合入集成版，否则会再次删除 C 数据层、E 模块与 `ess_cases.json`。
3. **`tests/data` 以 `A@29879b6` 为准**（含 `ess_cases.json`），`EssAnswerSelfTest` 回归保持全绿；E 的 `ess_cases.json` 随集成版持续维护（CO-06、CO-24），不再单独向 E 索取。
4. **联调启动条件（满足后 A 宣布启动）**：① 本基线推送；② B 的 PR #18 按第五节条件复核合入；③ C 交付 `SqlPatientService` 与 `IAssessmentService` 实现并注册（C-02/C-03）；④ D/E 按第二节范围回填 `field_mapping.csv` 并合并为 943 行总表；⑤ 标准病例跑通建档→随访→提交→查询并通过独立连接 `verify-sqlite.sql`（`ISSUE_ROWS=0`）。

---

## 二、字段数量与映射口径书面确认（答复 D 清单第一节第 3 项、CO-28）

按发布包 v1.0.0 `fields.csv` 与仓库 `resources/dict/fields.csv`（SHA256 一致，943 行）逐码统计：

| 分工侧 | 编码数 | 字段行数 | 说明 |
| --- | :--: | :--: | --- |
| D 侧（`baseline_profile` … `scenario`，含 `gds15`） | 9 | **260** | 原核对记录误记 304，已更正 |
| E 侧（`mmse` … `ess`，不含 `gds15`） | 17 | **683** | 原核对记录误记 639，已更正 |
| 合计 | 26 | **943** | 与 C 的 `field_mapping.csv` 基线严格一一对应 |

- 更正已落入 `docs/phase_report/A_Phase5_字段映射核对记录.md` 第二节；`304 / 639` 自本日起作废，验收一律按 **D 260 / E 683**。
- `gds15` 归 D 唯一负责（见 `docs/project-overview/分工.md` 第 3 节裁定 A-02），E 不再认领。
- ESS 8 行映射口径（上一轮已答）：`internal_code` 用适配层语义键 `ess_q1_sitting_read` … `ess_q8_car_stopped`，`internal_label` 用中文题项，公共入库编码仍为 `situations[q1..q8].response`；公共字典无 `q_score/total` 独立字段，不得新增行；未实现字段留空并在 `note` 标「待实现」，不编造内部编码。
- B 不参与 `internal_code` 回填，只依赖公共 `scale_code` / `field_code`。
- **E 侧回填实测（最终状态，`origin/E@2dc4ecf`）**：`field_mapping.csv` 共 943 行、E 侧 17 个编码 **683 行**（与此前报告的 684 不一致系统计口径误差，现以字典逐行核对的 683 为准）。A 已按归一化行尾逐行复核 `2dc4ecf`：前 8 列骨架与发布包完全一致、D 侧 260 行全列（含 `note`）与统一基线一致、E 侧 683 行 `internal_code` / `internal_label` **全部非空**，`note` 中「待实现」标记 **0 行**。此前 `de7fd86` 中「E 侧 675 行待实现」属阶段性旧状态，自 `2dc4ecf` 起作废；E 侧最终以字段级语义键/公共 `field_code` 完成全量回填，A 予以确认并已快进合入统一基线。

---

## 三、接口定稿与标识口径（答复 CO-03、CO-07、CO-08、CO-09、CO-13、CO-15、CO-18、D 清单接口差异与 C-02/C-03）

以下裁定已写入统一基线的 `src/services/servicecontracts.h` 与 `src/app/modulecontext.h/.cpp`：

| 编号 | 裁定 |
| --- | --- |
| **CO-03** | `AssessmentSession.patientId` / `AssessmentResponse.patientId` **与 `PatientRecord::uuid` 直接等价**，不转换、不建映射表；`PatientRecord::localCode` 仅用于界面显示；`hospitalId` 一律填医院编码（如 `HOSP-DEMO-001`），不得用自增 ID；随访用 `VisitRecord::uuid` 与 `patientUuid` 关联答卷。 |
| **CO-07 / CO-18** | 跨模块跳转统一用 `ModuleContext::requestActivation(moduleId, patientUuid)` 重载 + `currentPatientUuid()` 读取；**不使用** `"scale-clinical:" + uuid` 字符串拼接。旧 `requestActivation(moduleId)` 与 `activateModuleRequested(moduleId)` 信号保持不变，B/D 现有代码零改动；患者详情→临床/量表录入由 B 发出、D 在 `createWidget(context)` 中读取。 |
| **CO-08 / CO-15** | `IAssessmentService` 10 个方法签名**自本基线起定稿**；`listSessions` 扩展为带默认值的可选过滤参数 `(scaleCode, patientId, dateFrom, dateTo, state)`，既有 `listSessions()` / `listSessions(scaleCode)` 调用源码兼容，C 在服务端一次性实现过滤；B 可立即按患者/量表/日期/状态写查询统计页，不会因签名变更重写。 |
| **IPatientService 差异** | 采纳 B 的四方法签名：`listPatients` / `addPatient` / `updatePatient` / `removePatient`，后两者带「服务未实现」默认实现，保证 C 现有代码不改也能编译；C 的 `SqlPatientService` 覆盖四方法并在 `registerDemoServices()` 之后注册以替换演示服务。 |
| **CO-13 / CO-12** | 患者查询分工：B 取 `listPatients()` 全集后在页面侧过滤（院内百级数据量足够）；C 不另写一套过滤。C 的删除语义须在交付时明确：若为逻辑删除/归档，B 将按钮文案改为「归档」并调整筛选，避免验收被判文案与行为不符。 |
| **CO-09** | 认可 B 对 `CMakeLists.txt` 的增量改动方向（源文件换适配层、新增服务测试目标、测试目标补 `servicecontracts.h` 生成 moc、PatientModule 拆变量）；合入时以统一基线 CMake 为准做增量追加，**不得删减已有 C/E/D 目标**，由 A 复核冲突。 |
| **C-01 / CO-17** | `A@29879b6` 的 `main.cpp` 已是正确的"占位在前、真实在后"注册顺序；C 分支仍把真实模块置于占位之前，由 C 提交修复提交号，A 复核后合入，B/D 不必单独合并 C 的旧入口文件。 |

---

## 四、统一病例及预期结果（答复 D 清单第一节第 2 项、CO-05、CO-16）

全部虚构脱敏，直接复用现有演示服务与 `tests/data/*.json`，各组不再自造样例。

**基础资料**

| 对象 | 字段与取值 |
| --- | --- |
| 医院 | `HOSP-DEMO-001` / `DEMO-HOSP-001` / 青岛院区（示例） |
| 患者 | `uuid = PT-DEMO-0001`（即答卷 `patientId`）、`localCode = AD2026-0001`、姓名「张伟」（虚构）、男、1960-01-01、`hospitalId = HOSP-DEMO-001` |
| 随访 | `VISIT-DEMO-0001`、`patientUuid = PT-DEMO-0001`、基线、2026-01-15、进行中 |

> 基础资料统一说明（2026-12-26，医院行更新于 2026-12-29）：本表原写「示例患者（虚构）」/女/1950-06-01 及医院 `DEMO-HOSP` /「示例医院（虚构）」，与代码演示数据不一致。现按 `demopatients.cpp` 首条记录与 B-06 新增的 `demoHospitalRecords()` 统一为「张伟」/男/1960-01-01、医院 `HOSP-DEMO-001` / `DEMO-HOSP-001` /「青岛院区（示例）」，与 `tests/data/general_info_cases.json` 的出生日期 `1960-01-01` 及 B 的首行病历号 `AD2026-0001` 断言一致；仅改文档，不改动演示数据，D/B/C 全部按标识（`PT-DEMO-0001` / `AD2026-0001` / `HOSP-DEMO-001`）核对答卷即可。

**标准答卷序列（医院 `HOSP-DEMO-001`，评估日期 `2026-01-15`）**

| 答卷 `response_id` | `scale_code` | 输入来源 | 预期明细与分数 |
| --- | --- | --- | --- |
| `RSP-DEMO-ESS-0001` | `ess` | `ess_cases.json` ESS-01 `[1,2,1,0,3,1,2,"na"]` | 8 行 `situations[q1..q8].response`：前 7 行为字符串选项码、其中 q4=`"0"` 按 `answered`；q8 为 `not_applicable`、`value=SQL NULL`；有效 7 题，总分 **10**，可提交；含 `core=1` 的 q1 |
| `RSP-DEMO-ESS-0002` | `ess` | ESS-02 全 0 分 | 8 行全部 `answered`、选项码 `"0"`，总分 **0**（有效 0 分不得视为未填），可提交 |
| `RSP-DEMO-ESS-0003` | `ess` | ESS-03 `[3,3,2,"not_examined",2,1,3,2]` | 7 行 `answered` + q4 `not_tested` / `value=SQL NULL`，总分 **16**（重度参考区间），可提交；随后更正为 ESS-01 → `revision=2`；再作废 → 主表删除、明细级联清空 |
| 半分核对点（D 侧） | `scd_q9` | `scdq9_cases.json` SCD-03 | 总分 **4.5**，查询统计与 CSV 导出须保留小数，不得取整 |

**查询与验收预期**

1. `listPatients()` 含 `PT-DEMO-0001`；`listVisits("PT-DEMO-0001")` 返回 `VISIT-DEMO-0001`；重启后仍可回读。
2. `getResponse("HOSP-DEMO-001","RSP-DEMO-ESS-0001").patientId == "PT-DEMO-0001"`；`listResults` 返回 8 行（7 `answered` + 1 `not_applicable`）。
3. 更正后 `revision=2`，持旧修订号 `1` 的写入返回 `RevisionMismatch`；作废后 `listResults` 为空。
4. 独立连接执行发布包 `verify-sqlite.sql`，`ISSUE_ROWS=0`；CSV 导出与当前查询结果逐行逐值一致（覆盖 0 分、4.5 半分、`not_applicable`、`not_tested`、未采集不写行五态）。

---

## 五、PR #18（B-01）复核与合入结论（答复 CO-04）

**复核结论：通过，并已合入统一联调基线。** 2026-12-24 A 以本地 merge 方式将 `origin/B-patient-service@c16b13b` 合入 A 分支（合并提交 `bcb066b`，冲突取 A 定稿契约与字段统计修正），随后合入 main 的 PR #16/#17 与 E-03 回填，形成 `de7fd86` 并推送。PR #18 因 base 分支 `A-phase6-rectification` 已作废不再单独合并，已附书面说明后关闭；下述合入要求已由 A 在冲突解决时一并落实。

A 已拉取 `origin/B-patient-service@c16b13b` 并与 base `1f7d86c` 逐文件核对：共 39 个文件变更（+1772 / -347），含 8 张界面截图与 31 个文本/源码文件；关键核查结果如下：

| 复核项 | 实测结果 | 结论 |
| --- | --- | --- |
| 服务契约 | `IPatientService` 新增 `updatePatient` / `removePatient` 带默认失败实现，四方法与 A 定稿完全一致；A 已采纳 B 的错误文案，rebase 后 `servicecontracts.h` 无冲突 | ✅ |
| 内存仓库移除 | 删除 `PatientStore.h/.cpp`，改为 `PatientServiceAdapter.h/.cpp` 经 `IPatientService` 读写；`demopatients.cpp` 提供 24 条虚构脱敏患者 | ✅ |
| CMake 增量 | 仅增量添加 `demopatients`、`PatientServiceAdapter`、`PATIENT_MODULE_SOURCES` 与 `ADScalePatientServiceTest`（测试目标补 `servicecontracts.h` 以生成 moc），未删减既有目标 | ✅ |
| 测试证据 | `ADScalePatientServiceTest` 65/65、`ADScaleRulesTest` 54/54、`ADScaleUiTest` 43/43（B 自查记录） | ✅ 待统一基线复跑确认 |

**合入要求**

1. 以统一基线（本提交）为 base rebase；因 `1f7d86c` 不含 C/E 实现，B 的 CMake 增量须叠加到 `A@29879b6` 的完整 CMake 之上，不得覆盖删除 `DATA_SOURCES`、`e_neuropsych`、自测目标；
2. `SqlPatientService` 在 `registerDemoServices()` 之后注册并覆盖四方法（C 负责，CO-11）；
3. 跨模块跳转改用 `requestActivation(moduleId, patientUuid)`（CO-07）。

B 可据此立即继续第六阶段查询统计页开发，无需等待 C/D/E。

---

## 六、合并顺序、版本标签与联调安排（答复 CO-10、D 清单第一节第 1 项）

**建议合并顺序（全部以统一联调基线为 base）**

1. A：统一基线（本提交）推送 → 同步提交号；
2. B：PR #18 按第五节条件复核合入；
3. C：`SqlPatientService`（C-02）+ `IAssessmentService` 实现与注册（C-03）+ 注册顺序修复（C-01）；
4. D / E：各自 260 / 683 行 `internal_code` / `internal_label` 回填与合并，A + C 复核 943 行总表（**已完成**：D 260 行、E 683 行全部回填，943 行总表在 `origin/E@2dc4ecf` 定稿并已由 A 快进合入）；
5. B + C：查询统计页与 CSV 导出对齐；全组按第四节标准病例联调。

**版本标签（执行结果）：** 第 1、2、4 项及 PR #16/#17、E-01/E-02/E-03 整改已依次合入，`origin/A` 已快进至 `origin/E@2dc4ecf`（包含 `de7fd86` / `v0.6.0-phase6-rc1` 全部历史）；A 侧本地复核全量构建通过、13 套自测全绿。第 3 项（C 的真实服务实现）待 C 交付后合入，最终验收通过再打 `v0.6.0-phase6`。全员以 `origin/A` 最新提交为合并 base，`v0.6.0-phase6-rc1`（`de7fd86`）作为已发布的历史基线标签保留不移动。

---

## 七、跨成员协调事项逐条回复索引

| 编号 | 责任 | 回复结论 |
| --- | --- | --- |
| CO-01 | A | 见 1.2：以本提交为唯一联调基线，另两分支作废 |
| CO-03 | A、C | 见第三节：`patientId == PatientRecord::uuid` |
| CO-04 | A | 见第五节：**已复核通过并合入** `de7fd86`，PR #18 附说明关闭 |
| CO-05 | A | 见第四节：统一病例与预期分数/状态 |
| CO-06 | A | 见 1.2 第 3 条：`tests/data` 以 `A@29879b6` 为准，含 `ess_cases.json` |
| CO-07 | A | 见第三节：`requestActivation(moduleId, patientUuid)` |
| CO-08 | A | 见第三节：10 方法定稿，`listSessions` 扩展带默认值过滤参数 |
| CO-09 | A | 见第三节：认可增量改动，不得删减已有目标 |
| CO-10 | A | 见第六节：合并顺序与 `v0.6.0-phase6-rc1` |
| CO-25 ~ CO-28 | 全员 | 全部确认：有效 0 分 answered / 未采集不写行 / 明确缺失 NULL+状态 / NA 用 `option_code`；`field_code` 原样；演示数据虚构脱敏；943 行由 D/E 回填、B 不参与 |
| CO-02、CO-11、CO-12、CO-14、CO-17 | C | 由 C 交付：提交号与四方法覆盖、删除语义、localCode 唯一性校验、注册顺序修复 |
| CO-19 ~ CO-21 | D | 见第二节 D 260 行；按 GDS 归属裁定与统一病例交叉验证 |
| CO-22、CO-23、CO-24 | E | 见 1.2、第二节与第九节：E-01 闭环、E 分支已合入统一基线；CO-23 的 17 个 `scale_code`（含 `handedness`、`logical_memory`）683 字段全部完成页面与映射；E 侧 683 行已全量回填、0 行「待实现」；`ess_cases.json` 随基线保留、`EssAnswerSelfTest` 9/9 |

---

## 八、尚未闭环且不由 A 单独完成的事项

1. C-02 / C-03 的真实服务实现与注册（`SqlPatientService`、`IAssessmentService` 适配 `ScaleStore`）；
2. B-01 已由 A 合入 `de7fd86`、PR #18 已附说明关闭，B 可直接基于 `v0.6.0-phase6-rc1` 继续查询统计页；
3. 943 行总表已全量回填（D 260 + E 683，`origin/E@2dc4ecf` 定稿，0 行「待实现」）；余下仅 `occurrence_rule` 列文案修订与 `verify-sqlite.sql` 独立验收，见第九节；
4. 目标部署环境 Qt SQL 插件 SQLite 版本的 STRICT / JSON 实测（验收清单 V-29）。

---

## 九、E 最终复核结论与 A/C 待确认事项裁定（2026-12-26）

### 9.1 对 `origin/E@2dc4ecf` 的复核结论：**通过并已快进合入 `origin/A`**

| 复核项 | 实测结果 | 结论 |
| --- | --- | --- |
| 基线关系 | `2dc4ecf` 的父提交之一为 `ff58536`（A 统一基线），对 A 为纯快进，无冲突、无历史改写 | ✅ |
| clinical 代码 | 归一化行尾后 `src/scales/clinical/` 与统一基线**零差异**，未再删 D 的临床代码 | ✅ |
| CMake | 仅增量追加 `ENeuropsychAdapterSelfTest`、`ENeuropsychIntegrationSelfTest` 两个目标，既有 C/D/B/E 目标全保留 | ✅ |
| 映射表 | 943 行；前 8 列骨架与发布包一致；D 侧 260 行全列（含 `note`）与基线一致；E 侧 683 行 `internal_code` / `internal_label` 全部非空，「待实现」0 行 | ✅ |
| 测试与数据 | `tests/data/ess_cases.json` 保留；`EssAnswerSelfTest` 9/9；E 侧 13 套自测全部退出码 0，新增 `ENeuropsychAdapterSelfTest`（207 项）、`ENeuropsychIntegrationSelfTest`（355 项） | ✅ |

`de7fd86` 中「E 侧 675 行待实现」为阶段性旧状态，自本裁定起作废；E-01/E-02/E-03、CO-22/CO-23/CO-24 全部闭环。

### 9.2 `occurrence_rule` 文案冲突：以《统一要求》§2.5 为准，由 C 统一修订文案

- **冲突事实**：`field_mapping.csv` 中 348 个含方括号字段的 `occurrence_rule` 写「多实例：occurrence_key 取 1..n，无前导零」，与《AD量表统一结果数据库_统一要求》§2.5 第 101 行「普通结果写 `default`；重复结果自 `1` 起编号」及同节 VFT 示例「`animals[seconds_01_15].words` 的 `occurrence_key` 为 `default`」文字冲突。
- **裁定**：实测 348 个方括号字段均为**枚举展开的具体实例**（如 `q1_r1[w01].recalled`、`animals[seconds_01_15].words`），方括号内的编号/时间段已属 `field_code` 本身；按 §2.3「每个 `(scale_code, field_code)` 仅定义一次」，字典中不存在同一 `field_code` 的多条重复结果，因此**全部 943 行的 `occurrence_key` 一律取 `default`**。E 侧写入按 `default` 实现是正确的，代码不改。
- **执行归属**：该列为字典文案，由 **C** 统一将 348 行修订为「单实例：occurrence_key 取 default（方括号实例已属 `field_code`）」，其余 595 行不变；A 复核后再作为字典基线发布，不阻塞当前联调启动。

### 9.3 `verify-sqlite.sql` 独立验收：由 C 提供脚本，A 复核后闭环 V-29

- **核查事实**：仓库与 `origin/E@2dc4ecf` 均未随库提供 `verify-sqlite.sql`，发布包原文未入库，故独立连接验收的 `ISSUE_ROWS=0` 暂无法执行。
- **裁定**：由 **C** 将发布包原文 `verify-sqlite.sql` 提交至 `scripts/verify-sqlite.sql`；若发布包无独立 SQL 脚本，则 C 按 `src/data/schema.sql` 与 `scale_schema.sql` 的约束补写等价验收脚本，至少覆盖外键完整性、`core=1` 采集约束、`answer_state` 与 `value` 一致性、`occurrence_key=default`、`revision` 乐观锁与作废级联。A 复核并在统一基线上独立连接复跑 `ISSUE_ROWS=0` 后闭环 V-29。
- E 的 `ENeuropsychIntegrationSelfTest` 对 17 份答卷的提交、回读、更正与幂等检查作为补充证据，不替代发布包原文验收。

### 9.4 本地扩展与自动评分口径

字典未覆盖的 MoCA-B 单题计时、图片资源字段，以及 CDR/PSQI 等需确认公式的自动评分，本轮不新增公共字段，仍按公共字典由评定者录入；如确需入库，按统一指南 §2.6 走本地扩展表并由 A/C 另定口径。

### 9.5 D《第六阶段跨成员补充说明》中 A 侧三项的状态与归属

| D 所列 A 事项 | 当前状态与归属 |
| --- | --- |
| 统一演示病例基础资料差异 | **A 已闭环**：见第四节基础资料统一说明，文档改为与 `demopatients.cpp` 首条记录一致，不改演示数据 |
| 正式服务注册 | **A 侧注册机制已就绪，实现待 C**：`main.cpp` 先 `registerDemoServices()`，真实服务以同名接口注册后自动替换；`SqlPatientService` 与 `IAssessmentService` 实现属 C-02/C-03，未交付前无法完成正式注册 |
| 整组集成验收 | **B 已交付（PR #19），仅剩 C**：A 侧具备 14 套自测全绿、943 行映射全回填、E/D/B 闭环；标准病例全链路（建档→随访→提交→重启回读→查询→CSV 导出）现在只差 C 的正式服务与查询导出 |

另确认 D 补充说明 18 行所指 `PatientServiceAdapter` 新增记录 `hospitalId` 为空的缺口，已由 B 在 PR #19 修复（建档医院必填下拉 + `demoHospitalRecords()` 同源），D 不用医院名称或默认编码代填的口径成立。

### 9.6 PR #19（B-06）复核合入与 CO-29 ~ CO-32 裁定（2026-12-29）

**复核结论：通过并已合入 `origin/A@070a32a`（Merge pull request #19）。** `215b10e` 基于 `c33a838`，44 文件 +3960/-34，纯增量、零冲突；`clinical/`、`neuropsych/`、943 行字典均未触碰；CMake 仅追加 `QUERY_UI_SOURCES` / `QUERY_MODULE_SOURCES` 及 `ADScaleQueryDemo`、`ADScaleQueryUiTest` 两目标，既有 C/D/E 目标全保留。B 侧 14 套自测全绿，新增 `ADScaleQueryUiTest` 31/31 在内存库真实写入统一结果表后驱动界面。

| 编号 | 裁定 |
| --- | --- |
| **CO-29** | `PatientRecord::hospitalId` 统一填 `HospitalRecord::id`（即 `HOSP-DEMO-001`），与第四节统一病例及 D 的核对口径一致；`HospitalRecord::code`（`DEMO-HOSP-001`）与名称仅用于界面显示，不得写入 `hospitalId`。B 现实现正确，C 的 `SqlPatientService` 按此口径对齐。 |
| **CO-30** | `IAssessmentService::listSessions(scaleCode, patientId, dateFrom, dateTo, state)` 五个参数传空串一律表示「该维度不过滤」，A 确认；C 实现服务端过滤时按此口径执行。 |
| **CO-31** | 查询统计口径确认：按 `scale_code` 汇总、覆盖患者按 `patient_id` 去重、日期取答卷评估日期（`submitted_at` / `assessmentDate`）。C 的 CSV 导出须与本口径一致，避免查询结果与导出文件对不上。 |
| **CO-32** | CSV/Excel 导出仍归 C（data-exchange 入口），B 本 PR 未实现导出符合分工；`AssessmentQueryGateway` 提供的数据读取接口可供 C 导出复用。 |

**当前剩余阻塞项仅 C**：C-02 `SqlPatientService`（在 `registerDemoServices()` 之后注册覆盖四方法）、C-03 `IAssessmentService` 适配 `ScaleStore` 并落地 CO-30/CO-31、查询导出与 `verify-sqlite.sql` 独立验收（第九节 9.3）。
