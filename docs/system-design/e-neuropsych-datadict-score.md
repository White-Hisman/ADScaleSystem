# E模块 神经心理量表数据字典与评分规则
存放路径：docs/system-design/

说明：本文档用于对接C模块（数据库），定义E模块量表题项存储字段、取值、评分计算逻辑。

> **第六阶段更新说明（2026-12-24）**：本文档编写于统一结果数据库接入之前，下面的 `SC01`–`SC16` 及 `mmse_q*`、`cdr_*` 等编码仅作为历史设计参考。自第五阶段起，公共字段编码、标签、类型、取值范围、选项与 core 标记一律以 `resources/dict/fields.csv` 为准；第六阶段 E-02 新增的通用页面/适配层以公共 `field_code` 作为本地键。当前回填结果、缺失选项与计时字段口径见 `docs/system-design/E-神经心理字段映射表.md` 与 `docs/requirements/AD量表统一结果数据库/E-03-字段映射回填说明.md`。两处不一致时以公共字典和统一接入指南为准，不按本文旧编码改写字段。

> 注意：题项状态统一枚举：未填写 / 不适用 / 未查 / 有效答案；数值0为有效答案。

## 公共绑定字段（所有E量表共用）

| 字段名 | 类型 | 说明 |
|--------|------|------|
| patient_id | bigint | 患者ID，外键 |
| followup_id | bigint | 随访ID，外键 |
| scale_code | string | 量表编码，如SC01、SC02 |
| scale_version | string | 量表版本号 |
| answer_provider | enum | 答案提供者：患者 / 家属知情者 / 医务人员评定 |
| input_operator | string | 实际录入者账号 |
| rater | string | 专业评定者医师 |
| scale_status | enum | 量表整体状态：未开始 / 草稿 / 已提交 |
| create_time | datetime | 记录创建时间 |
| update_time | datetime | 记录修改时间 |

## 计时公共存储字段（需要计时的量表附加）

| 字段名 | 类型 | 说明 |
|--------|------|------|
| test_start_ts | datetime | 整套测验开始时间戳，MoCA‑B使用 |
| test_end_ts | datetime | 整套测验结束时间戳，MoCA‑B使用 |
| item_timer_xxx | double | 题项耗时，单位秒；草稿可重置，提交后锁定 |

---

# SC01 MMSE 简易精神状态检查

## 题项数据字典

| 字段名 | 类型 | 取值 | 说明 |
|--------|------|------|------|
| mmse_q1_orient_time | int | 0‑5 | 时间定向，总分5 |
| mmse_q2_orient_place | int | 0‑5 | 地点定向，总分5 |
| mmse_q3_memory_im | int | 0‑3 | 即刻记忆3个词语，总分3 |
| mmse_q4_calc | int | 0‑5 | 连续减7，总分5 |
| mmse_q5_memory_del | int | 0‑3 | 延迟回忆，总分3 |
| mmse_q6_language_naming | int | 0‑2 | 命名（手表、铅笔），总分2 |
| mmse_q7_repeat | int | 0‑1 | 复述句子，总分1 |
| mmse_q8_three_command | int | 0‑3 | 三步指令，总分3 |
| mmse_q9_read | int | 0‑1 | 阅读，总分1 |
| mmse_q10_write | int | 0‑1 | 书写句子，总分1 |
| mmse_q11_copy | int | 0‑1 | 临摹图形，总分1 |
| item_status | enum | 枚举 | 本题答题状态：未填写 / 不适用 / 未查 / 有效答案 |

## 评分规则
- MMSE总分：所有题项得分相加，满分30。
- 分界参考：≥27正常；21‑26轻度；10‑20中度；≤9重度。

---

# SC02 MoCA‑B 蒙特利尔认知评估（基础中文版）

## 题项数据字典
> 包含计时题项：词语流畅性H15‑03、视知觉重叠识别H15‑07；存储对应item_timer_H15_03、item_timer_H15_07（double，单位秒）

| 字段名 | 类型 | 取值 | 说明 |
|--------|------|------|------|
| moca_b_q_visexec | int | 0‑5 | 视空间执行功能 |
| moca_b_q_naming | int | 0‑3 | 动物命名 |
| moca_b_q_memory_im | int | 0‑5 | 即刻记忆 |
| moca_b_q_attention | int | 0‑6 | 注意计算 |
| moca_b_q_language | int | 0‑3 | 语言复述 |
| moca_b_q_fluency_fruit | int | 0‑2 | 词语流畅性（水果）H15‑03 |
| moca_b_q_abstract | int | 0‑2 | 抽象思维 |
| moca_b_q_memory_del | int | 0‑5 | 延迟回忆 |
| moca_b_q_orient | int | 0‑6 | 定向时间地点 |
| moca_b_q_overlap_img | int | 0‑2 | 重叠图形识别 H15‑07 |
| item_status | enum | 枚举 | 本题答题状态 |

## 评分规则
- MoCA‑B满分30；≥26分为正常；需结合受教育年限做结果校正。

---

# SC03 CDR 临床痴呆评定量表
> 重要：不简单累加得分；存储6个维度原始评分，再执行综合算法输出CDR分级、CDR‑SB盒子总分

## 题项数据字典

| 字段名 | 类型 | 取值 | 说明 |
|--------|------|------|------|
| cdr_memory | double | 0 / 0.5 / 1 / 2 /3 | 记忆维度得分 |
| cdr_orientation | double | 0 / 0.5 / 1 / 2 /3 | 定向维度得分 |
| cdr_judge | double | 0 / 0.5 / 1 / 2 /3 | 判断与解决问题 |
| cdr_social | double | 0 / 0.5 / 1 / 2 /3 | 社会事务 |
| cdr_hobby | double | 0 / 0.5 / 1 / 2 /3 | 家务与爱好 |
| cdr_selfcare | double | 0 / 0.5 / 1 / 2 /3 | 个人自理能力 |
| cdr_interview_info_family | text | — | 家属访谈原始文本记录 |
| cdr_interview_info_patient | text | — | 患者访谈原始文本记录 |
| cdr_final_grade | string | "0","0.5","1","2","3" | 系统计算输出：CDR总体分级 |
| cdr_sb_sum | double | 0‑18 | 系统计算输出CDR‑SB盒子总分 |

## 评分规则
1. 六个维度取值：0 / 0.5 / 1 / 2 /3；
2. 系统依据CDR官方综合算法，根据6个维度原始分值计算：CDR总体分级、CDR‑SB盒子总分；
3. **界面不允许人工直接填写CDR分级，必须录入原始维度后由系统运算得出。**

---

# SC04 ADAS‑Cog 阿尔茨海默病认知评估量表（标准版）
> 选用标准版，不含迷宫计时任务，无单题计时字段。

## 题项数据字典

| 字段名 | 类型 | 取值 | 说明 |
|--------|------|------|------|
| adas_cog_q1_word_recall | int | 0-10 | 单词回忆（10个词） |
| adas_cog_q2_word_recognize | int | 0-12 | 单词辨认 |
| adas_cog_q3_naming | int | 0-5 | 物体与手指命名 |
| adas_cog_q4_follow_cmd | int | 0-5 | 指令执行 |
| adas_cog_q5_orientation | int | 0-8 | 定向 |
| adas_cog_q6_construction | int | 0-5 | 结构临摹 |
| item_status | enum | 枚举 | 本题答题状态：未填写 / 不适用 / 未查 / 有效答案 |

## 评分规则
- ADAS‑Cog 标准版总分：所有题项得分相加，满分45；分数越高代表认知损害越重。
- 仅做原始分存储，一期不做自动诊断分界，由医生结合临床判断。

---

# SC16 爱泼沃斯嗜睡量表（ESS）
> 患者自评，8 个题项，每题 0–3 分；数值 0 是有效答案，与“未填写”严格区分。

## 题项数据字典

| 字段名 | 类型 | 取值 | 说明 |
|--------|------|------|------|
| ess_q1_sitting_read | int | 0‑3 | 坐着阅读时 |
| ess_q2_watching_tv | int | 0‑3 | 看电视时 |
| ess_q3_sitting_public | int | 0‑3 | 在公共场所坐着不动时（如剧场、开会） |
| ess_q4_car_passenger | int | 0‑3 | 连续乘车 1 小时以上（不含私家车） |
| ess_q5_lying_afternoon | int | 0‑3 | 下午躺下休息时 |
| ess_q6_sitting_talking | int | 0‑3 | 坐着与人交谈时 |
| ess_q7_sitting_after_lunch | int | 0‑3 | 午餐后安静坐着时（未饮酒） |
| ess_q8_car_stopped | int | 0‑3 | 开车遇红灯或堵车等待的几分钟内 |
| item_status | enum | 枚举 | 本题答题状态：未填写 / 不适用 / 未查 / 有效答案 |
| ess_total_score | int | 0‑24 | 系统计算输出：仅累加有效答案 |

选项口径：0 从不 / 1 很少 / 2 有时 / 3 经常。

## 评分规则
1. 每题有效答案取值 0–3；**0 分是有效答案**，不得视为未填写。
2. 总分 = 所有“有效答案”题项得分之和，满分 24；不适用、未查不参与计分。
3. 提交条件：8 个题项均须已作答（有效答案 / 不适用 / 未查），且至少存在 1 个有效答案。
4. 分界参考：0–8 分无或轻度；9–15 分中度；16–24 分重度日间嗜睡。仅作参考，不作诊断。
5. 已提交后，题项答案、题项状态与计算总分全部只读。

---

## 其余全局约束
1. 每一道量表子题均附带 `item_status` 枚举字段：未填写 / 不适用 / 未查 / 有效答案。
2. 量表整体状态为【已提交】之后：全部答案、计时字段、计算得分不允许修改。
3. 计时字段只保存消耗秒数；系统不会依据计时时长自动扣分，仅作为医师参考信息。
