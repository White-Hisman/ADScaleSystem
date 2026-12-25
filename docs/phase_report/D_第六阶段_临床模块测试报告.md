# D 第六阶段临床模块测试报告

2026-12-25 · Windows / Qt 6.12.1 / MinGW / Ninja / Debug · `de7fd86` 加 D 本轮改动

**D 独立测试通过，正式跨组联调待完成。** 本轮使用 B 的实际患者新增页、演示患者与随访服务、D 的临床页面和 C 的 SQLite 存储层。测试均使用虚构数据。没有连接正式患者服务，也未生成 C 的正式导出文件。

## 可复现步骤

在仓库根目录打开已配置 Qt、MinGW、Ninja、CMake 和 Python 3 的 PowerShell。`$build` 可改成 Qt Creator 已配置的构建目录。使用新库名，测试会拒绝覆盖已有数据库。

```powershell
$build = "build/verify_p4"
$package = "D:\S3_first\AD量表统一结果数据库-v1.0.0"
$env:QT_QPA_PLATFORM = "offscreen"
cmake --build $build --parallel 6
if ($LASTEXITCODE) { throw "构建失败" }
$id = [guid]::NewGuid().ToString("N")
$db = "$build/d6-$id.sqlite"
& "$build/ClinicalIntegrationSelfTest.exe" --phase6 $db
if ($LASTEXITCODE) { throw "临床自测失败" }
python -B -X utf8 tests/clinical/verify_phase6.py $db $package --checklist "$build/d6-$id.csv"
if ($LASTEXITCODE) { throw "独立复核失败" }
```

`--phase6` 在原回归基础上增加跨页面病例。`verify_phase6.py` 复用 `verify_clinical.py` 的只读独立连接及发布包 `verify-sqlite.sql`，再检查第六阶段专用样例。`--checklist` 可省略，指定时只新建文件。脚本只适用于上述测试库，数量和特定病例为固定预期。生成的 SQLite 和日志留在构建目录。

## 运行结果

| 检查 | 实测 |
| --- | --- |
| 全量构建及默认回归 | 构建通过。构建目录中 11 个 `*Test.exe` 均返回 0 |
| 临床默认模式 | 293 项检查，11 个标签页，9 个公共编码，11 份正式答卷，覆盖 260 字段 |
| 临床 `--phase6` | 主程序计数 295 项，另执行 `ClinicalHandoff.cpp` 内的跨页断言。13 份正式答卷，338 条明细 |
| 发布包独立验收 | `RESPONSES=13 DETAILS=338 D_FIELDS=260`，`CHECKS=9 ISSUE_ROWS=0` |
| 第二次独立重建 | 两个新库分别导出的字段核对 CSV 内容一致。患者 UUID 等运行时数据未进入核对表 |

**反向验证**　在一次性副本中仅把 SCD-03 总分从 4.5 改为 4。通用 SQL 检查仍为 0 条问题，新增的逐题及总分核对明确报出 SCD-03 并返回失败。原样例库未修改。

默认回归包含 `ADScaleFormsTest`、`ADScaleFormsUiTest`、`ADScalePatientServiceTest`、`ADScaleRulesTest`、`ADScaleUiTest`、`ClinicalIntegrationSelfTest`、`DbSelfTest`、`EssAnswerSelfTest`、`GeneralInfoSelfTest`、`ScaleFormSelfTest` 和 `ScaleStoreSelfTest`。

## 临床字段、用语与保存行为

| 核对点 | 方法和实际结果 |
| --- | --- |
| 一般资料、既往史、个人史 | 三页合并提交得到 94 行。保存和回读保留本地样例姓名，正式结果未出现样例姓名和电话。血压提示补充顺序、单位与示例，两组血压各拆为收缩压、舒张压 |
| 现病史、结构性访谈 | 核对主诉、认知障碍表现、精神行为症状等字段与字典。优化记忆力及语言追问提示。点击“无知情者”并保存、重载、提交，关系和观察追问未写入 |
| 检查、诊断与随访 | 27 个公共路径均有样例。MRI 父题切换后清除隐藏追问，G1 未查保留状态及编码。自由文本新增去除身份信息的提示 |
| SCD-Q9 | 核对 D4、D5、D7 频率题。原样例 8.5 分，新增 SCD-02 为 0，SCD-03 为 4.5。逐题公共值与 JSON 输入一致，保存、重载、提交后总分不变 |
| HAMD、HAMA | 对照字典核对 17 项抑郁和 14 项焦虑的条目名称及 HAMD 分级文字。两次 HAMD 评定分别保存。两表的 0 分均有效 |
| GDS-15、情景选择题 | GDS 原答、反向题评分和总分均回读，31 行合计样例总分 10。情景题 6 个程度字段按原编码保存 |
| 临床状态保护 | 草稿不出现在正式主表。提交后草稿清空，临床页面不允许覆盖已提交答卷。缺失、未采集及有效零的细节见[映射核对记录](D_第六阶段_映射核对记录.md) |

字段覆盖通过自动填写表单、调用存储接口及独立读库核对。结构性访谈和两份跨页 SCD 答卷另走实际保存与提交按钮。以上覆盖不代表已人工逐键测试每个选项或完成临床专业审定。

## 患者交接与剩余验证

1. 在 B 的 `PatientModuleWindow` 打开新增表单，填写虚构记录并点击保存。测试程序将返回的患者 UUID 传给 `ModuleContext`。首次打开无随访时临床页禁止保存，不回退到其他患者。
2. 添加演示随访后，读回的患者缺少 `hospitalId`，临床页提示缺少医院编码并阻止录入。仅对测试内存记录补入演示医院后，刷新成功。双随访下刷新保留已选项，重新进入时默认定位最新日期。
3. 填写 SCD-02 后尝试切换患者并取消，原答和原患者保留。随后提交，切换到统一病例再提交 SCD-03。检查医院、患者、随访、提交状态、修订号和明细数量。误传本院编号时阻止录入。往返切换后分别回读 0 分和 4.5 分。
4. **待 B、C、A 接通后复测**　从患者详情实际按钮进入临床，核验新患者自带医院编码及持久化随访。注册正式量表服务后走草稿、提交、重启回读，再核对实际查询、CSV 导出和统一库验收。对照清单见[跨成员补充说明](D_第六阶段_跨成员补充说明.md)。

[临床字段核对表](D_第六阶段_临床字段核对表.csv) 列出逐字段来源、映射、取值约束及本轮样例覆盖。
