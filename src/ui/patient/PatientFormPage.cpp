#include "PatientFormPage.h"

#include "PatientRules.h"
#include "PatientServiceAdapter.h"
#include "ui/theme/Theme.h"
#include "ui/widgets/CommonWidgets.h"

#include <QComboBox>
#include <QDateEdit>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QVBoxLayout>

namespace {

// 未配置医院服务时的兜底提示，避免把「没有医院」误判成表单填写错误。
QString noHospitalMessage()
{
    return QStringLiteral("未配置建档医院（医院编码）：请先由医院管理登记医院，"
                          "或接入患者数据服务后重试");
}

}

PatientFormPage::PatientFormPage(PatientServiceAdapter *store, QWidget *parent)
    : QWidget(parent)
    , m_repo(store)
{
    buildUi();
}

void PatientFormPage::setHospitals(const QVector<HospitalOption> &hospitals)
{
    m_hospitals = hospitals;
    rebuildHospitalCombo(currentHospitalId());
}

void PatientFormPage::rebuildHospitalCombo(const QString &keepId)
{
    m_hospital->blockSignals(true);
    m_hospital->clear();

    for (const HospitalOption &option : m_hospitals) {
        m_hospital->addItem(option.display(), option.id);
        m_hospital->setItemData(m_hospital->count() - 1, option.name, Qt::UserRole + 1);
    }

    if (m_hospital->count() == 0)
        m_hospital->addItem(QStringLiteral("未配置建档医院"));

    int index = keepId.isEmpty() ? 0 : m_hospital->findData(keepId);
    m_hospital->setCurrentIndex(index >= 0 ? index : 0);
    m_hospital->blockSignals(false);
}

int PatientFormPage::hospitalCount() const
{
    return m_hospitals.size();
}

QString PatientFormPage::currentHospitalId() const
{
    if (m_hospitals.isEmpty() || !m_hospital || m_hospital->currentIndex() < 0)
        return QString();
    return m_hospital->currentData().toString();
}

QString PatientFormPage::hospitalDisplayName(const QString &hospitalId) const
{
    for (const HospitalOption &option : m_hospitals) {
        if (option.id == hospitalId)
            return option.name;
    }

    // 历史记录补入的候选：显示名放在 UserRole+1，取不到时退回编码本身。
    if (m_hospital) {
        const int index = m_hospital->findData(hospitalId);
        if (index >= 0) {
            const QString name = m_hospital->itemData(index, Qt::UserRole + 1).toString();
            if (!name.isEmpty())
                return name;
        }
    }

    return hospitalId;
}

void PatientFormPage::buildUi()
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    m_header = new PageHeader(QStringLiteral("新增患者"), QStringLiteral("带 * 的字段为必填项"), this);
    QPushButton *saveButton = m_header->addAction(QStringLiteral("保存"), true);
    QPushButton *cancelButton = m_header->addAction(QStringLiteral("取消"));
    connect(saveButton, &QPushButton::clicked, this, &PatientFormPage::submit);
    connect(cancelButton, &QPushButton::clicked, this, &PatientFormPage::cancelled);
    layout->addWidget(m_header);

    m_summary = new QLabel(this);
    m_summary->setObjectName(QStringLiteral("errorSummary"));
    m_summary->setVisible(false);
    m_summary->setWordWrap(true);
    layout->addWidget(m_summary);

    auto *columns = new QHBoxLayout();
    columns->setSpacing(12);

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setWidget(buildFormColumn());

    columns->addWidget(scroll, 1);
    columns->addWidget(buildAssistColumn());
    layout->addLayout(columns, 1);
}

QWidget *PatientFormPage::buildFormColumn()
{
    auto *container = new QWidget();
    auto *layout = new QVBoxLayout(container);
    layout->setContentsMargins(0, 0, 8, 0);
    layout->setSpacing(12);

    auto *basic = new SectionCard(QStringLiteral("基本信息"), container);

    m_codeValue = new QLabel(QStringLiteral("保存后自动生成"), container);
    m_codeValue->setObjectName(QStringLiteral("fieldValue"));
    FormField *codeField = new FormField(QStringLiteral("病历号"), m_codeValue, false, container);

    m_name = new QLineEdit(container);
    m_name->setPlaceholderText(QStringLiteral("请输入患者姓名"));
    m_name->setMaxLength(20);
    m_nameField = new FormField(QStringLiteral("姓名"), m_name, true, container);

    m_gender = new QComboBox(container);
    m_gender->addItem(QStringLiteral("请选择"));
    m_gender->addItems(genderOptions());
    m_genderField = new FormField(QStringLiteral("性别"), m_gender, true, container);

    m_birth = new QDateEdit(container);
    m_birth->setCalendarPopup(true);
    m_birth->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    m_birth->setDate(QDate(1950, 1, 1));
    m_birth->setMaximumDate(QDate::currentDate());
    m_birthField = new FormField(QStringLiteral("出生日期"), m_birth, true, container);

    m_idCard = new QLineEdit(container);
    m_idCard->setPlaceholderText(QStringLiteral("18 位身份证号，可留空"));
    m_idCard->setMaxLength(18);
    m_idCardField = new FormField(QStringLiteral("身份证号"), m_idCard, false, container);

    m_education = new QComboBox(container);
    m_education->addItem(QStringLiteral("请选择"));
    m_education->addItems(educationOptions());

    m_occupation = new QLineEdit(container);
    m_occupation->setPlaceholderText(QStringLiteral("如：退休教师"));

    basic->body()->addWidget(codeField);
    basic->body()->addWidget(m_nameField);
    basic->body()->addWidget(m_genderField);
    basic->body()->addWidget(m_birthField);
    basic->body()->addWidget(m_idCardField);
    basic->body()->addWidget(new FormField(QStringLiteral("文化程度"), m_education, false, container));
    basic->body()->addWidget(new FormField(QStringLiteral("职业"), m_occupation, false, container));

    auto *contact = new SectionCard(QStringLiteral("联系方式"), container);

    m_phone = new QLineEdit(container);
    m_phone->setPlaceholderText(QStringLiteral("手机 11 位或座机 0532-XXXXXXXX"));
    m_phoneField = new FormField(QStringLiteral("联系电话"), m_phone, true, container);

    m_address = new QLineEdit(container);
    m_address->setPlaceholderText(QStringLiteral("现住址"));

    m_contactName = new QLineEdit(container);
    m_contactName->setPlaceholderText(QStringLiteral("家属或陪同人姓名"));
    m_contactField = new FormField(QStringLiteral("联系人"), m_contactName, false, container);

    m_relation = new QComboBox(container);
    m_relation->addItem(QStringLiteral("—"));
    m_relation->addItems(relationOptions());
    m_relationField = new FormField(QStringLiteral("与患者关系"), m_relation, false, container);

    m_contactPhone = new QLineEdit(container);
    m_contactPhone->setPlaceholderText(QStringLiteral("联系人电话"));
    m_contactPhoneField = new FormField(QStringLiteral("联系人电话"), m_contactPhone, false, container);

    contact->body()->addWidget(m_phoneField);
    contact->body()->addWidget(new FormField(QStringLiteral("现住址"), m_address, false, container));
    contact->body()->addWidget(m_contactField);
    contact->body()->addWidget(m_relationField);
    contact->body()->addWidget(m_contactPhoneField);

    auto *archive = new SectionCard(QStringLiteral("建档信息"), container);

    m_hospital = new QComboBox(container);
    m_hospitalField = new FormField(QStringLiteral("建档医院"), m_hospital, true, container);
    m_hospitalField->setToolTip(
        QStringLiteral("保存时写入医院编码（hospitalId），统一结果库按医院编码归集答卷"));

    m_createdAt = new QDateEdit(container);
    m_createdAt->setCalendarPopup(true);
    m_createdAt->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    m_createdAt->setDate(QDate::currentDate());
    m_createdAt->setMaximumDate(QDate::currentDate());
    m_createdField = new FormField(QStringLiteral("建档日期"), m_createdAt, true, container);

    m_status = new QComboBox(container);
    m_status->addItems(statusOptions());

    m_note = new QPlainTextEdit(container);
    m_note->setPlaceholderText(QStringLiteral("补充说明，可留空"));
    m_note->setFixedHeight(72);

    archive->body()->addWidget(m_hospitalField);
    archive->body()->addWidget(m_createdField);
    archive->body()->addWidget(new FormField(QStringLiteral("状态"), m_status, false, container));
    archive->body()->addWidget(new FormField(QStringLiteral("备注"), m_note, false, container));

    layout->addWidget(basic);
    layout->addWidget(contact);
    layout->addWidget(archive);
    layout->addStretch(1);

    connect(m_name, &QLineEdit::editingFinished, this, [this]() {
        if (m_name->text().trimmed().isEmpty())
            m_nameField->setError(QStringLiteral("请输入患者姓名"));
        else
            m_nameField->clearError();
    });

    connect(m_idCard, &QLineEdit::editingFinished, this, [this]() {
        const QString message = PatientRules::idCardError(m_idCard->text().trimmed());
        if (message.isEmpty())
            m_idCardField->clearError();
        else
            m_idCardField->setError(message);
    });

    connect(m_phone, &QLineEdit::editingFinished, this, [this]() {
        const QString message = PatientRules::phoneError(m_phone->text().trimmed());
        if (message.isEmpty())
            m_phoneField->clearError();
        else
            m_phoneField->setError(message);
    });

    connect(m_birth, &QDateEdit::dateChanged, this, [this]() {
        m_birthField->clearError();
    });

    return container;
}

QWidget *PatientFormPage::buildAssistColumn()
{
    auto *column = new QWidget(this);
    column->setFixedWidth(Theme::Size::AssistWidth);
    auto *layout = new QVBoxLayout(column);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);

    auto *rules = new SectionCard(QStringLiteral("校验规则"), column);
    const QStringList rulesText{
        QStringLiteral("姓名 2-20 个字符，不含数字"),
        QStringLiteral("性别与出生日期必须填写"),
        QStringLiteral("出生日期不晚于今天，年龄不超过 120 岁"),
        QStringLiteral("身份证为 18 位，末位可为 X，可留空"),
        QStringLiteral("手机 11 位，座机需带区号"),
        QStringLiteral("填写联系人后，关系与电话需一并填写"),
        QStringLiteral("建档医院必填，保存时写入医院编码")
    };
    QString rulesHtml;
    for (const QString &line : rulesText) {
        rulesHtml += QStringLiteral("<div style=\"margin-bottom:5px\">&nbsp;&middot;&nbsp;%1</div>").arg(line);
    }
    auto *rulesLabel = new QLabel(column);
    rulesLabel->setObjectName(QStringLiteral("hint"));
    rulesLabel->setTextFormat(Qt::RichText);
    rulesLabel->setWordWrap(true);
    rulesLabel->setText(rulesHtml);
    rules->body()->addWidget(rulesLabel);

    auto *privacy = new SectionCard(QStringLiteral("隐私提示"), column);
    auto *privacyText = new QLabel(
        QStringLiteral("列表与打印预览默认对姓名、身份证、电话做脱敏处理。"
                       "导出与查询统计仅用于临床评估，请勿外传。"),
        column);
    privacyText->setObjectName(QStringLiteral("hint"));
    privacyText->setWordWrap(true);
    privacy->body()->addWidget(privacyText);

    auto *next = new SectionCard(QStringLiteral("保存后可以做什么"), column);
    auto *nextText = new QLabel(
        QStringLiteral("保存后进入患者详情页，可按随访节点创建量表任务，"
                       "也可在患者列表中通过病历号重新检索。"),
        column);
    nextText->setObjectName(QStringLiteral("hint"));
    nextText->setWordWrap(true);
    next->body()->addWidget(nextText);

    layout->addWidget(rules);
    layout->addWidget(privacy);
    layout->addWidget(next);
    layout->addStretch(1);

    return column;
}

void PatientFormPage::startCreate()
{
    m_editMode = false;
    m_code.clear();
    m_header->setTitle(QStringLiteral("新增患者"));
    m_header->setSubtitle(QStringLiteral("带 * 的字段为必填项"));
    m_codeValue->setText(QStringLiteral("保存后自动生成，当前预分配 %1").arg(m_repo->nextCode()));

    m_name->clear();
    m_gender->setCurrentIndex(0);
    m_birth->setDate(QDate(1950, 1, 1));
    m_idCard->clear();
    m_education->setCurrentIndex(0);
    m_occupation->clear();
    m_phone->clear();
    m_address->clear();
    m_contactName->clear();
    m_relation->setCurrentIndex(0);
    m_contactPhone->clear();
    m_hospital->setCurrentIndex(0);
    m_createdAt->setDate(QDate::currentDate());
    m_status->setCurrentIndex(0);
    m_note->clear();

    clearErrors();
    m_name->setFocus();
}

void PatientFormPage::startEdit(const QString &code)
{
    const Patient value = m_repo->get(code);
    if (value.code.isEmpty()) {
        m_summary->setText(QStringLiteral("未找到病历号为 %1 的患者：%2")
                               .arg(code, m_repo->lastError().isEmpty()
                                              ? QStringLiteral("请刷新列表后重试")
                                              : m_repo->lastError()));
        m_summary->setVisible(true);
        return;
    }

    m_editMode = true;
    m_code = value.code;
    m_header->setTitle(QStringLiteral("编辑患者"));
    m_header->setSubtitle(QStringLiteral("修改后保存，病历号保持不变"));
    loadFrom(value);
    clearErrors();
    m_name->setFocus();
}

void PatientFormPage::loadFrom(const Patient &value)
{
    m_codeValue->setText(value.code);
    m_name->setText(value.name);

    const int genderIndex = m_gender->findText(value.gender);
    m_gender->setCurrentIndex(genderIndex > 0 ? genderIndex : 0);

    m_birth->setDate(value.birth.isValid() ? value.birth : QDate(1950, 1, 1));
    m_idCard->setText(value.idCard);

    const int educationIndex = m_education->findText(value.education);
    m_education->setCurrentIndex(educationIndex > 0 ? educationIndex : 0);

    m_occupation->setText(value.occupation);
    m_phone->setText(value.phone);
    m_address->setText(value.address);
    m_contactName->setText(value.contactName);

    const int relationIndex = m_relation->findText(value.contactRelation);
    m_relation->setCurrentIndex(relationIndex > 0 ? relationIndex : 0);

    m_contactPhone->setText(value.contactPhone);

    // 建档医院按编码定位（名称只作显示）；编码不在候选表里时保留原值，
    // 避免编辑旧记录时把医院编码悄悄改掉。
    const QString keepId = value.hospitalId;
    int hospitalIndex = keepId.isEmpty() ? -1 : m_hospital->findData(keepId);
    if (hospitalIndex < 0) {
        hospitalIndex = m_hospital->findText(value.hospital);
    }
    if (hospitalIndex < 0 && !value.hospital.isEmpty()) {
        // 历史记录带的是医院名：补一个候选，让保存仍然带上原编码。
        m_hospital->addItem(QStringLiteral("%1（%2）").arg(value.hospital, keepId), keepId);
        m_hospital->setItemData(m_hospital->count() - 1, value.hospital, Qt::UserRole + 1);
        hospitalIndex = m_hospital->count() - 1;
    }
    m_hospital->setCurrentIndex(hospitalIndex >= 0 ? hospitalIndex : 0);

    m_createdAt->setDate(value.createdAt.isValid() ? value.createdAt : QDate::currentDate());

    const int statusIndex = m_status->findText(value.status);
    m_status->setCurrentIndex(statusIndex >= 0 ? statusIndex : 0);

    m_note->setPlainText(value.note);
}

Patient PatientFormPage::collect() const
{
    Patient value;
    value.code = m_editMode ? m_code : m_repo->nextCode();
    value.name = m_name->text().trimmed();
    value.gender = m_gender->currentIndex() > 0 ? m_gender->currentText() : QString();
    value.birth = m_birth->date();
    value.idCard = m_idCard->text().trimmed().toUpper();
    value.education = m_education->currentIndex() > 0 ? m_education->currentText() : QString();
    value.occupation = m_occupation->text().trimmed();
    value.phone = m_phone->text().trimmed();
    value.address = m_address->text().trimmed();
    value.contactName = m_contactName->text().trimmed();
    value.contactRelation = m_relation->currentIndex() > 0 ? m_relation->currentText() : QString();
    value.contactPhone = m_contactPhone->text().trimmed();
    value.hospitalId = currentHospitalId();
    value.hospital = hospitalDisplayName(value.hospitalId);
    value.createdAt = m_createdAt->date();
    value.status = m_status->currentText();
    value.note = m_note->toPlainText().trimmed();

    if (m_editMode) {
        const Patient origin = m_repo->get(m_code);
        value.uuid = origin.uuid;
        value.scaleDone = origin.scaleDone;
        value.scaleTotal = origin.scaleTotal;
        value.lastVisit = origin.lastVisit;
    } else {
        value.scaleTotal = 6;
    }

    return value;
}

void PatientFormPage::clearErrors()
{
    m_summary->setVisible(false);
    m_summary->clear();

    const QVector<FormField *> fields{
        m_nameField, m_genderField, m_birthField, m_idCardField, m_phoneField,
        m_contactField, m_relationField, m_contactPhoneField, m_hospitalField, m_createdField
    };
    for (FormField *field : fields) {
        if (field)
            field->clearError();
    }
}

int PatientFormPage::validate()
{
    clearErrors();
    int errors = 0;
    const QDate today = QDate::currentDate();

    auto apply = [&errors](FormField *field, const QString &message) {
        if (field && !message.isEmpty()) {
            field->setError(message);
            ++errors;
        }
    };

    const QString contactName = m_contactName->text().trimmed();
    const QString contactPhone = m_contactPhone->text().trimmed();

    apply(m_nameField, PatientRules::nameError(m_name->text().trimmed()));
    apply(m_genderField, PatientRules::genderError(m_gender->currentIndex()));
    apply(m_birthField, PatientRules::birthError(m_birth->date(), today));
    apply(m_idCardField, PatientRules::idCardError(m_idCard->text().trimmed()));
    apply(m_phoneField, PatientRules::phoneError(m_phone->text().trimmed()));
    apply(m_contactField, PatientRules::contactNameError(contactName, contactPhone));
    apply(m_relationField,
          PatientRules::contactRelationError(contactName, m_relation->currentIndex()));
    apply(m_contactPhoneField, PatientRules::contactPhoneError(contactName, contactPhone));
    // 建档医院必填：写入的是医院编码，缺失时统一结果库无法按医院归集。
    apply(m_hospitalField,
          m_hospitals.isEmpty() || currentHospitalId().isEmpty() ? noHospitalMessage() : QString());
    apply(m_createdField, PatientRules::createdError(m_createdAt->date(), today));

    if (errors > 0) {
        m_summary->setText(QStringLiteral("有 %1 项需要修正，请检查标红的字段").arg(errors));
        m_summary->setVisible(true);
    }

    return errors;
}

void PatientFormPage::submit()
{
    if (validate() > 0)
        return;

    Patient value = collect();
    QString error;

    // 新增与编辑都写入患者数据服务（真实环境为 C 的数据库实现）。
    const bool ok = m_editMode ? m_repo->update(value, &error) : m_repo->add(value, &error);
    if (!ok) {
        m_summary->setText(QStringLiteral("保存失败：%1").arg(
            error.isEmpty() ? QStringLiteral("患者数据服务未响应") : error));
        m_summary->setVisible(true);
        return;
    }

    emit saved(value.code);
}
