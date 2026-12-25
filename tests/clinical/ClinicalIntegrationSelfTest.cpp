#include "app/modulecontext.h"
#include "data/DbConnection.h"
#include "data/ScaleStore.h"
#include "scales/clinical/ClinicalAnswers.h"
#include "scales/clinical/ClinicalDictionary.h"
#include "scales/clinical/ClinicalModulePage.h"
#include "scales/clinical/ClinicalRecordStore.h"
#include "scales/clinical/scaleform/ScaleFormWidget.h"
#include "services/demoservices.h"
#include "ui/forms/AnswerValue.h"

#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QPushButton>
#include <QRadioButton>
#include <QMessageBox>
#include <QLineEdit>
#include <QTimer>
#include <QScopeGuard>
#include <QStackedWidget>
#include <QTabBar>
#include <QTemporaryDir>

using namespace clinical;

namespace {
QString error;
int checks = 0;
#define CHECK(condition) do { ++checks; if (!(condition)) { \
    qCritical().noquote() << "FAIL" << __LINE__ << #condition << error; return 1; } } while (false)

QVariantMap sample(const ScaleDefinition &form)
{
    QVariantMap answers;
    for (const auto *item : form.allItems()) {
        if (!form.isItemVisible(*item, answers))
            continue;
        auto &v = answers[item->code];
        switch (item->type) {
        case ScaleItemType::SingleChoice:
            v = item->options.first().code;
            break;
        case ScaleItemType::Number: v = 0; break;
        case ScaleItemType::Text: v = item->code.endsWith("_BP") ? "120/80" : "模拟记录"; break;
        case ScaleItemType::Date: v = "2027-01-12"; break;
        case ScaleItemType::MultiChoice: break;
        }
        if (item->code == "PAST_B12_MRI_CONTRA") v = "2";
        if (item->code == "INTERVIEW_INFORMANT_RELATION") v = "other";
    }
    return answers;
}

QVariantMap general()
{
    QVariantMap answers;
    const auto &dict = ClinicalDictionary::instance();
    for (const auto &field : dict.fields.fieldsOf("baseline_profile")) {
        const auto code = dict.local("baseline_profile", field.fieldCode);
        if (code.startsWith("GENERAL_"))
            answers[code] = field.valueType == "text" ? QVariant("示例") : QVariant(1);
    }
    answers["GENERAL_NAME"] = "虚构样本";
    answers["GENERAL_PHONE1"] = "10000000000";
    answers["GENERAL_A4_HEIGHT"] = 170;
    answers["GENERAL_A5_WEIGHT"] = 65;
    answers["GENERAL_A7_OCCUPATION"] = 5;
    answers["GENERAL_A9_1_LIVING"] = 2;
    answers["GENERAL_A9_2_CORESIDENTS"] = "9";
    answers["GENERAL_A3_BIRTH_DATE"] = "1962-01-10";
    answers["GENERAL_START_DATE"] = "2026-01-12";
    return answers;
}
}

bool runClinicalHandoff();

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    const bool phase6 = app.arguments().contains("--phase6");
    auto args = app.arguments().mid(1);
    args.removeAll("--phase6");
    CHECK(args.size() <= 1);
    const auto path = args.isEmpty() ? tmp.filePath("sample.sqlite") : args.first();
    CHECK(!QFileInfo::exists(path)); // 自测绝不覆盖现有库
    auto &db = ads::DbConnection::instance();
    CHECK(db.open(path));
    const auto closeDatabase = qScopeGuard([&db] { db.close(); });
    ads::ScaleStore sql;
    CHECK(sql.installUnifiedSchema(&error));
    const auto &dict = ClinicalDictionary::instance();
    error = dict.error;
    CHECK(error.isEmpty());
    CHECK(dict.forms.size() == 10);
    const auto *lab = dict.fields.field("exam_diagnosis", "g1");
    CHECK(lab);
    CHECK(publicAnswerState(ads::AnswerStatus::Unfilled, *lab, {}).isEmpty());
    CHECK(publicAnswerState(ads::AnswerStatus::NotApplicable, *lab, {}) == "not_applicable");
    CHECK(publicAnswerState(ads::AnswerStatus::NotExamined, *lab, {}) == "not_checked");
    CHECK(publicAnswerState(ads::AnswerStatus::Valid, *lab, "2") == "answered");
    CHECK(publicAnswerState(ads::AnswerStatus::Valid, *lab, "3") == "not_checked");
    ads::ModuleContext context;
    context.registerService<ads::IPatientService>(new ads::DemoPatientService);
    context.registerService<ads::IVisitService>(new ads::DemoVisitService);
    ads::ClinicalModulePage host(&context);
    host.resize(1100, 760);
    host.show();
    app.processEvents();
    auto *tabs = host.findChild<QTabBar *>();
    auto *stack = host.findChild<QStackedWidget *>();
    CHECK(tabs && tabs->count() == 11 && stack && stack->isVisible());
    ClinicalRecordStore store;
    auto key = [](const QString &page) {
        return ClinicalRecordKey{"TEST-SITE", "PT-FICTION", "VISIT-01", page, 1, QDate(2026, 1, 12)};
    };
    int index = 0;
    for (const auto &form : dict.forms) {
        tabs->setCurrentIndex(++index);
        app.processEvents();
        auto *widget = qobject_cast<ScaleFormWidget *>(stack->currentWidget());
        CHECK(widget && widget->isVisible() && widget->definition().code == form.code);
        const QSignalBlocker blockProgrammaticEdits(widget);
        auto answers = sample(form);
        if (form.code == "EXAM_DIAGNOSIS") {
            CHECK(form.allItems().size() == 27);
            widget->setAnswers({{"BIO_I1_MRI_DONE", "1"}, {"BIO_I1_1_HIPPOCAMPAL_ATROPHY", "1"}});
            CHECK(widget->showIssues(widget->validate(true)) > 0);
            widget->setAnswers({{"BIO_I1_MRI_DONE", "2"}, {"BIO_I1_1_HIPPOCAMPAL_ATROPHY", "1"}});
            CHECK(!widget->answers().contains("BIO_I1_1_HIPPOCAMPAL_ATROPHY"));
            answers["LAB_G1_SYPHILIS"] = "3";
        } else if (form.code == "STRUCTURED_INTERVIEW") {
            CHECK(form.allItems().size() == 56);
            answers["INTERVIEW_PATIENT_LANGUAGE_MONTHS"] = QVariantMap{{"missing", "na"}};
            answers["INTERVIEW_PATIENT_ATTENTION_MONTHS"] = QVariantMap{{"missing", "blank"}};
        } else if (form.code == "SCENARIO") {
            CHECK(form.allItems().size() == 6 && form.validate({}, true).size() >= 6);
        } else if (form.code == "SCD_Q9") {
            answers["SCD_Q9_4"] = "2";
        }
        widget->setAnswers(answers);
        const auto issues = widget->validate(true);
        if (!issues.isEmpty()) error = issues.first().message;
        CHECK(issues.isEmpty());
        ClinicalRecord record;
        const auto k = key(form.code);
        CHECK(store.load(k, record, error));
        record.answers = widget->answers();
        record.operatorId = "test-operator";
        record.assessor = "test-evaluator";
        record.respondent = "0";
        record.version = "v1.0.0";
        const auto scale = dict.publicScale(form.code);
        CHECK(store.save(k, record, false, error));
        const auto sessions = sql.listSessions(scale);
        CHECK(sessions.size() == 1 && sessions.first().state == "draft");
        const auto id = sessions.first().responseId;
        CHECK(sql.getResponse(k.hospitalId, id).responseId.isEmpty());
        ClinicalRecord restored;
        CHECK(store.load(k, restored, error));
        CHECK(restored.answers == widget->answers());
        if (scale == "baseline_profile")
            continue;
        CHECK(store.save(k, restored, true, error));
        CHECK(restored.submitted.isValid());
        CHECK(sql.loadDraftResults(k.hospitalId, id).isEmpty());
        CHECK(!store.save(k, record, false, error));
        CHECK(store.load(k, restored, error) && restored.answers == widget->answers());
        const auto rows = sql.listResults(k.hospitalId, id);
        CHECK(!rows.isEmpty());
        if (scale == "gds15") CHECK(rows.size() == 31 && restored.total == 10.0);
        if (scale == "scd_q9") CHECK(restored.total == 8.5);
        if (scale == "hamd17") {
            CHECK(restored.total == 0.0);
            auto second = k;
            second.slot = 2;
            record.updated = {};
            CHECK(store.save(second, record, true, error));
            CHECK(sql.listSessions(scale).size() == 2);
        }
        if (scale == "exam_diagnosis") {
            CHECK(rows.size() == 27);
            for (const auto &r : rows)
                if (r.fieldCode == "g1")
                    CHECK(r.answerState == "not_checked" && r.optionCode == "3" && r.valueJson.isEmpty());
        }
    }
    const auto k = key("GENERAL");
    ClinicalRecord record;
    CHECK(store.load(k, record, error));
    record.operatorId = "test-operator";
    record.version = "v1.0.0";
    record.answers = general();
    CHECK(store.save(k, record, false, error));
    CHECK(store.save(k, record, true, error));
    CHECK(record.answers.value("GENERAL_NAME") == "虚构样本");
    const auto session = sql.listSessions("baseline_profile").first();
    const auto results = sql.listResults(k.hospitalId, session.responseId);
    CHECK(results.size() == 94);
    for (const auto &r : results) {
        CHECK(!r.valueJson.contains("虚构样本") && !r.valueJson.contains("10000000000"));
        if (r.fieldCode == "a9_2") CHECK(r.valueJson == "[\"6\"]" && r.answerState == "answered");
        if (r.fieldCode == "b2_2.systolic") CHECK(r.valueJson == "120");
    }
    CHECK(sql.listSessions().size() == 10);
    // 用实际按钮走一遍无知情者分支，覆盖与关系/观察互斥的第 260 个字段。
    auto *interview = qobject_cast<ScaleFormWidget *>(stack->currentWidget());
    CHECK(interview && interview->definition().code == "STRUCTURED_INTERVIEW");
    auto pick = [&](const QString &field, const QString &value) {
        auto *anchor = interview->itemAnchor(field);
        if (!anchor) return false;
        for (auto *button : anchor->findChildren<QRadioButton *>()) {
            if (button->property("code").toString() == value) {
                button->click();
                return true;
            }
        }
        return false;
    };
    CHECK(pick("INTERVIEW_INFORMANT_STATUS", "no_informant"));
    CHECK(!interview->answers().contains("INTERVIEW_INFORMANT_RELATION"));
    CHECK(!interview->answers().contains("INTERVIEW_INFORMANT_MEMORY_DECLINE"));
    auto *operatorEdit = host.findChild<QLineEdit *>("clinicalOperator");
    CHECK(operatorEdit);
    operatorEdit->setText("UI-TEST");
    auto action = [&](const QString &label) {
        for (auto *button : host.findChildren<QPushButton *>()) {
            if (button->text() == label && button->isVisible() && button->isEnabled()) {
                button->click();
                return true;
            }
        }
        return false;
    };
    CHECK(action("保存草稿"));
    CHECK(action("重新加载"));
    CHECK(interview->answers().value("INTERVIEW_INFORMANT_STATUS") == "no_informant");
    QTimer::singleShot(0, [] {
        if (auto *dialog = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
            dialog->button(QMessageBox::Yes)->click();
    });
    CHECK(action("提交"));
    CHECK(!action("保存草稿"));
    const auto interviews = sql.listSessions("structured_interview");
    CHECK(interviews.size() == 2 && interviews.first().state == "submitted");
    CHECK(sql.listSessions().size() == 11);
    QSet<QString> coverage;
    for (const auto &s : sql.listSessions())
        for (const auto &r : sql.listResults(s.hospitalId, s.responseId))
            coverage.insert(s.scaleCode + "/" + r.fieldCode);
    CHECK(coverage.size() == 260);
    for (const auto state : explicitMissingStates()) {
        Results rows;
        QVariantMap missing{{"missing", answerStateCode(state)}};
        Sections sections{{"PRESENT_ILLNESS", {{"HISTORY_CHIEF_COMPLAINT", missing}}}};
        CHECK(encodeAnswers("present_illness", sections, true, rows, error));
        CHECK(rows.size() == 1 && rows.first().valueJson.isEmpty()
              && rows.first().answerState == answerStateCode(state));
    }
    if (phase6) {
        CHECK(runClinicalHandoff());
        CHECK(sql.listSessions().size() == 13);
        qInfo() << "PASS" << checks << "checks / 11 tabs / 9 scales / 13 submissions / 260 fields" << path;
        return 0;
    }
    qInfo() << "PASS" << checks << "checks / 11 tabs / 9 scales / 11 submissions / 260 fields" << path;
    return 0;
}
