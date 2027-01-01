#include "app/modulecontext.h"
#include "roles/RoleVisitService.h"
#include "services/SqlPatientService.h"
#include "scales/neuropsych/common/NeuropsychModulePage.h"
#include "scales/neuropsych/common/NeuropsychScalePage.h"
#include "scales/clinical/ClinicalModulePage.h"
#include <QTabBar>
#include <QFontDatabase>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <cstdio>
#include "RoleDb.h"
#include "DemoSeedData.h"
#include "ResultExchange.h"
#include "ScaleFormDialog.h"
#include "data/DbConnection.h"
#include "data/ScaleStore.h"
#include "ui/forms/PagedForm.h"
#include "ui/forms/FieldEditors.h"
#include "ui/forms/FormWidgets.h"
#include "ThemeEngine.h"
#include "LoginPage.h"
#include "DoctorShell.h"
#include "PatientShell.h"
#include <QLabel>
#include <QMessageBox>
#include <QTimer>
#include <QApplication>
#include <QComboBox>
#include <QTemporaryDir>
#include <QSqlQuery>
#include <QRadioButton>
#include <QTest>

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "FAIL line %d %s %s\n", __LINE__, #condition, qPrintable(err)); return 1; } } while (false)

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    if (QFile::exists("C:/Windows/Fonts/msyh.ttc"))
        QFontDatabase::addApplicationFont("C:/Windows/Fonts/msyh.ttc");
    theme::apply(&app, theme::Mode::Light);
    QTemporaryDir temp;
    QString err;
    CHECK(temp.isValid());
    RoleDb db;
    const auto file = temp.filePath("test.sqlite");
    CHECK(db.initialize(file, &err));
    RoleDb::User admin;
    CHECK(db.authenticate("HOSP-BOOTSTRAP", "admin", "admin123", &admin, &err));
    const bool entryOnly = app.arguments().contains("--entry-only");
    if (!entryOnly) {
        LoginPage login(&db);
        login.setAttribute(Qt::WA_DontShowOnScreen);
        login.show();
        auto *tab = login.findChild<QTabWidget *>()->widget(0);
        const auto edits = tab->findChildren<QLineEdit *>();
        CHECK(edits.size() >= 2);
        edits.at(0)->setText("admin");
        edits.at(1)->setText("admin123");
        int successes = 0;
        QObject::connect(&login, &LoginPage::doctorLoginSucceeded, &login, [&](auto) { ++successes; });
        QTest::keyClick(edits.at(1), Qt::Key_Return);
        CHECK(!tab->isEnabled());
        CHECK(QTest::qWaitFor([&] { return successes == 1; }, 15000));
    }
    db.beginStaffSession(admin);
    DemoSeedData::Result seed;
    CHECK(DemoSeedData::load(db, &seed, &err));
    const auto sample = temp.filePath("demo.sqlite");
    CHECK(db.createExternalSample(sample, &err));
    CHECK(QFileInfo(sample).size() > 0);
    CHECK(!db.createExternalSample(sample, &err));
    CHECK(db.fillCodes().size() == 6);
    const auto all = db.fillCodes();
    const auto first = all.first();
    RoleDb::User doctor;
    doctor.role = "doctor";
    doctor.account = "doctor-test";
    doctor.hospitalCode = first.hospitalCode;
    db.beginStaffSession(doctor);
    if (!entryOnly) {
        CHECK(db.patients().size() == 1 && db.visits().size() == 1);
        CHECK(db.fillCodes().size() == 2 && db.users().isEmpty());
        for (const auto &fc : all)
            if (fc.hospitalCode != doctor.hospitalCode) {
                CHECK(!db.canAccessTask(fc));
                CHECK(!db.addVisit(fc.patientUuid, QDate::currentDate(), 2, "test", &err));
            }
        CHECK(!db.backupDatabase(temp.filePath("forbidden.sqlite"), &err));
    }
    auto patient = db.patientInfo(first.patientUuid);
    db.endSession();
    {
        LoginPage login(&db);
        auto *tabs = login.findChild<QTabWidget *>();
        tabs->setCurrentIndex(1);
        auto *id = tabs->currentWidget()->findChild<QLineEdit *>();
        CHECK(id);
        id->setText(patient.idCard);
        int entries = 0;
        QObject::connect(&login, &LoginPage::patientLoginSucceeded, &login, [&](auto info) {
            if (info.uuid == first.patientUuid) ++entries;
        });
        QTest::keyClick(id, Qt::Key_Return);
        CHECK(!tabs->isEnabled());
        CHECK(QTest::qWaitFor([&] { return entries == 1; }, 2000));
        db.beginPatientSession(patient);
        PatientShell shell(&db);
        shell.setPatient(patient);
        auto *pages = shell.findChild<QStackedWidget *>("contentArea");
        CHECK(pages && pages->currentIndex() == 1);
    }
    db.beginStaffSession(doctor);
    CHECK(patient.uuid == first.patientUuid);
    {
        ads::ModuleContext context;
        context.setProperty("staffHospital", doctor.hospitalCode);
        context.setProperty("staffAccount", doctor.account);
        context.registerService<ads::IPatientService>(new ads::SqlPatientService(&context));
        context.registerService<ads::IVisitService>(new ads::RoleVisitService(&context));
        DoctorShell shell(&db, doctor);
        CHECK(shell.pageCount() == 6);
        shell.setAttribute(Qt::WA_DontShowOnScreen);
        auto *clinical = new ads::ClinicalModulePage(&context);
        auto *neuro = new ads::neuropsych::NeuropsychModulePage(&context);
        shell.addModulePage("临床资料与量表", clinical);
        shell.addModulePage("神经心理量表", neuro);
        shell.resize(1100, 700);
        shell.show();
        if (entryOnly) {
            shell.showPage(7);
            auto *page = neuro->openScale("mmse");
            CHECK(page);
            for (auto *box : page->findChildren<QComboBox *>()) {
                const int index = box->findData(patient.uuid);
                if (index < 0) continue;
                box->setCurrentIndex(index);
                emit box->activated(index);
                break;
            }
            CHECK(page->patientId() == patient.uuid);
            auto *form = page->form();
            auto *item = form->rowOf("score_01");
            CHECK(item);
            auto *correct = item->findChild<QRadioButton *>();
            CHECK(correct);
            correct->click();
            app.processEvents();
            bool thirtyItems = false;
            for (auto *label : form->progress()->findChildren<QLabel *>())
                thirtyItems |= label->text().contains("共 30");
            CHECK(thirtyItems);
            if (qEnvironmentVariableIsSet("ADS_TEST_SCREENSHOTS"))
                CHECK(shell.grab().save("mmse-entry.png"));
            QTimer::singleShot(0, [] {
                if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
                    box->button(QMessageBox::Cancel)->click();
            });
            CHECK(!shell.confirmExitForms());
            CHECK(item->answer().collected);
            std::puts("PASS: sample creation, patient entry, MMSE 30 items, cancel before leaving");
            return 0;
        }
        shell.showPage(6);
        auto *tabs = clinical->findChild<QTabBar *>();
        if (tabs) tabs->setCurrentIndex(3);
        app.processEvents();
        for (auto *option : clinical->findChildren<QRadioButton *>()) {
            if (option->isVisible() && option->text() == "是") {
                QTest::mouseClick(option, Qt::LeftButton);
                CHECK(option->isChecked());
                break;
            }
        }
        app.processEvents();
        if (qEnvironmentVariableIsSet("ADS_TEST_SCREENSHOTS")) shell.grab().save("clinical.png");
        shell.showPage(7);
        for (const auto &code : QStringList{"adas_cog","cdr","mmse"}) {
            auto *page = neuro->openScale(code);
            CHECK(page && page->patientId().isEmpty());
            auto *form = page->form();
            for (auto *box : page->findChildren<QComboBox *>()) {
                if (box->findData(first.patientUuid) < 0) continue;
                CHECK(box->count() == 2);
                box->setCurrentIndex(1);
                emit box->activated(1);
                break;
            }
            CHECK(page->patientId() == first.patientUuid);
            form->goToPage(form->pageCount()-1);
            app.processEvents();
            CHECK(form->navigator()->isVisible() && form->navigator()->height() < 75);
            CHECK(form->navigator()->mapTo(form, QPoint(0,form->navigator()->height())).y()
                <= form->actionBar()->mapTo(form, QPoint()).y());
            form->goToPage(0);
            app.processEvents();
            if (qEnvironmentVariableIsSet("ADS_TEST_SCREENSHOTS")) shell.grab().save("workstation-"+code+".png");
        }
    }
    for (const QString scale : {"mmse","psqi","npi","ess","faq"}) {
        db.beginStaffSession(doctor);
        QString code;
        const bool mmse = scale == "mmse";
        CHECK(db.createFillCode(first.hospitalCode, first.patientUuid, first.visitUuid, scale,
                mmse ? "clinician" : "self", doctor.account, &code, &err));
        RoleDb::FillCode task;
        for (const auto &fc : db.fillCodes()) if (fc.code == code) task = fc;
        CHECK(db.canAccessTask(task, true));
        db.beginPatientSession(patient);
        CHECK(db.canAccessTask(task, true) != mmse);
        for (const auto &fc : db.tasksForPatient(patient.uuid)) CHECK(fc.respondentHint != "clinician");
        if (mmse || scale == "npi") db.beginStaffSession(doctor);
        ScaleAnswerSheet sheet(db.dictionary().fieldsOf(scale));
        auto answer = [&](QString field, QJsonValue value) {
            FieldAnswer a;
            a.fieldCode = field;
            a.collected = true;
            a.value = value;
            sheet.setAnswerAt(sheet.indexOf(field), a);
        };
        const QString who = mmse ? "clinician" : scale == "npi" ? "informant" : "patient";
        CHECK(!db.saveTask(task, sheet, who, "配偶", true, &err));
        if (mmse) {
            for (int i=1; i<=30; ++i) answer(QString("score_%1").arg(i,2,10,QChar('0')), i%2);
        } else if (scale == "psqi") answer("q2", 0);
        else if (scale == "npi") answer("symptoms[q1].present", "0");
        else if (scale == "ess") answer("situations[q1].response", "0");
        else answer("q1", "0");
        CHECK(db.saveTask(task, sheet, who, "配偶", false, &err));
        task.sessionState = "draft";
        ScaleFormDialog dialog(&db, task, mmse || scale=="npi" ? doctor.account : QString());
        dialog.setAttribute(Qt::WA_DontShowOnScreen);
        dialog.show();
        app.processEvents();
        auto *form = dialog.findChild<PagedFormView *>();
        CHECK(form && form->isEnabled() && form->sheet()->hasCoreAnswer());
        CHECK(form->navigator()->height() < 75);
        if (mmse) {
            CHECK(form->findChildren<QRadioButton *>().size() == 60);
            CHECK(form->sheet()->answerAt(30).value.toInt() == 15);
        }
        if (scale == "psqi") {
            auto *duration = form->rowOf("q4");
            CHECK(duration);
            const auto spins = duration->findChildren<QSpinBox *>();
            for (auto *spin : spins) {
                if (spin->suffix().contains("小时")) spin->setValue(7);
                if (spin->suffix().contains("分钟")) spin->setValue(30);
            }
            CHECK(duration->answer().value.toInt() == 27000);
            sheet = *form->sheet();
        }
        if (scale == "npi") CHECK(form->rowOf("symptoms[q1].frequency")->isHidden());
        if (qEnvironmentVariableIsSet("ADS_TEST_SCREENSHOTS"))
            dialog.grab().save(scale + ".png");
        if (mmse) {
            auto *firstItem = form->rowOf("score_01");
            const auto options = firstItem->findChildren<QRadioButton *>();
            CHECK(options.size() == 2);
            QTest::mouseClick(options.last(), Qt::LeftButton);
            CHECK(form->sheet()->answerAt(30).value.toInt() == 14);
            QTest::mouseClick(options.first(), Qt::LeftButton);
            CHECK(form->sheet()->answerAt(30).value.toInt() == 15);
            theme::apply(&app, theme::Mode::Dark);
            dialog.resize(820, 610);
            app.processEvents();
            if (qEnvironmentVariableIsSet("ADS_TEST_SCREENSHOTS")) dialog.grab().save("dark.png");
            theme::apply(&app, theme::Mode::Light);
            form->clearCurrentPage();
            CHECK(!form->sheet()->isCollected(30));
        }
        if (scale == "ess") {
            QSqlQuery trigger(ads::DbConnection::instance().database());
            CHECK(trigger.exec("CREATE TEMP TRIGGER fail_party BEFORE INSERT ON main.t_response_party "
                              "BEGIN SELECT RAISE(ABORT,'test_party_rollback'); END"));
            CHECK(!db.saveTask(task, sheet, who, "配偶", true, &err));
            CHECK(err.contains("test_party_rollback"));
            CHECK(trigger.exec("DROP TRIGGER temp.fail_party"));
            CHECK(ads::ScaleStore().loadSession(task.hospitalCode, RoleDb::responseIdFor(task)).state == "draft");
            CHECK(db.canAccessTask(task, true));
        }
        CHECK(db.saveTask(task, sheet, who, "配偶", true, &err));
        CHECK(!db.canAccessTask(task, true));
        RoleDb::ResponseDetail detail;
        CHECK(db.responseDetail(task, &detail, &err));
        CHECK(detail.respondentType == who);
        if (scale == "npi") CHECK(detail.operatorType == "doctor" && detail.respondentRelation == "配偶");
        if (mmse) CHECK(detail.evaluatorId == doctor.account);
    }
    db.beginStaffSession(admin);
    const auto backup = temp.filePath("saved.sqlite");
    CHECK(db.backupDatabase(backup, &err));
    CHECK(!db.backupDatabase(backup, &err));
    CHECK(!db.createExternalSample(backup, &err));
    CHECK(db.addHospital("TEST-NEW", "示例医院", {}, &err));
    const auto count = db.hospitals().size();
    QString copy;
    QFile invalid(temp.filePath("invalid.sqlite"));
    CHECK(invalid.open(QIODevice::WriteOnly));
    invalid.write("invalid");
    invalid.close();
    CHECK(!db.restoreDatabase(invalid.fileName(), &copy, &err));
    CHECK(db.hospitals().size() == count);
    QSqlQuery trigger(ads::DbConnection::instance().database());
    CHECK(trigger.exec("CREATE TEMP TRIGGER fail_restore BEFORE INSERT ON main.t_user "
                       "BEGIN SELECT RAISE(ABORT,'test_restore_rollback'); END"));
    CHECK(!db.restoreDatabase(backup, &copy, &err));
    CHECK(err.contains("test_restore_rollback"));
    CHECK(db.hospitals().size() == count);
    CHECK(trigger.exec("DROP TRIGGER temp.fail_restore"));
    CHECK(db.restoreDatabase(backup, &copy, &err));
    CHECK(QFile::exists(copy) && db.hospitals().size() == count-1 && db.fillCodes().size() == 11);
    ResultExchange::Stats stats;
    QString report;
    CHECK(ResultExchange(file).verify(&stats, &report, &err));
    qInfo().noquote() << report;
    CHECK(stats.verifyIssues == 0);
    ads::DbConnection::instance().close();
    std::puts("RoleWorkflowTest PASS: 5 forms, 3 hospitals, snapshot restore, verifyIssues=0");
    return 0;
}
