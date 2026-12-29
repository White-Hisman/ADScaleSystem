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

PatientShell::PatientShell(DemoDb *db, QWidget *parent)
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

void PatientShell::setPatient(const DemoDb::PatientInfo &info)
{
    m_info = info;
    m_tasks.clear();
    if (m_db) {
        // 建议填写人为「医生评定」的量表不出现在患者 / 家属端：
        // 这类量表由医生在工作站内录入，患者端既不该填也不该看到。
        for (const DemoDb::FillCode &task : m_db->tasksForPatient(info.uuid)) {
            if (task.respondentHint == QStringLiteral("clinician")) {
                continue;
            }
            m_tasks.append(task);
        }
    }
    m_steps->setCurrentIndex(0);
    rebuildInfo();
    rebuildTaskTable();
}

void PatientShell::showPage(int index)
{
    m_nav->setCurrentRow(index);
    m_pages->setCurrentIndex(index);
}

void PatientShell::showStep(int step)
{
    if (step == 1) {
        openWhoStep();
    } else if (step == 2) {
        openWhoStep();
        openFormStep();
    } else {
        m_steps->setCurrentIndex(0);
    }
}

void PatientShell::openTask(const QString &taskCode)
{
    for (const DemoDb::FillCode &task : m_tasks) {
        if (task.code == taskCode) {
            m_fc = task;
            break;
        }
    }
    openWhoStep();
}

void PatientShell::openFirstPendingTask()
{
    for (const DemoDb::FillCode &task : m_tasks) {
        if (task.sessionState != QStringLiteral("submitted")) {
            openTask(task.code);
            return;
        }
    }
}

void PatientShell::viewTask(const QString &taskCode)
{
    for (const DemoDb::FillCode &task : m_tasks) {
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

    m_steps = new QStackedWidget(page);
    layout->addWidget(m_steps, 1);

    // ---- 步骤 0：量表列表（待填写 / 已提交两组）----
    auto *listStep = new QWidget(m_steps);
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

    m_steps->addWidget(listStep);

    // ---- 步骤 1：选择填写人 ----
    auto *whoStep = new QWidget(m_steps);
    auto *whoLayout = new QVBoxLayout(whoStep);
    whoLayout->setContentsMargins(0, 0, 0, 0);
    whoLayout->setSpacing(14);

    whoLayout->addStretch(1);

    m_whoTitle = new QLabel(whoStep);
    m_whoTitle->setObjectName(QStringLiteral("pageTitle"));
    whoLayout->addWidget(m_whoTitle);

    m_whoHint = new QLabel(whoStep);
    m_whoHint->setObjectName(QStringLiteral("muted"));
    m_whoHint->setWordWrap(true);
    whoLayout->addWidget(m_whoHint);

    whoLayout->addSpacing(4);

    auto *whoCard = new QFrame(whoStep);
    whoCard->setObjectName(QStringLiteral("card"));
    auto *whoCardLayout = new QVBoxLayout(whoCard);
    whoCardLayout->setContentsMargins(18, 18, 18, 18);
    whoCardLayout->setSpacing(12);

    auto *whoRow = new QHBoxLayout();
    whoRow->setSpacing(12);
    m_selfButton = new QPushButton(
        QStringLiteral("患者本人填写\n\n由患者自己作答\n记为「患者本人自评」"), whoCard);
    m_selfButton->setObjectName(QStringLiteral("whoButton"));
    m_selfButton->setCheckable(true);
    m_selfButton->setMinimumHeight(132);
    m_familyButton = new QPushButton(
        QStringLiteral("家属 / 知情者填写\n\n由陪同家属代为作答\n记为「家属代填」，需注明关系"), whoCard);
    m_familyButton->setObjectName(QStringLiteral("whoButton"));
    m_familyButton->setCheckable(true);
    m_familyButton->setMinimumHeight(132);
    auto *whoGroup = new QButtonGroup(whoCard);
    whoGroup->setExclusive(true);
    whoGroup->addButton(m_selfButton);
    whoGroup->addButton(m_familyButton);
    whoRow->addWidget(m_selfButton, 1);
    whoRow->addWidget(m_familyButton, 1);
    whoCardLayout->addLayout(whoRow);

    auto *whoNote = new QLabel(
        QStringLiteral("为什么需要确认：量表的答案来源会影响判读。医生在工作站看到本次答卷时，"
                       "会同时看到是谁填的；自评量表由家属代填时，系统会在答卷上标注。"),
        whoCard);
    whoNote->setObjectName(QStringLiteral("muted"));
    whoNote->setWordWrap(true);
    whoCardLayout->addWidget(whoNote);

    whoLayout->addWidget(whoCard);
    whoLayout->addStretch(1);

    auto *whoBottom = new QHBoxLayout();
    auto *whoBack = new QPushButton(QStringLiteral("返回"), whoStep);
    connect(whoBack, &QPushButton::clicked, this, [this] { m_steps->setCurrentIndex(0); });
    whoBottom->addWidget(whoBack);
    whoBottom->addStretch(1);
    auto *whoConfirm = new QPushButton(QStringLiteral("确认填写人，开始答题"), whoStep);
    whoConfirm->setObjectName(QStringLiteral("primary"));
    connect(whoConfirm, &QPushButton::clicked, this, &PatientShell::openFormStep);
    whoBottom->addWidget(whoConfirm);
    whoLayout->addLayout(whoBottom);
    m_steps->addWidget(whoStep);

    // ---- 步骤 2：表单 ----
    auto *formStep = new QWidget(m_steps);
    auto *formLayout = new QVBoxLayout(formStep);
    formLayout->setContentsMargins(0, 0, 0, 0);
    formLayout->setSpacing(12);

    auto *formHead = new QHBoxLayout();
    formHead->setSpacing(10);
    m_formTitle = new QLabel(formStep);
    m_formTitle->setObjectName(QStringLiteral("pageTitle"));
    formHead->addWidget(m_formTitle);
    m_formRespondent = new QLabel(formStep);
    m_formRespondent->setObjectName(QStringLiteral("typeBadge"));
    formHead->addWidget(m_formRespondent);
    formHead->addStretch(1);
    auto *formBack = new QPushButton(QStringLiteral("返回列表"), formStep);
    connect(formBack, &QPushButton::clicked, this, [this] { m_steps->setCurrentIndex(0); });
    formHead->addWidget(formBack);
    formLayout->addLayout(formHead);

    auto *scroll = new QScrollArea(formStep);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setObjectName(QStringLiteral("formScroll"));
    m_formContent = new QWidget(scroll);
    m_formContent->setObjectName(QStringLiteral("formScrollContent"));
    auto *scrollLayout = new QVBoxLayout(m_formContent);
    scrollLayout->setContentsMargins(0, 0, 12, 4);
    scrollLayout->setSpacing(12);
    scroll->setWidget(m_formContent);
    formLayout->addWidget(scroll, 1);

    auto *formBottom = new QHBoxLayout();
    formBottom->setSpacing(10);
    auto *formHint = new QLabel(
        QStringLiteral("草稿只写本地扩展层，不进统一结果表；提交后写入 scale_response / scale_result，"
                       "并把答案提供者记入 t_response_party。"),
        formStep);
    formHint->setObjectName(QStringLiteral("muted"));
    formHint->setWordWrap(true);
    formBottom->addWidget(formHint, 1);
    auto *draftButton = new QPushButton(QStringLiteral("保存草稿"), formStep);
    connect(draftButton, &QPushButton::clicked, this, &PatientShell::saveDraft);
    formBottom->addWidget(draftButton);
    auto *submitButton = new QPushButton(QStringLiteral("提交本量表"), formStep);
    submitButton->setObjectName(QStringLiteral("primary"));
    connect(submitButton, &QPushButton::clicked, this, &PatientShell::submitForm);
    formBottom->addWidget(submitButton);
    formLayout->addLayout(formBottom);
    m_steps->addWidget(formStep);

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
        QStringLiteral("提交后医生可在工作站查看本次答案，并与上次随访对比。"),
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
    QVector<DemoDb::FillCode> todo;
    QVector<DemoDb::FillCode> done;
    for (const DemoDb::FillCode &task : m_tasks) {
        if (task.sessionState == QStringLiteral("submitted")) {
            done.append(task);
        } else {
            todo.append(task);
        }
    }

    m_todoTitle->setText(QStringLiteral("待填写（%1）").arg(todo.size()));
    m_doneTitle->setText(QStringLiteral("已提交（%1）").arg(done.size()));

    const auto fill = [this](QTableWidget *table, const QVector<DemoDb::FillCode> &rows) {
        table->setRowCount(rows.size());
        for (int i = 0; i < rows.size(); ++i) {
            const DemoDb::FillCode &task = rows.at(i);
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

    // 表格按行数收紧高度，避免两三行数据撑出大片空白。
    const auto fitHeight = [](QTableWidget *table) {
        const int rows = table->rowCount();
        const int height = table->horizontalHeader()->height() + rows * 44 + 4;
        table->setFixedHeight(qMax(height, 120));
    };
    fitHeight(m_todoTable);
    fitHeight(m_doneTable);
}

void PatientShell::openWhoStep()
{
    m_fields = m_db ? m_db->scaleFields(m_fc.scaleCode) : QVector<DemoDb::DictField>();
    m_answers = m_db ? m_db->draftAnswers(m_fc) : QHash<QString, QString>();

    m_whoTitle->setText(QStringLiteral("《%1》由谁填写？").arg(m_fc.scaleTitle));
    m_whoHint->setText(
        m_fc.respondentHint == QStringLiteral("family")
            ? QStringLiteral("系统建议：本量表通常由家属 / 知情者填写。您可以更改，选择结果会记为答案提供者。")
            : QStringLiteral("系统建议：本量表通常由患者本人填写。您可以更改，选择结果会记为答案提供者。"));
    m_selfButton->setChecked(m_fc.respondentHint != QStringLiteral("family"));
    m_familyButton->setChecked(m_fc.respondentHint == QStringLiteral("family"));
    m_steps->setCurrentIndex(1);
}

void PatientShell::openFormStep()
{
    const QString respondent = m_selfButton->isChecked() ? QStringLiteral("患者本人")
                                                         : QStringLiteral("家属 / 知情者");
    m_formTitle->setText(m_fc.scaleTitle);
    m_formRespondent->setText(QStringLiteral("答案提供者：%1").arg(respondent));
    rebuildForm();
    m_steps->setCurrentIndex(2);
}

void PatientShell::rebuildForm()
{
    auto *layout = qobject_cast<QVBoxLayout *>(m_formContent->layout());
    while (layout->count() > 0) {
        QLayoutItem *item = layout->takeAt(0);
        delete item->widget();
        delete item;
    }
    m_optionButtons.clear();

    int index = 0;
    for (const DemoDb::DictField &field : m_fields) {
        ++index;
        auto *card = new QFrame(m_formContent);
        card->setObjectName(QStringLiteral("questionCard"));
        auto *cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(18, 16, 18, 18);
        cardLayout->setSpacing(12);

        auto *headRow = new QHBoxLayout();
        headRow->setSpacing(10);

        auto *seq = new QLabel(QString::number(index), card);
        seq->setObjectName(QStringLiteral("questionSeq"));
        seq->setAlignment(Qt::AlignCenter);
        seq->setFixedSize(24, 24);
        headRow->addWidget(seq, 0, Qt::AlignTop);

        auto *label = new QLabel(field.label, card);
        label->setObjectName(QStringLiteral("questionText"));
        label->setWordWrap(true);
        headRow->addWidget(label, 1, Qt::AlignVCenter);

        if (m_answers.contains(field.fieldCode)) {
            headRow->addWidget(makeBadge(QStringLiteral("已填"), QStringLiteral("draft"), card),
                               0, Qt::AlignTop);
        }
        cardLayout->addLayout(headRow);

        auto *optionsBox = new QVBoxLayout();
        optionsBox->setSpacing(8);
        auto *group = new QButtonGroup(card);
        group->setExclusive(true);

        const int kPerRow = field.options.size() > 3 ? 3 : qMax(field.options.size(), 1);
        QHBoxLayout *row = nullptr;
        int inRow = 0;
        for (const DemoDb::DictOption &option : field.options) {
            if (inRow == 0) {
                row = new QHBoxLayout();
                row->setSpacing(8);
                optionsBox->addLayout(row);
            }
            auto *button = new QPushButton(option.label, card);
            button->setObjectName(QStringLiteral("optionButton"));
            button->setCheckable(true);
            button->setMinimumHeight(52);
            if (m_answers.value(field.fieldCode) == option.code) {
                button->setChecked(true);
            }
            group->addButton(button);
            m_optionButtons.insert(field.fieldCode + QLatin1Char('|') + option.code, button);
            row->addWidget(button, 1);
            inRow = (inRow + 1) % kPerRow;
        }
        if (row && inRow != 0) {
            for (int i = inRow; i < kPerRow; ++i) {
                row->addStretch(1);
            }
        }
        cardLayout->addLayout(optionsBox);
        layout->addWidget(card);
    }
    layout->addStretch(1);
}

void PatientShell::collectAnswers()
{
    m_answers.clear();
    for (auto it = m_optionButtons.constBegin(); it != m_optionButtons.constEnd(); ++it) {
        if (!it.value()->isChecked()) {
            continue;
        }
        const int split = it.key().indexOf(QLatin1Char('|'));
        m_answers.insert(it.key().left(split), it.key().mid(split + 1));
    }
}

void PatientShell::saveDraft()
{
    if (!m_db) {
        return;
    }
    collectAnswers();
    const QString respondent = m_selfButton->isChecked() ? QStringLiteral("患者本人")
                                                         : QStringLiteral("家属 / 知情者");
    QString err;
    if (!m_db->saveDraft(m_fc, respondent, m_info.idCard, m_answers, &err)) {
        QMessageBox::warning(this, QStringLiteral("保存草稿失败"), err);
        return;
    }
    QMessageBox::information(this, QStringLiteral("草稿已保存"),
                             QStringLiteral("已保存 %1 题，下次凭身份证号进入可继续填写。")
                                 .arg(m_answers.size()));
    m_tasks = m_db->tasksForPatient(m_info.uuid);
    rebuildTaskTable();
}

void PatientShell::submitForm()
{
    if (!m_db) {
        return;
    }
    collectAnswers();
    const QString respondent = m_selfButton->isChecked() ? QStringLiteral("患者本人")
                                                         : QStringLiteral("家属 / 知情者");
    QString err;
    if (!m_db->submit(m_fc, respondent, m_info.idCard, m_answers, &err)) {
        QMessageBox::warning(this, QStringLiteral("提交失败"), err);
        return;
    }
    emit submitted(m_fc.scaleTitle, respondent);
    m_tasks = m_db->tasksForPatient(m_info.uuid);
    rebuildTaskTable();
    m_steps->setCurrentIndex(0);
}
