#ifndef ADS_ESSANSWERADAPTER_H
#define ADS_ESSANSWERADAPTER_H

#include "EssData.h"
#include "ui/forms/AnswerValue.h"
#include "ui/forms/FieldSpec.h"

#include <QString>
#include <QStringList>
#include <QVector>

namespace ads {
namespace ess {

//! 统一库量表编码，固定为 resources/dict/fields.csv 中的 "ess"。
QString canonicalScaleCode();

//! 顺序对应 EssData 的 answers[0..7]；越界返回空字符串。
QString fieldCodeForIndex(int index);

//! 支持统一下发编码和本地文档别名；找不到返回 -1。
int indexForFieldCode(const QString &fieldCode);

//! 单题转换为公共答案。Valid 时 value 写字符串选项码 "0".."3"。
FieldAnswer toFieldAnswer(int index, const ItemAnswer &item);

//! 单题反向转换。只接受 ESS 的四种状态；非法选项码返回 false。
bool fromFieldAnswer(const FieldAnswer &answer,
                     int index,
                     ItemAnswer *item,
                     QString *error = nullptr);

//! 整份记录转公共答卷。字段按 fieldCode 查找，不依赖字典行序。
bool toAnswerSheet(const Record &record,
                   const FieldDictionary &dictionary,
                   ScaleAnswerSheet *sheet,
                   QStringList *errors = nullptr);

//! 从公共答卷恢复 ESS 记录。只写 answers，不改记录的其他上下文。
bool fromAnswerSheet(const ScaleAnswerSheet &sheet,
                     Record *record,
                     QStringList *errors = nullptr);

//! 生成统一库响应头。四个上下文值必须由调用方传入，缺失时返回 false。
bool makeResponseRow(const Record &record,
                     const QString &hospitalId,
                     const QString &responseId,
                     const QString &assessmentDate,
                     int revision,
                     ScaleResponseRow *response,
                     QStringList *errors = nullptr);

//! 生成统一结果行；未填写题不生成行，缺失状态写 NULL。
QVector<ScaleResultRow> toResultRows(const Record &record,
                                     const FieldDictionary &dictionary,
                                     const ScaleResponseRow &response,
                                     QStringList *errors = nullptr);

} // namespace ess
} // namespace ads

#endif // ADS_ESSANSWERADAPTER_H
