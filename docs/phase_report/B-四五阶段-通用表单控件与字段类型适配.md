# 通用表单控件与字段类型适配（第四、五阶段 · 成员 B）

> 分支 `B-form-controls`，基线 `origin/main` @ `6e39354`。本文档对应代码目录 `src/ui/forms/`，与《AD 量表统一结果数据库 v1.0.0》及 `docs/requirements/AD量表统一结果数据库_统一要求.md` 的口径保持一致。

## 1. 交付范围

按 `docs/project-overview/分工.md` 第四、五阶段对 B 的要求：

- 通用表单控件：单选、多选、文本、数值、日期、下拉框、条件显示与错误提示、分页表单；
- 计时控件、分页控件、进度控件、复杂表格；
- 按公共字典 `value_type` 适配输入控件，支持选项码、多选、数值、文本、`duration` 与 NA/缺失状态。

实现形态是一个**字典驱动的通用表单控件层**，不新增侧栏导航模块（导航与主窗口归 A，患者域归 B 的阶段三产物 `patient` 模块，神经心理量表页归 E），避免与既有模块争抢入口。控件层只负责“字典 → 控件 → 规范化答案”，不直接访问数据库；产出 `ScaleResultRow` 结构交给 C 的写入层。

| 层级 | 文件 | 职责 |
| --- | --- | --- |
| 字典 | `FieldSpec.h/.cpp` | `fields.csv` 解析、尺度/字段索引、选项与缺失状态 |
| 答案 | `AnswerValue.h/.cpp` | 13 种 `answer_state`、本地四态映射、`validateAnswer`、`ScaleResultRow`、答卷汇总 |
| 控件 | `FieldEditors.h/.cpp` | 八种 `value_type` 控件族 + `FieldRow` 行容器（状态选择、行内错误） |
| 控件 | `FormWidgets.h/.cpp` | 秒表、进度、分页导航、操作栏、`MatrixTable` 复杂表格 |
| 组合 | `PagedForm.h/.cpp` | 分页表单视图（导航 + 表单 + 右栏 + 提交校验） |
| 演示 | `ScaleFormWorkbench.h/.cpp`、`demo_main.cpp` | 三页签演示壳与 `--shots` 截图入口 |
| 测试 | `forms_test.cpp`、`forms_ui_test.cpp` | 103 项规则测试、12 项交互测试 |

构建目标：`ADScaleFormsDemo`（演示壳）、`ADScaleFormsTest`（规则测试，控制台）、`ADScaleFormsUiTest`（Qt Test）；`src/ui/forms` 同时编入主程序 `ADScaleSystem`，资源 `:/dict/fields.csv`。

## 2. 字典层

`fields.csv` 共 26 张表单、943 个字段，`value_type` 分布：`choice` 520、`number` 254、`text` 117、`choices` 30、`texts` 9、`duration` 6、`time` 4、`date` 3；`purpose` 以 `response` 为主（767），另有 `derived` 92、`rating` 56、`clinical` 26；`core=1` 的字段 66 个。

解析要点：

- 支持引号内逗号、双引号转义、引号内换行，保证题干里的中文标点不被切断；
- `options`、`exclusive` 用 `QJsonDocument` 解析，选项保留 `code / meaning / missing_state` 三元组；
- 字段暴露 `hasMinimum/minimum`、`hasMaximum/maximum`、`decimals`（`-1` 表示未指定）、`allowEmpty`、`exclusive`、`core`、`purpose`、`unit`，供控件层直接取用，控件层不再硬编码任何量表知识。

## 3. 答案模型与校验

`AnswerState` 覆盖统一库规定的 13 种状态（`answered / blank / unknown / not_tested / not_checked / not_obtained / not_applicable / na / skipped / refused / unable / no_informant / informant_refused`），并与 A 在 `apptypes.h` 中的本地四态（未填、不适用、未检查、有效）双向映射：界面沿用本地四态，序列化前统一成公共状态。

`validateAnswer(spec, answer)` 按类型逐条校验，错误信息直接用于行内提示：

| value_type | 校验 | 写出 |
| --- | --- | --- |
| `choice` | 选项码必须存在于字典、不得选缺失选项（缺失选项按缺失状态写） | `"01"` |
| `choices` | 去重、按字典顺序、`exclusive` 互斥、`allow_empty` 才允许 `[]` | `["01","03"]` |
| `number` | 有限十进制、上下界、小数位 | `12` |
| `text` | 去首尾空白后不得为空 | `"..."` |
| `texts` | 保序、保重复、不得含空白词 | `["猫","狗","猫"]` |
| `date` | 日历有效日期 | `"2026-12-01"` |
| `time` | `HH:mm:ss`，24 小时制 | `"09:30:12"` |
| `duration` | 非负整数秒，上限 4294967295 | `94` |

缺失与选项的耦合规则（统一库明确要求）：

- 缺选项自带的 `missing_state` 优先。`ecog.q1` 第 5 个选项 `["NA","不知道，无法判断，或患者从不做该事","na"]` 被选中时，`FieldRow` 自动把状态切到 `na`，写出 `value = NULL`、`answer_state = 'na'`、`option_code = 'NA'`；
- `baseline_profile.a9_2` 的选项 `"6"`（不适用）字典未给缺失状态，按 `answered` + `["6"]` 写出，`option_code` 为 NULL，且不与其它选项合写；
- 状态切到任一缺失态时编辑器整棵子树锁定，避免“既有取值又标缺失”的矛盾数据。

## 4. 八种类型的控件适配

| value_type | 控件 | 细节 |
| --- | --- | --- |
| `choice` | 选项 ≤4 且文案 ≤12 字用单选按钮横排，否则下拉框 | 选中缺失选项自动产出状态与 `option_code` |
| `choices` | 复选组（三列网格） | `exclusive` 选项互斥；`allow_empty` 时提供“明确为空（写入空数组 []）” |
| `number` | 数值框 | 小数位取自 `decimals`；未填用哨兵值显示“未填”；范围提示取自字典，越界由校验层拦截并给出“数值 5 大于上界 1” |
| `text` | 短文本单行 / 长文本多行 | 说明、备注、描述、其他、错误、记录类字段自动用多行框 |
| `date` | 日期控件 | 未填以 1900-01-01 作哨兵 |
| `time` | 单行输入 + 正则校验 | `^([01]\d|2[0-3]):[0-5]\d:[0-5]\d$` |
| `duration` | 计时控件 + 秒数框 | 计时结果直接取整数秒；是否已采集由是否触碰决定，避免“0 秒”被误判为未填 |
| `texts` | 输入框 + “添加/删除所选/清空” + 词语列表 | 按录入顺序保留重复词；`allow_empty` 时提供“已施测但未说出任何词” |

数值框刻意不做硬性范围钳制：字典的 `minimum/maximum` 是数据规范，不是交互限制，若控件静默钳制，校验层就永远失去意义。因此控件允许录入越界值，由 `validateAnswer` 拦截并定位到具体行。

## 5. 分页表单视图

`PagedFormView` 由四部分组成：顶部状态条（通过为绿、拦截为红）、左侧 `PageNavigator`、中部 `QStackedWidget` 分页区、右侧 288px 信息栏（填写进度、量表计时、核心字段覆盖、提交状态），底部 `ActionBar`（上一页/下一页/清除本页/保存草稿/提交答卷）。

- 每页字段数可配（GDS-15 用 5，31 个字段成 7 页），页标题显示“第 N 页 · 字段 a–b / 共 t”；
- 导航按钮两行文本（页号 + 字段区间、已填/本页总数），本页有错误时整钮转红并追加“待修正”；
- `submit()` 逐行 `answer()` 回写答卷，校验后分别处理“核心字段未覆盖”和“行级错误”，自动跳到第一个错误页并把行内红字与状态条同步刷新；
- 进度控件给出百分比、已作答/明确缺失/未采集三项计数；
- 计时控件产出 `duration` 秒数与 `time` 起止时刻，分别对应字典中的 `timing.elapsed`、`timing.started_at` 一类字段。

## 6. 复杂表格

`MatrixTable` 用两行表头实现列分组：第 0 行可跨列合并的组头（深蓝底白字），第 1 行是分栏名，首列是行头，单元格支持复选框、数值框与“—”占位。

AVLT 页以 `learning[n1..n3].hits`、`delayed[n4..n5].hits`、`cues[n6_flowers|n6_occupations|n6_clothes].hits` 共 8 个 `choices` 字段自动生成 12 词 × 8 栏矩阵：列头按字段顺序推导（学习阶段 3 栏、延迟回忆 2 栏、线索回忆 3 栏），某栏不含该词时该格为“—”。勾选后按字典选项顺序聚成数组写入对应 `choices` 字段，底部实时预览生成的 `scale_result` 明细。

## 7. 测试

| 目标 | 内容 | 结果 |
| --- | --- | --- |
| `ADScaleFormsTest` | 字典 19、CSV 6、状态 10、单选 9、多选 12、数值 8、时长日期时间 10、文本词语 6、JSON 8、答卷 12、真实字典抽样 2 | 103/103 通过 |
| `ADScaleFormsUiTest` | 字典驱动分页、选项点击写答案、核心缺失拦截、越界报错、缺失状态锁定、互斥选项、词语保序、计时捕获、矩阵写数组、进度百分比 | 12/12 通过 |
| 回归 | `ADScaleRulesTest`、`ADScaleUiTest`、`GeneralInfoSelfTest` | 53/53、33/33、7/7 |

真实字典抽样断言：520 个单选字段的首个普通选项均可写为 `answered`；43 个缺失选项均可按字典 `missing_state` 写入，说明控件层对整本字典没有“只适配了示例量表”的问题。

复现命令：

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH="C:\Qt\6.5.3\msvc2019_64"
cmake --build build --config Release
.\build\Release\ADScaleFormsTest.exe
.\build\Release\ADScaleFormsUiTest.exe -o result.txt,txt
.\build\Release\ADScaleFormsDemo.exe --shots docs\phase_report\B-四五阶段-界面截图
```

## 8. 界面截图

| 图 | 内容 |
| --- | --- |
| `f1_paged_form.png` | 分页表单第 1 页：7 页导航、GDS-15 五道单选题、类型/核心徽标、状态选择、右栏进度 48% 与计时卡 |
| `f2_validation_error.png` | 评分字段录入 5（上界 1）：状态条转红“有 1 处需要修正，已定位到第 4 页”，行内红字“数值 5 大于上界 1”，导航第 4 页标红 |
| `f3_type_adapters.png` | 类型适配页上半：`time`、`duration`（计时 + 秒数）、`number`、`choices`、`texts`、`text` 控件实例 |
| `f4_missing_states.png` | 类型适配页下半：词语列表、长文本、日期、`ecog.q1` 选中 NA 后状态自动变为“NA/无法评定”、`recall.free` 以“未取得结果”锁定 |
| `f5_matrix.png` | AVLT 12×8 矩阵：学习/延迟/线索三段组头、勾选后生成 `choices` 数组与明细预览 |
| `f6_submitted.png` | 完整填写后提交：进度 97%、30 条明细、状态条“校验通过，可写入统一结果表” |

## 9. 与统一结果库的对接

`ScaleAnswerSheet::resultRows(response)` 产出的每行是 `ScaleResultRow`：`hospital_id`、`response_id`、`field_code`、`occurrence_key`、`purpose`、`value_type`、`value`（合法 JSON 或 NULL）、`answer_state`、`option_code`。

- 未采集字段不生成明细行；明确缺失字段写 `value = NULL` 并标状态；
- `occurrence_key` 默认 `default`，重复测量场景由 C 侧按顺序编号；
- 主表 `scale_response` 的 `revision`、更正与作废流程不由控件层处理，控件层只保证“一份答卷 → 一组明细”的内容正确；
- `sqlite.sql` 的建表语句不并入启动期 `schema.sql`，由 C 的迁移脚本一次性执行。

## 10. 边界与后续

- 控件层未接入 A 的导航与主窗口，D/E 的页面可直接嵌入 `PagedFormView`，由各自模块提供量表编码与字段集合；
- 阶段三遗留的 `IPatientService` 仅支持 `listPatients/addPatient`，等 C 的数据层定稿后再扩展字段；
- 单题计时（每题耗时的本地扩展表）不在统一库口径内，当前只做界面能力预留；
- 复杂表格目前覆盖“同构多列 + 复选/数值”形态，若后续量表需要任意跨行合并，再抽象 `MatrixTable` 的行分组。
