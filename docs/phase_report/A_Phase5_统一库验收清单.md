# A 第五阶段 · 统一结果数据库验收清单

**制定人：** A（组长）
**日期：** 2026-12-23
**版本依据：** 《AD 量表统一结果数据库 v1.0.0》发布包（`D:/AD量表统一结果数据库-v1.0.0.zip`）
**适用范围：** 第五阶段接入验收、第六阶段联调复核、第七阶段最终验收
**当前状态：** 开发机 SQLite 3.53.1 与 Qt 6.12.1 SQL 插件已通过自测；目标部署环境待实测

---

## 一、发布包与版本管理

| 编号 | 验收项 | 判定标准 | 当前结果 |
| ---- | ------ | -------- | :------: |
| V-01 | 发布包版本明确 | 批次说明与阶段文档注明 `v1.0.0` | ✅ 已注明 |
| V-02 | `SHA256SUMS` 逐项核对 | 9 个文件哈希全部一致，发布包未被改动 | ✅ 一致 |
| V-03 | 字典副本一致 | 仓库 `resources/dict/fields.csv` 与发布包 `fields.csv` SHA256 一致 | ✅ 一致 |
| V-04 | 建表脚本副本一致 | `src/data/scale_schema.sql` 与发布包 `sqlite.sql` 剔除注释后逐行一致，STRICT、列名、约束、索引未改 | ✅ 一致 |
| V-05 | 验收脚本副本可用 | 发布包 `verify-sqlite.sql` 可直接用于独立连接验收 | ✅ 可用 |

---

## 二、建表与迁移验收

| 编号 | 验收项 | 判定标准 | 当前结果 |
| ---- | ------ | -------- | :------: |
| V-06 | 只执行一次 | `scale_schema.sql` 未并入每次启动执行的 `schema.sql`；由 `ScaleStore::installUnifiedSchema()` 一次性安装 | ✅ 已实现 |
| V-07 | STRICT 两表 | `scale_response`、`scale_result` 均为 STRICT 表，主键分别为 `(hospital_id, response_id)` 与 `(hospital_id, response_id, field_code, occurrence_key)` | ✅ 启动后实测 STRICT=True |
| V-08 | 外键与级联 | `scale_result` 外键指向主表，`ON DELETE CASCADE` 生效 | ✅ `ScaleStoreSelfTest` T22 通过 |
| V-09 | 重复启动幂等 | 两表均已存在时跳过建表脚本，重复启动无报错、无数据损失 | ✅ 多次 offscreen 启动验证 |
| V-10 | 本地扩展表关联 | `t_scale_session`、`t_scale_draft_result` 保存版本/填写者/计时/状态/草稿，通过 `(hospital_id, response_id)` 关联统一表 | ✅ 已落库 |

---

## 三、字段映射与编码验收

| 编号 | 验收项 | 判定标准 | 当前结果 |
| ---- | ------ | -------- | :------: |
| V-11 | 编码覆盖 | 纳入的 26 个 `scale_code` 全部命中公共字典 | ✅ 26/26 |
| V-12 | 核心字段覆盖 | 每份答卷至少写入一个 `core=1` 字段；26 个表单均含核心字段（共 66 个） | ✅ 字典核对通过 |
| V-13 | 字段路径原样 | `field_code` 原样保留点号、方括号与大小写，如 `situations[q1].response`、`b2_2.systolic` | ✅ 一致 |
| V-14 | 字典属性逐字复制 | `purpose`、`value_type`、`core` 与 `fields.csv` 一致 | ✅ 943/943 |
| V-15 | 映射基线表完整 | `resources/dict/field_mapping.csv` 943 行与字典 `(scale_code, field_code)` 集合完全一致 | ✅ 一致 |
| V-16 | 内部编码回填 | `internal_code` / `internal_label` 由 D/E 回填，不擅自编造 | ⚠️ 待 D/E 回填（943 行当前为空） |

---

## 四、写入、更正与答案状态验收

| 编号 | 验收项 | 判定标准 | 当前结果 |
| ---- | ------ | -------- | :------: |
| V-17 | 草稿不写统一表 | 草稿只写本地扩展表，统一表保持上一份有效结果 | ✅ `ScaleStoreSelfTest` T02/T20 通过 |
| V-18 | 首次生效 | 同一事务写主表 `revision=1` 与全部明细，失败整体回滚 | ✅ T03–T06 通过 |
| V-19 | 幂等重试 | 同修订号且内容相同返回 Ok，内容不同返回 Conflict | ✅ T07–T09 通过 |
| V-20 | 更正生效 | 校验预期旧 revision，UPDATE 确认影响 1 行后才删旧明细写新明细，revision 严格 +1；持旧修订号拦截回滚 | ✅ T10–T16 通过 |
| V-21 | 作废级联 | 核对修订号后删主表，明细级联删除，本地会话置 `voided` | ✅ T21–T23 通过 |
| V-22 | 有效 0 分 | 数值 `0`、选项 `"0"` 按 `answered` 写入，不视为未填 | ✅ B/E/C 三层一致 |
| V-23 | 明确缺失 | 写 SQL `NULL`（不写 JSON `null`/空串/替代分），标注对应 `answer_state`；NA 配 `option_code` | ✅ T17–T18、B 43 个缺失选项抽样通过 |
| V-24 | 未采集不写行 | 未采集字段不生成 `scale_result` 明细 | ✅ B/C/E 一致 |
| V-25 | 多选与互斥 | 多选按字典顺序、互斥项单独选、`allow_empty` 才写 `[]` | ✅ B 规则测试通过 |
| V-26 | 主键口径 | `hospital_id` 用医院编码、`response_id` 用答卷标识、`patient_id` 用脱敏稳定标识，不使用自增整数主键 | ⚠️ 接口层已按字符串实现；与 C 第三阶段自增患者主键的映射待第六阶段打通 |

---

## 五、验收脚本独立连接执行

**执行要求（必须全部满足）：**

1. 每次验收重新打开独立数据库连接，不复用业务连接；
2. 不在业务事务内运行 `verify-sqlite.sql`；
3. 用真实写入流程（非仅 `example.sql`）生成样例答卷后再执行验收；
4. 所有问题查询返回零行：`unknown_scale` / `missing_core` / `orphan_result` / `field_mismatch` / `invalid_option` / `invalid_choices` / `invalid_number` / `invalid_texts` / `invalid_instances`。

| 编号 | 验收项 | 判定标准 | 当前结果 |
| ---- | ------ | -------- | :------: |
| V-27 | 独立连接执行 | 重开连接、非业务事务内执行发布包脚本 | ✅ C 已按此执行 |
| V-28 | 问题行数 | `ISSUE_ROWS=0`（输出证据 `C_Phase4-5_VerifyScript_输出.txt`） | ✅ 0 行 |
| V-29 | 目标环境 SQLite 版本 | 实测 Qt SQL 插件 SQLite 版本支持 STRICT 与 JSON 函数 | ✅ 开发机 Qt 6.12.1 通过 `ScaleStoreSelfTest`；⚠️ 目标部署环境待实测 |

---

## 六、验收结论栏

| 阶段 | 验收结论 | 评审人 | 备注 |
| ---- | -------- | ------ | ---- |
| 第五阶段（集成版本） | **有条件通过** | A（组长） | V-01～V-15、V-17～V-25、V-27～V-29（开发机）通过；V-16 内部编码回填、V-26 患者主键映射与目标环境实测待第六阶段闭环 |
| 第六阶段联调 | 待测 | — | 增加 B ↔ C 直连、D/E 回填、患者主键映射 |
| 第七阶段最终验收 | 待测 | — | 独立连接复跑 `verify-sqlite.sql` + `SHA256SUMS` 核对 |
