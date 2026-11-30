\# E模块 神经心理量表数据字典与评分规则

文档版本：V1.0

日期：2026‑12‑01

存放路径：docs/system-design/

说明：本文档用于对接C模块（数据库），定义E模块量表题项存储字段、取值、评分计算逻辑。

> 注意：题项状态统一枚举：未填写 / 不适用 / 未查 / 有效答案；数值0为有效答案。



\## 公共绑定字段（所有E量表共用）

| 字段名 | 类型 | 说明 |

|--------|------|------|

| patient\_id | bigint | 患者ID，外键 |

| followup\_id | bigint | 随访ID，外键 |

| scale\_code | string | 量表编码，如SC01、SC02 |

| scale\_version | string | 量表版本号 |

| answer\_provider | enum | 答案提供者：患者 / 家属知情者 / 医务人员评定 |

| input\_operator | string | 实际录入者账号 |

| rater | string | 专业评定者医师 |

| scale\_status | enum | 量表整体状态：未开始 / 草稿 / 已提交 |

| create\_time | datetime | 记录创建时间 |

| update\_time | datetime | 记录修改时间 |



\## 计时公共存储字段（需要计时的量表附加）

| 字段名 | 类型 | 说明 |

|--------|------|------|

| test\_start\_ts | datetime | 整套测验开始时间戳，MoCA‑B使用 |

| test\_end\_ts | datetime | 整套测验结束时间戳，MoCA‑B使用 |

| item\_timer\_xxx | double | 题项耗时，单位秒；草稿可重置，提交后锁定 |



\---

\# SC01 MMSE 简易精神状态检查

\## 题项数据字典

| 字段名 | 类型 | 取值 | 说明 |

|--------|------|------|------|

| mmse\_q1\_orient\_time | int | 0‑5 | 时间定向，总分5 |

| mmse\_q2\_orient\_place | int | 0‑5 | 地点定向，总分5 |

| mmse\_q3\_memory\_im | int | 0‑3 | 即刻记忆3个词语，总分3 |

| mmse\_q4\_calc | int | 0‑5 | 连续减7，总分5 |

| mmse\_q5\_memory\_del | int | 0‑3 | 延迟回忆，总分3 |

| mmse\_q6\_language\_naming | int | 0‑2 | 命名（手表、铅笔），总分2 |

| mmse\_q7\_repeat | int | 0‑1 | 复述句子，总分1 |

| mmse\_q8\_three\_command | int | 0‑3 | 三步指令，总分3 |

| mmse\_q9\_read | int | 0‑1 | 阅读，总分1 |

| mmse\_q10\_write | int | 0‑1 | 书写句子，总分1 |

| mmse\_q11\_copy | int | 0‑1 | 临摹图形，总分1 |

| item\_status | enum | 枚举 | 本题答题状态：未填写 / 不适用 / 未查 / 有效答案 |



\## 评分规则

\- MMSE总分：所有题项得分相加，满分30。

\- 分界参考：≥27正常；21‑26轻度；10‑20中度；≤9重度。



\---

\# SC02 MoCA‑B 蒙特利尔认知评估（基础中文版）

\## 题项数据字典

> 包含计时题项：词语流畅性H15‑03、视知觉重叠识别H15‑07；存储对应item\_timer\_H15\_03、item\_timer\_H15\_07（double，单位秒）



| 字段名 | 类型 | 取值 | 说明 |

|--------|------|------|------|

| moca\_b\_q\_visexec | int | 0‑5 | 视空间执行功能 |

| moca\_b\_q\_naming | int | 0‑3 | 动物命名 |

| moca\_b\_q\_memory\_im | int | 0‑5 | 即刻记忆 |

| moca\_b\_q\_attention | int | 0‑6 | 注意计算 |

| moca\_b\_q\_language | int | 0‑3 | 语言复述 |

| moca\_b\_q\_fluency\_fruit | int | 0‑2 | 词语流畅性（水果）H15‑03 |

| moca\_b\_q\_abstract | int | 0‑2 | 抽象思维 |

| moca\_b\_q\_memory\_del | int | 0‑5 | 延迟回忆 |

| moca\_b\_q\_orient | int | 0‑6 | 定向时间地点 |

| moca\_b\_q\_overlap\_img | int | 0‑2 | 重叠图形识别 H15‑07 |

| item\_status | enum | 枚举 | 本题答题状态 |



\## 评分规则

\- MoCA‑B满分30；≥26分为正常；需结合受教育年限做结果校正。



\---

\# SC03 CDR 临床痴呆评定量表

> 重要：不简单累加得分；存储6个维度原始评分，再执行综合算法输出CDR分级、CDR‑SB盒子总分

\## 题项数据字典

| 字段名 | 类型 | 取值 | 说明 |

|--------|------|------|------|

| cdr\_memory | double | 0 / 0.5 / 1 / 2 /3 | 记忆维度得分 |

| cdr\_orientation | double | 0 / 0.5 / 1 / 2 /3 | 定向维度得分 |

| cdr\_judge | double | 0 / 0.5 / 1 / 2 /3 | 判断与解决问题 |

| cdr\_social | double | 0 / 0.5 / 1 / 2 /3 | 社会事务 |

| cdr\_hobby | double | 0 / 0.5 / 1 / 2 /3 | 家务与爱好 |

| cdr\_selfcare | double | 0 / 0.5 / 1 / 2 /3 | 个人自理能力 |

| cdr\_interview\_info\_family | text | — | 家属访谈原始文本记录 |

| cdr\_interview\_info\_patient | text | — | 患者访谈原始文本记录 |

| cdr\_final\_grade | string | "0","0.5","1","2","3" | 系统计算输出：CDR总体分级 |

| cdr\_sb\_sum | double | 0‑18 | 系统计算输出CDR‑SB盒子总分 |



\## 评分规则

1\. 六个维度取值：0 / 0.5 / 1 / 2 /3；

2\. 系统依据CDR官方综合算法，根据6个维度原始分值计算：CDR总体分级、CDR‑SB盒子总分；

3\. \*\*界面不允许人工直接填写CDR分级，必须录入原始维度后由系统运算得出。\*\*



\---

\# SC04 ADAS‑Cog

> 版本待小组确认标准版/扩展版，字段后续补齐。

\## 题项数据字典

> 待确认版本后补充题项字段。



\## 其余全局约束

1\. 每一道量表子题均附带 `item\_status` 枚举字段：未填写 / 不适用 / 未查 / 有效答案。

2\. 量表整体状态为【已提交】之后：全部答案、计时字段、计算得分不允许修改。

3\. 计时字段只保存消耗秒数；系统不会依据计时时长自动扣分，仅作为医师参考信息。



