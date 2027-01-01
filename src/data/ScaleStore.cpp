#include "data/ScaleStore.h"
#include "data/DbConnection.h"

#include <QDateTime>
#include <QFile>
#include <QHash>
#include <QJsonDocument>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QVariant>

namespace ads {

namespace {

// 把脚本切成单条语句（跳过 -- 注释，忽略字符串字面量里的分号）。
// 与 DbConnection 的切分规则保持一致；发布包脚本只含普通 CREATE/INDEX/PRAGMA/BEGIN/COMMIT。
QStringList splitStatements(const QString &script)
{
    QStringList statements;
    QString current;

    bool inSingleQuote = false;
    bool inDoubleQuote = false;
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

        if (!inSingleQuote && !inDoubleQuote && ch == QLatin1Char('-')
            && i + 1 < n && script.at(i + 1) == QLatin1Char('-')) {
            inLineComment = true;
            ++i;
            continue;
        }

        if (ch == QLatin1Char('\'') && !inDoubleQuote) {
            inSingleQuote = !inSingleQuote;
        } else if (ch == QLatin1Char('"') && !inSingleQuote) {
            inDoubleQuote = !inDoubleQuote;
        }

        if (ch == QLatin1Char(';') && !inSingleQuote && !inDoubleQuote) {
            const QString stmt = current.trimmed();
            if (!stmt.isEmpty()) {
                statements.append(stmt);
            }
            current.clear();
            continue;
        }
        current.append(ch);
    }

    const QString tail = current.trimmed();
    if (!tail.isEmpty()) {
        statements.append(tail);
    }
    return statements;
}

bool tableExists(QSqlDatabase &db, const QString &table)
{
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND name=?"));
    q.addBindValue(table);
    if (!q.exec() || !q.next()) {
        return false;
    }
    return q.value(0).toInt() > 0;
}

qint64 nowMs()
{
    return QDateTime::currentMSecsSinceEpoch();
}

// 明细行的规范化键值，用于"相同内容重试"比对：
// 键 = 字段路径 + 实例序号；值 = 用途/类型/JSON/状态/选项码规范化后的拼接。
QString resultTuple(const ScaleResultRecord &r)
{
    // JSON 先解析再序列化，消除空格、键序等无意义差异；解析失败则按原文比较。
    QString normalizedJson = r.valueJson;
    if (!r.valueJson.isEmpty()) {
        const QJsonDocument doc = QJsonDocument::fromJson(r.valueJson.toUtf8());
        if (!doc.isNull()) {
            normalizedJson = QString::fromUtf8(doc.toJson(QJsonDocument::Compact));
        }
    }
    return QStringList{r.purpose, r.valueType, normalizedJson, r.answerState, r.optionCode}.join(QStringLiteral("|"));
}

QString resultKey(const ScaleResultRecord &r)
{
    return r.fieldCode + QLatin1Char('\n') + r.occurrenceKey;
}

bool sameResults(const QVector<ScaleResultRecord> &a, const QVector<ScaleResultRecord> &b)
{
    if (a.size() != b.size()) {
        return false;
    }
    QHash<QString, QString> mapA;
    for (const ScaleResultRecord &r : a) {
        mapA.insert(resultKey(r), resultTuple(r));
    }
    for (const ScaleResultRecord &r : b) {
        const auto it = mapA.constFind(resultKey(r));
        if (it == mapA.constEnd() || it.value() != resultTuple(r)) {
            return false;
        }
    }
    return true;
}

// 绑定一条明细（统一结果表 / 草稿表共用）。
void bindResultRow(QSqlQuery &q, const ScaleResultRecord &r, const QString &valueColumn)
{
    q.bindValue(QStringLiteral(":hospital_id"), r.hospitalId);
    q.bindValue(QStringLiteral(":response_id"), r.responseId);
    q.bindValue(QStringLiteral(":field_code"), r.fieldCode);
    q.bindValue(QStringLiteral(":occurrence_key"), r.occurrenceKey);
    q.bindValue(QStringLiteral(":purpose"), r.purpose);
    q.bindValue(QStringLiteral(":value_type"), r.valueType);
    q.bindValue(QStringLiteral(":answer_state"), r.answerState);
    q.bindValue(QStringLiteral(":option_code"),
                r.optionCode.isEmpty() ? QVariant(QVariant::String) : QVariant(r.optionCode));
    if (valueColumn == QLatin1String("value")) {
        q.bindValue(QStringLiteral(":value"),
                    r.valueJson.isEmpty() ? QVariant(QVariant::String) : QVariant(r.valueJson));
    } else {
        q.bindValue(QStringLiteral(":value_json"),
                    r.valueJson.isEmpty() ? QVariant(QVariant::String) : QVariant(r.valueJson));
    }
}

} // namespace

// -----------------------------------------------------------------------------
// 统一结果表安装
// -----------------------------------------------------------------------------
bool ScaleStore::installUnifiedSchema(QString *err)
{
    QSqlDatabase db = DbConnection::instance().database();
    if (!db.isOpen()) {
        if (err) {
            *err = QStringLiteral("数据库未打开，无法安装统一结果表。");
        }
        return false;
    }

    // 一次性安装的幂等保护：两张表都在就直接返回，不重复执行发布包脚本。
    if (tableExists(db, QStringLiteral("scale_response"))
        && tableExists(db, QStringLiteral("scale_result"))) {
        return true;
    }

    QFile file(QStringLiteral(":/db/scale_schema.sql"));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (err) {
            *err = QStringLiteral("无法打开统一结果表脚本：%1").arg(file.errorString());
        }
        return false;
    }
    const QString script = QString::fromUtf8(file.readAll());
    file.close();

    const QStringList rawStatements = splitStatements(script);
    // 发布包脚本自带 BEGIN/COMMIT；安装层自己管理事务，这里跳过这两条，
    // 避免 "cannot start a transaction within a transaction"。
    QStringList statements;
    for (const QString &stmt : rawStatements) {
        const QString trimmed = stmt.trimmed().toLower();
        if (trimmed == QLatin1String("begin") || trimmed == QLatin1String("commit")) {
            continue;
        }
        statements.append(stmt);
    }
    if (statements.isEmpty()) {
        if (err) {
            *err = QStringLiteral("统一结果表脚本未解析出可执行语句。");
        }
        return false;
    }

    if (!db.transaction()) {
        if (err) {
            *err = QStringLiteral("建表事务开启失败：%1").arg(db.lastError().text());
        }
        return false;
    }

    QSqlQuery query(db);
    int index = 0;
    for (const QString &stmt : statements) {
        ++index;
        if (!query.exec(stmt)) {
            if (err) {
                *err = QStringLiteral("统一结果表脚本第 %1 条语句失败：%2\nSQL：%3")
                           .arg(index).arg(query.lastError().text(), stmt.left(160));
            }
            db.rollback();
            return false;
        }
    }

    if (!db.commit()) {
        if (err) {
            *err = QStringLiteral("建表事务提交失败：%1").arg(db.lastError().text());
        }
        db.rollback();
        return false;
    }
    return true;
}

// -----------------------------------------------------------------------------
// 草稿
// -----------------------------------------------------------------------------
bool ScaleStore::saveDraft(const ScaleSessionRecord &session,
                           const QVector<ScaleResultRecord> &results,
                           QString *err, const BeforeCommit &beforeCommit)
{
    QSqlDatabase db = DbConnection::instance().database();
    if (!db.isOpen()) {
        if (err) { *err = QStringLiteral("数据库未打开，无法保存草稿。"); }
        return false;
    }

    if (!db.transaction()) {
        if (err) { *err = QStringLiteral("草稿事务开启失败：%1").arg(db.lastError().text()); }
        return false;
    }

    const qint64 now = nowMs();
    QSqlQuery q(db);

    // 会话记录：草稿状态；首次写入补创建时间，更新时只刷新更新时间。
    q.prepare(QStringLiteral(
        "INSERT INTO t_scale_session"
        " (hospital_id, response_id, patient_id, scale_code, assessment_date, scale_version,"
        "  submitter_id, evaluator_id, state, elapsed_ms, created_at_ms, updated_at_ms, notes, revision)"
        " VALUES (:hospital_id, :response_id, :patient_id, :scale_code, :assessment_date, :scale_version,"
        "  :submitter_id, :evaluator_id, 'draft', :elapsed_ms, :created_at_ms, :updated_at_ms, :notes, :revision)"
        " ON CONFLICT(hospital_id, response_id) DO UPDATE SET"
        "  patient_id=:patient_id, scale_code=:scale_code, assessment_date=:assessment_date,"
        "  scale_version=:scale_version,"
        "  submitter_id=:submitter_id, evaluator_id=:evaluator_id, elapsed_ms=:elapsed_ms,"
        "  notes=:notes, updated_at_ms=:updated_at_ms, state='draft'"));
    q.bindValue(QStringLiteral(":hospital_id"), session.hospitalId);
    q.bindValue(QStringLiteral(":response_id"), session.responseId);
    q.bindValue(QStringLiteral(":patient_id"), session.patientId);
    q.bindValue(QStringLiteral(":scale_code"), session.scaleCode);
    q.bindValue(QStringLiteral(":assessment_date"), session.assessmentDate);
    q.bindValue(QStringLiteral(":scale_version"), session.scaleVersion);
    q.bindValue(QStringLiteral(":submitter_id"), session.submitterId);
    q.bindValue(QStringLiteral(":evaluator_id"), session.evaluatorId);
    q.bindValue(QStringLiteral(":elapsed_ms"), session.elapsedMs);
    q.bindValue(QStringLiteral(":created_at_ms"), now);
    q.bindValue(QStringLiteral(":updated_at_ms"), now);
    q.bindValue(QStringLiteral(":notes"), session.notes);
    q.bindValue(QStringLiteral(":revision"), session.revision);
    if (!q.exec()) {
        if (err) { *err = QStringLiteral("写入草稿会话失败：%1").arg(q.lastError().text()); }
        db.rollback();
        return false;
    }

    // 草稿明细整体替换。
    q.prepare(QStringLiteral(
        "DELETE FROM t_scale_draft_result WHERE hospital_id=:h AND response_id=:r"));
    q.bindValue(QStringLiteral(":h"), session.hospitalId);
    q.bindValue(QStringLiteral(":r"), session.responseId);
    if (!q.exec()) {
        if (err) { *err = QStringLiteral("清理旧草稿明细失败：%1").arg(q.lastError().text()); }
        db.rollback();
        return false;
    }

    q.prepare(QStringLiteral(
        "INSERT INTO t_scale_draft_result"
        " (hospital_id, response_id, field_code, occurrence_key, purpose, value_type,"
        "  value_json, answer_state, option_code)"
        " VALUES (:hospital_id, :response_id, :field_code, :occurrence_key, :purpose,"
        "  :value_type, :value_json, :answer_state, :option_code)"));
    for (ScaleResultRecord r : results) {
        r.hospitalId = session.hospitalId;
        r.responseId = session.responseId;
        bindResultRow(q, r, QStringLiteral("value_json"));
        if (!q.exec()) {
            if (err) { *err = QStringLiteral("写入草稿明细失败（%1）：%2")
                          .arg(r.fieldCode, q.lastError().text()); }
            db.rollback();
            return false;
        }
    }

    if (beforeCommit && !beforeCommit()) {
        db.rollback();
        return false;
    }
    if (!db.commit()) {
        if (err) { *err = QStringLiteral("草稿提交失败：%1").arg(db.lastError().text()); }
        db.rollback();
        return false;
    }
    return true;
}

ScaleSessionRecord ScaleStore::loadSession(const QString &hospitalId,
                                           const QString &responseId) const
{
    ScaleSessionRecord out;
    QSqlDatabase db = DbConnection::instance().database();
    if (!db.isOpen()) {
        return out;
    }
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT patient_id, scale_code, assessment_date, scale_version, submitter_id,"
        "       evaluator_id, state, elapsed_ms, created_at_ms, updated_at_ms, notes, revision"
        " FROM t_scale_session WHERE hospital_id=:h AND response_id=:r"));
    q.bindValue(QStringLiteral(":h"), hospitalId);
    q.bindValue(QStringLiteral(":r"), responseId);
    if (!q.exec() || !q.next()) {
        return out;
    }
    out.hospitalId = hospitalId;
    out.responseId = responseId;
    out.patientId = q.value(0).toString();
    out.scaleCode = q.value(1).toString();
    out.assessmentDate = q.value(2).toString();
    out.scaleVersion = q.value(3).toString();
    out.submitterId = q.value(4).toString();
    out.evaluatorId = q.value(5).toString();
    out.state = q.value(6).toString();
    out.elapsedMs = q.value(7).toLongLong();
    out.createdAtMs = q.value(8).toLongLong();
    out.updatedAtMs = q.value(9).toLongLong();
    out.notes = q.value(10).toString();
    out.revision = q.value(11).toInt();
    return out;
}

QVector<ScaleResultRecord> ScaleStore::loadDraftResults(const QString &hospitalId,
                                                        const QString &responseId) const
{
    QVector<ScaleResultRecord> out;
    QSqlDatabase db = DbConnection::instance().database();
    if (!db.isOpen()) {
        return out;
    }
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT field_code, occurrence_key, purpose, value_type, value_json, answer_state, option_code"
        " FROM t_scale_draft_result WHERE hospital_id=:h AND response_id=:r"
        " ORDER BY field_code, occurrence_key"));
    q.bindValue(QStringLiteral(":h"), hospitalId);
    q.bindValue(QStringLiteral(":r"), responseId);
    if (!q.exec()) {
        return out;
    }
    while (q.next()) {
        ScaleResultRecord r;
        r.hospitalId = hospitalId;
        r.responseId = responseId;
        r.fieldCode = q.value(0).toString();
        r.occurrenceKey = q.value(1).toString();
        r.purpose = q.value(2).toString();
        r.valueType = q.value(3).toString();
        r.valueJson = q.value(4).toString();
        r.answerState = q.value(5).toString();
        r.optionCode = q.value(6).toString();
        out.append(r);
    }
    return out;
}

bool ScaleStore::deleteDraft(const QString &hospitalId, const QString &responseId, QString *err)
{
    QSqlDatabase db = DbConnection::instance().database();
    if (!db.isOpen()) {
        if (err) { *err = QStringLiteral("数据库未打开，无法删除草稿。"); }
        return false;
    }
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "DELETE FROM t_scale_session WHERE hospital_id=:h AND response_id=:r"));
    q.bindValue(QStringLiteral(":h"), hospitalId);
    q.bindValue(QStringLiteral(":r"), responseId);
    if (!q.exec()) {
        if (err) { *err = QStringLiteral("删除草稿失败：%1").arg(q.lastError().text()); }
        return false;
    }
    return true;
}

// -----------------------------------------------------------------------------
// 正式生效：首次提交 / 幂等重试
// -----------------------------------------------------------------------------
ScaleStore::SubmitStatus ScaleStore::submitResponse(const ScaleSessionRecord &session,
                                                     const QVector<ScaleResultRecord> &results,
                                                     int expectedRevision,
                                                     QString *err, const BeforeCommit &beforeCommit)
{
    QSqlDatabase db = DbConnection::instance().database();
    if (!db.isOpen()) {
        if (err) { *err = QStringLiteral("数据库未打开，无法提交答卷。"); }
        return SubmitStatus::Failed;
    }

    if (!db.transaction()) {
        if (err) { *err = QStringLiteral("提交事务开启失败：%1").arg(db.lastError().text()); }
        return SubmitStatus::Failed;
    }

    // 读取现有答卷。
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT revision, patient_id, scale_code, assessment_date FROM scale_response"
        " WHERE hospital_id=:h AND response_id=:r"));
    q.bindValue(QStringLiteral(":h"), session.hospitalId);
    q.bindValue(QStringLiteral(":r"), session.responseId);
    if (!q.exec()) {
        if (err) { *err = QStringLiteral("读取答卷失败：%1").arg(q.lastError().text()); }
        db.rollback();
        return SubmitStatus::Failed;
    }

    if (!q.next()) {
        // 首次生效：主表 revision=1，明细整批写入。
        QSqlQuery ins(db);
        ins.prepare(QStringLiteral(
            "INSERT INTO scale_response"
            " (hospital_id, response_id, patient_id, scale_code, assessment_date, revision)"
            " VALUES (:hospital_id, :response_id, :patient_id, :scale_code, :date, 1)"));
        ins.bindValue(QStringLiteral(":hospital_id"), session.hospitalId);
        ins.bindValue(QStringLiteral(":response_id"), session.responseId);
        ins.bindValue(QStringLiteral(":patient_id"), session.patientId);
        ins.bindValue(QStringLiteral(":scale_code"), session.scaleCode);
        ins.bindValue(QStringLiteral(":date"), session.assessmentDate);
        if (!ins.exec()) {
            if (err) { *err = QStringLiteral("写入答卷主表失败：%1").arg(ins.lastError().text()); }
            db.rollback();
            return SubmitStatus::Failed;
        }

        if (!insertResultRows(db, session.hospitalId, session.responseId, results, err)) {
            db.rollback();
            return SubmitStatus::Failed;
        }

        if (!upsertSessionSubmitted(db, session, 1, err)) {
            db.rollback();
            return SubmitStatus::Failed;
        }

        // 草稿已正式生效，清理本地草稿明细。
        clearDraft(db, session.hospitalId, session.responseId);

        if (beforeCommit && !beforeCommit()) {
            db.rollback();
            return SubmitStatus::Failed;
        }
        if (!db.commit()) {
            if (err) { *err = QStringLiteral("提交答卷失败：%1").arg(db.lastError().text()); }
            db.rollback();
            return SubmitStatus::Failed;
        }
        return SubmitStatus::Ok;
    }

    const int currentRevision = q.value(0).toInt();
    if (currentRevision != expectedRevision) {
        // 持旧修订号试图覆盖新记录，拦截，不允许旧修订覆盖新修订。
        db.rollback();
        if (err) {
            *err = QStringLiteral("修订号冲突：当前修订 %1，提交携带 %2，旧修订不得覆盖新修订。")
                       .arg(currentRevision).arg(expectedRevision);
        }
        return SubmitStatus::Conflict;
    }

    // 相同修订号重试：内容一致视为成功；内容不一致交由更正接口处理。
    const QVector<ScaleResultRecord> existing = listResults(session.hospitalId, session.responseId);
    if (sameResults(existing, results)) {
        if (!db.commit()) {
            if (err) { *err = QStringLiteral("提交重试失败：%1").arg(db.lastError().text()); }
            db.rollback();
            return SubmitStatus::Failed;
        }
        return SubmitStatus::Ok;
    }

    db.rollback();
    if (err) {
        *err = QStringLiteral("相同修订号下内容不一致：请走更正接口（correctResponse）提交新内容。");
    }
    return SubmitStatus::Conflict;
}

// -----------------------------------------------------------------------------
// 更正生效：revision 递增，删旧明细重写
// -----------------------------------------------------------------------------
ScaleStore::SubmitStatus ScaleStore::correctResponse(const ScaleSessionRecord &session,
                                                     const QVector<ScaleResultRecord> &results,
                                                     int expectedRevision,
                                                     QString *err)
{
    QSqlDatabase db = DbConnection::instance().database();
    if (!db.isOpen()) {
        if (err) { *err = QStringLiteral("数据库未打开，无法更正答卷。"); }
        return SubmitStatus::Failed;
    }

    if (!db.transaction()) {
        if (err) { *err = QStringLiteral("更正事务开启失败：%1").arg(db.lastError().text()); }
        return SubmitStatus::Failed;
    }

    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT revision FROM scale_response WHERE hospital_id=:h AND response_id=:r"));
    q.bindValue(QStringLiteral(":h"), session.hospitalId);
    q.bindValue(QStringLiteral(":r"), session.responseId);
    if (!q.exec()) {
        if (err) { *err = QStringLiteral("读取答卷失败：%1").arg(q.lastError().text()); }
        db.rollback();
        return SubmitStatus::Failed;
    }
    if (!q.next()) {
        db.rollback();
        if (err) { *err = QStringLiteral("答卷不存在，无法更正。"); }
        return SubmitStatus::NotFound;
    }

    const int currentRevision = q.value(0).toInt();
    if (currentRevision != expectedRevision) {
        db.rollback();
        if (err) {
            *err = QStringLiteral("修订号不一致：当前 %1，携带 %2。").arg(currentRevision).arg(expectedRevision);
        }
        return SubmitStatus::RevisionMismatch;
    }

    const int newRevision = currentRevision + 1;

    // 按完整主键 + 预期旧 revision 更新主表；必须影响一行，否则中止。
    QSqlQuery up(db);
    up.prepare(QStringLiteral(
        "UPDATE scale_response SET patient_id=:patient_id, scale_code=:scale_code,"
        "  assessment_date=:date, revision=:revision"
        " WHERE hospital_id=:h AND response_id=:r AND revision=:old_rev"));
    up.bindValue(QStringLiteral(":patient_id"), session.patientId);
    up.bindValue(QStringLiteral(":scale_code"), session.scaleCode);
    up.bindValue(QStringLiteral(":date"), session.assessmentDate);
    up.bindValue(QStringLiteral(":revision"), newRevision);
    up.bindValue(QStringLiteral(":h"), session.hospitalId);
    up.bindValue(QStringLiteral(":r"), session.responseId);
    up.bindValue(QStringLiteral(":old_rev"), expectedRevision);
    if (!up.exec() || up.numRowsAffected() != 1) {
        db.rollback();
        if (err) {
            *err = QStringLiteral("主表更新影响 %1 行（应为 1），已中止更正。")
                       .arg(up.numRowsAffected());
        }
        return SubmitStatus::RevisionMismatch;
    }

    // 确认影响一行后，再删除旧明细并写入新修订完整明细。
    QSqlQuery del(db);
    del.prepare(QStringLiteral(
        "DELETE FROM scale_result WHERE hospital_id=:h AND response_id=:r"));
    del.bindValue(QStringLiteral(":h"), session.hospitalId);
    del.bindValue(QStringLiteral(":r"), session.responseId);
    if (!del.exec()) {
        if (err) { *err = QStringLiteral("清理旧明细失败：%1").arg(del.lastError().text()); }
        db.rollback();
        return SubmitStatus::Failed;
    }

    if (!insertResultRows(db, session.hospitalId, session.responseId, results, err)) {
        db.rollback();
        return SubmitStatus::Failed;
    }

    if (!upsertSessionSubmitted(db, session, newRevision, err)) {
        db.rollback();
        return SubmitStatus::Failed;
    }

    clearDraft(db, session.hospitalId, session.responseId);

    if (!db.commit()) {
        if (err) { *err = QStringLiteral("更正提交失败：%1").arg(db.lastError().text()); }
        db.rollback();
        return SubmitStatus::Failed;
    }
    return SubmitStatus::Ok;
}

// -----------------------------------------------------------------------------
// 作废
// -----------------------------------------------------------------------------
ScaleStore::SubmitStatus ScaleStore::voidResponse(const QString &hospitalId,
                                                  const QString &responseId,
                                                  int expectedRevision,
                                                  QString *err)
{
    QSqlDatabase db = DbConnection::instance().database();
    if (!db.isOpen()) {
        if (err) { *err = QStringLiteral("数据库未打开，无法作废答卷。"); }
        return SubmitStatus::Failed;
    }

    if (!db.transaction()) {
        if (err) { *err = QStringLiteral("作废事务开启失败：%1").arg(db.lastError().text()); }
        return SubmitStatus::Failed;
    }

    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT revision FROM scale_response WHERE hospital_id=:h AND response_id=:r"));
    q.bindValue(QStringLiteral(":h"), hospitalId);
    q.bindValue(QStringLiteral(":r"), responseId);
    if (!q.exec()) {
        if (err) { *err = QStringLiteral("读取答卷失败：%1").arg(q.lastError().text()); }
        db.rollback();
        return SubmitStatus::Failed;
    }
    if (!q.next()) {
        db.rollback();
        if (err) { *err = QStringLiteral("答卷不存在，无法作废。"); }
        return SubmitStatus::NotFound;
    }

    const int currentRevision = q.value(0).toInt();
    if (currentRevision != expectedRevision) {
        db.rollback();
        if (err) {
            *err = QStringLiteral("修订号不一致：当前 %1，携带 %2。").arg(currentRevision).arg(expectedRevision);
        }
        return SubmitStatus::RevisionMismatch;
    }

    QSqlQuery del(db);
    del.prepare(QStringLiteral(
        "DELETE FROM scale_response WHERE hospital_id=:h AND response_id=:r AND revision=:rev"));
    del.bindValue(QStringLiteral(":h"), hospitalId);
    del.bindValue(QStringLiteral(":r"), responseId);
    del.bindValue(QStringLiteral(":rev"), expectedRevision);
    if (!del.exec() || del.numRowsAffected() != 1) {
        db.rollback();
        if (err) { *err = QStringLiteral("主表删除影响 %1 行（应为 1）。").arg(del.numRowsAffected()); }
        return SubmitStatus::RevisionMismatch;
    }
    // 明细由外键 ON DELETE CASCADE 级联清理。

    // 本地会话状态置 voided，保留历史记录。
    QSqlQuery up(db);
    up.prepare(QStringLiteral(
        "UPDATE t_scale_session SET state='voided', updated_at_ms=:now"
        " WHERE hospital_id=:h AND response_id=:r"));
    up.bindValue(QStringLiteral(":now"), nowMs());
    up.bindValue(QStringLiteral(":h"), hospitalId);
    up.bindValue(QStringLiteral(":r"), responseId);
    up.exec(); // 会话记录可能不存在（直接入库的旧数据），失败不阻断作废。

    if (!db.commit()) {
        if (err) { *err = QStringLiteral("作废提交失败：%1").arg(db.lastError().text()); }
        db.rollback();
        return SubmitStatus::Failed;
    }
    return SubmitStatus::Ok;
}

// -----------------------------------------------------------------------------
// 查询
// -----------------------------------------------------------------------------
ScaleResponseRecord ScaleStore::getResponse(const QString &hospitalId, const QString &responseId) const
{
    ScaleResponseRecord out;
    QSqlDatabase db = DbConnection::instance().database();
    if (!db.isOpen()) {
        return out;
    }
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT patient_id, scale_code, assessment_date, revision FROM scale_response"
        " WHERE hospital_id=:h AND response_id=:r"));
    q.bindValue(QStringLiteral(":h"), hospitalId);
    q.bindValue(QStringLiteral(":r"), responseId);
    if (!q.exec() || !q.next()) {
        return out;
    }
    out.hospitalId = hospitalId;
    out.responseId = responseId;
    out.patientId = q.value(0).toString();
    out.scaleCode = q.value(1).toString();
    out.assessmentDate = q.value(2).toString();
    out.revision = q.value(3).toInt();
    return out;
}

QVector<ScaleResultRecord> ScaleStore::listResults(const QString &hospitalId, const QString &responseId) const
{
    QVector<ScaleResultRecord> out;
    QSqlDatabase db = DbConnection::instance().database();
    if (!db.isOpen()) {
        return out;
    }
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT field_code, occurrence_key, purpose, value_type, value, answer_state, option_code"
        " FROM scale_result WHERE hospital_id=:h AND response_id=:r"
        " ORDER BY field_code, occurrence_key"));
    q.bindValue(QStringLiteral(":h"), hospitalId);
    q.bindValue(QStringLiteral(":r"), responseId);
    if (!q.exec()) {
        return out;
    }
    while (q.next()) {
        ScaleResultRecord r;
        r.hospitalId = hospitalId;
        r.responseId = responseId;
        r.fieldCode = q.value(0).toString();
        r.occurrenceKey = q.value(1).toString();
        r.purpose = q.value(2).toString();
        r.valueType = q.value(3).toString();
        r.valueJson = q.value(4).toString();
        r.answerState = q.value(5).toString();
        r.optionCode = q.value(6).toString();
        out.append(r);
    }
    return out;
}

QVector<ScaleSessionRecord> ScaleStore::listSessions(const QString &scaleCode,
                                                     const QString &patientId,
                                                     const QString &dateFrom,
                                                     const QString &dateTo,
                                                     const QString &state) const
{
    QVector<ScaleSessionRecord> out;
    QSqlDatabase db = DbConnection::instance().database();
    if (!db.isOpen()) {
        return out;
    }

    // 动态拼接过滤条件：五个参数都可空，空值不加条件，避免每个组合写一条 SQL。
    QString sql = QStringLiteral(
        "SELECT hospital_id, response_id, patient_id, scale_code, assessment_date, scale_version,"
        "       submitter_id, evaluator_id, state, elapsed_ms, created_at_ms, updated_at_ms,"
        "       notes, revision"
        " FROM t_scale_session");
    QStringList where;
    if (!scaleCode.isEmpty()) {
        where.append(QStringLiteral("scale_code=:scale_code"));
    }
    if (!patientId.isEmpty()) {
        where.append(QStringLiteral("patient_id=:patient_id"));
    }
    if (!dateFrom.isEmpty()) {
        where.append(QStringLiteral("assessment_date>=:date_from"));
    }
    if (!dateTo.isEmpty()) {
        where.append(QStringLiteral("assessment_date<=:date_to"));
    }
    if (!state.isEmpty()) {
        where.append(QStringLiteral("state=:state"));
    }
    if (!where.isEmpty()) {
        sql += QStringLiteral(" WHERE ") + where.join(QStringLiteral(" AND "));
    }
    sql += QStringLiteral(" ORDER BY updated_at_ms DESC");

    QSqlQuery q(db);
    q.prepare(sql);
    if (!scaleCode.isEmpty()) {
        q.bindValue(QStringLiteral(":scale_code"), scaleCode);
    }
    if (!patientId.isEmpty()) {
        q.bindValue(QStringLiteral(":patient_id"), patientId);
    }
    if (!dateFrom.isEmpty()) {
        q.bindValue(QStringLiteral(":date_from"), dateFrom);
    }
    if (!dateTo.isEmpty()) {
        q.bindValue(QStringLiteral(":date_to"), dateTo);
    }
    if (!state.isEmpty()) {
        q.bindValue(QStringLiteral(":state"), state);
    }
    if (!q.exec()) {
        return out;
    }
    while (q.next()) {
        ScaleSessionRecord s;
        s.hospitalId = q.value(0).toString();
        s.responseId = q.value(1).toString();
        s.patientId = q.value(2).toString();
        s.scaleCode = q.value(3).toString();
        s.assessmentDate = q.value(4).toString();
        s.scaleVersion = q.value(5).toString();
        s.submitterId = q.value(6).toString();
        s.evaluatorId = q.value(7).toString();
        s.state = q.value(8).toString();
        s.elapsedMs = q.value(9).toLongLong();
        s.createdAtMs = q.value(10).toLongLong();
        s.updatedAtMs = q.value(11).toLongLong();
        s.notes = q.value(12).toString();
        s.revision = q.value(13).toInt();
        out.append(s);
    }
    return out;
}

// -----------------------------------------------------------------------------
// 内部辅助
// -----------------------------------------------------------------------------
bool ScaleStore::insertResultRows(QSqlDatabase &db, const QString &hospitalId, const QString &responseId,
                                  const QVector<ScaleResultRecord> &results, QString *err)
{
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO scale_result"
        " (hospital_id, response_id, field_code, occurrence_key, purpose, value_type,"
        "  value, answer_state, option_code)"
        " VALUES (:hospital_id, :response_id, :field_code, :occurrence_key, :purpose,"
        "  :value_type, :value, :answer_state, :option_code)"));
    for (ScaleResultRecord r : results) {
        r.hospitalId = hospitalId;
        r.responseId = responseId;
        bindResultRow(q, r, QStringLiteral("value"));
        if (!q.exec()) {
            if (err) { *err = QStringLiteral("写入明细失败（%1）：%2").arg(r.fieldCode, q.lastError().text()); }
            return false;
        }
    }
    return true;
}

bool ScaleStore::upsertSessionSubmitted(QSqlDatabase &db, const ScaleSessionRecord &session,
                                        int revision, QString *err)
{
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO t_scale_session"
        " (hospital_id, response_id, patient_id, scale_code, assessment_date, scale_version,"
        "  submitter_id, evaluator_id, state, elapsed_ms, created_at_ms, updated_at_ms, notes, revision)"
        " VALUES (:hospital_id, :response_id, :patient_id, :scale_code, :assessment_date, :scale_version,"
        "  :submitter_id, :evaluator_id, 'submitted', :elapsed_ms, :now, :now, :notes, :revision)"
        " ON CONFLICT(hospital_id, response_id) DO UPDATE SET"
        "  patient_id=:patient_id, scale_code=:scale_code, assessment_date=:assessment_date,"
        "  scale_version=:scale_version,"
        "  submitter_id=:submitter_id, evaluator_id=:evaluator_id, elapsed_ms=:elapsed_ms,"
        "  notes=:notes, state='submitted', updated_at_ms=:now, revision=:revision"));
    q.bindValue(QStringLiteral(":hospital_id"), session.hospitalId);
    q.bindValue(QStringLiteral(":response_id"), session.responseId);
    q.bindValue(QStringLiteral(":patient_id"), session.patientId);
    q.bindValue(QStringLiteral(":scale_code"), session.scaleCode);
    q.bindValue(QStringLiteral(":assessment_date"), session.assessmentDate);
    q.bindValue(QStringLiteral(":scale_version"), session.scaleVersion);
    q.bindValue(QStringLiteral(":submitter_id"), session.submitterId);
    q.bindValue(QStringLiteral(":evaluator_id"), session.evaluatorId);
    q.bindValue(QStringLiteral(":elapsed_ms"), session.elapsedMs);
    q.bindValue(QStringLiteral(":now"), nowMs());
    q.bindValue(QStringLiteral(":notes"), session.notes);
    q.bindValue(QStringLiteral(":revision"), revision);
    if (!q.exec()) {
        if (err) { *err = QStringLiteral("写入会话记录失败：%1").arg(q.lastError().text()); }
        return false;
    }
    return true;
}

void ScaleStore::clearDraft(QSqlDatabase &db, const QString &hospitalId, const QString &responseId)
{
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "DELETE FROM t_scale_draft_result WHERE hospital_id=:h AND response_id=:r"));
    q.bindValue(QStringLiteral(":h"), hospitalId);
    q.bindValue(QStringLiteral(":r"), responseId);
    q.exec();
}

} // namespace ads
