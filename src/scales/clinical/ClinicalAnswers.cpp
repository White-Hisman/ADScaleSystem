#include "ClinicalAnswers.h"
#include "ClinicalDictionary.h"
#include "ui/forms/AnswerValue.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>

namespace clinical {
QString publicAnswerState(ads::AnswerStatus status, const FieldSpec &spec, const QString &option)
{
    if (status == ads::AnswerStatus::Unfilled)
        return {};
    const auto missing = spec.missingStateOfOption(option);
    if (!missing.isEmpty())
        return missing;
    if (status == ads::AnswerStatus::NotApplicable)
        return "not_applicable";
    if (status == ads::AnswerStatus::NotExamined)
        return "not_checked";
    return "answered";
}

namespace {
QString pageFor(const QString &scale, const QString &code)
{
    if (scale == "baseline_profile") {
        if (code.startsWith("PAST_")) return "PAST_HISTORY";
        if (code.startsWith("PERSONAL_")) return "PERSONAL_HISTORY";
        return "GENERAL";
    }
    const auto &dict = ClinicalDictionary::instance();
    for (const auto &form : dict.forms)
        if (dict.publicScale(form.code) == scale)
            return form.code;
    return {};
}

bool toAnswer(const FieldSpec &spec, const QVariant &raw, FieldAnswer &a)
{
    a.collected = true;
    a.fieldCode = spec.fieldCode;
    if (raw.typeId() == QMetaType::QVariantMap) {
        const auto reason = raw.toMap().value("missing").toString();
        return parseAnswerState(reason, &a.state) && a.state != AnswerState::Answered;
    }
    const auto text = raw.toString().trimmed();
    if (spec.valueType == "number") {
        bool ok = false;
        const auto number = raw.toDouble(&ok);
        if (!ok || !qIsFinite(number))
            return false;
        a.value = number;
    } else if (spec.valueType == "choices") {
        auto selected = text.split(',', Qt::SkipEmptyParts);
        if (spec.fieldCode == "a9_2")
            selected.replaceInStrings(QRegularExpression("^9$"), "6");
        QJsonArray sorted;
        for (const auto &option : spec.options)
            if (selected.removeOne(option.code))
                sorted.append(option.code);
        if (!selected.isEmpty())
            return false;
        a.value = sorted;
    } else if (spec.valueType == "choice") {
        const auto state = publicAnswerState(ads::AnswerStatus::Valid, spec, text);
        if (state != "answered") {
            a.optionCode = text;
            return parseAnswerState(state, &a.state);
        }
        a.value = text;
    } else {
        a.value = text;
    }
    return true;
}
}

bool encodeAnswers(const QString &scale, const Sections &sections, bool submit,
                   Results &results, QString &error)
{
    results.clear();
    const auto &dict = ClinicalDictionary::instance();
    bool core = false;
    QVariantMap values;
    for (auto it = sections.cbegin(); it != sections.cend(); ++it) {
        if (dict.publicScale(it.key()) != scale)
            continue;
        const auto *form = dict.definition(it.key());
        const auto &answers = it.value();
        if (!form) {
            values.insert(answers);
            continue;
        }
        const auto issues = form->validate(answers, submit);
        if (!issues.isEmpty()) {
            error = form->shortName + " · " + issues.first().message;
            return false;
        }
        for (const auto *item : form->allItems()) {
            if (!form->isItemVisible(*item, answers) || !answers.contains(item->code))
                continue;
            const auto value = answers.value(item->code);
            if (item->code == "INTERVIEW_INFORMANT_STATUS" && value == "provided")
                continue;
            if (item->hasAnswer(answers) || value.typeId() == QMetaType::QVariantMap)
                values.insert(item->code, value);
            if (scale == "gds15" && item->hasAnswer(answers))
                values.insert(item->code + "_SCORE", item->scoreOf(answers));
        }
        if (form->hasTotal && form->isComplete(answers))
            values.insert(form->totalCode, form->totalScore(answers));
    }

    // 只遍历发布包白名单。姓名、证件、联系方式及签署信息没有公共落点。
    for (const auto &f : dict.fields.fieldsOf(scale)) {
        const auto code = dict.local(scale, f.fieldCode);
        if (!values.contains(code))
            continue;
        auto raw = values.value(code);
        if (code.endsWith("_BP")) {
            const auto parts = raw.toString().split(QRegularExpression("\\s*[/／]\\s*"));
            if (parts.size() != 2) {
                error = "血压应填写收缩压/舒张压";
                return false;
            }
            raw = parts.at(f.fieldCode.endsWith(".systolic") ? 0 : 1);
        }
        FieldAnswer a;
        if (!toAnswer(f, raw, a)) {
            error = f.label + " 的数值或选项无效";
            return false;
        }
        const auto check = validateAnswer(f, a);
        if (!check.ok) {
            error = f.label + " · " + check.message;
            return false;
        }
        ads::AssessmentResultRow row;
        row.fieldCode = f.fieldCode;
        row.valueType = f.valueType;
        row.purpose = f.purpose;
        row.answerState = answerStateCode(a.state);
        row.optionCode = a.optionCode;
        row.valueJson = a.jsonText();
        results.append(row);
        core |= f.core;
    }
    if (submit && !core) {
        error = "请至少录入一个核心字段或相应的明确缺失原因。";
        return false;
    }
    return true;
}

bool decodeAnswers(const QString &scale, const Results &rows, Sections &sections, QString &error)
{
    const auto &dict = ClinicalDictionary::instance();
    QMap<QString, QString> bloodPressure;
    for (const auto &row : rows) {
        const auto code = dict.local(scale, row.fieldCode);
        const auto page = pageFor(scale, code);
        if (code.isEmpty() || page.isEmpty()) {
            error = "发现未知的临床字段：" + row.fieldCode;
            return false;
        }
        if (row.fieldCode == "total" || code.endsWith("_SCORE"))
            continue;
        QVariant value;
        if (row.answerState != "answered") {
            if (!row.optionCode.isEmpty())
                value = row.optionCode;
            else
                value = QVariantMap{{"missing", row.answerState}};
        } else {
            const auto doc = QJsonDocument::fromJson("[" + row.valueJson.toUtf8() + "]");
            if (doc.array().size() != 1 || doc.array().first().isNull()) {
                error = "无法读取记录：" + row.fieldCode;
                return false;
            }
            value = doc.array().first().toVariant();
            if (row.fieldCode == "a9_2") {
                QStringList codes;
                for (const auto &v : value.toList())
                    codes << (v.toString() == "6" ? "9" : v.toString());
                value = codes.join(',');
            } else if (code.endsWith("_BP")) {
                bloodPressure.insert(row.fieldCode, value.toString());
                continue;
            } else if (scale == "hamd17" || scale == "hama14") {
                value = value.toString();
            }
        }
        sections[page].insert(code, value);
    }
    for (const QString &prefix : {QString("b2_2"), QString("b2_4")}) {
        const auto high = bloodPressure.value(prefix + ".systolic");
        const auto low = bloodPressure.value(prefix + ".diastolic");
        if (high.isEmpty() && low.isEmpty())
            continue;
        if (high.isEmpty() || low.isEmpty()) {
            error = "血压分项不完整，请核对原始记录。";
            return false;
        }
        sections["PAST_HISTORY"].insert(dict.local(scale, prefix + ".systolic"), high + "/" + low);
    }
    if (scale == "structured_interview" && sections.value("STRUCTURED_INTERVIEW").contains("INTERVIEW_INFORMANT_RELATION"))
        sections["STRUCTURED_INTERVIEW"].insert("INTERVIEW_INFORMANT_STATUS", "provided");
    return true;
}
} // namespace clinical
