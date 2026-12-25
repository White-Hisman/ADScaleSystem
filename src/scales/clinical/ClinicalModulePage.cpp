#include "ClinicalModulePage.h"

#include "app/modulecontext.h"
#include "common/appsettings.h"
#include "generalinfo/GeneralInfoPage.h"
#include "scaleform/ScaleFormWidget.h"
#include "ClinicalDictionary.h"
#include "services/servicecontracts.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QTabBar>
#include <QVBoxLayout>

namespace ads {

ClinicalModulePage::ClinicalModulePage(ModuleContext *context, QWidget *parent)
    : QWidget(parent)
    , m_context(context)
    , m_store(context->service<IAssessmentService>())
{
    setObjectName("clinicalModulePage");
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 12, 16, 12);
    layout->setSpacing(8);

    auto *header = new QHBoxLayout;
    auto *title = new QLabel(tr("临床资料与量表"));
    title->setObjectName("pageTitle");
    header->addWidget(title);
    header->addSpacing(10);
    m_visit = new QComboBox;
    m_visit->setObjectName("clinicalVisit");
    m_visit->setAccessibleName(tr("患者及随访"));
    m_visit->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    header->addWidget(m_visit, 1);
    auto *refresh = new QPushButton(tr("刷新随访"));
    header->addWidget(refresh);
    m_showAll = new QPushButton(tr("全部患者"));
    header->addWidget(m_showAll);
    connect(m_showAll, &QPushButton::clicked, this, [this] {
        if (confirmDiscard()) {
            m_context->setCurrentPatientUuid({});
            m_patientFilter.clear();
            refreshVisits();
        }
    });
    layout->addLayout(header);
    auto *notice = new QLabel(tr("仅使用虚构资料。草稿保存在本地，提交后写入统一结果库。基线请先保存既往史和个人史，再回一般资料提交。"));
    notice->setObjectName("hint");
    notice->setWordWrap(true);
    layout->addWidget(notice);

    m_tabs = new QTabBar;
    m_tabs->setExpanding(true);
    m_tabs->setUsesScrollButtons(true);
    m_pages = new QStackedWidget;
    m_general = new clinical::GeneralInfoPage(nullptr);
    m_pages->addWidget(m_general);
    m_tabs->addTab(tr("一般资料"));
    const auto addScale = [this](const clinical::ScaleDefinition &definition) {
        auto *form = new clinical::ScaleFormWidget(definition);
        m_pages->addWidget(form);
        m_tabs->addTab(definition.shortName);
        connect(form, &clinical::ScaleFormWidget::answersChanged, this, [this, form] {
            if (m_loading || form != m_form)
                return;
            markDirty();
            const auto warnings = form->consistencyWarnings();
            showMessage(warnings.isEmpty() ? tr("有未保存的修改") : warnings.first().message);
            const int n = form->answeredCount();
            const int count = form->visibleCount();
            m_progress->setText(form->definition().hasTotal && n == count
                ? tr("总分 %1 / %2").arg(form->totalScore()).arg(form->definition().totalMax)
                : tr("已答 %1 / %2").arg(n).arg(count));
        });
    };
    const auto &dict = clinical::ClinicalDictionary::instance();
    for (const auto &form : dict.forms)
        addScale(form);
    layout->addWidget(m_tabs);

    auto *people = new QHBoxLayout;
    people->addWidget(new QLabel(tr("答案提供者")));
    m_respondent = new QComboBox;
    m_respondent->setAccessibleName(tr("答案提供者"));
    for (auto role : {RespondentType::Patient, RespondentType::Informant, RespondentType::Clinician})
        m_respondent->addItem(respondentTypeName(role), int(role));
    people->addWidget(m_respondent);
    people->addWidget(new QLabel(tr("录入者")));
    m_operator = new QLineEdit;
    m_operator->setObjectName("clinicalOperator");
    m_operator->setAccessibleName(tr("录入者"));
    m_operator->setPlaceholderText(tr("姓名或工号"));
    people->addWidget(m_operator, 1);
    m_slot = new QComboBox;
    m_slot->setAccessibleName(tr("HAMD 独立评定记录"));
    m_slot->addItems({tr("评定一"), tr("评定二")});
    people->addWidget(m_slot);
    m_assessorLabel = new QLabel(tr("评定者"));
    people->addWidget(m_assessorLabel);
    m_assessor = new QLineEdit;
    m_assessor->setAccessibleName(tr("评定者"));
    m_assessor->setPlaceholderText(tr("姓名或工号"));
    people->addWidget(m_assessor, 1);
    layout->addLayout(people);
    layout->addWidget(m_pages, 1);

    auto *actions = new QHBoxLayout;
    m_status = new QLabel;
    m_status->setObjectName("clinicalStatus");
    m_status->setTextFormat(Qt::PlainText);
    m_status->setWordWrap(true);
    actions->addWidget(m_status, 1);
    m_progress = new QLabel;
    actions->addWidget(m_progress);
    auto *reload = new QPushButton(tr("重新加载"));
    m_save = new QPushButton(tr("保存草稿"));
    m_submit = new QPushButton(tr("提交"));
    m_submit->setObjectName("primary");
    actions->addWidget(reload);
    actions->addWidget(m_save);
    actions->addWidget(m_submit);
    layout->addLayout(actions);

    connect(m_general, &clinical::GeneralInfoPage::dirtyChanged, this,
            [this](bool dirty) { if (dirty) markDirty(); });
    connect(m_operator, &QLineEdit::textEdited, this, &ClinicalModulePage::markDirty);
    connect(m_assessor, &QLineEdit::textEdited, this, &ClinicalModulePage::markDirty);
    connect(m_respondent, &QComboBox::activated, this, &ClinicalModulePage::markDirty);
    connect(m_save, &QPushButton::clicked, this, [this] { save(false); });
    connect(m_submit, &QPushButton::clicked, this, [this] { save(true); });
    connect(reload, &QPushButton::clicked, this, [this] {
        if (confirmDiscard())
            openRecord();
    });
    connect(refresh, &QPushButton::clicked, this, [this] {
        if (confirmDiscard())
            refreshVisits();
    });
    const auto switchRecord = [this](int) {
        if (confirmDiscard()) {
            openRecord();
        } else {
            const QSignalBlocker a(m_tabs), b(m_visit), c(m_slot);
            m_tabs->setCurrentIndex(m_tabIndex);
            m_visit->setCurrentIndex(m_visitIndex);
            m_slot->setCurrentIndex(m_slotIndex);
        }
    };
    connect(m_visit, &QComboBox::currentIndexChanged, this, switchRecord);
    connect(m_tabs, &QTabBar::currentChanged, this, switchRecord);
    connect(m_slot, &QComboBox::currentIndexChanged, this, switchRecord);
    // MainWindow 缓存页面。首次构造和后续按患者跳转都需要处理。
    connect(context, &ModuleContext::activateModuleRequested, this, [this](const QString &module) {
        if (module == "scale-clinical")
            activatePatient(m_context->currentPatientUuid());
    });
    activatePatient(context->currentPatientUuid());
}

void ClinicalModulePage::activatePatient(const QString &uuid)
{
    if (m_dirty) {
        if (uuid == m_key.patientUuid || uuid.isEmpty())
            return;
        if (!confirmDiscard()) {
            m_context->setCurrentPatientUuid(m_key.patientUuid);
            return;
        }
    }
    m_patientFilter = uuid;
    refreshVisits();
}

void ClinicalModulePage::refreshVisits()
{
    const QSignalBlocker blocker(m_visit);
    m_visit->clear();
    m_encounters.clear();
    auto *patients = m_context->service<IPatientService>();
    auto *visits = m_context->service<IVisitService>();
    m_showAll->setVisible(!m_patientFilter.isEmpty());
    m_emptyReason = tr("没有可用的随访，请先登记患者和随访，再刷新列表。");
    if (!patients || !visits) {
        m_emptyReason = tr("患者或随访服务未注册，暂时无法加载临床记录。");
    } else {
        if (!m_patientFilter.isEmpty())
            m_emptyReason = tr("找不到指定患者，请返回患者管理核对患者全局 ID。");
        int selected = -1;
        int latest = -1;
        const auto list = patients->listPatients();
        for (const auto &p : list) {
            if (p.uuid.isEmpty() || (!m_patientFilter.isEmpty() && p.uuid != m_patientFilter))
                continue;
            if (!m_patientFilter.isEmpty())
                m_emptyReason = tr("患者 %1 尚无可用随访，请登记随访后点击“刷新随访”。").arg(p.localCode);
            const auto records = visits->listVisits(p.uuid);
            for (const auto &v : records) {
                if (v.uuid.isEmpty() || v.patientUuid != p.uuid)
                    continue;
                m_encounters.append({p, v});
                m_visit->addItem(tr("%1  %2 · %3 %4").arg(p.name, p.localCode,
                                    visitTypeName(v.type), v.date.toString(Qt::ISODate)), v.uuid);
                m_visit->setItemData(m_visit->count() - 1, v.uuid, Qt::ToolTipRole);
                if (v.uuid == m_key.visitUuid && p.uuid == m_key.patientUuid)
                    selected = m_encounters.size() - 1;
                if (!m_patientFilter.isEmpty() && (latest < 0 || v.date > m_encounters.at(latest).visit.date))
                    latest = m_encounters.size() - 1;
            }
        }
        if (selected >= 0 || latest >= 0)
            m_visit->setCurrentIndex(selected >= 0 ? selected : latest);
    }
    openRecord();
}

void ClinicalModulePage::openRecord()
{
    m_loading = true;
    m_dirty = false;
    m_visitIndex = m_visit->currentIndex();
    m_tabIndex = m_tabs->currentIndex();
    m_slotIndex = m_slot->currentIndex();
    m_pages->setCurrentIndex(m_tabIndex);
    m_form = qobject_cast<clinical::ScaleFormWidget *>(m_pages->currentWidget());
    const QString code = m_form ? m_form->definition().code : QStringLiteral("GENERAL");
    const bool professional = code == "HAMD" || code == "HAMA" || code == "EXAM_DIAGNOSIS";
    const bool part = code == "PAST_HISTORY" || code == "PERSONAL_HISTORY";
    m_submit->setVisible(!part);
    m_submit->setText(code == "GENERAL" ? tr("提交三页基线资料") : tr("提交"));
    m_save->setText(part ? tr("保存本页草稿") : tr("保存草稿"));
    m_slot->setVisible(code == "HAMD");
    m_assessor->setVisible(professional);
    m_assessorLabel->setVisible(professional);
    m_progress->clear();
    m_pages->setVisible(false);
    m_save->setEnabled(false);
    m_submit->setEnabled(false);
    m_respondent->setEnabled(false);
    m_operator->setEnabled(false);
    m_assessor->setEnabled(false);
    m_operator->clear();
    m_assessor->clear();
    if (m_visitIndex < 0) {
        m_key = {};
        m_record = {};
        showMessage(m_emptyReason, true);
        m_loading = false;
        return;
    }
    const auto &entry = m_encounters.at(m_visitIndex);
    m_key = {entry.patient.hospitalId, entry.patient.uuid, entry.visit.uuid, code,
             code == "HAMD" ? m_slotIndex + 1 : 1, entry.visit.date};
    if (entry.patient.hospitalId.trimmed().isEmpty()) {
        showMessage(tr("该患者缺少医院编码，请在患者服务中补齐后刷新随访。暂时无法录入。"), true);
        m_loading = false;
        return;
    }
    QString error;
    if (!m_store.load(m_key, m_record, error)) {
        showMessage(error, true);
        m_loading = false;
        return;
    }

    const bool fresh = !m_record.created.isValid();
    const bool editable = !m_record.submitted.isValid();
    const auto *settings = m_context->settings();
    m_operator->setText(fresh && settings ? settings->currentOperatorId() : m_record.operatorId);
    m_assessor->setText(m_record.assessor);
    const int role = professional ? int(RespondentType::Clinician)
                                  : fresh ? int(RespondentType::Patient) : m_record.respondent.toInt();
    m_respondent->setCurrentIndex(m_respondent->findData(role));
    m_respondent->setEnabled(editable && !professional && code != "SCD_Q9" && code != "GDS" && code != "SCENARIO");
    m_operator->setEnabled(editable);
    m_assessor->setEnabled(editable);

    if (m_form) {
        m_form->setAnswers(m_record.answers);
        if (m_record.total)
            m_progress->setText(tr("总分 %1 / %2").arg(*m_record.total).arg(m_form->definition().totalMax));
        else
            m_progress->setText(tr("已答 %1 / %2").arg(m_form->answeredCount()).arg(m_form->visibleCount()));
    } else {
        auto data = clinical::GeneralInfoData::fromFieldMap(m_record.answers);
        if (fresh) {
            data.name = entry.patient.name;
            data.birthDate = entry.patient.birth;
            if (entry.patient.gender == "男" || entry.patient.gender == "女")
                data.gender = entry.patient.gender == "男" ? 1 : 2;
            data.startDate = entry.visit.date;
        }
        m_general->setEmbeddedData(data);
    }
    // 只锁定录入区，保留滚动条以便回看长表。
    auto *scroll = m_pages->currentWidget()->findChild<QScrollArea *>();
    if (scroll && scroll->widget()) {
        scroll->widget()->setEnabled(editable);
        scroll->verticalScrollBar()->setValue(0);
    }
    m_save->setEnabled(editable);
    m_submit->setEnabled(editable);
    m_pages->show();
    showRecordStatus();
    m_loading = false;
}

void ClinicalModulePage::save(bool submit)
{
    if (m_visitIndex < 0 || m_record.submitted.isValid())
        return;
    auto next = m_record;
    next.operatorId = m_operator->text().trimmed();
    next.respondent = m_respondent->currentData().toString();
    next.assessor = m_assessor->text().trimmed();
    if (submit && next.operatorId.isEmpty()) {
        showMessage(tr("请填写实际录入者。"), true);
        m_operator->setFocus();
        return;
    }
    if (submit && (m_key.scale == "HAMD" || m_key.scale == "HAMA") && next.assessor.isEmpty()) {
        showMessage(tr("请填写本份量表的评定者。"), true);
        m_assessor->setFocus();
        return;
    }
    next.version = "v1.0.0";
    next.total.reset();
    if (m_form) {
        const auto issues = m_form->validate(submit);
        m_form->showIssues(issues);
        if (!issues.isEmpty()) {
            showMessage(tr("有 %1 处需要修改，已定位到第一处。").arg(issues.size()), true);
            return;
        }
        next.answers = m_form->answers();
        if (m_form->definition().hasTotal && m_form->isComplete())
            next.total = m_form->totalScore();
    } else {
        clinical::GeneralInfoData data;
        if (!m_general->collectValidated(submit, data)) {
            showMessage(tr("请检查一般资料中的提示。"), true);
            return;
        }
        next.answers = data.toFieldMap();
    }
    if (submit) {
        const auto title = m_form ? m_tabs->tabText(m_tabIndex) : tr("一般资料、既往史和个人史");
        QString prompt = tr("确认提交 %1 的《%2》？提交后写入统一结果库并锁定。")
            .arg(m_encounters.at(m_visitIndex).patient.name, title);
        if (m_form && !m_form->consistencyWarnings().isEmpty())
            prompt += "\n" + m_form->consistencyWarnings().first().message;
        if (QMessageBox::question(this, tr("确认提交"), prompt, QMessageBox::Yes | QMessageBox::No,
                                  QMessageBox::No) != QMessageBox::Yes)
            return;
    }
    QString error;
    if (!m_store.save(m_key, next, submit, error)) {
        showMessage(error, true);
        return;
    }
    m_record = next;
    m_dirty = false;
    if (submit) {
        openRecord();
        return;
    }
    if (m_form) {
        m_form->markSaved();
        if (m_key.scale == "PAST_HISTORY" || m_key.scale == "PERSONAL_HISTORY") {
            const auto missing = m_form->validate(true);
            if (!missing.isEmpty()) {
                m_form->showIssues(missing);
                showMessage(tr("草稿已保存。提交基线前，本页还有 %1 项待补充。").arg(missing.size()));
                return;
            }
        }
    } else
        m_general->setEmbeddedData(clinical::GeneralInfoData::fromFieldMap(next.answers));
    showRecordStatus();
}

void ClinicalModulePage::showRecordStatus()
{
    if (m_record.submitted.isValid())
        showMessage(tr("已提交 · %1 · 只读").arg(m_record.submitted.toLocalTime().toString("yyyy-MM-dd HH:mm")));
    else if (m_record.created.isValid() && m_record.updated.isValid())
        showMessage(tr("草稿已保存 · %1").arg(m_record.updated.toLocalTime().toString("yyyy-MM-dd HH:mm")));
    else
        showMessage(tr("未开始"));
}

void ClinicalModulePage::markDirty()
{
    if (!m_loading) {
        m_dirty = true;
        showMessage(tr("有未保存的修改"));
    }
}

bool ClinicalModulePage::confirmDiscard()
{
    return !m_dirty || QMessageBox::question(this, tr("未保存的修改"),
        tr("放弃当前修改并重新加载？如需保留，请先保存草稿。"),
        QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel) == QMessageBox::Discard;
}

void ClinicalModulePage::showMessage(const QString &text, bool error)
{
    m_status->setStyleSheet(error ? QStringLiteral("color: #b42318;") : QString());
    m_status->setText(text);
}

} // namespace ads
