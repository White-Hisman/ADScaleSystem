#ifndef PATIENTRULES_H
#define PATIENTRULES_H

#include <QDate>
#include <QString>

namespace PatientRules {

bool isMobile(const QString &value);
bool isLandline(const QString &value);
bool isIdCard(const QString &value);

QString nameError(const QString &name);
QString genderError(int genderIndex);
QString birthError(const QDate &birth, const QDate &today);
QString idCardError(const QString &idCard);
QString phoneError(const QString &phone);
QString contactRelationError(const QString &contactName, int relationIndex);
QString contactNameError(const QString &contactName, const QString &contactPhone);
QString contactPhoneError(const QString &contactName, const QString &contactPhone);
QString createdError(const QDate &createdAt, const QDate &today);

}

#endif
