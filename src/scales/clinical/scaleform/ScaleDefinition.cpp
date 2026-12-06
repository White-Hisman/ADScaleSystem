#include "ScaleDefinition.h"

#include <QDate>

namespace clinical {

const ScaleOption *ScaleItem::option(const QString &code) const
{
    for (const ScaleOption &candidate : options) {
        if (candidate.code == code)
            return &candidate;
    }
    return nullptr;
}

QStringList ScaleItem::selectedCodes(const QVariantMap &answers) const
{
    const QString raw = answers.value(code).toString();
    QStringList codes;
    for (const QString &part : raw.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        const QString trimmed = part.trimmed();
        if (!trimmed.isEmpty())
            codes.append(trimmed);
    }
    return codes;
}

bool ScaleItem::hasAnswer(const QVariantMap &answers) const
{
    if (!answers.contains(code))
        return false;

    const QVariant value = answers.value(code);
    switch (type) {
    case ScaleItemType::SingleChoice:
    case ScaleItemType::MultiChoice:
        return !value.toString().trimmed().isEmpty();
    case ScaleItemType::Number:
        return value.isValid() && !value.isNull();
    case ScaleItemType::Text:
        return !value.toString().trimmed().isEmpty();
    case ScaleItemType::Date:
        return QDate::fromString(value.toString(), QStringLiteral("yyyy-MM-dd")).isValid();
    }
    return false;
}

bool ScaleItem::isVisible(const QVariantMap &answers) const
{
    if (visibleParent.isEmpty())
        return true;

    const QString raw = answers.value(visibleParent).toString();
    if (raw.trimmed().isEmpty())
        return false;

    // 父条目可能是多选（逗号分隔），任意一个命中即显示。
    for (const QString &part : raw.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        if (visibleValues.contains(part.trimmed()))
            return true;
    }
    return false;
}

double ScaleItem::scoreOf(const QVariantMap &answers) const
{
    if (!hasAnswer(answers))
        return 0.0;

    switch (type) {
    case ScaleItemType::SingleChoice: {
        const ScaleOption *chosen = option(answers.value(code).toString());
        return chosen ? chosen->score : 0.0;
    }
    case ScaleItemType::MultiChoice: {
        double sum = 0.0;
        for (const QString &selected : selectedCodes(answers)) {
            if (const ScaleOption *chosen = option(selected))
                sum += chosen->score;
        }
        return sum;
    }
    case ScaleItemType::Number:
    case ScaleItemType::Text:
    case ScaleItemType::Date:
        return 0.0;
    }
    return 0.0;
}

QList<const ScaleItem *> ScaleDefinition::allItems() const
{
    QList<const ScaleItem *> result;
    for (const ScaleSection &section : sections) {
        for (const ScaleItem &item : section.items)
            result.append(&item);
    }
    return result;
}

const ScaleItem *ScaleDefinition::findItem(const QString &itemCode) const
{
    for (const ScaleSection &section : sections) {
        for (const ScaleItem &item : section.items) {
            if (item.code == itemCode)
                return &item;
        }
    }
    return nullptr;
}

QList<ScaleValidationIssue> ScaleDefinition::validate(const QVariantMap &answers, bool forSubmit) const
{
    QList<ScaleValidationIssue> issues;

    for (const ScaleSection &section : sections) {
        for (const ScaleItem &item : section.items) {
            if (!item.isVisible(answers))
                continue;

            if (!item.hasAnswer(answers)) {
                if (forSubmit && item.required) {
                    const QString action = item.type == ScaleItemType::Text
                                               ? QStringLiteral("请填写")
                                               : (item.type == ScaleItemType::Number
                                                      ? QStringLiteral("请填写")
                                                      : QStringLiteral("请选择"));
                    issues.append({item.code, QStringLiteral("%1 %2").arg(item.itemNo, action)});
                }
                continue;
            }

            if (item.type == ScaleItemType::SingleChoice) {
                if (item.option(answers.value(item.code).toString()) == nullptr) {
                    issues.append({item.code,
                                   QStringLiteral("%1 的取值不在选项范围内").arg(item.itemNo)});
                }
                continue;
            }

            if (item.type == ScaleItemType::MultiChoice) {
                for (const QString &selected : item.selectedCodes(answers)) {
                    if (item.option(selected) == nullptr) {
                        issues.append({item.code,
                                       QStringLiteral("%1 含无效选项编码 %2").arg(item.itemNo, selected)});
                        break;
                    }
                }
                continue;
            }

            if (item.type == ScaleItemType::Number && item.hasRange) {
                bool ok = false;
                const double value = answers.value(item.code).toDouble(&ok);
                if (!ok || value < item.minimum || value > item.maximum) {
                    issues.append({item.code,
                                   QStringLiteral("%1 应在 %2–%3%4 之间")
                                       .arg(item.itemNo)
                                       .arg(item.minimum)
                                       .arg(item.maximum)
                                       .arg(item.unit)});
                }
            }
        }
    }

    return issues;
}

double ScaleDefinition::totalScore(const QVariantMap &answers) const
{
    double sum = 0.0;
    for (const ScaleSection &section : sections) {
        for (const ScaleItem &item : section.items) {
            if (item.isVisible(answers))
                sum += item.scoreOf(answers);
        }
    }
    return sum;
}

int ScaleDefinition::answeredCount(const QVariantMap &answers) const
{
    int count = 0;
    for (const ScaleSection &section : sections) {
        for (const ScaleItem &item : section.items) {
            if (item.isVisible(answers) && item.hasAnswer(answers))
                ++count;
        }
    }
    return count;
}

int ScaleDefinition::visibleCount(const QVariantMap &answers) const
{
    int count = 0;
    for (const ScaleSection &section : sections) {
        for (const ScaleItem &item : section.items) {
            if (item.isVisible(answers))
                ++count;
        }
    }
    return count;
}

bool ScaleDefinition::isComplete(const QVariantMap &answers) const
{
    for (const ScaleSection &section : sections) {
        for (const ScaleItem &item : section.items) {
            if (!item.isVisible(answers))
                continue;
            if (item.required && !item.hasAnswer(answers))
                return false;
        }
    }
    return true;
}

} // namespace clinical
