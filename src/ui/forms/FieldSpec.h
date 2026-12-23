#ifndef FIELDSPEC_H
#define FIELDSPEC_H

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

struct FieldOption
{
    QString code;
    QString meaning;
    QString missingState;

    bool isMissing() const { return !missingState.isEmpty(); }
};

struct FieldSpec
{
    QString scaleCode;
    QString scaleTitle;
    QString fieldCode;
    QString label;
    QString sourcePage;
    QString sourceNo;
    bool core = false;
    QString purpose;
    QString valueType;
    QString unit;
    bool hasMinimum = false;
    bool hasMaximum = false;
    double minimum = 0.0;
    double maximum = 0.0;
    int decimals = -1;
    bool allowEmpty = false;
    QStringList exclusive;
    QVector<FieldOption> options;
    QString levels;

    bool hasOptions() const;
    bool isMultiValue() const;
    bool takesOptionCode() const;
    bool hasMissingOption() const;
    const FieldOption *option(const QString &code) const;
    QString missingStateOfOption(const QString &code) const;
    QString meaningOfOption(const QString &code) const;
    int indexOfOption(const QString &code) const;
    QStringList optionCodes() const;
    QString typeBadge() const;
};

class FieldDictionary
{
public:
    bool loadFromCsvData(const QByteArray &data, QString *error = nullptr);
    bool loadFromFile(const QString &path, QString *error = nullptr);

    bool isEmpty() const;
    int fieldCount() const;
    int scaleCount() const;
    QStringList scaleCodes() const;
    QString scaleTitle(const QString &scaleCode) const;
    QVector<FieldSpec> fieldsOf(const QString &scaleCode) const;
    QVector<FieldSpec> coreFields(const QString &scaleCode) const;
    const FieldSpec *field(const QString &scaleCode, const QString &fieldCode) const;

    static QStringList parseCsvLine(const QString &line);
    static QVector<QStringList> parseCsv(const QByteArray &data);

private:
    static QString key(const QString &scaleCode, const QString &fieldCode);

    QVector<FieldSpec> m_fields;
    QHash<QString, int> m_index;
    QStringList m_scaleOrder;
    QHash<QString, QString> m_titles;
};

#endif
