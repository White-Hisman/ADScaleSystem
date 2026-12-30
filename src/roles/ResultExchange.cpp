#include "ResultExchange.h"

#include "data/DbConnection.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QPair>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QVariant>

#include <algorithm>

namespace {

QString quoteOrNull(const QString &value, bool isNull)
{
    return isNull ? QStringLiteral("NULL") : ResultExchange::escapeSql(value);
}

QStringList splitStatements(const QString &script)
{
    QStringList statements;
    QString current;
    bool inSingleQuote = false;
    bool inLineComment = false;

    const int n = script.size();
    for (int i = 0; i < n; ++i) {
        const QChar ch = script.at(i);
        if (inLineComment) {
            if (ch == QLatin1Char('\n')) {
                inLineComment = false;
                current.append(ch);
            }
            continue;
        }
        if (!inSingleQuote && ch == QLatin1Char('-') && i + 1 < n
            && script.at(i + 1) == QLatin1Char('-')) {
            inLineComment = true;
            ++i;
            continue;
        }
        if (ch == QLatin1Char('\'')) {
            if (inSingleQuote && i + 1 < n && script.at(i + 1) == QLatin1Char('\'')) {
                current.append(QStringLiteral("''"));
                ++i;
                continue;
            }
            inSingleQuote = !inSingleQuote;
            current.append(ch);
            continue;
        }
        if (ch == QLatin1Char(';') && !inSingleQuote) {
            if (!current.trimmed().isEmpty()) {
                statements.append(current.trimmed());
            }
            current.clear();
            continue;
        }
        current.append(ch);
    }
    if (!current.trimmed().isEmpty()) {
        statements.append(current.trimmed());
    }
    return statements;
}

// 拆开 VALUES (...) 中的逗号分隔字面量，保留 "NULL" 语义。
QVector<QPair<QString, bool>> splitSqlValues(const QString &tuple)
{
    QVector<QPair<QString, bool>> values;
    QString current;
    bool inQuote = false;
    bool hasToken = false;

    const auto flush = [&]() {
        const QString trimmed = current.trimmed();
        if (!hasToken) {
            return;
        }
        if (trimmed.compare(QStringLiteral("NULL"), Qt::CaseInsensitive) == 0) {
            values.append({QString(), true});
        } else if (trimmed.size() >= 2 && trimmed.startsWith(QLatin1Char('\''))
                   && trimmed.endsWith(QLatin1Char('\''))) {
            QString inner = trimmed.mid(1, trimmed.size() - 2);
            inner.replace(QStringLiteral("''"), QStringLiteral("'"));
            values.append({inner, false});
        } else {
            values.append({trimmed, false});
        }
        current.clear();
        hasToken = false;
    };

    const int n = tuple.size();
    for (int i = 0; i < n; ++i) {
        const QChar ch = tuple.at(i);
        if (ch == QLatin1Char('\'')) {
            if (inQuote && i + 1 < n && tuple.at(i + 1) == QLatin1Char('\'')) {
                current.append(QStringLiteral("''"));
                ++i;
                continue;
            }
            inQuote = !inQuote;
            current.append(ch);
            hasToken = true;
            continue;
        }
        if (ch == QLatin1Char(',') && !inQuote) {
            flush();
            continue;
        }
        current.append(ch);
        hasToken = true;
    }
    flush();
    return values;
}

QStringList statementColumns(const QString &line)
{
    const int begin = line.indexOf(QLatin1Char('('));
    const int end = line.indexOf(QLatin1Char(')'), begin + 1);
    if (begin < 0 || end <= begin) {
        return {};
    }
    return line.mid(begin + 1, end - begin - 1)
        .split(QLatin1Char(','), Qt::SkipEmptyParts);
}

QString valuesPart(const QString &line)
{
    const int begin = line.indexOf(QLatin1String(" VALUES "), Qt::CaseInsensitive);
    if (begin < 0) {
        return QString();
    }
    const int open = line.indexOf(QLatin1Char('('), begin);
    const int close = line.lastIndexOf(QLatin1Char(')'));
    if (open < 0 || close <= open) {
        return QString();
    }
    return line.mid(open + 1, close - open - 1);
}

QString detailSignature(const QVector<ResultExchange::DetailRow> &rows)
{
    QVector<ResultExchange::DetailRow> sorted = rows;
    std::sort(sorted.begin(), sorted.end(),
              [](const ResultExchange::DetailRow &a, const ResultExchange::DetailRow &b) {
                  if (a.fieldCode != b.fieldCode) return a.fieldCode < b.fieldCode;
                  return a.occurrenceKey < b.occurrenceKey;
              });
    QStringList parts;
    parts.reserve(sorted.size());
    for (const auto &row : sorted) {
        parts.append(QStringList{row.fieldCode, row.occurrenceKey, row.purpose, row.valueType,
                                 row.valueNull ? QStringLiteral("<NULL>") : row.value,
                                 row.answerState, row.optionCode}
                         .join(QLatin1Char('\x1f')));
    }
    return parts.join(QLatin1Char('\x1e'));
}

QString loadVerifyScript()
{
    QFile resource(QStringLiteral(":/verify/verify-sqlite.sql"));
    if (resource.open(QIODevice::ReadOnly | QIODevice::Text)) {
        const QString sql = QString::fromUtf8(resource.readAll());
        resource.close();
        return sql;
    }
    // 未嵌入资源的开发/测试构建：从源码目录或 exe 旁边查找。
    const QStringList candidates{
        QDir(QCoreApplication::applicationDirPath()).filePath(
            QStringLiteral("../scripts/verify-sqlite.sql")),
        QDir(QCoreApplication::applicationDirPath()).filePath(
            QStringLiteral("../../scripts/verify-sqlite.sql")),
        QDir(QCoreApplication::applicationDirPath()).filePath(
            QStringLiteral("scripts/verify-sqlite.sql")),
        QDir::current().filePath(QStringLiteral("scripts/verify-sqlite.sql")),
    };
    for (const QString &path : candidates) {
        QFile file(path);
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            const QString sql = QString::fromUtf8(file.readAll());
            file.close();
            return sql;
        }
    }
    return QString();
}

} // namespace

ResultExchange::ResultExchange(const QString &dbPath)
    : m_dbPath(dbPath)
{
}

QString ResultExchange::escapeSql(const QString &text)
{
    QString escaped = text;
    escaped.replace(QLatin1Char('\''), QStringLiteral("''"));
    return QLatin1Char('\'') + escaped + QLatin1Char('\'');
}

QVector<ResultExchange::SheetRow> ResultExchange::listSheets(const QString &dbPath, QString *err)
{
    QVector<SheetRow> result;
    ads::DbConnection &db = ads::DbConnection::instance();
    if (!db.isOpen() && !db.open(dbPath)) {
        if (err) *err = db.lastError();
        return result;
    }

    QSqlQuery query(db.database());
    if (!query.exec(QStringLiteral(
            "SELECT s.hospital_id, s.response_id, s.patient_id, s.scale_code, "
            "       s.assessment_date, s.revision, COUNT(r.field_code) "
            "FROM scale_response s "
            "LEFT JOIN scale_result r USING (hospital_id, response_id) "
            "GROUP BY s.hospital_id, s.response_id, s.patient_id, s.scale_code, "
            "         s.assessment_date, s.revision "
            "ORDER BY s.hospital_id, s.response_id"))) {
        if (err) *err = query.lastError().text();
        return result;
    }
    while (query.next()) {
        SheetRow row;
        row.hospitalId = query.value(0).toString();
        row.responseId = query.value(1).toString();
        row.patientId = query.value(2).toString();
        row.scaleCode = query.value(3).toString();
        row.assessmentDate = query.value(4).toString();
        row.revision = query.value(5).toInt();
        row.detailCount = query.value(6).toInt();
        result.append(row);
    }
    return result;
}

QVector<ResultExchange::SheetRow> ResultExchange::listSheets(QString *err) const
{
    return listSheets(m_dbPath, err);
}

QVector<ResultExchange::DetailRow> ResultExchange::listDetails(const QString &hospitalId,
                                                               const QString &responseId,
                                                               QString *err)
{
    QVector<DetailRow> result;
    ads::DbConnection &db = ads::DbConnection::instance();
    if (!db.isOpen()) {
        if (err) *err = db.lastError();
        return result;
    }
    QSqlQuery query(db.database());
    query.prepare(QStringLiteral(
        "SELECT hospital_id, response_id, field_code, occurrence_key, purpose, value_type, "
        "       value, answer_state, option_code "
        "FROM scale_result WHERE hospital_id = ? AND response_id = ? "
        "ORDER BY field_code, occurrence_key"));
    query.addBindValue(hospitalId);
    query.addBindValue(responseId);
    if (!query.exec()) {
        if (err) *err = query.lastError().text();
        return result;
    }
    while (query.next()) {
        DetailRow d;
        d.hospitalId = query.value(0).toString();
        d.responseId = query.value(1).toString();
        d.fieldCode = query.value(2).toString();
        d.occurrenceKey = query.value(3).toString();
        d.purpose = query.value(4).toString();
        d.valueType = query.value(5).toString();
        d.valueNull = query.isNull(6);
        d.value = d.valueNull ? QString() : query.value(6).toString();
        d.answerState = query.value(7).toString();
        d.optionCode = query.isNull(8) ? QString() : query.value(8).toString();
        result.append(d);
    }
    return result;
}

QVector<ResultExchange::SummaryRow> ResultExchange::listSummary(const QString &dbPath, QString *err)
{
    QVector<SummaryRow> result;
    ads::DbConnection &db = ads::DbConnection::instance();
    if (!db.isOpen() && !db.open(dbPath)) {
        if (err) *err = db.lastError();
        return result;
    }
    QSqlQuery query(db.database());
    if (!query.exec(QStringLiteral(
            "SELECT s.hospital_id, s.scale_code, COUNT(DISTINCT s.response_id), "
            "       COUNT(r.field_code) "
            "FROM scale_response s "
            "LEFT JOIN scale_result r USING (hospital_id, response_id) "
            "GROUP BY s.hospital_id, s.scale_code "
            "ORDER BY s.hospital_id, s.scale_code"))) {
        if (err) *err = query.lastError().text();
        return result;
    }
    while (query.next()) {
        SummaryRow row;
        row.hospitalId = query.value(0).toString();
        row.scaleCode = query.value(1).toString();
        row.sheets = query.value(2).toInt();
        row.details = query.value(3).toInt();
        result.append(row);
    }
    return result;
}

bool ResultExchange::exportPackage(const QString &targetPath, const QStringList &selectedKeys,
                                   Stats *stats, QString *err) const
{
    ads::DbConnection &db = ads::DbConnection::instance();
    if (!db.isOpen() && !db.open(m_dbPath)) {
        if (err) *err = db.lastError();
        return false;
    }

    QVector<SheetRow> sheets = listSheets(m_dbPath, err);
    if (sheets.isEmpty() && err && !err->isEmpty()) {
        return false;
    }
    const QSet<QString> filter(selectedKeys.begin(), selectedKeys.end());
    if (!selectedKeys.isEmpty()) {
        QVector<SheetRow> kept;
        for (const SheetRow &row : sheets) {
            if (filter.contains(row.key())) {
                kept.append(row);
            }
        }
        sheets = kept;
    }

    QSqlQuery query(db.database());
    QStringList lines;
    lines.append(QStringLiteral("-- AD 量表统一结果数据库 v1.0.0 答卷交换包"));
    lines.append(QStringLiteral("-- 导出自：%1").arg(m_dbPath));
    lines.append(QStringLiteral("-- 导出时间：%1")
                     .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))));
    lines.append(QStringLiteral("-- 答卷数：%1；可直接用 sqlite3 导入空总库，或由管理端「导入并合并」按 revision 合并")
                     .arg(sheets.size()));
    lines.append(QStringLiteral("PRAGMA foreign_keys = ON;"));
    lines.append(QStringLiteral("BEGIN;"));

    int totalDetails = 0;
    for (const SheetRow &sheet : sheets) {
        lines.append(QStringLiteral(
            "DELETE FROM scale_response WHERE hospital_id = %1 AND response_id = %2;")
            .arg(escapeSql(sheet.hospitalId), escapeSql(sheet.responseId)));
        lines.append(QStringLiteral(
            "INSERT INTO scale_response (hospital_id, response_id, patient_id, scale_code, "
            "assessment_date, revision) VALUES (%1, %2, %3, %4, %5, %6);")
            .arg(escapeSql(sheet.hospitalId), escapeSql(sheet.responseId),
                 escapeSql(sheet.patientId), escapeSql(sheet.scaleCode),
                 escapeSql(sheet.assessmentDate), QString::number(sheet.revision)));

        query.prepare(QStringLiteral(
            "SELECT hospital_id, response_id, field_code, occurrence_key, purpose, "
            "       value_type, value, answer_state, option_code "
            "FROM scale_result WHERE hospital_id = ? AND response_id = ? "
            "ORDER BY field_code, occurrence_key"));
        query.addBindValue(sheet.hospitalId);
        query.addBindValue(sheet.responseId);
        if (!query.exec()) {
            if (err) *err = query.lastError().text();
            return false;
        }
        while (query.next()) {
            const bool valueNull = query.isNull(6);
            const QString value = valueNull ? QString() : query.value(6).toString();
            const bool optionNull = query.isNull(8);
            const QString optionCode = optionNull ? QString() : query.value(8).toString();
            lines.append(QStringLiteral(
                "INSERT INTO scale_result (hospital_id, response_id, field_code, occurrence_key, "
                "purpose, value_type, value, answer_state, option_code) "
                "VALUES (%1, %2, %3, %4, %5, %6, %7, %8, %9);")
                .arg(escapeSql(query.value(0).toString()), escapeSql(query.value(1).toString()),
                     escapeSql(query.value(2).toString()), escapeSql(query.value(3).toString()),
                     escapeSql(query.value(4).toString()), escapeSql(query.value(5).toString()),
                     quoteOrNull(value, valueNull), escapeSql(query.value(7).toString()),
                     quoteOrNull(optionCode, optionNull)));
            ++totalDetails;
        }
    }
    lines.append(QStringLiteral("COMMIT;"));

    QFile file(targetPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        if (err) *err = QStringLiteral("无法写入导出文件：%1").arg(file.errorString());
        return false;
    }
    file.write((lines.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8());
    file.close();

    if (stats) {
        stats->exportedSheets = sheets.size();
        stats->exportedDetails = totalDetails;
    }
    return true;
}

bool ResultExchange::parsePackage(const QString &content, QVector<PackageSheet> *out, QString *err)
{
    if (!out) {
        return false;
    }
    out->clear();
    QHash<QString, int> indexByKey;

    const QStringList lines = content.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &rawLine : lines) {
        const QString line = rawLine.trimmed();
        const bool isSheet = line.startsWith(QStringLiteral("INSERT INTO scale_response "),
                                             Qt::CaseInsensitive);
        const bool isDetail = line.startsWith(QStringLiteral("INSERT INTO scale_result "),
                                              Qt::CaseInsensitive);
        if (!isSheet && !isDetail) {
            continue;
        }
        const QStringList columns = statementColumns(line);
        const auto values = splitSqlValues(valuesPart(line));
        if (columns.size() != values.size()) {
            if (err) *err = QStringLiteral("交换包格式错误：列数与值数不一致。\n%1").arg(line.left(160));
            return false;
        }
        QHash<QString, QString> row;
        for (int i = 0; i < columns.size(); ++i) {
            row.insert(columns.at(i).trimmed().toLower(), values.at(i).first);
        }

        if (isSheet) {
            PackageSheet pkg;
            pkg.sheet.hospitalId = row.value(QStringLiteral("hospital_id"));
            pkg.sheet.responseId = row.value(QStringLiteral("response_id"));
            pkg.sheet.patientId = row.value(QStringLiteral("patient_id"));
            pkg.sheet.scaleCode = row.value(QStringLiteral("scale_code"));
            pkg.sheet.assessmentDate = row.value(QStringLiteral("assessment_date"));
            pkg.sheet.revision = row.value(QStringLiteral("revision")).toInt();
            if (pkg.sheet.hospitalId.isEmpty() || pkg.sheet.responseId.isEmpty()
                || pkg.sheet.revision <= 0) {
                if (err) *err = QStringLiteral("交换包中存在缺少主键或修订号的答卷。");
                return false;
            }
            const QString key = pkg.sheet.key();
            if (indexByKey.contains(key)) {
                out->removeAt(indexByKey.value(key));
                indexByKey.clear();
                for (int i = 0; i < out->size(); ++i) {
                    indexByKey.insert(out->at(i).sheet.key(), i);
                }
            }
            indexByKey.insert(key, out->size());
            out->append(pkg);
        } else {
            DetailRow detail;
            detail.hospitalId = row.value(QStringLiteral("hospital_id"));
            detail.responseId = row.value(QStringLiteral("response_id"));
            detail.fieldCode = row.value(QStringLiteral("field_code"));
            detail.occurrenceKey = row.value(QStringLiteral("occurrence_key"));
            detail.purpose = row.value(QStringLiteral("purpose"));
            detail.valueType = row.value(QStringLiteral("value_type"));
            detail.valueNull = row.value(QStringLiteral("value")).isEmpty();
            detail.value = row.value(QStringLiteral("value"));
            detail.answerState = row.value(QStringLiteral("answer_state"));
            detail.optionCode = row.value(QStringLiteral("option_code"));

            const QString key = detail.hospitalId + QLatin1Char('|') + detail.responseId;
            if (!indexByKey.contains(key)) {
                if (err) *err = QStringLiteral("交换包中的明细引用了不存在的答卷：%1").arg(key);
                return false;
            }
            out->operator[](indexByKey.value(key)).details.append(detail);
        }
    }
    if (out->isEmpty()) {
        if (err) *err = QStringLiteral("交换包中没有找到 v1.0.0 答卷 INSERT 语句。");
        return false;
    }
    return true;
}

bool ResultExchange::importPackage(const QString &packagePath, Stats *stats, QString *err) const
{
    QFile file(packagePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (err) *err = QStringLiteral("无法读取交换包：%1").arg(file.errorString());
        return false;
    }
    const QString content = QString::fromUtf8(file.readAll());
    file.close();

    QVector<PackageSheet> packages;
    if (!parsePackage(content, &packages, err)) {
        return false;
    }

    ads::DbConnection &db = ads::DbConnection::instance();
    if (!db.isOpen() && !db.open(m_dbPath)) {
        if (err) *err = db.lastError();
        return false;
    }
    QSqlDatabase conn = db.database();
    if (!conn.transaction()) {
        if (err) *err = conn.lastError().text();
        return false;
    }

    QSqlQuery query(conn);
    auto insertSheet = [&](const PackageSheet &pkg, QString *fail) -> bool {
        query.prepare(QStringLiteral(
            "INSERT INTO scale_response (hospital_id, response_id, patient_id, scale_code, "
            "assessment_date, revision) VALUES (?, ?, ?, ?, ?, ?)"));
        query.addBindValue(pkg.sheet.hospitalId);
        query.addBindValue(pkg.sheet.responseId);
        query.addBindValue(pkg.sheet.patientId);
        query.addBindValue(pkg.sheet.scaleCode);
        query.addBindValue(pkg.sheet.assessmentDate);
        query.addBindValue(pkg.sheet.revision);
        if (!query.exec()) {
            if (fail) *fail = query.lastError().text();
            return false;
        }
        query.prepare(QStringLiteral(
            "INSERT INTO scale_result (hospital_id, response_id, field_code, occurrence_key, "
            "purpose, value_type, value, answer_state, option_code) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)"));
        for (const DetailRow &d : pkg.details) {
            query.addBindValue(d.hospitalId);
            query.addBindValue(d.responseId);
            query.addBindValue(d.fieldCode);
            query.addBindValue(d.occurrenceKey);
            query.addBindValue(d.purpose);
            query.addBindValue(d.valueType);
            query.addBindValue(d.valueNull ? QVariant() : QVariant(d.value));
            query.addBindValue(d.answerState);
            query.addBindValue(d.optionCode.isEmpty() ? QVariant() : QVariant(d.optionCode));
            if (!query.exec()) {
                if (fail) *fail = query.lastError().text();
                return false;
            }
        }
        return true;
    };

    QString fail;
    for (const PackageSheet &pkg : packages) {
        query.prepare(QStringLiteral(
            "SELECT revision FROM scale_response WHERE hospital_id = ? AND response_id = ?"));
        query.addBindValue(pkg.sheet.hospitalId);
        query.addBindValue(pkg.sheet.responseId);
        if (!query.exec()) {
            fail = query.lastError().text();
            break;
        }
        if (!query.next()) {
            if (!insertSheet(pkg, &fail)) {
                break;
            }
            if (stats) ++stats->addedSheets;
            continue;
        }

        const int localRevision = query.value(0).toInt();
        const QString key = pkg.sheet.key();
        if (pkg.sheet.revision > localRevision) {
            // 更正生效：按完整主键删旧主表，外键级联清理旧明细，再写新修订。
            query.prepare(QStringLiteral(
                "DELETE FROM scale_response WHERE hospital_id = ? AND response_id = ?"));
            query.addBindValue(pkg.sheet.hospitalId);
            query.addBindValue(pkg.sheet.responseId);
            if (!query.exec()) {
                fail = query.lastError().text();
                break;
            }
            if (!insertSheet(pkg, &fail)) {
                break;
            }
            if (stats) ++stats->updatedSheets;
        } else if (pkg.sheet.revision < localRevision) {
            if (stats) {
                ++stats->unchangedSheets;
                stats->notes.append(QStringLiteral("跳过较旧版本：%1（导入 r%2 < 本地 r%3）")
                                        .arg(key).arg(pkg.sheet.revision).arg(localRevision));
            }
        } else {
            // 同修订号：内容相同视为幂等重复导入，内容不同则报冲突且保留本地。
            query.prepare(QStringLiteral(
                "SELECT field_code, occurrence_key, purpose, value_type, value, answer_state, "
                "       option_code FROM scale_result WHERE hospital_id = ? AND response_id = ?"));
            query.addBindValue(pkg.sheet.hospitalId);
            query.addBindValue(pkg.sheet.responseId);
            if (!query.exec()) {
                fail = query.lastError().text();
                break;
            }
            QVector<DetailRow> localDetails;
            while (query.next()) {
                DetailRow d;
                d.hospitalId = pkg.sheet.hospitalId;
                d.responseId = pkg.sheet.responseId;
                d.fieldCode = query.value(0).toString();
                d.occurrenceKey = query.value(1).toString();
                d.purpose = query.value(2).toString();
                d.valueType = query.value(3).toString();
                d.valueNull = query.isNull(4);
                d.value = d.valueNull ? QString() : query.value(4).toString();
                d.answerState = query.value(5).toString();
                d.optionCode = query.isNull(6) ? QString() : query.value(6).toString();
                localDetails.append(d);
            }
            if (detailSignature(localDetails) == detailSignature(pkg.details)) {
                if (stats) ++stats->unchangedSheets;
            } else {
                if (stats) {
                    ++stats->conflictSheets;
                    stats->notes.append(QStringLiteral("冲突（保留本地）：%1，修订号同为 r%2 但明细不同")
                                            .arg(key).arg(localRevision));
                }
            }
        }
    }

    if (!fail.isEmpty()) {
        conn.rollback();
        if (err) *err = QStringLiteral("合并失败，已回滚：%1").arg(fail);
        return false;
    }
    if (!conn.commit()) {
        if (err) *err = QStringLiteral("合并提交失败：%1").arg(conn.lastError().text());
        return false;
    }
    return true;
}

bool ResultExchange::verify(Stats *stats, QString *report, QString *err) const
{
    const QString script = loadVerifyScript();
    if (script.isEmpty()) {
        if (err) *err = QStringLiteral("找不到 v1.0.0 验收脚本 verify-sqlite.sql。");
        return false;
    }

    // 发布包要求：在独立连接中执行验收，执行完关闭连接（临时表随连接销毁）。
    static int verifySeq = 0;
    const QString connectionName =
        QStringLiteral("adscale_v1_verify_%1").arg(++verifySeq);
    bool ok = false;
    QString fail;
    QStringList issueLines;
    {
        QSqlDatabase conn = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        conn.setDatabaseName(m_dbPath);
        if (!conn.open()) {
            fail = conn.lastError().text();
        } else {
            QSqlQuery query(conn);
            if (!query.exec(QStringLiteral("PRAGMA foreign_keys = ON"))) {
                fail = query.lastError().text();
            } else {
                ok = true;
                for (const QString &stmt : splitStatements(script)) {
                    if (!query.exec(stmt)) {
                        ok = false;
                        fail = QStringLiteral("验收脚本执行失败：%1\nSQL：%2")
                                   .arg(query.lastError().text(), stmt.left(160));
                        break;
                    }
                    const QSqlRecord record = query.record();
                    if (record.count() == 0) {
                        continue;
                    }
                    while (query.next()) {
                        QStringList cells;
                        for (int c = 0; c < record.count(); ++c) {
                            cells.append(query.value(c).toString());
                        }
                        issueLines.append(cells.join(QStringLiteral(" | ")));
                    }
                }
            }
            conn.close();
        }
    }
    QSqlDatabase::removeDatabase(connectionName);
    if (!ok) {
        if (err) *err = fail;
        return false;
    }
    if (stats) stats->verifyIssues = issueLines.size();
    if (report) {
        if (issueLines.isEmpty()) {
            *report = QStringLiteral("验收通过：v1.0.0 verify-sqlite.sql 共 0 条问题行。");
        } else {
            *report = QStringLiteral("验收发现 %1 条问题行（前 50 条）：\n%2")
                          .arg(issueLines.size())
                          .arg(QStringList(issueLines.mid(0, 50)).join(QLatin1Char('\n')));
        }
    }
    return true;
}
