# D_Phase3_Report

**负责人：** D（临床资料与临床量表）
**阶段：** 第三阶段 — Qt 工程、数据库和基础管理
**日期：** 2026-12-03
**版本：** v0.3.0-phase3

---

## 一、本阶段分工与交付物

| 项目 | 本阶段分工 | 交付状态 |
| ---- | ---------- | -------- |
| 临床字段映射表 | 核对临床字段与患者、随访的关系 | ✅ 已完成（197 个字段编码全量落点） |
| 一般资料页面初版 | 封面、知情同意、A1–A10 的界面与交互 | ✅ 已完成（已接入主窗口导航） |
| 测试数据 | 覆盖正常、边界与异常场景的虚构数据 | ✅ 已完成（7 例，可自动执行断言） |
| 模块接入 | 按 A 的 `IModule` 约定覆盖占位模块 | ✅ 已完成（id `scale-clinical`，状态"开发中"） |
| 数据落库 | 写入 SQLite | ⚠️ 未开始（内存 Mock，待 C 的 DAO 合入） |
| 量表计分 | HAMD/HAMA/GDS/SCD 计分规则 | ⏸ 第四、五阶段 |

**本阶段交付物：**
- ✅ 临床字段映射表：`docs/system-design/D-临床字段映射表.md`
- ✅ 一般资料页面初版：`src/scales/clinical/generalinfo/`
- ✅ 测试数据与执行器：`tests/data/`、`GeneralInfoSelfTest`

---

## 二、主要工作内容

### 2.1 临床字段映射表（197 个字段编码）

1. 以第二阶段字段字典（`D-临床字段设计.md`）为唯一输入，为 197 个字段编码逐条指定唯一存储位置，不新增业务表、不新增字典表。
2. 落点分布：`t_patient` 18 项、`t_visit` 1 项、`t_scale_answer` 173 项、`t_scale_record.total_score` 4 项、不落库 1 项（年龄由出生日期派生）。
3. 制定 5 条落点总则：有列优先（R1）、无列进 EAV（R2）、总分冗余（R3）、派生不存（R4）、同一字段单写（R5）。
4. **确定患者级 / 随访级边界**：以"跨随访是否可能变化"为判据。既往史与个人史中的"服药是否规律""血压是否稳定"等当下状态字段归为随访级，避免第二次随访覆盖基线记录。
5. 给出 `t_scale_answer` 的列选择规则：选项编码写 `answer_code`、计数写 `answer_num`、文本写 `answer_text`。据此识别出 `B11.1`、`B11.2` 语义为"人数"而非选项编码，须写 `answer_num`。
6. 列出 5 项待确认（4 项对 C、1 项对组长），每项附默认实现，不阻塞后续开发。
7. 提供单事务写入顺序（第 6 节），供 `SqlGeneralInfoRepository` 直接照写。

### 2.2 一般资料页面初版

1. **界面范围**：封面（姓名、身份证、性别、出生日期、身高、体重、教育年限、职业、职业类型、婚姻、手机 1/2、微信、住址、病例来源、研究者、开始日期、诊断、备注）+ 知情同意（勾选状态、受访者签名与日期、研究者签名与日期）+ A1–A10 共 10 题。
2. **条件逻辑**：
   - A9.1 = 2（与家人同住）时显示 A9.2 同住人员；其余取值隐藏该行，并清空已填内容；
   - A9.2 勾选"其他"时显示"其他同住人员说明"并改为必填；
   - A9.2 中"NA"与具体人员互斥，双向自动取消；
   - 未勾选"已签署知情同意"时，四个签署字段置灰不可填。
3. **校验规则（共 17 条）**：
   - 必填 3 条：姓名、性别、A9.1 居住安排；
   - 格式 8 条：身份证 18 位（末位可为 X）、出生日期不晚于今天、开始日期不晚于今天、开始日期不早于出生日期、身高 50–250 cm、体重 20–300 kg、手机号 1/2 各 11 位且 1 开头；
   - 条件必填 6 条：勾选已签署后受访者签名、受访者日期、主试签名、主试日期四项必填；A9.1=2 时 A9.2 至少选一项；A9.2 选"其他"时说明必填。

   错误在底部汇总列出，焦点自动定位到第一个错误控件。
4. **未填写与 0 值区分**：单选题、数值题使用 `std::optional` 承载，`nullopt` 表示未填写，`0` 是合法值。教育年限 0 年可正常保存，界面显示"0 年"而非"未填写"。
5. **派生显示**：填入出生日期后自动显示年龄，不单独存储。
6. **脏标记**：任何字段变更置 `isDirty`，切换患者前提示放弃修改。
7. **解耦设计**：页面只依赖 `IGeneralInfoRepository`（`load` / `saveDraft` / `submit` 三个方法），不引用主窗口、导航或数据库 DAO；数据以 `字段编码 → 值` 的映射输出，落库方式由 repository 决定。

### 2.3 测试数据与执行器

1. 编写 7 个虚构用例，覆盖典型完整档案、独居条件清空、最小必填 + 0 值、格式越界、条件必填、必填缺失、条件子项缺失。
2. 每个用例同时给出输入（`fields`）与期望（`expect`）：错误条数、错误关键字、提交是否放行、落库值、不应出现的编码、年龄推算结果。
3. 实现 `GeneralInfoSelfTest` 执行器，按"预置 → 加载 → 校验 → 提交 → 重读核对"流程自动断言，失败返回退出码 1，可直接用于验收与回归。
4. 年龄断言不硬编码：执行器用逐年累加生日的独立算法与页面结果比对，用例不会因跨年失效。
5. 输出编码按去向自适应：控制台 UTF-8、管道（Qt Creator 应用程序输出）系统本地编码、重定向文件 UTF-8，并支持 `--utf8` / `--local` 强制指定。

### 2.4 模块接入

1. 按 A 的 `模块接口说明.md`，实现 `ClinicalModule`（`IModule`），id 沿用占位模块的 `scale-clinical`，注册后自动覆盖占位页，主窗口代码无需改动。
2. 新增 `ClinicalModulePage` 作为模块宿主：模块标题与状态说明、演示患者切换（王秀兰 / 李国强 / 新建）、重新加载，内嵌 `GeneralInfoPage`。
3. 模块状态标注为 `InProgress`（"开发中"），不宣称量表已完成；模块说明中明确数据为内存演示数据。
4. `CMakeLists.txt` 解决与 A 的合并冲突：保留 A 的源码分组与 windeployqt 部署，新增 `CLINICAL_SOURCES` 并入 `ADScaleSystem`，同时保留 `GeneralInfoDemo`、`GeneralInfoSelfTest` 两个独立目标作回归工具。

---

## 三、构建与运行记录

### 3.1 环境

| 项目 | 版本 |
| ---- | ---- |
| 操作系统 | Windows |
| Qt | 6.12.1（MinGW 64-bit） |
| 编译器 | GNU 15.1.0（MinGW-w64） |
| CMake | 3.30.5 |
| 构建方式 | Ninja |

### 3.2 构建步骤

```bash
# 主程序（含临床模块）
cmake -S . -B build/verify_p3 -G Ninja -DCMAKE_PREFIX_PATH=C:/Qt/Qt6/6.12.1/mingw_64
cmake --build build/verify_p3 --target ADScaleSystem
./build/verify_p3/ADScaleSystem.exe

# 测试数据执行器
cmake --build build/verify_p3 --target GeneralInfoSelfTest
./build/verify_p3/GeneralInfoSelfTest.exe --utf8

# 页面单独调试（不启动主窗口）
cmake --build build/verify_p3 --target GeneralInfoDemo
```

Qt Creator 中打开根目录 `CMakeLists.txt`，选择 Qt 6.12.1 MinGW 64-bit Kit，在目标选择器中切换 `ADScaleSystem` / `GeneralInfoDemo` / `GeneralInfoSelfTest`。

### 3.3 验证结果

| 验证项 | 结果 |
| ------ | ---- |
| CMake 配置 | ✅ 通过，无错误 |
| 编译链接（主程序） | ✅ 通过，生成 `ADScaleSystem.exe` |
| 编译链接（两个独立目标） | ✅ 通过 |
| 主窗口导航 | ✅ 左侧出现"临床资料与量表"，状态"开发中"，点击可加载 |
| 页面渲染 | ✅ 表单完整显示，演示患者数据正确加载，年龄自动推算 |
| 测试执行器 | ✅ `合计 7 例：通过 7 例，失败 0 例`，退出码 0 |
| 断言有效性（故障注入） | ✅ 篡改两处期望值后执行器如实报错，退出码 1 |
| 映射表自检 | ✅ 字段数 197/197；编码集合完全一致；21 个列名均存在于 C 的 schema；页面输出 31 个编码全部覆盖 |
| 条件逻辑 | ✅ 独居隐藏并清空 A9.2；勾选"其他"出现必填说明；NA 与其他人员互斥 |
| 0 值与未填写 | ✅ 教育年限 0 显示"0 年"；身高体重留空显示"未填写" |

---

## 四、数据存取现状与落库接入说明

- **当前实现**：`MockGeneralInfoRepository` 为进程内内存存储，关闭程序即丢失，不创建任何数据库文件。
- **页面契约**：页面只调用 `IGeneralInfoRepository::load / saveDraft / submit`，输出 `字段编码 → 值`，不感知存储介质。
- **接入点**：新增 `SqlGeneralInfoRepository` 实现同一接口，将 `ClinicalModulePage` 中的构造参数由 Mock 改为该实现即可，页面代码无需改动。
- **写入顺序**：见映射表第 6 节单事务流程——`t_patient`（新增或更新）→ `t_visit`（基线随访）→ `t_scale_record`（`scale_code` = `GENERAL` / `CONSENT`）→ `t_scale_answer` 逐条 upsert。任一步失败整体回滚。
- **前置依赖**：C 的 `DbConnection` 与 `schema.sql` 初始化。若 C 的 DAO 迟迟未合入，可直接用 `QSqlQuery` 按 `schema.sql` 实现，仅依赖表结构、不依赖 C 的 DAO 类。

---

## 五、虚构测试数据

全部为虚构数据，不含任何真实患者信息。

| 用例 | 场景 | 覆盖要点 |
| ---- | ---- | ---- |
| GI-01 | 王秀兰，与家人同住，信息齐全 | 知情同意全填；A9.2 = 子女/孙子女/其他（编码 2,3,5）+ 说明"保姆"；身份证末位 X；身高 158.5 保留小数；教育年限 6 年 |
| GI-02 | 陈国强，独居，输入中故意残留 A9.2（"2,5" + 说明） | 提交后 A9.2 与说明编码必须不存在，验证条件清空生效 |
| GI-03 | 赵敏，最小必填档案 | 仅姓名、性别、居住安排即可提交；教育年限 0 年落库为 0；无出生日期时不得产生年龄编码 |
| GI-04 | 李伟，4 处格式越界 | 身份证 123、出生 2999-01-01、身高 999 cm、手机 12345 → 恰好 4 条错误并拒绝提交 |
| GI-05 | 孙丽，条件必填 | 勾选已签署但签名与日期全空 → 4 条错误 |
| GI-06 | 无名，必填缺失 | 姓名、性别、居住安排为空 → 3 条错误 |
| GI-07 | 周洋，条件子项缺失 | 同住选"其他"（编码 5）未写说明 → 1 条错误，且不重复报"至少选择一项" |

用例文件：`tests/data/general_info_cases.json`；使用说明：`tests/data/README.md`。

---

## 六、已知问题与后续计划

| 编号 | 问题 | 影响 | 负责人 | 计划 |
| ---- | ---- | ---- | ------ | ---- |
| 1 | 数据为内存存储，关闭程序丢失 | 无法持久化 | D（配合 C） | C 的 DAO 合入后实现 `SqlGeneralInfoRepository` |
| 2 | 身高、体重在 `t_patient` 无对应列 | 查询统计需 JOIN 答案表 | C 确认 | 建议加两列；不加亦可运行 |
| 3 | `t_patient.occupation` 为 TEXT，字段字典 A7 为 INTEGER | 若存自由文本，职业分布无法聚合 | D + C | 按映射表默认实现存编码字符串（"1"–"4"），标签由 `t_code_dict` 翻译；页面输出整数，由 repository 转字符串 |
| 4 | 患者标识口径不一致：A 的 `PatientRecord` 用 uuid，C 的 `t_patient` 用整数主键 | 第四阶段接真实患者前须统一 | A + C + D | 倾向沿用整数主键并同步 uuid |
| 5 | 知情同意双签与主试日期在 `t_patient` 无列 | 只能落 `CONSENT` 记录答案行 | C 确认 | 按默认实现先跑 |
| 6 | 字段字典中身高、体重仅写 ">0"，未记录上下限；页面按临床合理区间校验（身高 50–250 cm、体重 20–300 kg） | 字典与实现不一致，异常值被拒时无文档依据 | D | 建议把区间写入字典；如需放宽，改一处校验即可 |
| 7 | 手机号只收 11 位大陆手机号，座机无法录入 | 原表若含座机需另行处理 | D | 已统一口径并在字段字典注明 |
| 8 | 仅交付一般资料一页，既往史、个人史、SCD、HAMD、HAMA、GDS 未实现 | 临床模块不完整 | D | 第四、五阶段 |
| 9 | 仓库 `.gitignore` 为空文件 | `build/`、`.qtcreator/` 易被误提交 | A | 建议补忽略规则 |

---

## 七、阶段结论

**结论：通过。**

- 三项交付物齐全：临床字段映射表（197 项）、一般资料页面初版、测试数据（7 例 + 执行器）。
- 页面已按 A 的模块接口接入主窗口导航，不再是独立程序；工程实际构建并启动验证。
- 测试数据可自动执行并断言，且经故障注入验证断言有效。
- 未实现部分（落库、量表计分、其余量表页面）已在模块状态与本文档中明确标注，未以空白页或占位逻辑冒充交付。
- 待条件：C 的 DAO 合入后完成落库；A 与 C 统一患者标识口径。两者均不阻塞第四阶段的页面开发。

---

## 八、交付文件清单

```text
src/scales/clinical/ClinicalModule.h/.cpp                  # IModule 实现（id: scale-clinical）
src/scales/clinical/ClinicalModulePage.h/.cpp              # 模块宿主页（演示患者切换 + 内嵌表单）
src/scales/clinical/generalinfo/GeneralInfoPage.h/.cpp     # 一般资料页面
src/scales/clinical/generalinfo/GeneralInfoData.h/.cpp     # 数据载体与字段编码转换
src/scales/clinical/generalinfo/IGeneralInfoRepository.h   # 存取抽象
src/scales/clinical/generalinfo/MockGeneralInfoRepository.h/.cpp  # 内存实现
src/scales/clinical/generalinfo/demo_main.cpp              # 页面单独调试入口
src/scales/clinical/generalinfo/GeneralInfoSelfTest.cpp    # 测试数据执行器
tests/data/general_info_cases.json                         # 7 个虚构用例
tests/data/README.md                                       # 用例使用说明
docs/system-design/D-临床字段映射表.md                     # 197 个字段编码落点
docs/system-design/D-临床字段设计.md                       # 手机号口径同步修改
docs/phase_report/D_Phase3_Report.md                       # 本阶段报告
src/main.cpp                                               # 注册 ClinicalModule（覆盖占位）
CMakeLists.txt                                             # 并入 CLINICAL_SOURCES，保留独立目标
```
