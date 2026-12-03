# A_Phase3_Report

**负责人：** A（组长）
**阶段：** 第三阶段 — Qt 工程、数据库和基础管理
**日期：** 2026-12-03
**版本：** v0.3.0-phase3

---

## 一、本阶段分工与交付物

| 项目 | 本阶段分工 | 交付状态 |
| ---- | ---------- | -------- |
| CMake 工程 | 建立 Qt/CMake 工程、配置 Qt 6 Widgets、源码分组 | ✅ 已完成 |
| 程序入口 | `main.cpp` 初始化应用、注册服务与模块 | ✅ 已完成 |
| 主窗口框架 | 主窗口、左侧分类导航、页面栈、菜单/工具栏/状态栏 | ✅ 已完成 |
| 主导航 | 按 7 个类别分组，状态着色，支持跳转 | ✅ 已完成 |
| 模块接口 | `IModule` / `ModuleContext` / `ModuleRegistry` / 服务契约 | ✅ 已完成 |
| 医院/随访管理 | A 负责模块，阶段三提供演示实现 | ⚠️ 演示实现（内存数据，未接入 SQLite） |
| 占位说明 | B/C/D/E 未实现模块用占位页标注 | ✅ 已完成 |

**本阶段交付物：**
- ✅ 可运行 Qt 工程
- ✅ 主窗口框架
- ✅ 模块接口说明：`docs/system-design/模块接口说明.md`

---

## 二、主要工作内容

1. **重构 CMake 工程**：`CMakeLists.txt` 启用 `AUTOMOC`/`AUTOUIC`，按 Common/Domain/Services/App 分组源码，链接 `Qt6::Core` 与 `Qt6::Widgets`。
2. **重写程序入口**：设置组织名、应用名、版本号；注册演示服务与全部模块；启动主窗口。
3. **实现主窗口框架**：
   - 左侧 `QTreeWidget` 按"概览/患者管理/随访管理/量表录入/查询统计/数据管理/系统设置"分组展示模块；
   - 状态着色：可用（绿）、开发中（橙）、计划中（灰），鼠标悬停显示负责人与计划阶段；
   - 右侧 `QStackedWidget` 按需加载并缓存模块页面；
   - 菜单、工具栏、状态栏；概览页可双击/按钮跳转模块。
4. **定义模块接口**：
   - `IModule`：模块统一契约；
   - `ModuleRegistry`：集中注册、按 id 覆盖（便于真实模块替换占位模块）；
   - `ModuleContext`：服务注册/获取、配置访问、跨模块跳转信号；
   - `servicecontracts.h`：`IHospitalService`/`IVisitService`/`IPatientService` 抽象接口与 `ServiceResult`。
5. **提供演示实现**：`DemoHospitalService`/`DemoVisitService`/`DemoPatientService` 使用虚构数据，界面明确标注"演示实现，未接入数据库"。
6. **占位模块**：B/C/D/E 的 5 个未实现模块均用 `PlaceholderModule` 注册，显示职责、负责人、计划阶段，绝非空白页。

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
# 命令行
cmake -S . -B build -G Ninja
cmake --build build
./build/ADScaleSystem.exe
```

或使用 Qt Creator 打开根目录 `CMakeLists.txt`，选择 Qt 6.12.1 MinGW 64-bit Kit 后构建运行。

**Windows 运行库部署：** `CMakeLists.txt` 已在 POST_BUILD 阶段自动调用 `windeployqt --compiler-runtime`，把 Qt 运行库（Qt6Core.dll 等）和 MinGW 运行库（libgcc_s_seh-1.dll、libstdc++-6.dll、libwinpthread-1.dll）复制到 exe 同目录。因此构建完成后可直接从资源管理器双击 `build/ADScaleSystem.exe` 运行，无需在 PATH 中配置 Qt/MinGW。若手动执行 windeployqt：

```bash
windeployqt --compiler-runtime --no-translations --no-opengl-sw build/ADScaleSystem.exe
```

### 3.3 验证结果

| 验证项 | 结果 |
| ------ | ---- |
| CMake 配置 | ✅ 通过，无错误 |
| 编译链接 | ✅ 通过，生成 `build/ADScaleSystem.exe` |
| 启动运行 | ✅ 程序正常启动，无崩溃，无运行时错误输出 |
| 双击运行（无 Qt PATH） | ✅ 部署运行库后，从资源管理器双击可正常启动，无 DLL 缺失错误 |
| 主窗口与导航 | ✅ 分组导航、状态着色、页面切换、跳转正常 |

---

## 四、数据库位置与接入说明

- **配置位置**：用户数据目录下的 `appsettings.ini`（`QSettings::AppLocalDataLocation`），不写入源码目录。
- **默认数据库路径**：用户数据目录下的 `adscale.sqlite`，可从 `AppSettings::databasePath()` 读取。
- **阶段三状态**：尚未接入 SQLite；`settings.setDemoMode(true)`，所有数据为内存演示数据。
- **接入方式**：由 C 实现 SQLite 连接与 `schema.sql` 初始化，注册真实服务覆盖 `Demo*` 实现，并将演示模式置为 `false`。数据库设计文档与 `schema.sql` 在实现时须与实际表结构一致。

---

## 五、虚构测试数据

| 类型 | 数据 | 说明 |
| ---- | ---- | ---- |
| 医院 | `示例医院（虚构）`，编码 `DEMO-HOSP` | 内存数据，ID `HOSP-DEMO-001` |
| 患者 | `示例患者（虚构）`，院内编号 `AD2026-0001` | 内存数据 |
| 随访 | 基线随访，日期 2026-01-15 | 关联上述虚构患者 |

以上均为虚构数据，不含任何真实患者信息。

---

## 六、已知问题与后续计划

| 编号 | 问题 | 影响 | 负责人 | 计划 |
| ---- | ---- | ---- | ------ | ---- |
| 1 | SQLite 尚未接入，医院/随访为内存演示数据 | 数据无法持久化 | C（配合 A） | 下一阶段接入 |
| 2 | 患者管理、量表录入、查询统计、导入导出为占位模块 | 对应功能不可用 | B/C/D/E | 第四~六阶段实现 |
| 3 | `IAssessmentService` 等量表服务接口尚未定义 | 量表保存暂无统一接口 | C + A | 第四阶段前补充 |
| 4 | 窗口图标与样式表尚未统一 | 视觉风格待完善 | B + A | 后续阶段 |

---

## 七、阶段结论

**结论：有条件通过。**

- 可运行 Qt 工程、主窗口框架、模块接口说明三项交付物齐全，工程已实际构建并启动验证。
- 未实现功能均用占位页明确标注，未以空白页冒充交付。
- 待条件：SQLite 数据库接入与真实服务替换（由 C 负责），以及 B/D/E 业务模块接入后完成整体联调。

---

## 八、交付文件清单

```text
CMakeLists.txt                                  # 重构后的 CMake 工程
src/main.cpp                                    # 程序入口
src/app/mainwindow.h/.cpp/.ui                   # 主窗口框架
src/app/imodule.h                               # 模块接口
src/app/modulecontext.h/.cpp                    # 模块上下文
src/app/moduleregistry.h/.cpp                   # 模块注册表
src/app/placeholdermodule.h/.cpp                # 占位模块
src/app/placeholderpage.h/.cpp                  # 未实现说明页
src/app/homepage.h/.cpp                         # 概览页
src/app/builtinmodules.h/.cpp                   # A 负责模块
src/common/appconstants.h                       # 应用常量
src/common/apptypes.h/.cpp                      # 公共枚举
src/common/appsettings.h/.cpp                   # 应用配置
src/domain/domainmodels.h                       # 基础记录结构
src/services/servicecontracts.h                 # 服务契约
src/services/demoservices.h/.cpp                # 演示服务
docs/system-design/模块接口说明.md               # 模块接口说明
docs/phase_report/A_Phase3_Report.md            # 本阶段报告
```
