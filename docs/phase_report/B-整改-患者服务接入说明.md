# B-01 整改：患者管理接入 IPatientService（界面与数据服务通路贯通）

- 日期：2026-12-24
- 责任人：B（界面）
- 整改依据：《现阶段问题整改清单.md》第二节 B-01（关联问题 P4-04）
- 起点：`origin/A` @ `29879b6`；分支：`B-patient-service`
- 验收条目：界面与数据库通路贯通；`ADScaleRulesTest`、`ADScaleUiTest` 全部通过；补充服务层用例

## 一、整改前的问题

患者管理四个页面与 `PatientModuleWindow` 直接持有内存仓库 `PatientStore*`，在构造函数里 `new PatientStore()` 并自行 `seed()` 24 条假数据：

- 界面读写的是进程内内存，与 C 的数据层（SQLite）没有任何通路；
- `PatientModule::createWidget(ModuleContext *context, ...)` 里的 `context` 被 `Q_UNUSED` 掉，服务注入入口空转；
- `IPatientService` 只有 `listPatients()`、`addPatient()` 两个方法，编辑与删除无接口可用；
- `ads::PatientRecord` 只有 6 个字段，界面需要的 20 余项资料无法承载。

## 二、整改后的结构

```
患者页面（List/Form/Detail/Query）
        │  只依赖
        ▼
PatientServiceAdapter（src/ui/patient/PatientServiceAdapter.*）
        │  通过
        ▼
ads::IPatientService（src/services/servicecontracts.h）
        │  实现方
        ├── ads::DemoPatientService（演示：虚拟数据，内存）
        └── C 的 SqlPatientService（真实：SQLite / 统一结果库）  ← 待 C-02 落地
```

- `PatientModule::createWidget` 从 `context->service<IPatientService>()` 取服务并注入窗口；
- 服务未注册时，窗口顶部显示明确提示「未接入患者数据服务（IPatientService）…」，列表为空但不再静默伪装成“有数据”；
- 演示壳 `ADScalePatientDemo` 与界面测试同样经服务通路取数（注入 `DemoPatientService`），不存在绕开接口的后门；
- 内存仓库 `PatientStore.h/.cpp` 已删除。

### 关键代码位置

| 文件 | 说明 |
| --- | --- |
| `src/services/servicecontracts.h` | `IPatientService` 新增 `updatePatient()`、`removePatient()` |
| `src/domain/domainmodels.h` | `PatientRecord` 补齐界面所需字段（可选字段，默认值安全） |
| `src/ui/patient/PatientServiceAdapter.h/.cpp` | 新增：界面侧唯一数据入口，负责模型映射、增删改查、查询过滤、错误透传 |
| `src/ui/patient/PatientModule.cpp` | `context->service<IPatientService>()` 注入 |
| `src/ui/patient/PatientModuleWindow.*` | 构造注入服务、未接入提示、删除后回列表 |
| `src/ui/patient/PatientListPage.*`、`PatientQueryPage.*` | 改由适配层取数（查询仍为多条件组合） |
| `src/ui/patient/PatientFormPage.*` | 保存失败时把服务返回的原因显示在错误条上，不再静默失败 |
| `src/ui/patient/PatientDetailPage.*` | 新增「删除患者」，两步确认（同一按钮点两次）后调用服务删除 |
| `src/services/demopatients.h/.cpp` | 新增：演示患者记录集中生成（24 条虚构数据） |
| `src/services/demoservices.cpp` | `DemoPatientService` 支持编辑与删除，种子改为演示记录集 |

## 三、接口扩展的兼容处理

`IPatientService` 新增的两个方法都带**默认实现**（返回 `ServiceResult::failure("…未实现…")`）：

- C 分支现有实现无需改动即可编译通过，不会因接口扩展而被卡住；
- 若未覆盖，界面点保存/删除会显示“患者数据服务未实现 updatePatient()/removePatient()，暂时无法编辑/删除患者”，而不是静默成功；
- 已在服务层用例中用 `LegacyPatientService`（只实现前两个方法）验证该兼容路径。

## 四、需要 C 在 C-02 中配合的事项

1. `SqlPatientService` 覆盖四个方法：`listPatients`、`addPatient`、`updatePatient`、`removePatient`；
2. `PatientRecord` 新增字段按列填充（可空）：`idCard`、`phone`、`education`、`occupation`、`address`、`contactName`、`contactRelation`、`contactPhone`、`hospitalName`、`status`、`note`、`createdAt`、`lastVisit`、`scaleDone`、`scaleTotal`；
   - `hospitalName` 可由医院表关联得到，留空时界面回退显示 `hospitalId`；
   - `status` 取值为「在访」「已归档」，界面按此配色与筛选；
3. `uuid` 为全局唯一 ID，编辑与删除按 `uuid` 定位（界面按 `localCode` 找到 `uuid` 后再调服务）；
4. `localCode` 由界面预分配（`AD<年份>-<4 位序号>`），服务端应做院内唯一性校验并允许返回失败原因；
5. 多医院合并时按 `patient_id` 脱敏映射的规则不变，界面只展示 `localCode` 与展示名。

在 C-02 合入前，本分支的验收范围为：接口通路、页面行为、适配层与服务的单元/界面测试；联调（真实 SQLite 读写）在第六阶段与 C 一起完成。

## 五、测试结果

| 套件 | 结果 |
| --- | --- |
| `ADScalePatientServiceTest`（新增，服务层） | 65 项，通过 65，失败 0 |
| `ADScaleRulesTest`（验收要求） | 54 项，通过 54，失败 0 |
| `ADScaleUiTest`（验收要求） | 43 项，通过 43，失败 0 |
| `ADScaleFormsTest` | 103 项，通过 103 |
| `ScaleStoreSelfTest` / `DbSelfTest` / `EssAnswerSelfTest` | 24 / 60 / 9 项全部通过 |
| `ADScaleFormsUiTest`、`ScaleFormSelfTest`、`GeneralInfoSelfTest` | 退出码 0 |

- 服务层用例覆盖：字段映射与往返无损、未接入服务的降级、按病历号读取、编号生成、新增/编辑/删除、失败原因透传、旧接口实现兼容；
- 界面用例新增：窗口已接入服务的判定、未接入时给出提示且列表为空、详情页两步确认删除并把记录从服务中移除（24 → 23 位）、删除后列表首行变为 `AD2026-0002`。

完整输出见 `docs/phase_report/B-整改-测试输出.txt`。

## 六、界面截图

`docs/phase_report/B-整改-界面截图/`

| 文件 | 内容 |
| --- | --- |
| `s1_list.png` | 独立壳：经服务读取的 24 位患者列表（10 条/页） |
| `s2_form_blank.png`、`s3_form_error.png` | 新增页与 3 项校验拦截 |
| `s4_form_edit.png` | 编辑页（服务回填 `AD2026-0003`） |
| `s5_detail.png` | 详情页：新增「删除患者」、侧栏说明改为“患者数据经 IPatientService 读写” |
| `s6_query.png` | 患者查询（多条件组合 + 4 个统计卡） |
| `e1_embedded_list.png`、`e2_embedded_query.png` | 嵌入主窗口形态 |

## 七、统一技术约束自查

- 起点为 `origin/A` 最新集成提交 `29879b6`；
- 未整分支覆盖 `CMakeLists.txt`、`src/main.cpp`、`src/scales/clinical/`：`main.cpp` 未改动；`CMakeLists.txt` 仅做**增量**修改（患者源文件列表、新增服务层测试目标、测试目标补 `servicecontracts.h` 以生成 moc、`PatientModule` 拆到只挂主程序的变量），无整文件替换；`src/scales/clinical/` 未触碰；
- 演示数据全部虚构、已脱敏，不含真实患者信息。
