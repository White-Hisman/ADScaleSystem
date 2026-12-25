#include "app/modulecontext.h"
#include "data/ScaleStore.h"
#include "scales/clinical/ClinicalModulePage.h"
#include "scales/clinical/scaleform/ScaleFormWidget.h"
#include "services/demoservices.h"
#include "ui/patient/PatientFormPage.h"
#include "ui/patient/PatientModuleWindow.h"

#include <QApplication>
#include <QComboBox>
#include <QDebug>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QTabBar>
#include <QTimer>

namespace {
bool click(QWidget *page, const QString &caption)
{
    for (auto *button : page->findChildren<QPushButton *>()) {
        if (button->isVisible() && button->isEnabled() && button->text() == caption) {
            button->click();
            return true;
        }
    }
    return false;
}

void answerDialog(QMessageBox::StandardButton choice)
{
    QTimer::singleShot(0, [choice] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (box && box->button(choice))
            box->button(choice)->click();
    });
}

QVariantMap answersFor(const QString &caseId)
{
    QFile file(":/cases/scdq9_cases.json");
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const auto cases = QJsonDocument::fromJson(file.readAll()).object()["cases"].toArray();
    for (const auto &v : cases)
        if (v.toObject()["id"].toString() == caseId)
            return v.toObject()["answers"].toObject().toVariantMap();
    return {};
}
}

#define REQUIRE(expr) do { if (!(expr)) { qCritical() << "ClinicalHandoff FAIL" << __LINE__ << #expr; return false; } } while (false)

bool runClinicalHandoff()
{
    ads::ModuleContext context;
    auto *patients = new ads::DemoPatientService;
    auto *visits = new ads::DemoVisitService;
    context.registerService<ads::IPatientService>(patients);
    context.registerService<ads::IVisitService>(visits);
    const QString first = "PT-DEMO-0001";
    const auto original = patients->listPatients();
    REQUIRE(!original.isEmpty() && original.first().uuid == first);
    REQUIRE(original.first().hospitalId == "HOSP-DEMO-001");

    // 在 B 的真实新增页面操作，患者与随访使用基线的内存服务。
    PatientModuleWindow patientUi(patients, true);
    patientUi.show();
    patientUi.openCreate();
    auto *form = patientUi.formPage();
    for (auto *edit : form->findChildren<QLineEdit *>()) {
        if (edit->placeholderText().contains("患者姓名")) edit->setText("虚构测试者");
        if (edit->placeholderText().startsWith("手机")) edit->setText("0532-00000000");
    }
    for (auto *combo : form->findChildren<QComboBox *>())
        if (combo->findText("女") >= 0) combo->setCurrentText("女");
    REQUIRE(click(form, "保存"));
    const auto list = patients->listPatients();
    REQUIRE(list.size() == original.size() + 1);
    auto added = list.last();
    REQUIRE(added.name == "虚构测试者" && !added.uuid.isEmpty() && added.uuid != added.localCode);

    // 首次激活时没有随访，不允许回退到第一位患者。
    context.requestActivation("scale-clinical", added.uuid);
    ads::ClinicalModulePage page(&context);
    page.resize(1100, 760);
    page.show();
    QApplication::processEvents();
    auto *picker = page.findChild<QComboBox *>("clinicalVisit");
    auto *status = page.findChild<QLabel *>("clinicalStatus");
    auto *tabs = page.findChild<QTabBar *>();
    auto *stack = page.findChild<QStackedWidget *>();
    auto *recorder = page.findChild<QLineEdit *>("clinicalOperator");
    REQUIRE(picker && tabs && stack && status && recorder);
    REQUIRE(picker->count() == 0 && status->text().contains("尚无可用随访"));
    REQUIRE(!click(&page, "保存草稿"));
    ads::VisitRecord visit;
    visit.uuid = "VISIT-D-TEST";
    visit.patientUuid = added.uuid;
    visit.date = QDate(2026, 1, 16);
    REQUIRE(visits->addVisit(visit).ok);
    REQUIRE(click(&page, "刷新随访"));
    REQUIRE(picker->count() == 1 && picker->currentData() == visit.uuid);
    if (added.hospitalId.isEmpty()) {
        REQUIRE(status->text().contains("缺少医院编码") && !click(&page, "保存草稿"));
        // 只给内存测试记录显式配置测试医院，不在 D 业务代码中推断医院。
        added.hospitalId = "HOSP-DEMO-001";
        REQUIRE(patients->updatePatient(added).ok);
        REQUIRE(click(&page, "刷新随访"));
        qInfo() << "CO-20: missing hospitalId blocked; assigned test hospital via DemoPatientService";
    }
    REQUIRE(stack->isVisible());
    auto earlier = visit;
    earlier.uuid = "VISIT-D-EARLIER";
    earlier.date = visit.date.addDays(-1);
    REQUIRE(visits->addVisit(earlier).ok);
    REQUIRE(click(&page, "刷新随访") && picker->count() == 2);
    picker->setCurrentIndex(picker->findData(earlier.uuid));
    REQUIRE(click(&page, "刷新随访") && picker->currentData() == earlier.uuid);
    context.requestActivation("scale-clinical", first);
    context.requestActivation("scale-clinical", added.uuid);
    REQUIRE(picker->currentData() == visit.uuid);
    for (int i = 0; i < tabs->count(); ++i)
        if (tabs->tabText(i) == "SCD-Q9") tabs->setCurrentIndex(i);
    auto *scd = qobject_cast<clinical::ScaleFormWidget *>(stack->currentWidget());
    REQUIRE(scd && scd->definition().code == "SCD_Q9");
    const auto zero = answersFor("SCD-02");
    const auto half = answersFor("SCD-03");
    REQUIRE(zero.size() == 9 && half.size() == 9);
    scd->setAnswers(zero);
    answerDialog(QMessageBox::Cancel);
    context.requestActivation("scale-clinical", first);
    REQUIRE(context.currentPatientUuid() == added.uuid && picker->currentData() == visit.uuid);
    REQUIRE(scd->answers() == zero);

    ads::ScaleStore sql;
    auto submit = [&](const ads::PatientRecord &patient, const QVariantMap &input, double total) {
        recorder->setText("D-TEST");
        scd->setAnswers(input);
        REQUIRE(scd->isComplete() && scd->totalScore() == total);
        REQUIRE(click(&page, "保存草稿"));
        REQUIRE(click(&page, "重新加载"));
        REQUIRE(scd->answers() == input);
        answerDialog(QMessageBox::Yes);
        REQUIRE(click(&page, "提交") && !click(&page, "保存草稿"));
        int found = 0;
        for (const auto &s : sql.listSessions("scd_q9")) {
            if (s.patientId != patient.uuid) continue;
            ++found;
            REQUIRE(s.hospitalId == patient.hospitalId && s.state == "submitted" && s.revision == 1);
            const auto notes = QJsonDocument::fromJson(s.notes.toUtf8()).object();
            REQUIRE(notes["visit"].toString() == picker->currentData().toString());
            const auto rows = sql.listResults(s.hospitalId, s.responseId);
            REQUIRE(rows.size() == 10);
            for (const auto &row : rows) {
                REQUIRE(row.answerState == "answered");
                if (row.fieldCode == "total")
                    REQUIRE(row.valueJson == QString::number(total));
            }
        }
        REQUIRE(found == 1);
        return true;
    };
    REQUIRE(submit(added, zero, 0));
    context.requestActivation("scale-clinical", first);
    REQUIRE(picker->currentData() == "VISIT-DEMO-0001" && scd->answers().isEmpty());
    REQUIRE(submit(original.first(), half, 4.5));
    context.requestActivation("scale-clinical", added.localCode);
    REQUIRE(picker->count() == 0 && !stack->isVisible() && !click(&page, "保存草稿"));
    context.requestActivation("scale-clinical", added.uuid);
    REQUIRE(scd->answers() == zero && scd->totalScore() == 0);
    context.requestActivation("scale-clinical", first);
    REQUIRE(scd->answers() == half && scd->totalScore() == 4.5);
    REQUIRE(click(&page, "全部患者") && picker->count() >= 2 && context.currentPatientUuid().isEmpty());
    qInfo() << "PASS CO-18/20/21 (demo services + ScaleStore), SCD-02=0, SCD-03=4.5";
    return true;
}
