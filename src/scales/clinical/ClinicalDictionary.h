#pragma once

#include "scaleform/ScaleDefinition.h"
#include "ui/forms/FieldSpec.h"

namespace clinical {

// 以公共字典为唯一的类型、选项与 core 来源，映射表只提供本地编码。
class ClinicalDictionary
{
public:
    static const ClinicalDictionary &instance();
    QString error;
    FieldDictionary fields;
    QString local(const QString &scale, const QString &path) const;
    QString publicScale(const QString &page) const;
    const ScaleDefinition *definition(const QString &page) const;
    QList<ScaleDefinition> forms;

private:
    ClinicalDictionary();
    ScaleDefinition build(const QString &page, const QString &title) const;
    QHash<QString, QString> m_codes;
};

} // namespace clinical
