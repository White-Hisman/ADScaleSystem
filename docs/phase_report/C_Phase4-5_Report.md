# C_Phase4-5_Report

**负责人：** C（数据库负责人）
**阶段：** 第四、五阶段 — 量表答案保存/加载/草稿/提交状态 + 统一结果数据库接入
**日期：** 2026-12-23
**版本：** v0.4.0-phase4-5
**分支：** `C`
**统一库依据：** 《AD 量表统一结果数据库 v1.0.0》发布包（SQLite 方言）

---

## 一、本阶段分工与交付物

### 1.1 第四阶段（任务安排表）

| 项目 | 本阶段分工 | 交付状态 |
| ---- | ---------- | -------- |
| 量表答案保存接口 | 正式/草稿答案写入本地扩展层与统一结果层 | ✅ `ScaleStore::saveDraft` / `submitResponse` |
| 量表答案加载接口 | 会话记录与草稿明细回读 | ✅ `ScaleStore::loadSession` / `loadDraftResults` / `listResults` |
| 草稿保存 | 未生效答案只存本地，不碰统一表 | ✅ `t_scale_draft_result` |
| 正式提交 | 同一事务写主表 + 全部明细，失败回滚 | ✅ `submitResponse` |
| 记录状态管理 | `draft / submitted / voided` 三态落库 | ✅ `t_scale_session.state` |

### 1.2 第五阶段（任务安排表）

| 项目 | 本阶段分工 | 交付状态 |
| ---- | ---------- | -------- |
| 统一库建表脚本 | 按 v1.0.0 原样建 `scale_response` / `scale_result`（STRICT 表，只执行一次） | ✅ `src/data/scale_schema.sql` |
| 字段映射表 | 公共字典基线映射，内部编码列留空待 D/E 回填 | ✅ `resources/dict/field_mapping.csv`（943 行） |
| 写入与更正接口 | 同事务写入、revision 递增、更正删旧明细重写、作废级联 | ✅ `submitResponse` / `correctResponse` / `voidResponse` |
| 验收脚本执行记录 | 自测 + 发布包 `verify-sqlite.sql` 复核，零问题行 | ✅ 见第三节证据文件 |

### 1.3 交付文件清单

| 文件 | 说明 |
| ---- | ---- |
| `src/data/scale_records.h` | 三层纯数据结构：`ScaleResponseRecord` / `ScaleResultRecord` / `ScaleSessionRecord`，不含业务逻辑 |
| `src/data/ScaleStore.h` | 量表结果写入层对外接口声明 |
| `src/data/ScaleStore.cpp` | 草稿、正式生效、更正、作废、查询的全部实现与事务控制 |
| `src/data/scale_schema.sql` | 统一结果库建表脚本（发布包 `sqlite.sql` 原样，结构/列名/约束/索引一致） |
| `src/data/scale_store_selftest.cpp` | 写入层自测执行器（目标 `ScaleStoreSelfTest`，24 项断言） |
| `src/data/schema.sql` | 本地启动初始化脚本（追加 `t_scale_session`、`t_scale_draft_result` 两张本地扩展表） |
| `resources/dict/field_mapping.csv` | 字段映射基线表；`internal_code` / `internal_label` 由 D、E 回填 |
| `docs/phase_report/C_Phase4-5_ScaleStoreSelfTest_输出.txt` | 写入层自测原始输出 |
| `docs/phase_report/C_Phase4-5_DbSelfTest_输出.txt` | 第三阶段数据层回归自测原始输出 |
| `docs/phase_report/C_Phase4-5_VerifyScript_输出.txt` | 发布包验收脚本执行结果（`ISSUE_ROWS=0`） |

---

## 二、设计与实现要点

### 2.1 两层数据边界

按发布包第 2 节要求，数据严格分两层：

**统一结果层（对外交换，全组共用）**

- `scale_response`：每份当前生效答卷一行，主键 `(hospital_id, response_id)`；
- `scale_result`：每个有效字段实例一行，外键回主表，`ON DELETE CASCADE` 级联清理明细；
- 只写公共字典 `fields.csv` 中已定义的 `scale_code` + `field_code`，保留点号、方括号与大小写。

**本地扩展层（组内自留，不参与对外交换）**

- `t_scale_session`：量表版本、录入者、评定者、整套计时、评估日期、状态、备注、修订号；
- `t_scale_draft_result`：未生效草稿明细；
- 通过 `(hospital_id, response_id)` 与统一结果表关联。

版本、填写者、计时、草稿与状态一律不进统一结果表。

### 2.2 接口一览

| 接口 | 职责 | 关键规则 |
| ---- | ---- | ---- |
| `installUnifiedSchema` | 一次性安装统一结果表 | 两张表都已存在则直接返回成功；脚本内 `BEGIN/COMMIT` 由安装层事务接管，不重复开启事务 |
| `saveDraft` | 保存草稿（本地扩展层） | 会话 upsert + 草稿明细整体替换；不写统一表 |
| `loadSession` | 回读本地会话记录 | 不存在返回空结构 |
| `loadDraftResults` | 回读某份答卷草稿明细 | 按 `field_code, occurrence_key` 排序 |
| `deleteDraft` | 删除草稿会话与明细 | 统一表不受影响 |
| `submitResponse` | 首次生效 / 幂等重试 | 首次：主表 `revision=1` + 明细整批写入；同修订号内容相同返回 Ok；同修订号内容不同返回 Conflict；持旧修订号拦截 |
| `correctResponse` | 更正已生效答卷 | 校验预期旧 revision；`UPDATE` 确认影响一行后才删旧明细、写新修订完整明细；revision 严格 +1；更新零行立即中止回滚 |
| `voidResponse` | 作废答卷 | 核对修订号后删主表，外键级联清理明细；本地会话状态置 `voided` 保留历史 |
| `getResponse` | 读取主记录 | 不存在返回空结构 |
| `listResults` | 读取某答卷全部明细 | 不存在返回空列表 |
| `listSessions` | 本地会话列表 | 可按 `scale_code` 过滤 |

### 2.3 写入与更正规则落地情况

对照发布包第 5 节：

| 业务事件 | 本实现处理 |
| ---- | ---- |
| 内容尚未生效 | 草稿只写本地扩展层，统一表保持上一份有效结果 |
| 首次生效 | 同一事务内先写主表，再批量写明细；任一失败整次回滚 |
| 相同修订号重试 | JSON 解析后 compact 序列化再比对，消除空格/键序差异；内容相同返回 Ok，不同返回 Conflict |
| 更正生效 | 按完整主键 + 预期旧 revision 更新主表；`numRowsAffected()==1` 后才删旧明细、写新明细；revision 递增 |
| 作废 | 核对修订号，按主键删主表，级联清理明细；迟到的旧提交由修订号拦截 |
| 再次评估 | 由调用方分配新 `response_id`，保留上次评估 |

### 2.4 答案状态与缺失值处理

- 有效 0 分、选项 `"0"`、允许的空数组按 `answered` 处理；
- 未采集结果不写明细行；
- 明确缺失：`value` 落 SQL `NULL`（不写 JSON `null`、空字符串或替代分数），并标注对应 `answer_state`；
- 原量表自带缺失选项（如 `ecog.q1 = NA`）：`answer_state='na'`、`value=NULL`、`option_code='NA'`；
- `option_code` 为空时绑定 SQL `NULL`，不留空字符串。

### 2.5 工程接入

- `CMakeLists.txt`：新增 `DATA_SOURCES` 集合，编入主目标 `ADScaleSystem`，链接 `Qt::Sql`；
- 本地脚本 `schema.sql` 与统一表脚本 `scale_schema.sql` 分别编译进 Qt 资源，前缀 `/db`；
- 新增自测目标 `ScaleStoreSelfTest`，与第三阶段 `DbSelfTest` 并列；
- 统一表脚本**未**并入每次启动执行的 `schema.sql` 初始化流程（遵守注意事项 3.2 / 3.3.3）。

---

## 三、验证结果（可复现）

### 3.1 构建环境

Qt 6.5.3 + GCC，`cmake -S <源码目录> -B <构建目录>` 配置通过，全目标编译链接通过：
`ADScaleSystem`、`ADScalePatientDemo`、`ADScaleRulesTest`、`ADScaleUiTest`、
`GeneralInfoDemo`、`GeneralInfoSelfTest`、`ADScaleFormsDemo`、`ADScaleFormsTest`、
`ADScaleFormsUiTest`、`DbSelfTest`、`ScaleStoreSelfTest`。

### 3.2 数据层自测

- `DbSelfTest`（第三阶段回归）：**60 项通过，0 失败**，退出码 0；
- `ScaleStoreSelfTest`（第四五阶段新增）：**24 项通过，0 失败**，退出码 0。

覆盖点：统一表安装幂等、草稿不入库、首次生效、幂等重试、同修订号内容不一致拦截、
更正 revision 递增与旧明细替换、持旧修订号拦截、缺失值落库、本地会话元数据、
草稿清理、作废级联删除、作废后会话状态。

### 3.3 发布包验收脚本复核

用自测执行器写入与 `example.sql` 等价的三份虚构脱敏样例答卷后，另开独立连接执行
发布包 `verify-sqlite.sql`（Python `sqlite3` 3.49.1，等价于命令行 `-bail` 跑法）：

```text
ISSUE_ROWS=0
```

即 `unknown_scale / missing_core / orphan_result / field_mismatch / invalid_option /
invalid_choices / invalid_number / invalid_texts / invalid_instances` 全部零问题行。

### 3.4 脚本一致性核对

- `src/data/scale_schema.sql` 正文与发布包 `sqlite.sql` 逐行一致（剔除注释与空行后 diff 无差异）；
- `resources/dict/fields.csv` 与发布包 `fields.csv` 一致；
- 映射表 `field_mapping.csv` 由 `fields.csv` 直接生成，共 943 个字段。

---

## 四、本阶段发现并处理的问题

| 问题 | 影响 | 处理 |
| ---- | ---- | ---- |
| 发布包脚本自带 `BEGIN/COMMIT`，安装层再开事务报 `cannot start a transaction within a transaction` | 统一表无法安装 | 安装层跳过脚本内 `BEGIN/COMMIT`，由安装层统一管理事务 |
| 草稿/明细行的 `hospital_id`、`response_id` 未从会话回填，落库触发非空约束失败 | 写入被数据库拦截 | 写入前以会话主键为准回填每条明细 |
| 会话记录缺 `assessment_date` 列，评估日期无法持久化 | 本地元数据不完整 | `t_scale_session` 补列，读写链路补齐 |
| 草稿与正式生效混用同一查询连接 | 同事务内读不到未提交明细 | 明细比对在同一事务内完成；JSON 规范化后再比较 |

---

## 五、边界与未做事项（留给后续阶段/其他成员）

1. **界面与模块接线**：`ScaleStore` 是纯数据层类；量表录入页面、计时器、进度条等控件由 B/E/D 接入，本阶段不注册服务、不改 `main.cpp` 模块注册。
2. **内部编码回填**：`field_mapping.csv` 的 `internal_code` / `internal_label` 两列由 D（临床资料侧）、E（神经心理侧）按各自界面内部编码回填。
3. **字段级提交前校验**：范围、精度、选项码、日期格式等提交前字典校验，随各量表模块一并落地；数据库约束负责兜底一致性。
4. **查询统计、导入导出、备份恢复、多院合并**：第六阶段任务，本阶段不实现。
5. 演示与自测数据全部为虚构脱敏样例（`hospital_a` / `p01` / `u_cui` 等），不含真实患者资料。

## 六、待团队确认事项

1. 统一表首次安装的触发入口：建议在登录后进入首个量表录入前由应用调用 `installUnifiedSchema()`；具体接入时机请 A/B 确认。
2. `t_code_dict`、`t_sync_meta` 是否保留（第三阶段遗留问题，待标准库最终拍板）。
3. 作废答卷是否需要在查询列表中默认隐藏：当前本地会话保留 `voided` 状态记录，列表过滤策略由界面侧决定。
