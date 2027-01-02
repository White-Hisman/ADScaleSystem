#include "ScaleFormDialog.h"
#include "PatientShell.h"

#include "ResponseDialog.h"

#include <QButtonGroup>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace {

QString hintText(const QString &hint)
{
    if (hint == QStringLiteral("family")) {
        return QStringLiteral("家属 / 知情者");
    }
    if (hint == QStringLiteral("clinician")) {
        return QStringLiteral("医生评定");
    }
    return QStringLiteral("患者本人（自评）");
}

QString stateText(const QString &sessionState)
{
    if (sessionState == QStringLiteral("draft")) {
        return QStringLiteral("草稿");
    }
    if (sessionState == QStringLiteral("submitted")) {
        return QStringLiteral("已提交");
    }
    return QStringLiteral("未开始");
}

QString stateCode(const QString &sessionState)
{
    if (sessionState == QStringLiteral("draft")) {
        return QStringLiteral("draft");
    }
    if (sessionState == QStringLiteral("submitted")) {
        return QStringLiteral("done");
    }
    return QStringLiteral("empty");
}

// 含 cellWidget（徽标 / 按钮）的列必须给固定宽度：
// QHeaderView::ResizeToContents 只按 item 文本估算，看不到 cellWidget 的实际宽度。
void fixWidth(QTableWidget *table, int column, int width)
{
    table->horizontalHeader()->setSectionResizeMode(column, QHeaderView::Fixed);
    table->setColumnWidth(column, width);
}

void setupTaskTable(QTableWidget *table)
{
    table->setColumnCount(4);
    table->setHorizontalHeaderLabels({QStringLiteral("量表"), QStringLiteral("建议填写人"),
                                      QStringLiteral("状态"), QStringLiteral("操作")});
    table->verticalHeader()->setVisible(false);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setAlternatingRowColors(true);
    table->setWordWrap(false);
    table->setTextElideMode(Qt::ElideNone);
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    fixWidth(table, 2, 96);    // 状态徽标
    fixWidth(table, 3, 120);   // 操作按钮
}

} // namespace

PatientShell::PatientShell(RoleDb *db, QWidget *parent)
    : QWidget(parent)
    , m_db(db)
{
    setObjectName(QStringLiteral("contentArea"));

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    layout->addWidget(makeSideBar(QStringLiteral("患者 / 家属填表"), &m_nav, this));

    m_pages = new QStackedWidget(this);
    m_pages->setObjectName(QStringLiteral("contentArea"));
    layout->addWidget(m_pages, 1);

    m_nav->addItem(QStringLiteral("个人信息"));
    m_pages->addWidget(buildInfoPage());
    m_nav->addItem(QStringLiteral("待填写量表"));
    m_pages->addWidget(buildScalePage());
    m_nav->addItem(QStringLiteral("填写说明"));
    m_pages->addWidget(buildHelpPage());

    connect(m_nav, &QListWidget::currentRowChanged, this, &PatientShell::showPage);
    showPage(1);
}

void PatientShell::setPatient(const RoleDb::PatientInfo &info)
{
    m_info = info;
    m_tasks = m_db->tasksForPatient(info.uuid);
    rebuildInfo();
    rebuildTaskTable();
    showPage(1);
}

void PatientShell::showPage(int index)
{
    m_nav->setCurrentRow(index);
    m_pages->setCurrentIndex(index);
}

void PatientShell::openTask(const QString &taskCode)
{
    for (const auto task : std::as_const(m_tasks)) {
        if (task.code != taskCode || !m_db->canAccessTask(task, true)) continue;
        ScaleFormDialog dialog(m_db, task, {}, this);
        dialog.exec();
        m_tasks = m_db->tasksForPatient(m_info.uuid);
        rebuildTaskTable();
        return;
    }
}

void PatientShell::viewTask(const QString &taskCode)
{
    for (const RoleDb::FillCode &task : m_tasks) {
        if (task.code == taskCode) {
            // 已提交的答卷只读展示，不提供再次填写入口。
            ResponseDialog dialog(m_db, task, this);
            dialog.exec();
            return;
        }
    }
}

// ---------------------------------------------------------------------------
// 页面骨架
// ---------------------------------------------------------------------------

QWidget *PatientShell::buildInfoPage()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("contentArea"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(14);

    auto *title = new QLabel(QStringLiteral("个人信息"), page);
    title->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(title);

    auto *subtitle = new QLabel(
        QStringLiteral("以下信息由医院建档时录入，如有不一致请告知医生修改。"), page);
    subtitle->setObjectName(QStringLiteral("muted"));
    layout->addWidget(subtitle);

    auto *card = new QFrame(page);
    card->setObjectName(QStringLiteral("card"));
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(20, 18, 20, 18);
    cardLayout->setSpacing(14);

    m_infoName = new QLabel(card);
    m_infoName->setObjectName(QStringLiteral("sectionTitle"));
    cardLayout->addWidget(m_infoName);

    m_infoMeta = new QLabel(card);
    m_infoMeta->setObjectName(QStringLiteral("muted"));
    cardLayout->addWidget(m_infoMeta);

    m_infoGrid = new QWidget(card);
    cardLayout->addWidget(m_infoGrid);

    layout->addWidget(card);
    layout->addStretch(1);
    return page;
}

QWidget *PatientShell::buildScalePage()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("contentArea"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(14);

    auto *listStep = new QWidget(page);
    layout->addWidget(listStep, 1);
    auto *listLayout = new QVBoxLayout(listStep);
    listLayout->setContentsMargins(0, 0, 0, 0);
    listLayout->setSpacing(12);

    m_todoTitle = new QLabel(listStep);
    m_todoTitle->setObjectName(QStringLiteral("sectionTitle"));
    listLayout->addWidget(m_todoTitle);

    m_todoTable = new QTableWidget(listStep);
    setupTaskTable(m_todoTable);
    listLayout->addWidget(m_todoTable);

    m_doneTitle = new QLabel(listStep);
    m_doneTitle->setObjectName(QStringLiteral("sectionTitle"));
    listLayout->addWidget(m_doneTitle);

    m_doneTable = new QTableWidget(listStep);
    setupTaskTable(m_doneTable);
    listLayout->addWidget(m_doneTable);
    listLayout->addStretch(1);

    return page;
}

QWidget *PatientShell::buildHelpPage()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("contentArea"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    auto *title = new QLabel(QStringLiteral("填写说明"), page);
    title->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(title);

    const QVector<QString> tips = {
        QStringLiteral("凭本人身份证号进入，不需要账号和密码；身份证号只用于找到您的档案。"),
        QStringLiteral("「待填写量表」列出医生为本次随访分配的量表，已提交的会单独归到「已提交」。"),
        QStringLiteral("每份量表开始前会询问由谁填写：患者本人或家属 / 知情者，系统会记为答案提供者。"),
        QStringLiteral("自评量表（如 PSQI、ESS）通常由患者本人填写；知情者量表（如 FAQ、NPI）通常由家属填写。"),
        QStringLiteral("已保存的草稿会自动回填；中途可以退出，下次凭同一身份证号继续。"),
        QStringLiteral("提交后可在已提交列表查看答卷。"),
    };
    for (const QString &tip : tips) {
        auto *card = new QFrame(page);
        card->setObjectName(QStringLiteral("card"));
        auto *cardLayout = new QHBoxLayout(card);
        cardLayout->setContentsMargins(16, 14, 16, 14);
        auto *label = new QLabel(tip, card);
        label->setWordWrap(true);
        cardLayout->addWidget(label);
        layout->addWidget(card);
    }
    layout->addStretch(1);
    return page;
}

// ---------------------------------------------------------------------------
// 数据装载
// ---------------------------------------------------------------------------

void PatientShell::rebuildInfo()
{
    if (!m_infoName) {
        return;
    }
    m_infoName->setText(m_info.name);
    m_infoMeta->setText(QStringLiteral("%1 · %2 岁 · %3")
                            .arg(m_info.gender.isEmpty() ? QStringLiteral("—") : m_info.gender)
                            .arg(m_info.age < 0 ? QStringLiteral("—") : QString::number(m_info.age))
                            .arg(m_info.hospitalName));

    auto *grid = new QGridLayout(m_infoGrid);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(24);
    grid->setVerticalSpacing(10);
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(3, 1);

    const QVector<QPair<QString, QString>> fields = {
        {QStringLiteral("身份证号"), m_info.idCard},
        {QStringLiteral("院内编号"), m_info.localCode},
        {QStringLiteral("联系电话"), m_info.phone},
        {QStringLiteral("出生日期"), m_info.birthDate},
        {QStringLiteral("最近随访"), m_info.lastVisit.isEmpty() ? QStringLiteral("—") : m_info.lastVisit},
        {QStringLiteral("档案状态"), m_info.status},
    };
    for (int i = 0; i < fields.size(); ++i) {
        auto *key = new QLabel(fields.at(i).first, m_infoGrid);
        key->setObjectName(QStringLiteral("muted"));
        auto *value = new QLabel(fields.at(i).second.isEmpty() ? QStringLiteral("—")
                                                                : fields.at(i).second,
                                 m_infoGrid);
        grid->addWidget(key, i / 2, (i % 2) * 2);
        grid->addWidget(value, i / 2, (i % 2) * 2 + 1);
    }
}

void PatientShell::rebuildTaskTable()
{
    if (!m_todoTable) {
        return;
    }
    QVector<RoleDb::FillCode> todo;
    QVector<RoleDb::FillCode> done;
    for (const RoleDb::FillCode &task : m_tasks) {
        if (task.sessionState == QStringLiteral("submitted")) {
            done.append(task);
        } else {
            todo.append(task);
        }
    }

    m_todoTitle->setText(QStringLiteral("待填写（%1）").arg(todo.size()));
    m_doneTitle->setText(QStringLiteral("已提交（%1）").arg(done.size()));

    const auto fill = [this](QTableWidget *table, const QVector<RoleDb::FillCode> &rows) {
        table->setRowCount(rows.size());
        for (int i = 0; i < rows.size(); ++i) {
            const RoleDb::FillCode &task = rows.at(i);
            const bool submitted = task.sessionState == QStringLiteral("submitted");
            table->setItem(i, 0, new QTableWidgetItem(task.scaleTitle));
            table->setItem(i, 1, new QTableWidgetItem(hintText(task.respondentHint)));
            table->setItem(i, 2, new QTableWidgetItem(stateText(task.sessionState)));
            table->setCellWidget(i, 2, makeBadge(stateText(task.sessionState),
                                                 stateCode(task.sessionState), table));
            // 已提交的量表不能再"开始填写"，改为只读的「查看答卷」。
            auto *button = new QPushButton(submitted ? QStringLiteral("查看答卷")
                                                     : QStringLiteral("开始填写"),
                                           table);
            button->setProperty("compact", true);
            const QString code = task.code;
            if (submitted) {
                connect(button, &QPushButton::clicked, this, [this, code] { viewTask(code); });
            } else {
                connect(button, &QPushButton::clicked, this, [this, code] { openTask(code); });
            }
            table->setCellWidget(i, 3, button);
            table->setRowHeight(i, 44);
        }
    };
    fill(m_todoTable, todo);
    fill(m_doneTable, done);

}
