#include "Patient.h"

int Patient::age() const
{
    if (!birth.isValid())
        return 0;

    const QDate today = QDate::currentDate();
    int value = today.year() - birth.year();
    if (today.month() < birth.month()
        || (today.month() == birth.month() && today.day() < birth.day()))
        --value;

    return value < 0 ? 0 : value;
}

double Patient::completion() const
{
    if (scaleTotal <= 0)
        return 0.0;

    return static_cast<double>(scaleDone) / static_cast<double>(scaleTotal);
}

QString Patient::maskedName() const
{
    if (name.isEmpty())
        return QString();

    return name.left(1) + QString(name.size() - 1, QChar('*'));
}

QString Patient::maskedIdCard() const
{
    if (idCard.isEmpty())
        return QString();

    if (idCard.size() < 8)
        return QString("***");

    return idCard.left(3) + QString(idCard.size() - 7, QChar('*')) + idCard.right(4);
}

QString Patient::maskedPhone() const
{
    if (phone.isEmpty())
        return QString();

    if (phone.size() < 8)
        return phone;

    return phone.left(3) + QString(phone.size() - 7, QChar('*')) + phone.right(4);
}
