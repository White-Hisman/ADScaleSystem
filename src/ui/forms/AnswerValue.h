#ifndef ANSWERVALUE_H
#define ANSWERVALUE_H

#include "FieldSpec.h"

#include <QJsonValue>
#include <QString>
#include <QStringList>
#include <QVector>

enum class AnswerState
{
    Answered,
    Blank,
    Unknown,
    NotTested,
    NotChecked,
    NotObtained,
    NotApplicable,
    Na,
    Skipped,
    Refused,
    Unable,
    NoInformant,
    InformantRefused
};

QString answerStateCode(AnswerState state);
QString answerStateLabel(AnswerState state);
bool parseAnswerState(const QString &code, AnswerState *state = nullptr);
QStringList answerStateCodes();
QVector<AnswerState> explicitMissingStates();

enum class LocalAnswerStatus
{
    Unfilled,
    NotApplicable,
    NotExamined,
    Valid
};

QString localStatusLabel(LocalAnswerStatus status);
LocalAnswerStatus localStatusOf(AnswerState state);
AnswerState answerStateOfLocal(LocalAnswerStatus status);

struct FieldAnswer
{
    QString fieldCode;
    QString occurrenceKey = QStringLiteral("default");
    AnswerState state = AnswerState::Answered;
    QJsonValue value;
    QString optionCode;
    bool collected = false;

    bool isAnswered() const { return collected && state == AnswerState::Answered; }
    bool isExplicitMissing() const { return collected && state != AnswerState::Answered; }
    QString jsonText() const;
};

struct ValidationFeedback
{
    bool ok = true;
    QString message;
};

ValidationFeedback validateAnswer(const FieldSpec &spec, const FieldAnswer &answer);

struct ScaleResponseRow
{
    QString hospitalId;
    QString responseId;
    QString patientId;
    QString scaleCode;
    QString assessmentDate;
    int revision = 1;
};

struct ScaleResultRow
{
    QString hospitalId;
    QString responseId;
    QString fieldCode;
    QString occurrenceKey;
    QString purpose;
    QString valueType;
    QString valueJson;
    QString answerState;
    QString optionCode;

    bool valueIsNull() const { return valueJson.isEmpty(); }
};

class ScaleAnswerSheet
{
public:
    ScaleAnswerSheet() = default;
    explicit ScaleAnswerSheet(const QVector<FieldSpec> &fields);

    void setFields(const QVector<FieldSpec> &fields);
    const QVector<FieldSpec> &fields() const;

    int count() const;
    int indexOf(const QString &fieldCode) const;
    const FieldSpec &specAt(int index) const;
    FieldAnswer answerAt(int index) const;
    void setAnswerAt(int index, const FieldAnswer &answer);
    void clearAnswerAt(int index);

    bool isCollected(int index) const;
    bool hasCoreAnswer() const;
    QStringList uncoveredCoreFields() const;

    int answeredCount() const;
    int explicitMissingCount() const;
    int untouchedCount() const;
    int invalidCount(QVector<int> *invalidIndices = nullptr) const;

    QVector<ScaleResultRow> resultRows(const ScaleResponseRow &response) const;
    QString summaryText() const;

private:
    QVector<FieldSpec> m_fields;
    QVector<FieldAnswer> m_answers;
};

#endif
