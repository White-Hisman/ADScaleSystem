# D 第六阶段跨成员补充说明

2026-12-25 · 联调基线 `v0.6.0-phase6-rc1`（`de7fd86`） · 公共字典 v1.0.0

D 的 11 个录入页、9 个公共编码和 260 行字段映射已可供联调。本次补充了按患者打开临床页、切换保护、跨页面测试和逐字段验收结果。D 已在演示患者与随访服务下验证实际 SQLite 写入。**新建患者的医院编码、B 的跳转入口、C 的正式服务和查询导出仍需联调。**

## B 接入临床页 · CO-18、CO-20

患者保存成功后，以服务返回的 `PatientRecord::uuid` 为准。患者详情页已持有记录时可直接调用下列接口。

```cpp
context->requestActivation("scale-clinical", patient.uuid);
```

- 传患者 UUID。`localCode` 只做显示，模块 ID 固定为 `scale-clinical`。D 首次创建页面读取 `currentPatientUuid()`，缓存页面再次收到激活信号时重新定位。
- 页面只列该患者的随访。刷新时保留当前随访，无法保留时默认选日期最新的一次。点“全部患者”可清除筛选。有未保存改动时取消切换会保留原患者和答案。
- 目标不存在、尚无随访、缺少医院编码或服务未注册时禁止保存。新登记随访后点“刷新随访”即可重试。
- **实测缺口**　`src/ui/patient/PatientServiceAdapter.cpp` 的 `toRecord` 填写了 `hospitalName`，演示服务新增记录的 `hospitalId` 为空。请 B、C 对齐医院来源，让保存后读回的记录带真实的医院编码，并保证 `VisitRecord::patientUuid` 等于同一患者的 UUID。D 不用医院名称或默认编码代填。
- **本轮验证范围**　测试在 B 的实际新增页面建档，由测试程序发出跳转、添加演示随访。确认空医院编码被拦截后，仅在内存测试记录补入 `HOSP-DEMO-001`，再从临床页保存、重载和提交。正式验收还需由 B 的详情页按钮发起，且全程无需测试补值。

## B 查询统计用表 · CO-19

下列 9 个编码均有可录入页面。按公共 `scale_code` 聚合，按 `hospital_id` 和 `response_id` 关联主表与明细。未定义总分的量表请按答卷数或具体字段统计。

| 公共编码 | 已实现录入页 | 字段数 | 统计时注意 |
| --- | --- | ---: | --- |
| `baseline_profile` | 一般资料、既往史、个人史 | 94 | 先保存后两页草稿，再回一般资料提交，三页共一份答卷 |
| `present_illness` | 现病史 | 3 | 主诉、认知表现、精神行为症状 |
| `structured_interview` | 结构性访谈 | 56 | 无知情者时省略关系和知情者追问 |
| `exam_diagnosis` | 检查与诊断 | 27 | 含化验、生物标记物、诊断及随访 |
| `scd_q9` | SCD-Q9 | 10 | `total` 保留半分 |
| `hamd17` | HAMD | 18 | `total`，同次随访两份评定分开统计 |
| `hama14` | HAMA | 15 | `total`，按公共字典保留 `rating` 用途 |
| `gds15` | GDS-15 | 31 | 15 个原答、15 个题分及 `total`，由 D 负责 |
| `scenario` | 情景选择题 | 6 | 逐项统计程度 |

## B、C 验收对照 · CO-21、CO-25 至 CO-27

D-03 在 2026-12-24 的 `1c44840` 中接入，已随 PR #17 进入 main。本次在第六阶段基线上复测。D 在临床页构造时取得 `IAssessmentService`，未注册时使用 `ScaleStore`。请 A、C 在创建页面前注册正式服务。草稿只在本地会话中，正式答卷以 `scale_response` 和 `scale_result` 为准。请保留会话 `notes` 内的随访和明细计数等信息，回读时 D 会核对。会话私有信息不进入公共结果导出。

| 虚构样例或字段 | 预期结果 |
| --- | --- |
| `HOSP-DEMO-001` / `PT-DEMO-0001` / `VISIT-DEMO-0001`，2026-01-15 | `scd_q9` 的 SCD-03，q1 至 q9 依次为字符串码 `1,2,1,2,3,1,1,2,2`，总分 **4.5** |
| B 新建的虚构患者，UUID 由服务生成，测试随访 `VISIT-D-TEST`，2026-01-16 | SCD-02，总分 **0**，仍为 `answered`。两份 SCD 各有 10 条明细 |
| `TEST-SITE` / `PT-FICTION` 的 `exam_diagnosis` 量表字段 `g1` | 未查时 `not_checked`、SQL NULL、`option_code="3"` |
| `structured_interview` 的 `patient_memory.months`、`patient_language.months`、`patient_attention.months` | 依次为 `answered` 数值 0、`na` 加 SQL NULL、`blank` 加 SQL NULL。后两项没有预设选项码 |
| `baseline_profile` 的 `a9_2` | 字典将“不适用”定义为互斥多选项，保存 `answered` 和 `["6"]` |
| 无知情者的访谈 | `informant_status` 为 `"no_informant"`，不写 `informant_relation` 等未采集行 |

实际 `field_code` 原样保留点号、方括号及大小写。缺失选项按字典保留 `option_code`，未采集不写行。以上为数据库对照值，待 B 查询统计与 C 导出后逐项核对。全部样例均为虚构数据。

## A、E 合并与复核 · CO-28

- A 已合入 B 的患者页面。统一病例的医院、患者 UUID、本院编号、随访 UUID 与日期可匹配。A 文档写“示例患者（虚构）”、女、1950-06-01，`src/services/demopatients.cpp` 首条演示记录为另一虚构姓名、男、1960-01-01。请 A 统一基础资料，本轮按标识核对答卷，未改动演示数据。
- `origin/E@2dc4ecf` 中 943 行已填齐，D 的 260 行与基线逐行一致。请 A 合并时保留 E 的 683 行及 D 的 260 行。`gds15` 只归 D。E 的多实例规则由 A、C 与 E 确认，D 的字段均为 `default`。
- 现有独立样例库共 13 份答卷、338 条明细，发布包 9 项检查 `ISSUE_ROWS=0`。正式服务接通后还需验证重启回读、查询、导出和整组验收。ESS 标准病例的更正、作废另按 A 的流程执行。

## 交付物与复现入口

| 仓库相对路径 | 用途 |
| --- | --- |
| `docs/phase_report/D_第六阶段_临床字段核对表.csv` | 260 行字段、来源、取值、映射和样例覆盖 |
| `docs/phase_report/D_第六阶段_映射核对记录.md` | 公共路径、特殊取值与 E 分支比对 |
| `docs/phase_report/D_第六阶段_临床模块测试报告.md` | 运行命令、结果与剩余联调步骤 |
| `tests/data/scdq9_cases.json` | SCD-02 和 SCD-03 输入及期望总分 |
| `tests/clinical/ClinicalHandoff.cpp`、`tests/clinical/verify_phase6.py` | 跨页面测试和独立连接复核 |
