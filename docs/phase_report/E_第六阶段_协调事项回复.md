# E 第六阶段跨成员协调事项回复

**回复人：** E（神经心理量表负责人）
**日期：** 2026-12-24
**回复对象：** B《跨成员协调事项清单》CO-22 / CO-23 / CO-24，A《第六阶段统一联调基线与跨成员事项裁定》
**统一联调基线：** `v0.6.0-phase6-rc1`（`de7fd86`；`origin/A@ff58536` 含后续裁定文档同步）
**E 分支状态：** 已合并 `origin/A@ff58536`，合并后全量构建通过、13 套自测全部退出码 0

---

## 一、CO-22：E 用哪个提交合并

**E-01 已闭环；以合并统一基线后的 `origin/E` 最新提交作为 E 的联调合入候选。**

- 原 `fix/E-restore-phase6-baseline@29879b6` 与 `E@3c98fd9` 两条恢复线不再并存：E 当前分支已合并统一联调基线 `origin/A@ff58536`（含 `de7fd86` / `v0.6.0-phase6-rc1`），并保留 E-02/E-03 整改提交。
- 合并后 `git diff origin/A E -- src/scales/clinical/` 为空；`src/scales/clinical/` 与统一基线完全一致，不会再次删掉 D 的临床代码。
- CMake 中 D 的 `SCALEFORM_SOURCES`、`ScaleFormDemo`、`ScaleFormSelfTest` 均保留；合并后 `ScaleFormSelfTest` 20 例 / 424 断言通过、`GeneralInfoSelfTest` 21/21 通过。
- 合并后全量 13 套自测全部通过（见 `docs/phase_report/E_Phase6_测试输出/全量自测汇总.txt`）；E 新增的自测为 `ENeuropsychAdapterSelfTest`（207 项）与 `ENeuropsychIntegrationSelfTest`（355 项）。
- 不再把 `A-integration@9266362`、`A-phase6-rectification@1f7d86c` 或旧 E 合并线作为合并源。

## 二、CO-23：E 侧公共 `scale_code` 最终清单（17 个）

E 侧公共编码共 **17 个**，全部有真实可录入的字典驱动页面、答案适配层和统一结果表写入；**`handedness`、`logical_memory` 归 E**（与 A 裁定一致，不归 D）：

`mmse`、`mocab`、`cdr`、`adas_cog`、`handedness`、`logical_memory`、`stt`、`avlt`、`vft`、`bnt`、`mes`、`faq`、`npi`、`ecog`、`psqi`、`rbdsq`、`ess`

- 17 个 `scale_code` 共 **683 个公共字段、45 个 core=1 字段**；每份答卷提交前校验至少一个 core 字段已采集。
- 统计页可按上述 17 个 `scale_code` 做聚合维度；字段级清单、core 字段与字段数见 `docs/system-design/E-神经心理字段映射表.md`。
- 这 17 个编码中，`gds15` 归 D，不在 E 清单内。

### 分 scale 字段数 / core 数（供统计页核对）

| scale_code | 字段数 | core=1 数 |
| --- | ---: | ---: |
| mmse | 31 | 2 |
| mocab | 33 | 2 |
| cdr | 124 | 4 |
| adas_cog | 156 | 3 |
| handedness | 11 | 2 |
| logical_memory | 8 | 4 |
| stt | 4 | 2 |
| avlt | 41 | 3 |
| vft | 5 | 5 |
| bnt | 91 | 2 |
| mes | 28 | 3 |
| faq | 14 | 2 |
| npi | 64 | 3 |
| ecog | 16 | 2 |
| psqi | 34 | 3 |
| rbdsq | 15 | 2 |
| ess | 8 | 1 |
| **合计** | **683** | **45** |

## 三、CO-24 / CO-06：`ess_cases.json`

- `tests/data/ess_cases.json` 已随统一基线保留，E 未删除；E 的 `EssAnswerAdapter` / `EssAnswerSelfTest` 继续随基线维护。
- 合并统一基线后 `EssAnswerSelfTest` **9 例 / 9 通过**，退出码 0，不再出现集成版缺文件导致失败的情况。
- E 的通用页面另使用 `resources/dict/fields.csv` 对 ESS 的 8 个 `situations[q1..q8].response` 做录入与统一库写入；原 ESS 专用适配层保留为回归样例，二者都使用公共字段路径 `situations[qN].response` 作为入库编码。

## 四、本次同时对齐的 A 裁定

1. **字段数量**：执行 A 的书面确认——D 侧 260 行、E 侧 683 行、合计 943 行；E 已将 `field_mapping.csv` 合并为「D 260 行取统一基线回填结果 + E 683 行取 E 整改回填结果」，两列全部非空，无“待实现”。
2. **患者标识 / 跨模块跳转（CO-03 / CO-07 / CO-18）**：E 页面默认使用统一病例 `HOSP-DEMO-001` / `PT-DEMO-0001`；从患者详情经 `ModuleContext::requestActivation(moduleId, patientUuid)` 进入时，用 `currentPatientUuid()` 预填患者 UUID（`patientId == PatientRecord::uuid`）。
3. **统一结果层口径**：E 侧 `occurrence_key` 均写 `default`（方括号实例已属 `field_code`）；有效 0 分 / `"0"` 写 `answered`；未采集不出行；缺失写 `value=NULL` + 公共 `answer_state`，NA 等自带缺失态写 `option_code`。
4. **STT 练习耗时**按统一指南 2.6 不写统一结果表，仅正式耗时 `a_test_elapsed` / `b_test_elapsed` 写入（core）。

## 五、仍需 A / C 确认

1. `field_mapping.csv` 的 `occurrence_rule` 对含方括号字段写“多实例：occurrence_key 取 1..n”，与统一接入指南 2.5 的 VFT 示例（`occurrence_key=default`）文字冲突；E 写入按指南取 `default`，建议 C 统一修订该列文案。
2. 发布包 `verify-sqlite.sql` 尚未随仓库提供，独立连接验收的 `ISSUE_ROWS=0` 需 A/C 提供脚本后复跑（E 集成自测另含 17 份答卷的提交、回读、更正与幂等检查，但不替代发布包原文验收）。
3. 字典未覆盖的 MoCA-B 单题计时、图片资源字段，以及需经确认公式的 CDR/PSQI 等自动评分，未在本轮自行新增；仍按公共字典字段由评定者录入，需 A/C 另定本地扩展字段或评分口径。

---

**E 侧结论：CO-22、CO-23、CO-24 已有明确答复；E 分支已基于统一联调基线合并并推送 `origin/E`，可直接进入 A 的复核与后续联调。**
