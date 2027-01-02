#include "scales/neuropsych/common/NeuropsychFormBinding.h"
#include "ScaleFormDialog.h"
#include "data/ScaleStore.h"
#include "scales/neuropsych/common/NeuropsychAnswerAdapter.h"
#include "ui/forms/FieldEditors.h"
#include "ui/forms/FormWidgets.h"
#include "ui/forms/PagedForm.h"

#include <QComboBox>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

ScaleFormDialog::ScaleFormDialog(RoleDb *db, const RoleDb::FillCode &task,
                                 const QString &operatorId, QWidget *parent)
    : QDialog(parent), m_db(db), m_task(task)
{
    setWindowTitle(task.scaleTitle + " · " + task.patientName);
    resize(1060, 740);
    auto *layout = new QVBoxLayout(this);
    if (!db->canAccessTask(task, true)) {
        layout->addWidget(new QLabel("此任务不可填写，请返回列表刷新。"));
        return;
    }
    const bool staff = !operatorId.isEmpty();
    auto *header = new QLabel(task.patientName + "  ·  " + task.visitLabel + "  ·  " + task.scaleTitle);
    header->setObjectName("sectionTitle");
    header->setWordWrap(true);
    layout->addWidget(header);
    if (task.scaleCode == "mmse") {
        auto *note = new QLabel("前 10 项询问施测当时的时间和地点。听取回答后，正确记 1 分，错误记 0 分。");
        note->setWordWrap(true);
        layout->addWidget(note);
    }
    auto *identity = new QHBoxLayout;
    identity->addWidget(new QLabel("答案提供者"));
    m_source = new QComboBox;
    if (task.scaleCode != "mmse") {
        m_source->addItem("患者本人", "patient");
        m_source->addItem("家属／知情者", "informant");
    }
    if (staff) m_source->addItem("医生评定", "clinician");
    m_source->setCurrentIndex(qMax(0, m_source->findData(task.respondentHint == "family" ? "informant"
                                        : task.respondentHint == "clinician" ? "clinician" : "patient")));
    identity->addWidget(m_source);
    m_relation = new QComboBox;
    m_relation->setEditable(true);
    m_relation->addItems({"", "配偶", "子女", "父母", "兄弟姐妹", "其他亲属", "照护者"});
    m_relation->setPlaceholderText("请选择或输入关系");
    m_relation->setAccessibleName("与患者的关系");
    auto *relationLabel = new QLabel("与患者的关系");
    identity->addWidget(relationLabel);
    identity->addWidget(m_relation);
    identity->addStretch();
    auto *operatorLabel = new QLabel;
    identity->addWidget(operatorLabel);
    layout->addLayout(identity);
    m_form = new PagedFormView;
    m_form->setScale(db->dictionary(), task.scaleCode, 5, !staff);
    ads::neuropsych::bindMmseTotal(m_form);
    layout->addWidget(m_form, 1);
    m_feedback = new QLabel;
    m_feedback->setWordWrap(true);
    layout->addWidget(m_feedback);
    if (task.sessionState == "draft") {
        RoleDb::ResponseDetail detail;
        QString reason;
        QStringList errors;
        const auto rows = ads::ScaleStore().loadDraftResults(task.hospitalCode, RoleDb::responseIdFor(task));
        ScaleAnswerSheet restored;
        if (!db->responseDetail(task, &detail, &reason)
            || !ads::neuropsych::fromResultRecords(db->dictionary(), task.scaleCode, rows, &restored, &errors)) {
            m_feedback->setText("草稿无法载入，请联系医生。" + reason + errors.join("；"));
            m_form->setDisabled(true);
            return;
        }
        for (int i = 0; i < restored.count(); ++i) {
            const int dest = m_form->sheet()->indexOf(restored.specAt(i).fieldCode);
            if (dest >= 0) m_form->sheet()->setAnswerAt(dest, restored.answerAt(i));
            else if (restored.isCollected(i)) {
                m_feedback->setText("草稿包含医务人员评定结果，请由医生继续录入。");
                m_form->setDisabled(true);
                return;
            }
        }
        m_form->refreshFromSheet();
        m_form->refreshProgress();
        m_source->setCurrentIndex(qMax(0, m_source->findData(detail.respondentType)));
        m_relation->setCurrentText(detail.respondentRelation);
    }
    auto updateSource = [=, this] {
        const bool family = m_source->currentData() == "informant";
        m_relation->setVisible(family);
        relationLabel->setVisible(family);
        operatorLabel->setText(staff ? "录入医生  " + operatorId
                                     : family ? "由家属／知情者录入" : "由患者本人录入");
    };
    updateSource();
    auto edited = [this] {
        m_dirty = true;
        m_feedback->setText("有未保存的修改");
    };
    connect(m_source, &QComboBox::currentIndexChanged, this, updateSource);
    connect(m_source, &QComboBox::currentIndexChanged, this, edited);
    connect(m_relation, &QComboBox::currentTextChanged, this, edited);
    for (auto *row : m_form->findChildren<FieldRow *>())
        connect(row, &FieldRow::answerEdited, this, edited);
    connect(m_form->actionBar(), &ActionBar::clearRequested, this, edited);
    connect(m_form->actionBar(), &ActionBar::saveRequested, this, [this] {
        m_feedback->setText("正在保存…");
        m_feedback->repaint();
        persist(false);
    });
    connect(m_form, &PagedFormView::submitted, this, [this](bool ok) {
        if (ok && QMessageBox::question(this, "确认提交", "提交后仅可查看。确认这份答卷已完成？",
                         QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes)
            persist(true);
    });
    for (auto *button : findChildren<QPushButton *>()) button->setAutoDefault(false);
}

bool ScaleFormDialog::persist(bool submit)
{
    m_form->syncFromRows();
    QString error;
    if (!m_db->saveTask(m_task, *m_form->sheet(), m_source->currentData().toString(),
                        m_relation->currentText(), submit, &error)) {
        m_feedback->setText(error);
        QMessageBox::warning(this, "未保存", error);
        return false;
    }
    m_dirty = false;
    m_feedback->setText(submit ? "已提交" : "草稿已保存，可稍后继续填写。");
    if (submit) {
        QMessageBox::information(this, "提交成功", "答卷已提交，可在列表中查看。");
        accept();
    }
    return true;
}

void ScaleFormDialog::reject()
{
    if (m_dirty) {
        auto result = QMessageBox::question(this, "离开量表", "是否保存当前修改？",
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel);
        if (result == QMessageBox::Cancel || (result == QMessageBox::Save && !persist(false))) return;
    }
    QDialog::reject();
}
