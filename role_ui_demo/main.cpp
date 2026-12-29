#include "DemoDb.h"
#include "DoctorShell.h"
#include "LoginPage.h"
#include "PatientShell.h"
#include "ResponseDialog.h"
#include "ShellUtil.h"
#include "ThemeEngine.h"

#include "data/DbConnection.h"

#include <QApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSqlQuery>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

namespace {

// 身份证号脱敏显示：保留前 6 位与后 4 位。
QString maskIdCard(const QString &idCard)
{
    if (idCard.size() < 10) {
        return idCard;
    }
    return idCard.left(6) + QStringLiteral("********") + idCard.right(4);
}

} // namespace

// 演示主窗口（B 风格：白色顶栏 + 内容区），登录后进入医生工作站或患者填表端。
class DemoWindow : public QWidget
{
    Q_OBJECT

public:
    explicit DemoWindow(DemoDb *db)
        : m_db(db)
    {
        setObjectName(QStringLiteral("contentArea"));
        setWindowTitle(QStringLiteral("认知障碍评估工作站 — 角色界面演示（接真实数据层）"));
        resize(1280, 800);
        setMinimumSize(1024, 660);

        auto *rootLayout = new QVBoxLayout(this);
        rootLayout->setContentsMargins(0, 0, 0, 0);
        rootLayout->setSpacing(0);

        // 白色顶栏（B 的 QFrame#topBar）
        m_topBar = new QFrame(this);
        m_topBar->setObjectName(QStringLiteral("topBar"));
        m_topBar->setFixedHeight(56);   // Theme::Size::TopBarHeight
        auto *topLayout = new QHBoxLayout(m_topBar);
        topLayout->setContentsMargins(20, 0, 20, 0);
        m_topTitle = new QLabel(QStringLiteral("认知障碍评估工作站"), m_topBar);
        m_topTitle->setObjectName(QStringLiteral("pageTitle"));
        topLayout->addWidget(m_topTitle);
        topLayout->addStretch(1);
        m_identityChip = new QLabel(m_topBar);
        m_identityChip->setObjectName(QStringLiteral("typeBadge"));
        topLayout->addWidget(m_identityChip);

        // 深浅色切换（Radix Colors 提供了成对的 light/dark 色阶）
        m_themeButton = new QPushButton(QStringLiteral("深色"), m_topBar);
        m_themeButton->setProperty("compact", true);
        m_themeButton->setToolTip(QStringLiteral("切换浅色 / 深色主题"));
        connect(m_themeButton, &QPushButton::clicked, this, &DemoWindow::toggleTheme);
        topLayout->addWidget(m_themeButton);

        m_logoutButton = new QPushButton(QStringLiteral("退出登录"), m_topBar);
        m_logoutButton->setProperty("compact", true);
        connect(m_logoutButton, &QPushButton::clicked, this, &DemoWindow::confirmLogout);
        topLayout->addWidget(m_logoutButton);
        rootLayout->addWidget(m_topBar);

        m_stack = new QStackedWidget(this);
        m_stack->setObjectName(QStringLiteral("contentArea"));
        rootLayout->addWidget(m_stack, 1);

        m_loginPage = new LoginPage(m_db, this);
        connect(m_loginPage, &LoginPage::doctorLoginSucceeded,
                this, &DemoWindow::enterDoctor);
        connect(m_loginPage, &LoginPage::patientLoginSucceeded,
                this, &DemoWindow::enterPatient);
        m_stack->addWidget(m_loginPage);

        showLogin();
    }

    void showLogin()
    {
        m_topBar->setVisible(false);
        m_stack->setCurrentWidget(m_loginPage);
        setWindowTitle(QStringLiteral("登录 — 认知障碍评估工作站"));
    }

    // 退出登录前二次确认：患者端可能正在填表，误点会丢失未保存的作答。
    void confirmLogout()
    {
        const bool isPatient = m_stack->currentWidget() == m_patientShell && m_patientShell;
        const QString detail = isPatient
            ? QStringLiteral("当前正在填表，未保存的作答会丢失。\n已保存的草稿不受影响，凭同一身份证号可继续填写。")
            : QStringLiteral("未提交的草稿会保留在本地，下次登录后可继续填写。");

        const auto answer = QMessageBox::question(
            this, QStringLiteral("确认退出登录"),
            QStringLiteral("%1\n\n确定要退出当前账号吗？").arg(detail),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) {
            return;
        }
        showLogin();
    }

    void enterDoctor(const DemoDb::User &user)
    {
        if (m_doctorShell) {
            m_stack->removeWidget(m_doctorShell);
            delete m_doctorShell;
        }
        m_doctorShell = new DoctorShell(m_db, user, this);
        m_stack->addWidget(m_doctorShell);

        m_topBar->setVisible(true);
        m_topTitle->setText(QStringLiteral("认知障碍评估工作站 · %1").arg(user.hospitalName));
        m_identityChip->setText(QStringLiteral("医生 · %1（%2）").arg(user.displayName, user.account));
        m_stack->setCurrentWidget(m_doctorShell);
        setWindowTitle(QStringLiteral("医生工作站 — 认知障碍评估工作站"));
    }

    void enterPatient(const DemoDb::PatientInfo &info)
    {
        if (!m_patientShell) {
            m_patientShell = new PatientShell(m_db, this);
            connect(m_patientShell, &PatientShell::submitted, this,
                    [this](const QString &scaleTitle, const QString &respondent) {
                        QMessageBox::information(
                            this, QStringLiteral("已提交"),
                            QStringLiteral("《%1》已写入统一结果表，答案提供者记录为：%2。\n"
                                           "医生工作台的待办状态会变为“已提交”，审计日志同步留痕。")
                                .arg(scaleTitle, respondent));
                    });
            m_stack->addWidget(m_patientShell);
        }
        m_patientShell->setPatient(info);

        m_topBar->setVisible(true);
        m_topTitle->setText(QStringLiteral("认知障碍评估工作站 · %1").arg(info.hospitalName));
        m_identityChip->setText(QStringLiteral("患者 · %1（%2）")
                                    .arg(info.name, maskIdCard(info.idCard)));
        m_stack->setCurrentWidget(m_patientShell);
        setWindowTitle(QStringLiteral("患者 / 家属填表 — 认知障碍评估工作站"));
    }

    // ---- 截图支持 ----
    void captureAll(const QString &outDir)
    {
        struct Shot {
            const char *fileName;
            std::function<void()> apply;
        };
        const QVector<Shot> shots = {
            {"01_login", [this] {
                 showLogin();
                 m_loginPage->showPatientTab();
             }},
            {"02_doctor_workbench", [this] { enterDoctor(m_demoUser); }},
            {"03_doctor_patients", [this] {
                 enterDoctor(m_demoUser);
                 m_doctorShell->showPage(1);
             }},
            {"04_doctor_visits", [this] {
                 enterDoctor(m_demoUser);
                 m_doctorShell->showPage(2);
             }},
            {"05_doctor_tasks", [this] {
                 enterDoctor(m_demoUser);
                 m_doctorShell->showPage(3);
             }},
            {"06_doctor_query", [this] {
                 enterDoctor(m_demoUser);
                 m_doctorShell->showPage(4);
             }},
            {"07_doctor_stats", [this] {
                 enterDoctor(m_demoUser);
                 m_doctorShell->showPage(5);
             }},
            {"08_doctor_hospitals", [this] {
                 enterDoctor(m_demoUser);
                 m_doctorShell->showPage(6);
             }},
            {"09_doctor_accounts_audit", [this] {
                 enterDoctor(m_demoUser);
                 m_doctorShell->showPage(7);
             }},
            {"10_doctor_merge", [this] {
                 enterDoctor(m_demoUser);
                 m_doctorShell->showPage(8);
                 m_doctorShell->runMergeForDemo();
             }},
            {"11_doctor_settings", [this] {
                 enterDoctor(m_demoUser);
                 m_doctorShell->showPage(9);
             }},
            {"12_patient_info", [this] {
                 enterPatient(m_demoPatient);
                 m_patientShell->showPage(0);
             }},
            {"13_patient_tasks", [this] {
                 enterPatient(m_demoPatient);
                 m_patientShell->showPage(1);
             }},
            {"14_patient_who", [this] {
                 enterPatient(m_demoPatient);
                 m_patientShell->showPage(1);
                 m_patientShell->openFirstPendingTask();
             }},
            {"15_patient_form", [this] {
                 enterPatient(m_demoPatient);
                 m_patientShell->showPage(1);
                 m_patientShell->openFirstPendingTask();
                 m_patientShell->showStep(2);
             }},
        };
        for (const Shot &shot : shots) {
            shot.apply();
            qApp->processEvents();
            qApp->processEvents();
            const QString path = outDir + QLatin1Char('/') + QLatin1String(shot.fileName)
                                 + QStringLiteral(".png");
            grab().save(path);
            qInfo() << "saved" << path;
        }
        captureResponseDialog(outDir, QString());
        captureCalendar(outDir, QString());

        // 深色模式再导一组，便于对比。
        theme::apply(qApp, theme::Mode::Dark);
        m_themeButton->setText(QStringLiteral("浅色"));
        for (const Shot &shot : shots) {
            shot.apply();
            qApp->processEvents();
            qApp->processEvents();
            const QString path = outDir + QStringLiteral("/dark_")
                                 + QLatin1String(shot.fileName) + QStringLiteral(".png");
            grab().save(path);
            qInfo() << "saved" << path;
        }
        captureResponseDialog(outDir, QStringLiteral("dark_"));
        captureCalendar(outDir, QStringLiteral("dark_"));
        QTimer::singleShot(0, qApp, &QCoreApplication::quit);
    }

    // 日期弹窗是独立顶层窗口，单独截一张。
    void captureCalendar(const QString &outDir, const QString &prefix)
    {
        enterDoctor(m_demoUser);
        m_doctorShell->showPage(1);
        qApp->processEvents();
        QWidget *calendar = m_doctorShell->openBirthCalendarForDemo();
        if (!calendar) {
            return;
        }
        qApp->processEvents();
        qApp->processEvents();
        const QString path = outDir + QLatin1Char('/') + prefix
                             + QStringLiteral("17_calendar_popup.png");
        calendar->grab().save(path);
        qInfo() << "saved" << path;
        calendar->hide();
    }

    // 答卷查看是独立对话框，单独截一张。
    void captureResponseDialog(const QString &outDir, const QString &prefix)
    {
        if (!m_db) {
            return;
        }
        for (const DemoDb::FillCode &task : m_db->fillCodes()) {
            if (task.sessionState.isEmpty()) {
                continue;
            }
            ResponseDialog dialog(m_db, task, this);
            dialog.show();
            qApp->processEvents();
            qApp->processEvents();
            const QString path = outDir + QLatin1Char('/') + prefix
                                 + QStringLiteral("16_doctor_response.png");
            dialog.grab().save(path);
            qInfo() << "saved" << path;
            dialog.close();
            return;
        }
    }

    void prepareDemoActors()
    {
        if (!m_db) {
            return;
        }
        // 截图用：取第一个医生账号与第一位患者（不校验密码，仅用于演示数据）。
        const QVector<DemoDb::User> users = m_db->users();
        if (!users.isEmpty()) {
            m_demoUser = users.first();
        }
        const QVector<ads::PatientRecord> patients = m_db->patients();
        // 优先挑一位"既有草稿又有已提交"的患者，截图里两组都有内容。
        for (int pass = 0; pass < 2 && m_demoPatient.uuid.isEmpty(); ++pass) {
            for (const ads::PatientRecord &patient : patients) {
                if (patient.idCard.isEmpty()) {
                    continue;
                }
                DemoDb::PatientInfo info;
                if (!m_db->verifyIdCard(patient.idCard, &info, nullptr)) {
                    continue;
                }
                bool hasSubmitted = false;
                for (const DemoDb::FillCode &task : m_db->tasksForPatient(info.uuid)) {
                    if (task.sessionState == QStringLiteral("submitted")) {
                        hasSubmitted = true;
                        break;
                    }
                }
                if (pass == 0 && !hasSubmitted) {
                    continue;
                }
                m_demoPatient = info;
                break;
            }
        }
    }

private:
    void toggleTheme()
    {
        const bool toDark = theme::currentMode() == theme::Mode::Light;
        theme::apply(qApp, toDark ? theme::Mode::Dark : theme::Mode::Light);
        m_themeButton->setText(toDark ? QStringLiteral("浅色") : QStringLiteral("深色"));
    }

    DemoDb *m_db = nullptr;
    QFrame *m_topBar = nullptr;
    QLabel *m_topTitle = nullptr;
    QLabel *m_identityChip = nullptr;
    QPushButton *m_themeButton = nullptr;
    QPushButton *m_logoutButton = nullptr;
    QStackedWidget *m_stack = nullptr;
    LoginPage *m_loginPage = nullptr;
    DoctorShell *m_doctorShell = nullptr;
    PatientShell *m_patientShell = nullptr;
    DemoDb::User m_demoUser;
    DemoDb::PatientInfo m_demoPatient;
};

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    applyTheme(&app);

    QString dbPath = QCoreApplication::applicationDirPath() + QStringLiteral("/role_demo.db");
    QString shotsDir;
    const QStringList args = app.arguments();
    const int dbIndex = args.indexOf(QStringLiteral("--db"));
    if (dbIndex >= 0 && dbIndex + 1 < args.size()) {
        dbPath = args.at(dbIndex + 1);
    }
    const int shotsIndex = args.indexOf(QStringLiteral("--shots"));
    if (shotsIndex >= 0 && shotsIndex + 1 < args.size()) {
        shotsDir = args.at(shotsIndex + 1);
        QDir().mkpath(shotsDir);
    }

    DemoDb db;
    QString err;
    if (!db.open(dbPath, &err)) {
        qCritical() << "[db] 初始化失败：" << err;
        QMessageBox::critical(nullptr, QStringLiteral("数据库初始化失败"), err);
        return 1;
    }
    qInfo() << "[db]" << dbPath << "迁移：" << db.appliedMigrations();

    // 自检：凭身份证号找到患者并提交一份答卷，
    // 验证“界面 → IAssessmentService → 统一结果表”链路。
    if (args.contains(QStringLiteral("--selftest-submit"))) {
        DemoDb::PatientInfo info;
        QString verifyErr;
        const QVector<ads::PatientRecord> patients = db.patients();
        QString idCard;
        for (const ads::PatientRecord &patient : patients) {
            if (!patient.idCard.isEmpty()) {
                idCard = patient.idCard;
                break;
            }
        }
        if (idCard.isEmpty() || !db.verifyIdCard(idCard, &info, &verifyErr)) {
            qCritical() << "[selftest] 身份证号无效：" << verifyErr;
            return 2;
        }
        const QVector<DemoDb::FillCode> tasks = db.tasksForPatient(info.uuid);
        DemoDb::FillCode target;
        for (const DemoDb::FillCode &task : tasks) {
            if (task.sessionState != QStringLiteral("submitted")) {
                target = task;
                break;
            }
        }
        if (target.code.isEmpty()) {
            qCritical() << "[selftest] 该患者没有待填任务";
            return 3;
        }
        const QVector<DemoDb::DictField> fields = db.scaleFields(target.scaleCode);
        QHash<QString, QString> answers;
        for (const DemoDb::DictField &field : fields) {
            if (!field.options.isEmpty()) {
                answers.insert(field.fieldCode, field.options.first().code);
            }
            if (answers.size() >= 3) {
                break;
            }
        }
        QString submitErr;
        if (!db.submit(target, QStringLiteral("患者本人"), info.idCard, answers, &submitErr)) {
            qCritical() << "[selftest] 提交失败：" << submitErr;
            return 4;
        }
        QSqlQuery count(ads::DbConnection::instance().database());
        count.exec(QStringLiteral("SELECT (SELECT COUNT(*) FROM scale_response),"
                                  " (SELECT COUNT(*) FROM scale_result),"
                                  " (SELECT COUNT(*) FROM t_response_party),"
                                  " (SELECT COUNT(*) FROM t_audit_log)"));
        if (count.next()) {
            qInfo() << "[selftest] scale_response =" << count.value(0).toInt()
                    << " scale_result =" << count.value(1).toInt()
                    << " t_response_party =" << count.value(2).toInt()
                    << " t_audit_log =" << count.value(3).toInt();
        }
        return 0;
    }

    DemoWindow window(&db);
    window.prepareDemoActors();
    window.show();

    if (!shotsDir.isEmpty()) {
        QTimer::singleShot(400, [&window, shotsDir] { window.captureAll(shotsDir); });
    }
    return app.exec();
}

#include "main.moc"
