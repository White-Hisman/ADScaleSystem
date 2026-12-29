// 查询统计模块的独立演示/截图壳（B，第六阶段）。
//
// 用法：
//   ADScaleQueryDemo                     打开独立窗口（在内存库中写入演示答卷）
//   ADScaleQueryDemo --shots <目录>      依次渲染各状态并保存 PNG，用于阶段验收留痕
//
// 演示数据全部虚构脱敏；写入的是统一结果表的真实结构（scale_response / scale_result），
// 因此页面看到的就是联调后从数据库读出的样子。

#include "data/DbConnection.h"
#include "data/ScaleStore.h"
#include "ui/query/ScaleQueryPage.h"
#include "ui/query/ScaleQueryWindow.h"
#include "ui/query/ScaleStatPage.h"
#include "ui/theme/Theme.h"

#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QLineEdit>
#include <QTableWidget>
#include <QTextStream>
#include <QThread>
#include <QTimer>

namespace {

QTextStream &out()
{
    static QTextStream stream(stdout);
    return stream;
}

ads::ScaleSessionRecord makeSession(const QString &hospitalId, const QString &responseId,
                                    const QString &patientId, const QString &scaleCode,
                                    const QString &date, qint64 elapsedMs, const QString &notes)
{
    ads::ScaleSessionRecord session;
    session.hospitalId = hospitalId;
    session.responseId = responseId;
    session.patientId = patientId;
    session.scaleCode = scaleCode;
    session.assessmentDate = date;
    session.scaleVersion = QStringLiteral("v0.6.0-phase6-rc1");
    session.submitterId = QStringLiteral("u_doctor");
    session.evaluatorId = QStringLiteral("u_nurse");
    session.elapsedMs = elapsedMs;
    session.notes = notes;
    session.revision = 1;
    return session;
}

QVector<ads::ScaleResultRecord> makeResults(const QString &hospitalId, const QString &responseId,
                                            const QString &scaleCode, int itemCount, double total)
{
    QVector<ads::ScaleResultRecord> rows;

    ads::ScaleResultRecord score;
    score.hospitalId = hospitalId;
    score.responseId = responseId;
    score.fieldCode = scaleCode + QStringLiteral(".total_score");
    score.occurrenceKey = QStringLiteral("default");
    score.purpose = QStringLiteral("derived");
    score.valueType = QStringLiteral("number");
    score.valueJson = QString::number(total, 'f', 1);
    score.answerState = QStringLiteral("answered");
    rows.append(score);

    for (int index = 1; index <= itemCount; ++index) {
        ads::ScaleResultRecord item;
        item.hospitalId = hospitalId;
        item.responseId = responseId;
        item.fieldCode = scaleCode + QStringLiteral(".q%1").arg(index, 2, 10, QChar('0'));
        item.occurrenceKey = QStringLiteral("default");
        item.purpose = QStringLiteral("response");
        item.valueType = QStringLiteral("number");
        item.valueJson = QString::number(index % 4);
        item.answerState = QStringLiteral("answered");
        rows.append(item);
    }

    return rows;
}

bool seed(ads::DbConnection &db, ads::ScaleStore &store)
{
    QString err;
    if (!db.open(QStringLiteral(":memory:")) || !store.installUnifiedSchema(&err)) {
        out() << "演示库初始化失败：" << db.lastError() << err << "\n";
        return false;
    }

    struct Draft
    {
        QString hospital;
        QString response;
        QString patient;
        QString scale;
        QString date;
        int items;
        double total;
        bool draft;
        qint64 elapsed;
        QString notes;
    };

    const QVector<Draft> drafts{
        {QStringLiteral("HOSP-DEMO-001"), QStringLiteral("RS-20261203-0001"),
         QStringLiteral("PT-DEMO-0001"), QStringLiteral("mocab"), QStringLiteral("2026-12-03"),
         7, 4.5, false, 372000, QStringLiteral("首次评估")},
        {QStringLiteral("HOSP-DEMO-001"), QStringLiteral("RS-20261210-0002"),
         QStringLiteral("PT-DEMO-0002"), QStringLiteral("gds15"), QStringLiteral("2026-12-10"),
         15, 6.0, false, 288000, QStringLiteral("随访")},
        {QStringLiteral("HOSP-DEMO-002"), QStringLiteral("RS-20261215-0003"),
         QStringLiteral("PT-DEMO-0003"), QStringLiteral("mmse"), QStringLiteral("2026-12-15"),
         11, 21.0, false, 455000, QStringLiteral("联合评估")},
        {QStringLiteral("HOSP-DEMO-002"), QStringLiteral("RS-20261218-0004"),
         QStringLiteral("PT-DEMO-0005"), QStringLiteral("avlt"), QStringLiteral("2026-12-18"),
         5, 32.5, true, 126000, QStringLiteral("草稿未提交")}
    };

    for (const Draft &draft : drafts) {
        const ads::ScaleSessionRecord session = makeSession(
            draft.hospital, draft.response, draft.patient, draft.scale, draft.date, draft.elapsed,
            draft.notes);
        const QVector<ads::ScaleResultRecord> rows =
            makeResults(draft.hospital, draft.response, draft.scale, draft.items, draft.total);

        bool ok = false;
        if (draft.draft) {
            ok = store.saveDraft(session, rows, &err);
        } else {
            ok = store.submitResponse(session, rows, 1, &err)
                 == ads::ScaleStore::SubmitStatus::Ok;
        }
        if (!ok) {
            out() << "写入演示答卷失败：" << draft.response << " " << err << "\n";
            return false;
        }
    }

    return true;
}

void pump(int ms)
{
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < ms) {
        QApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(10);
    }
}

void grab(QWidget *widget, const QString &path)
{
    widget->repaint();
    pump(120);
    widget->grab().save(path);
    out() << "  saved " << path << "\n";
    out().flush();
}

int runShots(const QString &dirPath)
{
    QDir().mkpath(dirPath);

    ads::DbConnection &db = ads::DbConnection::instance();
    ads::ScaleStore store;
    if (!seed(db, store))
        return 2;

    ScaleQueryWindow window;
    window.setStyleSheet(Theme::styleSheet());
    window.resize(Theme::Size::WindowWidth, Theme::Size::WindowHeight);
    window.setMinimumSize(Theme::Size::WindowMinWidth, Theme::Size::WindowMinHeight);
    window.show();
    pump(400);

    grab(&window, QDir(dirPath).filePath(QStringLiteral("q1_query.png")));

    if (QTableWidget *table = window.queryPage()->findChild<QTableWidget *>()) {
        table->selectRow(2);
        table->scrollToItem(table->item(2, 0));
    }
    grab(&window, QDir(dirPath).filePath(QStringLiteral("q2_query_detail.png")));

    const auto combos = window.queryPage()->findChildren<QComboBox *>();
    for (QComboBox *combo : combos) {
        if (combo->isVisible() && combo->findText(QStringLiteral("gds15")) >= 0) {
            combo->setCurrentText(QStringLiteral("gds15"));
            break;
        }
    }
    window.queryPage()->runQuery();
    grab(&window, QDir(dirPath).filePath(QStringLiteral("q3_query_filter.png")));

    window.showStat();
    grab(&window, QDir(dirPath).filePath(QStringLiteral("q4_stat.png")));

    const auto statCombos = window.statPage()->findChildren<QComboBox *>();
    for (QComboBox *combo : statCombos) {
        if (combo->isVisible() && combo->findText(QStringLiteral("HOSP-DEMO-002")) >= 0) {
            combo->setCurrentText(QStringLiteral("HOSP-DEMO-002"));
            break;
        }
    }
    grab(&window, QDir(dirPath).filePath(QStringLiteral("q5_stat_scope.png")));

    window.close();
    pump(100);

    // 未接入数据源时的界面（证明不会伪造数据）。
    db.close();
    ScaleQueryWindow bare(true);
    bare.setStyleSheet(Theme::styleSheet());
    bare.resize(Theme::Size::WindowWidth, Theme::Size::WindowHeight);
    bare.show();
    pump(300);
    grab(&bare, QDir(dirPath).filePath(QStringLiteral("q6_no_datasource.png")));
    bare.close();

    return 0;
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    const QStringList args = QApplication::arguments();
    const int shotIndex = args.indexOf(QStringLiteral("--shots"));
    if (shotIndex >= 0 && shotIndex + 1 < args.size())
        return runShots(args.at(shotIndex + 1));

    ads::DbConnection &db = ads::DbConnection::instance();
    ads::ScaleStore store;
    if (!seed(db, store))
        return 2;

    ScaleQueryWindow window;
    window.setStyleSheet(Theme::styleSheet());
    window.resize(Theme::Size::WindowWidth, Theme::Size::WindowHeight);
    window.setMinimumSize(Theme::Size::WindowMinWidth, Theme::Size::WindowMinHeight);
    window.show();

    return QApplication::exec();
}
