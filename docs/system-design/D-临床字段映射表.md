# D-临床字段映射表

> 阶段：第三阶段（临床字段映射与一般资料页面）
> 负责：D
> 输入：`docs/system-design/D-临床字段设计.md`（第二阶段字段字典，共 199 个字段编码）、C 的 `phase3-implementation/01_第三阶段_schema.sql` 与 `01b_第四阶段预留_schema_scale.sql`
> 第 0–5 节保留本地数据模型设计，供 C 对接。公共结果层以发布包 v1.0.0 的 `fields.csv` 和 [统一接入指南](../requirements/AD量表统一结果数据库_统一要求.md) 为准。

## 第四阶段交付与集成边界

运行 `ADScaleSystem`，进入「临床资料与量表」，从患者与随访列表选择记录。新增随访后点「刷新随访」。列表取自 `IPatientService` 和 `IVisitService`，当前主程序注册演示服务，只使用虚构资料。独立的 `ScaleFormDemo` 仅演示 SCD-Q9。

- 六张表共用保存草稿、重新加载、提交和只读回看流程。切换前可取消以保留未保存的输入。草稿允许缺题，提交检查适用必填项和录入者。评分项全部完成后才显示总分，零分有效，不给出自动诊断。
- 本地演示记录位于 Qt 的 `AppLocalDataLocation/clinical-demo-v1/`。每份 JSON 由医院、患者 UUID、随访 UUID、内部量表编码及评定序号定位。使用文件锁及原子替换保存。记录包含版本、答案提供者、录入者、评定者、创建与更新时间、提交状态和时间。重启后，服务返回相同标识时可继续加载。
- HAMD 的「评定一」「评定二」各自保存、提交和锁定。HAMD、HAMA 提交须填写评定者。SCD-Q9 固定由患者提供答案，可由他人录入。GDS 页面由 E 负责。
- 当前主程序尚未提供 `IAssessmentService`。本机提交仅供演示，JSON 不是统一库导入文件。第五阶段由 C 接入正式事务写入，D 核对完整路径。请勿将本地记录、构建目录或数据库发布包加入 Git。

### 六个页面与公共字段

| 页面 | 本地编码 | 公共量表 | 转换要点 |
| --- | --- | --- | --- |
| 一般资料 | `GENERAL` | `baseline_profile` | 职业 5 才取 `a7_other`。同住人员本地 9 单选互斥，转换为 `a9_2` 的 `["6"]`、`answered`，`option_code` 为空。姓名、证件、联系方式与签署信息留在本地。 |
| 既往史 | `PAST_HISTORY` | `baseline_profile` | B2.2、B2.4 本地按收缩压/舒张压录入，分别拆为 `b2_2.systolic`、`b2_2.diastolic` 和 `b2_4.systolic`、`b2_4.diastolic`，单位 mmHg。CB.1–3 对应 `b6_1`–`b6_3`，B12 选有时可填 `b12_details`。 |
| 个人史 | `PERSONAL_HISTORY` | `baseline_profile` | C2.1 红酒、白酒、啤酒依次对应 `c2_1_wine`、`c2_1_spirit`、`c2_1_beer`。戒烟、戒酒年限按父题递归显示。 |
| SCD-Q9 | `SCD_Q9` | `scd_q9` | `q1`–`q9` 为选项字符串。第 4、5、7 题“偶尔”计 0.5。数值 `total` 为 0–9。 |
| HAMD | `HAMD` | `hamd17` | `score_01`–`score_17` 为数字。第 4、5、6、12、13、14、16、17 题上限 2，其余上限 4。`total` 为 0–52。 |
| HAMA | `HAMA` | `hama14` | `score_01`–`score_14` 每题 0–4 分。末项保留原题号 F.14。`total` 为 0–56。 |

前三页是同一份基线资料的分区。接入时需按同一随访汇总，避免分区保存互相覆盖。隐藏或未采集的值不写入公共明细。已填数字 0 保留为 `answered`，明确缺失按字典单独转换。


## 0. 结论摘要

1. 字段字典共 **199** 个字段编码，本表逐条给出唯一落点，无遗漏、无重复。
2. 落点分布：`t_patient` **18** 项、`t_visit` **1** 项、`t_scale_answer` **175** 项、`t_scale_record.total_score` **4** 项、不落库 **1** 项。
3. **`t_patient` 现有列基本够用**：只有身高、体重为待定项（确认项 1），即使不改表也能用答案表承载，页面代码不受影响。
4. 患者级与随访级的边界见第 2 节；同一字段只写一处，不存在双写（规则 R5）。
5. 与 C 待确认 4 项、需与组长确认 1 项，集中在第 4 节，均为“加不加列”级别，不阻塞当前开发。

## 1. 落点总则

199 个字段编码全部落在既有的四张表上，不新增业务表、不新增字典表。判定顺序自上而下，命中即停：

| 规则 | 内容 | 影响字段 |
|---|---|---|
| **R1 有列优先** | `t_patient` 或 `t_visit` 已有语义对应的列时，只写该列，不再写答案行 | 18 + 1 = 19 项 |
| **R2 无列进 EAV** | 无对应列时写 `t_scale_answer`，`item_code` = 字段编码，`record_id` 指向当次随访的 `t_scale_record` | 175 项 |
| **R3 总分冗余** | `*_TOTAL` 只写 `t_scale_record.total_score`，不写答案行、不在 `t_item_def` 登记 | 4 项 |
| **R4 派生不存** | `GENERAL_A2_AGE` 由 `birth_date` 与就诊日期实时计算，不入库 | 1 项 |
| **R5 单写** | 同一字段只有一个写入点；需要跨表展示时用 JOIN 或视图，不做冗余双写 | 全体 |

`t_scale_answer` 的列选择规则（与 C 的字典一致）：

| 答案形态 | 写入列 | 示例 |
|---|---|---|
| 单选 / 是否 | `answer_code`（编码转字符串） | `GENERAL_A1_GENDER` → `"1"` |
| 多选 | `answer_code`，逗号分隔 | `GENERAL_A9_2_CORESIDENTS` → `"2,3,5"` |
| 数值（身高、年限、饮酒量） | `answer_num` | `PAST_B1_1_CVD_YEARS` → `8.0` |
| 自由文本 / 签名 / 日期 | `answer_text` | `HISTORY_CHIEF_COMPLAINT`、`CONSENT_SUBJECT_SIGN` |
| 分级评分（HAMD/HAMA） | `answer_score` | `HAMD_1` → `3` |
| 原始答案 + 折算分（GDS） | `answer_code` + `answer_score` | `GDS_2`（正序）→ `"1"` + `1`；`GDS_1`（反序）→ `"2"` + `1` |

`t_scale_answer` 上有 `UNIQUE (record_id, item_code)`，因此写入语义是 **upsert**（`INSERT … ON CONFLICT(record_id, item_code) DO UPDATE`），重复保存草稿不产生重复行；未填写的字段不写行，而不是写空串——否则“未填”与“填了空”无法区分。

## 2. 临床字段与患者、随访的关系

这一节是本表的判定依据：**一个字段属于患者还是属于某次随访，取决于“跨随访是否可能变化”，与它在量表里的位置无关。**

| 归属 | 判定标准 | 落点 | 数量 |
|---|---|---|---|
| **患者级** | 身份、人口学与建档属性，跨随访应保持一致；改动属于“更正档案”而非“新观察到的情况” | `t_patient` 列 | 18 |
| **随访级** | 每次随访重新采集，或本身描述“当下状态”；同一患者不同随访点的值可以不同且都需保留 | `t_scale_record` + `t_scale_answer`（按 `visit_id` 隔离） | 175 + 4 |
| **派生** | 可由其他字段计算，存了必然与源字段不一致 | 不落库 | 1 |

### 2.1 直落列字段清单（不按随访重复）

下表 18 项写 `t_patient`、1 项写 `t_visit`；其余字段见 2.2。

| 字段编码 | 中文含义 | 目标列 |
|---|---|---|
| `CONSENT_SIGNED` | 知情同意状态 | `t_patient.consent_signed` |
| `CONSENT_SUBJECT_DATE` | 受访者签署日期 | `t_patient.consent_date` |
| `GENERAL_NAME` | 患者姓名 | `t_patient.name` |
| `GENERAL_ID_CARD` | 身份证号码 | `t_patient.id_card` |
| `GENERAL_ADDRESS` | 地址 | `t_patient.address` |
| `GENERAL_RESEARCHER` | 研究者姓名 | `t_patient.researcher_name` |
| `GENERAL_DIAGNOSIS` | 诊断 | `t_patient.diagnosis` |
| `GENERAL_REMARK` | 备注 | `t_patient.remark` |
| `GENERAL_A1_GENDER` | 性别 | `t_patient.gender` |
| `GENERAL_A3_BIRTH_DATE` | 出生日期 | `t_patient.birth_date` |
| `GENERAL_A6_EDUCATION_YEARS` | 受教育年限 | `t_patient.education_years` |
| `GENERAL_A7_OCCUPATION` | 职业 | `t_patient.occupation` |
| `GENERAL_A7_1_OCCUPATION_TYPE` | 工作性质 | `t_patient.occupation_type` |
| `GENERAL_A8_MARITAL` | 婚姻状况 | `t_patient.marital_status` |
| `GENERAL_PHONE1` | 手机号码1 | `t_patient.phone1` |
| `GENERAL_PHONE2` | 手机号码2 | `t_patient.phone2` |
| `GENERAL_WECHAT` | 微信号 | `t_patient.wechat` |
| `GENERAL_A10_CASE_SOURCE` | 病例来源 | `t_patient.case_source` |
| `GENERAL_START_DATE` | 开始日期 | `t_visit.visit_date` |

### 2.2 各模块落点分布（按 `scale_code`）

| 模块 | `scale_code` | 字段数 | 落列 | 落答案表 | 总分 | 派生 |
|---|---|---|---|---|---|---|
| 知情同意 | `CONSENT` | 5 | 2 | 3 | 0 | 0 |
| 一般资料（封面 / A1–A10） | `GENERAL` | 27 | 17 | 9 | 0 | 1 |
| 既往史 | `PAST_HISTORY` | 52 | 0 | 52 | 0 | 0 |
| 个人史 | `PERSONAL_HISTORY` | 21 | 0 | 21 | 0 | 0 |
| SCD-Q9 | `SCD_Q9` | 10 | 0 | 9 | 1 | 0 |
| 现病史 | `CURRENT_HISTORY` | 4 | 0 | 4 | 0 | 0 |
| 化验检查（近 1 年） | `LAB_EXAM` | 6 | 0 | 6 | 0 | 0 |
| 生物标记物 | `BIOMARKER` | 19 | 0 | 19 | 0 | 0 |
| HAMD 汉密尔顿抑郁量表 | `HAMD` | 18 | 0 | 17 | 1 | 0 |
| HAMA 汉密尔顿焦虑量表 | `HAMA` | 15 | 0 | 14 | 1 | 0 |
| GDS 老年抑郁量表 | `GDS` | 16 | 0 | 15 | 1 | 0 |
| 情景选择题 | `SCENARIO_Q` | 6 | 0 | 6 | 0 | 0 |

需要特别说明两点：

1. **既往史、个人史被归为随访级，而非患者级。** 虽然“有无高血压”听起来是稳定的病史，但 B2.3“是否规律服药”、B2.5“血压是否稳定”问的是**当下状态**，且量表在随访点重复施测。若强行放患者级，第二次随访就会覆盖基线答案，纵向对比直接失效。
2. **`t_patient` 上的 `consent_signed` / `consent_date` 是状态列，不是签署明细。** 4 个签署字段里只有受访者日期有列；两个签名与主试日期走 `CONSENT` 记录。这样 `t_patient` 仍能一条 SQL 查出“谁签了、哪天签的”，明细留给需要留痕的场景。

## 3. 逐字段映射详表

### 3.1 知情同意 — 5 项，`scale_code = CONSENT`

`t_patient` 只有 `consent_signed` 与 `consent_date` 两列，5 个签署字段中 2 个落列、3 个落答案表，`scale_code = CONSENT`。

| 字段编码 | 中文含义 | 存储位置 | 写入规则 | 备注 |
|---|---|---|---|---|
| `CONSENT_SIGNED` | 知情同意状态 | `t_patient.consent_signed` | 0/1 整数直存；勾选即 1 | NOT NULL DEFAULT 0 |
| `CONSENT_SUBJECT_SIGN` | 受访者签名 | `t_scale_answer.answer_text` | 签名文本直存 | ※ t_patient 无签名列，见确认项 2 |
| `CONSENT_SUBJECT_DATE` | 受访者签署日期 | `t_patient.consent_date` | YYYY-MM-DD | 受试者签署日期，与 consent_signed 同批写入 |
| `CONSENT_INVESTIGATOR_SIGN` | 主试签名 | `t_scale_answer.answer_text` | 签名文本直存 | ※ 同上 |
| `CONSENT_INVESTIGATOR_DATE` | 主试签署日期 | `t_scale_answer.answer_text` | YYYY-MM-DD | ※ t_patient 只有一个 consent_date |

### 3.2 一般资料（封面 / A1–A10） — 27 项，`scale_code = GENERAL`

封面 + 知情同意之外的 A1–A10。本模块的 27 项分散在三类落点：`t_patient` 16 项、`t_visit` 1 项、`t_scale_answer` 9 项，另有 1 项为派生值，因此逐条列出；落答案表部分的 `scale_code = GENERAL`。

| 字段编码 | 中文含义 | 存储位置 | 写入规则 | 备注 |
|---|---|---|---|---|
| `GENERAL_NAME` | 患者姓名 | `t_patient.name` | 文本直存 | NOT NULL，唯一必填项 |
| `GENERAL_ID_CARD` | 身份证号码 | `t_patient.id_card` | 文本直存（18 位，末位可为 X） | ※ 合并匹配键，见风险 R-2 |
| `GENERAL_ADDRESS` | 地址 | `t_patient.address` | 文本直存 |  |
| `GENERAL_RESEARCHER` | 研究者姓名 | `t_patient.researcher_name` | 文本直存 | 基线研究者；随访复用时另写 t_visit.researcher_name |
| `GENERAL_START_DATE` | 开始日期 | `t_visit.visit_date` | YYYY-MM-DD；同时作为基线 visit 的就诊日期 | NOT NULL |
| `GENERAL_DIAGNOSIS` | 诊断 | `t_patient.diagnosis` | 文本直存 | 基线诊断；随访诊断写 t_visit.diagnosis |
| `GENERAL_REMARK` | 备注 | `t_patient.remark` | 文本直存 |  |
| `GENERAL_A1_GENDER` | 性别 | `t_patient.gender` | 1/2 整数直存 | 字典 gender |
| `GENERAL_A2_AGE` | 年龄 | `—（不落库）` | 不写库，由 birth_date 与 visit_date 实时计算 | ※ 派生值，见规则 R4 |
| `GENERAL_A3_BIRTH_DATE` | 出生日期 | `t_patient.birth_date` | YYYY-MM-DD |  |
| `GENERAL_A4_HEIGHT` | 身高 | `t_scale_answer.answer_num` | REAL 直存（cm） | ※ 建议改为 t_patient 新列，见确认项 1 |
| `GENERAL_A5_WEIGHT` | 体重 | `t_scale_answer.answer_num` | REAL 直存（kg） | ※ 同上 |
| `GENERAL_A6_EDUCATION_YEARS` | 受教育年限 | `t_patient.education_years` | 整数直存，0 为有效值 | 区分“未填”与“0 年” |
| `GENERAL_A7_OCCUPATION` | 职业 | `t_patient.occupation` | 整数编码转字符串（"1"–"5"） | ※ 列是 TEXT，见确认项 4 |
| `GENERAL_A7_OTHER` | 其他职业 | `t_scale_answer.answer_text` | 仅职业为 5 时填写 | 公共字段 a7_other |
| `GENERAL_A7_1_OCCUPATION_TYPE` | 工作性质 | `t_patient.occupation_type` | 1–4 整数直存 |  |
| `GENERAL_A8_MARITAL` | 婚姻状况 | `t_patient.marital_status` | 1–5 整数直存 |  |
| `GENERAL_A9_1_LIVING` | 近一年居住安排 | `t_scale_answer.answer_code` | 1/2 编码转字符串 |  |
| `GENERAL_A9_2_CORESIDENTS` | 同住人员 | `t_scale_answer.answer_code` | 多选逗号分隔，如 "2,3,5" | 与 C 多选约定一致 |
| `GENERAL_A9_2_OTHER` | 其他同住人员说明 | `t_scale_answer.answer_text` | 文本直存 | 设计补充字段，原表无此格 |
| `GENERAL_A9_3_SIBLINGS` | 是否有健在兄弟姐妹 | `t_scale_answer.answer_code` | 1/2 编码转字符串 |  |
| `GENERAL_A9_4_FRIENDS` | 可获支持的密切朋友数 | `t_scale_answer.answer_code` | 1–4 编码转字符串 |  |
| `GENERAL_A9_5_NEIGHBORS` | 与邻居关系 | `t_scale_answer.answer_code` | 1–4 编码转字符串 |  |
| `GENERAL_PHONE1` | 手机号码1 | `t_patient.phone1` | 文本直存（11 位，1 开头） | 只收手机号，不收录座机；不得按整数存 |
| `GENERAL_PHONE2` | 手机号码2 | `t_patient.phone2` | 文本直存（11 位，1 开头） | 只收手机号，不收录座机 |
| `GENERAL_WECHAT` | 微信号 | `t_patient.wechat` | 文本直存 |  |
| `GENERAL_A10_CASE_SOURCE` | 病例来源 | `t_patient.case_source` | 1/2 整数直存 |  |

### 3.3 既往史 — 52 项，`scale_code = PAST_HISTORY`

全部落 `t_scale_answer`，`scale_code = PAST_HISTORY`。条目定义登记进 `t_item_def`（`item_code` 即本表字段编码，`item_no` 存原题号），`item_type` 取 C 字典枚举，`options_json` 存选项数组。本模块无总分行，不使用 `t_scale_record.total_score`。

| 字段编码 | 中文含义 | 存储位置 | 写入规则 | 备注 |
|---|---|---|---|---|
| `PAST_B1_CVD` | 脑血管病史 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B1_1_CVD_YEARS` | 脑血管病患病年限 | `t_scale_answer.answer_num` | 数值直存 |  |
| `PAST_B1_2_CVD_TYPE` | 脑血管病类型 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B1_3_CVD_MED` | 脑血管病规律服药 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B1_4_CVD_STABLE` | 脑血管病情稳定 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B1_5_CVD_ACUTE_COG` | 脑血管病致急性认知障碍 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B2_HTN` | 高血压史 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B2_1_HTN_YEARS` | 高血压年限 | `t_scale_answer.answer_num` | 数值直存 |  |
| `PAST_B2_2_MAX_BP` | 最高血压 | `t_scale_answer.answer_text` | 文本直存 |  |
| `PAST_B2_3_HTN_MED` | 高血压规律服药 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B2_4_USUAL_BP` | 平素血压 | `t_scale_answer.answer_text` | 文本直存 |  |
| `PAST_B2_5_HTN_STABLE` | 血压稳定 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B3_DIABETES` | 糖尿病史 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B3_1_DIAB_YEARS` | 糖尿病年限 | `t_scale_answer.answer_num` | 数值直存 |  |
| `PAST_B3_2_DIAB_MED` | 糖尿病规律服药 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B3_3_DIAB_STABLE` | 血糖稳定 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B4_CAD` | 冠心病史 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B4_1_CAD_YEARS` | 冠心病年限 | `t_scale_answer.answer_num` | 数值直存 |  |
| `PAST_B4_2_CAD_MED` | 冠心病规律服药 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B4_3_CAD_STABLE` | 冠心病稳定 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B4_4_HEART_FAILURE` | 心功能不全 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B5_HYPERLIPID` | 高脂血症史 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B5_1_HYPERLIPID_YEARS` | 高脂血症年限 | `t_scale_answer.answer_num` | 数值直存 |  |
| `PAST_B5_2_HYPERLIPID_MED` | 高脂血症规律服药 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B5_3_HYPERLIPID_STABLE` | 高脂血症稳定 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B6_ANEMIA` | 贫血史 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B6_1_ANEMIA_YEARS` | 贫血年限 | `t_scale_answer.answer_num` | 数值直存 |  |
| `PAST_B6_2_ANEMIA_MED` | 贫血规律服药 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B6_3_ANEMIA_STABLE` | 贫血稳定 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B7_CO` | CO中毒史 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B7_1_CO_YEARS` | CO中毒年限 | `t_scale_answer.answer_num` | 数值直存 |  |
| `PAST_B7_2_CO_ACUTE_COG` | CO中毒致急性认知障碍 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B7_3_CO_WORSEN_COG` | CO中毒加重原认知障碍 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B8_ANESTHESIA` | 手术全麻史 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B8_1_ANESTHESIA_YEARS` | 手术全麻年限 | `t_scale_answer.answer_num` | 数值直存 |  |
| `PAST_B8_2_ANESTHESIA_ACUTE_COG` | 全麻致急性认知障碍 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B8_3_ANESTHESIA_WORSEN_COG` | 全麻加重原认知障碍 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B9_THYROID` | 甲状腺功能异常史 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B9_1_THYROID_YEARS` | 甲状腺异常年限 | `t_scale_answer.answer_num` | 数值直存 |  |
| `PAST_B9_2_THYROID_MED` | 甲状腺异常规律服药 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B9_3_THYROID_ACUTE_COG` | 甲状腺异常致急性认知障碍 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B9_4_THYROID_WORSEN_COG` | 甲状腺异常加重认知障碍 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B10_HEAD_INJURY` | 脑外伤史 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B10_1_HEAD_INJURY_YEARS` | 脑外伤年限 | `t_scale_answer.answer_num` | 数值直存 |  |
| `PAST_B10_2_HEAD_INJURY_ACUTE_COG` | 脑外伤致急性认知障碍 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B10_3_HEAD_INJURY_WORSEN_COG` | 脑外伤加重认知障碍 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B11_DEMENTIA_FH` | 痴呆家族史 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B11_1_FIRST_DEGREE_COUNT` | 患病一级亲属数 | `t_scale_answer.answer_num` | 整数直存 | 一级亲属人数，整数计数，不是选项编码 |
| `PAST_B11_2_SECOND_DEGREE_COUNT` | 患病二级亲属数 | `t_scale_answer.answer_num` | 整数直存 | 二级亲属人数，整数计数，不是选项编码 |
| `PAST_B12_MRI_CONTRA` | 是否有MRI禁忌 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PAST_B12_DETAILS` | MRI 禁忌说明 | `t_scale_answer.answer_text` | B12 选 2 时选填 | 公共字段 b12_details |
| `PAST_B13_OTHER` | 其他既往史 | `t_scale_answer.answer_text` | 文本直存 |  |

### 3.4 个人史 — 21 项，`scale_code = PERSONAL_HISTORY`

全部落 `t_scale_answer`，`scale_code = PERSONAL_HISTORY`。条目定义登记进 `t_item_def`（`item_code` 即本表字段编码，`item_no` 存原题号），`item_type` 取 C 字典枚举，`options_json` 存选项数组。本模块无总分行，不使用 `t_scale_record.total_score`。

| 字段编码 | 中文含义 | 存储位置 | 写入规则 | 备注 |
|---|---|---|---|---|
| `PERSONAL_C1_SMOKING` | 吸烟史 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PERSONAL_C1_1_SMOKING_YEARS` | 吸烟年限 | `t_scale_answer.answer_num` | 数值直存 |  |
| `PERSONAL_C1_2_CIGARETTES_DAY` | 每日吸烟量 | `t_scale_answer.answer_num` | 数值直存 |  |
| `PERSONAL_C1_3_QUIT_SMOKING` | 是否已戒烟 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PERSONAL_C1_4_QUIT_SMOKING_YEARS` | 戒烟年限 | `t_scale_answer.answer_num` | 数值直存 |  |
| `PERSONAL_C2_ALCOHOL_HISTORY` | 饮酒史 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PERSONAL_C2_1_RED_WINE` | 红酒日饮酒量 | `t_scale_answer.answer_num` | 数值直存 |  |
| `PERSONAL_C2_1_BAIJIU` | 白酒日饮酒量 | `t_scale_answer.answer_num` | 数值直存 |  |
| `PERSONAL_C2_1_BEER` | 啤酒日饮酒量 | `t_scale_answer.answer_num` | 数值直存 |  |
| `PERSONAL_C2_2_ALCOHOL_YEARS` | 饮酒年限 | `t_scale_answer.answer_num` | 数值直存 |  |
| `PERSONAL_C2_3_QUIT_ALCOHOL` | 是否已戒酒 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PERSONAL_C2_3_1_QUIT_ALCOHOL_YEARS` | 戒酒年限 | `t_scale_answer.answer_num` | 数值直存 |  |
| `PERSONAL_C3_1_DIET` | 饮食偏好 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PERSONAL_C3_2_DRINKS` | 平时是否饮酒 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PERSONAL_C3_2_1_DRINK_FREQ` | 平时饮酒频率 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PERSONAL_C3_3_TEA` | 平时是否喝茶 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PERSONAL_C3_3_1_TEA_FREQ` | 喝茶频率 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PERSONAL_C3_4_COFFEE` | 平时是否喝咖啡 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PERSONAL_C3_4_1_COFFEE_FREQ` | 喝咖啡频率 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PERSONAL_C3_5_FISH` | 平时是否吃鱼 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `PERSONAL_C3_5_1_FISH_FREQ` | 吃鱼频率 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |

### 3.5 SCD-Q9 — 10 项，`scale_code = SCD_Q9`

条目落 `t_scale_answer`、总分落 `t_scale_record.total_score`，`scale_code = SCD_Q9`。条目定义登记进 `t_item_def`（`item_code` 即本表字段编码，`item_no` 存原题号）。计分口径见字段设计定稿 D4：是=1/否=0；经常=1/偶尔=0.5/从未=0，总分 0–9。

| 字段编码 | 中文含义 | 存储位置 | 写入规则 | 备注 |
|---|---|---|---|---|
| `SCD_Q9_1` | 认为自己有记忆问题 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `SCD_Q9_2` | 回忆3–5天前对话困难 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `SCD_Q9_3` | 认为近两年有记忆问题 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `SCD_Q9_4` | 忘记重要日期频率 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `SCD_Q9_5` | 忘记常用号码频率 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `SCD_Q9_6` | 容易忘记要做/要说的事 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `SCD_Q9_7` | 到商店忘记要买什么频率 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `SCD_Q9_8` | 认为记忆力比5年前差 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `SCD_Q9_9` | 越来越记不住物品放置处 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `SCD_Q9_TOTAL` | SCD-Q9总分 | `t_scale_record.total_score` | 按核定规则计算后写入（REAL） | ※ 不写答案行、不登记 item_def，见规则 R3 |

### 3.6 现病史 — 4 项，`scale_code = CURRENT_HISTORY`

全部落 `t_scale_answer`，`scale_code = CURRENT_HISTORY`。条目定义登记进 `t_item_def`（`item_code` 即本表字段编码，`item_no` 存原题号），`item_type` 取 C 字典枚举，`options_json` 存选项数组。本模块无总分行，不使用 `t_scale_record.total_score`。

| 字段编码 | 中文含义 | 存储位置 | 写入规则 | 备注 |
|---|---|---|---|---|
| `HISTORY_CHIEF_COMPLAINT` | 主诉 | `t_scale_answer.answer_text` | 文本直存 |  |
| `HISTORY_CURRENT` | 现病史概述 | `t_scale_answer.answer_text` | 文本直存 |  |
| `HISTORY_COG_EXAMPLE` | 认知障碍表现举例 | `t_scale_answer.answer_text` | 文本直存 |  |
| `HISTORY_BPSD` | 痴呆精神行为症状 | `t_scale_answer.answer_text` | 文本直存 |  |

### 3.7 化验检查（近 1 年） — 6 项，`scale_code = LAB_EXAM`

全部落 `t_scale_answer`，`scale_code = LAB_EXAM`。条目定义登记进 `t_item_def`（`item_code` 即本表字段编码，`item_no` 存原题号），`item_type` 取 C 字典枚举，`options_json` 存选项数组。本模块无总分行，不使用 `t_scale_record.total_score`。

| 字段编码 | 中文含义 | 存储位置 | 写入规则 | 备注 |
|---|---|---|---|---|
| `LAB_G1_SYPHILIS` | 梅毒抗体阳性 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `LAB_G2_HCY` | 同型半胱氨酸异常 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `LAB_G3_FOLATE` | 叶酸缺乏 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `LAB_G4_B12` | 血清维生素B12降低 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `LAB_G5_THYROID` | 甲状腺激素异常 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `LAB_G6_HEMOGLOBIN` | 血红蛋白低下 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |

### 3.8 生物标记物 — 19 项，`scale_code = BIOMARKER`

全部落 `t_scale_answer`，`scale_code = BIOMARKER`。条目定义登记进 `t_item_def`（`item_code` 即本表字段编码，`item_no` 存原题号），`item_type` 取 C 字典枚举，`options_json` 存选项数组。本模块无总分行，不使用 `t_scale_record.total_score`。

| 字段编码 | 中文含义 | 存储位置 | 写入规则 | 备注 |
|---|---|---|---|---|
| `BIO_I1_MRI_DONE` | 是否做临床序列MRI | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `BIO_I1_1_HIPPOCAMPAL_ATROPHY` | 是否海马萎缩 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `BIO_I1_1_2_HIPPOCAMPAL_GRADE` | 海马萎缩程度 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `BIO_I1_1_3_HIPPOCAMPAL_SIDE` | 海马萎缩较重侧 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `BIO_I1_2_2_FRONTOTEMPORAL` | 是否额颞叶萎缩 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `BIO_I1_2_2_1_ASYMMETRIC` | 额颞叶是否非对称萎缩 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `BIO_I1_2_2_2_STEPPED` | 是否阶梯性萎缩 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `BIO_I1_2_3_OTHER_ATROPHY` | 是否其他部位萎缩 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `BIO_I1_2_3_OTHER_SITE` | 其他萎缩部位 | `t_scale_answer.answer_text` | 文本直存 |  |
| `BIO_I2_ABETA_PET_DONE` | 是否做Aβ-PET | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `BIO_I2_ABETA_PET_ABNORMAL` | Aβ-PET是否异常 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `BIO_I3_TAU_PET_DONE` | 是否做tau-PET | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `BIO_I3_TAU_PET_ABNORMAL` | tau-PET是否异常 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `BIO_I4_CSF_DONE` | 是否做脑脊液Aβ与Tau检查 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `BIO_I5_URINE_DONE` | 是否做AD相关尿检查 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `BIO_I6_APOE_DONE` | 是否做APOE ε4检查 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `BIO_I6_APOE_RESULT` | APOE ε4检查结果 | `t_scale_answer.answer_text` | 文本直存 |  |
| `BIO_PLASMA_AD_DONE` | 是否做血浆AD标记物检查 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `BIO_PLASMA_AD_RESULT` | 血浆AD标记物结果 | `t_scale_answer.answer_text` | 文本直存 |  |

### 3.9 HAMD 汉密尔顿抑郁量表 — 18 项，`scale_code = HAMD`

条目落 `t_scale_answer`、总分落 `t_scale_record.total_score`，`scale_code = HAMD`。条目定义登记进 `t_item_def`（`item_code` 即本表字段编码，`item_no` 存原题号）。计分口径见字段设计定稿 D5：17 项求和（0–52，9 项 0–4 分 + 8 项 0–2 分），界值 <7 正常 / ≥7 可能 / ≥17 肯定 / ≥24 严重。

| 字段编码 | 中文含义 | 存储位置 | 写入规则 | 备注 |
|---|---|---|---|---|
| `HAMD_1` | 忧郁情绪评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMD_2` | 有罪感评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMD_3` | 自杀评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMD_4` | 入睡困难评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMD_5` | 睡眠不深评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMD_6` | 早醒评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMD_7` | 工作和兴趣评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMD_8` | 阻滞评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMD_9` | 激越评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMD_10` | 精神性焦虑评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMD_11` | 躯体性焦虑评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMD_12` | 胃肠道症状评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMD_13` | 全身症状评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMD_14` | 性症状评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMD_15` | 疑病评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMD_16` | 体重减轻评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMD_17` | 自知力评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMD_TOTAL` | HAMD总分 | `t_scale_record.total_score` | 按核定规则计算后写入（REAL） | ※ 不写答案行、不登记 item_def，见规则 R3 |

### 3.10 HAMA 汉密尔顿焦虑量表 — 15 项，`scale_code = HAMA`

条目落 `t_scale_answer`、总分落 `t_scale_record.total_score`，`scale_code = HAMA`。条目定义登记进 `t_item_def`（`item_code` 即本表字段编码，`item_no` 存原题号）。

| 字段编码 | 中文含义 | 存储位置 | 写入规则 | 备注 |
|---|---|---|---|---|
| `HAMA_1` | 焦虑心境评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMA_2` | 紧张评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMA_3` | 害怕评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMA_4` | 失眠评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMA_5` | 认知功能评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMA_6` | 抑郁心境评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMA_7` | 躯体性焦虑（肌肉系统）评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMA_8` | 躯体性焦虑（感觉系统）评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMA_9` | 心血管系统症状评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMA_10` | 呼吸系统症状评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMA_11` | 胃肠道症状评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMA_12` | 生殖泌尿系统症状评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMA_13` | 植物神经系统症状评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMA_14` | 会谈时行为表现评分 | `t_scale_answer.answer_score` | 评分整数直存 |  |
| `HAMA_TOTAL` | HAMA总分 | `t_scale_record.total_score` | 按核定规则计算后写入（REAL） | ※ 不写答案行、不登记 item_def，见规则 R3 |

### 3.11 GDS 老年抑郁量表 — 16 项，`scale_code = GDS`

条目落 `t_scale_answer`、总分落 `t_scale_record.total_score`，`scale_code = GDS`。条目定义登记进 `t_item_def`（`item_code` 即本表字段编码，`item_no` 存原题号）。计分口径见字段设计定稿 D6：反序 5 题（`GDS_1/5/7/11/13`，答“否”记 1 分）、正序 10 题（答“是”记 1 分）；总分 0–15，界值 0–4 正常 / 5–8 轻度 / 9–11 中度 / 12–15 重度。`answer_code` 存原始 1/2，`answer_score` 存折算 0/1，方向由题目定义元数据给出，不倒置选项顺序。

| 字段编码 | 中文含义 | 存储位置 | 写入规则 | 备注 |
|---|---|---|---|---|
| `GDS_1` | 生活基本满意 | `t_scale_answer.answer_code + answer_score` | answer_code 存原始 1/2；answer_score 按 score_direction 折算 0/1 | 原始答案与得分分开保存 |
| `GDS_2` | 放弃许多爱好与兴趣 | `t_scale_answer.answer_code + answer_score` | answer_code 存原始 1/2；answer_score 按 score_direction 折算 0/1 | 原始答案与得分分开保存 |
| `GDS_3` | 觉得生活空虚 | `t_scale_answer.answer_code + answer_score` | answer_code 存原始 1/2；answer_score 按 score_direction 折算 0/1 | 原始答案与得分分开保存 |
| `GDS_4` | 感到厌倦 | `t_scale_answer.answer_code + answer_score` | answer_code 存原始 1/2；answer_score 按 score_direction 折算 0/1 | 原始答案与得分分开保存 |
| `GDS_5` | 大部分时间精力充沛 | `t_scale_answer.answer_code + answer_score` | answer_code 存原始 1/2；answer_score 按 score_direction 折算 0/1 | 原始答案与得分分开保存 |
| `GDS_6` | 害怕有不幸的事发生 | `t_scale_answer.answer_code + answer_score` | answer_code 存原始 1/2；answer_score 按 score_direction 折算 0/1 | 原始答案与得分分开保存 |
| `GDS_7` | 大部分时间感到幸福 | `t_scale_answer.answer_code + answer_score` | answer_code 存原始 1/2；answer_score 按 score_direction 折算 0/1 | 原始答案与得分分开保存 |
| `GDS_8` | 经常感到孤立无援 | `t_scale_answer.answer_code + answer_score` | answer_code 存原始 1/2；answer_score 按 score_direction 折算 0/1 | 原始答案与得分分开保存 |
| `GDS_9` | 宁愿在家而不做新鲜事 | `t_scale_answer.answer_code + answer_score` | answer_code 存原始 1/2；answer_score 按 score_direction 折算 0/1 | 原始答案与得分分开保存 |
| `GDS_10` | 记忆力比以前差 | `t_scale_answer.answer_code + answer_score` | answer_code 存原始 1/2；answer_score 按 score_direction 折算 0/1 | 原始答案与得分分开保存 |
| `GDS_11` | 现在活着很开心 | `t_scale_answer.answer_code + answer_score` | answer_code 存原始 1/2；answer_score 按 score_direction 折算 0/1 | 原始答案与得分分开保存 |
| `GDS_12` | 觉得这样活着毫无意义 | `t_scale_answer.answer_code + answer_score` | answer_code 存原始 1/2；answer_score 按 score_direction 折算 0/1 | 原始答案与得分分开保存 |
| `GDS_13` | 觉得生活充满活力 | `t_scale_answer.answer_code + answer_score` | answer_code 存原始 1/2；answer_score 按 score_direction 折算 0/1 | 原始答案与得分分开保存 |
| `GDS_14` | 觉得处境毫无希望 | `t_scale_answer.answer_code + answer_score` | answer_code 存原始 1/2；answer_score 按 score_direction 折算 0/1 | 原始答案与得分分开保存 |
| `GDS_15` | 觉得大多数人比自己强得多 | `t_scale_answer.answer_code + answer_score` | answer_code 存原始 1/2；answer_score 按 score_direction 折算 0/1 | 原始答案与得分分开保存 |
| `GDS_TOTAL` | GDS总分 | `t_scale_record.total_score` | 按核定规则计算后写入（REAL） | ※ 不写答案行、不登记 item_def，见规则 R3 |

### 3.12 情景选择题 — 6 项，`scale_code = SCENARIO_Q`

全部落 `t_scale_answer`，`scale_code = SCENARIO_Q`。条目定义登记进 `t_item_def`（`item_code` 即本表字段编码，`item_no` 存原题号），`item_type` 取 C 字典枚举，`options_json` 存选项数组。本模块无总分行，不使用 `t_scale_record.total_score`。

| 字段编码 | 中文含义 | 存储位置 | 写入规则 | 备注 |
|---|---|---|---|---|
| `SCENARIO_COG_1` | 张亮注意/记忆困难程度 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `SCENARIO_COG_3` | 刘军注意/记忆困难程度 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `SCENARIO_COG_4` | 李伟注意/记忆困难程度 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `SCENARIO_MOOD_1` | 唐静悲伤/消沉/抑郁程度 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `SCENARIO_MOOD_2` | 李峰悲伤/消沉/抑郁程度 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |
| `SCENARIO_MOOD_3` | 郑波悲伤/消沉/抑郁程度 | `t_scale_answer.answer_code` | 编码转字符串（如 "1"） |  |


## 4. 待确认项

以下 4 项需 C 确认、1 项需组长确认。每项都给了“默认实现”，即确认前代码按此写，确认后只改 repository 一处。

### 确认项 1（C）：身高、体重是否在 `t_patient` 增列

`t_patient` 现有 27 列中没有身高、体重。二者是基线描述统计、BMI 计算、分层分析的高频变量。

- **建议**：增 `height_cm REAL`、`weight_kg REAL` 两列。
- **理由**：放答案表后，每次统计都要 `JOIN t_scale_answer` 两次并过滤 `item_code`，SQL 复杂度与出错概率都上升；而这两项在临床上就是基线一次性测量值。
- **默认实现**：按答案表写（本表第 3.2 节已按此标注）。C 若同意加列，`SqlGeneralInfoRepository` 改两行即可，页面零改动。

### 确认项 2（C）：知情同意的 2 个签名与主试签署日期

`t_patient` 只有 `consent_signed`、`consent_date`，缺 3 个落点。

- **建议**：不加列。受访者日期写 `consent_date`，两个签名与主试日期写 `CONSENT` 记录的 `answer_text`。
- **理由**：签名是长文本，塞进患者主表会让主表变宽且绝大多数查询用不到；而合规留痕本来就该按记录存。
- **默认实现**：按本节方案执行。

### 确认项 3（C）：`t_patient.occupation` 的类型口径

列是 `TEXT`，字典里 A7 职业是 `INTEGER`（1 干部 / 2 工人 / 3 农民 / 4 个体商业 / 5 原表缺项）。

- **建议**：`occupation` 存**编码字符串**（`"1"`–`"4"`），标签由 `t_code_dict` 翻译，与 `gender`、`marital_status` 的做法一致。
- **理由**：若存自由文本（“退休”“教师”），职业分布统计无法聚合，且同一职业会出现多种写法。
- **默认实现**：存编码字符串。

### 确认项 4（C）：基线 `t_visit` 的创建时机

页面提交时需要同时写 `t_patient`、`t_visit`、`t_scale_record`、`t_scale_answer` 四张表，而 `t_visit` 的 `visit_seq`、`visit_type`、`visit_date` 均为 `NOT NULL`。

- **问题**：建档时立即建基线 `t_visit`（即使还没录任何量表），还是首次提交量表时才建？
- **建议**：建档即建（`visit_seq=1`、`visit_type=1`、`visit_date=GENERAL_START_DATE`），这样“新增患者”与“开始基线评估”是同一个动作，不会出现有患者无随访的悬挂数据。
- **默认实现**：`saveDraft()` 首次调用时按“建档即建基线随访”处理；`hospital_id` 由 A 的会话上下文注入，页面不采集（见风险 R-3）。

### 确认项 5（组长）：一般资料是否每个随访点都重录

- **建议**：只在基线建一条 `GENERAL` 记录；随访若复测身高体重，另建 `GENERAL` 记录并挂当次 `visit_id`，约定**每次随访至多一条**。
- **理由**：`t_scale_record` 没有 `(visit_id, scale_code)` 唯一约束，技术上可存多条，需要靠约定约束，否则统计时会重复计数。

## 5. 风险与本表使用约束

| 编号 | 风险 | 处理 |
|---|---|---|
| R-1 | `GENERAL_A2_AGE` 若入库，会与 `birth_date` 长期不一致（生日一过就差 1 岁） | 一律实时计算；导出时按就诊日期算年龄 |
| R-2 | `t_patient.id_card` 是跨院合并匹配键，建档后被修改会导致同一患者合并失败 | 首次提交后置为只读；确需更正走“合并患者”流程，不直改 |
| R-3 | `t_patient.hospital_id`、`t_visit.hospital_id` 均 `NOT NULL`，但页面不采集 | 由 A 的登录/配置上下文注入；repository 构造时必须拿到，缺失即报错而非默认 1 |
| R-4 | 多选答案若把 `9 (NA)` 与其他选项一起存（如 `"2,9"`），统计会重复计数 | 页面已做互斥；repository 入库前再校验一次：含 9 则只保留 9 |
| R-5 | 隐藏的条件子项若残留答案，会被当成有效数据 | 页面 `dropHiddenConditionalAnswers()` 已清空；repository 再按 `t_item_def.condition_expr` 兜底过滤 |

## 6. 与后续实现的衔接

`SqlGeneralInfoRepository` 的单事务写入顺序（依据本表推导）：

```
BEGIN
  1. t_patient      upsert（patientId<=0 时 INSERT … RETURNING patient_id）
  2. t_visit        基线随访（visit_seq=1, visit_type=1, visit_date=GENERAL_START_DATE）
  3. t_scale_record scale_code='CONSENT'，写 started_at / submitted_at / status
  4. t_scale_record scale_code='GENERAL'，status=0 草稿 / 1 提交
  5. t_scale_answer 逐条 upsert（CONSENT 记录 3 行 + GENERAL 记录 8 行）
COMMIT
```

- `t_patient` 的 18 个列值、`t_visit` 的 1 个列值（`visit_date`）来自页面 `toFieldMap()` 中对应落点的键；`visit_seq=1`、`visit_type=1`、`hospital_id` 由上下文给定，不来自页面；
- 其余键原样写入 `t_scale_answer`，落哪一列由第 1 节的列选择规则决定；
- `GENERAL_A2_AGE` 在写入前丢弃（规则 R4）。

## 7. 本表自身的校验方式

四项核对，均在仓库根目录执行；任一项有输出或不符即说明本表与源文件脱节。

**① 字段数量一致**：第 3 节的行数应等于字段字典第 1 节的字段数 199。

两个文件都必须**按节截取**再计数：字典第 3 节“字段编码表”的模块列也有 `HAMD`、`HAMA`、`GDS` 三行，映射表 2.1 节则重复了 19 个患者级编码，不截取会重复计数。

```bash
awk '/^## 1. 临床字段数据字典/,/^## 2. 条件跳转表/' docs/system-design/D-临床字段设计.md | grep -c '^| [A-Z]'
# 期望 199
awk '/^## 3./,/^## 4./' docs/system-design/D-临床字段映射表.md | grep -c '^| `[A-Z]'
# 期望 199
```

**② 编码集合完全一致**（不只是数量相同，编码也要一一对应）：

```bash
python - <<'EOF'
import io, re

def codes(path, start, end):
    text = io.open(path, encoding='utf-8').read()
    text = text[text.index(start):text.index(end)]
    return {m.group(1) for m in re.finditer(r'^[|] `?([A-Z][A-Z0-9_]*)`? [|]', text, re.M)}

a = codes('docs/system-design/D-临床字段设计.md', '## 1. 临床字段数据字典', '## 2. 条件跳转表')
b = codes('docs/system-design/D-临床字段映射表.md', '## 3.', '## 4.')
print('字典 %d 项，映射表 %d 项' % (len(a), len(b)))
print('仅字典有:', sorted(a - b))
print('仅映射表有:', sorted(b - a))
print('一致' if a == b else '不一致')
EOF
```

期望输出：`字典 199 项，映射表 199 项`、两个空列表、`一致`。

**③ 列名真实存在**：本表出现的每个 `t_patient.*` / `t_visit.*` 列名，都必须能在 C 的 schema 里找到。

```bash
SCHEMA=$(git show origin/C:docs/database/phase3-implementation/01_第三阶段_schema.sql)
for c in $(grep -oE 't_(patient|visit)[.][a-z0-9_]*' docs/system-design/D-临床字段映射表.md | cut -d. -f2 | sort -u); do
  echo "$SCHEMA" | grep -qw "$c" || echo "列不存在: $c"
done
# 无输出即通过
```

**④ 与页面输出对齐**：交付物 1 的 `GeneralInfoData::toFieldMap()` 输出的每个编码，都应能在第 3.1、3.2 节查到。

```bash
for c in $(grep -oE '"(GENERAL|CONSENT)_[A-Z0-9_]*"' src/scales/clinical/generalinfo/GeneralInfoData.cpp | tr -d '"' | sort -u); do
  grep -q "$c" docs/system-design/D-临床字段映射表.md || echo "未覆盖: $c"
done
# 无输出即通过（GENERAL_A2_AGE 也应命中：它在 3.2 节标注为“不落库”）
```

---

**变更记录**

| 日期 | 版本 | 说明 |
|---|---|---|
| 2026-12-02 | v1.0 | 首版：197 个字段编码全量映射；提出 5 项待确认 |
| 2026-12-02 | v1.1 | 手机号口径统一为“11 位大陆手机号、只收手机号”，去掉“保留前导零” |
| 2026-12-09 | v1.2 | 同步字段设计 8 项口径定稿：GDS 正反向题方向（示例更正）、SCD-Q9/HAMD 总分口径 |
