# 第二阶段交付物 · 数据库总体设计与 ER 图（C：数据库负责人）

> 阶段：第二阶段（总体设计、原型和数据字典，11 月 25 日）
> 本人分工：数据库负责人（C）
> 本阶段交付：**ER 图、数据库表结构、数据字典模板**（数据字典详见 `03_第二阶段_数据字典.md`）
> 数据库选型：SQLite（本地离线），访问层采用 Qt `QSqlDatabase`

---

## 1. 设计目标与原则

1. **离线优先**：库文件即本地 SQLite，所有表结构保证断网可读写；联网后按 UUID 合并。
2. **量表可扩展**：不按每份量表建一张专用表，采用“量表定义 + 条目定义 + 作答记录 + 答案明细”的通用长表结构，新增量表只需登记字典与条目，不改表结构。
3. **作答与得分分离**：原始作答必须留存；总分/分项分作为冗余结果保存，可由原始作答重算。
4. **可追溯、可合并**：每张业务表带 UUID、来源医院、时间戳、版本号、同步状态。
5. **编码字典化**：界面选项中文文案不落库，库内只存编码，标签由字典翻译，避免多医院文案不一致导致合并错乱。
6. **一期边界**：表结构预留量表与合并字段，但第三阶段先实现医院/患者/随访基础表，量表表按第四阶段启用（见第 6 节落地节奏）。

---

## 2. 实体关系（ER 图）

### 2.1 概念 ER 图（Mermaid）

```mermaid
erDiagram
    HOSPITAL ||--o{ PATIENT : "拥有"
    HOSPITAL ||--o{ VISIT : "归属"
    PATIENT ||--o{ VISIT : "多次随访"
    VISIT ||--o{ SCALE_RECORD : "包含多份量表"
    SCALE_DEF ||--o{ ITEM_DEF : "包含条目"
    SCALE_DEF ||--o{ SCALE_RECORD : "被填写"
    SCALE_RECORD ||--o{ SCALE_ANSWER : "逐条作答"
    ITEM_DEF ||--o{ SCALE_ANSWER : "对应题目"

    HOSPITAL {
        INTEGER hospital_id PK
        TEXT hospital_uuid UK
        TEXT hospital_code UK
        TEXT hospital_name
        TEXT address
        TEXT contact_person
        TEXT contact_phone
        TEXT created_at
        TEXT updated_at
        INTEGER sync_status
        INTEGER row_version
    }

    PATIENT {
        INTEGER patient_id PK
        TEXT patient_uuid UK
        INTEGER hospital_id FK
        TEXT patient_no
        TEXT name
        TEXT id_card
        INTEGER gender
        TEXT birth_date
        INTEGER education_years
        TEXT occupation
        INTEGER occupation_type
        INTEGER marital_status
        TEXT phone1
        TEXT phone2
        TEXT wechat
        TEXT address
        INTEGER case_source
        INTEGER consent_signed
        TEXT consent_date
        TEXT researcher_name
        TEXT diagnosis
        TEXT remark
        INTEGER is_deleted
        TEXT created_at
        TEXT updated_at
        INTEGER sync_status
        INTEGER row_version
    }

    VISIT {
        INTEGER visit_id PK
        TEXT visit_uuid UK
        INTEGER patient_id FK
        INTEGER hospital_id FK
        INTEGER visit_seq
        INTEGER visit_type
        TEXT visit_date
        TEXT researcher_name
        INTEGER informant_present
        INTEGER informant_relation
        TEXT planned_next_visit
        TEXT diagnosis
        INTEGER status
        TEXT remark
        TEXT created_at
        TEXT updated_at
        INTEGER sync_status
        INTEGER row_version
    }

    SCALE_DEF {
        TEXT scale_code PK
        TEXT scale_name
        TEXT category
        INTEGER respondent_type
        TEXT description
        TEXT score_type
        REAL full_score
        TEXT version
        INTEGER sort_order
        INTEGER enabled
    }

    ITEM_DEF {
        INTEGER item_id PK
        TEXT scale_code FK
        TEXT item_code UK
        TEXT item_no
        TEXT item_name
        TEXT item_type
        TEXT options_json
        TEXT parent_item_code
        TEXT condition_expr
        INTEGER score_direction
        INTEGER sort_order
        TEXT remark
    }

    SCALE_RECORD {
        INTEGER record_id PK
        TEXT record_uuid UK
        INTEGER visit_id FK
        TEXT scale_code FK
        INTEGER respondent_role
        INTEGER informant_relation
        INTEGER status
        TEXT started_at
        TEXT submitted_at
        REAL total_score
        TEXT score_detail_json
        TEXT scale_version
        TEXT device_id
        TEXT remark
        TEXT created_at
        TEXT updated_at
        INTEGER sync_status
        INTEGER row_version
    }

    SCALE_ANSWER {
        INTEGER answer_id PK
        INTEGER record_id FK
        TEXT item_code FK
        TEXT answer_code
        REAL answer_num
        TEXT answer_text
        REAL answer_score
        TEXT option_extra_json
        TEXT updated_at
    }
```

### 2.2 关系说明
- **医院 1 — N 患者**：患者归属一家建档医院；合并库中通过 `hospital_id` 追溯来源。
- **患者 1 — N 随访**：同一患者可多次到院测评（基线 + 多次随访），`visit_seq` 区分次序。
- **随访 1 — N 量表记录**：一次随访完成多份量表；同一份量表在不同随访中各有独立记录。
- **量表定义 1 — N 条目定义**：字典侧登记每份量表的题目结构。
- **量表记录 1 — N 答案明细**：一份量表记录展开为逐题答案；答案通过 `item_code` 关联条目定义。

### 2.3 文字版基数与约束
| 关系 | 基数 | 约束要点 |
| --- | --- | --- |
| 医院—患者 | 1:N | `patient.hospital_id` 非空 |
| 患者—随访 | 1:N | `visit.patient_id` 非空 |
| 随访—量表记录 | 1:N | `record.visit_id` 非空；同一随访同一量表可按复测次数区分 |
| 量表—条目 | 1:N | `item_def.scale_code` 外键关联 |
| 记录—答案 | 1:N | `answer.record_id` 非空；`(record_id, item_code)` 唯一 |

---

## 3. 表结构总览

### 3.1 基础业务表（第三阶段实现）

| 表名 | 中文名称 | 阶段 | 说明 |
| --- | --- | --- | --- |
| `t_hospital` | 医院表 | 三阶段 | 机构信息、来源标识 |
| `t_patient` | 患者表 | 三阶段 | 身份与一般资料、知情同意状态 |
| `t_visit` | 随访（就诊）表 | 三阶段 | 一次到院测评批次 |
| `t_sync_meta` | 同步合并元数据表 | 三阶段预留 | 记录各实体上传/合并状态与版本 |

### 3.2 量表字典与作答表（第二阶段设计，第四阶段启用）

| 表名 | 中文名称 | 说明 |
| --- | --- | --- |
| `t_scale_def` | 量表定义表 | 量表编码、名称、分类、填写角色、计分方式、满分 |
| `t_item_def` | 条目定义表 | 题目编码、题型、选项 JSON、条件跳转、计分方向 |
| `t_scale_record` | 量表作答记录表 | 整份量表的状态、总分、分项分明细、填写人与时间 |
| `t_scale_answer` | 答案明细表 | 逐题作答值、编码、数值、文本、得分、附加信息 |
| `t_code_dict` | 通用编码字典表 | 性别、婚姻、亲属关系、状态等可复用选项 |

> 字段级定义、取值范围、是否必填见 `03_第二阶段_数据字典.md`。

---

## 4. 关键结构设计决策

### 4.1 为什么量表用“长表（EAV）”而不是每份量表建宽表
- 本项目量表 20 余份，题型混杂（单选、多选、数值、文本、计时、网格、乘积项），若每份量表建一张宽表，列数量庞大且新增量表就要改表。
- 采用通用结构：`t_item_def` 存题目骨架，`t_scale_answer` 按题存值，新增量表只插字典数据。
- 代价：答案按编码读取，需要字典翻译；因此必须保证条目编码稳定、不随界面改版变动。

### 4.2 答案明细的多值承载
`t_scale_answer` 一行存一道题的作答，用四个字段分类型承载：

| 字段 | 承载内容 | 适用题型 |
| --- | --- | --- |
| `answer_code` | 选项编码；多选用逗号分隔编码串 | 单选、多选、是/否、NA |
| `answer_num` | 数值结果 | 数字、年限、血压、计时秒数、条目得分 |
| `answer_text` | 原始文本 | 主诉、现病史、自由回忆词语、事件描述 |
| `option_extra_json` | 结构化附加信息 | NPI 频率/严重度/痛苦度；AVLT 各试次；提示次数；网格位置 |

> 同一题的主答案只落在最匹配的一个主字段，附加细节放 JSON，避免一行多义。

### 4.3 得分：原始作答与结果分离
- 条目得分存 `answer_score`；整份量表总分存 `t_scale_record.total_score`；分项分（CDR 六域、PSQI 七成分等）存 `score_detail_json`。
- 原始作答不删除，保证总分可重算、可核对；一期即使不做自动判级，分数也先落库。

### 4.4 条件跳转的落库方式
- 父条目编码记在 `parent_item_code`，触发规则记在 `condition_expr`（如 `parent=1`）。
- 子条目仅在条件满足时要求作答；未触发时答案行可以不存在，不强制填默认值，避免把“不适用”误存成“否”。

### 4.5 多选与 NA
- 多选编码串例如 `1,2,6`；字典中保留独立 `NA` 编码（如 9），不与普通选项混排。
- FAQ/Ecog/既往史中的“不适用/未查”必须用 NA 编码落库，统计时可单独剔除。

### 4.6 跨设备主键与合并
- 本地自增 `INTEGER` 主键只用于本机关联；对外合并一律使用 `*_uuid`（全局唯一）。
- 每张表带 `row_version`（版本号）、`updated_at`（最后修改时间）、`sync_status`，合并时据此判断新旧与去向。

### 4.7 时间与日期存储
- 日期存 `YYYY-MM-DD`，时间戳存 `YYYY-MM-DD HH:MM:SS`，统一文本格式，避免 SQLite 日期函数方言问题与跨时区歧义。

### 4.8 软删除
- 患者等主表用 `is_deleted` 标记删除，不物理删行；量表作答记录不提供删除，只允许状态回退为草稿。

---

## 5. 主要索引设计

| 表 | 索引 | 用途 |
| --- | --- | --- |
| `t_patient` | `idx_patient_hospital (hospital_id)` | 按医院列患者 |
| `t_patient` | `idx_patient_idcard (id_card)` | 合并匹配、证件号查找 |
| `t_patient` | `idx_patient_name (name)` | 姓名模糊查询 |
| `t_visit` | `idx_visit_patient (patient_id)` | 查某患者全部随访 |
| `t_visit` | `idx_visit_date (visit_date)` | 按时间统计 |
| `t_scale_record` | `idx_record_visit (visit_id)` | 某次随访量表清单 |
| `t_scale_record` | `idx_record_scale (scale_code)` | 按量表查询/统计 |
| `t_scale_record` | `idx_record_status (status)` | 草稿/已提交筛选 |
| `t_scale_answer` | `idx_answer_record (record_id)` | 回放整份答案 |
| `t_scale_answer` | `uk_answer_item (record_id, item_code)` | 一题一行，防重复 |

---

## 6. 与开发阶段对齐的落地节奏

| 阶段 | 数据库侧交付 | 对应表 |
| --- | --- | --- |
| 三阶段（12/2） | SQLite 连接、库初始化、医院/患者/随访 CRUD | `t_hospital`、`t_patient`、`t_visit`、`t_sync_meta` |
| 四阶段（12/9） | 量表答案保存、加载、草稿/提交状态 | `t_scale_def`、`t_item_def`、`t_scale_record`、`t_scale_answer` |
| 五阶段（12/16） | 分项分、总分、完成状态、量表版本 | 复用作答表，扩展 `score_detail_json` 与版本字段 |
| 六阶段（12/23） | 多条件查询、统计、导入导出、备份恢复、多医院合并 | 全表 + 合并元数据 |
| 七阶段（12/30） | 稳定性、导出/导入/合并/备份恢复测试，最终数据字典 | 全表 |

---

## 7. 待与其他成员确认的接口约定
- **与 A（组长/框架）**：库文件路径、设备标识、当前登录研究者信息由框架传入；数据库类只负责存取。
- **与 B（界面）**：题型枚举、选项编码、条件显隐规则以 `t_item_def` 为准；界面不自行定义取值中文。
- **与 D/E（量表负责人）**：量表编码、条目编码、计分方向、NA 定义由量表侧确认后登记进字典；数据库负责结构与落库，不负责医学评分规则正确性。
