#include "NeuropsychFormBinding.h"
#include "services/servicecontracts.h"
#include <QMessageBox>
#include <QSignalBlocker>
#include "NeuropsychScalePage.h"

#include "NeuropsychAnswerAdapter.h"
#include "NeuropsychScaleCatalog.h"
#include "NeuropsychScoring.h"
#include "app/modulecontext.h"
#include "common/appsettings.h"
#include "ui/forms/FieldEditors.h"
#include "ui/forms/FieldSpec.h"
#include "ui/forms/FormWidgets.h"
#include "ui/forms/PagedForm.h"

#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDateTime>
#include <QFont>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace ads {
namespace neuropsych {
namespace {

QString stateText(const QString &state)
{
    if (state == QLatin1String("draft"))
        return QStringLiteral("草稿");
    if (state == QLatin1String("submitted"))
        return QStringLiteral("已提交");
    if (state == QLatin1String("voided"))
        return QStringLiteral("已作废");
    return QStringLiteral("未保存");
}

QLabel *makeCaption(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("muted"));
    label->setMinimumWidth(64);
    return label;
}

} // namespace

NeuropsychScalePage::NeuropsychScalePage(const QString &scaleCode,
                                         const FieldDictionary *dictionary,
                                         ModuleContext *context,
                                         QWidget *parent)
    : QWidget(parent)
    , m_context(context)
    , m_dictionary(dictionary)
    , m_scaleCode(scaleCode)
{
    if (m_context && m_context->settings()) {
        m_operatorId = m_context->settings()->currentOperatorId();
    }
    if (m_operatorId.trimmed().isEmpty())
        m_operatorId = QStringLiteral("DEMO-OPERATOR-E");

    if (m_context) m_staffHospital = m_context->property("staffHospital").toString();
    if (!m_staffHospital.isEmpty()) m_operatorId = m_context->property("staffAccount").toString();
    buildUi();

    QString hospital = m_context && m_context->settings()
        ? m_context->settings()->currentHospitalId()
        : QString();
    if (hospital.trimmed().isEmpty())
        hospital = QStringLiteral("HOSP-DEMO-001");
    m_hospitalEdit->setText(m_staffHospital.isEmpty() ? hospital : m_staffHospital);
    // A 裁定 CO-07 / CO-18：患者上下文用 currentPatientUuid() 传递，
    // patientId 与 PatientRecord::uuid 直接等价。
    QString patient = m_context ? m_context->currentPatientUuid() : QString();
    if (patient.trimmed().isEmpty())
        patient = QStringLiteral("PT-DEMO-0001");
    if (m_staffHospital.isEmpty()) m_patientEdit->setText(patient);
    else refreshPatients();
    m_dateEdit->setDate(QDate::currentDate());
    m_responseEdit->setText(generateResponseId());

    refreshSavedSessions();
    updateEditingState();
    connect(m_dateEdit, &QDateEdit::dateChanged, this, [this] { m_dirty = true; });
    setStatus(QStringLiteral("请先核对患者及评估日期，完成后可保存草稿或提交。"));
}

void NeuropsychScalePage::buildUi()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(6, 4, 6, 4);
    outer->setSpacing(8);

    auto *title = new QLabel(shortNameForScale(m_scaleCode), this);
    title->setObjectName(QStringLiteral("sectionTitle"));
    title->setWordWrap(true);
    QFont titleFont = title->font();
    titleFont.setPointSize(17);
    titleFont.setBold(true);
    title->setFont(titleFont);
    outer->addWidget(title);

    if (m_scaleCode == "mmse") {
        auto *hint = new QLabel("医生评定 · 前十项问施测当时的时间和地点。请听取回答后记录得分，正确记 1 分，错误记 0 分。");
        hint->setWordWrap(true);
        hint->setObjectName("muted");
        outer->addWidget(hint);
    } else title->setToolTip(hintForScale(m_scaleCode));
    auto *contextBox = new QWidget(this);
    contextBox->setObjectName("assessmentMeta");
    auto *contextLayout = new QVBoxLayout(contextBox);
    contextLayout->setContentsMargins(0, 0, 0, 0);
    contextLayout->setSpacing(4);

    auto *contextRow = new QHBoxLayout();
    contextRow->setSpacing(8);
    m_hospitalEdit = new QLineEdit(contextBox);
    m_patientEdit = new QLineEdit(contextBox);
    m_responseEdit = new QLineEdit(contextBox);
    if (m_staffHospital.isEmpty()) {
        contextRow->addWidget(makeCaption("医院", contextBox));
        contextRow->addWidget(m_hospitalEdit);
        contextRow->addWidget(makeCaption("患者", contextBox));
        contextRow->addWidget(m_patientEdit);
        contextRow->addWidget(makeCaption("答卷", contextBox));
        contextRow->addWidget(m_responseEdit);
    } else {
        for (auto *edit : {m_hospitalEdit, m_patientEdit, m_responseEdit}) {
            edit->hide();
            edit->setReadOnly(true);
        }
        contextRow->addWidget(makeCaption("患者", contextBox));
        m_patientBox = new QComboBox(contextBox);
        m_patientBox->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        contextRow->addWidget(m_patientBox, 1);
        auto *refresh = new QPushButton("刷新", contextBox);
        contextRow->addWidget(refresh);
        connect(refresh, &QPushButton::clicked, this, [this] {
            if (!canChangeRecord()) return;
            refreshPatients();
            startNewResponse();
            refreshSavedSessions();
        });
        connect(m_patientBox, &QComboBox::activated, this, [this] {
            if (m_patientBox->currentData().toString() == patientId()) return;
            if (!canChangeRecord()) {
                m_patientBox->setCurrentIndex(m_patientBox->findData(patientId()));
                return;
            }
            m_patientEdit->setText(m_patientBox->currentData().toString());
            startNewResponse();
            refreshSavedSessions();
        });
    }
    contextRow->addWidget(makeCaption(QStringLiteral("评估日期"), contextBox));
    m_dateEdit = new QDateEdit(QDate::currentDate(), contextBox);
    m_dateEdit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    m_dateEdit->setCalendarPopup(true);
    contextRow->addWidget(m_dateEdit);
    if (!m_patientBox) contextRow->addStretch(1);
    contextLayout->addLayout(contextRow);

    auto *savedRow = new QHBoxLayout();
    savedRow->setSpacing(8);
    savedRow->addWidget(makeCaption(QStringLiteral("已保存答卷"), contextBox));
    m_savedCombo = new QComboBox(contextBox);
    m_savedCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    savedRow->addWidget(m_savedCombo, 1);
    m_loadButton = new QPushButton(QStringLiteral("载入选中答卷"), contextBox);
    m_newButton = new QPushButton(QStringLiteral("新建空白答卷"), contextBox);
    savedRow->addWidget(m_loadButton);
    savedRow->addWidget(m_newButton);
    contextLayout->addLayout(savedRow);
    outer->addWidget(contextBox);

    // ---- 字典驱动的分页表单 ---------------------------------------------
    m_form = new PagedFormView(this);
    if (m_dictionary)
        m_form->setScale(*m_dictionary, m_scaleCode, 5);
    bindMmseTotal(m_form);
    outer->addWidget(m_form, 1);
    for (auto *row : m_form->findChildren<FieldRow *>())
        connect(row, &FieldRow::answerEdited, this, [this] { m_dirty = true; });
    connect(m_form->actionBar(), &ActionBar::clearRequested, this, [this] { m_dirty = true; });

    m_statusLabel = new QLabel(this);
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    outer->addWidget(m_statusLabel);

    connect(m_form->actionBar(), &ActionBar::saveRequested,
            this, &NeuropsychScalePage::onSaveDraftClicked);
    connect(m_form, &PagedFormView::submitted,
            this, &NeuropsychScalePage::onFormSubmitted);
    connect(m_loadButton, &QPushButton::clicked,
            this, &NeuropsychScalePage::onLoadClicked);
    connect(m_newButton, &QPushButton::clicked,
            this, &NeuropsychScalePage::onNewClicked);
}

QString NeuropsychScalePage::scaleCode() const
{
    return m_scaleCode;
}

QString NeuropsychScalePage::scaleTitle() const
{
    return m_dictionary ? m_dictionary->scaleTitle(m_scaleCode) : m_scaleCode;
}

PagedFormView *NeuropsychScalePage::form() const
{
    return m_form;
}

QString NeuropsychScalePage::savedState() const
{
    return m_state;
}

int NeuropsychScalePage::revision() const
{
    return m_revision;
}

QString NeuropsychScalePage::responseId() const
{
    return m_responseEdit ? m_responseEdit->text().trimmed() : QString();
}

QString NeuropsychScalePage::patientId() const
{
    return m_patientEdit ? m_patientEdit->text().trimmed() : QString();
}

QString NeuropsychScalePage::statusMessage() const
{
    return m_statusText;
}

QString NeuropsychScalePage::lastError() const
{
    return m_lastError;
}

bool NeuropsychScalePage::lastPersistOk() const
{
    return m_lastPersistOk;
}

void NeuropsychScalePage::setStatus(const QString &text, bool isError)
{
    m_statusText = text;
    if (!m_statusLabel)
        return;
    m_statusLabel->setText(text);
    m_statusLabel->setForegroundRole(isError ? QPalette::Link : QPalette::WindowText);
    if (isError)
        m_lastError = text;
}

void NeuropsychScalePage::setResponseContext(const QString &hospitalId,
                                             const QString &patientId,
                                             const QString &responseId,
                                             const QString &assessmentDate)
{
    m_hospitalEdit->setText(hospitalId);
    m_patientEdit->setText(patientId);
    m_responseEdit->setText(responseId);
    const QDate date = QDate::fromString(assessmentDate, QStringLiteral("yyyy-MM-dd"));
    if (date.isValid())
        m_dateEdit->setDate(date);
}

QString NeuropsychScalePage::generateResponseId() const
{
    static quint64 sequence = 0;
    ++sequence;
    return QStringLiteral("E-%1-%2-%3")
        .arg(m_scaleCode)
        .arg(QDateTime::currentMSecsSinceEpoch())
        .arg(sequence);
}

void NeuropsychScalePage::refreshPatients()
{
    const auto previous = patientId();
    m_patientBox->clear();
    m_patientBox->addItem("请选择本院患者", QString());
    if (auto *patients = m_context->service<IPatientService>()) {
        for (const auto &p : patients->listPatients())
            if (p.hospitalId == m_staffHospital)
                m_patientBox->addItem(p.name + " · " + p.localCode, p.uuid);
    }
    m_patientBox->setCurrentIndex(qMax(0, m_patientBox->findData(previous)));
    m_patientEdit->setText(m_patientBox->currentData().toString());
}

bool NeuropsychScalePage::canChangeRecord()
{
    if (!m_dirty || m_state == "submitted") return true;
    auto choice = QMessageBox::question(this, "未保存的答卷", "切换前要保存草稿吗？",
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel);
    return choice == QMessageBox::Discard || (choice == QMessageBox::Save && saveDraft());
}

void NeuropsychScalePage::refreshSavedSessions()
{
    m_savedSessions = m_store.listSessions(m_scaleCode);
    if (!m_staffHospital.isEmpty()) {
        m_savedSessions.removeIf([this](const auto &s) {
            return s.hospitalId != m_staffHospital || s.patientId != patientId()
                || !s.responseId.startsWith("E-");
        });
    }
    m_savedCombo->clear();
    for (int index = 0; index < m_savedSessions.size(); ++index) {
        const ScaleSessionRecord &session = m_savedSessions.at(index);
        m_savedCombo->addItem(
            QStringLiteral("%1 · %2 · 第 %3 版 · %4")
                .arg(stateText(session.state), session.assessmentDate)
                .arg(session.revision).arg(session.responseId.right(6)),
            index);
    }
    if (m_savedSessions.isEmpty())
        m_savedCombo->addItem(QStringLiteral("（暂无已保存答卷）"), -1);
    m_loadButton->setEnabled(!m_savedSessions.isEmpty());
}

void NeuropsychScalePage::updateEditingState()
{
    const bool locked = m_state == "submitted" || (m_patientBox && patientId().isEmpty());
    m_dateEdit->setEnabled(!locked);
    if (m_form) {
        const ScaleAnswerSheet *sheet = m_form->sheet();
        for (int index = 0; index < sheet->count(); ++index) {
            FieldRow *row = m_form->rowOf(sheet->specAt(index).fieldCode);
            if (row)
                row->setEnabled(!locked && !(m_scaleCode == "mmse" && row->spec().fieldCode == "total"));
        }
        ActionBar *bar = m_form->actionBar();
        if (bar) {
            bar->saveButton()->setEnabled(!locked);
            bar->submitButton()->setEnabled(!locked);
            bar->clearButton()->setEnabled(!locked);
        }
    }
    if (m_loadButton)
        m_loadButton->setEnabled(!m_savedSessions.isEmpty());
}

void NeuropsychScalePage::syncSheetFromRows()
{
    if (!m_form)
        return;
    m_form->syncFromRows();
}

bool NeuropsychScalePage::buildSessionAndRecords(ScaleSessionRecord *session,
                                                 QVector<ScaleResultRecord> *records,
                                                 QString *error)
{
    QStringList errors;
    if (m_patientBox && (m_hospitalEdit->text() != m_staffHospital || patientId().isEmpty()
        || m_patientBox->findData(patientId()) < 1 || !responseId().startsWith("E-"))) {
        if (error) *error = "请选择本院患者并新建答卷。";
        return false;
    }
    const QString dateText = m_dateEdit->date().toString(QStringLiteral("yyyy-MM-dd"));
    ScaleResponseRow response;
    if (!makeResponseRow(*m_dictionary, m_scaleCode,
                         m_hospitalEdit->text(), m_patientEdit->text(),
                         m_responseEdit->text(), dateText,
                         m_revision, &response, &errors)) {
        if (error)
            *error = errors.join(QStringLiteral("；"));
        return false;
    }

    const QVector<ScaleResultRecord> built = toResultRecords(
        *m_dictionary, m_scaleCode, *m_form->sheet(), response, &errors);
    if (!errors.isEmpty()) {
        if (error)
            *error = errors.join(QStringLiteral("；"));
        return false;
    }

    ScaleSessionRecord builtSession;
    builtSession.hospitalId = response.hospitalId;
    builtSession.responseId = response.responseId;
    builtSession.patientId = response.patientId;
    builtSession.scaleCode = m_scaleCode;
    builtSession.assessmentDate = response.assessmentDate;
    builtSession.scaleVersion = QStringLiteral("v1.0.0");
    builtSession.submitterId = m_operatorId;
    builtSession.evaluatorId = m_operatorId;
    builtSession.state = QStringLiteral("draft");
    builtSession.elapsedMs = 0;
    builtSession.notes = QStringLiteral("E 通用字典驱动页面（第六阶段 E-02）");
    builtSession.revision = m_revision;

    if (session)
        *session = builtSession;
    if (records)
        *records = built;
    return true;
}

void NeuropsychScalePage::onSaveDraftClicked()
{
    saveDraft();
}

bool NeuropsychScalePage::saveDraft()
{
    m_lastPersistOk = false;
    if (m_state == QLatin1String("submitted")) {
        setStatus(QStringLiteral("该答卷已提交并锁定，不能保存草稿；请新建空白答卷或载入草稿。"), true);
        return false;
    }

    syncSheetFromRows();
    QString scoreMessage;
    if (recalculateDerived(m_scaleCode, m_form->sheet(), &scoreMessage)) {
        m_form->refreshFromSheet();
        m_form->refreshProgress();
    }

    const QStringList errors = validateSheetAnswers(*m_dictionary, m_scaleCode,
                                                    *m_form->sheet(), false);
    if (!errors.isEmpty()) {
        setStatus(QStringLiteral("草稿未保存：%1").arg(errors.join(QStringLiteral("；"))), true);
        return false;
    }

    ScaleSessionRecord session;
    QVector<ScaleResultRecord> records;
    QString error;
    if (!buildSessionAndRecords(&session, &records, &error)) {
        setStatus(QStringLiteral("草稿未保存：%1").arg(error), true);
        return false;
    }
    if (!m_store.saveDraft(session, records, &error)) {
        setStatus(QStringLiteral("草稿保存失败：%1").arg(error), true);
        return false;
    }

    m_state = QStringLiteral("draft");
    m_dirty = false;
    m_lastPersistOk = true;
    m_lastError.clear();
    setStatus(QStringLiteral("已保存 %1 项，稍后可继续填写。")
                  .arg(records.size()));
    if (m_form->statusLabel())
        m_form->statusLabel()->setText(QStringLiteral("草稿已保存"));
    refreshSavedSessions();
    updateEditingState();
    return true;
}

bool NeuropsychScalePage::submitCurrent()
{
    m_lastPersistOk = false;
    if (m_state == QLatin1String("submitted")) {
        setStatus(QStringLiteral("该答卷已提交并锁定；请新建空白答卷或载入草稿。"), true);
        return false;
    }
    if (!m_form->submit())
        return false;
    return m_lastPersistOk;
}

void NeuropsychScalePage::onFormSubmitted(bool ok, int errors)
{
    if (!ok) {
        setStatus(QStringLiteral("校验未通过（%1 处）：请按红色提示修正后再提交。").arg(errors), true);
        return;
    }
    if (m_state == QLatin1String("submitted"))
        return;

    m_lastPersistOk = false;
    syncSheetFromRows();
    QString scoreMessage;
    if (recalculateDerived(m_scaleCode, m_form->sheet(), &scoreMessage)) {
        m_form->refreshFromSheet();
        m_form->refreshProgress();
    }

    const QStringList errorsFound = validateSheetAnswers(*m_dictionary, m_scaleCode,
                                                         *m_form->sheet(), true);
    if (!errorsFound.isEmpty()) {
        setStatus(QStringLiteral("提交被拦截：%1").arg(errorsFound.join(QStringLiteral("；"))), true);
        return;
    }

    ScaleSessionRecord session;
    QVector<ScaleResultRecord> records;
    QString error;
    if (!buildSessionAndRecords(&session, &records, &error)) {
        setStatus(QStringLiteral("提交被拦截：%1").arg(error), true);
        return;
    }

    const ScaleStore::SubmitStatus status =
        m_store.submitResponse(session, records, m_revision, &error);
    if (status != ScaleStore::SubmitStatus::Ok) {
        setStatus(QStringLiteral("写入统一结果表失败：%1").arg(error), true);
        return;
    }

    m_state = QStringLiteral("submitted");
    m_dirty = false;
    m_lastPersistOk = true;
    m_lastError.clear();
    QString message = QStringLiteral("提交成功（第 %1 版，共 %2 项）。")
                          .arg(m_revision)
                          .arg(records.size());
    if (!scoreMessage.isEmpty())
        message += QStringLiteral(" ") + scoreMessage;
    setStatus(message);
    if (m_form->statusLabel())
        m_form->statusLabel()->setText(QStringLiteral("已提交 · 第 %1 版").arg(m_revision));
    refreshSavedSessions();
    updateEditingState();
}

bool NeuropsychScalePage::loadSaved(const QString &hospitalId, const QString &responseId)
{
    m_lastPersistOk = false;
    const ScaleSessionRecord session = m_store.loadSession(hospitalId, responseId);
    if (m_patientBox && (hospitalId != m_staffHospital || session.patientId != patientId()
        || patientId().isEmpty() || !responseId.startsWith("E-"))) {
        setStatus("仅可载入当前患者在此模块的答卷。", true);
        return false;
    }
    if (session.responseId.isEmpty()) {
        setStatus(QStringLiteral("未找到已保存答卷（%1 / %2）。").arg(hospitalId, responseId), true);
        return false;
    }
    if (session.scaleCode != m_scaleCode) {
        setStatus(QStringLiteral("所选答卷属于量表“%1”，不能载入当前“%2”页面。")
                      .arg(session.scaleCode, m_scaleCode), true);
        return false;
    }

    QVector<ScaleResultRecord> records;
    if (session.state == QLatin1String("draft"))
        records = m_store.loadDraftResults(hospitalId, responseId);
    else
        records = m_store.listResults(hospitalId, responseId);

    QStringList errors;
    ScaleAnswerSheet sheet;
    if (!fromResultRecords(*m_dictionary, m_scaleCode, records, &sheet, &errors)) {
        setStatus(QStringLiteral("读取已保存答卷失败：%1").arg(errors.join(QStringLiteral("；"))), true);
        return false;
    }

    *m_form->sheet() = sheet;
    m_form->refreshFromSheet();
    m_form->refreshProgress();
    m_form->goToPage(0);
    setResponseContext(session.hospitalId, session.patientId, session.responseId,
                       session.assessmentDate);
    m_dirty = false;
    m_revision = session.revision > 0 ? session.revision : 1;
    m_state = session.state.isEmpty() ? QStringLiteral("draft") : session.state;
    updateEditingState();
    m_lastError.clear();
    setStatus(QStringLiteral("已载入%1答卷，共 %2 项记录，第 %3 版。")
                  .arg(stateText(m_state), QString::number(records.size()))
                  .arg(m_revision));
    if (m_form->statusLabel())
        m_form->statusLabel()->setText(m_state == QLatin1String("submitted")
            ? QStringLiteral("已提交答卷：只读")
            : QStringLiteral("已载入本地草稿"));
    return true;
}

void NeuropsychScalePage::startNewResponse()
{
    if (!m_form)
        return;
    ScaleAnswerSheet *sheet = m_form->sheet();
    for (int index = 0; index < sheet->count(); ++index)
        sheet->clearAnswerAt(index);
    m_form->refreshFromSheet();
    m_form->refreshProgress();
    m_form->goToPage(0);

    m_state = QStringLiteral("none");
    m_revision = 1;
    m_lastPersistOk = false;
    m_lastError.clear();
    m_responseEdit->setText(generateResponseId());
    m_dateEdit->setDate(QDate::currentDate());
    m_dirty = false;
    if (m_form->statusLabel())
        m_form->statusLabel()->clear();
    updateEditingState();
    setStatus(QStringLiteral("已新建空白答卷，至少完成一项标有「核心」的题目后可提交。"));
}

void NeuropsychScalePage::onLoadClicked()
{
    const QVariant data = m_savedCombo->currentData();
    const int index = data.isValid() ? data.toInt() : -1;
    if (index < 0 || index >= m_savedSessions.size()) {
        setStatus(QStringLiteral("请先选择一份已保存答卷。"), true);
        return;
    }
    const ScaleSessionRecord session = m_savedSessions.at(index);
    if (!canChangeRecord()) return;
    loadSaved(session.hospitalId, session.responseId);
}

void NeuropsychScalePage::onNewClicked()
{
    if (!canChangeRecord()) return;
    startNewResponse();
}

} // namespace neuropsych
} // namespace ads
