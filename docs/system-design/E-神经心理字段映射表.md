# E-神经心理字段映射表

> 阶段：第六阶段联调前整改（E-02、E-03）  
> 负责：E  
> 生成日期：2026-12-24  
> 公共字典：`resources/dict/fields.csv`（26 个 `scale_code` / 943 个字段）  
> 映射总表：`resources/dict/field_mapping.csv`（E 侧 17 个 `scale_code` / 683 行）

## 1. 核对口径

- E 侧负责 17 个公共 `scale_code`：`mmse`、`mocab`、`cdr`、`adas_cog`、`handedness`、`logical_memory`、`stt`、`avlt`、`vft`、`bnt`、`mes`、`faq`、`npi`、`ecog`、`psqi`、`rbdsq`、`ess`。
- 按当前 `fields.csv` 逐行分组统计：**E 侧共 683 行**（全字典 943 行 = D 侧 260 行 + E 侧 683 行）。A 已于 2026-12-24 书面确认 **D 260 / E 683**，并更正原 304/639 的误记。
- `field_code` 原样保留点号、方括号、斜杠与大小写；不新增、不改名、不合并任何公共字段。
- **内部编码口径**：E-02 新增的通用字典驱动适配层（`NeuropsychAnswerAdapter` + `NeuropsychScalePage`）直接以公共 `field_code` 作为本地语义键（`FieldAnswer::fieldCode`），因此 `internal_code = field_code`、`internal_label = field_label`；不再另造一套别名，避免界面键与公共路径漂移。ESS 专用 `EssAnswerAdapter` 保留既有 `ess_q1_sitting_read` … `ess_q8_car_stopped` 内码，见第 4 节。
- `occurrence_key`：E 侧所有统一明细行均为 `default`。字段路径中的 `[w01]`、`[immediate_1]`、`[n1]`、`[item_01]`、`[seconds_01_15]` 等方括号实例序号**属于 `field_code` 本身**（与《统一接入实施指南》2.5 的 VFT 示例一致），不再另写数字 `occurrence_key`。`field_mapping.csv` 的 `occurrence_rule` 列只是 C 的生成提示，不作为写入值。
- 答案状态与取值：沿用 B 的 13 种公共 `answer_state`；有效 0 分 / 选项 `"0"` 写 `answered`；未采集不生成明细行；明确缺失写 `value=NULL`；NA 等自带缺失态同时写 `option_code`。
- 评分：只对数据字典与 E 侧数据字典都明确写出的规则做自动汇总——MMSE 的 30 个 `score_01..score_30` 全部有效（0/1）时，`total` = 得分和（满分 30）。其余 `derived` / `rating` 字段（CDR 分级与 CDR-SB、ADAS-Cog 总分、PSQI 各分项等）在现有字典中没有可逐项复核的公式，由评定者按公共字段录入，适配层只做类型/范围/小数位校验，不擅自计算或修改量表含义。
- STT 练习耗时 `a_practice_elapsed`、`b_practice_elapsed` 按统一接入指南 2.6 仅本地记录，不写统一结果表；STT 正式耗时 `a_test_elapsed`、`b_test_elapsed` 为 core 字段。MoCA-B 单题计时（H15-03、H15-07）不在 `fields.csv`，不属于统一结果表字段，不能自行加入公共明细。

## 2. 量表汇总

| scale_code | 量表 | 字段数 | core=1 数 | core 字段 |
| --- | --- | ---: | ---: | --- |
| `mmse` | 简明精神状态检查（MMSE） | 31 | 2 | `score_01`、`total` |
| `mocab` | 蒙特利尔认知评估量表基础量表中文版（MoCA-B） | 33 | 2 | `executive_score`、`total_score` |
| `cdr` | 临床痴呆评定量表（CDR） | 124 | 4 | `im_1`、`memory_level`、`global_cdr`、`cdr_sb` |
| `adas_cog` | 阿尔茨海默病评价量表—认知分表（ADAS-Cog）（第 1 套） | 156 | 3 | `q1_r1[w01].recalled`、`q1_score`、`total_score` |
| `handedness` | 爱丁堡利手量表 | 11 | 2 | `movements[write].hand`、`laterality_index` |
| `logical_memory` | 逻辑记忆测试 | 8 | 4 | `immediate_story`、`delayed_story`、`immediate_story_score`、`delayed_result` |
| `stt` | 形状连线测验 | 4 | 2 | `a_test_elapsed`、`b_test_elapsed` |
| `avlt` | 听觉词汇学习测验（AVLT） | 41 | 3 | `learning[n1].hits`、`n1_correct`、`paper_total` |
| `vft` | 动物词语流畅性 | 5 | 5 | `animals[seconds_01_15].words`、`animals[seconds_16_30].words`、`animals[seconds_31_45].words`、`animals[seconds_46_60].words`、`correct_count` |
| `bnt` | 波士顿命名测试（BNT） | 91 | 2 | `cards[item_01].spontaneous`、`total` |
| `mes` | 记忆与执行功能量表（MES） | 28 | 3 | `learning[n1].points`、`n1_score`、`total_score` |
| `faq` | 功能活动问卷（FAQ） | 14 | 2 | `q1`、`total` |
| `npi` | 神经精神量表（NPI） | 64 | 3 | `symptoms[q1].present`、`symptom_total`、`distress_total` |
| `ecog` | 日常认知量表 | 16 | 2 | `q1`、`item_sum` |
| `psqi` | 匹茨堡睡眠质量指数量表（PSQI） | 34 | 3 | `q1`、`q2`、`total_score` |
| `rbdsq` | 快速眼动睡眠期行为障碍量表（RBDSQ） | 15 | 2 | `q1`、`total_score` |
| `ess` | 爱泼沃斯嗜睡量表 | 8 | 1 | `situations[q1].response` |
| **合计** | 17 个量表 | **683** | **45** | 全字典 core=1 共 66 个，D 侧 21 个、E 侧 45 个 |

## 3. 特殊字段与缺失选项

### 3.1 选项自带缺失状态（写 `answer_state` + `option_code`，`value` 为 SQL NULL）

| scale_code | 字段 | 选项码 | answer_state |
| --- | --- | --- | --- |
| `cdr` | `io_1` | `9` | `unknown` |
| `cdr` | `io_2` | `9` | `unknown` |
| `cdr` | `io_3` | `9` | `unknown` |
| `cdr` | `io_4` | `9` | `unknown` |
| `cdr` | `io_5` | `9` | `unknown` |
| `cdr` | `io_6` | `9` | `unknown` |
| `cdr` | `io_7` | `9` | `unknown` |
| `cdr` | `io_8` | `9` | `unknown` |
| `cdr` | `ij_5` | `9` | `unknown` |
| `cdr` | `ij_6` | `9` | `unknown` |
| `cdr` | `ic_1` | `9` | `not_applicable` |
| `cdr` | `ic_2` | `9` | `unknown` |
| `cdr` | `ic_3` | `9` | `unknown` |
| `cdr` | `ic_8` | `9` | `unknown` |
| `cdr` | `ic_9` | `9` | `unknown` |
| `faq` | `q1` | `NA` | `na` |
| `faq` | `q2` | `NA` | `na` |
| `faq` | `q3` | `NA` | `na` |
| `faq` | `q4` | `NA` | `na` |
| `faq` | `q5` | `NA` | `na` |
| `faq` | `q6` | `NA` | `na` |
| `faq` | `q7` | `NA` | `na` |
| `faq` | `q8` | `NA` | `na` |
| `faq` | `q9` | `NA` | `na` |
| `faq` | `q10` | `NA` | `na` |
| `ecog` | `q1` | `NA` | `na` |
| `ecog` | `q2` | `NA` | `na` |
| `ecog` | `q3` | `NA` | `na` |
| `ecog` | `q4` | `NA` | `na` |
| `ecog` | `q5` | `NA` | `na` |
| `ecog` | `q6` | `NA` | `na` |
| `ecog` | `q7` | `NA` | `na` |
| `ecog` | `q8` | `NA` | `na` |
| `ecog` | `q9` | `NA` | `na` |
| `ecog` | `q10` | `NA` | `na` |
| `ecog` | `q11` | `NA` | `na` |
| `ecog` | `q12` | `NA` | `na` |

说明：上述字段的 `value=NULL`、`option_code=选项码`；例如 `ecog.q1` 选 NA 写 `('na', NULL, 'NA')`。

### 3.2 仅本地、不写统一结果表的 E 字段

| scale_code | field_code | 标签 | 理由 |
| --- | --- | --- | --- |
| `stt` | `a_practice_elapsed` | A 练习耗时 | 统一接入指南 2.6：STT 练习耗时仅本地，选择不写 |
| `stt` | `b_practice_elapsed` | B 练习耗时 | 统一接入指南 2.6：STT 练习耗时仅本地，选择不写 |

### 3.3 计时字段

| scale_code | field_code | 标签 | 类型 | core |
| --- | --- | --- | --- | ---: |
| `mocab` | `timing.started_at` | 施测时间 / 开始时间 | `time` | 0 |
| `mocab` | `timing.ended_at` | 施测时间 / 结束时间 | `time` | 0 |
| `mocab` | `timing.elapsed` | 施测时间 / 总用时 | `duration` | 0 |
| `stt` | `a_practice_elapsed` | A 练习耗时 | `duration` | 0 |
| `stt` | `a_test_elapsed` | A 正式耗时 | `duration` | 1 |
| `stt` | `b_practice_elapsed` | B 练习耗时 | `duration` | 0 |
| `stt` | `b_test_elapsed` | B 正式耗时 | `duration` | 1 |
| `psqi` | `q1` | 过去 1 个月，你晚上通常几点上床睡觉？ | `time` | 1 |
| `psqi` | `q3` | 过去 1 个月，你早上通常几点起床？ | `time` | 0 |
| `psqi` | `q4` | 近 1 个月，每晚通常实际睡了几小时？不包括躺在床上没睡着的时间。 | `duration` | 0 |

### 3.4 ESS 专用适配层保留的内部编码（8 行）

| field_code | internal_code | internal_label |
| --- | --- | --- |
| `situations[q1].response` | `ess_q1_sitting_read` | 情境 1：坐着阅读书刊 |
| `situations[q2].response` | `ess_q2_watching_tv` | 情境 2：看电视 |
| `situations[q3].response` | `ess_q3_sitting_public` | 情境 3：沉闷公共场所坐着不动 |
| `situations[q4].response` | `ess_q4_car_passenger` | 情境 4：连续乘坐汽车 1 小时 |
| `situations[q5].response` | `ess_q5_lying_afternoon` | 情境 5：下午躺下休息 |
| `situations[q6].response` | `ess_q6_sitting_talking` | 情境 6：坐着与人谈话 |
| `situations[q7].response` | `ess_q7_sitting_after_lunch` | 情境 7：未饮酒午餐后安静坐着 |
| `situations[q8].response` | `ess_q8_car_stopped` | 情境 8：堵车停车几分钟 |

## 4. 字段级映射明细（683 行）

说明：`internal_label` 为 `field_mapping.csv` 的回填值；除 ESS 8 行外均等于字典 `label`。

### mmse · 简明精神状态检查（MMSE）（31 字段）

| # | field_code | 字典标签 | 类型 | 用途 | core | internal_code | internal_label |
| ---: | --- | --- | --- | --- | ---: | --- | --- |
| 1 | `score_01` | 哪一年？ | `number` | `response` | 1 | `score_01` | 哪一年？ |
| 2 | `score_02` | 什么季节？ | `number` | `response` | 0 | `score_02` | 什么季节？ |
| 3 | `score_03` | 几月份？ | `number` | `response` | 0 | `score_03` | 几月份？ |
| 4 | `score_04` | 几号？ | `number` | `response` | 0 | `score_04` | 几号？ |
| 5 | `score_05` | 星期几？ | `number` | `response` | 0 | `score_05` | 星期几？ |
| 6 | `score_06` | 什么城市？ | `number` | `response` | 0 | `score_06` | 什么城市？ |
| 7 | `score_07` | 城区？ | `number` | `response` | 0 | `score_07` | 城区？ |
| 8 | `score_08` | 街道？ | `number` | `response` | 0 | `score_08` | 街道？ |
| 9 | `score_09` | 第几层楼？ | `number` | `response` | 0 | `score_09` | 第几层楼？ |
| 10 | `score_10` | 什么地方？ | `number` | `response` | 0 | `score_10` | 什么地方？ |
| 11 | `score_11` | 学习（第一遍） · 皮球 | `number` | `response` | 0 | `score_11` | 学习（第一遍） · 皮球 |
| 12 | `score_12` | 学习（第一遍） · 国旗 | `number` | `response` | 0 | `score_12` | 学习（第一遍） · 国旗 |
| 13 | `score_13` | 学习（第一遍） · 树木 | `number` | `response` | 0 | `score_13` | 学习（第一遍） · 树木 |
| 14 | `score_14` | 连续减 7 · 第 1 次得分 | `number` | `response` | 0 | `score_14` | 连续减 7 · 第 1 次得分 |
| 15 | `score_15` | 连续减 7 · 第 2 次得分 | `number` | `response` | 0 | `score_15` | 连续减 7 · 第 2 次得分 |
| 16 | `score_16` | 连续减 7 · 第 3 次得分 | `number` | `response` | 0 | `score_16` | 连续减 7 · 第 3 次得分 |
| 17 | `score_17` | 连续减 7 · 第 4 次得分 | `number` | `response` | 0 | `score_17` | 连续减 7 · 第 4 次得分 |
| 18 | `score_18` | 连续减 7 · 第 5 次得分 | `number` | `response` | 0 | `score_18` | 连续减 7 · 第 5 次得分 |
| 19 | `score_19` | 延迟回忆 · 皮球 | `number` | `response` | 0 | `score_19` | 延迟回忆 · 皮球 |
| 20 | `score_20` | 延迟回忆 · 国旗 | `number` | `response` | 0 | `score_20` | 延迟回忆 · 国旗 |
| 21 | `score_21` | 延迟回忆 · 树木 | `number` | `response` | 0 | `score_21` | 延迟回忆 · 树木 |
| 22 | `score_22` | （检查者出示手表）这叫什么？ | `number` | `response` | 0 | `score_22` | （检查者出示手表）这叫什么？ |
| 23 | `score_23` | （检查者出示铅笔）这叫什么？ | `number` | `response` | 0 | `score_23` | （检查者出示铅笔）这叫什么？ |
| 24 | `score_24` | 我说一句话，我说完以后您重复一遍，好吗？“大家齐心协力拉紧绳” | `number` | `response` | 0 | `score_24` | 我说一句话，我说完以后您重复一遍，好吗？“大家齐心协力拉紧绳” |
| 25 | `score_25` | 请您念一念这句话，并按这句话的意思去做。 | `number` | `response` | 0 | `score_25` | 请您念一念这句话，并按这句话的意思去做。 |
| 26 | `score_26` | 右手拿纸 | `number` | `response` | 0 | `score_26` | 右手拿纸 |
| 27 | `score_27` | 双手对折 | `number` | `response` | 0 | `score_27` | 双手对折 |
| 28 | `score_28` | 放到左腿上 | `number` | `response` | 0 | `score_28` | 放到左腿上 |
| 29 | `score_29` | （指着纸上空白处）请您写一个完整的句子，要表达一定意义 | `number` | `response` | 0 | `score_29` | （指着纸上空白处）请您写一个完整的句子，要表达一定意义 |
| 30 | `score_30` | （出示临摹图）请您照着这个样子把它画下来 | `number` | `response` | 0 | `score_30` | （出示临摹图）请您照着这个样子把它画下来 |
| 31 | `total` | 总分 | `number` | `derived` | 1 | `total` | 总分 |

### mocab · 蒙特利尔认知评估量表基础量表中文版（MoCA-B）（33 字段）

| # | field_code | 字典标签 | 类型 | 用途 | core | internal_code | internal_label |
| ---: | --- | --- | --- | --- | ---: | --- | --- |
| 1 | `timing.started_at` | 施测时间 / 开始时间 | `time` | `response` | 0 | `timing.started_at` | 施测时间 / 开始时间 |
| 2 | `timing.ended_at` | 施测时间 / 结束时间 | `time` | `response` | 0 | `timing.ended_at` | 施测时间 / 结束时间 |
| 3 | `timing.elapsed` | 施测时间 / 总用时 | `duration` | `response` | 0 | `timing.elapsed` | 施测时间 / 总用时 |
| 4 | `executive_score` | 连线 | `number` | `response` | 1 | `executive_score` | 连线 |
| 5 | `immediate[immediate_1].words` | 即刻回忆（不计分） / 第一次 / 正确词 | `choices` | `response` | 0 | `immediate[immediate_1].words` | 即刻回忆（不计分） / 第一次 / 正确词 |
| 6 | `immediate[immediate_2].words` | 即刻回忆（不计分） / 第二次 / 正确词 | `choices` | `response` | 0 | `immediate[immediate_2].words` | 即刻回忆（不计分） / 第二次 / 正确词 |
| 7 | `fruits[fruit_1].words` | 水果名称 / 1–15 秒 / 原答 | `texts` | `response` | 0 | `fruits[fruit_1].words` | 水果名称 / 1–15 秒 / 原答 |
| 8 | `fruits[fruit_2].words` | 水果名称 / 16–30 秒 / 原答 | `texts` | `response` | 0 | `fruits[fruit_2].words` | 水果名称 / 16–30 秒 / 原答 |
| 9 | `fruits[fruit_3].words` | 水果名称 / 31–45 秒 / 原答 | `texts` | `response` | 0 | `fruits[fruit_3].words` | 水果名称 / 31–45 秒 / 原答 |
| 10 | `fruits[fruit_4].words` | 水果名称 / 46–60 秒 / 原答 | `texts` | `response` | 0 | `fruits[fruit_4].words` | 水果名称 / 46–60 秒 / 原答 |
| 11 | `fruit_count` | 有效水果数 | `number` | `response` | 0 | `fruit_count` | 有效水果数 |
| 12 | `fluency_score` | 流畅性得分 | `number` | `derived` | 0 | `fluency_score` | 流畅性得分 |
| 13 | `orientation_correct` | 定向答对的项目 | `choices` | `response` | 0 | `orientation_correct` | 定向答对的项目 |
| 14 | `orientation_score` | 定向得分 | `number` | `derived` | 0 | `orientation_score` | 定向得分 |
| 15 | `payment_correct` | 正确付款方式编号 | `choices` | `response` | 0 | `payment_correct` | 正确付款方式编号 |
| 16 | `payment_errors` | 错误付款方式（如有） | `text` | `response` | 0 | `payment_errors` | 错误付款方式（如有） |
| 17 | `calculation_score` | 计算得分 | `number` | `derived` | 0 | `calculation_score` | 计算得分 |
| 18 | `abstraction_correct` | 抽象答对的组别 | `choices` | `response` | 0 | `abstraction_correct` | 抽象答对的组别 |
| 19 | `abstraction_score` | 抽象得分 | `number` | `derived` | 0 | `abstraction_score` | 抽象得分 |
| 20 | `recall.free` | 延迟回忆 / 自由回忆 | `choices` | `response` | 0 | `recall.free` | 延迟回忆 / 自由回忆 |
| 21 | `recall.category` | 延迟回忆 / 分类提示 | `choices` | `response` | 0 | `recall.category` | 延迟回忆 / 分类提示 |
| 22 | `recall.multiple` | 延迟回忆 / 多选提示 | `choices` | `response` | 0 | `recall.multiple` | 延迟回忆 / 多选提示 |
| 23 | `delayed_score` | 延迟回忆得分 | `number` | `derived` | 0 | `delayed_score` | 延迟回忆得分 |
| 24 | `visual_objects` | 正确识别的物品 | `choices` | `response` | 0 | `visual_objects` | 正确识别的物品 |
| 25 | `visual_count` | 正确识别数 | `number` | `derived` | 0 | `visual_count` | 正确识别数 |
| 26 | `visual_score` | 视知觉得分 | `number` | `derived` | 0 | `visual_score` | 视知觉得分 |
| 27 | `naming_correct` | 命名正确的动物 | `choices` | `response` | 0 | `naming_correct` | 命名正确的动物 |
| 28 | `naming_score` | 命名得分 | `number` | `derived` | 0 | `naming_score` | 命名得分 |
| 29 | `attention_white_errors` | 白底错误数 | `number` | `response` | 0 | `attention_white_errors` | 白底错误数 |
| 30 | `attention_white_score` | 白底注意得分 | `number` | `derived` | 0 | `attention_white_score` | 白底注意得分 |
| 31 | `attention_black_errors` | 黑底错误数 | `number` | `response` | 0 | `attention_black_errors` | 黑底错误数 |
| 32 | `attention_black_score` | 黑底注意得分 | `number` | `derived` | 0 | `attention_black_score` | 黑底注意得分 |
| 33 | `total_score` | MoCA-B 总分（满分 30 分） | `number` | `derived` | 1 | `total_score` | MoCA-B 总分（满分 30 分） |

### cdr · 临床痴呆评定量表（CDR）（124 字段）

| # | field_code | 字典标签 | 类型 | 用途 | core | internal_code | internal_label |
| ---: | --- | --- | --- | --- | ---: | --- | --- |
| 1 | `im_1` | 他／她有记忆或思维的问题吗？ | `choice` | `response` | 1 | `im_1` | 他／她有记忆或思维的问题吗？ |
| 2 | `im_1a` | 假如是，这个问题是经常的吗（而不是偶尔出现）？ | `choice` | `response` | 0 | `im_1a` | 假如是，这个问题是经常的吗（而不是偶尔出现）？ |
| 3 | `im_2` | 他／她能回忆起最近发生的事情吗？ | `choice` | `response` | 0 | `im_2` | 他／她能回忆起最近发生的事情吗？ |
| 4 | `im_3` | 他／她能记住短的购物清单吗？ | `choice` | `response` | 0 | `im_3` | 他／她能记住短的购物清单吗？ |
| 5 | `im_4` | 在过去的一年中他／她记忆力有减退吗？ | `choice` | `response` | 0 | `im_4` | 在过去的一年中他／她记忆力有减退吗？ |
| 6 | `im_5` | 他／她的记忆状况是否几年前就严重到妨碍他／她的日常活动能力（或退休前的活动）了？（别人的看法） | `choice` | `response` | 0 | `im_5` | 他／她的记忆状况是否几年前就严重到妨碍他／她的日常活动能力（或退休前的活动）了？（别人的看法） |
| 7 | `im_6` | 他／她会完全忘记几周内的大事吗（如来访、出行、聚会、婚礼等）？ | `choice` | `response` | 0 | `im_6` | 他／她会完全忘记几周内的大事吗（如来访、出行、聚会、婚礼等）？ |
| 8 | `im_7` | 他／她经常忘记重要事情的确切细节吗？ | `choice` | `response` | 0 | `im_7` | 他／她经常忘记重要事情的确切细节吗？ |
| 9 | `im_8` | 他／她经常完全忘记很早以前的重要事情吗（如生日、结婚日期、就业单位）？ | `choice` | `response` | 0 | `im_8` | 他／她经常完全忘记很早以前的重要事情吗（如生日、结婚日期、就业单位）？ |
| 10 | `im_9_week` | 知情者陈述 · 一周以内的事件 | `text` | `response` | 0 | `im_9_week` | 知情者陈述 · 一周以内的事件 |
| 11 | `im_9_month` | 知情者陈述 · 一月以内的事件 | `text` | `response` | 0 | `im_9_month` | 知情者陈述 · 一月以内的事件 |
| 12 | `im_birth_date` | 他／她是什么时候出生的？ | `text` | `response` | 0 | `im_birth_date` | 他／她是什么时候出生的？ |
| 13 | `im_birth_place` | 他／她在什么地方出生的？ | `text` | `response` | 0 | `im_birth_place` | 他／她在什么地方出生的？ |
| 14 | `im_school_name` | 他／她最后就读的学校 · 名称 | `text` | `response` | 0 | `im_school_name` | 他／她最后就读的学校 · 名称 |
| 15 | `im_school_place` | 他／她最后就读的学校 · 地点 | `text` | `response` | 0 | `im_school_place` | 他／她最后就读的学校 · 地点 |
| 16 | `im_school_grade` | 他／她最后就读的学校 · 年级 | `text` | `response` | 0 | `im_school_grade` | 他／她最后就读的学校 · 年级 |
| 17 | `im_13` | 他／她主要的工作是什么？假如没有，配偶的主要工作是什么？ | `text` | `response` | 0 | `im_13` | 他／她主要的工作是什么？假如没有，配偶的主要工作是什么？ |
| 18 | `im_14` | 他／她最后的主要工作是什么？假如没有，配偶最后的主要工作是什么？ | `text` | `response` | 0 | `im_14` | 他／她最后的主要工作是什么？假如没有，配偶最后的主要工作是什么？ |
| 19 | `im_15` | 他／她（或配偶）何时退休的？为什么？ | `text` | `response` | 0 | `im_15` | 他／她（或配偶）何时退休的？为什么？ |
| 20 | `io_1` | 他／她是否经常准确知道当月的日期？ | `choice` | `response` | 0 | `io_1` | 他／她是否经常准确知道当月的日期？ |
| 21 | `io_2` | 他／她是否经常准确知道月份？ | `choice` | `response` | 0 | `io_2` | 他／她是否经常准确知道月份？ |
| 22 | `io_3` | 他／她是否经常准确知道年份？ | `choice` | `response` | 0 | `io_3` | 他／她是否经常准确知道年份？ |
| 23 | `io_4` | 他／她是否经常准确知道星期几？ | `choice` | `response` | 0 | `io_4` | 他／她是否经常准确知道星期几？ |
| 24 | `io_5` | 他／她判断时间关系有困难吗（如发生在过去互相关联的事情）？ | `choice` | `response` | 0 | `io_5` | 他／她判断时间关系有困难吗（如发生在过去互相关联的事情）？ |
| 25 | `io_6` | 在熟悉的街区，他／她是否能找到自己想去的地方？ | `choice` | `response` | 0 | `io_6` | 在熟悉的街区，他／她是否能找到自己想去的地方？ |
| 26 | `io_7` | 在居住区以外的地方，他／她是否能从一个地方到另一个地方？ | `choice` | `response` | 0 | `io_7` | 在居住区以外的地方，他／她是否能从一个地方到另一个地方？ |
| 27 | `io_8` | 在室内，他／她是否能找到自己想去的地方？ | `choice` | `response` | 0 | `io_8` | 在室内，他／她是否能找到自己想去的地方？ |
| 28 | `ij_1` | 总的来说，他／她现在解决问题的能力如何？ | `choice` | `response` | 0 | `ij_1` | 总的来说，他／她现在解决问题的能力如何？ |
| 29 | `ij_2` | 他／她处理少量钱财（如换零钱、找零钱）的能力如何？ | `choice` | `response` | 0 | `ij_2` | 他／她处理少量钱财（如换零钱、找零钱）的能力如何？ |
| 30 | `ij_3` | 他／她处理复杂财务或生意交易（如收支平衡、付费）的能力如何？ | `choice` | `response` | 0 | `ij_3` | 他／她处理复杂财务或生意交易（如收支平衡、付费）的能力如何？ |
| 31 | `ij_4` | 他／她是否能处理家庭中发生的紧急情况（如水管渗漏、着火）？ | `choice` | `response` | 0 | `ij_4` | 他／她是否能处理家庭中发生的紧急情况（如水管渗漏、着火）？ |
| 32 | `ij_4_reason` | 其它原因，请具体说明 | `text` | `response` | 0 | `ij_4_reason` | 其它原因，请具体说明 |
| 33 | `ij_5` | 他／她能理解所处境况或别人对某一问题的解释吗？ | `choice` | `response` | 0 | `ij_5` | 他／她能理解所处境况或别人对某一问题的解释吗？ |
| 34 | `ij_6` | 在社交场合或与他人交往时，他／她的行为适当吗？ | `choice` | `response` | 0 | `ij_6` | 在社交场合或与他人交往时，他／她的行为适当吗？ |
| 35 | `ic_1` | 他／她仍在工作吗？ | `choice` | `response` | 0 | `ic_1` | 他／她仍在工作吗？ |
| 36 | `ic_2` | 记忆或思维障碍是他／她决定退休的原因吗？ | `choice` | `response` | 0 | `ic_2` | 记忆或思维障碍是他／她决定退休的原因吗？ |
| 37 | `ic_3` | 因为记忆或思维障碍，他／她在工作中有明显的困难吗？ | `choice` | `response` | 0 | `ic_3` | 因为记忆或思维障碍，他／她在工作中有明显的困难吗？ |
| 38 | `ic_4` | 他／她过去骑自行车吗？ | `choice` | `response` | 0 | `ic_4` | 他／她过去骑自行车吗？ |
| 39 | `ic_5` | 他／她现在骑自行车吗？ | `choice` | `response` | 0 | `ic_5` | 他／她现在骑自行车吗？ |
| 40 | `ic_6` | 如果现在不骑，是否是因为记忆力或思维问题？ | `choice` | `response` | 0 | `ic_6` | 如果现在不骑，是否是因为记忆力或思维问题？ |
| 41 | `ic_7` | 假如他／她仍坚持骑自行车，是否会因为思维能力不佳而出现问题或危险？ | `choice` | `response` | 0 | `ic_7` | 假如他／她仍坚持骑自行车，是否会因为思维能力不佳而出现问题或危险？ |
| 42 | `ic_8` | 他／她能独立购买需要的东西吗？ | `choice` | `response` | 0 | `ic_8` | 他／她能独立购买需要的东西吗？ |
| 43 | `ic_9` | 他／她在家庭以外能独立地进行活动吗？ | `choice` | `response` | 0 | `ic_9` | 他／她在家庭以外能独立地进行活动吗？ |
| 44 | `ic_10` | 他／她是否经常被带去参加家庭以外的社会活动？ | `choice` | `response` | 0 | `ic_10` | 他／她是否经常被带去参加家庭以外的社会活动？ |
| 45 | `ic_10_reason` | 假如否，为什么？ | `text` | `response` | 0 | `ic_10_reason` | 假如否，为什么？ |
| 46 | `ic_11` | 不经意的观察会觉得他／她的行为异常吗？ | `choice` | `response` | 0 | `ic_11` | 不经意的观察会觉得他／她的行为异常吗？ |
| 47 | `ic_12` | 他／她能很好地参加社交活动吗？ | `choice` | `response` | 0 | `ic_12` | 他／她能很好地参加社交活动吗？ |
| 48 | `ih_1a` | 他／她做家务的能力出现了什么变化？ | `text` | `response` | 0 | `ih_1a` | 他／她做家务的能力出现了什么变化？ |
| 49 | `ih_1b` | 他／她还能把哪些事情做好？ | `text` | `response` | 0 | `ih_1b` | 他／她还能把哪些事情做好？ |
| 50 | `ih_2a` | 他／她从事业余爱好的能力有什么改变？ | `text` | `response` | 0 | `ih_2a` | 他／她从事业余爱好的能力有什么改变？ |
| 51 | `ih_2b` | 他／她还能把哪些爱好的事情做好？ | `text` | `response` | 0 | `ih_2b` | 他／她还能把哪些爱好的事情做好？ |
| 52 | `ih_3` | 有哪些家务和爱好他／她再也无法做好了？ | `text` | `response` | 0 | `ih_3` | 有哪些家务和爱好他／她再也无法做好了？ |
| 53 | `ih_4` | 患者做家务的能力 | `choice` | `response` | 0 | `ih_4` | 患者做家务的能力 |
| 54 | `ih_4_description` | 请描述患者做家务的能力 | `text` | `response` | 0 | `ih_4_description` | 请描述患者做家务的能力 |
| 55 | `care_dressing` | 穿衣 | `choice` | `response` | 0 | `care_dressing` | 穿衣 |
| 56 | `care_grooming` | 清洁与修饰 | `choice` | `response` | 0 | `care_grooming` | 清洁与修饰 |
| 57 | `care_eating` | 吃饭 | `choice` | `response` | 0 | `care_eating` | 吃饭 |
| 58 | `care_continence` | 括约肌控制 | `choice` | `response` | 0 | `care_continence` | 括约肌控制 |
| 59 | `ic_sufficient` | 以上是否能够得到足够的信息来评定受试者的社会活动缺损程度？ | `choice` | `response` | 0 | `ic_sufficient` | 以上是否能够得到足够的信息来评定受试者的社会活动缺损程度？ |
| 60 | `ic_notes` | 功能水平澄清注释 | `text` | `response` | 0 | `ic_notes` | 功能水平澄清注释 |
| 61 | `ih_5` | 家务能力判断 | `choice` | `response` | 0 | `ih_5` | 家务能力判断 |
| 62 | `ih_sufficient` | 以上是否能够得到足够的信息来评定受试者的家务与爱好损害的程度？ | `choice` | `response` | 0 | `ih_sufficient` | 以上是否能够得到足够的信息来评定受试者的家务与爱好损害的程度？ |
| 63 | `pm_2_week` | 受试者陈述 · 一周以内的事件 | `text` | `response` | 0 | `pm_2_week` | 受试者陈述 · 一周以内的事件 |
| 64 | `pm_2_week_judgment` | 一周以内的事件的人工判定 | `choice` | `response` | 0 | `pm_2_week_judgment` | 一周以内的事件的人工判定 |
| 65 | `pm_2_month` | 受试者陈述 · 一月以内的事件 | `text` | `response` | 0 | `pm_2_month` | 受试者陈述 · 一月以内的事件 |
| 66 | `pm_2_month_judgment` | 一月以内的事件的人工判定 | `choice` | `response` | 0 | `pm_2_month_judgment` | 一月以内的事件的人工判定 |
| 67 | `po_1_judgment` | 定向 · 今天是几号？ · 判定 | `choice` | `response` | 0 | `po_1_judgment` | 定向 · 今天是几号？ · 判定 |
| 68 | `po_2_judgment` | 定向 · 今天是星期几？ · 判定 | `choice` | `response` | 0 | `po_2_judgment` | 定向 · 今天是星期几？ · 判定 |
| 69 | `po_3_judgment` | 定向 · 现在是几月份？ · 判定 | `choice` | `response` | 0 | `po_3_judgment` | 定向 · 现在是几月份？ · 判定 |
| 70 | `po_4_judgment` | 定向 · 今年是哪一年？ · 判定 | `choice` | `response` | 0 | `po_4_judgment` | 定向 · 今年是哪一年？ · 判定 |
| 71 | `po_5_judgment` | 定向 · 这个地方的名称是什么？ · 判定 | `choice` | `response` | 0 | `po_5_judgment` | 定向 · 这个地方的名称是什么？ · 判定 |
| 72 | `po_6_judgment` | 定向 · 我们住在哪个城市或城镇？ · 判定 | `choice` | `response` | 0 | `po_6_judgment` | 定向 · 我们住在哪个城市或城镇？ · 判定 |
| 73 | `po_7_judgment` | 定向 · 现在几点了？ · 判定 | `choice` | `response` | 0 | `po_7_judgment` | 定向 · 现在几点了？ · 判定 |
| 74 | `po_8_judgment` | 定向 · 受试者知道陪他／她来的人是谁吗？ · 判定 | `choice` | `response` | 0 | `po_8_judgment` | 定向 · 受试者知道陪他／她来的人是谁吗？ · 判定 |
| 75 | `pj_1` | 判断与解决问题 · 萝卜和菜花有什么相似之处？ · 判定 | `choice` | `response` | 0 | `pj_1` | 判断与解决问题 · 萝卜和菜花有什么相似之处？ · 判定 |
| 76 | `pj_2` | 判断与解决问题 · 书桌和书架有什么相似之处？ · 判定 | `choice` | `response` | 0 | `pj_2` | 判断与解决问题 · 书桌和书架有什么相似之处？ · 判定 |
| 77 | `pj_3` | 判断与解决问题 · 谎言和错误有什么不同之处？ · 判定 | `choice` | `response` | 0 | `pj_3` | 判断与解决问题 · 谎言和错误有什么不同之处？ · 判定 |
| 78 | `pj_4` | 判断与解决问题 · 河流和运河有什么不同之处？ · 判定 | `choice` | `response` | 0 | `pj_4` | 判断与解决问题 · 河流和运河有什么不同之处？ · 判定 |
| 79 | `pj_5` | 判断与解决问题 · 1 元等于多少个 5 分？ · 判定 | `choice` | `response` | 0 | `pj_5` | 判断与解决问题 · 1 元等于多少个 5 分？ · 判定 |
| 80 | `pj_6` | 判断与解决问题 · 六元七角五分等于多少个二角五分？ · 判定 | `choice` | `response` | 0 | `pj_6` | 判断与解决问题 · 六元七角五分等于多少个二角五分？ · 判定 |
| 81 | `pj_7` | 判断与解决问题 · 从 20 减去 3，再从每一个得数连续减 3，一直减下去。 · 判定 | `choice` | `response` | 0 | `pj_7` | 判断与解决问题 · 从 20 减去 3，再从每一个得数连续减 3，一直减下去。 · 判定 |
| 82 | `pj_8` | 判断与解决问题 · 当你到达一个陌生的城市，你如何找到你想到达的一个单位？ · 判定 | `choice` | `response` | 0 | `pj_8` | 判断与解决问题 · 当你到达一个陌生的城市，你如何找到你想到达的一个单位？ · 判定 |
| 83 | `pj_9` | 受试者对自身生活能力减退、处境及来检查原因的理解程度 | `choice` | `response` | 0 | `pj_9` | 受试者对自身生活能力减退、处境及来检查原因的理解程度 |
| 84 | `pm_1` | 你在记忆或思维方面有问题吗？ | `choice` | `response` | 0 | `pm_1` | 你在记忆或思维方面有问题吗？ |
| 85 | `pm_learning1[name].correct` | 姓名和地址 · 第 1 遍 / 张丹 / 是否正确复述 | `choice` | `response` | 0 | `pm_learning1[name].correct` | 姓名和地址 · 第 1 遍 / 张丹 / 是否正确复述 |
| 86 | `pm_learning1[city].correct` | 姓名和地址 · 第 1 遍 / 北京市 / 是否正确复述 | `choice` | `response` | 0 | `pm_learning1[city].correct` | 姓名和地址 · 第 1 遍 / 北京市 / 是否正确复述 |
| 87 | `pm_learning1[street].correct` | 姓名和地址 · 第 1 遍 / 王府井街 / 是否正确复述 | `choice` | `response` | 0 | `pm_learning1[street].correct` | 姓名和地址 · 第 1 遍 / 王府井街 / 是否正确复述 |
| 88 | `pm_learning1[house].correct` | 姓名和地址 · 第 1 遍 / 42 号 / 是否正确复述 | `choice` | `response` | 0 | `pm_learning1[house].correct` | 姓名和地址 · 第 1 遍 / 42 号 / 是否正确复述 |
| 89 | `pm_learning2[name].correct` | 姓名和地址 · 第 2 遍 / 张丹 / 是否正确复述 | `choice` | `response` | 0 | `pm_learning2[name].correct` | 姓名和地址 · 第 2 遍 / 张丹 / 是否正确复述 |
| 90 | `pm_learning2[city].correct` | 姓名和地址 · 第 2 遍 / 北京市 / 是否正确复述 | `choice` | `response` | 0 | `pm_learning2[city].correct` | 姓名和地址 · 第 2 遍 / 北京市 / 是否正确复述 |
| 91 | `pm_learning2[street].correct` | 姓名和地址 · 第 2 遍 / 王府井街 / 是否正确复述 | `choice` | `response` | 0 | `pm_learning2[street].correct` | 姓名和地址 · 第 2 遍 / 王府井街 / 是否正确复述 |
| 92 | `pm_learning2[house].correct` | 姓名和地址 · 第 2 遍 / 42 号 / 是否正确复述 | `choice` | `response` | 0 | `pm_learning2[house].correct` | 姓名和地址 · 第 2 遍 / 42 号 / 是否正确复述 |
| 93 | `pm_learning3[name].correct` | 姓名和地址 · 第 3 遍 / 张丹 / 是否正确复述 | `choice` | `response` | 0 | `pm_learning3[name].correct` | 姓名和地址 · 第 3 遍 / 张丹 / 是否正确复述 |
| 94 | `pm_learning3[city].correct` | 姓名和地址 · 第 3 遍 / 北京市 / 是否正确复述 | `choice` | `response` | 0 | `pm_learning3[city].correct` | 姓名和地址 · 第 3 遍 / 北京市 / 是否正确复述 |
| 95 | `pm_learning3[street].correct` | 姓名和地址 · 第 3 遍 / 王府井街 / 是否正确复述 | `choice` | `response` | 0 | `pm_learning3[street].correct` | 姓名和地址 · 第 3 遍 / 王府井街 / 是否正确复述 |
| 96 | `pm_learning3[house].correct` | 姓名和地址 · 第 3 遍 / 42 号 / 是否正确复述 | `choice` | `response` | 0 | `pm_learning3[house].correct` | 姓名和地址 · 第 3 遍 / 42 号 / 是否正确复述 |
| 97 | `patient_birth_date` | 你是什么时候出生的？ | `text` | `response` | 0 | `patient_birth_date` | 你是什么时候出生的？ |
| 98 | `patient_birth_place` | 你在什么地方出生的？ | `text` | `response` | 0 | `patient_birth_place` | 你在什么地方出生的？ |
| 99 | `pm_school_name` | 你最后就读的学校 · 名称 | `text` | `response` | 0 | `pm_school_name` | 你最后就读的学校 · 名称 |
| 100 | `pm_school_place` | 你最后就读的学校 · 地点 | `text` | `response` | 0 | `pm_school_place` | 你最后就读的学校 · 地点 |
| 101 | `pm_school_grade` | 你最后就读的学校 · 年级 | `text` | `response` | 0 | `pm_school_grade` | 你最后就读的学校 · 年级 |
| 102 | `pm_7` | 你主要的工作是什么？假如没有工作，配偶的主要工作是什么？ | `text` | `response` | 0 | `pm_7` | 你主要的工作是什么？假如没有工作，配偶的主要工作是什么？ |
| 103 | `pm_8` | 你最后的主要工作是什么？假如没有工作，配偶最后的主要工作是什么？ | `text` | `response` | 0 | `pm_8` | 你最后的主要工作是什么？假如没有工作，配偶最后的主要工作是什么？ |
| 104 | `pm_9` | 你（或配偶）何时退休的？为什么？ | `text` | `response` | 0 | `pm_9` | 你（或配偶）何时退休的？为什么？ |
| 105 | `pm_recall[name].correct` | 姓名和地址 · 后续回忆 / 张丹 / 是否正确复述 | `choice` | `response` | 0 | `pm_recall[name].correct` | 姓名和地址 · 后续回忆 / 张丹 / 是否正确复述 |
| 106 | `pm_recall[city].correct` | 姓名和地址 · 后续回忆 / 北京市 / 是否正确复述 | `choice` | `response` | 0 | `pm_recall[city].correct` | 姓名和地址 · 后续回忆 / 北京市 / 是否正确复述 |
| 107 | `pm_recall[street].correct` | 姓名和地址 · 后续回忆 / 王府井街 / 是否正确复述 | `choice` | `response` | 0 | `pm_recall[street].correct` | 姓名和地址 · 后续回忆 / 王府井街 / 是否正确复述 |
| 108 | `pm_recall[house].correct` | 姓名和地址 · 后续回忆 / 42 号 / 是否正确复述 | `choice` | `response` | 0 | `pm_recall[house].correct` | 姓名和地址 · 后续回忆 / 42 号 / 是否正确复述 |
| 109 | `po_1_answer` | 今天是几号？ | `text` | `response` | 0 | `po_1_answer` | 今天是几号？ |
| 110 | `po_2_answer` | 今天是星期几？ | `text` | `response` | 0 | `po_2_answer` | 今天是星期几？ |
| 111 | `po_3_answer` | 现在是几月份？ | `text` | `response` | 0 | `po_3_answer` | 现在是几月份？ |
| 112 | `po_4_answer` | 今年是哪一年？ | `text` | `response` | 0 | `po_4_answer` | 今年是哪一年？ |
| 113 | `po_5_answer` | 这个地方的名称是什么？ | `text` | `response` | 0 | `po_5_answer` | 这个地方的名称是什么？ |
| 114 | `po_6_answer` | 我们住在哪个城市或城镇？ | `text` | `response` | 0 | `po_6_answer` | 我们住在哪个城市或城镇？ |
| 115 | `po_7_answer` | 现在几点了？ | `text` | `response` | 0 | `po_7_answer` | 现在几点了？ |
| 116 | `po_8_answer` | 受试者知道陪他／她来的人是谁吗？ | `text` | `response` | 0 | `po_8_answer` | 受试者知道陪他／她来的人是谁吗？ |
| 117 | `memory_level` | 记忆力 | `number` | `rating` | 1 | `memory_level` | 记忆力 |
| 118 | `orientation_level` | 定向力 | `number` | `rating` | 0 | `orientation_level` | 定向力 |
| 119 | `judgment_level` | 判断与解决问题的能力 | `number` | `rating` | 0 | `judgment_level` | 判断与解决问题的能力 |
| 120 | `community_level` | 社会事务 | `number` | `rating` | 0 | `community_level` | 社会事务 |
| 121 | `home_level` | 家务与业余爱好 | `number` | `rating` | 0 | `home_level` | 家务与业余爱好 |
| 122 | `care_level` | 个人自理能力 | `number` | `rating` | 0 | `care_level` | 个人自理能力 |
| 123 | `global_cdr` | 整体 CDR | `number` | `rating` | 1 | `global_cdr` | 整体 CDR |
| 124 | `cdr_sb` | CDR-SB | `number` | `rating` | 1 | `cdr_sb` | CDR-SB |

### adas_cog · 阿尔茨海默病评价量表—认知分表（ADAS-Cog）（第 1 套）（156 字段）

| # | field_code | 字典标签 | 类型 | 用途 | core | internal_code | internal_label |
| ---: | --- | --- | --- | --- | ---: | --- | --- |
| 1 | `q1_r1[w01].recalled` | 单词回忆 · 测试 1 / 家庭 / 是否能回忆 | `choice` | `response` | 1 | `q1_r1[w01].recalled` | 单词回忆 · 测试 1 / 家庭 / 是否能回忆 |
| 2 | `q1_r1[w02].recalled` | 单词回忆 · 测试 1 / 硬币 / 是否能回忆 | `choice` | `response` | 0 | `q1_r1[w02].recalled` | 单词回忆 · 测试 1 / 硬币 / 是否能回忆 |
| 3 | `q1_r1[w03].recalled` | 单词回忆 · 测试 1 / 铁路 / 是否能回忆 | `choice` | `response` | 0 | `q1_r1[w03].recalled` | 单词回忆 · 测试 1 / 铁路 / 是否能回忆 |
| 4 | `q1_r1[w04].recalled` | 单词回忆 · 测试 1 / 儿童 / 是否能回忆 | `choice` | `response` | 0 | `q1_r1[w04].recalled` | 单词回忆 · 测试 1 / 儿童 / 是否能回忆 |
| 5 | `q1_r1[w05].recalled` | 单词回忆 · 测试 1 / 军队 / 是否能回忆 | `choice` | `response` | 0 | `q1_r1[w05].recalled` | 单词回忆 · 测试 1 / 军队 / 是否能回忆 |
| 6 | `q1_r1[w06].recalled` | 单词回忆 · 测试 1 / 旗子 / 是否能回忆 | `choice` | `response` | 0 | `q1_r1[w06].recalled` | 单词回忆 · 测试 1 / 旗子 / 是否能回忆 |
| 7 | `q1_r1[w07].recalled` | 单词回忆 · 测试 1 / 皮肤 / 是否能回忆 | `choice` | `response` | 0 | `q1_r1[w07].recalled` | 单词回忆 · 测试 1 / 皮肤 / 是否能回忆 |
| 8 | `q1_r1[w08].recalled` | 单词回忆 · 测试 1 / 图书馆 / 是否能回忆 | `choice` | `response` | 0 | `q1_r1[w08].recalled` | 单词回忆 · 测试 1 / 图书馆 / 是否能回忆 |
| 9 | `q1_r1[w09].recalled` | 单词回忆 · 测试 1 / 麦子 / 是否能回忆 | `choice` | `response` | 0 | `q1_r1[w09].recalled` | 单词回忆 · 测试 1 / 麦子 / 是否能回忆 |
| 10 | `q1_r1[w10].recalled` | 单词回忆 · 测试 1 / 海洋 / 是否能回忆 | `choice` | `response` | 0 | `q1_r1[w10].recalled` | 单词回忆 · 测试 1 / 海洋 / 是否能回忆 |
| 11 | `q1_r1_missed` | 测试 1 未能回忆单词数 | `number` | `derived` | 0 | `q1_r1_missed` | 测试 1 未能回忆单词数 |
| 12 | `q1_r2[w01].recalled` | 单词回忆 · 测试 2 / 皮肤 / 是否能回忆 | `choice` | `response` | 0 | `q1_r2[w01].recalled` | 单词回忆 · 测试 2 / 皮肤 / 是否能回忆 |
| 13 | `q1_r2[w02].recalled` | 单词回忆 · 测试 2 / 儿童 / 是否能回忆 | `choice` | `response` | 0 | `q1_r2[w02].recalled` | 单词回忆 · 测试 2 / 儿童 / 是否能回忆 |
| 14 | `q1_r2[w03].recalled` | 单词回忆 · 测试 2 / 家庭 / 是否能回忆 | `choice` | `response` | 0 | `q1_r2[w03].recalled` | 单词回忆 · 测试 2 / 家庭 / 是否能回忆 |
| 15 | `q1_r2[w04].recalled` | 单词回忆 · 测试 2 / 军队 / 是否能回忆 | `choice` | `response` | 0 | `q1_r2[w04].recalled` | 单词回忆 · 测试 2 / 军队 / 是否能回忆 |
| 16 | `q1_r2[w05].recalled` | 单词回忆 · 测试 2 / 硬币 / 是否能回忆 | `choice` | `response` | 0 | `q1_r2[w05].recalled` | 单词回忆 · 测试 2 / 硬币 / 是否能回忆 |
| 17 | `q1_r2[w06].recalled` | 单词回忆 · 测试 2 / 铁路 / 是否能回忆 | `choice` | `response` | 0 | `q1_r2[w06].recalled` | 单词回忆 · 测试 2 / 铁路 / 是否能回忆 |
| 18 | `q1_r2[w07].recalled` | 单词回忆 · 测试 2 / 麦子 / 是否能回忆 | `choice` | `response` | 0 | `q1_r2[w07].recalled` | 单词回忆 · 测试 2 / 麦子 / 是否能回忆 |
| 19 | `q1_r2[w08].recalled` | 单词回忆 · 测试 2 / 旗子 / 是否能回忆 | `choice` | `response` | 0 | `q1_r2[w08].recalled` | 单词回忆 · 测试 2 / 旗子 / 是否能回忆 |
| 20 | `q1_r2[w09].recalled` | 单词回忆 · 测试 2 / 图书馆 / 是否能回忆 | `choice` | `response` | 0 | `q1_r2[w09].recalled` | 单词回忆 · 测试 2 / 图书馆 / 是否能回忆 |
| 21 | `q1_r2[w10].recalled` | 单词回忆 · 测试 2 / 海洋 / 是否能回忆 | `choice` | `response` | 0 | `q1_r2[w10].recalled` | 单词回忆 · 测试 2 / 海洋 / 是否能回忆 |
| 22 | `q1_r2_missed` | 测试 2 未能回忆单词数 | `number` | `derived` | 0 | `q1_r2_missed` | 测试 2 未能回忆单词数 |
| 23 | `q1_r3[w01].recalled` | 单词回忆 · 测试 3 / 铁路 / 是否能回忆 | `choice` | `response` | 0 | `q1_r3[w01].recalled` | 单词回忆 · 测试 3 / 铁路 / 是否能回忆 |
| 24 | `q1_r3[w02].recalled` | 单词回忆 · 测试 3 / 儿童 / 是否能回忆 | `choice` | `response` | 0 | `q1_r3[w02].recalled` | 单词回忆 · 测试 3 / 儿童 / 是否能回忆 |
| 25 | `q1_r3[w03].recalled` | 单词回忆 · 测试 3 / 硬币 / 是否能回忆 | `choice` | `response` | 0 | `q1_r3[w03].recalled` | 单词回忆 · 测试 3 / 硬币 / 是否能回忆 |
| 26 | `q1_r3[w04].recalled` | 单词回忆 · 测试 3 / 旗子 / 是否能回忆 | `choice` | `response` | 0 | `q1_r3[w04].recalled` | 单词回忆 · 测试 3 / 旗子 / 是否能回忆 |
| 27 | `q1_r3[w05].recalled` | 单词回忆 · 测试 3 / 皮肤 / 是否能回忆 | `choice` | `response` | 0 | `q1_r3[w05].recalled` | 单词回忆 · 测试 3 / 皮肤 / 是否能回忆 |
| 28 | `q1_r3[w06].recalled` | 单词回忆 · 测试 3 / 图书馆 / 是否能回忆 | `choice` | `response` | 0 | `q1_r3[w06].recalled` | 单词回忆 · 测试 3 / 图书馆 / 是否能回忆 |
| 29 | `q1_r3[w07].recalled` | 单词回忆 · 测试 3 / 海洋 / 是否能回忆 | `choice` | `response` | 0 | `q1_r3[w07].recalled` | 单词回忆 · 测试 3 / 海洋 / 是否能回忆 |
| 30 | `q1_r3[w08].recalled` | 单词回忆 · 测试 3 / 麦子 / 是否能回忆 | `choice` | `response` | 0 | `q1_r3[w08].recalled` | 单词回忆 · 测试 3 / 麦子 / 是否能回忆 |
| 31 | `q1_r3[w09].recalled` | 单词回忆 · 测试 3 / 家庭 / 是否能回忆 | `choice` | `response` | 0 | `q1_r3[w09].recalled` | 单词回忆 · 测试 3 / 家庭 / 是否能回忆 |
| 32 | `q1_r3[w10].recalled` | 单词回忆 · 测试 3 / 军队 / 是否能回忆 | `choice` | `response` | 0 | `q1_r3[w10].recalled` | 单词回忆 · 测试 3 / 军队 / 是否能回忆 |
| 33 | `q1_r3_missed` | 测试 3 未能回忆单词数 | `number` | `derived` | 0 | `q1_r3_missed` | 测试 3 未能回忆单词数 |
| 34 | `q2_objects[n01].judgment` | 命名物体或手指 / 花（生长在花园里的） / 是否正确 | `choice` | `response` | 0 | `q2_objects[n01].judgment` | 命名物体或手指 / 花（生长在花园里的） / 是否正确 |
| 35 | `q2_objects[n02].judgment` | 命名物体或手指 / 椅子（用来坐的） / 是否正确 | `choice` | `response` | 0 | `q2_objects[n02].judgment` | 命名物体或手指 / 椅子（用来坐的） / 是否正确 |
| 36 | `q2_objects[n03].judgment` | 命名物体或手指 / 哨子（吹气时能发出声音的） / 是否正确 | `choice` | `response` | 0 | `q2_objects[n03].judgment` | 命名物体或手指 / 哨子（吹气时能发出声音的） / 是否正确 |
| 37 | `q2_objects[n04].judgment` | 命名物体或手指 / 铅笔（用来写字的） / 是否正确 | `choice` | `response` | 0 | `q2_objects[n04].judgment` | 命名物体或手指 / 铅笔（用来写字的） / 是否正确 |
| 38 | `q2_objects[n05].judgment` | 命名物体或手指 / 拨浪鼓（婴儿玩的） / 是否正确 | `choice` | `response` | 0 | `q2_objects[n05].judgment` | 命名物体或手指 / 拨浪鼓（婴儿玩的） / 是否正确 |
| 39 | `q2_objects[n06].judgment` | 命名物体或手指 / 假面具（隐藏你的脸的东西） / 是否正确 | `choice` | `response` | 0 | `q2_objects[n06].judgment` | 命名物体或手指 / 假面具（隐藏你的脸的东西） / 是否正确 |
| 40 | `q2_objects[n07].judgment` | 命名物体或手指 / 剪刀（裁纸用的） / 是否正确 | `choice` | `response` | 0 | `q2_objects[n07].judgment` | 命名物体或手指 / 剪刀（裁纸用的） / 是否正确 |
| 41 | `q2_objects[n08].judgment` | 命名物体或手指 / 梳子（用来整理头发的） / 是否正确 | `choice` | `response` | 0 | `q2_objects[n08].judgment` | 命名物体或手指 / 梳子（用来整理头发的） / 是否正确 |
| 42 | `q2_objects[n09].judgment` | 命名物体或手指 / 钱包（放钞票用的） / 是否正确 | `choice` | `response` | 0 | `q2_objects[n09].judgment` | 命名物体或手指 / 钱包（放钞票用的） / 是否正确 |
| 43 | `q2_objects[n10].judgment` | 命名物体或手指 / 口琴（一种乐器） / 是否正确 | `choice` | `response` | 0 | `q2_objects[n10].judgment` | 命名物体或手指 / 口琴（一种乐器） / 是否正确 |
| 44 | `q2_objects[n11].judgment` | 命名物体或手指 / 听诊器（医生用来查你的心脏的） / 是否正确 | `choice` | `response` | 0 | `q2_objects[n11].judgment` | 命名物体或手指 / 听诊器（医生用来查你的心脏的） / 是否正确 |
| 45 | `q2_objects[n12].judgment` | 命名物体或手指 / 夹具（夹食物用的） / 是否正确 | `choice` | `response` | 0 | `q2_objects[n12].judgment` | 命名物体或手指 / 夹具（夹食物用的） / 是否正确 |
| 46 | `q2_objects[n13].judgment` | 命名物体或手指 / 拇指 / 是否正确 | `choice` | `response` | 0 | `q2_objects[n13].judgment` | 命名物体或手指 / 拇指 / 是否正确 |
| 47 | `q2_objects[n14].judgment` | 命名物体或手指 / 食指 / 是否正确 | `choice` | `response` | 0 | `q2_objects[n14].judgment` | 命名物体或手指 / 食指 / 是否正确 |
| 48 | `q2_objects[n15].judgment` | 命名物体或手指 / 中指 / 是否正确 | `choice` | `response` | 0 | `q2_objects[n15].judgment` | 命名物体或手指 / 中指 / 是否正确 |
| 49 | `q2_objects[n16].judgment` | 命名物体或手指 / 无名指 / 是否正确 | `choice` | `response` | 0 | `q2_objects[n16].judgment` | 命名物体或手指 / 无名指 / 是否正确 |
| 50 | `q2_objects[n17].judgment` | 命名物体或手指 / 小指 / 是否正确 | `choice` | `response` | 0 | `q2_objects[n17].judgment` | 命名物体或手指 / 小指 / 是否正确 |
| 51 | `q3_step1` | 握拳 | `choice` | `response` | 0 | `q3_step1` | 握拳 |
| 52 | `q3_step2` | 指指屋顶，然后指指地板 | `choice` | `response` | 0 | `q3_step2` | 指指屋顶，然后指指地板 |
| 53 | `q3_step3` | 将铅笔放在卡片上面，然后再拿回来 | `choice` | `response` | 0 | `q3_step3` | 将铅笔放在卡片上面，然后再拿回来 |
| 54 | `q3_step4` | 将手表放在铅笔的另一边并且将卡片翻过来 | `choice` | `response` | 0 | `q3_step4` | 将手表放在铅笔的另一边并且将卡片翻过来 |
| 55 | `q3_step5` | 用一只手的两个手指拍每个肩膀两次，并且眨眨眼睛 | `choice` | `response` | 0 | `q3_step5` | 用一只手的两个手指拍每个肩膀两次，并且眨眨眼睛 |
| 56 | `q5_step1` | 叠信纸 | `choice` | `response` | 0 | `q5_step1` | 叠信纸 |
| 57 | `q5_step2` | 将信纸装进信封 | `choice` | `response` | 0 | `q5_step2` | 将信纸装进信封 |
| 58 | `q5_step3` | 封好信封 | `choice` | `response` | 0 | `q5_step3` | 封好信封 |
| 59 | `q5_step4` | 写好信封的地址 | `choice` | `response` | 0 | `q5_step4` | 写好信封的地址 |
| 60 | `q5_step5` | 说出贴邮票的地方 | `choice` | `response` | 0 | `q5_step5` | 说出贴邮票的地方 |
| 61 | `q6_part1` | 你叫什么名字？ | `choice` | `response` | 0 | `q6_part1` | 你叫什么名字？ |
| 62 | `q6_part2` | 现在是几月？ | `choice` | `response` | 0 | `q6_part2` | 现在是几月？ |
| 63 | `q6_part3` | 今天是几号？ | `choice` | `response` | 0 | `q6_part3` | 今天是几号？ |
| 64 | `q6_part4` | 现在是哪年？ | `choice` | `response` | 0 | `q6_part4` | 现在是哪年？ |
| 65 | `q6_part5` | 今天是星期几？ | `choice` | `response` | 0 | `q6_part5` | 今天是星期几？ |
| 66 | `q6_part6` | 现在是什么季节？ | `choice` | `response` | 0 | `q6_part6` | 现在是什么季节？ |
| 67 | `q6_part7` | 这个地方叫什么名字？ | `choice` | `response` | 0 | `q6_part7` | 这个地方叫什么名字？ |
| 68 | `q6_part8` | 现在几点了？ | `choice` | `response` | 0 | `q6_part8` | 现在几点了？ |
| 69 | `q7_r1[w01].seen` | 单词辨认 · 第 1 试 / 寂静（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w01].seen` | 单词辨认 · 第 1 试 / 寂静（目标词） / 回答是否正确 |
| 70 | `q7_r1[w02].seen` | 单词辨认 · 第 1 试 / 肘 / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w02].seen` | 单词辨认 · 第 1 试 / 肘 / 回答是否正确 |
| 71 | `q7_r1[w03].seen` | 单词辨认 · 第 1 试 / 女儿（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w03].seen` | 单词辨认 · 第 1 试 / 女儿（目标词） / 回答是否正确 |
| 72 | `q7_r1[w04].seen` | 单词辨认 · 第 1 试 / 粉末 / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w04].seen` | 单词辨认 · 第 1 试 / 粉末 / 回答是否正确 |
| 73 | `q7_r1[w05].seen` | 单词辨认 · 第 1 试 / 运河 / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w05].seen` | 单词辨认 · 第 1 试 / 运河 / 回答是否正确 |
| 74 | `q7_r1[w06].seen` | 单词辨认 · 第 1 试 / 前额（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w06].seen` | 单词辨认 · 第 1 试 / 前额（目标词） / 回答是否正确 |
| 75 | `q7_r1[w07].seen` | 单词辨认 · 第 1 试 / 老虎（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w07].seen` | 单词辨认 · 第 1 试 / 老虎（目标词） / 回答是否正确 |
| 76 | `q7_r1[w08].seen` | 单词辨认 · 第 1 试 / 黎明（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w08].seen` | 单词辨认 · 第 1 试 / 黎明（目标词） / 回答是否正确 |
| 77 | `q7_r1[w09].seen` | 单词辨认 · 第 1 试 / 龙 / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w09].seen` | 单词辨认 · 第 1 试 / 龙 / 回答是否正确 |
| 78 | `q7_r1[w10].seen` | 单词辨认 · 第 1 试 / 卧室 / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w10].seen` | 单词辨认 · 第 1 试 / 卧室 / 回答是否正确 |
| 79 | `q7_r1[w11].seen` | 单词辨认 · 第 1 试 / 姐姐 / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w11].seen` | 单词辨认 · 第 1 试 / 姐姐 / 回答是否正确 |
| 80 | `q7_r1[w12].seen` | 单词辨认 · 第 1 试 / 乞丐（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w12].seen` | 单词辨认 · 第 1 试 / 乞丐（目标词） / 回答是否正确 |
| 81 | `q7_r1[w13].seen` | 单词辨认 · 第 1 试 / 回声（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w13].seen` | 单词辨认 · 第 1 试 / 回声（目标词） / 回答是否正确 |
| 82 | `q7_r1[w14].seen` | 单词辨认 · 第 1 试 / 侄子 / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w14].seen` | 单词辨认 · 第 1 试 / 侄子 / 回答是否正确 |
| 83 | `q7_r1[w15].seen` | 单词辨认 · 第 1 试 / 义务 / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w15].seen` | 单词辨认 · 第 1 试 / 义务 / 回答是否正确 |
| 84 | `q7_r1[w16].seen` | 单词辨认 · 第 1 试 / 村庄（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w16].seen` | 单词辨认 · 第 1 试 / 村庄（目标词） / 回答是否正确 |
| 85 | `q7_r1[w17].seen` | 单词辨认 · 第 1 试 / 角落（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w17].seen` | 单词辨认 · 第 1 试 / 角落（目标词） / 回答是否正确 |
| 86 | `q7_r1[w18].seen` | 单词辨认 · 第 1 试 / 橄榄树 / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w18].seen` | 单词辨认 · 第 1 试 / 橄榄树 / 回答是否正确 |
| 87 | `q7_r1[w19].seen` | 单词辨认 · 第 1 试 / 音乐 / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w19].seen` | 单词辨认 · 第 1 试 / 音乐 / 回答是否正确 |
| 88 | `q7_r1[w20].seen` | 单词辨认 · 第 1 试 / 勇气（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w20].seen` | 单词辨认 · 第 1 试 / 勇气（目标词） / 回答是否正确 |
| 89 | `q7_r1[w21].seen` | 单词辨认 · 第 1 试 / 容器（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w21].seen` | 单词辨认 · 第 1 试 / 容器（目标词） / 回答是否正确 |
| 90 | `q7_r1[w22].seen` | 单词辨认 · 第 1 试 / 丝带 / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w22].seen` | 单词辨认 · 第 1 试 / 丝带 / 回答是否正确 |
| 91 | `q7_r1[w23].seen` | 单词辨认 · 第 1 试 / 物体（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w23].seen` | 单词辨认 · 第 1 试 / 物体（目标词） / 回答是否正确 |
| 92 | `q7_r1[w24].seen` | 单词辨认 · 第 1 试 / 项链 / 回答是否正确 | `choice` | `response` | 0 | `q7_r1[w24].seen` | 单词辨认 · 第 1 试 / 项链 / 回答是否正确 |
| 93 | `q7_r1_target_errors` | 第 1 试答错的目标词数 | `number` | `derived` | 0 | `q7_r1_target_errors` | 第 1 试答错的目标词数 |
| 94 | `q7_r2[w01].seen` | 单词辨认 · 第 2 试 / 气泡 / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w01].seen` | 单词辨认 · 第 2 试 / 气泡 / 回答是否正确 |
| 95 | `q7_r2[w02].seen` | 单词辨认 · 第 2 试 / 角落（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w02].seen` | 单词辨认 · 第 2 试 / 角落（目标词） / 回答是否正确 |
| 96 | `q7_r2[w03].seen` | 单词辨认 · 第 2 试 / 珠宝 / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w03].seen` | 单词辨认 · 第 2 试 / 珠宝 / 回答是否正确 |
| 97 | `q7_r2[w04].seen` | 单词辨认 · 第 2 试 / 淋浴器 / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w04].seen` | 单词辨认 · 第 2 试 / 淋浴器 / 回答是否正确 |
| 98 | `q7_r2[w05].seen` | 单词辨认 · 第 2 试 / 村庄（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w05].seen` | 单词辨认 · 第 2 试 / 村庄（目标词） / 回答是否正确 |
| 99 | `q7_r2[w06].seen` | 单词辨认 · 第 2 试 / 前额（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w06].seen` | 单词辨认 · 第 2 试 / 前额（目标词） / 回答是否正确 |
| 100 | `q7_r2[w07].seen` | 单词辨认 · 第 2 试 / 寂静（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w07].seen` | 单词辨认 · 第 2 试 / 寂静（目标词） / 回答是否正确 |
| 101 | `q7_r2[w08].seen` | 单词辨认 · 第 2 试 / 老虎（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w08].seen` | 单词辨认 · 第 2 试 / 老虎（目标词） / 回答是否正确 |
| 102 | `q7_r2[w09].seen` | 单词辨认 · 第 2 试 / 会议 / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w09].seen` | 单词辨认 · 第 2 试 / 会议 / 回答是否正确 |
| 103 | `q7_r2[w10].seen` | 单词辨认 · 第 2 试 / 容器（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w10].seen` | 单词辨认 · 第 2 试 / 容器（目标词） / 回答是否正确 |
| 104 | `q7_r2[w11].seen` | 单词辨认 · 第 2 试 / 汽车 / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w11].seen` | 单词辨认 · 第 2 试 / 汽车 / 回答是否正确 |
| 105 | `q7_r2[w12].seen` | 单词辨认 · 第 2 试 / 洋葱 / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w12].seen` | 单词辨认 · 第 2 试 / 洋葱 / 回答是否正确 |
| 106 | `q7_r2[w13].seen` | 单词辨认 · 第 2 试 / 乞丐（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w13].seen` | 单词辨认 · 第 2 试 / 乞丐（目标词） / 回答是否正确 |
| 107 | `q7_r2[w14].seen` | 单词辨认 · 第 2 试 / 警报 / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w14].seen` | 单词辨认 · 第 2 试 / 警报 / 回答是否正确 |
| 108 | `q7_r2[w15].seen` | 单词辨认 · 第 2 试 / 回声（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w15].seen` | 单词辨认 · 第 2 试 / 回声（目标词） / 回答是否正确 |
| 109 | `q7_r2[w16].seen` | 单词辨认 · 第 2 试 / 勇气（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w16].seen` | 单词辨认 · 第 2 试 / 勇气（目标词） / 回答是否正确 |
| 110 | `q7_r2[w17].seen` | 单词辨认 · 第 2 试 / 女儿（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w17].seen` | 单词辨认 · 第 2 试 / 女儿（目标词） / 回答是否正确 |
| 111 | `q7_r2[w18].seen` | 单词辨认 · 第 2 试 / 物体（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w18].seen` | 单词辨认 · 第 2 试 / 物体（目标词） / 回答是否正确 |
| 112 | `q7_r2[w19].seen` | 单词辨认 · 第 2 试 / 器官 / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w19].seen` | 单词辨认 · 第 2 试 / 器官 / 回答是否正确 |
| 113 | `q7_r2[w20].seen` | 单词辨认 · 第 2 试 / 饮料 / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w20].seen` | 单词辨认 · 第 2 试 / 饮料 / 回答是否正确 |
| 114 | `q7_r2[w21].seen` | 单词辨认 · 第 2 试 / 水盆 / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w21].seen` | 单词辨认 · 第 2 试 / 水盆 / 回答是否正确 |
| 115 | `q7_r2[w22].seen` | 单词辨认 · 第 2 试 / 夹克 / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w22].seen` | 单词辨认 · 第 2 试 / 夹克 / 回答是否正确 |
| 116 | `q7_r2[w23].seen` | 单词辨认 · 第 2 试 / 黎明（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w23].seen` | 单词辨认 · 第 2 试 / 黎明（目标词） / 回答是否正确 |
| 117 | `q7_r2[w24].seen` | 单词辨认 · 第 2 试 / 市长 / 回答是否正确 | `choice` | `response` | 0 | `q7_r2[w24].seen` | 单词辨认 · 第 2 试 / 市长 / 回答是否正确 |
| 118 | `q7_r2_target_errors` | 第 2 试答错的目标词数 | `number` | `derived` | 0 | `q7_r2_target_errors` | 第 2 试答错的目标词数 |
| 119 | `q7_r3[w01].seen` | 单词辨认 · 第 3 试 / 猴子 / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w01].seen` | 单词辨认 · 第 3 试 / 猴子 / 回答是否正确 |
| 120 | `q7_r3[w02].seen` | 单词辨认 · 第 3 试 / 寂静（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w02].seen` | 单词辨认 · 第 3 试 / 寂静（目标词） / 回答是否正确 |
| 121 | `q7_r3[w03].seen` | 单词辨认 · 第 3 试 / 岛屿 / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w03].seen` | 单词辨认 · 第 3 试 / 岛屿 / 回答是否正确 |
| 122 | `q7_r3[w04].seen` | 单词辨认 · 第 3 试 / 季节 / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w04].seen` | 单词辨认 · 第 3 试 / 季节 / 回答是否正确 |
| 123 | `q7_r3[w05].seen` | 单词辨认 · 第 3 试 / 黎明（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w05].seen` | 单词辨认 · 第 3 试 / 黎明（目标词） / 回答是否正确 |
| 124 | `q7_r3[w06].seen` | 单词辨认 · 第 3 试 / 针 / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w06].seen` | 单词辨认 · 第 3 试 / 针 / 回答是否正确 |
| 125 | `q7_r3[w07].seen` | 单词辨认 · 第 3 试 / 回声（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w07].seen` | 单词辨认 · 第 3 试 / 回声（目标词） / 回答是否正确 |
| 126 | `q7_r3[w08].seen` | 单词辨认 · 第 3 试 / 牛 / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w08].seen` | 单词辨认 · 第 3 试 / 牛 / 回答是否正确 |
| 127 | `q7_r3[w09].seen` | 单词辨认 · 第 3 试 / 角落（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w09].seen` | 单词辨认 · 第 3 试 / 角落（目标词） / 回答是否正确 |
| 128 | `q7_r3[w10].seen` | 单词辨认 · 第 3 试 / 王国 / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w10].seen` | 单词辨认 · 第 3 试 / 王国 / 回答是否正确 |
| 129 | `q7_r3[w11].seen` | 单词辨认 · 第 3 试 / 老虎（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w11].seen` | 单词辨认 · 第 3 试 / 老虎（目标词） / 回答是否正确 |
| 130 | `q7_r3[w12].seen` | 单词辨认 · 第 3 试 / 物体（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w12].seen` | 单词辨认 · 第 3 试 / 物体（目标词） / 回答是否正确 |
| 131 | `q7_r3[w13].seen` | 单词辨认 · 第 3 试 / 乞丐（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w13].seen` | 单词辨认 · 第 3 试 / 乞丐（目标词） / 回答是否正确 |
| 132 | `q7_r3[w14].seen` | 单词辨认 · 第 3 试 / 喷泉 / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w14].seen` | 单词辨认 · 第 3 试 / 喷泉 / 回答是否正确 |
| 133 | `q7_r3[w15].seen` | 单词辨认 · 第 3 试 / 村庄（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w15].seen` | 单词辨认 · 第 3 试 / 村庄（目标词） / 回答是否正确 |
| 134 | `q7_r3[w16].seen` | 单词辨认 · 第 3 试 / 人民 / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w16].seen` | 单词辨认 · 第 3 试 / 人民 / 回答是否正确 |
| 135 | `q7_r3[w17].seen` | 单词辨认 · 第 3 试 / 猎人 / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w17].seen` | 单词辨认 · 第 3 试 / 猎人 / 回答是否正确 |
| 136 | `q7_r3[w18].seen` | 单词辨认 · 第 3 试 / 前额（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w18].seen` | 单词辨认 · 第 3 试 / 前额（目标词） / 回答是否正确 |
| 137 | `q7_r3[w19].seen` | 单词辨认 · 第 3 试 / 投手 / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w19].seen` | 单词辨认 · 第 3 试 / 投手 / 回答是否正确 |
| 138 | `q7_r3[w20].seen` | 单词辨认 · 第 3 试 / 容器（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w20].seen` | 单词辨认 · 第 3 试 / 容器（目标词） / 回答是否正确 |
| 139 | `q7_r3[w21].seen` | 单词辨认 · 第 3 试 / 女儿（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w21].seen` | 单词辨认 · 第 3 试 / 女儿（目标词） / 回答是否正确 |
| 140 | `q7_r3[w22].seen` | 单词辨认 · 第 3 试 / 勇气（目标词） / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w22].seen` | 单词辨认 · 第 3 试 / 勇气（目标词） / 回答是否正确 |
| 141 | `q7_r3[w23].seen` | 单词辨认 · 第 3 试 / 贝壳 / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w23].seen` | 单词辨认 · 第 3 试 / 贝壳 / 回答是否正确 |
| 142 | `q7_r3[w24].seen` | 单词辨认 · 第 3 试 / 百合 / 回答是否正确 | `choice` | `response` | 0 | `q7_r3[w24].seen` | 单词辨认 · 第 3 试 / 百合 / 回答是否正确 |
| 143 | `q7_r3_target_errors` | 第 3 试答错的目标词数 | `number` | `derived` | 0 | `q7_r3_target_errors` | 第 3 试答错的目标词数 |
| 144 | `q1_score` | 单词回忆 | `number` | `derived` | 1 | `q1_score` | 单词回忆 |
| 145 | `q2_score` | 命名物体或手指 | `number` | `derived` | 0 | `q2_score` | 命名物体或手指 |
| 146 | `q3_score` | 指令 | `number` | `derived` | 0 | `q3_score` | 指令 |
| 147 | `q4_score` | 结构性练习 | `number` | `rating` | 0 | `q4_score` | 结构性练习 |
| 148 | `q5_score` | 意向性练习 | `number` | `derived` | 0 | `q5_score` | 意向性练习 |
| 149 | `q6_score` | 定向力 | `number` | `derived` | 0 | `q6_score` | 定向力 |
| 150 | `q7_score` | 单词辨认 | `number` | `derived` | 0 | `q7_score` | 单词辨认 |
| 151 | `q8_score` | 回忆测验指令 | `number` | `rating` | 0 | `q8_score` | 回忆测验指令 |
| 152 | `q9_score` | 口头语言表达能力 | `number` | `rating` | 0 | `q9_score` | 口头语言表达能力 |
| 153 | `q10_score` | 找词困难 | `number` | `rating` | 0 | `q10_score` | 找词困难 |
| 154 | `q11_score` | 语言理解能力 | `number` | `rating` | 0 | `q11_score` | 语言理解能力 |
| 155 | `q12_score` | 注意力 | `number` | `rating` | 0 | `q12_score` | 注意力 |
| 156 | `total_score` | 总分 | `number` | `derived` | 1 | `total_score` | 总分 |

### handedness · 爱丁堡利手量表（11 字段）

| # | field_code | 字典标签 | 类型 | 用途 | core | internal_code | internal_label |
| ---: | --- | --- | --- | --- | ---: | --- | --- |
| 1 | `movements[write].hand` | 各项动作的用手情况 / 写字 / 用手情况 | `choice` | `response` | 1 | `movements[write].hand` | 各项动作的用手情况 / 写字 / 用手情况 |
| 2 | `movements[draw].hand` | 各项动作的用手情况 / 画画 / 用手情况 | `choice` | `response` | 0 | `movements[draw].hand` | 各项动作的用手情况 / 画画 / 用手情况 |
| 3 | `movements[throw].hand` | 各项动作的用手情况 / 扔东西 / 用手情况 | `choice` | `response` | 0 | `movements[throw].hand` | 各项动作的用手情况 / 扔东西 / 用手情况 |
| 4 | `movements[scissors].hand` | 各项动作的用手情况 / 用剪子 / 用手情况 | `choice` | `response` | 0 | `movements[scissors].hand` | 各项动作的用手情况 / 用剪子 / 用手情况 |
| 5 | `movements[brush].hand` | 各项动作的用手情况 / 刷牙 / 用手情况 | `choice` | `response` | 0 | `movements[brush].hand` | 各项动作的用手情况 / 刷牙 / 用手情况 |
| 6 | `movements[knife].hand` | 各项动作的用手情况 / 用刀子 / 用手情况 | `choice` | `response` | 0 | `movements[knife].hand` | 各项动作的用手情况 / 用刀子 / 用手情况 |
| 7 | `movements[spoon].hand` | 各项动作的用手情况 / 用勺子 / 用手情况 | `choice` | `response` | 0 | `movements[spoon].hand` | 各项动作的用手情况 / 用勺子 / 用手情况 |
| 8 | `movements[comb].hand` | 各项动作的用手情况 / 梳头 / 用手情况 | `choice` | `response` | 0 | `movements[comb].hand` | 各项动作的用手情况 / 梳头 / 用手情况 |
| 9 | `movements[match].hand` | 各项动作的用手情况 / 划火柴 / 用手情况 | `choice` | `response` | 0 | `movements[match].hand` | 各项动作的用手情况 / 划火柴 / 用手情况 |
| 10 | `movements[lid].hand` | 各项动作的用手情况 / 打开瓶盖 / 用手情况 | `choice` | `response` | 0 | `movements[lid].hand` | 各项动作的用手情况 / 打开瓶盖 / 用手情况 |
| 11 | `laterality_index` | 利手指数（量表得分） | `number` | `derived` | 1 | `laterality_index` | 利手指数（量表得分） |

### logical_memory · 逻辑记忆测试（8 字段）

| # | field_code | 字典标签 | 类型 | 用途 | core | internal_code | internal_label |
| ---: | --- | --- | --- | --- | ---: | --- | --- |
| 1 | `immediate_story` | 即时回忆故事单元判定 | `choices` | `response` | 1 | `immediate_story` | 即时回忆故事单元判定 |
| 2 | `immediate_theme` | 即时回忆主题单元判定 | `choices` | `response` | 0 | `immediate_theme` | 即时回忆主题单元判定 |
| 3 | `delayed_story` | 30 分钟后回忆故事单元判定 | `choices` | `response` | 1 | `delayed_story` | 30 分钟后回忆故事单元判定 |
| 4 | `delayed_theme` | 30 分钟后回忆主题单元判定 | `choices` | `response` | 0 | `delayed_theme` | 30 分钟后回忆主题单元判定 |
| 5 | `immediate_story_score` | 即时回忆故事单元得分 | `number` | `derived` | 1 | `immediate_story_score` | 即时回忆故事单元得分 |
| 6 | `immediate_theme_score` | 即时回忆主题单元得分 | `number` | `derived` | 0 | `immediate_theme_score` | 即时回忆主题单元得分 |
| 7 | `delayed_theme_score` | 延迟回忆主题单元得分 | `number` | `derived` | 0 | `delayed_theme_score` | 延迟回忆主题单元得分 |
| 8 | `delayed_result` | 最终得分（30 分钟后正确回忆的故事单元数，满分 25 分） | `number` | `derived` | 1 | `delayed_result` | 最终得分（30 分钟后正确回忆的故事单元数，满分 25 分） |

### stt · 形状连线测验（4 字段）

| # | field_code | 字典标签 | 类型 | 用途 | core | internal_code | internal_label |
| ---: | --- | --- | --- | --- | ---: | --- | --- |
| 1 | `a_practice_elapsed` | A 练习耗时 | `duration` | `response` | 0 | `a_practice_elapsed` | A 练习耗时 |
| 2 | `a_test_elapsed` | A 正式耗时 | `duration` | `response` | 1 | `a_test_elapsed` | A 正式耗时 |
| 3 | `b_practice_elapsed` | B 练习耗时 | `duration` | `response` | 0 | `b_practice_elapsed` | B 练习耗时 |
| 4 | `b_test_elapsed` | B 正式耗时 | `duration` | `response` | 1 | `b_test_elapsed` | B 正式耗时 |

### avlt · 听觉词汇学习测验（AVLT）（41 字段）

| # | field_code | 字典标签 | 类型 | 用途 | core | internal_code | internal_label |
| ---: | --- | --- | --- | --- | ---: | --- | --- |
| 1 | `learning[n1].hits` | 三轮学习 / 第一次学习后回忆 / 回忆出的目标词 | `choices` | `response` | 1 | `learning[n1].hits` | 三轮学习 / 第一次学习后回忆 / 回忆出的目标词 |
| 2 | `learning[n2].hits` | 三轮学习 / 第二次学习后回忆 / 回忆出的目标词 | `choices` | `response` | 0 | `learning[n2].hits` | 三轮学习 / 第二次学习后回忆 / 回忆出的目标词 |
| 3 | `learning[n3].hits` | 三轮学习 / 第三次学习后回忆 / 回忆出的目标词 | `choices` | `response` | 0 | `learning[n3].hits` | 三轮学习 / 第三次学习后回忆 / 回忆出的目标词 |
| 4 | `delayed[n4].hits` | 延迟自由回忆 / 5 分钟回忆 / 回忆出的目标词 | `choices` | `response` | 0 | `delayed[n4].hits` | 延迟自由回忆 / 5 分钟回忆 / 回忆出的目标词 |
| 5 | `delayed[n5].hits` | 延迟自由回忆 / 20 分钟回忆 / 回忆出的目标词 | `choices` | `response` | 0 | `delayed[n5].hits` | 延迟自由回忆 / 20 分钟回忆 / 回忆出的目标词 |
| 6 | `cues[n6_flowers].hits` | 分类提示回忆 / 花朵类 / 回忆出的目标词 | `choices` | `response` | 0 | `cues[n6_flowers].hits` | 分类提示回忆 / 花朵类 / 回忆出的目标词 |
| 7 | `cues[n6_occupations].hits` | 分类提示回忆 / 职业类 / 回忆出的目标词 | `choices` | `response` | 0 | `cues[n6_occupations].hits` | 分类提示回忆 / 职业类 / 回忆出的目标词 |
| 8 | `cues[n6_clothes].hits` | 分类提示回忆 / 服饰类 / 回忆出的目标词 | `choices` | `response` | 0 | `cues[n6_clothes].hits` | 分类提示回忆 / 服饰类 / 回忆出的目标词 |
| 9 | `recognition[l01].answer` | 24 词再认记录 / 士兵 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[l01].answer` | 24 词再认记录 / 士兵 / 患者回答是否读过 |
| 10 | `recognition[r01].answer` | 24 词再认记录 / 长裤 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[r01].answer` | 24 词再认记录 / 长裤 / 患者回答是否读过 |
| 11 | `recognition[l02].answer` | 24 词再认记录 / 纽扣 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[l02].answer` | 24 词再认记录 / 纽扣 / 患者回答是否读过 |
| 12 | `recognition[r02].answer` | 24 词再认记录 / 手套 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[r02].answer` | 24 词再认记录 / 手套 / 患者回答是否读过 |
| 13 | `recognition[l03].answer` | 24 词再认记录 / 百合 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[l03].answer` | 24 词再认记录 / 百合 / 患者回答是否读过 |
| 14 | `recognition[r03].answer` | 24 词再认记录 / 军人 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[r03].answer` | 24 词再认记录 / 军人 / 患者回答是否读过 |
| 15 | `recognition[l04].answer` | 24 词再认记录 / 西装 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[l04].answer` | 24 词再认记录 / 西装 / 患者回答是否读过 |
| 16 | `recognition[r04].answer` | 24 词再认记录 / 海棠 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[r04].answer` | 24 词再认记录 / 海棠 / 患者回答是否读过 |
| 17 | `recognition[l05].answer` | 24 词再认记录 / 耳环 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[l05].answer` | 24 词再认记录 / 耳环 / 患者回答是否读过 |
| 18 | `recognition[r05].answer` | 24 词再认记录 / 杜鹃 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[r05].answer` | 24 词再认记录 / 杜鹃 / 患者回答是否读过 |
| 19 | `recognition[l06].answer` | 24 词再认记录 / 玉兰 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[l06].answer` | 24 词再认记录 / 玉兰 / 患者回答是否读过 |
| 20 | `recognition[r06].answer` | 24 词再认记录 / 木工 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[r06].answer` | 24 词再认记录 / 木工 / 患者回答是否读过 |
| 21 | `recognition[l07].answer` | 24 词再认记录 / 主任 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[l07].answer` | 24 词再认记录 / 主任 / 患者回答是否读过 |
| 22 | `recognition[r07].answer` | 24 词再认记录 / 牡丹 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[r07].answer` | 24 词再认记录 / 牡丹 / 患者回答是否读过 |
| 23 | `recognition[l08].answer` | 24 词再认记录 / 荷花 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[l08].answer` | 24 词再认记录 / 荷花 / 患者回答是否读过 |
| 24 | `recognition[r08].answer` | 24 词再认记录 / 大衣 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[r08].answer` | 24 词再认记录 / 大衣 / 患者回答是否读过 |
| 25 | `recognition[l09].answer` | 24 词再认记录 / 头巾 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[l09].answer` | 24 词再认记录 / 头巾 / 患者回答是否读过 |
| 26 | `recognition[r09].answer` | 24 词再认记录 / 衬衫 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[r09].answer` | 24 词再认记录 / 衬衫 / 患者回答是否读过 |
| 27 | `recognition[l10].answer` | 24 词再认记录 / 司机 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[l10].answer` | 24 词再认记录 / 司机 / 患者回答是否读过 |
| 28 | `recognition[r10].answer` | 24 词再认记录 / 律师 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[r10].answer` | 24 词再认记录 / 律师 / 患者回答是否读过 |
| 29 | `recognition[l11].answer` | 24 词再认记录 / 皮鞋 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[l11].answer` | 24 词再认记录 / 皮鞋 / 患者回答是否读过 |
| 30 | `recognition[r11].answer` | 24 词再认记录 / 校长 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[r11].answer` | 24 词再认记录 / 校长 / 患者回答是否读过 |
| 31 | `recognition[l12].answer` | 24 词再认记录 / 玉米 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[l12].answer` | 24 词再认记录 / 玉米 / 患者回答是否读过 |
| 32 | `recognition[r12].answer` | 24 词再认记录 / 腊梅 / 患者回答是否读过 | `choice` | `response` | 0 | `recognition[r12].answer` | 24 词再认记录 / 腊梅 / 患者回答是否读过 |
| 33 | `n1_correct` | 第一次学习后回忆 · 正确回忆数 | `number` | `derived` | 1 | `n1_correct` | 第一次学习后回忆 · 正确回忆数 |
| 34 | `n2_correct` | 第二次学习后回忆 · 正确回忆数 | `number` | `derived` | 0 | `n2_correct` | 第二次学习后回忆 · 正确回忆数 |
| 35 | `n3_correct` | 第三次学习后回忆 · 正确回忆数 | `number` | `derived` | 0 | `n3_correct` | 第三次学习后回忆 · 正确回忆数 |
| 36 | `n4_correct` | 5 分钟回忆 · 正确回忆数 | `number` | `derived` | 0 | `n4_correct` | 5 分钟回忆 · 正确回忆数 |
| 37 | `n5_correct` | 20 分钟回忆 · 正确回忆数 | `number` | `derived` | 0 | `n5_correct` | 20 分钟回忆 · 正确回忆数 |
| 38 | `n6_correct` | 分类提示回忆合计 | `number` | `derived` | 0 | `n6_correct` | 分类提示回忆合计 |
| 39 | `n7_left` | 再认左栏正确数 | `number` | `derived` | 0 | `n7_left` | 再认左栏正确数 |
| 40 | `n7_right` | 再认右栏正确数 | `number` | `derived` | 0 | `n7_right` | 再认右栏正确数 |
| 41 | `paper_total` | AVLT 表头总分 | `number` | `response` | 1 | `paper_total` | AVLT 表头总分 |

### vft · 动物词语流畅性（5 字段）

| # | field_code | 字典标签 | 类型 | 用途 | core | internal_code | internal_label |
| ---: | --- | --- | --- | --- | ---: | --- | --- |
| 1 | `animals[seconds_01_15].words` | 动物名称原答 / 1–15 秒 / 按口述顺序逐词记录 | `texts` | `response` | 1 | `animals[seconds_01_15].words` | 动物名称原答 / 1–15 秒 / 按口述顺序逐词记录 |
| 2 | `animals[seconds_16_30].words` | 动物名称原答 / 16–30 秒 / 按口述顺序逐词记录 | `texts` | `response` | 1 | `animals[seconds_16_30].words` | 动物名称原答 / 16–30 秒 / 按口述顺序逐词记录 |
| 3 | `animals[seconds_31_45].words` | 动物名称原答 / 31–45 秒 / 按口述顺序逐词记录 | `texts` | `response` | 1 | `animals[seconds_31_45].words` | 动物名称原答 / 31–45 秒 / 按口述顺序逐词记录 |
| 4 | `animals[seconds_46_60].words` | 动物名称原答 / 46–60 秒 / 按口述顺序逐词记录 | `texts` | `response` | 1 | `animals[seconds_46_60].words` | 动物名称原答 / 46–60 秒 / 按口述顺序逐词记录 |
| 5 | `correct_count` | 词语流畅性得分（正确数量） | `number` | `rating` | 1 | `correct_count` | 词语流畅性得分（正确数量） |

### bnt · 波士顿命名测试（BNT）（91 字段）

| # | field_code | 字典标签 | 类型 | 用途 | core | internal_code | internal_label |
| ---: | --- | --- | --- | --- | ---: | --- | --- |
| 1 | `cards[item_01].spontaneous` | 树 · 首次回答 | `text` | `response` | 1 | `cards[item_01].spontaneous` | 树 · 首次回答 |
| 2 | `cards[item_01].semantic_reply` | 树 · 提示后回答 | `text` | `response` | 0 | `cards[item_01].semantic_reply` | 树 · 提示后回答 |
| 3 | `cards[item_01].recognition` | 树 · 辨认 | `choice` | `response` | 0 | `cards[item_01].recognition` | 树 · 辨认 |
| 4 | `cards[item_02].spontaneous` | 笔 · 首次回答 | `text` | `response` | 0 | `cards[item_02].spontaneous` | 笔 · 首次回答 |
| 5 | `cards[item_02].semantic_reply` | 笔 · 提示后回答 | `text` | `response` | 0 | `cards[item_02].semantic_reply` | 笔 · 提示后回答 |
| 6 | `cards[item_02].recognition` | 笔 · 辨认 | `choice` | `response` | 0 | `cards[item_02].recognition` | 笔 · 辨认 |
| 7 | `cards[item_03].spontaneous` | 剪刀 · 首次回答 | `text` | `response` | 0 | `cards[item_03].spontaneous` | 剪刀 · 首次回答 |
| 8 | `cards[item_03].semantic_reply` | 剪刀 · 提示后回答 | `text` | `response` | 0 | `cards[item_03].semantic_reply` | 剪刀 · 提示后回答 |
| 9 | `cards[item_03].recognition` | 剪刀 · 辨认 | `choice` | `response` | 0 | `cards[item_03].recognition` | 剪刀 · 辨认 |
| 10 | `cards[item_04].spontaneous` | 花 · 首次回答 | `text` | `response` | 0 | `cards[item_04].spontaneous` | 花 · 首次回答 |
| 11 | `cards[item_04].semantic_reply` | 花 · 提示后回答 | `text` | `response` | 0 | `cards[item_04].semantic_reply` | 花 · 提示后回答 |
| 12 | `cards[item_04].recognition` | 花 · 辨认 | `choice` | `response` | 0 | `cards[item_04].recognition` | 花 · 辨认 |
| 13 | `cards[item_05].spontaneous` | 锯子 · 首次回答 | `text` | `response` | 0 | `cards[item_05].spontaneous` | 锯子 · 首次回答 |
| 14 | `cards[item_05].semantic_reply` | 锯子 · 提示后回答 | `text` | `response` | 0 | `cards[item_05].semantic_reply` | 锯子 · 提示后回答 |
| 15 | `cards[item_05].recognition` | 锯子 · 辨认 | `choice` | `response` | 0 | `cards[item_05].recognition` | 锯子 · 辨认 |
| 16 | `cards[item_06].spontaneous` | 扫把 · 首次回答 | `text` | `response` | 0 | `cards[item_06].spontaneous` | 扫把 · 首次回答 |
| 17 | `cards[item_06].semantic_reply` | 扫把 · 提示后回答 | `text` | `response` | 0 | `cards[item_06].semantic_reply` | 扫把 · 提示后回答 |
| 18 | `cards[item_06].recognition` | 扫把 · 辨认 | `choice` | `response` | 0 | `cards[item_06].recognition` | 扫把 · 辨认 |
| 19 | `cards[item_07].spontaneous` | 冬菇 · 首次回答 | `text` | `response` | 0 | `cards[item_07].spontaneous` | 冬菇 · 首次回答 |
| 20 | `cards[item_07].semantic_reply` | 冬菇 · 提示后回答 | `text` | `response` | 0 | `cards[item_07].semantic_reply` | 冬菇 · 提示后回答 |
| 21 | `cards[item_07].recognition` | 冬菇 · 辨认 | `choice` | `response` | 0 | `cards[item_07].recognition` | 冬菇 · 辨认 |
| 22 | `cards[item_08].spontaneous` | 衣架 · 首次回答 | `text` | `response` | 0 | `cards[item_08].spontaneous` | 衣架 · 首次回答 |
| 23 | `cards[item_08].semantic_reply` | 衣架 · 提示后回答 | `text` | `response` | 0 | `cards[item_08].semantic_reply` | 衣架 · 提示后回答 |
| 24 | `cards[item_08].recognition` | 衣架 · 辨认 | `choice` | `response` | 0 | `cards[item_08].recognition` | 衣架 · 辨认 |
| 25 | `cards[item_09].spontaneous` | 轮椅 · 首次回答 | `text` | `response` | 0 | `cards[item_09].spontaneous` | 轮椅 · 首次回答 |
| 26 | `cards[item_09].semantic_reply` | 轮椅 · 提示后回答 | `text` | `response` | 0 | `cards[item_09].semantic_reply` | 轮椅 · 提示后回答 |
| 27 | `cards[item_09].recognition` | 轮椅 · 辨认 | `choice` | `response` | 0 | `cards[item_09].recognition` | 轮椅 · 辨认 |
| 28 | `cards[item_10].spontaneous` | 骆驼 · 首次回答 | `text` | `response` | 0 | `cards[item_10].spontaneous` | 骆驼 · 首次回答 |
| 29 | `cards[item_10].semantic_reply` | 骆驼 · 提示后回答 | `text` | `response` | 0 | `cards[item_10].semantic_reply` | 骆驼 · 提示后回答 |
| 30 | `cards[item_10].recognition` | 骆驼 · 辨认 | `choice` | `response` | 0 | `cards[item_10].recognition` | 骆驼 · 辨认 |
| 31 | `cards[item_11].spontaneous` | 羽毛球拍 · 首次回答 | `text` | `response` | 0 | `cards[item_11].spontaneous` | 羽毛球拍 · 首次回答 |
| 32 | `cards[item_11].semantic_reply` | 羽毛球拍 · 提示后回答 | `text` | `response` | 0 | `cards[item_11].semantic_reply` | 羽毛球拍 · 提示后回答 |
| 33 | `cards[item_11].recognition` | 羽毛球拍 · 辨认 | `choice` | `response` | 0 | `cards[item_11].recognition` | 羽毛球拍 · 辨认 |
| 34 | `cards[item_12].spontaneous` | 蜗牛 · 首次回答 | `text` | `response` | 0 | `cards[item_12].spontaneous` | 蜗牛 · 首次回答 |
| 35 | `cards[item_12].semantic_reply` | 蜗牛 · 提示后回答 | `text` | `response` | 0 | `cards[item_12].semantic_reply` | 蜗牛 · 提示后回答 |
| 36 | `cards[item_12].recognition` | 蜗牛 · 辨认 | `choice` | `response` | 0 | `cards[item_12].recognition` | 蜗牛 · 辨认 |
| 37 | `cards[item_13].spontaneous` | 海马 · 首次回答 | `text` | `response` | 0 | `cards[item_13].spontaneous` | 海马 · 首次回答 |
| 38 | `cards[item_13].semantic_reply` | 海马 · 提示后回答 | `text` | `response` | 0 | `cards[item_13].semantic_reply` | 海马 · 提示后回答 |
| 39 | `cards[item_13].recognition` | 海马 · 辨认 | `choice` | `response` | 0 | `cards[item_13].recognition` | 海马 · 辨认 |
| 40 | `cards[item_14].spontaneous` | 飞标 · 首次回答 | `text` | `response` | 0 | `cards[item_14].spontaneous` | 飞标 · 首次回答 |
| 41 | `cards[item_14].semantic_reply` | 飞标 · 提示后回答 | `text` | `response` | 0 | `cards[item_14].semantic_reply` | 飞标 · 提示后回答 |
| 42 | `cards[item_14].recognition` | 飞标 · 辨认 | `choice` | `response` | 0 | `cards[item_14].recognition` | 飞标 · 辨认 |
| 43 | `cards[item_15].spontaneous` | 口琴 · 首次回答 | `text` | `response` | 0 | `cards[item_15].spontaneous` | 口琴 · 首次回答 |
| 44 | `cards[item_15].semantic_reply` | 口琴 · 提示后回答 | `text` | `response` | 0 | `cards[item_15].semantic_reply` | 口琴 · 提示后回答 |
| 45 | `cards[item_15].recognition` | 口琴 · 辨认 | `choice` | `response` | 0 | `cards[item_15].recognition` | 口琴 · 辨认 |
| 46 | `cards[item_16].spontaneous` | 犀牛 · 首次回答 | `text` | `response` | 0 | `cards[item_16].spontaneous` | 犀牛 · 首次回答 |
| 47 | `cards[item_16].semantic_reply` | 犀牛 · 提示后回答 | `text` | `response` | 0 | `cards[item_16].semantic_reply` | 犀牛 · 提示后回答 |
| 48 | `cards[item_16].recognition` | 犀牛 · 辨认 | `choice` | `response` | 0 | `cards[item_16].recognition` | 犀牛 · 辨认 |
| 49 | `cards[item_17].spontaneous` | 冰屋 · 首次回答 | `text` | `response` | 0 | `cards[item_17].spontaneous` | 冰屋 · 首次回答 |
| 50 | `cards[item_17].semantic_reply` | 冰屋 · 提示后回答 | `text` | `response` | 0 | `cards[item_17].semantic_reply` | 冰屋 · 提示后回答 |
| 51 | `cards[item_17].recognition` | 冰屋 · 辨认 | `choice` | `response` | 0 | `cards[item_17].recognition` | 冰屋 · 辨认 |
| 52 | `cards[item_18].spontaneous` | 仙人掌 · 首次回答 | `text` | `response` | 0 | `cards[item_18].spontaneous` | 仙人掌 · 首次回答 |
| 53 | `cards[item_18].semantic_reply` | 仙人掌 · 提示后回答 | `text` | `response` | 0 | `cards[item_18].semantic_reply` | 仙人掌 · 提示后回答 |
| 54 | `cards[item_18].recognition` | 仙人掌 · 辨认 | `choice` | `response` | 0 | `cards[item_18].recognition` | 仙人掌 · 辨认 |
| 55 | `cards[item_19].spontaneous` | 扶手电梯 · 首次回答 | `text` | `response` | 0 | `cards[item_19].spontaneous` | 扶手电梯 · 首次回答 |
| 56 | `cards[item_19].semantic_reply` | 扶手电梯 · 提示后回答 | `text` | `response` | 0 | `cards[item_19].semantic_reply` | 扶手电梯 · 提示后回答 |
| 57 | `cards[item_19].recognition` | 扶手电梯 · 辨认 | `choice` | `response` | 0 | `cards[item_19].recognition` | 扶手电梯 · 辨认 |
| 58 | `cards[item_20].spontaneous` | 竖琴 · 首次回答 | `text` | `response` | 0 | `cards[item_20].spontaneous` | 竖琴 · 首次回答 |
| 59 | `cards[item_20].semantic_reply` | 竖琴 · 提示后回答 | `text` | `response` | 0 | `cards[item_20].semantic_reply` | 竖琴 · 提示后回答 |
| 60 | `cards[item_20].recognition` | 竖琴 · 辨认 | `choice` | `response` | 0 | `cards[item_20].recognition` | 竖琴 · 辨认 |
| 61 | `cards[item_21].spontaneous` | 听诊器 · 首次回答 | `text` | `response` | 0 | `cards[item_21].spontaneous` | 听诊器 · 首次回答 |
| 62 | `cards[item_21].semantic_reply` | 听诊器 · 提示后回答 | `text` | `response` | 0 | `cards[item_21].semantic_reply` | 听诊器 · 提示后回答 |
| 63 | `cards[item_21].recognition` | 听诊器 · 辨认 | `choice` | `response` | 0 | `cards[item_21].recognition` | 听诊器 · 辨认 |
| 64 | `cards[item_22].spontaneous` | 金字塔 · 首次回答 | `text` | `response` | 0 | `cards[item_22].spontaneous` | 金字塔 · 首次回答 |
| 65 | `cards[item_22].semantic_reply` | 金字塔 · 提示后回答 | `text` | `response` | 0 | `cards[item_22].semantic_reply` | 金字塔 · 提示后回答 |
| 66 | `cards[item_22].recognition` | 金字塔 · 辨认 | `choice` | `response` | 0 | `cards[item_22].recognition` | 金字塔 · 辨认 |
| 67 | `cards[item_23].spontaneous` | 漏斗 · 首次回答 | `text` | `response` | 0 | `cards[item_23].spontaneous` | 漏斗 · 首次回答 |
| 68 | `cards[item_23].semantic_reply` | 漏斗 · 提示后回答 | `text` | `response` | 0 | `cards[item_23].semantic_reply` | 漏斗 · 提示后回答 |
| 69 | `cards[item_23].recognition` | 漏斗 · 辨认 | `choice` | `response` | 0 | `cards[item_23].recognition` | 漏斗 · 辨认 |
| 70 | `cards[item_24].spontaneous` | 手风琴 · 首次回答 | `text` | `response` | 0 | `cards[item_24].spontaneous` | 手风琴 · 首次回答 |
| 71 | `cards[item_24].semantic_reply` | 手风琴 · 提示后回答 | `text` | `response` | 0 | `cards[item_24].semantic_reply` | 手风琴 · 提示后回答 |
| 72 | `cards[item_24].recognition` | 手风琴 · 辨认 | `choice` | `response` | 0 | `cards[item_24].recognition` | 手风琴 · 辨认 |
| 73 | `cards[item_25].spontaneous` | 圆规 · 首次回答 | `text` | `response` | 0 | `cards[item_25].spontaneous` | 圆规 · 首次回答 |
| 74 | `cards[item_25].semantic_reply` | 圆规 · 提示后回答 | `text` | `response` | 0 | `cards[item_25].semantic_reply` | 圆规 · 提示后回答 |
| 75 | `cards[item_25].recognition` | 圆规 · 辨认 | `choice` | `response` | 0 | `cards[item_25].recognition` | 圆规 · 辨认 |
| 76 | `cards[item_26].spontaneous` | 三脚架 · 首次回答 | `text` | `response` | 0 | `cards[item_26].spontaneous` | 三脚架 · 首次回答 |
| 77 | `cards[item_26].semantic_reply` | 三脚架 · 提示后回答 | `text` | `response` | 0 | `cards[item_26].semantic_reply` | 三脚架 · 提示后回答 |
| 78 | `cards[item_26].recognition` | 三脚架 · 辨认 | `choice` | `response` | 0 | `cards[item_26].recognition` | 三脚架 · 辨认 |
| 79 | `cards[item_27].spontaneous` | 钳 · 首次回答 | `text` | `response` | 0 | `cards[item_27].spontaneous` | 钳 · 首次回答 |
| 80 | `cards[item_27].semantic_reply` | 钳 · 提示后回答 | `text` | `response` | 0 | `cards[item_27].semantic_reply` | 钳 · 提示后回答 |
| 81 | `cards[item_27].recognition` | 钳 · 辨认 | `choice` | `response` | 0 | `cards[item_27].recognition` | 钳 · 辨认 |
| 82 | `cards[item_28].spontaneous` | 花棚 · 首次回答 | `text` | `response` | 0 | `cards[item_28].spontaneous` | 花棚 · 首次回答 |
| 83 | `cards[item_28].semantic_reply` | 花棚 · 提示后回答 | `text` | `response` | 0 | `cards[item_28].semantic_reply` | 花棚 · 提示后回答 |
| 84 | `cards[item_28].recognition` | 花棚 · 辨认 | `choice` | `response` | 0 | `cards[item_28].recognition` | 花棚 · 辨认 |
| 85 | `cards[item_29].spontaneous` | 量角器 · 首次回答 | `text` | `response` | 0 | `cards[item_29].spontaneous` | 量角器 · 首次回答 |
| 86 | `cards[item_29].semantic_reply` | 量角器 · 提示后回答 | `text` | `response` | 0 | `cards[item_29].semantic_reply` | 量角器 · 提示后回答 |
| 87 | `cards[item_29].recognition` | 量角器 · 辨认 | `choice` | `response` | 0 | `cards[item_29].recognition` | 量角器 · 辨认 |
| 88 | `cards[item_30].spontaneous` | 算盘 · 首次回答 | `text` | `response` | 0 | `cards[item_30].spontaneous` | 算盘 · 首次回答 |
| 89 | `cards[item_30].semantic_reply` | 算盘 · 提示后回答 | `text` | `response` | 0 | `cards[item_30].semantic_reply` | 算盘 · 提示后回答 |
| 90 | `cards[item_30].recognition` | 算盘 · 辨认 | `choice` | `response` | 0 | `cards[item_30].recognition` | 算盘 · 辨认 |
| 91 | `total` | 命名总分 | `number` | `derived` | 1 | `total` | 命名总分 |

### mes · 记忆与执行功能量表（MES）（28 字段）

| # | field_code | 字典标签 | 类型 | 用途 | core | internal_code | internal_label |
| ---: | --- | --- | --- | --- | ---: | --- | --- |
| 1 | `learning[n1].points` | 三轮句子学习 / 第 1 轮正确要点 / 正确要点 | `choices` | `response` | 1 | `learning[n1].points` | 三轮句子学习 / 第 1 轮正确要点 / 正确要点 |
| 2 | `learning[n2].points` | 三轮句子学习 / 第 2 轮正确要点 / 正确要点 | `choices` | `response` | 0 | `learning[n2].points` | 三轮句子学习 / 第 2 轮正确要点 / 正确要点 |
| 3 | `learning[n3].points` | 三轮句子学习 / 第 3 轮正确要点 / 正确要点 | `choices` | `response` | 0 | `learning[n3].points` | 三轮句子学习 / 第 3 轮正确要点 / 正确要点 |
| 4 | `kitchen_words` | 30 秒内的全部原答 | `texts` | `response` | 0 | `kitchen_words` | 30 秒内的全部原答 |
| 5 | `kitchen_score` | 厨房词语流畅性得分 | `number` | `response` | 0 | `kitchen_score` | 厨房词语流畅性得分 |
| 6 | `conflict_errors` | 矛盾刺激错误位置 | `choices` | `response` | 0 | `conflict_errors` | 矛盾刺激错误位置 |
| 7 | `short_points` | 第 4 次回忆正确要点 | `choices` | `response` | 0 | `short_points` | 第 4 次回忆正确要点 |
| 8 | `stop_errors` | 敲／不敲错误位置 | `choices` | `response` | 0 | `stop_errors` | 敲／不敲错误位置 |
| 9 | `long_points` | 第 5 次回忆正确要点 | `choices` | `response` | 0 | `long_points` | 第 5 次回忆正确要点 |
| 10 | `n1_score` | 第 1 轮学习得分 | `number` | `derived` | 1 | `n1_score` | 第 1 轮学习得分 |
| 11 | `n2_score` | 第 2 轮学习得分 | `number` | `derived` | 0 | `n2_score` | 第 2 轮学习得分 |
| 12 | `n3_score` | 第 3 轮学习得分 | `number` | `derived` | 0 | `n3_score` | 第 3 轮学习得分 |
| 13 | `conflict_score` | 矛盾刺激得分 | `number` | `derived` | 0 | `conflict_score` | 矛盾刺激得分 |
| 14 | `short_score` | 短延迟回忆得分 | `number` | `derived` | 0 | `short_score` | 短延迟回忆得分 |
| 15 | `touch_right_score` | 拇指连续触四指尖（右手）得分 | `number` | `derived` | 0 | `touch_right_score` | 拇指连续触四指尖（右手）得分 |
| 16 | `touch_left_score` | 拇指连续触四指尖（左手）得分 | `number` | `derived` | 0 | `touch_left_score` | 拇指连续触四指尖（左手）得分 |
| 17 | `scissors_right_score` | 剪刀状（右手）得分 | `number` | `derived` | 0 | `scissors_right_score` | 剪刀状（右手）得分 |
| 18 | `scissors_left_score` | 剪刀状（左手）得分 | `number` | `derived` | 0 | `scissors_left_score` | 剪刀状（左手）得分 |
| 19 | `tube_right_score` | 眼前—同侧耳—嘴前（右手）得分 | `number` | `derived` | 0 | `tube_right_score` | 眼前—同侧耳—嘴前（右手）得分 |
| 20 | `tube_left_score` | 眼前—同侧耳—嘴前（左手）得分 | `number` | `derived` | 0 | `tube_left_score` | 眼前—同侧耳—嘴前（左手）得分 |
| 21 | `cross_right_score` | 画十字（右手）得分 | `number` | `derived` | 0 | `cross_right_score` | 画十字（右手）得分 |
| 22 | `cross_left_score` | 画十字（左手）得分 | `number` | `derived` | 0 | `cross_left_score` | 画十字（左手）得分 |
| 23 | `fist_right_score` | 握拳—掌缘—平放（右手）得分 | `number` | `derived` | 0 | `fist_right_score` | 握拳—掌缘—平放（右手）得分 |
| 24 | `fist_left_score` | 握拳—掌缘—平放（左手）得分 | `number` | `derived` | 0 | `fist_left_score` | 握拳—掌缘—平放（左手）得分 |
| 25 | `gestures_score` | 左右手动作小计 | `number` | `derived` | 0 | `gestures_score` | 左右手动作小计 |
| 26 | `stop_score` | 敲／不敲得分 | `number` | `derived` | 0 | `stop_score` | 敲／不敲得分 |
| 27 | `long_score` | 长延迟回忆得分 | `number` | `derived` | 0 | `long_score` | 长延迟回忆得分 |
| 28 | `total_score` | MES 总分 | `number` | `derived` | 1 | `total_score` | MES 总分 |

### faq · 功能活动问卷（FAQ）（14 字段）

| # | field_code | 字典标签 | 类型 | 用途 | core | internal_code | internal_label |
| ---: | --- | --- | --- | --- | ---: | --- | --- |
| 1 | `informant_present` | 知情者是否在现场？ | `choice` | `response` | 0 | `informant_present` | 知情者是否在现场？ |
| 2 | `informant_relation` | 知情者与患者的关系 | `choice` | `response` | 0 | `informant_relation` | 知情者与患者的关系 |
| 3 | `informant_relation_other` | 请填写知情者与患者的具体关系 | `text` | `response` | 0 | `informant_relation_other` | 请填写知情者与患者的具体关系 |
| 4 | `q1` | 使用电话或手机 | `choice` | `response` | 1 | `q1` | 使用电话或手机 |
| 5 | `q2` | 整理家庭物品井井有条、不凌乱 | `choice` | `response` | 0 | `q2` | 整理家庭物品井井有条、不凌乱 |
| 6 | `q3` | 自行购物（如购买衣服、食品及家庭用品） | `choice` | `response` | 0 | `q3` | 自行购物（如购买衣服、食品及家庭用品） |
| 7 | `q4` | 参加需技巧性的游戏或活动（如：打扑克、下棋、打麻将、绘画、摄影、集邮、书法、木工） | `choice` | `response` | 0 | `q4` | 参加需技巧性的游戏或活动（如：打扑克、下棋、打麻将、绘画、摄影、集邮、书法、木工） |
| 8 | `q5` | 使用各种电器（如电视、空调、微波炉、电饭煲） | `choice` | `response` | 0 | `q5` | 使用各种电器（如电视、空调、微波炉、电饭煲） |
| 9 | `q6` | 准备和烧一顿饭菜（包括加工蔬菜、使用炉子、调味品用量恰当） | `choice` | `response` | 0 | `q6` | 准备和烧一顿饭菜（包括加工蔬菜、使用炉子、调味品用量恰当） |
| 10 | `q7` | 关心和了解新鲜事物（国家大事或邻居中发生的重要事情） | `choice` | `response` | 0 | `q7` | 关心和了解新鲜事物（国家大事或邻居中发生的重要事情） |
| 11 | `q8` | 持续一小时以上注意力集中地看电视或小说，或收听收音机并能理解、评论或讨论其内容 | `choice` | `response` | 0 | `q8` | 持续一小时以上注意力集中地看电视或小说，或收听收音机并能理解、评论或讨论其内容 |
| 12 | `q9` | 记得重要的时间点（如领退休金日期、按时服药、接送幼儿等） | `choice` | `response` | 0 | `q9` | 记得重要的时间点（如领退休金日期、按时服药、接送幼儿等） |
| 13 | `q10` | 独自外出活动或走亲访友（指较远距离、如相当于三站公共车辆的距离） | `choice` | `response` | 0 | `q10` | 独自外出活动或走亲访友（指较远距离、如相当于三站公共车辆的距离） |
| 14 | `total` | 总分 | `number` | `derived` | 1 | `total` | 总分 |

### npi · 神经精神量表（NPI）（64 字段）

| # | field_code | 字典标签 | 类型 | 用途 | core | internal_code | internal_label |
| ---: | --- | --- | --- | --- | ---: | --- | --- |
| 1 | `informant_relation` | 知情者与患者的关系 | `choice` | `response` | 0 | `informant_relation` | 知情者与患者的关系 |
| 2 | `informant_relation_other` | 其他知情者关系 | `text` | `response` | 0 | `informant_relation_other` | 其他知情者关系 |
| 3 | `symptoms[q1].present` | 近一个月的行为变化 / 妄想：（错误的观念如：认为别人偷他/她的东西？怀疑有人害他？怀疑配偶不忠？怀疑要遗弃他？） / 有无 | `choice` | `response` | 1 | `symptoms[q1].present` | 近一个月的行为变化 / 妄想：（错误的观念如：认为别人偷他/她的东西？怀疑有人害他？怀疑配偶不忠？怀疑要遗弃他？） / 有无 |
| 4 | `symptoms[q1].frequency` | 近一个月的行为变化 / 妄想：（错误的观念如：认为别人偷他/她的东西？怀疑有人害他？怀疑配偶不忠？怀疑要遗弃他？） / 发生频率 | `number` | `response` | 0 | `symptoms[q1].frequency` | 近一个月的行为变化 / 妄想：（错误的观念如：认为别人偷他/她的东西？怀疑有人害他？怀疑配偶不忠？怀疑要遗弃他？） / 发生频率 |
| 5 | `symptoms[q1].severity` | 近一个月的行为变化 / 妄想：（错误的观念如：认为别人偷他/她的东西？怀疑有人害他？怀疑配偶不忠？怀疑要遗弃他？） / 严重度 | `number` | `response` | 0 | `symptoms[q1].severity` | 近一个月的行为变化 / 妄想：（错误的观念如：认为别人偷他/她的东西？怀疑有人害他？怀疑配偶不忠？怀疑要遗弃他？） / 严重度 |
| 6 | `symptoms[q1].product` | 近一个月的行为变化 / 妄想：（错误的观念如：认为别人偷他/她的东西？怀疑有人害他？怀疑配偶不忠？怀疑要遗弃他？） / 发生频率×严重度 | `number` | `derived` | 0 | `symptoms[q1].product` | 近一个月的行为变化 / 妄想：（错误的观念如：认为别人偷他/她的东西？怀疑有人害他？怀疑配偶不忠？怀疑要遗弃他？） / 发生频率×严重度 |
| 7 | `symptoms[q1].distress` | 近一个月的行为变化 / 妄想：（错误的观念如：认为别人偷他/她的东西？怀疑有人害他？怀疑配偶不忠？怀疑要遗弃他？） / 痛苦度 | `number` | `response` | 0 | `symptoms[q1].distress` | 近一个月的行为变化 / 妄想：（错误的观念如：认为别人偷他/她的东西？怀疑有人害他？怀疑配偶不忠？怀疑要遗弃他？） / 痛苦度 |
| 8 | `symptoms[q2].present` | 近一个月的行为变化 / 幻觉：（视幻觉或听幻觉？看到或听到不存在的东西或声音？和实际不存在的人说话？） / 有无 | `choice` | `response` | 0 | `symptoms[q2].present` | 近一个月的行为变化 / 幻觉：（视幻觉或听幻觉？看到或听到不存在的东西或声音？和实际不存在的人说话？） / 有无 |
| 9 | `symptoms[q2].frequency` | 近一个月的行为变化 / 幻觉：（视幻觉或听幻觉？看到或听到不存在的东西或声音？和实际不存在的人说话？） / 发生频率 | `number` | `response` | 0 | `symptoms[q2].frequency` | 近一个月的行为变化 / 幻觉：（视幻觉或听幻觉？看到或听到不存在的东西或声音？和实际不存在的人说话？） / 发生频率 |
| 10 | `symptoms[q2].severity` | 近一个月的行为变化 / 幻觉：（视幻觉或听幻觉？看到或听到不存在的东西或声音？和实际不存在的人说话？） / 严重度 | `number` | `response` | 0 | `symptoms[q2].severity` | 近一个月的行为变化 / 幻觉：（视幻觉或听幻觉？看到或听到不存在的东西或声音？和实际不存在的人说话？） / 严重度 |
| 11 | `symptoms[q2].product` | 近一个月的行为变化 / 幻觉：（视幻觉或听幻觉？看到或听到不存在的东西或声音？和实际不存在的人说话？） / 发生频率×严重度 | `number` | `derived` | 0 | `symptoms[q2].product` | 近一个月的行为变化 / 幻觉：（视幻觉或听幻觉？看到或听到不存在的东西或声音？和实际不存在的人说话？） / 发生频率×严重度 |
| 12 | `symptoms[q2].distress` | 近一个月的行为变化 / 幻觉：（视幻觉或听幻觉？看到或听到不存在的东西或声音？和实际不存在的人说话？） / 痛苦度 | `number` | `response` | 0 | `symptoms[q2].distress` | 近一个月的行为变化 / 幻觉：（视幻觉或听幻觉？看到或听到不存在的东西或声音？和实际不存在的人说话？） / 痛苦度 |
| 13 | `symptoms[q3].present` | 近一个月的行为变化 / 激越/攻击性：（拒绝别人的帮助？难以驾驭？固执？向别人大喊大叫？大骂别人？） / 有无 | `choice` | `response` | 0 | `symptoms[q3].present` | 近一个月的行为变化 / 激越/攻击性：（拒绝别人的帮助？难以驾驭？固执？向别人大喊大叫？大骂别人？） / 有无 |
| 14 | `symptoms[q3].frequency` | 近一个月的行为变化 / 激越/攻击性：（拒绝别人的帮助？难以驾驭？固执？向别人大喊大叫？大骂别人？） / 发生频率 | `number` | `response` | 0 | `symptoms[q3].frequency` | 近一个月的行为变化 / 激越/攻击性：（拒绝别人的帮助？难以驾驭？固执？向别人大喊大叫？大骂别人？） / 发生频率 |
| 15 | `symptoms[q3].severity` | 近一个月的行为变化 / 激越/攻击性：（拒绝别人的帮助？难以驾驭？固执？向别人大喊大叫？大骂别人？） / 严重度 | `number` | `response` | 0 | `symptoms[q3].severity` | 近一个月的行为变化 / 激越/攻击性：（拒绝别人的帮助？难以驾驭？固执？向别人大喊大叫？大骂别人？） / 严重度 |
| 16 | `symptoms[q3].product` | 近一个月的行为变化 / 激越/攻击性：（拒绝别人的帮助？难以驾驭？固执？向别人大喊大叫？大骂别人？） / 发生频率×严重度 | `number` | `derived` | 0 | `symptoms[q3].product` | 近一个月的行为变化 / 激越/攻击性：（拒绝别人的帮助？难以驾驭？固执？向别人大喊大叫？大骂别人？） / 发生频率×严重度 |
| 17 | `symptoms[q3].distress` | 近一个月的行为变化 / 激越/攻击性：（拒绝别人的帮助？难以驾驭？固执？向别人大喊大叫？大骂别人？） / 痛苦度 | `number` | `response` | 0 | `symptoms[q3].distress` | 近一个月的行为变化 / 激越/攻击性：（拒绝别人的帮助？难以驾驭？固执？向别人大喊大叫？大骂别人？） / 痛苦度 |
| 18 | `symptoms[q4].present` | 近一个月的行为变化 / 抑郁/心境恶劣：（说或表现出伤心或情绪低落？哭泣？） / 有无 | `choice` | `response` | 0 | `symptoms[q4].present` | 近一个月的行为变化 / 抑郁/心境恶劣：（说或表现出伤心或情绪低落？哭泣？） / 有无 |
| 19 | `symptoms[q4].frequency` | 近一个月的行为变化 / 抑郁/心境恶劣：（说或表现出伤心或情绪低落？哭泣？） / 发生频率 | `number` | `response` | 0 | `symptoms[q4].frequency` | 近一个月的行为变化 / 抑郁/心境恶劣：（说或表现出伤心或情绪低落？哭泣？） / 发生频率 |
| 20 | `symptoms[q4].severity` | 近一个月的行为变化 / 抑郁/心境恶劣：（说或表现出伤心或情绪低落？哭泣？） / 严重度 | `number` | `response` | 0 | `symptoms[q4].severity` | 近一个月的行为变化 / 抑郁/心境恶劣：（说或表现出伤心或情绪低落？哭泣？） / 严重度 |
| 21 | `symptoms[q4].product` | 近一个月的行为变化 / 抑郁/心境恶劣：（说或表现出伤心或情绪低落？哭泣？） / 发生频率×严重度 | `number` | `derived` | 0 | `symptoms[q4].product` | 近一个月的行为变化 / 抑郁/心境恶劣：（说或表现出伤心或情绪低落？哭泣？） / 发生频率×严重度 |
| 22 | `symptoms[q4].distress` | 近一个月的行为变化 / 抑郁/心境恶劣：（说或表现出伤心或情绪低落？哭泣？） / 痛苦度 | `number` | `response` | 0 | `symptoms[q4].distress` | 近一个月的行为变化 / 抑郁/心境恶劣：（说或表现出伤心或情绪低落？哭泣？） / 痛苦度 |
| 23 | `symptoms[q5].present` | 近一个月的行为变化 / 焦虑：（与照料者分开后不安？精神紧张的表现如呼吸急促、叹气、不能放松或感觉紧张？对将来的事情担心？） / 有无 | `choice` | `response` | 0 | `symptoms[q5].present` | 近一个月的行为变化 / 焦虑：（与照料者分开后不安？精神紧张的表现如呼吸急促、叹气、不能放松或感觉紧张？对将来的事情担心？） / 有无 |
| 24 | `symptoms[q5].frequency` | 近一个月的行为变化 / 焦虑：（与照料者分开后不安？精神紧张的表现如呼吸急促、叹气、不能放松或感觉紧张？对将来的事情担心？） / 发生频率 | `number` | `response` | 0 | `symptoms[q5].frequency` | 近一个月的行为变化 / 焦虑：（与照料者分开后不安？精神紧张的表现如呼吸急促、叹气、不能放松或感觉紧张？对将来的事情担心？） / 发生频率 |
| 25 | `symptoms[q5].severity` | 近一个月的行为变化 / 焦虑：（与照料者分开后不安？精神紧张的表现如呼吸急促、叹气、不能放松或感觉紧张？对将来的事情担心？） / 严重度 | `number` | `response` | 0 | `symptoms[q5].severity` | 近一个月的行为变化 / 焦虑：（与照料者分开后不安？精神紧张的表现如呼吸急促、叹气、不能放松或感觉紧张？对将来的事情担心？） / 严重度 |
| 26 | `symptoms[q5].product` | 近一个月的行为变化 / 焦虑：（与照料者分开后不安？精神紧张的表现如呼吸急促、叹气、不能放松或感觉紧张？对将来的事情担心？） / 发生频率×严重度 | `number` | `derived` | 0 | `symptoms[q5].product` | 近一个月的行为变化 / 焦虑：（与照料者分开后不安？精神紧张的表现如呼吸急促、叹气、不能放松或感觉紧张？对将来的事情担心？） / 发生频率×严重度 |
| 27 | `symptoms[q5].distress` | 近一个月的行为变化 / 焦虑：（与照料者分开后不安？精神紧张的表现如呼吸急促、叹气、不能放松或感觉紧张？对将来的事情担心？） / 痛苦度 | `number` | `response` | 0 | `symptoms[q5].distress` | 近一个月的行为变化 / 焦虑：（与照料者分开后不安？精神紧张的表现如呼吸急促、叹气、不能放松或感觉紧张？对将来的事情担心？） / 痛苦度 |
| 28 | `symptoms[q6].present` | 近一个月的行为变化 / 情感高涨/欣快：（过于高兴、感觉过于良好？对别人的并不觉得有趣的事情感到幽默并开怀大笑？与情景场合不符的欢乐？） / 有无 | `choice` | `response` | 0 | `symptoms[q6].present` | 近一个月的行为变化 / 情感高涨/欣快：（过于高兴、感觉过于良好？对别人的并不觉得有趣的事情感到幽默并开怀大笑？与情景场合不符的欢乐？） / 有无 |
| 29 | `symptoms[q6].frequency` | 近一个月的行为变化 / 情感高涨/欣快：（过于高兴、感觉过于良好？对别人的并不觉得有趣的事情感到幽默并开怀大笑？与情景场合不符的欢乐？） / 发生频率 | `number` | `response` | 0 | `symptoms[q6].frequency` | 近一个月的行为变化 / 情感高涨/欣快：（过于高兴、感觉过于良好？对别人的并不觉得有趣的事情感到幽默并开怀大笑？与情景场合不符的欢乐？） / 发生频率 |
| 30 | `symptoms[q6].severity` | 近一个月的行为变化 / 情感高涨/欣快：（过于高兴、感觉过于良好？对别人的并不觉得有趣的事情感到幽默并开怀大笑？与情景场合不符的欢乐？） / 严重度 | `number` | `response` | 0 | `symptoms[q6].severity` | 近一个月的行为变化 / 情感高涨/欣快：（过于高兴、感觉过于良好？对别人的并不觉得有趣的事情感到幽默并开怀大笑？与情景场合不符的欢乐？） / 严重度 |
| 31 | `symptoms[q6].product` | 近一个月的行为变化 / 情感高涨/欣快：（过于高兴、感觉过于良好？对别人的并不觉得有趣的事情感到幽默并开怀大笑？与情景场合不符的欢乐？） / 发生频率×严重度 | `number` | `derived` | 0 | `symptoms[q6].product` | 近一个月的行为变化 / 情感高涨/欣快：（过于高兴、感觉过于良好？对别人的并不觉得有趣的事情感到幽默并开怀大笑？与情景场合不符的欢乐？） / 发生频率×严重度 |
| 32 | `symptoms[q6].distress` | 近一个月的行为变化 / 情感高涨/欣快：（过于高兴、感觉过于良好？对别人的并不觉得有趣的事情感到幽默并开怀大笑？与情景场合不符的欢乐？） / 痛苦度 | `number` | `response` | 0 | `symptoms[q6].distress` | 近一个月的行为变化 / 情感高涨/欣快：（过于高兴、感觉过于良好？对别人的并不觉得有趣的事情感到幽默并开怀大笑？与情景场合不符的欢乐？） / 痛苦度 |
| 33 | `symptoms[q7].present` | 近一个月的行为变化 / 情感淡漠：（对以前感兴趣的活动丧失兴趣？对别人的活动和计划漠不关心？自发活动比以前少？） / 有无 | `choice` | `response` | 0 | `symptoms[q7].present` | 近一个月的行为变化 / 情感淡漠：（对以前感兴趣的活动丧失兴趣？对别人的活动和计划漠不关心？自发活动比以前少？） / 有无 |
| 34 | `symptoms[q7].frequency` | 近一个月的行为变化 / 情感淡漠：（对以前感兴趣的活动丧失兴趣？对别人的活动和计划漠不关心？自发活动比以前少？） / 发生频率 | `number` | `response` | 0 | `symptoms[q7].frequency` | 近一个月的行为变化 / 情感淡漠：（对以前感兴趣的活动丧失兴趣？对别人的活动和计划漠不关心？自发活动比以前少？） / 发生频率 |
| 35 | `symptoms[q7].severity` | 近一个月的行为变化 / 情感淡漠：（对以前感兴趣的活动丧失兴趣？对别人的活动和计划漠不关心？自发活动比以前少？） / 严重度 | `number` | `response` | 0 | `symptoms[q7].severity` | 近一个月的行为变化 / 情感淡漠：（对以前感兴趣的活动丧失兴趣？对别人的活动和计划漠不关心？自发活动比以前少？） / 严重度 |
| 36 | `symptoms[q7].product` | 近一个月的行为变化 / 情感淡漠：（对以前感兴趣的活动丧失兴趣？对别人的活动和计划漠不关心？自发活动比以前少？） / 发生频率×严重度 | `number` | `derived` | 0 | `symptoms[q7].product` | 近一个月的行为变化 / 情感淡漠：（对以前感兴趣的活动丧失兴趣？对别人的活动和计划漠不关心？自发活动比以前少？） / 发生频率×严重度 |
| 37 | `symptoms[q7].distress` | 近一个月的行为变化 / 情感淡漠：（对以前感兴趣的活动丧失兴趣？对别人的活动和计划漠不关心？自发活动比以前少？） / 痛苦度 | `number` | `response` | 0 | `symptoms[q7].distress` | 近一个月的行为变化 / 情感淡漠：（对以前感兴趣的活动丧失兴趣？对别人的活动和计划漠不关心？自发活动比以前少？） / 痛苦度 |
| 38 | `symptoms[q8].present` | 近一个月的行为变化 / 去抑制：（行为突兀，如与陌生人讲话，自来熟？说话不顾及别人的感受？说一些粗话或谈论性？而以前他/她不会说这些） / 有无 | `choice` | `response` | 0 | `symptoms[q8].present` | 近一个月的行为变化 / 去抑制：（行为突兀，如与陌生人讲话，自来熟？说话不顾及别人的感受？说一些粗话或谈论性？而以前他/她不会说这些） / 有无 |
| 39 | `symptoms[q8].frequency` | 近一个月的行为变化 / 去抑制：（行为突兀，如与陌生人讲话，自来熟？说话不顾及别人的感受？说一些粗话或谈论性？而以前他/她不会说这些） / 发生频率 | `number` | `response` | 0 | `symptoms[q8].frequency` | 近一个月的行为变化 / 去抑制：（行为突兀，如与陌生人讲话，自来熟？说话不顾及别人的感受？说一些粗话或谈论性？而以前他/她不会说这些） / 发生频率 |
| 40 | `symptoms[q8].severity` | 近一个月的行为变化 / 去抑制：（行为突兀，如与陌生人讲话，自来熟？说话不顾及别人的感受？说一些粗话或谈论性？而以前他/她不会说这些） / 严重度 | `number` | `response` | 0 | `symptoms[q8].severity` | 近一个月的行为变化 / 去抑制：（行为突兀，如与陌生人讲话，自来熟？说话不顾及别人的感受？说一些粗话或谈论性？而以前他/她不会说这些） / 严重度 |
| 41 | `symptoms[q8].product` | 近一个月的行为变化 / 去抑制：（行为突兀，如与陌生人讲话，自来熟？说话不顾及别人的感受？说一些粗话或谈论性？而以前他/她不会说这些） / 发生频率×严重度 | `number` | `derived` | 0 | `symptoms[q8].product` | 近一个月的行为变化 / 去抑制：（行为突兀，如与陌生人讲话，自来熟？说话不顾及别人的感受？说一些粗话或谈论性？而以前他/她不会说这些） / 发生频率×严重度 |
| 42 | `symptoms[q8].distress` | 近一个月的行为变化 / 去抑制：（行为突兀，如与陌生人讲话，自来熟？说话不顾及别人的感受？说一些粗话或谈论性？而以前他/她不会说这些） / 痛苦度 | `number` | `response` | 0 | `symptoms[q8].distress` | 近一个月的行为变化 / 去抑制：（行为突兀，如与陌生人讲话，自来熟？说话不顾及别人的感受？说一些粗话或谈论性？而以前他/她不会说这些） / 痛苦度 |
| 43 | `symptoms[q9].present` | 近一个月的行为变化 / 易激惹/不稳定：（不耐烦或疯狂的举动？对延误无法忍受？对计划中的活动不能耐心等待？突然暴动？） / 有无 | `choice` | `response` | 0 | `symptoms[q9].present` | 近一个月的行为变化 / 易激惹/不稳定：（不耐烦或疯狂的举动？对延误无法忍受？对计划中的活动不能耐心等待？突然暴动？） / 有无 |
| 44 | `symptoms[q9].frequency` | 近一个月的行为变化 / 易激惹/不稳定：（不耐烦或疯狂的举动？对延误无法忍受？对计划中的活动不能耐心等待？突然暴动？） / 发生频率 | `number` | `response` | 0 | `symptoms[q9].frequency` | 近一个月的行为变化 / 易激惹/不稳定：（不耐烦或疯狂的举动？对延误无法忍受？对计划中的活动不能耐心等待？突然暴动？） / 发生频率 |
| 45 | `symptoms[q9].severity` | 近一个月的行为变化 / 易激惹/不稳定：（不耐烦或疯狂的举动？对延误无法忍受？对计划中的活动不能耐心等待？突然暴动？） / 严重度 | `number` | `response` | 0 | `symptoms[q9].severity` | 近一个月的行为变化 / 易激惹/不稳定：（不耐烦或疯狂的举动？对延误无法忍受？对计划中的活动不能耐心等待？突然暴动？） / 严重度 |
| 46 | `symptoms[q9].product` | 近一个月的行为变化 / 易激惹/不稳定：（不耐烦或疯狂的举动？对延误无法忍受？对计划中的活动不能耐心等待？突然暴动？） / 发生频率×严重度 | `number` | `derived` | 0 | `symptoms[q9].product` | 近一个月的行为变化 / 易激惹/不稳定：（不耐烦或疯狂的举动？对延误无法忍受？对计划中的活动不能耐心等待？突然暴动？） / 发生频率×严重度 |
| 47 | `symptoms[q9].distress` | 近一个月的行为变化 / 易激惹/不稳定：（不耐烦或疯狂的举动？对延误无法忍受？对计划中的活动不能耐心等待？突然暴动？） / 痛苦度 | `number` | `response` | 0 | `symptoms[q9].distress` | 近一个月的行为变化 / 易激惹/不稳定：（不耐烦或疯狂的举动？对延误无法忍受？对计划中的活动不能耐心等待？突然暴动？） / 痛苦度 |
| 48 | `symptoms[q10].present` | 近一个月的行为变化 / 异常运动行为：（反复进行无意义的活动，如围着房屋转圈、摆弄纽扣、用绳子包扎捆绑等？无目的的活动，多动？） / 有无 | `choice` | `response` | 0 | `symptoms[q10].present` | 近一个月的行为变化 / 异常运动行为：（反复进行无意义的活动，如围着房屋转圈、摆弄纽扣、用绳子包扎捆绑等？无目的的活动，多动？） / 有无 |
| 49 | `symptoms[q10].frequency` | 近一个月的行为变化 / 异常运动行为：（反复进行无意义的活动，如围着房屋转圈、摆弄纽扣、用绳子包扎捆绑等？无目的的活动，多动？） / 发生频率 | `number` | `response` | 0 | `symptoms[q10].frequency` | 近一个月的行为变化 / 异常运动行为：（反复进行无意义的活动，如围着房屋转圈、摆弄纽扣、用绳子包扎捆绑等？无目的的活动，多动？） / 发生频率 |
| 50 | `symptoms[q10].severity` | 近一个月的行为变化 / 异常运动行为：（反复进行无意义的活动，如围着房屋转圈、摆弄纽扣、用绳子包扎捆绑等？无目的的活动，多动？） / 严重度 | `number` | `response` | 0 | `symptoms[q10].severity` | 近一个月的行为变化 / 异常运动行为：（反复进行无意义的活动，如围着房屋转圈、摆弄纽扣、用绳子包扎捆绑等？无目的的活动，多动？） / 严重度 |
| 51 | `symptoms[q10].product` | 近一个月的行为变化 / 异常运动行为：（反复进行无意义的活动，如围着房屋转圈、摆弄纽扣、用绳子包扎捆绑等？无目的的活动，多动？） / 发生频率×严重度 | `number` | `derived` | 0 | `symptoms[q10].product` | 近一个月的行为变化 / 异常运动行为：（反复进行无意义的活动，如围着房屋转圈、摆弄纽扣、用绳子包扎捆绑等？无目的的活动，多动？） / 发生频率×严重度 |
| 52 | `symptoms[q10].distress` | 近一个月的行为变化 / 异常运动行为：（反复进行无意义的活动，如围着房屋转圈、摆弄纽扣、用绳子包扎捆绑等？无目的的活动，多动？） / 痛苦度 | `number` | `response` | 0 | `symptoms[q10].distress` | 近一个月的行为变化 / 异常运动行为：（反复进行无意义的活动，如围着房屋转圈、摆弄纽扣、用绳子包扎捆绑等？无目的的活动，多动？） / 痛苦度 |
| 53 | `symptoms[q11].present` | 近一个月的行为变化 / 睡眠/夜间行为：（晚上把别人弄醒？早晨很早起床？白天频繁打盹？） / 有无 | `choice` | `response` | 0 | `symptoms[q11].present` | 近一个月的行为变化 / 睡眠/夜间行为：（晚上把别人弄醒？早晨很早起床？白天频繁打盹？） / 有无 |
| 54 | `symptoms[q11].frequency` | 近一个月的行为变化 / 睡眠/夜间行为：（晚上把别人弄醒？早晨很早起床？白天频繁打盹？） / 发生频率 | `number` | `response` | 0 | `symptoms[q11].frequency` | 近一个月的行为变化 / 睡眠/夜间行为：（晚上把别人弄醒？早晨很早起床？白天频繁打盹？） / 发生频率 |
| 55 | `symptoms[q11].severity` | 近一个月的行为变化 / 睡眠/夜间行为：（晚上把别人弄醒？早晨很早起床？白天频繁打盹？） / 严重度 | `number` | `response` | 0 | `symptoms[q11].severity` | 近一个月的行为变化 / 睡眠/夜间行为：（晚上把别人弄醒？早晨很早起床？白天频繁打盹？） / 严重度 |
| 56 | `symptoms[q11].product` | 近一个月的行为变化 / 睡眠/夜间行为：（晚上把别人弄醒？早晨很早起床？白天频繁打盹？） / 发生频率×严重度 | `number` | `derived` | 0 | `symptoms[q11].product` | 近一个月的行为变化 / 睡眠/夜间行为：（晚上把别人弄醒？早晨很早起床？白天频繁打盹？） / 发生频率×严重度 |
| 57 | `symptoms[q11].distress` | 近一个月的行为变化 / 睡眠/夜间行为：（晚上把别人弄醒？早晨很早起床？白天频繁打盹？） / 痛苦度 | `number` | `response` | 0 | `symptoms[q11].distress` | 近一个月的行为变化 / 睡眠/夜间行为：（晚上把别人弄醒？早晨很早起床？白天频繁打盹？） / 痛苦度 |
| 58 | `symptoms[q12].present` | 近一个月的行为变化 / 食欲和进食障碍：（体重增加？体重减轻？喜欢食物的口味发生变化？） / 有无 | `choice` | `response` | 0 | `symptoms[q12].present` | 近一个月的行为变化 / 食欲和进食障碍：（体重增加？体重减轻？喜欢食物的口味发生变化？） / 有无 |
| 59 | `symptoms[q12].frequency` | 近一个月的行为变化 / 食欲和进食障碍：（体重增加？体重减轻？喜欢食物的口味发生变化？） / 发生频率 | `number` | `response` | 0 | `symptoms[q12].frequency` | 近一个月的行为变化 / 食欲和进食障碍：（体重增加？体重减轻？喜欢食物的口味发生变化？） / 发生频率 |
| 60 | `symptoms[q12].severity` | 近一个月的行为变化 / 食欲和进食障碍：（体重增加？体重减轻？喜欢食物的口味发生变化？） / 严重度 | `number` | `response` | 0 | `symptoms[q12].severity` | 近一个月的行为变化 / 食欲和进食障碍：（体重增加？体重减轻？喜欢食物的口味发生变化？） / 严重度 |
| 61 | `symptoms[q12].product` | 近一个月的行为变化 / 食欲和进食障碍：（体重增加？体重减轻？喜欢食物的口味发生变化？） / 发生频率×严重度 | `number` | `derived` | 0 | `symptoms[q12].product` | 近一个月的行为变化 / 食欲和进食障碍：（体重增加？体重减轻？喜欢食物的口味发生变化？） / 发生频率×严重度 |
| 62 | `symptoms[q12].distress` | 近一个月的行为变化 / 食欲和进食障碍：（体重增加？体重减轻？喜欢食物的口味发生变化？） / 痛苦度 | `number` | `response` | 0 | `symptoms[q12].distress` | 近一个月的行为变化 / 食欲和进食障碍：（体重增加？体重减轻？喜欢食物的口味发生变化？） / 痛苦度 |
| 63 | `symptom_total` | 总分（发生频率×严重度） | `number` | `derived` | 1 | `symptom_total` | 总分（发生频率×严重度） |
| 64 | `distress_total` | 总分（痛苦度） | `number` | `derived` | 1 | `distress_total` | 总分（痛苦度） |

### ecog · 日常认知量表（16 字段）

| # | field_code | 字典标签 | 类型 | 用途 | core | internal_code | internal_label |
| ---: | --- | --- | --- | --- | ---: | --- | --- |
| 1 | `informant_present` | 知情者是否在现场 | `choice` | `response` | 0 | `informant_present` | 知情者是否在现场 |
| 2 | `informant_relation` | 知情者与患者的关系 | `choice` | `response` | 0 | `informant_relation` | 知情者与患者的关系 |
| 3 | `informant_relation_other` | 其他知情者关系 | `text` | `response` | 0 | `informant_relation_other` | 其他知情者关系 |
| 4 | `q1` | 记得自己把东西放在哪里 | `choice` | `response` | 1 | `q1` | 记得自己把东西放在哪里 |
| 5 | `q2` | 记得今天是几号或星期几 | `choice` | `response` | 0 | `q2` | 记得今天是几号或星期几 |
| 6 | `q3` | 能听懂口头的指令 | `choice` | `response` | 0 | `q3` | 能听懂口头的指令 |
| 7 | `q4` | 在与人交谈中能正确表达自己的想法 | `choice` | `response` | 0 | `q4` | 在与人交谈中能正确表达自己的想法 |
| 8 | `q5` | 能看着地图找到一个新地方 | `choice` | `response` | 0 | `q5` | 能看着地图找到一个新地方 |
| 9 | `q6` | 到去过很多次的地方时，能认得路 | `choice` | `response` | 0 | `q6` | 到去过很多次的地方时，能认得路 |
| 10 | `q7` | 能预计天气的变化，并根据变化调整自己的计划 | `choice` | `response` | 0 | `q7` | 能预计天气的变化，并根据变化调整自己的计划 |
| 11 | `q8` | 对可能要发生的事情预先做好应对计划（未雨绸缪） | `choice` | `response` | 0 | `q8` | 对可能要发生的事情预先做好应对计划（未雨绸缪） |
| 12 | `q9` | 保持工作和生活环境的整洁 | `choice` | `response` | 0 | `q9` | 保持工作和生活环境的整洁 |
| 13 | `q10` | 准确、有条不紊地记账而不出错 | `choice` | `response` | 0 | `q10` | 准确、有条不紊地记账而不出错 |
| 14 | `q11` | 能同时做两件事（比如一边看电视一边打毛线） | `choice` | `response` | 0 | `q11` | 能同时做两件事（比如一边看电视一边打毛线） |
| 15 | `q12` | 烧饭或工作的同时能说话 | `choice` | `response` | 0 | `q12` | 烧饭或工作的同时能说话 |
| 16 | `item_sum` | 表内总分 | `number` | `derived` | 1 | `item_sum` | 表内总分 |

### psqi · 匹茨堡睡眠质量指数量表（PSQI）（34 字段）

| # | field_code | 字典标签 | 类型 | 用途 | core | internal_code | internal_label |
| ---: | --- | --- | --- | --- | ---: | --- | --- |
| 1 | `q1` | 过去 1 个月，你晚上通常几点上床睡觉？ | `time` | `response` | 1 | `q1` | 过去 1 个月，你晚上通常几点上床睡觉？ |
| 2 | `q2` | 近 1 个月，从上床到睡着通常需要几分钟？ | `number` | `response` | 1 | `q2` | 近 1 个月，从上床到睡着通常需要几分钟？ |
| 3 | `q3` | 过去 1 个月，你早上通常几点起床？ | `time` | `response` | 0 | `q3` | 过去 1 个月，你早上通常几点起床？ |
| 4 | `q4` | 近 1 个月，每晚通常实际睡了几小时？不包括躺在床上没睡着的时间。 | `duration` | `response` | 0 | `q4` | 近 1 个月，每晚通常实际睡了几小时？不包括躺在床上没睡着的时间。 |
| 5 | `q5a` | 入睡困难（30 分钟内不能入睡） | `choice` | `response` | 0 | `q5a` | 入睡困难（30 分钟内不能入睡） |
| 6 | `q5b` | 夜间易醒或早醒 | `choice` | `response` | 0 | `q5b` | 夜间易醒或早醒 |
| 7 | `q5c` | 夜间去厕所 | `choice` | `response` | 0 | `q5c` | 夜间去厕所 |
| 8 | `q5d` | 呼吸不畅 | `choice` | `response` | 0 | `q5d` | 呼吸不畅 |
| 9 | `q5e` | 咳嗽或鼾声高 | `choice` | `response` | 0 | `q5e` | 咳嗽或鼾声高 |
| 10 | `q5f` | 感觉冷 | `choice` | `response` | 0 | `q5f` | 感觉冷 |
| 11 | `q5g` | 感觉热 | `choice` | `response` | 0 | `q5g` | 感觉热 |
| 12 | `q5h` | 做噩梦 | `choice` | `response` | 0 | `q5h` | 做噩梦 |
| 13 | `q5i` | 疼痛不适 | `choice` | `response` | 0 | `q5i` | 疼痛不适 |
| 14 | `q5j` | 其它影响睡眠的事情 | `choice` | `response` | 0 | `q5j` | 其它影响睡眠的事情 |
| 15 | `q5j_description` | 请说明其他影响睡眠的事情 | `text` | `response` | 0 | `q5j_description` | 请说明其他影响睡眠的事情 |
| 16 | `q6` | 近 1 个月，总的来说，你觉得睡眠质量怎么样？ | `choice` | `response` | 0 | `q6` | 近 1 个月，总的来说，你觉得睡眠质量怎么样？ |
| 17 | `q7` | 近 1 个月，你多久用一次药物帮助睡眠？医生开的药和在药店买的药都算。 | `choice` | `response` | 0 | `q7` | 近 1 个月，你多久用一次药物帮助睡眠？医生开的药和在药店买的药都算。 |
| 18 | `q8` | 近 1 个月，你在开车、吃饭或参加社会活动时，多久会有一次难以保持清醒的情况？ | `choice` | `response` | 0 | `q8` | 近 1 个月，你在开车、吃饭或参加社会活动时，多久会有一次难以保持清醒的情况？ |
| 19 | `q9` | 近 1 个月，你做事情时有精力不足的情况吗？ | `choice` | `response` | 0 | `q9` | 近 1 个月，你做事情时有精力不足的情况吗？ |
| 20 | `q10` | 你有睡眠同伴（包括配偶等）或室友吗？ | `choice` | `response` | 0 | `q10` | 你有睡眠同伴（包括配偶等）或室友吗？ |
| 21 | `partner_a` | 近 1 个月，患者睡觉时大声打鼾的频率 | `choice` | `response` | 0 | `partner_a` | 近 1 个月，患者睡觉时大声打鼾的频率 |
| 22 | `partner_b` | 近 1 个月，患者睡觉时呼吸长时间停顿的频率 | `choice` | `response` | 0 | `partner_b` | 近 1 个月，患者睡觉时呼吸长时间停顿的频率 |
| 23 | `partner_c` | 近 1 个月，患者睡觉时腿部抽动或痉挛的频率 | `choice` | `response` | 0 | `partner_c` | 近 1 个月，患者睡觉时腿部抽动或痉挛的频率 |
| 24 | `partner_d` | 近 1 个月，患者睡觉时辨不清方向或出现混乱的频率 | `choice` | `response` | 0 | `partner_d` | 近 1 个月，患者睡觉时辨不清方向或出现混乱的频率 |
| 25 | `partner_e` | 近 1 个月，患者出现其他睡不安宁情况的频率 | `choice` | `response` | 0 | `partner_e` | 近 1 个月，患者出现其他睡不安宁情况的频率 |
| 26 | `partner_e_description` | 请描述患者睡不安宁的其他表现 | `text` | `response` | 0 | `partner_e_description` | 请描述患者睡不安宁的其他表现 |
| 27 | `sleep_quality_score` | 睡眠质量得分 | `number` | `rating` | 0 | `sleep_quality_score` | 睡眠质量得分 |
| 28 | `sleep_latency_score` | 入睡时间得分 | `number` | `rating` | 0 | `sleep_latency_score` | 入睡时间得分 |
| 29 | `sleep_duration_score` | 睡眠时间得分 | `number` | `rating` | 0 | `sleep_duration_score` | 睡眠时间得分 |
| 30 | `sleep_efficiency_score` | 睡眠效率得分 | `number` | `rating` | 0 | `sleep_efficiency_score` | 睡眠效率得分 |
| 31 | `sleep_disturbances_score` | 睡眠障碍得分 | `number` | `rating` | 0 | `sleep_disturbances_score` | 睡眠障碍得分 |
| 32 | `sleeping_medication_score` | 催眠药物得分 | `number` | `rating` | 0 | `sleeping_medication_score` | 催眠药物得分 |
| 33 | `daytime_dysfunction_score` | 日间功能障碍得分 | `number` | `rating` | 0 | `daytime_dysfunction_score` | 日间功能障碍得分 |
| 34 | `total_score` | 总分 | `number` | `rating` | 1 | `total_score` | 总分 |

### rbdsq · 快速眼动睡眠期行为障碍量表（RBDSQ）（15 字段）

| # | field_code | 字典标签 | 类型 | 用途 | core | internal_code | internal_label |
| ---: | --- | --- | --- | --- | ---: | --- | --- |
| 1 | `q1` | 我有时做很生动的梦 | `choice` | `response` | 1 | `q1` | 我有时做很生动的梦 |
| 2 | `q2` | 我的梦里常出现攻击或暴力行为 | `choice` | `response` | 0 | `q2` | 我的梦里常出现攻击或暴力行为 |
| 3 | `q3` | 我睡着后所做的动作大部分与我的梦境一致 | `choice` | `response` | 0 | `q3` | 我睡着后所做的动作大部分与我的梦境一致 |
| 4 | `q4` | 我知道睡着时我的手或脚会动 | `choice` | `response` | 0 | `q4` | 我知道睡着时我的手或脚会动 |
| 5 | `q5` | 患者睡着时曾伤到或险些伤到自己或床伴 | `choice` | `response` | 0 | `q5` | 患者睡着时曾伤到或险些伤到自己或床伴 |
| 6 | `q6` | 患者过去或现在睡着时，是否出现过以下任一种情况？ | `choice` | `response` | 0 | `q6` | 患者过去或现在睡着时，是否出现过以下任一种情况？ |
| 7 | `q6_1` | 患者睡着时说梦话、大声哭喊、咒骂或大笑 | `choice` | `response` | 0 | `q6_1` | 患者睡着时说梦话、大声哭喊、咒骂或大笑 |
| 8 | `q6_2` | 患者睡着时突发肢体大动作，如打斗 | `choice` | `response` | 0 | `q6_2` | 患者睡着时突发肢体大动作，如打斗 |
| 9 | `q6_3` | 患者睡着时做出不必要的手势或复杂动作，如挥手、敬礼、拍蚊子或把手伸到床外 | `choice` | `response` | 0 | `q6_3` | 患者睡着时做出不必要的手势或复杂动作，如挥手、敬礼、拍蚊子或把手伸到床外 |
| 10 | `q6_4` | 患者睡着时有东西掉下床，如床头灯、书或眼镜 | `choice` | `response` | 0 | `q6_4` | 患者睡着时有东西掉下床，如床头灯、书或眼镜 |
| 11 | `q7` | 我曾被自己睡着后做出的动作惊醒 | `choice` | `response` | 0 | `q7` | 我曾被自己睡着后做出的动作惊醒 |
| 12 | `q8` | 醒后梦的大部分内容我记得很清楚 | `choice` | `response` | 0 | `q8` | 醒后梦的大部分内容我记得很清楚 |
| 13 | `q9` | 我的睡眠常受上述情况影响 | `choice` | `response` | 0 | `q9` | 我的睡眠常受上述情况影响 |
| 14 | `q10` | 我曾患或正患神经系统疾病（如脑卒中，脑外伤后帕金森综合征，不安腿综合征，发作性睡病，抑郁，癫痫，脑炎等） | `choice` | `response` | 0 | `q10` | 我曾患或正患神经系统疾病（如脑卒中，脑外伤后帕金森综合征，不安腿综合征，发作性睡病，抑郁，癫痫，脑炎等） |
| 15 | `total_score` | 总分（0–13 分） | `number` | `rating` | 1 | `total_score` | 总分（0–13 分） |

### ess · 爱泼沃斯嗜睡量表（8 字段）

| # | field_code | 字典标签 | 类型 | 用途 | core | internal_code | internal_label |
| ---: | --- | --- | --- | --- | ---: | --- | --- |
| 1 | `situations[q1].response` | 八种情境下打瞌睡的可能性 / 坐着阅读书刊时 | `choice` | `response` | 1 | `ess_q1_sitting_read` | 情境 1：坐着阅读书刊 |
| 2 | `situations[q2].response` | 八种情境下打瞌睡的可能性 / 看电视时 | `choice` | `response` | 0 | `ess_q2_watching_tv` | 情境 2：看电视 |
| 3 | `situations[q3].response` | 八种情境下打瞌睡的可能性 / 在沉闷公共场所坐着不动时(如剧场、开会) | `choice` | `response` | 0 | `ess_q3_sitting_public` | 情境 3：沉闷公共场所坐着不动 |
| 4 | `situations[q4].response` | 八种情境下打瞌睡的可能性 / 连续乘坐汽车 1 小时无间断 | `choice` | `response` | 0 | `ess_q4_car_passenger` | 情境 4：连续乘坐汽车 1 小时 |
| 5 | `situations[q5].response` | 八种情境下打瞌睡的可能性 / 条件允许情况下，下午躺下休息时 | `choice` | `response` | 0 | `ess_q5_lying_afternoon` | 情境 5：下午躺下休息 |
| 6 | `situations[q6].response` | 八种情境下打瞌睡的可能性 / 坐着与人谈话时 | `choice` | `response` | 0 | `ess_q6_sitting_talking` | 情境 6：坐着与人谈话 |
| 7 | `situations[q7].response` | 八种情境下打瞌睡的可能性 / 未饮酒午餐后安静地坐着 | `choice` | `response` | 0 | `ess_q7_sitting_after_lunch` | 情境 7：未饮酒午餐后安静坐着 |
| 8 | `situations[q8].response` | 八种情境下打瞌睡的可能性 / 遇到堵车，在停车的几分钟里 | `choice` | `response` | 0 | `ess_q8_car_stopped` | 情境 8：堵车停车几分钟 |

## 5. 复核记录

- `field_mapping.csv`：E 侧 683/683 行 `internal_code`、`internal_label` 非空；`scale_code`/`field_code` 与 `fields.csv` 集合一致，`purpose`/`value_type`/`core` 与字典逐行一致。
- `ENeuropsychAdapterSelfTest`：207 项通过，覆盖 17 个量表字段总量（683）、45 个 E 侧 core、缺失选项、0 分有效、多选顺序、计时字段、MMSE 总分、非法明细拒绝与字段映射 683 行回填核对。
- `ENeuropsychIntegrationSelfTest`：355 项通过，覆盖 17 个量表从适配层 → 草稿 → 提交 → 回读、更正 revision 2、页面按需创建、页面草稿/提交/载入/只读、ECOG NA 选项及 `currentPatientUuid()` 患者上下文预填。
- 发布包 `verify-sqlite.sql` 独立连接验收需使用 A/C 持有的 v1.0.0 发布包脚本；本轮仓库中未见该脚本，待联调时按 A/C 指定版本复跑（本报告不替代该验收）。
