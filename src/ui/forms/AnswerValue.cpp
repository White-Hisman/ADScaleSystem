#include "AnswerValue.h"

#include <QDate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QTime>
#include <QtMath>

namespace {

struct StateEntry
{
    AnswerState state;
    const char *code;
    const char *label;
};

const StateEntry kStates[] = {
    {AnswerState::Answered, "answered", "已作答"},
    {AnswerState::Blank, "blank", "明确留白"},
    {AnswerState::Unknown, "unknown", "回答不知道"},
    {AnswerState::NotTested, "not_tested", "未施测"},
    {AnswerState::NotChecked, "not_checked", "未检查"},
    {AnswerState::NotObtained, "not_obtained", "未取得结果"},
    {AnswerState::NotApplicable, "not_applicable", "明确不适用"},
    {AnswerState::Na, "na", "NA / 无法评定"},
    {AnswerState::Skipped, "skipped", "规则跳过"},
    {AnswerState::Refused, "refused", "拒答"},
    {AnswerState::Unable, "unable", "无法完成"},
    {AnswerState::NoInformant, "no_informant", "无知情者"},
    {AnswerState::InformantRefused, "informant_refused", "知情者拒答"},
};

QString trimmed(QString text)
{
    return text.trimmed();
}

bool isBlankText(const QJsonValue &value)
{
    return !value.isString() || trimmed(value.toString()).isEmpty();
}

QString formatRange(const FieldSpec &spec)
{
    const QString minimum = spec.hasMinimum ? QString::number(spec.minimum, 'g', 12) : QStringLiteral("-∞");
    const QString maximum = spec.hasMaximum ? QString::number(spec.maximum, 'g', 12) : QStringLiteral("+∞");

    return QStringLiteral("%1 ~ %2").arg(minimum, maximum);
}

ValidationFeedback fail(const QString &message)
{
    ValidationFeedback feedback;
    feedback.ok = false;
    feedback.message = message;

    return feedback;
}

ValidationFeedback validateChoice(const FieldSpec &spec, const QJsonValue &value)
{
    if (!value.isString())
        return fail(QStringLiteral("单选必须写字符串选项码"));

    const QString code = value.toString();
    const FieldOption *option = spec.option(code);
    if (!option)
        return fail(QStringLiteral("“%1”不是字典中的选项码").arg(code));

    if (option->isMissing())
        return fail(QStringLiteral("“%1”是缺失选项，应写入缺失状态与选项码").arg(code));

    return ValidationFeedback();
}

ValidationFeedback validateChoices(const FieldSpec &spec, const QJsonValue &value)
{
    if (!value.isArray())
        return fail(QStringLiteral("多选必须写字符串数组"));

    const QJsonArray array = value.toArray();
    if (array.isEmpty() && !spec.allowEmpty)
        return fail(QStringLiteral("该字段不允许空数组"));

    QStringList codes;
    for (const QJsonValue &item : array) {
        if (!item.isString())
            return fail(QStringLiteral("多选数组只能包含字符串选项码"));
        if (codes.contains(item.toString()))
            return fail(QStringLiteral("多选数组含重复项“%1”").arg(item.toString()));
        if (spec.hasOptions() && !spec.option(item.toString()))
            return fail(QStringLiteral("“%1”不是字典中的选项码").arg(item.toString()));
        codes.append(item.toString());
    }

    int lastIndex = -1;
    for (const QString &code : codes) {
        const int index = spec.indexOfOption(code);
        if (index < lastIndex)
            return fail(QStringLiteral("多选须按字典选项顺序写入"));
        lastIndex = index;
    }

    for (const QString &exclusive : spec.exclusive) {
        if (codes.contains(exclusive) && codes.size() > 1)
            return fail(QStringLiteral("“%1”只能单独选中").arg(exclusive));
    }

    return ValidationFeedback();
}

ValidationFeedback validateNumber(const FieldSpec &spec, const QJsonValue &value)
{
    if (!value.isDouble())
        return fail(QStringLiteral("数值字段必须写 JSON 数字"));

    const double number = value.toDouble();
    if (!qIsFinite(number))
        return fail(QStringLiteral("数值必须是有限十进制数"));

    if (spec.hasMinimum && number < spec.minimum)
        return fail(QStringLiteral("数值 %1 小于下界 %2").arg(number).arg(spec.minimum));
    if (spec.hasMaximum && number > spec.maximum)
        return fail(QStringLiteral("数值 %1 大于上界 %2").arg(number).arg(spec.maximum));

    if (spec.decimals >= 0) {
        const double scale = qPow(10.0, spec.decimals);
        const double scaled = number * scale;
        if (qAbs(scaled - qRound(scaled)) > 1e-9)
            return fail(QStringLiteral("小数位超过字典规定的 %1 位").arg(spec.decimals));
    }

    return ValidationFeedback();
}

ValidationFeedback validateText(const FieldSpec &spec, const QJsonValue &value)
{
    Q_UNUSED(spec);

    if (isBlankText(value))
        return fail(QStringLiteral("文本内容不能为空"));

    return ValidationFeedback();
}

ValidationFeedback validateTexts(const FieldSpec &spec, const QJsonValue &value)
{
    if (!value.isArray())
        return fail(QStringLiteral("词语原答必须写字符串数组"));

    const QJsonArray array = value.toArray();
    if (array.isEmpty() && !spec.allowEmpty)
        return fail(QStringLiteral("该字段不允许空数组"));

    for (const QJsonValue &item : array) {
        if (isBlankText(item))
            return fail(QStringLiteral("词语原答不能含空白词"));
    }

    return ValidationFeedback();
}

ValidationFeedback validateDate(const QJsonValue &value)
{
    if (!value.isString())
        return fail(QStringLiteral("日期必须写字符串"));

    static const QRegularExpression pattern(QStringLiteral("^\\d{4}-\\d{2}-\\d{2}$"));
    const QString text = value.toString();
    if (!pattern.match(text).hasMatch())
        return fail(QStringLiteral("日期格式应为 YYYY-MM-DD"));

    if (!QDate::fromString(text, QStringLiteral("yyyy-MM-dd")).isValid())
        return fail(QStringLiteral("“%1”不是有效日历日期").arg(text));

    return ValidationFeedback();
}

ValidationFeedback validateTime(const QJsonValue &value)
{
    if (!value.isString())
        return fail(QStringLiteral("时间必须写字符串"));

    static const QRegularExpression pattern(QStringLiteral("^\\d{2}:\\d{2}:\\d{2}(\\.\\d{1,9})?$"));
    const QString text = value.toString();
    if (!pattern.match(text).hasMatch())
        return fail(QStringLiteral("时间格式应为 HH:mm:ss"));

    const QTime time = QTime::fromString(text.left(8), QStringLiteral("HH:mm:ss"));
    if (!time.isValid())
        return fail(QStringLiteral("“%1”不是有效钟表时间").arg(text));

    return ValidationFeedback();
}

ValidationFeedback validateDuration(const QJsonValue &value)
{
    if (!value.isDouble())
        return fail(QStringLiteral("时长必须写整数秒"));

    const double seconds = value.toDouble();
    if (qAbs(seconds - qRound(seconds)) > 1e-9)
        return fail(QStringLiteral("时长必须为非负整数秒"));
    if (seconds < 0 || seconds > 4294967295.0)
        return fail(QStringLiteral("时长越界，应为 0 ~ 4294967295 秒"));

    return ValidationFeedback();
}

}

QString answerStateCode(AnswerState state)
{
    for (const StateEntry &entry : kStates) {
        if (entry.state == state)
            return QString::fromLatin1(entry.code);
    }

    return QStringLiteral("answered");
}

QString answerStateLabel(AnswerState state)
{
    for (const StateEntry &entry : kStates) {
        if (entry.state == state)
            return QString::fromUtf8(entry.label);
    }

    return QStringLiteral("已作答");
}

bool parseAnswerState(const QString &code, AnswerState *state)
{
    for (const StateEntry &entry : kStates) {
        if (code == QLatin1String(entry.code)) {
            if (state)
                *state = entry.state;
            return true;
        }
    }

    return false;
}

QStringList answerStateCodes()
{
    QStringList codes;
    for (const StateEntry &entry : kStates)
        codes.append(QString::fromLatin1(entry.code));

    return codes;
}

QVector<AnswerState> explicitMissingStates()
{
    QVector<AnswerState> states;
    for (const StateEntry &entry : kStates) {
        if (entry.state != AnswerState::Answered)
            states.append(entry.state);
    }

    return states;
}

QString localStatusLabel(LocalAnswerStatus status)
{
    switch (status) {
    case LocalAnswerStatus::Unfilled:
        return QStringLiteral("未填写");
    case LocalAnswerStatus::NotApplicable:
        return QStringLiteral("不适用");
    case LocalAnswerStatus::NotExamined:
        return QStringLiteral("未检查");
    case LocalAnswerStatus::Valid:
        return QStringLiteral("有效");
    }

    return QStringLiteral("未填写");
}

LocalAnswerStatus localStatusOf(AnswerState state)
{
    switch (state) {
    case AnswerState::Answered:
        return LocalAnswerStatus::Valid;
    case AnswerState::NotApplicable:
    case AnswerState::Na:
        return LocalAnswerStatus::NotApplicable;
    case AnswerState::NotTested:
    case AnswerState::NotChecked:
    case AnswerState::NotObtained:
        return LocalAnswerStatus::NotExamined;
    default:
        return LocalAnswerStatus::Unfilled;
    }
}

AnswerState answerStateOfLocal(LocalAnswerStatus status)
{
    switch (status) {
    case LocalAnswerStatus::Valid:
        return AnswerState::Answered;
    case LocalAnswerStatus::NotApplicable:
        return AnswerState::NotApplicable;
    case LocalAnswerStatus::NotExamined:
        return AnswerState::NotTested;
    case LocalAnswerStatus::Unfilled:
        return AnswerState::Blank;
    }

    return AnswerState::Blank;
}

QString FieldAnswer::jsonText() const
{
    if (!collected || state != AnswerState::Answered || value.isUndefined() || value.isNull())
        return QString();

    if (value.isString())
        return QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact).mid(1).chopped(1).trimmed();

    if (value.isArray())
        return QString::fromUtf8(QJsonDocument(value.toArray()).toJson(QJsonDocument::Compact));

    if (value.isDouble()) {
        const double number = value.toDouble();
        if (qAbs(number - qRound(number)) < 1e-12 && qAbs(number) < 1e15)
            return QString::number(qRound64(number));
        return QString::number(number, 'g', 15);
    }

    return QString::fromUtf8(QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact).mid(1).chopped(1).trimmed());
}

ValidationFeedback validateAnswer(const FieldSpec &spec, const FieldAnswer &answer)
{
    if (!answer.collected)
        return ValidationFeedback();

    if (answer.state != AnswerState::Answered) {
        if (!answer.value.isNull() && !answer.value.isUndefined())
            return fail(QStringLiteral("缺失状态的取值必须为 SQL NULL"));

        if (answer.optionCode.isEmpty())
            return ValidationFeedback();

        if (!spec.takesOptionCode())
            return fail(QStringLiteral("只有单选/多选字段可以填写 option_code"));

        const FieldOption *option = spec.option(answer.optionCode);
        if (!option)
            return fail(QStringLiteral("“%1”不是字典中的选项码").arg(answer.optionCode));
        if (!option->isMissing())
            return fail(QStringLiteral("“%1”不是缺失选项，不能写 option_code").arg(answer.optionCode));
        if (option->missingState != answerStateCode(answer.state))
            return fail(QStringLiteral("选项码“%1”对应的缺失状态应为 %2").arg(answer.optionCode, option->missingState));

        return ValidationFeedback();
    }

    if (!answer.optionCode.isEmpty())
        return fail(QStringLiteral("已作答时 option_code 必须为 NULL"));

    if (answer.value.isNull() || answer.value.isUndefined())
        return fail(QStringLiteral("已作答但取值为空"));

    if (spec.valueType == QLatin1String("choice"))
        return validateChoice(spec, answer.value);
    if (spec.valueType == QLatin1String("choices"))
        return validateChoices(spec, answer.value);
    if (spec.valueType == QLatin1String("number"))
        return validateNumber(spec, answer.value);
    if (spec.valueType == QLatin1String("text"))
        return validateText(spec, answer.value);
    if (spec.valueType == QLatin1String("texts"))
        return validateTexts(spec, answer.value);
    if (spec.valueType == QLatin1String("date"))
        return validateDate(answer.value);
    if (spec.valueType == QLatin1String("time"))
        return validateTime(answer.value);
    if (spec.valueType == QLatin1String("duration"))
        return validateDuration(answer.value);

    return fail(QStringLiteral("未知取值类型 %1").arg(spec.valueType));
}

ScaleAnswerSheet::ScaleAnswerSheet(const QVector<FieldSpec> &fields)
{
    setFields(fields);
}

void ScaleAnswerSheet::setFields(const QVector<FieldSpec> &fields)
{
    m_fields = fields;
    m_answers.clear();
    m_answers.resize(m_fields.size());
    for (int index = 0; index < m_answers.size(); ++index)
        m_answers[index].fieldCode = m_fields.at(index).fieldCode;
}

const QVector<FieldSpec> &ScaleAnswerSheet::fields() const
{
    return m_fields;
}

int ScaleAnswerSheet::count() const
{
    return m_fields.size();
}

int ScaleAnswerSheet::indexOf(const QString &fieldCode) const
{
    for (int index = 0; index < m_fields.size(); ++index) {
        if (m_fields.at(index).fieldCode == fieldCode)
            return index;
    }

    return -1;
}

const FieldSpec &ScaleAnswerSheet::specAt(int index) const
{
    return m_fields.at(index);
}

FieldAnswer ScaleAnswerSheet::answerAt(int index) const
{
    if (index < 0 || index >= m_answers.size())
        return FieldAnswer();
    return m_answers.at(index);
}

void ScaleAnswerSheet::setAnswerAt(int index, const FieldAnswer &answer)
{
    if (index < 0 || index >= m_answers.size())
        return;

    m_answers[index] = answer;
    m_answers[index].fieldCode = m_fields.at(index).fieldCode;
}

void ScaleAnswerSheet::clearAnswerAt(int index)
{
    if (index < 0 || index >= m_answers.size())
        return;

    m_answers[index] = FieldAnswer();
    m_answers[index].fieldCode = m_fields.at(index).fieldCode;
}

bool ScaleAnswerSheet::isCollected(int index) const
{
    return index >= 0 && index < m_answers.size() && m_answers.at(index).collected;
}

bool ScaleAnswerSheet::hasCoreAnswer() const
{
    for (int index = 0; index < m_fields.size(); ++index) {
        if (m_fields.at(index).core && m_answers.at(index).collected)
            return true;
    }

    return false;
}

QStringList ScaleAnswerSheet::uncoveredCoreFields() const
{
    QStringList missing;
    for (int index = 0; index < m_fields.size(); ++index) {
        if (m_fields.at(index).core && !m_answers.at(index).collected)
            missing.append(m_fields.at(index).fieldCode);
    }

    return missing;
}

int ScaleAnswerSheet::answeredCount() const
{
    int total = 0;
    for (const FieldAnswer &answer : m_answers) {
        if (answer.isAnswered())
            ++total;
    }

    return total;
}

int ScaleAnswerSheet::explicitMissingCount() const
{
    int total = 0;
    for (const FieldAnswer &answer : m_answers) {
        if (answer.isExplicitMissing())
            ++total;
    }

    return total;
}

int ScaleAnswerSheet::untouchedCount() const
{
    int total = 0;
    for (const FieldAnswer &answer : m_answers) {
        if (!answer.collected)
            ++total;
    }

    return total;
}

int ScaleAnswerSheet::invalidCount(QVector<int> *invalidIndices) const
{
    int total = 0;
    for (int index = 0; index < m_fields.size(); ++index) {
        const ValidationFeedback feedback = validateAnswer(m_fields.at(index), m_answers.at(index));
        if (feedback.ok)
            continue;

        ++total;
        if (invalidIndices)
            invalidIndices->append(index);
    }

    return total;
}

QVector<ScaleResultRow> ScaleAnswerSheet::resultRows(const ScaleResponseRow &response) const
{
    QVector<ScaleResultRow> rows;
    for (int index = 0; index < m_fields.size(); ++index) {
        const FieldAnswer &answer = m_answers.at(index);
        if (!answer.collected)
            continue;

        const FieldSpec &spec = m_fields.at(index);
        ScaleResultRow row;
        row.hospitalId = response.hospitalId;
        row.responseId = response.responseId;
        row.fieldCode = spec.fieldCode;
        row.occurrenceKey = answer.occurrenceKey.isEmpty() ? QStringLiteral("default") : answer.occurrenceKey;
        row.purpose = spec.purpose;
        row.valueType = spec.valueType;
        row.valueJson = answer.jsonText();
        row.answerState = answerStateCode(answer.state);
        row.optionCode = answer.state == AnswerState::Answered ? QString() : answer.optionCode;
        rows.append(row);
    }

    return rows;
}

QString ScaleAnswerSheet::summaryText() const
{
    return QStringLiteral("已作答 %1 · 明确缺失 %2 · 未采集 %3 / 共 %4")
        .arg(answeredCount())
        .arg(explicitMissingCount())
        .arg(untouchedCount())
        .arg(count());
}
