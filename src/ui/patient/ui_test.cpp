#include "PatientDetailPage.h"
#include "PatientModuleWindow.h"
#include "services/demoservices.h"
#include "ui/widgets/CommonWidgets.h"

#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTextStream>
#include <QtTest/QTest>

namespace {

int g_passed = 0;
int g_failed = 0;

QTextStream &out()
{
    static QTextStream stream(stdout);
    return stream;
}

void check(const QString &name, bool ok, const QString &detail = QString())
{
    if (ok) {
        ++g_passed;
        out() << "PASS  " << name << Qt::endl;
        return;
    }

    ++g_failed;
    out() << "FAIL  " << name;
    if (!detail.isEmpty())
        out() << "  [" << detail << "]";
    out() << Qt::endl;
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

QTableWidget *visibleTable(QWidget *root)
{
    const auto tables = root->findChildren<QTableWidget *>();
    for (QTableWidget *table : tables) {
        if (table->isVisible())
            return table;
    }
    return nullptr;
}

QLineEdit *findEdit(QWidget *root, const QString &placeholderPart)
{
    const auto edits = root->findChildren<QLineEdit *>();
    for (QLineEdit *edit : edits) {
        if (edit->isVisible() && edit->placeholderText().contains(placeholderPart))
            return edit;
    }
    return nullptr;
}

void click(QWidget *button)
{
    if (!button) {
        check(QStringLiteral("按鈕存在"), false);
        return;
    }
    QTest::mouseClick(button, Qt::LeftButton);
    QTest::qWait(80);
}

QString cellText(QTableWidget *table, int row, int column)
{
    QTableWidgetItem *item = table->item(row, column);
    return item ? item->text() : QString();
}

}

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // 界面只通过 IPatientService / IHospitalService 取数据：注入演示服务（虚构数据）。
    ads::DemoHospitalService hospitals;
    ads::DemoPatientService service;
    PatientModuleWindow window(&service, &hospitals);
    window.resize(1440, 900);
    window.show();
    QTest::qWait(300);
    window.showList();
    QTest::qWait(150);

    out() << "== 患者列表 ==" << Qt::endl;
    QTableWidget *table = visibleTable(&window);
    check(QStringLiteral("列表页渲染 10 行"), table && table->rowCount() == 10,
          table ? QString::number(table->rowCount()) : QStringLiteral("无表格"));
    check(QStringLiteral("首行病历号为 AD2026-0001"),
          table && cellText(table, 0, 0) == QStringLiteral("AD2026-0001"),
          table ? cellText(table, 0, 0) : QString());
    check(QStringLiteral("首行姓名已脱敏为 张*"),
          table && cellText(table, 0, 1) == QStringLiteral("张*"),
          table ? cellText(table, 0, 1) : QString());

    Pager *pager = window.findChild<Pager *>();
    check(QStringLiteral("分页器存在且停在第 1 页"), pager && pager->page() == 1);

    out() << "== 分页 ==" << Qt::endl;
    click(findButton(pager, QStringLiteral("下一页")));
    check(QStringLiteral("点「下一页」进入第 2 页"), pager->page() == 2,
          QString::number(pager->page()));
    check(QStringLiteral("第 2 页首行为 AD2026-0011"),
          cellText(table, 0, 0) == QStringLiteral("AD2026-0011"), cellText(table, 0, 0));

    click(findButton(pager, QStringLiteral("下一页")));
    check(QStringLiteral("点两次进入第 3 页"), pager->page() == 3,
          QString::number(pager->page()));
    check(QStringLiteral("末页「下一页」禁用"),
          !findButton(pager, QStringLiteral("下一页"))->isEnabled());
    check(QStringLiteral("末页只剩 4 行"), table->rowCount() == 4,
          QString::number(table->rowCount()));

    click(findButton(pager, QStringLiteral("上一页")));
    click(findButton(pager, QStringLiteral("上一页")));
    check(QStringLiteral("回到第 1 页"), pager->page() == 1,
          QString::number(pager->page()));

    out() << "== 列表筛选 ==" << Qt::endl;
    QLineEdit *listKeyword = findEdit(&window, QStringLiteral("病历号"));
    check(QStringLiteral("列表搜索框存在"), listKeyword != nullptr);
    if (listKeyword) {
        listKeyword->setText(QStringLiteral("张伟"));
        click(findButton(&window, QStringLiteral("查询")));
        check(QStringLiteral("按姓名「张伟」筛出 1 行"), table->rowCount() == 1,
              QString::number(table->rowCount()));
    }

    click(findButton(&window, QStringLiteral("重置")));
    check(QStringLiteral("点「重置」恢复 10 行"), table->rowCount() == 10,
          QString::number(table->rowCount()));

    out() << "== 选中与编辑 ==" << Qt::endl;
    QPushButton *editButton = findButton(&window, QStringLiteral("编辑选中"));
    check(QStringLiteral("未选中时「编辑选中」禁用"), editButton && !editButton->isEnabled());
    table->selectRow(0);
    QTest::qWait(80);
    check(QStringLiteral("选中后「编辑选中」可用"), editButton->isEnabled());

    click(editButton);
    check(QStringLiteral("进入编辑页"), findButton(&window, QStringLiteral("保存")) != nullptr);
    QLineEdit *nameEdit = findEdit(&window, QStringLiteral("姓名"));
    check(QStringLiteral("编辑页带出姓名 张伟"),
          nameEdit && nameEdit->text() == QStringLiteral("张伟"),
          nameEdit ? nameEdit->text() : QString());

    click(findButton(&window, QStringLiteral("取消")));
    check(QStringLiteral("点「取消」返回列表"), visibleTable(&window) != nullptr);

    out() << "== 新增与校验 ==" << Qt::endl;
    click(findButton(&window, QStringLiteral("新增患者")));
    check(QStringLiteral("进入新增页"), findButton(&window, QStringLiteral("保存")) != nullptr);

    click(findButton(&window, QStringLiteral("保存")));
    QLabel *summary = nullptr;
    const auto labels = window.findChildren<QLabel *>();
    for (QLabel *label : labels) {
        if (label->isVisible() && label->text().contains(QStringLiteral("项需要修正")))
            summary = label;
    }
    check(QStringLiteral("空表单保存被拦截并给出错误汇总"), summary != nullptr,
          summary ? summary->text() : QStringLiteral("无提示"));
    check(QStringLiteral("错误汇总计数为 3 项"),
          summary && summary->text().contains(QStringLiteral("3 项")),
          summary ? summary->text() : QString());

    click(findButton(&window, QStringLiteral("取消")));
    check(QStringLiteral("取消后回到列表"), visibleTable(&window) != nullptr);

    out() << "== 新增患者写入医院编码 ==" << Qt::endl;
    click(findButton(&window, QStringLiteral("新增患者")));
    QLineEdit *newName = findEdit(&window, QStringLiteral("姓名"));
    QLineEdit *newPhone = findEdit(&window, QStringLiteral("手机"));
    check(QStringLiteral("新增页有姓名与电话输入框"), newName && newPhone);
    if (newName && newPhone) {
        newName->setText(QStringLiteral("测试甲"));
        // 性别必须选择：第 0 项是「请选择」。
        const auto combos = window.findChildren<QComboBox *>();
        for (QComboBox *combo : combos) {
            if (combo->isVisible() && combo->count() > 1
                && combo->itemText(1) == QStringLiteral("男")) {
                combo->setCurrentIndex(1);
                break;
            }
        }
        newPhone->setText(QStringLiteral("13800000000"));
        click(findButton(&window, QStringLiteral("保存")));
    }
    check(QStringLiteral("保存成功后进入详情页"),
          findButton(&window, QStringLiteral("进入量表录入")) != nullptr);
    check(QStringLiteral("新患者由服务生成患者标识（uuid 非空）"),
          !window.detailPage()->currentUuid().isEmpty(),
          window.detailPage()->currentUuid());
    bool hospitalShown = false;
    const auto detailLabels = window.findChildren<QLabel *>();
    for (QLabel *label : detailLabels) {
        if (label->isVisible() && label->text().contains(QStringLiteral("HOSP-DEMO-001")))
            hospitalShown = true;
    }
    check(QStringLiteral("详情页显示建档医院编码 HOSP-DEMO-001（D 反馈的空编码已修）"), hospitalShown);

    // 清理：把刚新增的用例患者删掉，后续计数用例仍以演示库的 24 位为基线。
    click(findButton(&window, QStringLiteral("删除患者")));
    click(findButton(&window, QStringLiteral("确认删除")));
    QTest::qWait(150);
    check(QStringLiteral("清理新增患者后回到列表"), visibleTable(&window) != nullptr);

    out() << "== 跳转量表录入 ==" << Qt::endl;
    QString activatedUuid;
    window.setActivationHandler([&activatedUuid](const QString &uuid) { activatedUuid = uuid; });
    window.openDetail(QStringLiteral("AD2026-0001"), 0);
    QTest::qWait(120);
    click(findButton(&window, QStringLiteral("进入量表录入")));
    check(QStringLiteral("点「进入量表录入」带出患者 UUID PT-DEMO-0001"),
          activatedUuid == QStringLiteral("PT-DEMO-0001"), activatedUuid);
    check(QStringLiteral("跳转模块为 scale-clinical"),
          window.triggerOpenScale(QStringLiteral("PT-DEMO-0002"))
              && activatedUuid == QStringLiteral("PT-DEMO-0002"),
          activatedUuid);
    // 未注入跳转处理时（独立演示壳）给出明确提示而不是静默失败。
    PatientModuleWindow noHandler(&service, &hospitals);
    noHandler.resize(1000, 700);
    noHandler.show();
    QTest::qWait(150);
    noHandler.openDetail(QStringLiteral("AD2026-0001"), 0);
    QTest::qWait(120);
    click(findButton(&noHandler, QStringLiteral("进入量表录入")));
    bool notified = false;
    const auto noHandlerLabels = noHandler.findChildren<QLabel *>();
    for (QLabel *label : noHandlerLabels) {
        if (label->isVisible() && label->text().contains(QStringLiteral("无法跳转量表录入")))
            notified = true;
    }
    check(QStringLiteral("独立演示壳点跳转给出明确提示"), notified);
    noHandler.close();

    // 回到列表页，后续用例仍从列表开始。
    window.showList();
    QTest::qWait(120);

    out() << "== 进入详情 ==" << Qt::endl;
    table = visibleTable(&window);
    table->selectRow(0);
    QTest::qWait(120);
    const QRect firstRect = table->visualItemRect(table->item(0, 0));
    out() << "  诊断: 行矩形=" << firstRect.x() << "," << firstRect.y() << " "
          << firstRect.width() << "x" << firstRect.height()
          << " viewport=" << table->viewport()->width() << "x" << table->viewport()->height()
          << " currentRow=" << table->currentRow() << Qt::endl;
    QTest::mouseClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, firstRect.center());
    QTest::qWait(60);
    QTest::mouseDClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, firstRect.center());
    QTest::qWait(250);
    QStackedWidget *stack = window.findChild<QStackedWidget *>();
    check(QStringLiteral("双击行切到详情页（索引 3）"),
          stack && stack->currentIndex() == 3,
          stack ? QString::number(stack->currentIndex()) : QString());
    check(QStringLiteral("双击行进入患者详情"),
          findButton(&window, QStringLiteral("编辑资料")) != nullptr);

    click(findButton(&window, QStringLiteral("返回列表")));
    check(QStringLiteral("详情页「返回列表」可用"), visibleTable(&window) != nullptr);

    out() << "== 患者查询 ==" << Qt::endl;
    QListWidget *nav = window.findChild<QListWidget *>(QStringLiteral("navList"));
    check(QStringLiteral("侧栏导航存在"), nav != nullptr);
    if (nav) {
        nav->setCurrentRow(1);
        QTest::qWait(150);
        check(QStringLiteral("导航切到患者查询"), visibleTable(&window) != nullptr);

        QStringList stats;
        const auto statLabels = window.findChildren<QLabel *>(QStringLiteral("statValue"));
        for (QLabel *label : statLabels) {
            if (label->isVisible())
                stats << label->text();
        }
        check(QStringLiteral("统计卡 4 个"), stats.size() == 4, QString::number(stats.size()));
        check(QStringLiteral("命中人数为 24"), stats.value(0) == QStringLiteral("24"),
              stats.value(0));
        check(QStringLiteral("在访 20 人"), stats.value(1) == QStringLiteral("20"),
              stats.value(1));

        QLineEdit *queryKeyword = findEdit(&window, QStringLiteral("身份证"));
        if (queryKeyword) {
            queryKeyword->setText(QStringLiteral("AD2026-0003"));
            click(findButton(&window, QStringLiteral("查询")));
            QTableWidget *queryTable = visibleTable(&window);
            check(QStringLiteral("按病历号查询命中 1 行"),
                  queryTable && queryTable->rowCount() == 1,
                  queryTable ? QString::number(queryTable->rowCount()) : QString());
            check(QStringLiteral("查询结果姓名脱敏为 李**"),
                  queryTable && cellText(queryTable, 0, 1) == QStringLiteral("李**"),
                  queryTable ? cellText(queryTable, 0, 1) : QString());
        }

        nav->setCurrentRow(0);
        QTest::qWait(120);
        check(QStringLiteral("导航切回患者管理"), visibleTable(&window) != nullptr);
    }

    out() << "== 服务通路与删除 ==" << Qt::endl;
    check(QStringLiteral("窗口已接入患者数据服务"), window.hasPatientService());

    // 未注册服务时：界面给出明确提示，而不是静默显示空列表。
    PatientModuleWindow bare;
    bare.resize(1000, 700);
    bare.show();
    QTest::qWait(200);
    bool noticeShown = false;
    const auto bareLabels = bare.findChildren<QLabel *>();
    for (QLabel *label : bareLabels) {
        if (label->isVisible() && label->text().contains(QStringLiteral("未接入患者数据服务")))
            noticeShown = true;
    }
    check(QStringLiteral("未接入服务时给出明确提示"), noticeShown);
    check(QStringLiteral("未接入服务时 hasPatientService 为 false"), !bare.hasPatientService());
    QTableWidget *bareTable = visibleTable(&bare);
    check(QStringLiteral("未接入服务时列表为空"), bareTable == nullptr || bareTable->rowCount() == 0,
          bareTable ? QString::number(bareTable->rowCount()) : QStringLiteral("无表格"));
    bare.close();

    // 删除走真实服务：两步确认后记录从服务中移除，列表回到 23 条。
    window.showList();
    QTest::qWait(150);
    window.openDetail(QStringLiteral("AD2026-0001"), 0);
    QTest::qWait(150);

    QPushButton *removeButton = findButton(&window, QStringLiteral("删除患者"));
    check(QStringLiteral("详情页有「删除患者」按钮"), removeButton != nullptr);
    if (removeButton) {
        click(removeButton);
        check(QStringLiteral("首次点击进入确认态"),
              removeButton->text() == QStringLiteral("确认删除"), removeButton->text());
        check(QStringLiteral("确认态下尚未删除，仍停留详情页"),
              findButton(&window, QStringLiteral("返回列表")) != nullptr);

        click(removeButton);
        check(QStringLiteral("二次点击后退回列表"), visibleTable(&window) != nullptr);

        QLabel *subtitle = nullptr;
        const auto listLabels = window.findChildren<QLabel *>();
        for (QLabel *label : listLabels) {
            if (label->isVisible() && label->text().contains(QStringLiteral("位患者")))
                subtitle = label;
        }
        check(QStringLiteral("删除后服务内剩 23 位患者"),
              subtitle && subtitle->text().contains(QStringLiteral("共 23 位患者")),
              subtitle ? subtitle->text() : QStringLiteral("无副标题"));
        check(QStringLiteral("删除后首行变为 AD2026-0002"),
              visibleTable(&window) && cellText(visibleTable(&window), 0, 0)
                  == QStringLiteral("AD2026-0002"),
              visibleTable(&window) ? cellText(visibleTable(&window), 0, 0) : QString());
    }

    out() << Qt::endl;
    out() << "合计 " << (g_passed + g_failed) << " 项，通过 " << g_passed
          << " 项，失败 " << g_failed << " 项" << Qt::endl;

    return g_failed == 0 ? 0 : 1;
}
