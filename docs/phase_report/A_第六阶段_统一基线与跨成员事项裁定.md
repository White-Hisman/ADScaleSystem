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
- **E 侧回填实测（`origin/E@3c98fd9` 起，最新 `b8dcd9d`）**：`field_mapping.csv` 共 943 行、E 侧 17 个编码 **683 行**（与此前报告的 684 不一致系统计口径误差，现以字典逐行核对的 683 为准）；已回填 `internal_code` 的仅 ESS 8 行，语义键与 `EssAnswerAdapter.cpp` 一致，其余 675 行 `internal_code` / `internal_label` 留空并在 `note` 统一标注「待实现：……」，与上述口径完全相符，A 予以确认。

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
| 医院 | `HOSP-DEMO-001` / `DEMO-HOSP` / 示例医院（虚构） |
| 患者 | `uuid = PT-DEMO-0001`（即答卷 `patientId`）、`localCode = AD2026-0001`、姓名「示例患者（虚构）」、女、1950-06-01 |
| 随访 | `VISIT-DEMO-0001`、`patientUuid = PT-DEMO-0001`、基线、2026-01-15、进行中 |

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
4. D / E：各自 260 / 683 行 `internal_code` / `internal_label` 回填与合并，A + C 复核 943 行总表；
5. B + C：查询统计页与 CSV 导出对齐；全组按第四节标准病例联调。

**版本标签（执行结果）：** 第 1、2 项及 PR #16/#17、E-03 回填已合入，`origin/A` 与附注标签 `v0.6.0-phase6-rc1` 均已推送，共同指向 **`de7fd86`**；全量构建通过、12 套自测全绿。第 3 项（C 的真实服务实现）待 C 交付后合入，最终验收通过再打 `v0.6.0-phase6`。全员一律以 `de7fd86` / `v0.6.0-phase6-rc1` 为合并 base。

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
| CO-22、CO-23、CO-24 | E | 见 1.2 与第二节：以统一基线提交号参与联调；E 侧 683 行（ESS 8 行已回填、其余 675 行标「待实现」）；`ess_cases.json` 随统一基线走 |

---

## 八、尚未闭环且不由 A 单独完成的事项

1. C-02 / C-03 的真实服务实现与注册（`SqlPatientService`、`IAssessmentService` 适配 `ScaleStore`）；
2. B-01 已由 A 合入 `de7fd86`、PR #18 已附说明关闭，B 可直接基于 `v0.6.0-phase6-rc1` 继续查询统计页；
3. D 侧 260 行已回填、E 侧 ESS 8 行已回填且 675 行已标「待实现」，943 行总表已在 `de7fd86` 中合成；E 侧其余 675 行待对应页面实现后补填语义键并清除「待实现」标记；
4. 目标部署环境 Qt SQL 插件 SQLite 版本的 STRICT / JSON 实测（验收清单 V-29）。
