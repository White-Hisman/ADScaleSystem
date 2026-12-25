# D 第六阶段映射核对记录

2026-12-25 · `v0.6.0-phase6-rc1`（`de7fd86`） · AD 量表统一结果数据库 v1.0.0

**结论**　D 负责 9 个公共量表编码，260 个不同的 `(scale_code, field_code)`，其中 21 个核心字段。本轮实际样例全部覆盖，未发现 D 的映射空项、重复公共路径或用途、类型不一致。沿用已有公共字典和映射表。

## 逐表覆盖

| scale_code | 内部页面 | 字段数 | core=1 | 样例答卷 | 明细数 |
| --- | --- | ---: | ---: | ---: | ---: |
| baseline_profile | GENERAL、PAST_HISTORY、PERSONAL_HISTORY | 94 | 2 | 1 | 94 |
| present_illness | PRESENT_ILLNESS | 3 | 3 | 1 | 3 |
| structured_interview | STRUCTURED_INTERVIEW | 56 | 2 | 2 | 96 |
| exam_diagnosis | EXAM_DIAGNOSIS | 27 | 3 | 1 | 27 |
| scd_q9 | SCD_Q9 | 10 | 2 | 3 | 30 |
| hamd17 | HAMD | 18 | 2 | 2 | 36 |
| hama14 | HAMA | 15 | 2 | 1 | 15 |
| gds15 | GDS | 31 | 3 | 1 | 31 |
| scenario | SCENARIO | 6 | 2 | 1 | 6 |
| **合计** | **11 页** | **260** | **21** | **13** | **338** |

字段数按不同公共路径统计。结构性访谈两份答卷分别有 55 行和 41 行，因知情者分支互斥而共同覆盖 56 个字段。核心标记直接取字典，条件显示和提交校验另按表单规则执行。

## 比对方式与取值

1. 对照发布包和仓库 `resources/dict/fields.csv` 的完整解析结果。再按公共量表和字段编码核对 `resources/dict/field_mapping.csv` 的标题、中文标签、核心标记、用途、类型、内部编码和名称完整性。D 的 260 行均为单实例，实际 `occurrence_key` 均为 `default`。
2. [临床字段核对表](D_第六阶段_临床字段核对表.csv) 每行保留出处、选项、分级、范围、单位、互斥项及内部映射。空的字典列表示原字典未指定。最后三列来自独立读库，记录该字段出现次数、状态集合及验证结果。通过表示本轮样例与字典一致，未穷举每个可能取值。
3. 逐条对照正式明细与字典的用途、类型和实例键。解析 `value` 的 JSON，检查单选编码、多选互斥、数值上下限和小数位、日期格式及缺失状态。核对表不包含患者身份信息或原始自由文本。

| 核对维度 | 260 行分布 |
| --- | --- |
| 用途 | `response` 182，`rating` 32，`clinical` 26，`derived` 18，`diagnosis` 1，`follow_up` 1 |
| 类型 | `choice` 159，`number` 83，`text` 14，`date` 3，`choices` 1 |

## 容易误读的映射

| 项目 | 实测与处理 |
| --- | --- |
| 两组血压 | `PAST_B2_2_MAX_BP` 同时对应 `b2_2.systolic` 和 `b2_2.diastolic`，`PAST_B2_4_USUAL_BP` 对应 `b2_4` 下同名两项。页面输入 `120/80`，正式库各存数值 120、80，单位 mmHg。公共字段唯一，内部编码允许在此一对多 |
| 量表总分 | SCD-Q9 的 `total` 保留一位小数精度。HAMD 总分用途为 `derived`，HAMA 总分用途为 `rating`。统计时用量表编码和 `total` 联合定位 |
| GDS-15 | `q1` 至 `q15` 保留“是”码 `"1"`、“否”码 `"0"`。第 1、5、7、11、13 题答否计 1，其余答是计 1。逐题核对 `q1_score` 至 `q15_score`，全答是的样例合计 10 |
| 缺失与互斥 | `g1` 的“未查”写 `not_checked` 和选项码 `"3"`。月份题无预设码，明确缺失保留 `na` 或 `blank`。两类缺失的值均为 SQL NULL。`a9_2` 的互斥选项 `["6"]` 是有效作答 |
| 原样保留 | `patient_language.months`、`cognitive_1.severity` 等路径保留点号。`score_01` 保留前导零。HAMD 两份独立评定用不同答卷标识，字段实例键仍为 `default` |

## 与 E 的交集复核

本轮读取 `origin/E@2dc4ecf` 中的 `resources/dict/field_mapping.csv`，按公共键与基线比对。E 分支 943 行的内部编码和名称均已填写，D 的 260 行全列一致，含 `gds15` 的 31 行。基线自身仍有 675 行 E 侧待实现标记，合并请以实际文件为准。此次未将 E 分支整合进 D，也未替 E 验收其 683 行的业务取值。

复现步骤见[临床模块测试报告](D_第六阶段_临床模块测试报告.md)。
