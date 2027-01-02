#include "ResponseDialog.h"
#include "ShellUtil.h"

#include <QDialogButtonBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

ResponseDialog::ResponseDialog(RoleDb *db, const RoleDb::FillCode &task, QWidget *parent)
    : QDialog(parent)
    , m_db(db)
{
    setWindowTitle(QStringLiteral("查看答卷 · %1").arg(task.scaleTitle));
    resize(820, 640);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    m_headLabel = new QLabel(this);
    m_headLabel->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(m_headLabel);

    auto *card = new QFrame(this);
    card->setObjectName(QStringLiteral("card"));
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(16, 14, 16, 14);
    cardLayout->setSpacing(6);
    m_metaLabel = new QLabel(card);
    m_metaLabel->setObjectName(QStringLiteral("muted"));
    m_metaLabel->setWordWrap(true);
    cardLayout->addWidget(m_metaLabel);
    layout->addWidget(card);

    m_table = new QTableWidget(this);
    m_table->setColumnCount(3);
    m_table->setHorizontalHeaderLabels({QStringLiteral("题号"), QStringLiteral("题目"),
                                        QStringLiteral("答案")});
    m_table->verticalHeader()->setVisible(false);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setAlternatingRowColors(true);
    m_table->setWordWrap(true);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
    m_table->setColumnWidth(0, 64);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    m_table->setColumnWidth(2, 300);
    layout->addWidget(m_table, 1);

    auto *closeButton = new QPushButton(QStringLiteral("关闭"), this);
    closeButton->setObjectName(QStringLiteral("primary"));
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
    auto *buttonRow = new QHBoxLayout();
    buttonRow->addStretch(1);
    buttonRow->addWidget(closeButton);
    layout->addLayout(buttonRow);

    RoleDb::ResponseDetail detail;
    QString err;
    if (!m_db || !m_db->responseDetail(task, &detail, &err)) {
        m_headLabel->setText(task.scaleTitle);
        m_metaLabel->setText(err.isEmpty() ? QStringLiteral("没有可展示的答卷。") : err);
        return;
    }

    m_headLabel->setText(QStringLiteral("%1 · %2").arg(detail.task.patientName,
                                                      detail.task.scaleTitle));
    const QString stateText = detail.state == QStringLiteral("submitted")
                                  ? QStringLiteral("已提交")
                                  : QStringLiteral("草稿");
    QStringList meta;
    meta << QStringLiteral("患者：%1（%2）").arg(detail.task.patientName, detail.task.patientInfo)
         << QStringLiteral("随访：%1").arg(detail.task.visitLabel)
         << QStringLiteral("状态：%1（修订号 %2）").arg(stateText).arg(detail.revision)
         << QStringLiteral("答案提供者：%1%2")
                .arg(detail.respondentText,
                     detail.respondentRelation.isEmpty()
                         ? QString()
                         : QStringLiteral("（%1）").arg(detail.respondentRelation))
         << QStringLiteral("已答 %1 / %2 题").arg(detail.answered).arg(detail.total);
    meta << "实际录入：" + (detail.operatorType == "doctor" ? "医生 " + detail.operatorId
                        : detail.operatorType == "family" || detail.operatorType == "informant"
                            ? QString("家属／知情者") : detail.operatorType == "patient" ? QString("患者") : QString("医务人员"));
    if (!detail.evaluatorId.isEmpty()) meta << "评定者：" + detail.evaluatorId;
    if (!detail.recordedAt.isEmpty()) {
        meta << QStringLiteral("记录时间：%1").arg(detail.recordedAt);
    }
    m_metaLabel->setText(meta.join(QStringLiteral("　·　")));

    m_table->setRowCount(detail.items.size());
    for (int i = 0; i < detail.items.size(); ++i) {
        const RoleDb::AnswerItem &item = detail.items.at(i);
        auto *seq = new QTableWidgetItem(QString::number(i + 1));
        seq->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(i, 0, seq);
        m_table->setItem(i, 1, new QTableWidgetItem(item.label));
        auto *answer = new QTableWidgetItem(item.answerText);
        if (item.answerState == QStringLiteral("blank")) {
            answer->setForeground(Qt::gray);
        }
        m_table->setItem(i, 2, answer);
    }
    m_table->resizeRowsToContents();
}
