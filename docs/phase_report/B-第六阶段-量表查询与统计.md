# B 第六阶段交付：量表结果查询与统计页面 + 患者侧两处整改

> 负责人：B（舒彦娇，界面 / 患者管理 / 表单控件 / 查询统计）
> 分支：`B-phase6`（基于 `origin/A@c33a838`，即 A 已合入 E `2dc4ecf` 后的统一基线）
> 数据：全部虚构脱敏；不接触真实患者库
> 结论：D 的《联调前交付物清单》中属于 B 的三件事全部完成，14 个自测目标全部通过（详见同目录 `B-第六阶段-测试输出.txt`）

## 一、本阶段做了什么（对应 D 的清单）

| D 清单中「B 还缺少的」 | 本阶段实现 | 验证方式 |
| --- | --- | --- |
| 患者详情页的**实际跳转入口**（只有按钮、点了不走） | 详情页右上「进入量表录入」→ `context->requestActivation("scale-clinical", patientUuid)`；目标模块按 `currentPatientUuid()` 只列该患者的随访与答卷 | `ADScaleUiTest` 51/51（含跳转用例）；无主窗口的独立壳给出明确提示而不是静默失败 |
| 新建患者 **hospitalId 为空** | 建档医院改为从 `IHospitalService` 取候选，选中的医院主键写入 `PatientRecord.hospitalId`，名称只作显示；演示医院表与患者记录同源 | `ADScaleUiTest`（详情页显示 `青岛院区（示例）（HOSP-DEMO-001）`）；`ADScalePatientServiceTest` 65/65 |
| **量表查询、统计页面**（按公共 `scale_code` 与答卷标识检索） | 新增「查询统计」模块（id `query`，覆盖 A 第三阶段的占位入口）：量表查询页 + 量表统计页 | `ADScaleQueryUiTest` 31/31；截图 q1–q6 |

## 二、量表查询页

**页面结构**：查询条件卡 → 四个统计卡（命中答卷 / 已生效 / 草稿 / 覆盖患者）→ 答卷列表 → 答卷明细。

- **检索维度**：患者标识（患者 UUID）、量表编码（下拉取库中实际出现过的 `scale_code`）、评估日期区间（`yyyy-MM-dd`，格式非法时标红并拦下查询）、状态（草稿 / 已生效 / 已作废）、关键字（患者标识 / 答卷标识 / 医院编码模糊匹配）。
- **答卷列表列**：评估日期、患者标识、量表编码、状态、修订号、计时、医院编码、答卷标识；按评估日期倒序，同日期按答卷标识升序，顺序稳定。
- **答卷明细**：选中一行即按状态取明细——草稿读本地草稿层（`loadDraftResults`），已生效/已作废读统一结果表（`listResults`），列含字段编码、实例键、用途、值类型、取值、作答状态、选项码。
- **跳转**：双击某行（或回车）按该答卷的患者标识跳到临床量表模块，与患者详情页同一口径。

## 三、量表统计页

- **总览卡**：答卷总数 / 已生效 / 草稿 / 覆盖患者。
- **按量表编码汇总**：答卷数、已生效、草稿、已作废、已生效占比、覆盖患者、最早与最晚评估日期；按答卷数倒序、同数按编码升序。
- **统计范围**：可按医院编码（`hospital_id`）收窄，默认全部医院。
- 草稿计入答卷总数但单独计数，避免把未提交的答卷算进「已生效占比」。

## 四、数据来源与接口约定

界面不直接拼 SQL，统一经 `AssessmentQueryGateway`（`src/ui/query/AssessmentQueryGateway.h`）：

1. **已注册 `IAssessmentService`** → 走服务：`listSessions(scaleCode, patientId, dateFrom, dateTo, state)`、`listResults`、`loadDraftResults`；
2. **服务未注册但本地库已打开** → 按 D 在 `ClinicalRecordStore` 中确立的口径回落到 C 的 `ScaleStore`（同一 SQLite 连接），在页面侧补齐日期/状态/患者/关键字过滤；
3. **两者都没有** → 页面顶部与空状态都显示「未接入量表结果数据：既没有注册 IAssessmentService，本地数据库也未打开」，不出假数据（截图 q6）。

页面上始终显示当前数据来源（`IAssessmentService` 还是统一结果库直读），避免把演示态当正式态。

### 写入侧的三个 schema 约束（本轮踩到并已按规范修正）

| 约束 | 正确取值 | 说明 |
| --- | --- | --- |
| `occurrence_key` | `'default'` 或 1–9 位纯数字 | 《统一要求》§2.5：`occurrence_rule=default` 的字段写 `'default'`，否则写入被 CHECK 拦下 |
| `purpose` | `response` / `rating` / `derived` / `clinical` / `diagnosis` / `follow_up` | 题项行 `response`，计分行 `derived` |
| `value_type` | `number` / `choice` / `choices` / `text` / `texts` / `date` / `time` / `duration` | 不存在 `integer` / `decimal`；`option_code` 只在 `answer_state <> 'answered'` 且类型为 `choice/choices` 时非空 |

## 五、患者侧两处整改的实现细节

### 1. 详情页跳转入口

- `PatientDetailPage` 新增信号 `openScaleRequested(patientUuid)`，只在 `uuid` 非空时发出；`uuid` 为空时在「操作提示」卡片说明原因。
- 界面层**不直接依赖 `ModuleContext`**：`PatientModuleWindow::setActivationHandler(std::function<void(const QString&)>)` 注入，`PatientModule::createWidget` 里绑定到 `context->requestActivation("scale-clinical", uuid)`。这样 `UiTest` / 演示壳不用链接 APP 层，也不会重演第四五阶段「测试目标链接失败」的问题。
- 详情页同时显示「患者标识」，方便联调时与 `AssessmentSession.patientId` 对账（同一标识）。

### 2. 建档医院编码

- 根因：`PatientServiceAdapter::toRecord` 只写了 `hospitalName`，`PatientRecord.hospitalId` 一直是空的。
- 改法：`Patient` 增加 `hospitalId` 与 `HospitalOption{id, name, code}`；表单的建档医院下拉由 `IHospitalService::listHospitals()` 填充（显示「名称（医院编码）」），保存时把医院主键写入 `hospitalId`；编辑旧记录时先按 `hospitalId` 定位，定位不到再按名称，仍定位不到就补一个保留原值的候选，**不会把已有编码改掉**。
- 演示数据同源：`demopatients.cpp` 新增 `demoHospitalRecords()`，`DemoHospitalService` 与演示患者的 `hospitalId/hospitalName` 出自同一张表，不再出现「患者带医院编码、医院表里查不到」的悬空引用（D 提出的问题）。
- **待 A/C 确认的口径（新增协调项 CO-29）**：`hospitalId` 写医院记录主键（`HOSP-DEMO-001`，与已有演示患者、`scale_response.hospital_id` 一致）还是写医院编码（`DEMO-HOSP-001`）。当前取主键，理由是它已经在患者记录与统一结果库里被用作同一标识；若 A 要求用编码，只需改 `PatientModuleWindow::reloadHospitals` 一行。

## 六、构建与运行

```powershell
$env:PATH = "C:\Qt\6.5.3\msvc2019_64\bin;C:\Windows\System32;C:\Windows;C:\Windows\System32\Wbem"
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH="C:\Qt\6.5.3\msvc2019_64"
cmake --build build --config Release
```

> PATH 必须先收窄到 Qt bin + 系统目录，否则 `windeployqt` POST_BUILD 会失败（第四五阶段已记录）。

本阶段新增/变更的构建目标：

| 目标 | 用途 |
| --- | --- |
| `ADScaleSystem` | 主程序，「查询统计」入口已由 `ScaleQueryModule` 接管 |
| `ADScaleQueryDemo` | 查询统计独立演示壳，`--shots <目录>` 批量导出 q1–q6 |
| `ADScaleQueryUiTest` | 查询统计界面自测（内存库真实写入统一结果表后驱动界面） |
| `ADScalePatientDemo` | 患者模块演示壳（`--shots` / `--embedded-shots`） |

## 七、测试结果

| 目标 | 结果 |
| --- | --- |
| ADScaleQueryUiTest（新增） | 31/31，退出码 0 |
| ADScaleUiTest | 51/51（新增 8 项：医院编码、uuid、跳转、独立壳提示） |
| ADScalePatientServiceTest | 65/65 |
| ADScaleRulesTest | 54/54 |
| ADScaleFormsTest / FormsUiTest | 103/103、24/24 |
| ScaleStoreSelfTest / DbSelfTest | 60（+24）、全部通过 |
| EssAnswerSelfTest | 9/9 |
| ENeuropsychAdapterSelfTest / IntegrationSelfTest | 207、355 |
| ScaleFormSelfTest / GeneralInfoSelfTest / ClinicalIntegrationSelfTest | 全部通过 |

`ADScaleQueryUiTest` 覆盖点（Q01–Q31）：内存库建表与四份答卷写入（3 已生效 + 1 草稿，跨 2 医院 / 3 量表编码 / 3 患者）、列表加载、默认选中带明细、按量表编码过滤、按状态过滤且草稿读本地草稿层、日期区间命中、日期格式非法拦截、关键字命中与无命中空状态、双击/回车跳转带出患者标识、统计页 3 行汇总与各编码计数、数据来源说明、无数据源时标记不可用且表格隐藏。

## 八、截图索引（`docs/phase_report/B-第六阶段-界面截图/`）

| 文件 | 内容 |
| --- | --- |
| `q1_query.png` | 量表查询页：4 份答卷、四个统计卡、选中行带出明细 |
| `q2_query_detail.png` | 选中第三行后的明细联动 |
| `q3_query_filter.png` | 按量表编码 `gds15` 过滤（1 份、16 行明细） |
| `q4_stat.png` | 量表统计页：4 个量表编码汇总 |
| `q5_stat_scope.png` | 统计范围切到 `HOSP-DEMO-002` |
| `q6_no_datasource.png` | 未接入数据源时的界面（不出假数据） |
| `s5_detail.png` | 患者详情：右上「进入量表录入」、建档医院带编码、患者标识可见 |
| `s2_form_blank.png` / `s3_form_error.png` | 新增患者表单与校验（建档医院必填） |

## 九、需要 A / C 确认的事项（接 `B-协调事项清单.md` 的 CO 编号）

| 编号 | 事项 | 当前处理 |
| --- | --- | --- |
| CO-29 | `hospitalId` 写医院主键还是医院编码 | 取主键（与演示患者、`scale_response.hospital_id` 一致），一行可改 |
| CO-30 | `listSessions` 五个过滤参数是否按本页面的语义定稿（`scaleCode` / `patientId` 精确 / `dateFrom`/`dateTo` 含端点 / `state`） | 页面按此语义调用；服务未注册时本地按同一语义过滤，保证切换实现后结果不变 |
| CO-31 | 统计口径：草稿是否计入「答卷总数」、已生效占比是否以总数为分母 | 计入总数、单独计数；导出 CSV 由 C 实现，需要与统计页口径一致 |
| CO-32 | 导出与多医院合并仍走 `data-exchange` 占位入口 | 本阶段只做查询与统计界面，不重复实现 C 的导出 |

## 十、统一约束自查

- [x] 基于 `origin/A@c33a838` 最新基线建立 `B-phase6`，未整分支覆盖 `CMakeLists.txt` / `src/main.cpp`（均为增量：新增 `QUERY_*` 源组、两个目标、一行模块注册）。
- [x] 未改动 `src/scales/clinical/` 与 `src/scales/neuropsych/`。
- [x] 演示数据全部虚构脱敏，医院名标「示例」，不含真实机构与患者信息。
- [x] 0 分与未采集分开：明细里 `answer_state` 原样显示，缺失值显示 `NULL` 而不是 0。
- [x] 界面层不直接依赖 `ModuleContext`（跳转用回调注入），测试目标不需要链接 APP 层。
