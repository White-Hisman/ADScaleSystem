#include "GeneralInfoData.h"

namespace clinical {
namespace {

QVariant optionalToVariant(const std::optional<int> &value)
{
    return value.has_value() ? QVariant(*value) : QVariant();
}

QVariant optionalToVariant(const std::optional<double> &value)
{
    return value.has_value() ? QVariant(*value) : QVariant();
}

QString dateToText(const QDate &date)
{
    return date.isValid() ? date.toString(Qt::ISODate) : QString();
}

std::optional<int> variantToInt(const QVariant &value)
{
    if (!value.isValid() || value.isNull())
        return std::nullopt;
    bool ok = false;
    const int number = value.toInt(&ok);
    return ok ? std::optional<int>(number) : std::nullopt;
}

std::optional<double> variantToDouble(const QVariant &value)
{
    if (!value.isValid() || value.isNull())
        return std::nullopt;
    bool ok = false;
    const double number = value.toDouble(&ok);
    return ok ? std::optional<double>(number) : std::nullopt;
}

QDate variantToDate(const QVariant &value)
{
    const QString text = value.toString();
    return text.isEmpty() ? QDate() : QDate::fromString(text, Qt::ISODate);
}

//! 文本字段：非空才写入 map，未填写表现为键不存在。
void insertText(QVariantMap *map, const char *code, const QString &text)
{
    const QString trimmed = text.trimmed();
    if (!trimmed.isEmpty())
        map->insert(QString::fromLatin1(code), trimmed);
}

void insertOptional(QVariantMap *map, const char *code, const std::optional<int> &value)
{
    if (value.has_value())
        map->insert(QString::fromLatin1(code), *value);
}

void insertOptional(QVariantMap *map, const char *code, const std::optional<double> &value)
{
    if (value.has_value())
        map->insert(QString::fromLatin1(code), *value);
}

void insertDate(QVariantMap *map, const char *code, const QDate &date)
{
    if (date.isValid())
        map->insert(QString::fromLatin1(code), date.toString(Qt::ISODate));
}

} // namespace

std::optional<int> GeneralInfoData::age() const
{
    return age(QDate::currentDate());
}

/*!
 * 年龄口径：按“月/日”判断当年生日是否已过，与患者管理模块 Patient::age() 一致。
 *
 * 2 月 29 日出生者在平年没有对应日期，按 3 月 1 日才满岁处理（2 月 28 日仍算未满）：
 * 同一患者 2 月 28 日在患者列表与一般资料里显示的年龄相同。
 * 注意这与 QDate::addYears() 的折算（平年 2 月 28 日满岁）差一天，跨模块统一按本口径。
 *
 * 旧实现直接构造 QDate(today.year(), 2, 29)，平年该日期无效，
 * 因 isValid() 为 false 而跳过减 1，导致 1 月 1 日至 2 月 28 日之间年龄偏大 1 岁。
 */
std::optional<int> GeneralInfoData::age(const QDate &today) const
{
    if (!birthDate.isValid() || !today.isValid())
        return std::nullopt;
    if (birthDate > today)
        return std::nullopt;

    int years = today.year() - birthDate.year();
    const bool birthdayPassed = today.month() > birthDate.month()
        || (today.month() == birthDate.month() && today.day() >= birthDate.day());
    if (!birthdayPassed)
        --years;
    return years;
}

void GeneralInfoData::dropHiddenConditionalAnswers()
{
    if (occupation != 5)
        occupationOther.clear();
    if (livingArrangement != std::optional<int>(2)) {
        coresidents.clear();
        coresidentsOther.clear();
    } else if (!coresidents.contains(5)) {
        coresidentsOther.clear();
    }
}

QVariantMap GeneralInfoData::toFieldMap() const
{
    QVariantMap map;

    insertText(&map, "GENERAL_NAME", name);
    insertText(&map, "GENERAL_ID_CARD", idCard);
    insertText(&map, "GENERAL_ADDRESS", address);
    insertText(&map, "GENERAL_RESEARCHER", researcher);
    insertDate(&map, "GENERAL_START_DATE", startDate);
    insertText(&map, "GENERAL_DIAGNOSIS", diagnosis);
    insertText(&map, "GENERAL_REMARK", remark);

    if (consentSigned) {
        map.insert(QStringLiteral("CONSENT_SIGNED"), 1);
        insertText(&map, "CONSENT_SUBJECT_SIGN", consentSubjectSign);
        insertDate(&map, "CONSENT_SUBJECT_DATE", consentSubjectDate);
        insertText(&map, "CONSENT_INVESTIGATOR_SIGN", consentInvestigatorSign);
        insertDate(&map, "CONSENT_INVESTIGATOR_DATE", consentInvestigatorDate);
    }

    insertOptional(&map, "GENERAL_A1_GENDER", gender);
    if (const std::optional<int> computedAge = age(); computedAge.has_value())
        map.insert(QStringLiteral("GENERAL_A2_AGE"), *computedAge);
    insertDate(&map, "GENERAL_A3_BIRTH_DATE", birthDate);
    insertOptional(&map, "GENERAL_A4_HEIGHT", heightCm);
    insertOptional(&map, "GENERAL_A5_WEIGHT", weightKg);
    insertOptional(&map, "GENERAL_A6_EDUCATION_YEARS", educationYears);
    insertOptional(&map, "GENERAL_A7_OCCUPATION", occupation);
    if (occupation == 5)
        insertText(&map, "GENERAL_A7_OTHER", occupationOther);
    insertOptional(&map, "GENERAL_A7_1_OCCUPATION_TYPE", occupationType);
    insertOptional(&map, "GENERAL_A8_MARITAL", maritalStatus);
    insertOptional(&map, "GENERAL_A9_1_LIVING", livingArrangement);

    if (!coresidents.isEmpty()) {
        QStringList codes;
        codes.reserve(coresidents.size());
        for (int code : coresidents)
            codes.append(QString::number(code));
        map.insert(QStringLiteral("GENERAL_A9_2_CORESIDENTS"), codes.join(QLatin1Char(',')));
    }
    insertText(&map, "GENERAL_A9_2_OTHER", coresidentsOther);
    insertOptional(&map, "GENERAL_A9_3_SIBLINGS", siblings);
    insertOptional(&map, "GENERAL_A9_4_FRIENDS", friends);
    insertOptional(&map, "GENERAL_A9_5_NEIGHBORS", neighbors);

    insertText(&map, "GENERAL_PHONE1", phone1);
    insertText(&map, "GENERAL_PHONE2", phone2);
    insertText(&map, "GENERAL_WECHAT", wechat);
    insertOptional(&map, "GENERAL_A10_CASE_SOURCE", caseSource);

    return map;
}

GeneralInfoData GeneralInfoData::fromFieldMap(const QVariantMap &fields)
{
    GeneralInfoData data;

    data.name = fields.value(QStringLiteral("GENERAL_NAME")).toString();
    data.idCard = fields.value(QStringLiteral("GENERAL_ID_CARD")).toString();
    data.address = fields.value(QStringLiteral("GENERAL_ADDRESS")).toString();
    data.researcher = fields.value(QStringLiteral("GENERAL_RESEARCHER")).toString();
    data.startDate = variantToDate(fields.value(QStringLiteral("GENERAL_START_DATE")));
    data.diagnosis = fields.value(QStringLiteral("GENERAL_DIAGNOSIS")).toString();
    data.remark = fields.value(QStringLiteral("GENERAL_REMARK")).toString();

    data.consentSigned = fields.value(QStringLiteral("CONSENT_SIGNED")).toInt() == 1;
    data.consentSubjectSign = fields.value(QStringLiteral("CONSENT_SUBJECT_SIGN")).toString();
    data.consentSubjectDate = variantToDate(fields.value(QStringLiteral("CONSENT_SUBJECT_DATE")));
    data.consentInvestigatorSign = fields.value(QStringLiteral("CONSENT_INVESTIGATOR_SIGN")).toString();
    data.consentInvestigatorDate = variantToDate(fields.value(QStringLiteral("CONSENT_INVESTIGATOR_DATE")));

    data.gender = variantToInt(fields.value(QStringLiteral("GENERAL_A1_GENDER")));
    data.birthDate = variantToDate(fields.value(QStringLiteral("GENERAL_A3_BIRTH_DATE")));
    data.heightCm = variantToDouble(fields.value(QStringLiteral("GENERAL_A4_HEIGHT")));
    data.weightKg = variantToDouble(fields.value(QStringLiteral("GENERAL_A5_WEIGHT")));
    data.educationYears = variantToInt(fields.value(QStringLiteral("GENERAL_A6_EDUCATION_YEARS")));
    data.occupation = variantToInt(fields.value(QStringLiteral("GENERAL_A7_OCCUPATION")));
    data.occupationOther = fields.value(QStringLiteral("GENERAL_A7_OTHER")).toString();
    data.occupationType = variantToInt(fields.value(QStringLiteral("GENERAL_A7_1_OCCUPATION_TYPE")));
    data.maritalStatus = variantToInt(fields.value(QStringLiteral("GENERAL_A8_MARITAL")));
    data.livingArrangement = variantToInt(fields.value(QStringLiteral("GENERAL_A9_1_LIVING")));

    const QString coresidents = fields.value(QStringLiteral("GENERAL_A9_2_CORESIDENTS")).toString();
    for (const QString &code : coresidents.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        bool ok = false;
        const int number = code.trimmed().toInt(&ok);
        if (ok)
            data.coresidents.append(number);
    }
    data.coresidentsOther = fields.value(QStringLiteral("GENERAL_A9_2_OTHER")).toString();
    data.siblings = variantToInt(fields.value(QStringLiteral("GENERAL_A9_3_SIBLINGS")));
    data.friends = variantToInt(fields.value(QStringLiteral("GENERAL_A9_4_FRIENDS")));
    data.neighbors = variantToInt(fields.value(QStringLiteral("GENERAL_A9_5_NEIGHBORS")));

    data.phone1 = fields.value(QStringLiteral("GENERAL_PHONE1")).toString();
    data.phone2 = fields.value(QStringLiteral("GENERAL_PHONE2")).toString();
    data.wechat = fields.value(QStringLiteral("GENERAL_WECHAT")).toString();
    data.caseSource = variantToInt(fields.value(QStringLiteral("GENERAL_A10_CASE_SOURCE")));

    return data;
}

} // namespace clinical
