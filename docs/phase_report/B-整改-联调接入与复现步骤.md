# B 侧联调接入说明与可复现步骤（B-01 直连版本）

- 日期：2026-12-24
- 责任人：B
- 分支：`B-patient-service`
- 对齐基线：`origin/A-phase6-rectification` @ `1f7d86c`（A 已定义 `IAssessmentService` 契约并裁定 GDS 归属）
- 对应清单：《D-第六阶段联调前组员交付物清单.md》一、第 5 行「患者页面直连版本（B-01）」+ 第 20 行「需要 A、B、C 共同确认的接口差异」

## 一、本次提交与状态

| 项 | 内容 |
| --- | --- |
| 提交 | `B-patient-service` 上 `B-01 整改：患者管理改为经 IPatientService 读写，删除内存仓库 PatientStore` |
| PR | #18（base 已切换为 `A-phase6-rectification`） |
| 验证范围 | 接口通路 + 页面行为 + 适配层/服务层/界面测试；真实 SQLite 读写等 C-02 落地后联调 |

对齐说明：基线取 A 的最新契约分支后，`servicecontracts.h` 同时包含 A 的 `IAssessmentService` 与 B 扩展的 `IPatientService`；`PatientRecord` 扩展字段与 A 的 `AssessmentResponse.patientId`（脱敏稳定标识）口径一致，不引入第二套患者 ID 规则。

## 二、接口差异：B 的提议与三方确认点

A 的 `IPatientService` 原本只有 `listPatients()` / `addPatient()`，整改要求含编辑与删除。B 的处理：

1. **编辑与删除**：新增 `updatePatient(const PatientRecord &)`、`removePatient(const QString &uuid)`，**带返回失败的默认实现**，因此 C 分支现有实现不需改动即可编译；未覆盖时界面显示「患者数据服务未实现 updatePatient()，暂时无法编辑患者」。
2. **查询位置**：B 的做法是**页面侧过滤**——`listPatients()` 返回该医院/该操作员可见的患者全集，`PatientServiceAdapter::query()` 在内存里按 keyword/gender/ageGroup/status/日期区间过滤。
   - 理由：当前数据规模为院内患者（百级），服务端不必承担 SQL 条件组合；C 只需保证 `listPatients()` 稳定返回全集。
   - 如 C 后续提供 SQL 侧过滤（如 `searchPatients(const PatientQuery&)`），只需替换适配层的 `query()` 实现，页面不受影响。
3. **待 A/C 确认两点**：
   - `removePatient` 采用**逻辑删除还是物理删除**（B 的界面文案为「删除患者」，若 C 实为归档，需要改文案）；
   - `uuid` 由服务端生成、界面按 `localCode` 定位 `uuid`（B 的实现）；若 C 希望界面直接持有 `uuid`，B 可在表单回调里改用服务返回的 `id`。

`PatientRecord` 新增字段（全部可选，C 按列填充即可）：

| 字段 | 界面用途 | 缺失时表现 |
| --- | --- | --- |
| `idCard`、`phone` | 列表脱敏显示、关键字检索 | 显示「未填写」 |
| `education`、`occupation`、`address` | 详情展示 | 显示「未填写」 |
| `contactName`、`contactRelation`、`contactPhone` | 详情展示、表单校验 | 显示「未填写」 |
| `hospitalName` | 详情与列表的医院列 | 回退显示 `hospitalId` |
| `status` | 在访/已归档配色与筛选 | 默认「在访」 |
| `note` | 详情备注 | 显示「无」 |
| `createdAt`、`lastVisit` | 建档日期、最近随访 | 显示「—」 |
| `scaleDone`、`scaleTotal` | 量表完成度进度条 | 显示「0 / 0 项」 |

## 三、可复现步骤（建档 → 编辑 → 查询 → 删除）

### 0. 构建

```powershell
cd C:\Users\16838\Desktop\ADScaleSystem
git checkout B-patient-service
$env:PATH = "C:\Qt\6.5.3\msvc2019_64\bin;C:\Windows\System32;C:\Windows;C:\Windows\System32\Wbem"
& "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" `
    -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH="C:\Qt\6.5.3\msvc2019_64"
& "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" `
    --build build --config Release
```

`PATH` 必须干净（只留 Qt bin 与系统目录），否则 `windeployqt` 的 POST_BUILD 会失败。

### 1. 单独验收患者模块（不依赖主窗口）

```powershell
.\build\Release\ADScalePatientDemo.exe
```

当前演示环境注入的是 `DemoPatientService`（24 条虚构患者）。真实联调时由主程序注册 C 的 `SqlPatientService`，界面代码不变。

### 2. 建档

1. 左侧导航「患者管理」→ 右上「新增患者」；
2. 填姓名（2–20 字、不含数字）、选性别、选出生日期、填电话（手机 11 位或座机带区号）；
3. 直接点「保存」而不填必填项：错误条应显示「有 3 项需要修正，请检查标红的字段」，页标红并停留；
4. 补齐后「保存」：进入该患者详情页，病历号自动为 `AD<年份>-<4 位序号>`。

**预期（直连后）**：重启程序再查，记录仍在——这条是判断是否真正落库的唯一标准，内存仓库时代重启即丢。

### 3. 编辑

1. 详情页「编辑资料」（或列表选中行 → 「编辑选中」）；
2. 改动文化程度/联系人后保存；
3. 返回详情页，字段应为新值，病历号不变。

### 4. 查询

1. 左侧「患者查询」；
2. 关键字可输姓名/病历号/电话/身份证；再叠加性别、年龄段、状态、建档日期区间；
3. 四个统计卡（命中人数、在访、平均年龄、平均完成率）随查询结果变化；
4. 日期格式写成 `2026/12/01` 时，应提示「日期格式应为 yyyy-MM-dd」，不返回结果。

### 5. 删除

1. 进入某患者详情页；
2. 点「删除患者」→ 按钮变「确认删除」（此时**不会**删除）；
3. 再点一次 → 回到列表，该患者消失，副标题人数 -1。

### 6. 自动化验证

```powershell
.\build\Release\ADScalePatientServiceTest.exe   # 服务层 65 项
.\build\Release\ADScaleRulesTest.exe            # 54 项
.\build\Release\ADScaleUiTest.exe               # 43 项
```

## 四、本轮测试结果（`A-phase6-rectification@1f7d86c` + B 整改提交）

| 套件 | 结果 |
| --- | --- |
| `ADScalePatientServiceTest` | 65/65 |
| `ADScaleRulesTest` | 54/54 |
| `ADScaleUiTest` | 43/43 |
| `ADScaleFormsTest` | 103/103 |
| `ScaleStoreSelfTest` / `DbSelfTest` | 24 / 60 全通过 |
| `ScaleFormSelfTest` / `GeneralInfoSelfTest` / `ADScaleFormsUiTest` | 退出码 0 |
| `EssAnswerSelfTest` | **退出码 2：缺 `tests/data/ess_cases.json`** |

`EssAnswerSelfTest` 的失败与本整改无关：`origin/A-phase6-rectification` 的 `tests/data/` 里没有 `ess_cases.json`（该文件存在于 `origin/A@29879b6`，属 E 的用例集）。集成版取哪一边的 `tests/data` 需要 A 统一，B 不擅自补 E 的用例文件。

## 五、B 在第六阶段内的后续交付（联调阶段）

1. 接入真实数据后的**量表查询与统计入口**：按公共 `scale_code` 与 `response_id` 检索，展示零分/半分/未查/NA/未采集五种状态；
2. 待 C-03 的 `IAssessmentService` 实现注册后，与 C 的查询及 CSV 导出对齐同一病例的导出样例；
3. 统一界面风格（按钮、空态、提示、表头）在查询统计页落地。

上述三项依赖 C 的 `SqlPatientService`（C-02）与 `IAssessmentService`（C-03），A 确认联调版本后即可开始。
