#ifndef ADS_NEUROPSYCH_ANSWER_ADAPTER_H
#define ADS_NEUROPSYCH_ANSWER_ADAPTER_H

#include "data/scale_records.h"
#include "ui/forms/AnswerValue.h"

#include <QStringList>
#include <QVector>

namespace ads {
namespace neuropsych {

// E 侧 17 个公共量表（除 ESS 专用 EssAnswerAdapter 外的 16 个新增量表，
// 以及 ESS 的通用字典路径）共用的字典驱动适配层。
//
// 约定：
//  - 作答主键一律是公共 field_code（原样保留点号、方括号、大小写）；
//  - 只把“已采集”的答案写成明细行，未采集不生成行；
//  - 明确缺失写 answer_state + value=NULL（JSON 文本为空），
//    选项自带的缺失状态（ecog/faq 的 NA、cdr 的 9）同时写 option_code；
//  - STT 练习耗时按统一指南 2.6 仅本地使用，不生成统一结果行。

//! 可写入统一结果表的字段（过滤 STT 练习耗时两个本地字段）。
QVector<FieldSpec> writableFieldsForScale(const FieldDictionary &dictionary,
                                          const QString &scaleCode);

//! 生成并校验统一库响应头。任一上下文不合法时返回 false 并写 errors。
bool makeResponseRow(const FieldDictionary &dictionary,
                     const QString &scaleCode,
                     const QString &hospitalId,
                     const QString &patientId,
                     const QString &responseId,
                     const QString &assessmentDate,
                     int revision,
                     ScaleResponseRow *response,
                     QStringList *errors = nullptr);

//! 校验答卷中所有已采集的答案（类型、选项、范围、小数位、缺失状态）。
//! requireCore=true 时再要求至少采集一个 core=1 的公共字段。
QStringList validateSheetAnswers(const FieldDictionary &dictionary,
                                 const QString &scaleCode,
                                 const ScaleAnswerSheet &sheet,
                                 bool requireCore);

bool validateSheetForSubmit(const FieldDictionary &dictionary,
                            const QString &scaleCode,
                            const ScaleAnswerSheet &sheet,
                            QStringList *errors = nullptr);

//! 生成统一结果明细行（只包含已采集字段；不含本地专用字段）。
QVector<ScaleResultRow> toResultRows(const FieldDictionary &dictionary,
                                     const QString &scaleCode,
                                     const ScaleAnswerSheet &sheet,
                                     const ScaleResponseRow &response,
                                     QStringList *errors = nullptr);

//! 生成 C 的 ScaleStore 直接消费的明细记录（字段语义与 toResultRows 完全一致）。
QVector<ScaleResultRecord> toResultRecords(const FieldDictionary &dictionary,
                                           const QString &scaleCode,
                                           const ScaleAnswerSheet &sheet,
                                           const ScaleResponseRow &response,
                                           QStringList *errors = nullptr);

//! 从统一结果表/草稿明细恢复答卷。校验字段存在性、purpose/value_type、
//! answer_state 与 value/option_code 的对应关系；失败返回 false 并写 errors。
bool fromResultRecords(const FieldDictionary &dictionary,
                       const QString &scaleCode,
                       const QVector<ScaleResultRecord> &records,
                       ScaleAnswerSheet *sheet,
                       QStringList *errors = nullptr);

} // namespace neuropsych
} // namespace ads

#endif // ADS_NEUROPSYCH_ANSWER_ADAPTER_H
