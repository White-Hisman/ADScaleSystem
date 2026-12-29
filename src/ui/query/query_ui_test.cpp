// 查询统计界面自测（B，第六阶段交付物）。
//
// 在内存库里真实写入统一结果表数据（虚构脱敏），再驱动界面断言：
//   列表加载、按量表编码/状态/日期区间/关键字筛选、明细联动、
//   统计页按量表编码汇总、双击答卷跳转临床模块、无数据源时的提示。
// 退出码 0 表示全部通过。

#include "data/DbConnection.h"
#include "data/ScaleStore.h"
#include "ui/query/ScaleQueryPage.h"
#include "ui/query/ScaleQueryWindow.h"
#include "ui/query/ScaleStatPage.h"

#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QTest>
#include <QTextStream>

namespace {

int g_passed = 0;
int g_failed = 0;

QTextStream &out()
{
    static QTextStream stream(stdout);
    return stream;
}

// 两种调用顺序都允许：check(ok, 名称, 详情) 与 check(名称, ok, 详情)。
void check(const QString &name, bool ok, const QString &detail = QString());

void check(bool ok, const QString &name, const QString &detail = QString())
{
    if (ok) {
        ++g_passed;
        out() << "[PASS] " << name << "\n";
    } else {
        ++g_failed;
        out() << "[FAIL] " << name << (detail.isEmpty() ? QString() : QStringLiteral("  →  ") + detail)
              << "\n";
    }
    out().flush();
}

void check(const QString &name, bool ok, const QString &detail)
{
    check(ok, name, detail);
}

void section(const QString &title)
{
    out() << "\n--- " << title << " ---\n";
    out().flush();
}

ads::ScaleSessionRecord makeSession(const QString &hospitalId, const QString &responseId,
                                    const QString &patientId, const QString &scaleCode,
                                    const QString &date)
{
    ads::ScaleSessionRecord session;
    session.hospitalId = hospitalId;
    session.responseId = responseId;
    session.patientId = patientId;
    session.scaleCode = scaleCode;
    session.assessmentDate = date;
    session.scaleVersion = QStringLiteral("v1.0.0");
    session.submitterId = QStringLiteral("u_doctor");
    session.evaluatorId = QStringLiteral("u_doctor");
    session.elapsedMs = 96000;
    session.notes = QStringLiteral("查询页自测样例");
    session.revision = 1;
    return session;
}

QVector<ads::ScaleResultRecord> makeResults(const QString &hospitalId, const QString &responseId,
                                            const QString &scaleCode)
{
    QVector<ads::ScaleResultRecord> rows;

    ads::ScaleResultRecord total;
    total.hospitalId = hospitalId;
    total.responseId = responseId;
    total.fieldCode = scaleCode + QStringLiteral(".total");
    // 《统一要求》§2.5：occurrence_rule=default 的字段 occurrence_key 写 'default'；
    // 计分行 purpose=derived，题项行 purpose=response，value_type 取 schema 允许值。
    total.occurrenceKey = QStringLiteral("default");
    total.purpose = QStringLiteral("derived");
    total.valueType = QStringLiteral("number");
    total.valueJson = QStringLiteral("4.5");
    total.answerState = QStringLiteral("answered");
    rows.append(total);

    ads::ScaleResultRecord item;
    item.hospitalId = hospitalId;
    item.responseId = responseId;
    item.fieldCode = scaleCode + QStringLiteral(".q1");
    item.occurrenceKey = QStringLiteral("default");
    item.purpose = QStringLiteral("response");
    item.valueType = QStringLiteral("number");
    item.valueJson = QStringLiteral("1");
    item.answerState = QStringLiteral("answered");
    rows.append(item);

    return rows;
}

QTableWidget *visibleTable(QWidget *root)
{
    const auto tables = root->findChildren<QTableWidget *>();
    for (QTableWidget *table : tables) {
        if (table->isVisible() && table->rowCount() > 0)
            return table;
    }
    return nullptr;
}

QLineEdit *findEdit(QWidget *root, const QString &placeholder)
{
    const auto edits = root->findChildren<QLineEdit *>();
    for (QLineEdit *edit : edits) {
        if (edit->placeholderText().contains(placeholder))
            return edit;
    }
    return nullptr;
}

QComboBox *findComboWithItem(QWidget *root, const QString &item)
{
    const auto combos = root->findChildren<QComboBox *>();
    for (QComboBox *combo : combos) {
        if (combo->findText(item) >= 0)
            return combo;
    }
    return nullptr;
}

QPushButton *findButton(QWidget *root, const QString &text)
{
    const auto buttons = root->findChildren<QPushButton *>();
    for (QPushButton *button : buttons) {
        if (button->isVisible() && button->text() == text)
            return button;
    }
    return nullptr;
}

bool anyLabelContains(QWidget *root, const QString &needle)
{
    const auto labels = root->findChildren<QLabel *>();
    for (QLabel *label : labels) {
        if (label->isVisible() && label->text().contains(needle))
            return true;
    }
    return false;
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    out() << "ADScaleSystem 查询统计界面自测（第六阶段，B）\n";
    out().flush();

    ads::DbConnection &db = ads::DbConnection::instance();
    ads::ScaleStore store;
    QString err;

    section(QStringLiteral("准备数据"));
    check(db.open(QStringLiteral(":memory:")), QStringLiteral("Q01 内存库打开成功"), db.lastError());
    check(store.installUnifiedSchema(&err), QStringLiteral("Q02 统一结果表安装成功"), err);

    // 三份已生效、一份草稿：覆盖两个医院、三个量表编码、三个患者。
    check(store.submitResponse(makeSession(QStringLiteral("HOSP-DEMO-001"), QStringLiteral("R-0001"),
                                           QStringLiteral("PT-DEMO-0001"), QStringLiteral("mocab"),
                                           QStringLiteral("2026-12-01")),
                               makeResults(QStringLiteral("HOSP-DEMO-001"), QStringLiteral("R-0001"),
                                           QStringLiteral("mocab")),
                               1, &err)
              == ads::ScaleStore::SubmitStatus::Ok,
          QStringLiteral("Q03 写入 mocab 已生效答卷"), err);

    check(store.submitResponse(makeSession(QStringLiteral("HOSP-DEMO-001"), QStringLiteral("R-0002"),
                                           QStringLiteral("PT-DEMO-0002"), QStringLiteral("mocab"),
                                           QStringLiteral("2026-12-10")),
                               makeResults(QStringLiteral("HOSP-DEMO-001"), QStringLiteral("R-0002"),
                                           QStringLiteral("mocab")),
                               1, &err)
              == ads::ScaleStore::SubmitStatus::Ok,
          QStringLiteral("Q04 写入第二份 mocab 答卷"), err);

    check(store.submitResponse(makeSession(QStringLiteral("HOSP-DEMO-002"), QStringLiteral("R-0003"),
                                           QStringLiteral("PT-DEMO-0003"), QStringLiteral("gds15"),
                                           QStringLiteral("2026-12-12")),
                               makeResults(QStringLiteral("HOSP-DEMO-002"), QStringLiteral("R-0003"),
                                           QStringLiteral("gds15")),
                               1, &err)
              == ads::ScaleStore::SubmitStatus::Ok,
          QStringLiteral("Q05 写入 gds15 已生效答卷"), err);

    check(store.saveDraft(makeSession(QStringLiteral("HOSP-DEMO-001"), QStringLiteral("R-0004"),
                                      QStringLiteral("PT-DEMO-0004"), QStringLiteral("mmse"),
                                      QStringLiteral("2026-12-15")),
                          makeResults(QStringLiteral("HOSP-DEMO-001"), QStringLiteral("R-0004"),
                                      QStringLiteral("mmse")),
                          &err),
          QStringLiteral("Q06 写入 mmse 草稿"), err);

    section(QStringLiteral("量表查询页"));
    ScaleQueryWindow window(true);
    window.resize(1400, 900);
    window.show();
    QTest::qWait(200);

    check(QStringLiteral("Q07 未注册服务时回落到本地统一结果库"),
          window.hasDataSource(), QStringLiteral("数据源不可用"));
    check(QStringLiteral("Q08 列表加载 4 份答卷"), window.queryPage()->resultRowCount() == 4,
          QString::number(window.queryPage()->resultRowCount()));
    check(QStringLiteral("Q09 默认选中首行并带出明细（mmse 草稿 2 行）"),
          window.queryPage()->detailRowCount() == 2,
          QString::number(window.queryPage()->detailRowCount()));

    QComboBox *scaleCombo = findComboWithItem(&window, QStringLiteral("mocab"));
    check(QStringLiteral("Q10 量表编码下拉框含库中编码"), scaleCombo != nullptr);
    if (scaleCombo) {
        scaleCombo->setCurrentText(QStringLiteral("mocab"));
        QTest::qWait(50);
        window.queryPage()->runQuery();
        QTest::qWait(50);
        check(QStringLiteral("Q11 按量表编码 mocab 过滤得 2 行"),
              window.queryPage()->resultRowCount() == 2,
              QString::number(window.queryPage()->resultRowCount()));
        scaleCombo->setCurrentIndex(0);
        window.queryPage()->runQuery();
    }

    QComboBox *stateCombo = findComboWithItem(&window, QStringLiteral("草稿"));
    check(QStringLiteral("Q12 状态下拉框存在"), stateCombo != nullptr);
    if (stateCombo) {
        stateCombo->setCurrentText(QStringLiteral("草稿"));
        QTest::qWait(50);
        window.queryPage()->runQuery();
        QTest::qWait(50);
        check(QStringLiteral("Q13 按状态草稿过滤得 1 行"),
              window.queryPage()->resultRowCount() == 1,
              QString::number(window.queryPage()->resultRowCount()));
        check(QStringLiteral("Q14 草稿明细取本地草稿层（2 行）"),
              window.queryPage()->detailRowCount() == 2,
              QString::number(window.queryPage()->detailRowCount()));
        stateCombo->setCurrentIndex(0);
        window.queryPage()->runQuery();
    }

    QLineEdit *fromEdit = findEdit(&window, QStringLiteral("评估起"));
    QLineEdit *toEdit = findEdit(&window, QStringLiteral("评估止"));
    check(QStringLiteral("Q15 日期区间输入框存在"), fromEdit && toEdit);
    if (fromEdit && toEdit) {
        fromEdit->setText(QStringLiteral("2026-12-10"));
        toEdit->setText(QStringLiteral("2026-12-12"));
        window.queryPage()->runQuery();
        QTest::qWait(50);
        check(QStringLiteral("Q16 2026-12-10 至 2026-12-12 命中 2 份"),
              window.queryPage()->resultRowCount() == 2,
              QString::number(window.queryPage()->resultRowCount()));

        fromEdit->setText(QStringLiteral("2026/12/10"));
        window.queryPage()->runQuery();
        QTest::qWait(50);
        check(QStringLiteral("Q17 日期格式非法时给提示且不出结果"),
              window.queryPage()->resultRowCount() == 0
                  && anyLabelContains(&window, QStringLiteral("日期格式")));

        fromEdit->clear();
        toEdit->clear();
        window.queryPage()->runQuery();
        QTest::qWait(50);
        check(QStringLiteral("Q18 清空日期后恢复 4 份"),
              window.queryPage()->resultRowCount() == 4,
              QString::number(window.queryPage()->resultRowCount()));
    }

    QLineEdit *keyword = findEdit(&window, QStringLiteral("患者标识"));
    check(QStringLiteral("Q19 关键字输入框存在"), keyword != nullptr);
    if (keyword) {
        keyword->setText(QStringLiteral("PT-DEMO-0003"));
        window.queryPage()->runQuery();
        QTest::qWait(50);
        check(QStringLiteral("Q20 关键字命中患者 PT-DEMO-0003"),
              window.queryPage()->resultRowCount() == 1,
              QString::number(window.queryPage()->resultRowCount()));

        keyword->setText(QStringLiteral("不存在的患者"));
        window.queryPage()->runQuery();
        QTest::qWait(50);
        check(QStringLiteral("Q21 无命中时显示空状态提示"),
              window.queryPage()->resultRowCount() == 0
                  && anyLabelContains(&window, QStringLiteral("没有符合条件的答卷")));
        keyword->clear();
        window.queryPage()->runQuery();
        QTest::qWait(50);
    }

    section(QStringLiteral("跳转临床量表"));
    QString activated;
    window.setActivationHandler([&activated](const QString &uuid) { activated = uuid; });

    // 结果表 8 列，明细表 7 列：按列数精确取结果表，避免误点明细表。
    QTableWidget *table = nullptr;
    const auto tables = window.queryPage()->findChildren<QTableWidget *>();
    for (QTableWidget *candidate : tables) {
        if (candidate->columnCount() == 8)
            table = candidate;
    }
    check(QStringLiteral("Q22 答卷表格存在"), table != nullptr);
    if (table && table->rowCount() > 0) {
        table->selectRow(0);
        const QRect rect = table->visualRect(table->model()->index(0, 1));
        QTest::mouseDClick(table->viewport(), Qt::LeftButton, Qt::KeyboardModifiers(),
                           rect.center());
        QTest::qWait(80);
        if (activated.isEmpty()) {
            // 双击事件在无窗口焦点的自动化环境里可能不合成，用回车走同一路径再验一次。
            table->setFocus();
            QTest::keyClick(table, Qt::Key_Return);
            QTest::qWait(80);
        }
        check(QStringLiteral("Q23 双击/回车答卷带出患者标识 PT-DEMO-0004"),
              activated == QStringLiteral("PT-DEMO-0004"), activated);
    }

    section(QStringLiteral("量表统计页"));
    window.showStat();
    QTest::qWait(120);
    check(QStringLiteral("Q24 统计页列出 3 个量表编码"),
          window.statPage()->tableRowCount() == 3,
          QString::number(window.statPage()->tableRowCount()));
    check(QStringLiteral("Q25 mocab 汇总为 2 份"), window.statPage()->countFor(QStringLiteral("mocab")) == 2,
          QString::number(window.statPage()->countFor(QStringLiteral("mocab"))));
    check(QStringLiteral("Q26 gds15 汇总为 1 份"),
          window.statPage()->countFor(QStringLiteral("gds15")) == 1,
          QString::number(window.statPage()->countFor(QStringLiteral("gds15"))));
    check(QStringLiteral("Q27 mmse 汇总为 1 份（草稿计入总数）"),
          window.statPage()->countFor(QStringLiteral("mmse")) == 1,
          QString::number(window.statPage()->countFor(QStringLiteral("mmse"))));
    check(QStringLiteral("Q28 统计页展示数据来源说明"),
          anyLabelContains(&window, QStringLiteral("数据来源")));

    window.close();

    section(QStringLiteral("无数据源"));
    db.close();
    ScaleQueryWindow bare(true);
    bare.resize(1200, 800);
    bare.show();
    QTest::qWait(120);
    check(QStringLiteral("Q29 无服务且无库时标记不可用"), !bare.hasDataSource());
    check(QStringLiteral("Q30 页面给出未接入说明"),
          anyLabelContains(&bare, QStringLiteral("未接入量表结果数据")));
    check(QStringLiteral("Q31 无数据源时结果表格隐藏"), bare.queryPage()->resultRowCount() == 0);
    bare.close();

    out() << "\n通过 " << g_passed << " 项，失败 " << g_failed << " 项\n";
    out().flush();

    return g_failed == 0 ? 0 : 1;
}
