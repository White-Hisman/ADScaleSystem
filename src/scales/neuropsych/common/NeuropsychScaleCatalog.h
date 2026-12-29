#ifndef ADS_NEUROPSYCH_SCALE_CATALOG_H
#define ADS_NEUROPSYCH_SCALE_CATALOG_H

#include <QString>
#include <QStringList>
#include <QVector>

namespace ads {
namespace neuropsych {

// E 侧 17 个统一 scale_code 的界面目录（第六阶段整改 E-02）。
// 顺序与《AD 量表统一结果数据库统一接入实施指南》第四节的清单一致。
// 字段主键只有一个来源：resources/dict/fields.csv 的公共 field_code。
struct ScaleCatalogEntry
{
    QString code;      //!< 公共 scale_code，原样入库
    QString shortName; //!< 导航与标题使用的简称
    QString hint;      //!< 页面顶部的录入/计时/评分提示
    bool hasTiming() const;
};

const QVector<ScaleCatalogEntry> &scaleCatalog();
QStringList scaleCodes();
bool isKnownScaleCode(const QString &scaleCode);
QString shortNameForScale(const QString &scaleCode);
QString hintForScale(const QString &scaleCode);

//! 统一接入指南 2.6：STT 练习耗时（a_practice_elapsed / b_practice_elapsed）
//! 按本组约定不写统一结果表，只作为本地练习记录使用。
bool isLocalOnlyField(const QString &scaleCode, const QString &fieldCode);

//! 单题计时等字典未覆盖的本地扩展键（没有对应公共字段，不参与统一结果行）。
QStringList localTimingFieldCodes(const QString &scaleCode);

} // namespace neuropsych
} // namespace ads

#endif // ADS_NEUROPSYCH_SCALE_CATALOG_H
