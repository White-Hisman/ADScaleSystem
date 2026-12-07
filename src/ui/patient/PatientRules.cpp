#include "PatientRules.h"

#include <QRegularExpression>

namespace PatientRules {

bool isMobile(const QString &value)
{
    static const QRegularExpression pattern(QStringLiteral("^1[3-9]\\d{9}$"));
    return pattern.match(value).hasMatch();
}

bool isLandline(const QString &value)
{
    static const QRegularExpression pattern(QStringLiteral("^0\\d{2,3}-?\\d{7,8}$"));
    return pattern.match(value).hasMatch();
}

bool isIdCard(const QString &value)
{
    static const QRegularExpression pattern(QStringLiteral("^\\d{17}[\\dXx]$"));
    return pattern.match(value).hasMatch();
}

QString nameError(const QString &name)
{
    if (name.isEmpty())
        return QStringLiteral("请输入患者姓名");
    if (name.size() < 2 || name.size() > 20)
        return QStringLiteral("姓名长度应为 2-20 个字符");
    if (name.contains(QRegularExpression(QStringLiteral("\\d"))))
        return QStringLiteral("姓名不能包含数字");

    return QString();
}

QString genderError(int genderIndex)
{
    if (genderIndex <= 0)
        return QStringLiteral("请选择性别");

    return QString();
}

QString birthError(const QDate &birth, const QDate &today)
{
    if (!birth.isValid())
        return QStringLiteral("请选择出生日期");
    if (birth > today)
        return QStringLiteral("出生日期不能晚于今天");
    if (birth.daysTo(today) > 365 * 121)
        return QStringLiteral("出生日期异常，年龄超过 120 岁");

    return QString();
}

QString idCardError(const QString &idCard)
{
    if (idCard.isEmpty())
        return QString();
    if (!isIdCard(idCard))
        return QStringLiteral("身份证号应为 18 位，末位可为 X");

    return QString();
}

QString phoneError(const QString &phone)
{
    if (phone.isEmpty())
        return QStringLiteral("请输入联系电话");
    if (!isMobile(phone) && !isLandline(phone))
        return QStringLiteral("手机应为 11 位，座机格式如 0532-88886666");

    return QString();
}

QString contactRelationError(const QString &contactName, int relationIndex)
{
    if (!contactName.isEmpty() && relationIndex <= 0)
        return QStringLiteral("已填写联系人，请选择与患者关系");

    return QString();
}

QString contactNameError(const QString &contactName, const QString &contactPhone)
{
    if (contactName.isEmpty() && !contactPhone.isEmpty())
        return QStringLiteral("请先填写联系人姓名");

    return QString();
}

QString contactPhoneError(const QString &contactName, const QString &contactPhone)
{
    if (contactName.isEmpty())
        return QString();
    if (contactPhone.isEmpty())
        return QStringLiteral("已填写联系人，请补充联系电话");
    if (!isMobile(contactPhone) && !isLandline(contactPhone))
        return QStringLiteral("联系人电话格式不正确");

    return QString();
}

QString createdError(const QDate &createdAt, const QDate &today)
{
    if (!createdAt.isValid() || createdAt > today)
        return QStringLiteral("建档日期不能晚于今天");

    return QString();
}

}
