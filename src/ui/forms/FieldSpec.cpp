#include "FieldSpec.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QMap>

namespace {

QString cellAt(const QStringList &cells, int index)
{
    return index >= 0 && index < cells.size() ? cells.at(index) : QString();
}

int indexOfHeader(const QStringList &header, const QString &name)
{
    return header.indexOf(name);
}

bool toDouble(const QString &text, double *out)
{
    bool ok = false;
    const double value = text.trimmed().toDouble(&ok);
    if (ok && out)
        *out = value;

    return ok;
}

}

bool FieldSpec::hasOptions() const
{
    return !options.isEmpty();
}

bool FieldSpec::isMultiValue() const
{
    return valueType == QLatin1String("choices") || valueType == QLatin1String("texts");
}

bool FieldSpec::takesOptionCode() const
{
    return valueType == QLatin1String("choice") || valueType == QLatin1String("choices");
}

bool FieldSpec::hasMissingOption() const
{
    for (const FieldOption &item : options) {
        if (item.isMissing())
            return true;
    }

    return false;
}

const FieldOption *FieldSpec::option(const QString &code) const
{
    for (const FieldOption &item : options) {
        if (item.code == code)
            return &item;
    }

    return nullptr;
}

QString FieldSpec::missingStateOfOption(const QString &code) const
{
    const FieldOption *item = option(code);

    return item ? item->missingState : QString();
}

QString FieldSpec::meaningOfOption(const QString &code) const
{
    const FieldOption *item = option(code);

    return item ? item->meaning : QString();
}

int FieldSpec::indexOfOption(const QString &code) const
{
    for (int index = 0; index < options.size(); ++index) {
        if (options.at(index).code == code)
            return index;
    }

    return -1;
}

QStringList FieldSpec::optionCodes() const
{
    QStringList codes;
    for (const FieldOption &item : options)
        codes.append(item.code);

    return codes;
}

QString FieldSpec::typeBadge() const
{
    if (valueType == QLatin1String("choice"))
        return QStringLiteral("单选");
    if (valueType == QLatin1String("choices"))
        return QStringLiteral("多选");
    if (valueType == QLatin1String("number"))
        return QStringLiteral("数值");
    if (valueType == QLatin1String("text"))
        return QStringLiteral("文本");
    if (valueType == QLatin1String("texts"))
        return QStringLiteral("词语");
    if (valueType == QLatin1String("date"))
        return QStringLiteral("日期");
    if (valueType == QLatin1String("time"))
        return QStringLiteral("时间");
    if (valueType == QLatin1String("duration"))
        return QStringLiteral("时长");

    return valueType;
}

QVector<QStringList> FieldDictionary::parseCsv(const QByteArray &data)
{
    const QString text = QString::fromUtf8(data);
    QVector<QStringList> rows;
    QStringList row;
    QString cell;
    bool inQuotes = false;
    bool rowStarted = false;

    const auto flushRow = [&rows, &row, &cell]() {
        row.append(cell);
        cell.clear();

        bool empty = true;
        for (const QString &value : row) {
            if (!value.isEmpty()) {
                empty = false;
                break;
            }
        }

        if (!empty)
            rows.append(row);
        row.clear();
    };

    for (int index = 0; index < text.size(); ++index) {
        const QChar ch = text.at(index);
        if (inQuotes) {
            if (ch == QLatin1Char('"')) {
                if (index + 1 < text.size() && text.at(index + 1) == QLatin1Char('"')) {
                    cell.append(QLatin1Char('"'));
                    ++index;
                } else {
                    inQuotes = false;
                }
            } else {
                cell.append(ch);
            }
            continue;
        }

        if (ch == QLatin1Char('"')) {
            inQuotes = true;
            rowStarted = true;
        } else if (ch == QLatin1Char(',')) {
            row.append(cell);
            cell.clear();
            rowStarted = true;
        } else if (ch == QLatin1Char('\n')) {
            flushRow();
            rowStarted = false;
        } else if (ch == QLatin1Char('\r')) {
            continue;
        } else {
            cell.append(ch);
            rowStarted = true;
        }
    }

    if (rowStarted || !cell.isEmpty())
        flushRow();

    return rows;
}

QStringList FieldDictionary::parseCsvLine(const QString &line)
{
    const QVector<QStringList> rows = parseCsv(line.toUtf8());

    return rows.isEmpty() ? QStringList() : rows.first();
}

QString FieldDictionary::key(const QString &scaleCode, const QString &fieldCode)
{
    return scaleCode + QLatin1Char('\x1f') + fieldCode;
}

bool FieldDictionary::loadFromCsvData(const QByteArray &data, QString *error)
{
    m_fields.clear();
    m_index.clear();
    m_scaleOrder.clear();
    m_titles.clear();

    const QVector<QStringList> rows = parseCsv(data);
    if (rows.size() < 2) {
        if (error)
            *error = QStringLiteral("字典内容为空");
        return false;
    }

    const QStringList header = rows.first();
    const int scaleCodeAt = indexOfHeader(header, QStringLiteral("scale_code"));
    const int titleAt = indexOfHeader(header, QStringLiteral("title"));
    const int fieldCodeAt = indexOfHeader(header, QStringLiteral("field_code"));
    const int labelAt = indexOfHeader(header, QStringLiteral("label"));
    const int sourcePageAt = indexOfHeader(header, QStringLiteral("source_page"));
    const int sourceNoAt = indexOfHeader(header, QStringLiteral("source_no"));
    const int coreAt = indexOfHeader(header, QStringLiteral("core"));
    const int purposeAt = indexOfHeader(header, QStringLiteral("purpose"));
    const int valueTypeAt = indexOfHeader(header, QStringLiteral("value_type"));
    const int unitAt = indexOfHeader(header, QStringLiteral("unit"));
    const int minimumAt = indexOfHeader(header, QStringLiteral("minimum"));
    const int maximumAt = indexOfHeader(header, QStringLiteral("maximum"));
    const int decimalsAt = indexOfHeader(header, QStringLiteral("decimals"));
    const int allowEmptyAt = indexOfHeader(header, QStringLiteral("allow_empty"));
    const int exclusiveAt = indexOfHeader(header, QStringLiteral("exclusive"));
    const int optionsAt = indexOfHeader(header, QStringLiteral("options"));
    const int levelsAt = indexOfHeader(header, QStringLiteral("levels"));

    if (scaleCodeAt < 0 || fieldCodeAt < 0 || valueTypeAt < 0) {
        if (error)
            *error = QStringLiteral("字典表头缺少 scale_code / field_code / value_type");
        return false;
    }

    for (int index = 1; index < rows.size(); ++index) {
        const QStringList &cells = rows.at(index);
        const QString scaleCode = cellAt(cells, scaleCodeAt).trimmed();
        const QString fieldCode = cellAt(cells, fieldCodeAt).trimmed();
        if (scaleCode.isEmpty() || fieldCode.isEmpty())
            continue;

        FieldSpec spec;
        spec.scaleCode = scaleCode;
        spec.scaleTitle = cellAt(cells, titleAt).trimmed();
        spec.fieldCode = fieldCode;
        spec.label = cellAt(cells, labelAt).trimmed();
        spec.sourcePage = cellAt(cells, sourcePageAt).trimmed();
        spec.sourceNo = cellAt(cells, sourceNoAt).trimmed();
        spec.core = cellAt(cells, coreAt).trimmed() == QLatin1String("1");
        spec.purpose = cellAt(cells, purposeAt).trimmed();
        spec.valueType = cellAt(cells, valueTypeAt).trimmed();
        spec.unit = cellAt(cells, unitAt).trimmed();
        spec.levels = cellAt(cells, levelsAt).trimmed();

        spec.hasMinimum = toDouble(cellAt(cells, minimumAt), &spec.minimum);
        spec.hasMaximum = toDouble(cellAt(cells, maximumAt), &spec.maximum);

        bool decimalsOk = false;
        const int decimals = cellAt(cells, decimalsAt).trimmed().toInt(&decimalsOk);
        spec.decimals = decimalsOk ? decimals : -1;
        spec.allowEmpty = cellAt(cells, allowEmptyAt).trimmed() == QLatin1String("1");

        const QString exclusiveText = cellAt(cells, exclusiveAt).trimmed();
        if (!exclusiveText.isEmpty()) {
            const QJsonArray exclusive = QJsonDocument::fromJson(exclusiveText.toUtf8()).array();
            for (const QJsonValue &value : exclusive)
                spec.exclusive.append(value.toString());
        }

        const QString optionsText = cellAt(cells, optionsAt).trimmed();
        if (!optionsText.isEmpty()) {
            const QJsonArray options = QJsonDocument::fromJson(optionsText.toUtf8()).array();
            for (const QJsonValue &value : options) {
                const QJsonArray parts = value.toArray();
                FieldOption option;
                option.code = parts.at(0).toString();
                option.meaning = parts.at(1).toString();
                if (parts.size() > 2 && !parts.at(2).isNull())
                    option.missingState = parts.at(2).toString();
                spec.options.append(option);
            }
        }

        if (!m_titles.contains(scaleCode)) {
            m_titles.insert(scaleCode, spec.scaleTitle);
            m_scaleOrder.append(scaleCode);
        }

        m_index.insert(key(scaleCode, fieldCode), m_fields.size());
        m_fields.append(spec);
    }

    if (m_fields.isEmpty()) {
        if (error)
            *error = QStringLiteral("字典中没有任何字段");
        return false;
    }

    return true;
}

bool FieldDictionary::loadFromFile(const QString &path, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("无法打开字典文件：%1").arg(path);
        return false;
    }

    return loadFromCsvData(file.readAll(), error);
}

bool FieldDictionary::isEmpty() const
{
    return m_fields.isEmpty();
}

int FieldDictionary::fieldCount() const
{
    return m_fields.size();
}

int FieldDictionary::scaleCount() const
{
    return m_scaleOrder.size();
}

QStringList FieldDictionary::scaleCodes() const
{
    return m_scaleOrder;
}

QString FieldDictionary::scaleTitle(const QString &scaleCode) const
{
    return m_titles.value(scaleCode);
}

QVector<FieldSpec> FieldDictionary::fieldsOf(const QString &scaleCode) const
{
    QVector<FieldSpec> result;
    for (const FieldSpec &spec : m_fields) {
        if (spec.scaleCode == scaleCode)
            result.append(spec);
    }

    return result;
}

QVector<FieldSpec> FieldDictionary::coreFields(const QString &scaleCode) const
{
    QVector<FieldSpec> result;
    for (const FieldSpec &spec : m_fields) {
        if (spec.scaleCode == scaleCode && spec.core)
            result.append(spec);
    }

    return result;
}

const FieldSpec *FieldDictionary::field(const QString &scaleCode, const QString &fieldCode) const
{
    const int index = m_index.value(key(scaleCode, fieldCode), -1);

    return index < 0 ? nullptr : &m_fields.at(index);
}
