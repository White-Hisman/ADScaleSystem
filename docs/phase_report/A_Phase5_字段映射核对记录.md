# A 第五阶段 · 字段映射核对记录

**核对人：** A（组长）
**核对日期：** 2026-12-23
**对应阶段：** 第五阶段（神经心理及复杂量表、统一结果数据库接入）
**核对依据：** 《AD 量表统一结果数据库 v1.0.0》发布包（`D:/AD量表统一结果数据库-v1.0.0.zip`）、`docs/requirements/AD量表统一结果数据库_统一要求.md`、`resources/dict/fields.csv`、`resources/dict/field_mapping.csv`、D/E 数据字典与字段映射表、B/C/E 分支实现代码

---

## 一、发布包版本与完整性核对

发布包版本：**v1.0.0**，共 9 个文件。按包内 `SHA256SUMS` 逐项核对，内容完整、未被修改。

| 文件 | 作用 | SHA256 核对 |
| ---- | ---- | :---------: |
| `README.md` | 统一库口径与本地扩展约定 | ✅ 一致 |
| `sqlite.sql` | STRICT 两表建表脚本（只执行一次） | ✅ 一致 |
| `fields.csv` | 26 份表单 / 943 个字段公共字典 | ✅ 一致 |
| `example.sql` | 虚构样例答卷 | ✅ 一致 |
| `verify-sqlite.sql` | 独立连接验收脚本 | ✅ 一致 |
| `mysql.sql` / `postgresql.sql` | 其他方言建表参考 | ✅ 一致 |
| `verify-mysql.sql` / `verify-postgresql.sql` | 其他方言验收参考 | ✅ 一致 |

**发布包与仓库内副本一致性：**

| 比较项 | 结论 |
| ------ | ---- |
| `resources/dict/fields.csv`（B 分支引入） vs 发布包 `fields.csv` | ✅ SHA256 完全一致 |
| `resources/dict/fields.csv`（C 分支） vs 发布包 `fields.csv` | ✅ SHA256 完全一致 |
| `src/data/scale_schema.sql`（C 分支） vs 发布包 `sqlite.sql` | ✅ 剔除注释与空行后逐行一致，STRICT 约束、列名、外键、索引未改动 |
| `verify-sqlite.sql` 执行结果（C 分支自测后独立连接） | ✅ `ISSUE_ROWS=0` |

---

## 二、公共字典结构与覆盖核对

字典共 **26 个 `scale_code`、943 个 `field_code`**，其中 `core=1` 字段 **66 个**，26 个表单均至少含 1 个核心字段，满足"每份答卷至少写入一个核心字段"的验收要求。

- `value_type` 分布：`choice` 520、`number` 254、`text` 117、`choices` 30、`texts` 9、`duration` 6、`time` 4、`date` 3；
- `purpose` 分布：`response` 767、`derived` 92、`rating` 56、`clinical` 26、`diagnosis` 1、`follow_up` 1。

| 分工侧 | 公共编码 | 表单数 | 字段数 | 覆盖核对 |
| ------ | -------- | :----: | :----: | :------: |
| D 侧 | `baseline_profile`、`present_illness`、`structured_interview`、`exam_diagnosis`、`scd_q9`、`hamd17`、`hama14`、`gds15`、`scenario` | 9 | 260 | ✅ 全部命中，均含 `core=1` |
| E 侧 | `mmse`、`mocab`、`cdr`、`adas_cog`、`handedness`、`logical_memory`、`stt`、`avlt`、`vft`、`bnt`、`mes`、`faq`、`npi`、`ecog`、`psqi`、`rbdsq`、`ess` | 17 | 683 | ✅ 全部命中，均含 `core=1` |
| 合计 | 去重后 26 个 | 26 | 943 | ✅ 与发布包完全对齐，无遗漏、无多余编码 |

> **2026-12-24 复核修订（A）：** 原表误记 D 侧 304 行、E 侧 639 行（两者合计虽为 943，但与公共字典逐码统计不符）。按发布包 v1.0.0 `fields.csv` 与仓库 `resources/dict/fields.csv` 逐行核对，D 侧 9 个编码实为 **260 行**、E 侧 17 个编码实为 **683 行**，合计仍为 943 行。本数字作为第六阶段映射验收范围书面确认依据，D/E 回填 `field_mapping.csv` 时不得按旧数字多认领或漏认领字段。

---

## 三、C 字段映射基线表核对

C 分支交付 `resources/dict/field_mapping.csv`，共 **943 行**，列包含 `scale_code / scale_title / field_code / field_label / purpose / value_type / core / occurrence_rule / internal_code / internal_label / note`。

| 核对项 | 结果 |
| ------ | ---- |
| 行数与公共字典一致 | ✅ 943 / 943 |
| `(scale_code, field_code)` 集合与 `fields.csv` 完全一致 | ✅ 零差异，点号、方括号、大小写原样保留 |
| `purpose / value_type / core` 逐字复制字典 | ✅ 一致 |
| `internal_code / internal_label` 回填状态 | ⚠️ 当前 943 行均为空，待 D/E 按各自界面内部编码回填 |

**结论：** C 的映射基线表可作为全组统一映射的唯一骨架；内部编码回填是 D/E 的第五阶段未闭环项，A 已在接口检查报告中列为跟踪项，不擅自替 D/E 编造内部编码。

---

## 四、D 侧内部编码 → 公共编码核对

依据 D 的 `docs/system-design/D-临床字段映射表.md` 与 `src/scales/clinical/scaleform/ScaleLibrary.cpp` 第四阶段实现核对：

| D 页面 | 本地编码 | 公共 `scale_code` | 转换要点核对 | 状态 |
| ------ | -------- | ----------------- | ------------ | :--: |
| 一般资料 | `GENERAL` | `baseline_profile` | 职业 5 才取 `a7_other`；同住人员本地 9 单选互斥转 `a9_2` 的 `["6"]`、`answered`，`option_code` 为空；姓名、证件、联系方式与签署信息留本地 | ✅ 口径一致 |
| 既往史 | `PAST_HISTORY` | `baseline_profile` | B2.2/B2.4 收缩压/舒张压拆为 `b2_2.systolic` 等四点字段，单位 mmHg；CB.1–3 对应 `b6_1`–`b6_3`；B12 选有时填 `b12_details` | ✅ 口径一致 |
| 个人史 | `PERSONAL_HISTORY` | `baseline_profile` | C2.1 红酒/白酒/啤酒依次对应 `c2_1_wine`、`c2_1_spirit`、`c2_1_beer`；戒烟戒酒年限按父题递归显示 | ✅ 口径一致 |
| SCD-Q9 | `SCD_Q9` | `scd_q9` | `q1`–`q9` 为选项码；第 4、5、7 题"偶尔"计 0.5；`total` 为 0–9 | ✅ 口径一致 |
| HAMD | `HAMD` | `hamd17` | `score_01`–`score_17` 为数值；第 4/5/6/12/13/14/16/17 题上限 2，其余上限 4；`total` 0–52 | ✅ 口径一致 |
| HAMA | `HAMA` | `hama14` | `score_01`–`score_14` 每题 0–4；`total` 0–56；末项保留原题号 F.14 | ✅ 口径一致 |

**D 侧未闭环项：** 第五阶段要求的情景选择题、化验检查、生物标记物、诊断和预计随访时间（`scenario`、`exam_diagnosis`）尚未在 D 分支交付；D 侧字段级映射表待补齐并回填 `internal_code`。

---

## 五、E 侧内部编码 → 公共编码核对

依据 E 的 `docs/system-design/e-neuropsych-datadict-score.md`、`src/scales/neuropsych/ess/EssAnswerAdapter.cpp` 与公共字典核对：

| E 本地编码 | 量表 | 公共 `scale_code` | 映射核对 | 实现状态 |
| ---------- | ---- | ----------------- | -------- | -------- |
| `SC01` | MMSE | `mmse` | ✅ 公共编码存在，含 2 个核心字段 | 仅 `mmse_model` 数据结构，页面待补 |
| `SC02` | MoCA-B | `mocab` | ✅ 公共编码存在，含 2 个核心字段；单题计时留本地扩展表 | 页面与计时待补 |
| `SC03` | CDR | `cdr` | ✅ 公共编码存在，含 4 个核心字段 | 页面待补 |
| `SC04` | ADAS-Cog | `adas_cog` | ✅ 公共编码存在，含 3 个核心字段 | 页面待补 |
| `SC16` | ESS | `ess` | ✅ 公共编码存在，`situations[q1].response` 为 `core=1` | ✅ 已交付 `EssPage` + `EssAnswerAdapter`，9 例适配自测全通过 |

ESS 8 题逐题映射已核对：`ess_q1_sitting_read` … `ess_q7_sitting_after_lunch` / `ess_q8_car_stopped` → `situations[q1].response` … `situations[q8].response`，选项码 `"0"`–`"3"` 与字典完全一致；`EssAnswerAdapter` 同时支持公共编码与本地别名查找，并校验响应上下文（医院、答卷、评估日期、`revision≥1`）。

**E 侧未闭环项：** 除上述 5 个 SC 编码外，其余 12 个公共编码（`handedness`、`logical_memory`、`stt`、`avlt`、`vft`、`bnt`、`mes`、`faq`、`npi`、`ecog`、`psqi`、`rbdsq`）在字典中已就位，但 E 侧页面与字段级映射尚未交付；单题计时等字典未覆盖内容须留本地扩展表。

---

## 六、易错字段与特殊口径核对

| 字段 / 口径 | 字典定义 | 实现核对 | 结论 |
| ----------- | -------- | -------- | :--: |
| `ecog.q1` | `choice`，选项 `"NA"` 自带 `missing_state="na"` | B 的 `FieldRow` 选中后自动切 `answer_state='na'`、`value=NULL`、`option_code='NA'` | ✅ 一致 |
| `baseline_profile.a9_2` | `choices`，选项 `"6"` = "不适用（NA）" 但未给缺失态 | B 按 `answered` + `["6"]` 写出，`option_code=NULL`，不与其他选项合写 | ✅ 一致 |
| `ess.situations[q1].response` | `choice`，选项 `"0"`–`"3"` | `EssAnswerAdapter` 写字符串选项码；有效 0 分按 `answered`，不视为未填 | ✅ 一致 |
| `hamd17.score_01` | `number`，`minimum=0`、`maximum=4` | B 数值控件允许越界录入、由 `validateAnswer` 拦截并定位行，不静默钳制 | ✅ 一致 |
| `duration` 类字段 | 非负整数秒 | B 计时控件产出整数秒；以是否触碰区分 0 秒与未填 | ✅ 一致 |
| 缺失状态 | 13 种公共 `answer_state` | B 完成本地四态 ↔ 公共 13 态双向映射；C 的 `ScaleStore` 明确缺失写 SQL `NULL`、未采集不写行 | ✅ 一致 |
| `field_code` 原样性 | 保留点号、方括号与大小写 | C 映射表与 B 字典解析、E 适配层均原样保留 | ✅ 一致 |

---

## 七、核对结论与跟踪项

**结论：有条件通过。**

- 发布包 v1.0.0 版本、SHA256、字典 943 字段、STRICT 建表脚本与 C/B 仓库副本完全一致，26 个表单全部命中且均有 `core=1` 字段，映射骨架已建立；
- D 第四阶段 6 个页面、E 的 ESS 适配层与 B 的字典控件层口径一致，C 的写入层满足统一库写入与更正规则；
- **跟踪项（不阻塞当前集成版本，须在第六阶段联调前闭环）：**
  1. D/E 回填 `field_mapping.csv` 的 `internal_code` / `internal_label` 两列（当前全空）；
  2. D 补齐 `scenario`、`exam_diagnosis` 等第五阶段模块与 D 侧字段级映射表；
  3. E 补齐其余 12 个公共编码的页面与字段级映射表，单题计时留本地扩展表；
  4. 在目标环境实测 Qt SQL 插件 SQLite 版本对 STRICT / JSON 的支持（开发机 Qt 6.12.1 已通过 `ScaleStoreSelfTest` 验证）。
