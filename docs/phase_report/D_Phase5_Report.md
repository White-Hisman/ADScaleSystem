# D 第五阶段临床模块整改与验收记录

2026-12-24 · 临床资料量表 · 统一结果数据库 v1.0.0

## 交付范围

本地 D 同步了 `origin/main@bf1cc8b`、A 的整改契约 `1f7d86c` 和集成基线 `29879b6`。同步合并提交为 `417e8f2`。A-02 已把 GDS 页面与映射统一交给 D。

| 整改项 | 实现 | 本地验证 |
| --- | --- | --- |
| D-01 | 新增情景选择题、检查与诊断、GDS-15、现病史、结构性访谈。检查页含化验、生物标记物、诊断及预计随访时间 | 11 个页签均能打开。检查 MRI 追问的显示、隐藏、清除和必填定位，测试知情者身份分支、GDS 分项和总分 |
| D-02 | [映射 CSV](../../resources/dict/field_mapping.csv) 和 [逐字段说明](../system-design/D-临床字段映射表.md) 同步，保留完整公共字段路径 | 9 个编码下 260/260 行有内部编码及中文名。与同步基线逐项比较，仅修改这 260 行的两列 |
| D-03 | [临床存储](../../src/scales/clinical/ClinicalRecordStore.cpp) 通过 A 的服务契约或 C 的 ScaleStore 读写，[转换层](../../src/scales/clinical/ClinicalAnswers.cpp) 复用 B 的字段和答案校验 | 11 份正式答卷、318 条结果，覆盖 260 个不同的公共量表与字段组合。独立连接执行发布包验收脚本，9 项查询共 0 条问题 |

**请 A 复核统计口径。** 整改清单写 D 304 行、E 639 行。发布包及仓库同版字典均为 26 份量表、943 行、66 个核心字段。用清单列出的 9 个编码筛选，D 是 260 行（21 个核心字段），其余 17 个编码共 683 行。保留原始归属，未补造字段或编辑 E 的行。

## 运行与验收

进入主程序“临床资料与量表”，选择虚构患者及随访。基线资料由三页组成。先保存既往史和个人史草稿，再从一般资料统一提交。其他量表各自保存、提交和回看。HAMD 两份评定有不同的答卷标识。旧版演示 JSON 保留在原位置，程序不自动导入。

在已配置 Qt 6、MinGW、CMake 和 Python 3 的 PowerShell 中，从项目根目录运行。将构建目录、Qt 插件目录及发布包路径设为本机路径。每次测试使用新的数据库文件名。

```powershell
$build = "build/verify_p4"
$package = "D:/S3_first/AD量表统一结果数据库-v1.0.0"
$env:QT_PLUGIN_PATH = "C:/Qt/Qt6/6.12.1/mingw_64/plugins"
$env:QT_QPA_PLATFORM = "offscreen"
$db = Join-Path $build ("clinical-" + [guid]::NewGuid().ToString() + ".sqlite")
cmake --build $build --parallel 6
if ($LASTEXITCODE) { throw "构建失败" }
& "$build/ClinicalIntegrationSelfTest.exe" $db
if ($LASTEXITCODE) { throw "临床测试失败" }
python -X utf8 tests/clinical/verify_clinical.py $db $package
if ($LASTEXITCODE) { throw "统一库验收失败" }
```

### 实测结果

Windows、Qt 6.12.1、MinGW 64 位、Ninja Debug。全量构建通过。Qt 使用 offscreen 平台做控件交互测试，未人工检查显示器上的字体和布局。

```text
PASS 292 checks / 11 tabs / 9 scales / 11 submissions / 260 fields
RESPONSES=11 DETAILS=318 D_FIELDS=260
CHECKS=9 ISSUE_ROWS=0
```

[集成测试](../../tests/clinical/ClinicalIntegrationSelfTest.cpp)使用虚构患者，按页面定义填写答案，经实际临床存储流程写入 SQLite 并回读。另用临床页按钮保存、重载和提交无知情者分支，覆盖与知情者身份互斥的状态字段。测试覆盖草稿隔离、提交锁定、有效零、半分、明确缺失、NA、多选互斥、血压拆分、姓名及联系方式隔离。程序退出后，[验收脚本](../../tests/clinical/verify_clinical.py)在新的只读连接中执行发布包原版 `verify-sqlite.sql`。

| 回归目标 | 通过情况 |
| --- | --- |
| GeneralInfoSelfTest | 21/21 |
| ScaleFormSelfTest | 20/20，424 个断言 |
| ScaleStoreSelfTest | 24/24 |
| DbSelfTest | 60/60 |
| ADScaleFormsTest / ADScaleFormsUiTest | 103/103、12/12 |
| ADScaleRulesTest / ADScaleUiTest | 53/53、33/33 |
| EssAnswerSelfTest | 9/9 |

## 联调边界

主程序仍注册演示患者和随访服务。本次验证使用 C 的真实 SQLite 写入层，未验证尚未注册的 `IAssessmentService` 实现和真实患者服务。待 A、C 完成服务注册后，应复测建档、随访、提交和跨页面回读。临床端不执行统一库建表脚本，也不修改公共表结构。数据库、旧 JSON、构建目录和测试日志均不提交。
