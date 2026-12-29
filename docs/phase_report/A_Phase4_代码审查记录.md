# A 第四阶段 · 代码审查记录

**审查人：** A（组长）
**审查日期：** 2026-12-20
**审查对象：** main 分支集成状态 + A/B/C/D/E 各成员分支待合并代码
**审查依据：** `docs/system-design/模块接口说明.md`、`docs/requirements/功能范围说明.md`、`AD 量表统一结果数据库 v1.0.0`
**对应阶段：** 第四阶段（通用表单和第一批量表）

---

## 一、审查范围与方法

| 审查项 | 内容 |
| ------ | ---- |
| 接口一致性 | 各模块 `IModule` 实现的 id、状态、owner、注册覆盖机制 |
| 服务契约 | `servicecontracts.h` 接口与各成员实际取用方式 |
| 命名规范 | 文件命名、类名、头文件保护宏、字符串字面量写法 |
| 构建集成 | CMake 源文件分组、目标依赖、资源引用 |
| 构建验证 | 强制重新编译 main 集成版本 |
| 数据接入 | C 分支数据层与统一结果数据库的兼容性 |

方法：静态阅读各分支源码与 CMake 配置，比较接口约定与实现差异，在现有构建目录对 main 做强制重编译验证。

---

## 二、构建验证结果

在 `build/` 目录用已有 CMake 缓存（`E:/QT/Tools/CMake_64/bin/cmake.exe` + Ninja）强制重编 `src/main.cpp` 后构建：

| 验证项 | 结果 |
| ------ | ---- |
| CMake 配置读取 | 通过（Qt6_DIR = `E:/QT/6.12.1/mingw_64`） |
| 强制重编译 main.cpp | 通过，无编译错误 |
| ADScaleSystem.exe 链接 | 通过 |
| windeployqt 运行库部署 | 通过（Qt6Core/Gui/Network/Svg/Widgets、MinGW 运行库） |
| 独立目标 | `ADScalePatientDemo`、`ADScaleRulesTest`、`ADScaleUiTest`、`GeneralInfoDemo`、`GeneralInfoSelfTest` 配置存在 |

**结论：** 当前 main 分支（提交 `995239d`）可构建、可部署，集成版本状态正常。构建目录中 `ADScaleSystem.exe` 生成时间为 12 月 9 日，与第四阶段日期一致。

---

## 三、接口一致性审查

### 3.1 已接入模块

| 模块 | 文件 | id | 状态 | owner | 审查结论 |
| ---- | ---- | ---- | ---- | ---- | -------- |
| 患者管理 | `src/ui/patient/PatientModule.h` | `patient` | InProgress | B | 接口完整，符合约定 |
| 临床资料 | `src/scales/clinical/ClinicalModule.h` | `scale-clinical` | InProgress | D | 接口完整，符合约定；状态如实标注 |

两者均正确实现 `IModule` 全部纯虚函数，通过 `createWidget` 从 `ModuleContext` 取服务，未在页面内直接操作数据库，符合"页面不直接执行 SQL"的约定。

### 3.2 模块注册覆盖机制

当前 `src/main.cpp` 的注册顺序正确：先注册占位模块，再注册真实模块，同 id 覆盖，导航顺序保持不变。提交 `995239d` 已修复此前的注册顺序问题。

**发现的问题（C 分支）：** C 分支 `src/main.cpp` 把 `PatientModule` 与 `ClinicalModule` 注册在占位模块**之前**。由于注册表采用"同 id 后注册覆盖先注册"，该写法会让随后注册的占位模块覆盖真实模块，导致患者管理与临床资料退化为占位页。**该分支不可直接合并**，须先改为"占位在前、真实在后"，或同步 main 的注册顺序。

### 3.3  neural 模块 id 与占位模块不匹配（E 分支）

模块接口说明第 7 节约定 E 的模块 id 为 `scale-neuro`，占位模块也用该 id。但 E 分支 `ENeuropsychModule::id()` 实际返回 **`e_neuropsych`**，并注释掉了 `scale-neuro` 占位模块。

后果：
- 若直接合并到 main，导航中会同时出现 `scale-neuro` 占位页和 `e_neuropsych` 真实页，形成两个神经心理量表入口；
- 若只保留真实模块，需删除 main 中的 `scale-neuro` 占位注册，并统一 id 口径。

**整改建议：** 统一为 `scale-neuro`，保持占位覆盖机制一致；如确需改名，须同步修改接口说明与 main 的占位 id。

### 3.4 服务契约落地缺口

- `servicecontracts.h` 声明 `IPatientService`（负责人 B/C），但 B 分支实际使用 `PatientStore` 内存实现，C 分支使用 `QVariantMap` + `PatientDao`，两者均未实现 `IPatientService` 接口。
- 结果：患者数据的"界面 → 服务 → 数据库"通路尚未打通，B 与 C 的患者数据各走各的。

**整改建议：** 第四/五阶段由 C 提供 `SqlPatientService : IPatientService`，B 把 `PatientStore` 替换为通过 `context->service<IPatientService>()` 取服务，保留内存实现作演示回退。

---

## 四、命名与代码规范审查

### 4.1 文件命名风格不统一

| 成员 | 命名风格 | 示例 |
| ---- | -------- | ---- |
| A | 驼峰 | `MainWindow.h`、`ModuleContext.cpp`、`appconstants.h` |
| B | 驼峰 | `PatientModule.h`、`PatientListPage.cpp`、`PatientStore.h` |
| C | 驼峰 | `DbConnection.h`、`Dao.cpp`、`db_selftest.cpp` |
| D | 驼峰 | `ClinicalModule.h`、`GeneralInfoPage.cpp` |
| E | 下划线 | `e_neuropsych_module.h`、`mmse_model.h`、`EssData.h` |

E 分支内部也存在混用：`EssData.h`/`EssPage.h` 为驼峰，`e_neuropsych_module.h`/`mmse_model.h` 为下划线。建议统一为驼峰并与类名一致。

### 4.2 头文件保护宏不统一

- A：`ADS_MAINWINDOW_H`、`ADS_IMODULE_H`
- B：`PATIENTMODULE_H`（缺 `ADS_` 前缀）
- E：`E_NEUROPSYCH_MODULE_H`（缺 `ADS_` 前缀）

建议统一为 `ADS_<文件名大写>_H`，避免宏名冲突。

### 4.3 字符串字面量写法

A/B/D 普遍使用 `QStringLiteral(...)` 包裹中文与固定字符串；E 分支 `ENeuropsychModule` 的 `id()`、`title()` 等直接返回裸字符串字面量。建议统一使用 `QStringLiteral`，减少运行期编码转换，与项目 UTF-8 约定一致。

### 4.4 CMake 集成

- 各成员源码以独立变量分组（`CLINICAL_SOURCES`、`PATIENT_UI_SOURCES`），并入 `qt_add_executable(ADScaleSystem ...)`，结构清晰。
- E 分支额外提供 `src/scales/neuropsych/CMakeLists.txt`，以静态库 `e_neuropsych` 组织量表代码，但主 CMakeLists 尚未 `add_subdirectory`，合并时需补该调用与 `target_link_libraries`。
- B-theme 分支的 `main.cpp` 仍为旧结构（直接构造 `MainWindow`，没有 `ModuleContext`/`ModuleRegistry`），与当前 main 差异大；其主题代码（`Theme.h/.cpp`、`app.qss`）可单独提取，但 `main.cpp` 不可直接合并。

### 4.5 版本号

`CMakeLists.txt` 中 `project(ADScaleSystem VERSION 0.3.0)` 仍为第三阶段版本。进入第四阶段后应提升为 `0.4.0`，并在 `appconstants.h` 同步应用版本字符串。

---

## 五、统一结果数据库接入审查（关键）

这是本次审查中影响后续阶段的重要接口冲突。

### 5.1 幂等性冲突

| 来源 | 建表方式 | 执行时机 |
| ---- | -------- | -------- |
| C 分支 `DbConnection` | 每次启动都执行 `schema.sql`，要求脚本幂等（`CREATE TABLE IF NOT EXISTS` / `INSERT OR IGNORE`） | 每次启动 |
| 统一库 `sqlite.sql` | 普通 `CREATE TABLE`（STRICT），**非幂等**，只执行一次 | 一次性迁移 |

两者直接冲突：**统一库脚本不能并入每次启动执行的初始化流程**，否则第二次启动即因表已存在而报错。

**整改建议：**
1. 本地基础表继续由 `schema.sql` 幂等初始化；
2. 统一结果表 `scale_response` / `scale_result` 通过**一次性迁移**建立，记录迁移版本标记，已执行则跳过；
3. 或把统一库建表语句改为 `CREATE TABLE IF NOT EXISTS`——但这违反发布包"表定义、约束、列名一致"的要求，须经项目组协调人确认，不擅自改。

### 5.2 迁移与主键口径

- C 分支患者主键为自增整数 `patient_id`，统一库 `patient_id` 要求院内稳定的脱敏标识（字符串），两者口径不一致，须建立映射。
- `response_id` 建议由本地 `record_uuid` 生成，稳定且同院唯一。
- 量表版本、填写者、评分过程、计时、历史等保留在本地扩展表，通过 `(hospital_id, response_id)` 关联，统一库不承担这些职责。

---

## 六、审查结论

1. **当前 main 分支集成版本可构建、可部署**，第四阶段基础工程状态正常。
2. **B、D 已接入模块接口合规**；C、E 分支存在不可直接合并的问题，须先整改。
3. **必须整改项**：C 分支注册顺序、E 分支 module id、统一库建表幂等性冲突。
4. **建议整改项**：命名风格、头文件保护宏、字符串字面量、CMake 子目录、版本号、IPatientService 落地。
5. 本记录与《阶段问题清单》配套使用；详细责任人、计划见问题清单。

---

## 七、附：审查覆盖的分支

| 分支 | 相对 main 差异 | 合并建议 |
| ---- | -------------- | -------- |
| `origin/B-patient-ui` | 已合入 main | 无需再合并 |
| `origin/B-theme` | 主题代码 + 旧 main.cpp | 只提取主题代码，main.cpp 不合并 |
| `origin/C` | 数据层 + 文档 + 旧注册顺序 | 整改注册顺序、统一库冲突后合并 |
| `origin/D` | 已合入 main | 无需再合并 |
| `origin/E` | 神经心理模块 + ESS + 文档 | 整改 module id、CMake 子目录后合并 |
