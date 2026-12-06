// SCD-Q9 量表渲染演示（D · 第四阶段骨架自测入口）。
//
// 用途：
//  - 验证 ScaleDefinition + ScaleFormWidget 能把一份量表定义渲染成可填写界面；
//  - 验证条件显示、校验、计分与存取抽象的基本行为；
//  - 作为第四阶段接入 ClinicalModulePage 之前的独立宿主窗口。
//
// 用法：
//   ScaleFormDemo                     打开演示窗口
//   ScaleFormDemo --shot <文件路径>   截图后退出（做 PR 附件用）
//   ScaleFormDemo --check             运行断言，退出码 0 全部通过、1 有失败

#include "MockScaleAnswerStore.h"
#include "ScaleFormWidget.h"
#include "ScaleLibrary.h"

#include <QApplication>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPalette>
#include <QPushButton>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

#include <cmath>

namespace {

struct DemoProfile
{
    QString name;
    QVariantMap answers;
};

QVariantMap profileAnswers(const QList<QPair<QString, QString>> &values)
{
    QVariantMap answers;
    for (const auto &pair : values)
        answers.insert(pair.first, pair.second);
    return answers;
}

QList<DemoProfile> demoProfiles()
{
    // 演示数据均为虚构，仅用于界面与计分自测。
    DemoProfile complete;
    complete.name = QStringLiteral("演示档案 A（9/9 已答，总分 6.5）");
    complete.answers = profileAnswers({
        {QStringLiteral("SCD_Q9_1"), QStringLiteral("1")},
        {QStringLiteral("SCD_Q9_2"), QStringLiteral("1")},
        {QStringLiteral("SCD_Q9_3"), QStringLiteral("1")},
        {QStringLiteral("SCD_Q9_4"), QStringLiteral("2")},
        {QStringLiteral("SCD_Q9_5"), QStringLiteral("2")},
        {QStringLiteral("SCD_Q9_6"), QStringLiteral("1")},
        {QStringLiteral("SCD_Q9_7"), QStringLiteral("2")},
        {QStringLiteral("SCD_Q9_8"), QStringLiteral("1")},
        {QStringLiteral("SCD_Q9_9"), QStringLiteral("2")},
    });

    DemoProfile partial;
    partial.name = QStringLiteral("演示档案 B（3/9 已答，总分 2）");
    partial.answers = profileAnswers({
        {QStringLiteral("SCD_Q9_1"), QStringLiteral("1")},
        {QStringLiteral("SCD_Q9_4"), QStringLiteral("1")},
        {QStringLiteral("SCD_Q9_7"), QStringLiteral("3")},
    });

    return {complete, partial};
}

int runChecks()
{
    using namespace clinical;

    int passed = 0;
    int failed = 0;

    const auto check = [&](bool ok, const QString &message) {
        QTextStream out(stdout);
        out << (ok ? "PASS  " : "FAIL  ") << message << "\n";
        out.flush();
        ok ? ++passed : ++failed;
    };

    const ScaleDefinition definition = scdq9Definition();
    check(definition.code == QStringLiteral("SCD_Q9"), QStringLiteral("scale_code = SCD_Q9"));
    check(definition.allItems().size() == 9, QStringLiteral("item count = 9"));
    check(definition.hasTotal && std::abs(definition.totalMax - 9.0) < 1e-9,
          QStringLiteral("total max = 9"));

    const ScaleItem *d4 = definition.findItem(QStringLiteral("SCD_Q9_4"));
    check(d4 != nullptr, QStringLiteral("D4 exists"));
    check(d4 && d4->options.size() == 3, QStringLiteral("D4 has 3 frequency options"));
    check(d4 && d4->option(QStringLiteral("2")) != nullptr
              && std::abs(d4->option(QStringLiteral("2"))->score - 0.5) < 1e-9,
          QStringLiteral("D4 occasional = 0.5"));
    check(d4 && d4->option(QStringLiteral("3"))->label == QStringLiteral("从未"),
          QStringLiteral("D4 last option = 从未"));

    QVariantMap allYes;
    for (int i = 1; i <= 9; ++i)
        allYes.insert(QStringLiteral("SCD_Q9_%1").arg(i), QStringLiteral("1"));

    check(std::abs(definition.totalScore(allYes) - 9.0) < 1e-9,
          QStringLiteral("all yes total = 9"));
    check(definition.isComplete(allYes), QStringLiteral("all yes is complete"));

    QVariantMap mixed;
    mixed.insert(QStringLiteral("SCD_Q9_1"), QStringLiteral("1"));
    mixed.insert(QStringLiteral("SCD_Q9_4"), QStringLiteral("2"));
    mixed.insert(QStringLiteral("SCD_Q9_7"), QStringLiteral("3"));
    check(std::abs(definition.totalScore(mixed) - 1.5) < 1e-9,
          QStringLiteral("mixed total = 1.5"));
    check(!definition.isComplete(mixed), QStringLiteral("partial is incomplete"));
    check(definition.validate(mixed, true).size() == 6,
          QStringLiteral("submit validation reports 6 missing items"));
    check(definition.validate(mixed, false).isEmpty(),
          QStringLiteral("draft validation allows partial answers"));
    check(definition.answeredCount(mixed) == 3 && definition.visibleCount(mixed) == 9,
          QStringLiteral("answered 3 / visible 9"));

    QVariantMap invalid = allYes;
    invalid.insert(QStringLiteral("SCD_Q9_1"), QStringLiteral("9"));
    const QList<ScaleValidationIssue> invalidIssues = definition.validate(invalid, true);
    check(invalidIssues.size() == 1
              && invalidIssues.first().itemCode == QStringLiteral("SCD_Q9_1"),
          QStringLiteral("invalid option code is rejected"));

    ScaleFormWidget form(definition);
    form.setAnswers(mixed);
    check(form.answers() == mixed, QStringLiteral("renderer round-trip equals input"));
    check(form.answeredCount() == 3, QStringLiteral("renderer answered count = 3"));
    check(std::abs(form.totalScore() - 1.5) < 1e-9, QStringLiteral("renderer total = 1.5"));
    check(!form.isDirty(), QStringLiteral("programmatic load is not dirty"));

    form.setAnswers(allYes);
    check(form.isComplete(), QStringLiteral("renderer complete after full answers"));
    check(std::abs(form.totalScore() - 9.0) < 1e-9, QStringLiteral("renderer total = 9"));

    form.clearAnswers();
    check(form.answers().isEmpty(), QStringLiteral("clearAnswers empties answers"));
    check(std::abs(form.totalScore()) < 1e-9, QStringLiteral("cleared total = 0"));

    QTextStream out(stdout);
    out << "checks: passed " << passed << ", failed " << failed << "\n";
    out.flush();

    return failed == 0 ? 0 : 1;
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    const QStringList arguments = app.arguments();
    if (arguments.contains(QStringLiteral("--check")))
        return runChecks();

    const int shotIndex = arguments.indexOf(QStringLiteral("--shot"));
    const QString shotPath = (shotIndex >= 0 && shotIndex + 1 < arguments.size())
                                 ? arguments.at(shotIndex + 1)
                                 : QString();

    QWidget window;
    window.setWindowTitle(QStringLiteral("SCD-Q9 量表渲染演示（D · 第四阶段骨架）"));
    window.resize(920, 980);

    auto *root = new QVBoxLayout(&window);
    root->setContentsMargins(10, 10, 10, 10);
    root->setSpacing(8);

    auto *toolbar = new QHBoxLayout;
    toolbar->setSpacing(8);
    toolbar->addWidget(new QLabel(QStringLiteral("演示患者："), &window));

    auto *patientBox = new QComboBox(&window);
    patientBox->setMinimumWidth(280);
    const QList<DemoProfile> profiles = demoProfiles();
    for (const DemoProfile &profile : profiles)
        patientBox->addItem(profile.name);
    toolbar->addWidget(patientBox);

    auto *saveButton = new QPushButton(QStringLiteral("保存草稿"), &window);
    auto *submitButton = new QPushButton(QStringLiteral("提交校验"), &window);
    auto *clearButton = new QPushButton(QStringLiteral("清空"), &window);
    toolbar->addWidget(saveButton);
    toolbar->addWidget(submitButton);
    toolbar->addWidget(clearButton);
    toolbar->addStretch(1);
    root->addLayout(toolbar);

    clinical::MockScaleAnswerStore store;
    clinical::ScaleFormWidget *form =
        new clinical::ScaleFormWidget(clinical::scdq9Definition(), &window);
    root->addWidget(form, 1);

    auto *status = new QLabel(&window);
    status->setWordWrap(true);
    status->setForegroundRole(QPalette::PlaceholderText);
    root->addWidget(status);

    const auto setStatus = [status, &window](const QString &text, bool error = false) {
        status->setText(text);
        if (error) {
            const bool dark = window.palette().color(QPalette::Window).lightness() < 128;
            status->setStyleSheet(QStringLiteral("color: %1;")
                                      .arg(dark ? QStringLiteral("#ff8a80")
                                                : QStringLiteral("#b00020")));
        } else {
            status->setStyleSheet(QString());
            status->setForegroundRole(QPalette::PlaceholderText);
        }
    };

    const auto currentPatientId = [patientBox]() { return patientBox->currentIndex() + 1; };

    const auto loadPatient = [&](int index) {
        if (index < 0 || index >= profiles.size())
            return;

        const int patientId = index + 1;
        clinical::ScaleAnswerSnapshot snapshot =
            store.load(patientId, 1, QStringLiteral("SCD_Q9"));
        if (!snapshot.found) {
            store.saveDraft(patientId, 1, QStringLiteral("SCD_Q9"), profiles.at(index).answers);
            snapshot.answers = profiles.at(index).answers;
            snapshot.found = true;
        }

        form->setAnswers(snapshot.answers);
        form->clearIssues();
        setStatus(QStringLiteral("已加载 %1；当前 %2/%3 已答。")
                      .arg(profiles.at(index).name)
                      .arg(form->answeredCount())
                      .arg(form->visibleCount()));
    };

    QObject::connect(patientBox, &QComboBox::currentIndexChanged, &window,
                     [&loadPatient](int index) { loadPatient(index); });

    QObject::connect(saveButton, &QPushButton::clicked, &window, [&]() {
        store.saveDraft(currentPatientId(), 1, QStringLiteral("SCD_Q9"), form->answers());
        setStatus(QStringLiteral("草稿已保存到内存（进程退出即丢失；接 DAO 后落库）。"));
    });

    QObject::connect(submitButton, &QPushButton::clicked, &window, [&]() {
        const QList<clinical::ScaleValidationIssue> issues = form->validate(true);
        if (!issues.isEmpty()) {
            form->showIssues(issues);
            setStatus(QStringLiteral("提交被拦下：%1 项待完善。").arg(issues.size()), true);
            return;
        }

        form->clearIssues();
        store.submit(currentPatientId(), 1, QStringLiteral("SCD_Q9"), form->answers(),
                     form->totalScore());
        setStatus(QStringLiteral("提交成功：SCD-Q9 总分 %1。")
                      .arg(QString::number(form->totalScore(), 'g', 4)));
    });

    QObject::connect(clearButton, &QPushButton::clicked, &window, [&]() {
        form->clearAnswers();
        form->clearIssues();
        setStatus(QStringLiteral("已清空当前作答。"));
    });

    loadPatient(0);
    window.show();

    if (!shotPath.isEmpty()) {
        QTimer::singleShot(500, &window, [&window, shotPath]() {
            const bool saved = window.grab().save(shotPath);
            QTextStream(stdout) << (saved ? "screenshot saved: " : "screenshot failed: ")
                                << shotPath << "\n";
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
