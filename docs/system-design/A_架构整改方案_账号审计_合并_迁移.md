# A 架构整改方案：账号审计、多医院合并、答案提供者、数据库迁移

> 提出人：成员 A（系统入口 / 主窗口 / 导航 / 医院管理 / 随访管理 / 模块集成）
> 状态：方案草案，待 C 落地数据层、B/D/E 适配界面
> 验证：`role_ui_demo/` 独立演示工程已跑通本文全部机制（不改主工程任何源文件）

---

## 0. 背景与范围

主工程当前存在四个结构性缺口（均已核对源码确认）：

| 编号 | 缺口 | 证据 |
| --- | --- | --- |
| G1 | 没有账号 / 权限 / 审计表 | `src/data/schema.sql` 只有 t_hospital、t_patient、t_visit、t_sync_meta、t_code_dict、t_scale_session、t_scale_draft_result、t_patient_profile |
| G2 | 统一结果表不记录“谁填的” | `scale_response` 仅 hospital_id / response_id / patient_id / scale_code / assessment_date / revision |
| G3 | 多医院合并只有设计 | `t_sync_meta` 注释“预留，第六阶段合并功能使用” |
| G4 | 没有数据库版本与迁移机制 | `scale_schema.sql` 注明“不具备幂等性，正式库只应执行一次”；`t_patient_profile` 注释承认“为避免 ALTER TABLE 迁移”把字段塞进扩展表 |

本文只给方案与验收口径，不直接改动 B/C/D/E 的代码。演示工程 `role_ui_demo/` 里已按本方案实现并验证：

- 迁移器（`t_schema_version` + 编号脚本 + 事务 + checksum）
- `t_user`（PBKDF2-HMAC-SHA256，12 万次迭代 + 随机盐）、`t_audit_log`（哈希链）
- `t_fill_code`（患者填写码）、`t_response_party`（答案提供者侧表）
- 按 UUID 的合并 + 冲突清单（外院库实测：新增 3 条、冲突 1 条、不覆盖）
- 真实写库链路：患者提交 → `scale_response` 1 条 + `scale_result` 3 条 + 侧表 + 审计

---

## 1. 界面风格统一到 B（已验证）

做法：界面层不再自带主题，直接使用 B 的 `resources/styles/app.qss`（资源路径 `:/styles/app.qss`，与 `ui/theme/Theme.cpp` 一致），字体用 `Theme::baseFont()` 的字体族 + 13px。

A 侧需要改的（都在 `src/app/`）：

1. `MainWindow` 骨架换成 B 的三段式：`QFrame#sideBar`（深蓝，208px）+ `QFrame#topBar`（白，56px）+ 内容区 `QWidget#contentArea`；删除主窗口里的内联颜色（`statusColor()` 那类硬编码）。
2. 首页去掉“模块 / 负责人 / 计划阶段 / 状态”进度表，改成医生工作台（待办、随访到期、统计卡片）；工程化文案只在演示模式显示。
3. 状态徽标统一用 `QLabel` + `state` 属性（draft / done / empty），与 B 的 `StatusBadge` 一致。
4. 按钮只用默认样式与 `objectName("primary")`，选项类按钮复用 B 的 `pageNavButton`。

---

## 2. 接入真实数据（已验证可行）

启动顺序（演示工程 `DemoDb::open` 已按此实现）：

```
DbConnection::instance().open(dbPath)          // 幂等 schema.sql，建基础表与字典
ScaleStore().installUnifiedSchema()            // 统一结果表，两表已存在则跳过
MigrationRunner.run()                          // 按版本号应用迁移（见第 6 节）
registerService<IPatientService>(new SqlPatientService)
registerService<IAssessmentService>(new SqlAssessmentService)
settings.setDemoMode(false)                    // 关掉演示模式
```

注意事项：

- `servicecontracts.h` 含 Q_OBJECT，凡是把 C 的服务编进新 target，都要把该头文件列入 target 源文件，否则链接期缺 vtable。
- 患者端写库统一走 `IAssessmentService`：`saveDraft` 只写本地扩展层，`submitResponse` / `correctResponse` 写统一结果表（revision 严格递增）。
- 部署时必须带 `sqldrivers/qsqlite.dll`（`windeployqt` 在链接 Qt Sql 后会自动补上）。

---

## 3. 多医院合并（G3）

### 3.1 数据包

外院导出为一个 SQLite 单文件（或 CSV + manifest），包含：t_hospital、t_patient、t_visit、scale_response、scale_result、t_response_party、t_audit_log（可选）。**自增主键不跨库传输**，一切以 UUID 对齐。

### 3.2 合并规则（演示工程 `DemoDb::mergeFrom` 已实现）

| 情况 | 处理 |
| --- | --- |
| 本地没有该 UUID | 插入；外键按 UUID 重映射到本地自增 ID（t_patient.hospital_id、t_visit.patient_id/hospital_id） |
| 本地已有且 row_version、updated_at 一致 | 跳过（幂等，可重复导入） |
| 本地已有但版本不同 | **列入冲突清单，不自动覆盖** |
| 引用的医院/患者本地不存在 | 跳过并记录原因 |
| 统一结果表 response_id 相同 | 比 revision：本地 revision 更高则跳过；外院更高或内容不同则进冲突清单 |
| 导入过程中任何失败 | 整批回滚，写审计 |

合并动作写 `t_audit_log`（action = merge，detail 记录新增/跳过/冲突数量），`t_sync_meta.merge_state` 置 1/2/3。

### 3.3 冲突裁定（A 的医院管理模块）

冲突清单展示：实体类型、UUID、本地值、外院值、双方 row_version。裁定动作三选一：保留本地 / 采用外院（本地 row_version+1，写审计）/ 两者并存（外院记录改用新 UUID）。裁定结果落 `t_sync_meta.conflict_note`。

---

## 4. 账号、权限与审计（G1）

### 4.1 表结构（演示工程 `sql/001_auth_audit.sql`）

```sql
CREATE TABLE t_user (
    user_id             INTEGER PRIMARY KEY AUTOINCREMENT,
    hospital_code       TEXT NOT NULL,          -- 多医院隔离
    account             TEXT NOT NULL,
    display_name        TEXT NOT NULL,
    role                TEXT NOT NULL DEFAULT 'doctor',   -- doctor / admin
    password_algo       TEXT NOT NULL DEFAULT 'pbkdf2-sha256',
    password_iterations INTEGER NOT NULL DEFAULT 120000,
    password_salt       TEXT NOT NULL,
    password_hash       TEXT NOT NULL,
    active              INTEGER NOT NULL DEFAULT 1,
    created_at          TEXT NOT NULL,
    UNIQUE (hospital_code, account)
);

CREATE TABLE t_audit_log (
    log_id INTEGER PRIMARY KEY AUTOINCREMENT,
    logged_at TEXT NOT NULL, actor_type TEXT NOT NULL, actor_id TEXT NOT NULL,
    hospital_code TEXT, action TEXT NOT NULL, target_type TEXT, target_id TEXT, detail TEXT,
    prev_hash TEXT NOT NULL, row_hash TEXT NOT NULL   -- 哈希链，防篡改
);
```

要点：密码只存派生值与随机盐（PBKDF2-HMAC-SHA256，12 万次）；`row_hash = sha256(prev_hash | 时间 | 操作者 | 动作 | 对象 | 详情)`，定期校验链完整性。

### 4.2 患者/家属：不建账号，用填写码

```sql
CREATE TABLE t_fill_code (
    code TEXT PRIMARY KEY, hospital_code TEXT NOT NULL, patient_uuid TEXT NOT NULL,
    visit_uuid TEXT NOT NULL, scale_code TEXT NOT NULL,
    respondent_hint TEXT NOT NULL DEFAULT 'self',   -- self / family
    status TEXT NOT NULL DEFAULT 'active', expires_at TEXT,
    used_count INTEGER NOT NULL DEFAULT 0, created_by TEXT, created_at TEXT NOT NULL
);
```

理由：老人记不住密码，用身份证登录会扩大隐私暴露面；填写码天然绑定“患者 + 随访 + 量表”，离线可校验，可设有效期与作废。

### 4.3 权限矩阵

| 角色 | 登录方式 | 可见范围 |
| --- | --- | --- |
| 医生 | 医院 + 工号 + 密码 | 本院患者、随访、全部量表、查询统计、导出合并 |
| 管理员 | 同上（role=admin） | 账号维护、审计日志查看、冲突裁定 |
| 患者/家属 | 填写码 | 仅该码绑定的患者与量表；提交后只读 |

必须记审计的动作：登录成功/失败、生成填写码、保存草稿、提交、更正、作废、导出、合并、冲突裁定、账号变更。

---

## 5. “谁填的”怎么解决（G2）

约束：统一结果表 `scale_response` / `scale_result` 来自发布包 v1.0.0，**不得改结构**。因此采用“本地侧表 + 导出关联”：

```sql
CREATE TABLE t_response_party (
    hospital_id TEXT NOT NULL, response_id TEXT NOT NULL,
    respondent_type TEXT NOT NULL,        -- patient / informant / clinician
    respondent_relation TEXT,             -- 家属与患者关系（字典 4.6）
    operator_type TEXT NOT NULL,          -- 实际录入者：doctor / patient / family
    operator_id TEXT, fill_code TEXT, recorded_at TEXT NOT NULL,
    PRIMARY KEY (hospital_id, response_id)
);
```

配套约定：

1. 界面在填表前必须选“患者本人 / 家属·知情者 / 医生评定”，落 `respondent_type`；`t_scale_session.submitter_id` 记录实际录入者（医生账号或填写码），`evaluator_id` 只在医生评定时填。
2. 导出与合并时按 `(hospital_id, response_id)` 关联侧表，统计口径按 `respondent_type` 分组（例如 FAQ 只统计 informant 的答卷）。
3. 现有 `t_scale_session` 的 submitter_id / evaluator_id 语义写进数据字典，避免各成员理解不一致。

---

## 6. 数据库版本与迁移（G4）

### 6.1 版本表与迁移器（演示工程已实现）

```sql
CREATE TABLE t_schema_version (
    version INTEGER PRIMARY KEY, name TEXT NOT NULL, checksum TEXT NOT NULL, applied_at TEXT NOT NULL
);
```

迁移器规则：

1. 脚本按编号命名（`001_xxx.sql`、`002_xxx.sql`），编译进资源；
2. 启动时按版本号升序检查，已应用的跳过；
3. 每个脚本在**一个事务**内执行，成功后写入版本号与脚本 checksum；
4. 已应用脚本的 checksum 与当前文件不一致 → 启动报错（防止有人偷改历史迁移）；
5. 失败整体回滚，程序拒绝启动并提示版本。

### 6.2 现有脚本怎么纳入

| 现状 | 处理 |
| --- | --- |
| `schema.sql`：幂等、每次启动都跑 | 保留为基线（版本 001 之前的“前置初始化”），只允许幂等语句 |
| `scale_schema.sql`：一次性、不幂等 | 改成迁移 `002_unified_result.sql`，由迁移器执行一次 |
| `t_patient_profile` 这类“为避免 ALTER TABLE 而加的扩展表” | 迁移机制上线后一律走正式迁移（ALTER TABLE + 数据回填），不再新增扩展表 |

### 6.3 迁移纪律

只增不改：不允许修改已发布的迁移脚本；字段变更必须新编号。升级前自动备份数据库文件（`*.bak-<版本号>`），迁移失败可回滚到备份。

---

## 7. 落地顺序与验收

| 步骤 | 负责人 | 内容 | 验收标准 |
| --- | --- | --- | --- |
| 1 | C | 迁移器 + `t_schema_version`；`scale_schema.sql` 转为迁移 002 | 旧库升级不丢数据；重复启动幂等 |
| 2 | C | `t_user` / `t_audit_log` / `t_fill_code` / `t_response_party` 迁移 | 演示工程同款表结构；审计哈希链可校验 |
| 3 | A | 登录页、角色外壳、填写码生成入口（`src/app/` + 医院/随访模块） | 医生凭账号登录、患者凭码进入、退出登录 |
| 4 | B/D/E | 量表页填写前选答案提供者；提交时写侧表 | 每份答卷都能查到 respondent_type |
| 5 | C + A | 导出包与合并器；冲突清单接口 | 外院包导入后新增/跳过/冲突数量正确，冲突不覆盖 |
| 6 | 全员 | `ctest` 注册 14 套自测；`setDemoMode(false)` | `ctest --test-dir build` 全绿 |

---

## 附：演示工程验证结果

演示库 `role_ui_demo/build/role_demo.db`（真实 SQLite，走 C 的数据层）：

- 迁移：v1 `001_auth_audit.sql`、v2 `002_fill_code_party.sql` 已应用（`t_schema_version` 2 行）
- 账号：3 个医生账号（PBKDF2 派生值），登录成功/失败均写审计
- 填写码：5 个，绑定患者 + 随访 + 量表
- 草稿：FAQ 草稿 2 题，只写 `t_scale_session` / `t_scale_draft_result`
- 提交：PSQI 提交后 `scale_response` 1 条、`scale_result` 3 条、`t_response_party` 记录 respondent_type=patient
- 合并：外院样例库导入 → 新增 3 条、冲突 1 条（`t_patient` 本地 row_version=1 / 外院 2），不覆盖
