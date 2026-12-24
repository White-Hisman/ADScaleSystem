# E 第六阶段联调前整改报告（E-01 / E-02 / E-03）

**负责：** E（神经心理量表负责人）
**日期：** 2026-12-24
**分支：** `E`（整改基线 `origin/A` @ `29879b6`，阶段标签 `v0.5.0-phase5`）
**依据：** 《第六阶段联调前问题整改清单》（A，2026-12-24）E-01、E-02、E-03；《AD 量表统一结果数据库统一接入实施指南》；`docs/project-overview/分工.md`

---

## 一、结论

| 整改项 | 结论 | 关键证据 |
| --- | --- | --- |
| **E-01** 恢复与 `origin/A` 一致的临床代码基线 | ✅ 已闭环 | `git diff origin/A E -- src/scales/clinical/` 为空；`ScaleFormSelfTest` 20 例 / 424 断言通过、`GeneralInfoSelfTest` 21/21 通过；CMake 中 `SCALEFORM_SOURCES`、`ScaleFormDemo`、`ScaleFormSelfTest` 等目标存在 |
| **E-02** 补齐 16 个量表页面、适配层、统一库接入与测试 | ✅ 已交付整改版本 | 新增 `src/scales/neuropsych/common/` 通用字典驱动页面与适配层，17 个公共 `scale_code` 全部可从导航进入并录入；`ScaleStore` 草稿/提交/回读/更正链路通过集成自测 353 项 |
| **E-03** E 侧字段映射回填与字段级映射表 | ✅ 已交付整改版本 | `field_mapping.csv` E 侧 **683/683 行**两列已填且无“待实现”；新增 `docs/system-design/E-神经心理字段映射表.md`；适配层自测 207 项通过 |

**E 侧三个整改项已完成代码与文档交付；仍需 A/C 复核后并入集成基线。** 另有四项需 A/C 确认的口径与待补验收事项列在第六节。

---

## 二、E-01：分支基线恢复（已闭环）

- 当前 `E` 相对 `origin/A` 只改了 E 自己的文件：`resources/dict/field_mapping.csv`、`docs/requirements/AD量表统一结果数据库/E-03-字段映射回填说明.md`，以及本次新增的 `src/scales/neuropsych/common/`、`tests/neuropsych/`、E 侧映射表与测试输出；**未改** `src/scales/clinical/`、`src/data/`、`src/services/` 或 `src/main.cpp`。
- 基线构建（`cmake --build build --parallel 8`，Qt 6.5.3 MinGW 64）全目标通过。
- 回归结果（均为整改后重新构建后运行）：
  - `GeneralInfoSelfTest`：21/21 通过，退出码 0；
  - `ScaleFormSelfTest`：20 例通过、424 断言通过，退出码 0；
  - `EssAnswerSelfTest`：9/9 通过，退出码 0。
- 输出留痕：`docs/phase_report/E_Phase6_测试输出/`。

---

## 三、E-02：16 个量表页面、适配层与统一库接入

### 3.1 新增/修改文件

```text
src/scales/neuropsych/common/NeuropsychScaleCatalog.h/.cpp   # 17 个公共 scale_code 目录、提示、本地字段判定
src/scales/neuropsych/common/NeuropsychAnswerAdapter.h/.cpp # 通用 FieldAnswer ↔ ScaleResultRow ↔ ScaleResultRecord
src/scales/neuropsych/common/NeuropsychScoring.h/.cpp       # 已确认评分规则（MMSE 总分）
src/scales/neuropsych/common/NeuropsychScalePage.h/.cpp     # 单量表字典驱动页面 + ScaleStore 接入
src/scales/neuropsych/common/NeuropsychModulePage.h/.cpp    # 17 个量表左侧导航 + 按需创建页面
src/scales/neuropsych/e_neuropsych_module.cpp               # createWidget 改为 NeuropsychModulePage
src/scales/neuropsych/CMakeLists.txt                         # e_neuropsych 增加通用适配层源码并链接 Qt6::Sql
CMakeLists.txt                                              # 仅追加 E 两个自测目标、E 集成自测依赖与资源
tests/neuropsych/NeuropsychTestSupport.h
tests/neuropsych/ENeuropsychAdapterSelfTest.cpp             # 207 项通过
tests/neuropsych/ENeuropsychIntegrationSelfTest.cpp         # 353 项通过
```

未修改 `main.cpp`（`ENeuropsychModule` 已在 `registerModules()` 中注册，模块标识保持 `scale-neuro`）；未触碰 `src/scales/clinical/`。

### 3.2 17 个公共编码

`mmse`、`mocab`、`cdr`、`adas_cog`、`handedness`、`logical_memory`、`stt`、`avlt`、`vft`、`bnt`、`mes`、`faq`、`npi`、`ecog`、`psqi`、`rbdsq`、`ess`。

模块入口 `NeuropsychModulePage` 左侧列出 17 个量表（`NeuropsychScalePage` 按需创建），右侧为当前量表的字典驱动分页表单。每个量表字段数、core 数与 `fields.csv` 完全一致（683 字段、45 个 E 侧 core）。原 ESS 专用 `EssPage` / `EssAnswerAdapter` 保留编译并通过回归，不删除。

### 3.3 页面能力

- 由 B 的 `PagedFormView` 按 `fields.csv` 生成分页录入：`choice`、`choices`、`number`、`text`、`texts`、`date`、`time`、`duration` 八种类型；进度、错误定位、缺失状态框、计时控件沿用 B。
- 页面顶部可编辑脱敏上下文：医院编码、患者标识、答卷标识、评估日期；默认值来自当前医院/操作人员配置或虚构演示值。
- **保存草稿** → `ScaleStore::saveDraft`，只写本地扩展表 `t_scale_session` / `t_scale_draft_result`，不写统一表。
- **提交** → 先经 B `PagedFormView` 校验 + E 适配层复核（至少一个 `core=1` 已采集，所有已采集值合法），再 `ScaleStore::submitResponse` 在同一事务写 `scale_response` / `scale_result`。
- **已提交只读**：字段行禁用、保存/提交/清空按钮禁用；可“新建空白答卷”或从“已保存答卷”下拉载入草稿/已提交卷；载入后恢复答案与状态；可再次提交草稿。
- 新增 `NeuropsychAnswerAdapter`：按公共 `field_code` 生成/回读 `ScaleResultRow` 与 `ScaleResultRecord`；未采集不出行；明确缺失 `value=NULL` + 公共 `answer_state`；`occurrence_key=default`（方括号实例已含在 `field_code` 中）；对未知字段、类型/purpose 不一致、非法 JSON 拒绝回读。
- **E-02 特殊口径**：
  - `ecog` / `faq` 选 `NA` → `answer_state=na`、`value=NULL`、`option_code=NA`；
  - `cdr` 选 `9` → `answer_state=unknown`（或字典规定 `not_applicable`）、`value=NULL`、`option_code=9`；
  - 有效 `0` 分 / 选项 `"0"` → `answered`，0 值写入 JSON `0` 或 `"0"`；
  - `choices` 必须按字典顺序、数组无重复；`texts` 保留原答顺序与重复词；
  - `duration` 为非负整数秒、`time` 为 `HH:mm:ss`，范围/小数位按 `fields.csv`；
  - **STT 练习耗时** `a_practice_elapsed` / `b_practice_elapsed` 仅本地记录，不生成统一明细行；正式耗时 `a_test_elapsed` / `b_test_elapsed` 为 core 并写入；
  - **MMSE 总分**：30 个 `score_01..score_30` 全部有效作答（0/1）时自动汇总 `total` = 得分和（满分 30）。其余 derived/rating 字段（CDR 分级/CDR-SB、ADAS-Cog 总分、PSQI 分项等）字典没有可逐项复核的公式，由评定者按公共字段录入，适配层只校验类型/范围/小数位，不擅自改评分规则。

### 3.4 已知组件问题及 E 侧规避

B 的 `FieldRow::snapshot()` 在“选项自带缺失状态”（例如 ECOG 选 NA、CDR 选 9）时会先把状态框同步为缺失态，下一次 `snapshot()` 只返回 `answer_state` 而丢失 `option_code`。E 页面在 `NeuropsychScalePage::syncSheetFromRows()` 中先检查编辑器 `answer()`，保留其 `option_code` 后再写答卷，避免统一库中 `ecog.q1 NA` 等行丢 `option_code`。集成自测 U29–U32 已用真实 `ChoiceEditor` 复现并验证。
建议 B 在其组件层修复 `FieldRow::snapshot()`，D 若复用 B 控件也应关注；E 不改 B 的共享文件。

---

## 四、E-03：字段映射回填与字段级映射表

- `resources/dict/field_mapping.csv`：E 侧 683 行 `internal_code`、`internal_label` 全部非空；`待实现` 0 处；`purpose/value_type/core` 与 `fields.csv` 逐行一致；`(scale_code, field_code)` 集合与 `fields.csv` E 侧 683 个字段完全一致。
- 回填口径：
  - 16 个新增通用适配层量表：`internal_code = field_code`、`internal_label = field_label`（通用页面与 `FieldAnswer` 实际使用的本地键就是公共 `field_code`）；
  - ESS 8 行保留专用适配层既有内码（`ess_q1_sitting_read` … `ess_q8_car_stopped`）与标签；
  - `note` 说明各字段通用适配层处理；缺失选项补充 `answer_state/option_code` 口径；MMSE `total` 补充自动汇总说明；STT 练习字段补充不写统一表说明。
- 新增 `docs/system-design/E-神经心理字段映射表.md`：
  - 17 个 `scale_code` 的字段数 / core 汇总（683 / 45）；
  - 全部 683 行字段级明细（field_code、字典标签、类型、用途、core、internal_code、internal_label）；
  - 缺失选项、计时字段、本地字段、ESS 内码表、复核记录。
- 更新 `docs/requirements/AD量表统一结果数据库/E-03-字段映射回填说明.md` 为第六阶段最终口径（原文件仅 ESS 8 行已回填；现 683 行全部回填；修正历史行数口径）。

---

## 五、测试与构建结果

**环境：** Windows，Qt 6.5.3 `mingw_64`，MinGW 13.1.0，CMake（`build/` 为本地 Debug 构建）。

| 目标 | 结果 |
| --- | --- |
| `cmake --build build --parallel 8`（全量） | 全部目标构建通过 |
| `ENeuropsychAdapterSelfTest` | **207 项通过，0 失败**，退出码 0 |
| `ENeuropsychIntegrationSelfTest` | **353 项通过，0 失败**，退出码 0 |
| `EssAnswerSelfTest` | 9/9 通过，退出码 0 |
| `GeneralInfoSelfTest` | 21/21 通过，退出码 0 |
| `ScaleFormSelfTest` | 20 例 / 424 断言通过，退出码 0 |
| `ADScaleFormsTest` / `ADScaleFormsUiTest` | 103/103、12/12 通过（基线回归） |
| `ADScaleRulesTest` / `ADScaleUiTest` | 53/53、33/33 通过（基线回归） |
| `ScaleStoreSelfTest` / `DbSelfTest`（完整权限下） | 24/24、60/60 通过（基线回归） |

**自测覆盖：**
- 适配层 207 项：17 个 `scale_code` 的字典字段数（683）、core 数（45）、每量表态统一明细生成与回读往返、`ecog`/`faq` NA、`cdr` 9=unknown、有效 0 分、未施测 NULL 行、VFT 词语顺序与重复、AVLT 多选顺序/去重、`mocab` time/duration、STT 练习耗时排除、MMSE 总分、非法 JSON/purpose/字段回读拒绝、响应上下文校验、E-03 映射 683 行核对。
- 集成 353 项：17 个量表逐量 `answers → ScaleResultRecord → ScaleStore::saveDraft`（不写统一表）→ `submitResponse` → `listResults` 回读 → 会话状态 → 幂等重试；MMSE 更正 revision 1→2 且旧明细替换、旧修订再提交判 Conflict；`NeuropsychModulePage` 的 17 个页面按需创建、字段数/页数/首 core 行一致；真实 `NeuropsychScalePage` 的 MMSE 草稿→提交→新建→载入→只读、ESS 草稿载入后继续提交、ECOG 真实 `ChoiceEditor` 选 NA 的 `option_code` 落库。

输出文件：
- `docs/phase_report/E_Phase6_测试输出/README.txt`
- `docs/phase_report/E_Phase6_测试输出/ENeuropsychAdapterSelfTest_输出.txt`
- `docs/phase_report/E_Phase6_测试输出/ENeuropsychIntegrationSelfTest_输出.txt`
- `docs/phase_report/E_Phase6_测试输出/E-01_*.txt`

---

## 六、需 A/C 确认与遗留事项

1. **行数口径冲突（需 A/C 确认）**：整改清单写 E 侧 639 行、D 侧 304 行，但当前发布包同版 `fields.csv` 实际按 `scale_code` 分组是 **E 侧 683、D 侧 260**（合计 943）。第五阶段 A 核对记录也沿用 304/639，而 D 的 12/24 交付物清单已指出 304/639 需复核。本次 E-03 按实际 683 行完成；请 A 统一修正验收范围。
2. **occurrence_rule 口径（需 C/A 确认）**：`field_mapping.csv` 当前对含方括号字段的 `occurrence_rule` 写“occurrence_key 取 1..n，无前导零”，但统一接入指南 2.5 的 VFT 示例明确 `animals[seconds_01_15].words` 的 `occurrence_key=default`，且字段路径已含实例序号。E 适配层按指南对所有 E 明细写 `default`；建议 C 修订 `occurrence_rule` 生成文案，避免联调误判。
3. **发布包独立验收（待 A/C）**：`verify-sqlite.sql` 脚本/发布包 `D:/AD量表统一结果数据库-v1.0.0.zip` 本机仓库与 D 盘根目录均未找到，无法本轮用独立连接执行并给出 `ISSUE_ROWS=0` 的发布包原文结果；集成自测已检查自制业务不变量（见上），但不替代发布包验收。请 A/C 提供脚本后由 E/C 在联调时复跑。
4. **未新增的高级交互/本地扩展**：现有字典未定义 MoCA-B 单题计时（H15-03、H15-07）及 BNT/MoCA-B 图片资源字段；两张 v1.0.0 公共表也不承载此类信息。本轮未自行新增本地表/列或图片映射字段（避免修改公共结构）。如 A 要求单题计时落 `t_scale_session` / `t_scale_draft_result`，请 C 先给出本地扩展字段约定后再接。原需求中的 CDR 自动综合算法、CDR-SB 计算、ADAS-Cog 自动评分、PSQI 分档算法等未见可逐项复核数据字典公式，本轮不擅自计算，由评定者按公共字段录入。
5. **E 模块主入口仍由 `main.cpp` 的 `settings.setDemoMode(true)` 启动**：患者/随访等模块仍为演示服务；E 的量表页面已直接使用 SQLite 统一结果层。页面上下文目前为可编辑的脱敏标识，`IAssessmentService` 与患者主数据映射需 A/C 后续联调。

---

## 七、复现

```powershell
# 在 D:\ADScaleSystem，Qt/MinGW bin 已在 PATH：
cmake --build build --parallel 8
.\build\ENeuropsychAdapterSelfTest.exe
.\build\ENeuropsychIntegrationSelfTest.exe
.\build\EssAnswerSelfTest.exe
.\build\GeneralInfoSelfTest.exe
.\build\ScaleFormSelfTest.exe
```

> 注：在受限沙箱中运行 `*SelfTest` 可能因无法创建/删除临时数据库而误报失败；本报告结果为普通权限（可写临时目录）下运行。全部为虚构测试数据。
