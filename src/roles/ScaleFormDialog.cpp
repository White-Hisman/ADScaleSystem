#include "ScaleFormDialog.h"
#include "ShellUtil.h"

#include <QButtonGroup>
#include <QDialogButtonBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

ScaleFormDialog::ScaleFormDialog(RoleDb *db, const RoleDb::FillCode &task,
                                 const QString &operatorId, QWidget *parent)
    : QDialog(parent)
    , m_db(db)
    , m_task(task)
    , m_operatorId(operatorId)
{
    setWindowTitle(QStringLiteral("量表录入 · %1").arg(task.scaleTitle));
    resize(860, 680);

    m_fields = m_db ? m_db->scaleFields(task.scaleCode) : QVector<RoleDb::DictField>();
    m_answers = m_db ? m_db->draftAnswers(task) : QHash<QString, QString>();

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    auto *headRow = new QHBoxLayout();
    headRow->setSpacing(10);
    m_headLabel = new QLabel(QStringLiteral("%1 · %2").arg(task.patientName, task.scaleTitle), this);
    m_headLabel->setObjectName(QStringLiteral("pageTitle"));
    headRow->addWidget(m_headLabel);
    auto *badge = makeBadge(QStringLiteral("医生评定"), QStringLiteral("done"), this);
    headRow->addWidget(badge);
    headRow->addStretch(1);
    layout->addLayout(headRow);

    auto *meta = new QLabel(
        QStringLiteral("%1 · %2 · 共 %3 道选择题")
            .arg(task.patientInfo, task.visitLabel)
            .arg(m_fields.size()),
        this);
    meta->setObjectName(QStringLiteral("muted"));
    layout->addWidget(meta);

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setObjectName(QStringLiteral("formScroll"));
    m_formContent = new QWidget(scroll);
    m_formContent->setObjectName(QStringLiteral("formScrollContent"));
    auto *scrollLayout = new QVBoxLayout(m_formContent);
    scrollLayout->setContentsMargins(0, 0, 12, 4);
    scrollLayout->setSpacing(12);
    scroll->setWidget(m_formContent);
    layout->addWidget(scroll, 1);

    auto *bottom = new QHBoxLayout();
    bottom->setSpacing(10);
    auto *hint = new QLabel(
        QStringLiteral("草稿只写本地扩展层；提交后写入 scale_response / scale_result，"
                       "答案提供者记为「医生评定」。"),
        this);
    hint->setObjectName(QStringLiteral("muted"));
    hint->setWordWrap(true);
    bottom->addWidget(hint, 1);
    auto *cancelButton = new QPushButton(QStringLiteral("取消"), this);
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
    bottom->addWidget(cancelButton);
    auto *draftButton = new QPushButton(QStringLiteral("保存草稿"), this);
    connect(draftButton, &QPushButton::clicked, this, &ScaleFormDialog::saveDraft);
    bottom->addWidget(draftButton);
    auto *submitButton = new QPushButton(QStringLiteral("提交本量表"), this);
    submitButton->setObjectName(QStringLiteral("primary"));
    connect(submitButton, &QPushButton::clicked, this, &ScaleFormDialog::submitForm);
    bottom->addWidget(submitButton);
    layout->addLayout(bottom);

    rebuildForm();
}

void ScaleFormDialog::rebuildForm()
{
    auto *layout = qobject_cast<QVBoxLayout *>(m_formContent->layout());
    while (layout->count() > 0) {
        QLayoutItem *item = layout->takeAt(0);
        delete item->widget();
        delete item;
    }
    m_optionButtons.clear();

    int index = 0;
    for (const RoleDb::DictField &field : m_fields) {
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
        for (const RoleDb::DictOption &option : field.options) {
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

void ScaleFormDialog::collectAnswers()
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

void ScaleFormDialog::saveDraft()
{
    if (!m_db) {
        return;
    }
    collectAnswers();
    QString err;
    if (!m_db->saveDraft(m_task, QStringLiteral("医生"), m_operatorId, m_answers, &err)) {
        QMessageBox::warning(this, QStringLiteral("保存草稿失败"), err);
        return;
    }
    QMessageBox::information(this, QStringLiteral("草稿已保存"),
                             QStringLiteral("已保存 %1 题。").arg(m_answers.size()));
    emit saved();
    rebuildForm();
}

void ScaleFormDialog::submitForm()
{
    if (!m_db) {
        return;
    }
    collectAnswers();
    QString err;
    if (!m_db->submit(m_task, QStringLiteral("医生"), m_operatorId, m_answers, &err)) {
        QMessageBox::warning(this, QStringLiteral("提交失败"), err);
        return;
    }
    emit saved();
    accept();
}
