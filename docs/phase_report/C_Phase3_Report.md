# C_Phase3_Report

**负责人：** C（数据库负责人）
**阶段：** 第三阶段 — Qt 工程、数据库和基础管理
**日期：** 2026-12-09
**版本：** v0.3.0-phase3
**分支：** `C`

---

## 一、本阶段分工与交付物

| 项目 | 本阶段分工 | 交付状态 |
| ---- | ---------- | -------- |
| SQLite 连接 | 打开/关闭本地库、连接参数 | ✅ 已完成（`src/data/DbConnection.*`） |
| 数据库初始化 | 建库建表、编码字典初始化 | ✅ 已完成（`src/data/schema.sql`，随程序编译为资源） |
| 医院表 | 表结构 + 数据访问类 | ✅ 已完成（`HospitalDao`） |
| 患者表 | 表结构 + 数据访问类 + 软删除 | ✅ 已完成（`PatientDao`） |
| 随访表 | 表结构 + 数据访问类 | ✅ 已完成（`VisitDao`） |
| 工程接入 | 编入主目标、链接 `Qt::Sql` | ✅ 已完成（`CMakeLists.txt`） |
| 自动化验证 | 可复现的自测证据 | ✅ 已完成（`DbSelfTest`，60 项断言全通过） |
| 查询统计、导出、合并 | 第六阶段任务 | ⏸ 不在本阶段 |

**本阶段交付物：**

- ✅ 建库脚本：`src/data/schema.sql`
- ✅ 数据库连接类：`src/data/DbConnection.h` / `DbConnection.cpp`
- ✅ 数据访问类：`src/data/Dao.h` / `Dao.cpp`（医院、患者、随访三张表）
- ✅ 自测执行器：`src/data/db_selftest.cpp`（目标 `DbSelfTest`）
- ✅ 工程说明：`docs/database/phase3-implementation/04_第三阶段_数据库工程说明.md`

---

## 二、主要工作内容

### 2.1 表结构（5 张表）

| 表 | 列数 | 说明 |
| --- | ---- | ---- |
| `t_hospital` | 11 | 本机自增主键 + 全局 `hospital_uuid`，编码唯一 |
| `t_patient` | 27 | 建档医院外键、院内编号、身份证（合并匹配键）、一般资料、知情同意 |
| `t_visit` | 18 | 患者/医院双外键、随访序号与类型、就诊日期、状态 |
| `t_sync_meta` | 10 | 第六阶段多医院合并的元数据预留表 |
| `t_code_dict` | 5 | 编码字典，界面把库内编码翻译成中文 |

设计遵循三条约定：本地自增主键只用于本机关联，跨设备靠 `*_uuid`；时间统一 `YYYY-MM-DD` / `YYYY-MM-DD HH:MM:SS` 文本；删除一律软删除。

与第二阶段数据字典逐列核对：`t_hospital` / `t_patient` / `t_visit` / `t_sync_meta` 的文档字段全部存在，
schema 仅多出统一的四个审计列（`row_version`、`sync_status`、`created_at`、`updated_at`），
以及数据字典中单列的"审计字段"一行。

额外补充一条部分唯一索引：`uq_patient_local_code(hospital_id, patient_no)`，
把"院内编号只在所属医院内唯一"的规则交给数据库保证，同时排除软删除行，避免删除后编号被永久占用。

### 2.2 数据库连接类

- 单例、固定连接名，重复 `open` 不会产生重复连接；
- 打开前自动创建父目录（首次启动数据目录可能不存在）；
- 建库脚本编译为 Qt 资源（`:/db/schema.sql`），与工作目录无关；
- 建库语句整体包在事务里执行，任一条失败整体回滚，不留"建了一半"的库；
- 脚本解析器会跳过 `--` 注释、识别字符串字面量，不会在注释里的分号处截断；
- 统一设置 `foreign_keys=ON`、`journal_mode=WAL`、`busy_timeout=5000`；
- 驱动缺失时给出中文提示（"Qt SQL 驱动 QSQLITE 不可用…"），而不是笼统的 `Driver not loaded`。

### 2.3 数据访问类

三个 DAO，统一用 `QVariantMap` 收发，键名即列名，界面可直接搬运控件值：

| DAO | 方法 |
| --- | --- |
| `HospitalDao` | `insert / update / getById / listAll` |
| `PatientDao` | `insert / update / softDelete / getById / getByUuid / search` |
| `VisitDao` | `insert / update / getById / listByPatient / listByHospital / latestByPatient` |

共同行为：新增时自动生成 UUID、时间戳、版本号并回写主键；失败通过 `err` 回传中文原因不抛异常；
更新/删除时用 `numRowsAffected()` 判断"记录不存在"，避免把"没改到任何行"当成成功。

随访 `insert` 做了三处界面友好处理：`hospital_id` 按患者所属自动补齐、`visit_seq` 自动接续、
`visit_type` / `status` 给默认值，界面只填患者与日期即可建档。

---

## 三、验证结果（可复现）

### 3.1 构建

Qt 6.5.3 + GCC，`cmake --build` 全目标编译链接通过：
`ADScaleSystem`、`ADScalePatientDemo`、`ADScaleRulesTest`、`ADScaleUiTest`、`GeneralInfoDemo`、`GeneralInfoSelfTest`、`DbSelfTest`。
主程序以 `QT_QPA_PLATFORM=offscreen` 启动进入事件循环，无崩溃。

### 3.2 数据层自测

`DbSelfTest` 在 `QTemporaryDir` 里真实建库并断言：

```text
ADScaleSystem 数据层自测（第三阶段：医院 / 患者 / 随访）
建库脚本：:/db/schema.sql
...
通过 60 项，失败 0 项
全部通过，退出码 0。
```

覆盖：建表与字典初始化、外键开启、医院增改查与编码唯一、患者增改查与 UUID 读写、
模糊查询（含 `%` 转义）、院内编号唯一、外键拦截、随访序号自增与最近随访、事务回滚、
软删除、二次启动幂等。

### 3.3 schema.sql 独立验证

用 `sqlite3` 命令行连续执行三次建库脚本：均 `exit=0`，表恒为 5 张、字典恒为 24 条。

---

## 四、本阶段发现并修复的问题

| 问题 | 影响 | 处理 |
| --- | --- | --- |
| 建库脚本用裸 `INSERT` 写字典，而 `open()` 每次启动都执行脚本 | **第二天打不开数据库**：第二次启动时唯一约束冲突 → `open()` 返回 false | 改为 `INSERT OR IGNORE`，并回归验证三次启动 |
| 代码以 `0X_第三阶段_*.cpp` 形式放在 `docs/` 下，未进 CMake | 完全不参与编译，等于没有交付 | 移入 `src/data/`，按项目命名规范改名，编入主目标 |
| 未链接 `Qt::Sql` | `QSqlDatabase` 无法编译 | `find_package(... Sql)` + `target_link_libraries(... Qt::Sql)` |
| `close()` 在本地 `QSqlDatabase` 句柄仍存活时 `removeDatabase` | Qt 告警 "connection is still in use" | 先释放句柄再移除连接 |
| 单例作为函数内静态对象，析构发生在 `QCoreApplication` 销毁之后 | 退出瞬间 SIGSEGV（实测） | 改为不回收的单例（`static DbConnection *`），注释说明原因 |
| 建库脚本按 `;` 朴素切分 | 注释中出现分号会截断语句 | 写了一个小解析器，跳过 `--` 注释、识别字符串字面量 |
| `search` 的 `LIKE` 未转义 | 输入 `%` 会匹配全表 | 转义 `% _ \` 并使用 `ESCAPE '\'` |
| 阶段说明文档里的文件名（`04_`/`05_`/`06_`/`07_`）与实际文件（`01_`/`02_`/`03_`/`04_`）不一致 | 评审按文档找不到文件 | 文档按实际交付物重写 |

---

## 五、与 main 的同步情况

- 本分支已合并 `origin/main`（32 个提交），无冲突；
- 合并后 main 自身无法配置构建，原因在 `CMakeLists.txt` 与 `src/main.cpp`（
  由 D 的 `Merge branch 'main' into D` 引入，`set(CLINICAL_SOURCES` 缺右括号、
  `registerModule(new ads::PlaceholderModule(` 少一行），与本模块无关；
- 为让本分支可验证，在单独提交里补回了这些缺失内容，PR 说明中已标注，交由 A 决定是否在 main 上统一修。

---

## 六、待团队确认事项

1. **数据库标准选型**：本阶段各组提交的库结构需要比对后选一份作为标准。建议比对维度见 PR 说明。
2. `t_code_dict` 是否保留：第三阶段只有"初始化字典数据"的需求，本实现顺手加了一张字典表承载；
   若标准库不采用，可去掉该表，改为界面常量。
3. `t_sync_meta` 是否保留：第六阶段合并功能才用，表已建但目前无代码写入。
4. 医院"所在地区"与"地址"是否为同一字段：本实现只保留 `address` 一列（与数据字典一致）。
5. 随访删除策略：本阶段 DAO 不提供删除随访的方法，避免量表记录悬挂；如需作废随访，建议改为状态位而不是删行。

---

## 七、下一阶段准备

- 第四阶段：量表答案保存/加载/草稿与提交状态，将在 `01b_第四阶段预留_schema_scale.sql` 基础上落地，
  届时本阶段的 `DbConnection` 与事务接口可直接复用。
- 需要 A 决定：是否在本阶段末把主窗口从 `Demo*` 服务切换到 SQLite（数据层已就绪）。