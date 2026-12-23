#include "GeneralInfoPage.h"
#include "IGeneralInfoRepository.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

namespace clinical {
namespace {

struct OptionItem
{
    int code;
    const char *label;
};

// A7 第 5 项按统一字典补充具体职业。
const QList<OptionItem> kGenderOptions = {{1, "男"}, {2, "女"}};
const QList<OptionItem> kOccupationOptions = {
    {1, "干部"}, {2, "工人"}, {3, "农民"}, {4, "个体商业人员"}, {5, "其他（请填写）"}};
const QList<OptionItem> kOccupationTypeOptions = {
    {1, "脑力"}, {2, "体力"}, {3, "脑力+体力"}, {4, "其他"}};
const QList<OptionItem> kMaritalOptions = {
    {1, "已婚（配偶健在）"}, {2, "未婚"}, {3, "离异"}, {4, "丧偶"}, {5, "再婚"}};
const QList<OptionItem> kLivingOptions = {{1, "独居"}, {2, "与家人同住"}};
const QList<OptionItem> kSiblingOptions = {{1, "无"}, {2, "有"}};
const QList<OptionItem> kFriendOptions = {
    {1, "一个也没有"}, {2, "1–2 个"}, {3, "3–5 个"}, {4, "6 个或以上"}};
const QList<OptionItem> kNeighborOptions = {
    {1, "从不关心、点头之交"}, {2, "遇困难稍微关心"}, {3, "有些邻居很关心"}, {4, "大多数邻居很关心"}};
const QList<OptionItem> kCaseSourceOptions = {{1, "社区"}, {2, "医院"}};
const QList<OptionItem> kCoresidentOptions = {
    {1, "配偶"}, {2, "子女"}, {3, "孙子女"}, {4, "父母"}, {5, "其他"}, {9, "NA"}};

//! 居住与社交分组内的行号，用于条件显示（QFormLayout::setRowVisible，Qt 6.4+）。
constexpr int kRowCoresidents = 1;
constexpr int kRowCoresidentOther = 2;

QComboBox *createCombo(const QList<OptionItem> &options, QWidget *parent)
{
    auto *combo = new QComboBox(parent);
    combo->addItem(QStringLiteral("未填写"), 0);
    for (const OptionItem &option : options)
        combo->addItem(QString::fromUtf8(option.label), option.code);
    return combo;
}

//! 最小值表示“未填写”，通过 specialValueText 显示为“未填写”。
QDateEdit *createDateEdit(QWidget *parent)
{
    auto *edit = new QDateEdit(parent);
    edit->setCalendarPopup(true);
    edit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    edit->setMinimumDate(QDate(1900, 1, 1));
    edit->setMaximumDate(QDate(2100, 12, 31));
    edit->setSpecialValueText(QStringLiteral("未填写"));
    edit->setDate(edit->minimumDate());
    return edit;
}

std::optional<int> comboCode(const QComboBox *combo)
{
    const int code = combo->currentData().toInt();
    return code > 0 ? std::optional<int>(code) : std::nullopt;
}

void setComboCode(QComboBox *combo, const std::optional<int> &code)
{
    const int index = combo->findData(code.value_or(0));
    combo->setCurrentIndex(index >= 0 ? index : 0);
}

QDate dateValue(const QDateEdit *edit)
{
    return edit->date() == edit->minimumDate() ? QDate() : edit->date();
}

void setDateValue(QDateEdit *edit, const QDate &date)
{
    edit->setDate(date.isValid() ? date : edit->minimumDate());
}

QString dateToText(const QDate &date)
{
    return date.isValid() ? date.toString(Qt::ISODate) : QString();
}

} // namespace

GeneralInfoPage::GeneralInfoPage(IGeneralInfoRepository *repository, QWidget *parent)
    : QWidget(parent)
    , m_repository(repository)
{
    buildUi();
    connectSignals();
    refreshHeader();
    updateConditionalRows();
    updateConsentRows();
    updateAgeLabel();
    setStatus(QStringLiteral("尚未加载数据。"));
}

GeneralInfoPage::~GeneralInfoPage() = default;

void GeneralInfoPage::buildUi()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(12, 12, 12, 12);
    outer->setSpacing(8);

    m_headerLabel = new QLabel(this);
    m_headerLabel->setStyleSheet(QStringLiteral("font-weight: 600;"));
    outer->addWidget(m_headerLabel);

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    auto *content = new QWidget(scroll);
    auto *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 6, 8, 6);
    contentLayout->setSpacing(10);

    // ---------- 知情同意 ----------
    auto *consentGroup = new QGroupBox(QStringLiteral("知情同意（p.2）"), content);
    auto *consentForm = new QFormLayout(consentGroup);
    consentForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
    consentForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);

    m_consentSigned = new QCheckBox(QStringLiteral("受访者已签署知情同意"), consentGroup);
    m_consentSubjectSign = new QLineEdit(consentGroup);
    m_consentSubjectSign->setPlaceholderText(QStringLiteral("受访者签名"));
    m_consentSubjectDate = createDateEdit(consentGroup);
    m_consentInvestigatorSign = new QLineEdit(consentGroup);
    m_consentInvestigatorSign->setPlaceholderText(QStringLiteral("主试签名"));
    m_consentInvestigatorDate = createDateEdit(consentGroup);

    m_consentSubjectSign->setMaximumWidth(360);
    m_consentSubjectDate->setMaximumWidth(200);
    m_consentInvestigatorSign->setMaximumWidth(360);
    m_consentInvestigatorDate->setMaximumWidth(200);

    consentForm->addRow(QString(), m_consentSigned);
    consentForm->addRow(QStringLiteral("受访者签名"), m_consentSubjectSign);
    consentForm->addRow(QStringLiteral("受访者签署日期"), m_consentSubjectDate);
    consentForm->addRow(QStringLiteral("主试签名"), m_consentInvestigatorSign);
    consentForm->addRow(QStringLiteral("主试签署日期"), m_consentInvestigatorDate);
    contentLayout->addWidget(consentGroup);

    // ---------- 封面 ----------
    auto *coverGroup = new QGroupBox(QStringLiteral("封面信息（p.1）"), content);
    auto *coverForm = new QFormLayout(coverGroup);
    coverForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
    coverForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);

    m_name = new QLineEdit(coverGroup);
    m_name->setMaxLength(32);
    m_name->setPlaceholderText(QStringLiteral("必填"));
    m_idCard = new QLineEdit(coverGroup);
    m_idCard->setMaxLength(18);
    m_idCard->setPlaceholderText(QStringLiteral("18 位，末位可为 X"));
    m_address = new QLineEdit(coverGroup);
    m_researcher = new QLineEdit(coverGroup);
    m_startDate = createDateEdit(coverGroup);
    m_diagnosis = new QLineEdit(coverGroup);
    m_remark = new QLineEdit(coverGroup);

    m_name->setMaximumWidth(360);
    m_idCard->setMaximumWidth(300);
    m_address->setMaximumWidth(560);
    m_researcher->setMaximumWidth(300);
    m_startDate->setMaximumWidth(200);
    m_diagnosis->setMaximumWidth(560);
    m_remark->setMaximumWidth(560);

    coverForm->addRow(QStringLiteral("患者姓名"), m_name);
    coverForm->addRow(QStringLiteral("身份证号码"), m_idCard);
    coverForm->addRow(QStringLiteral("地址"), m_address);
    coverForm->addRow(QStringLiteral("研究者姓名"), m_researcher);
    coverForm->addRow(QStringLiteral("开始日期"), m_startDate);
    coverForm->addRow(QStringLiteral("诊断"), m_diagnosis);
    coverForm->addRow(QStringLiteral("备注"), m_remark);
    contentLayout->addWidget(coverGroup);

    // ---------- 一般资料 A1–A8、A10 ----------
    auto *generalGroup = new QGroupBox(QStringLiteral("一般资料 A1–A8、A10（p.3）"), content);
    auto *generalForm = new QFormLayout(generalGroup);
    generalForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
    generalForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);

    m_gender = createCombo(kGenderOptions, generalGroup);
    m_ageLabel = new QLabel(QStringLiteral("未填写（由出生日期自动计算，不单独保存）"), generalGroup);
    m_ageLabel->setForegroundRole(QPalette::PlaceholderText);
    m_birthDate = createDateEdit(generalGroup);

    m_height = new QDoubleSpinBox(generalGroup);
    m_height->setRange(0.0, 300.0);
    m_height->setDecimals(1);
    m_height->setSuffix(QStringLiteral(" cm"));
    m_height->setSpecialValueText(QStringLiteral("未填写"));
    m_height->setValue(0.0);

    m_weight = new QDoubleSpinBox(generalGroup);
    m_weight->setRange(0.0, 400.0);
    m_weight->setDecimals(1);
    m_weight->setSuffix(QStringLiteral(" kg"));
    m_weight->setSpecialValueText(QStringLiteral("未填写"));
    m_weight->setValue(0.0);

    // 受教育年限 0 年是有效值（未上过学），因此用 -1 表示未填写。
    m_education = new QSpinBox(generalGroup);
    m_education->setRange(-1, 30);
    m_education->setSuffix(QStringLiteral(" 年"));
    m_education->setSpecialValueText(QStringLiteral("未填写"));
    m_education->setValue(-1);

    m_occupation = createCombo(kOccupationOptions, generalGroup);
    m_occupationOther = new QLineEdit(generalGroup);
    m_occupationOther->setPlaceholderText(QStringLiteral("请填写具体职业"));
    m_occupationType = createCombo(kOccupationTypeOptions, generalGroup);
    m_marital = createCombo(kMaritalOptions, generalGroup);
    m_caseSource = createCombo(kCaseSourceOptions, generalGroup);

    m_phone1 = new QLineEdit(generalGroup);
    m_phone1->setMaxLength(20);
    m_phone2 = new QLineEdit(generalGroup);
    m_phone2->setMaxLength(20);
    m_wechat = new QLineEdit(generalGroup);
    m_wechat->setMaxLength(40);

    m_gender->setMaximumWidth(300);
    m_birthDate->setMaximumWidth(200);
    m_height->setMaximumWidth(200);
    m_weight->setMaximumWidth(200);
    m_education->setMaximumWidth(200);
    m_occupation->setMaximumWidth(300);
    m_occupationType->setMaximumWidth(300);
    m_marital->setMaximumWidth(300);
    m_caseSource->setMaximumWidth(300);
    m_phone1->setMaximumWidth(300);
    m_phone2->setMaximumWidth(300);
    m_wechat->setMaximumWidth(300);

    generalForm->addRow(QStringLiteral("A1 性别"), m_gender);
    generalForm->addRow(QStringLiteral("A2 年龄"), m_ageLabel);
    generalForm->addRow(QStringLiteral("A3 出生日期"), m_birthDate);
    generalForm->addRow(QStringLiteral("A4 身高"), m_height);
    generalForm->addRow(QStringLiteral("A5 体重"), m_weight);
    generalForm->addRow(QStringLiteral("A6 受教育年限"), m_education);
    generalForm->addRow(QStringLiteral("A7 职业"), m_occupation);
    generalForm->addRow(QStringLiteral("A7 其他职业"), m_occupationOther);
    generalForm->setRowVisible(m_occupationOther, false);
    connect(m_occupation, &QComboBox::currentIndexChanged, this, [this, generalForm]() {
        const bool other = m_occupation->currentData().toInt() == 5;
        generalForm->setRowVisible(m_occupationOther, other);
        if (!other)
            m_occupationOther->clear();
    });
    generalForm->addRow(QStringLiteral("A7.1 工作性质"), m_occupationType);
    generalForm->addRow(QStringLiteral("A8 婚姻状况"), m_marital);
    generalForm->addRow(QStringLiteral("A10 病例来源"), m_caseSource);
    generalForm->addRow(QStringLiteral("手机号码 1"), m_phone1);
    generalForm->addRow(QStringLiteral("手机号码 2"), m_phone2);
    generalForm->addRow(QStringLiteral("微信号"), m_wechat);
    contentLayout->addWidget(generalGroup);

    // ---------- 居住与社交 A9 ----------
    auto *socialGroup = new QGroupBox(QStringLiteral("居住与社交 A9.1–A9.5（p.3）"), content);
    m_socialForm = new QFormLayout(socialGroup);
    m_socialForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
    m_socialForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);

    m_living = createCombo(kLivingOptions, socialGroup);

    m_coresidentContainer = new QWidget(socialGroup);
    auto *coresidentLayout = new QGridLayout(m_coresidentContainer);
    coresidentLayout->setContentsMargins(0, 0, 0, 0);
    coresidentLayout->setHorizontalSpacing(16);
    int column = 0;
    for (const OptionItem &option : kCoresidentOptions) {
        auto *check = new QCheckBox(QString::fromUtf8(option.label), m_coresidentContainer);
        m_coresidentChecks.insert(option.code, check);
        coresidentLayout->addWidget(check, 0, column++);
    }
    coresidentLayout->setColumnStretch(column, 1);

    m_coresidentOther = new QLineEdit(socialGroup);
    m_coresidentOther->setPlaceholderText(QStringLiteral("请说明其他同住人员"));

    m_siblings = createCombo(kSiblingOptions, socialGroup);
    m_friends = createCombo(kFriendOptions, socialGroup);
    m_neighbors = createCombo(kNeighborOptions, socialGroup);

    m_living->setMaximumWidth(300);
    m_coresidentOther->setMaximumWidth(400);
    m_siblings->setMaximumWidth(300);
    m_friends->setMaximumWidth(340);
    m_neighbors->setMaximumWidth(340);

    m_socialForm->addRow(QStringLiteral("A9.1 近一年居住安排"), m_living);
    m_socialForm->addRow(QStringLiteral("A9.2 同住人员（可多选）"), m_coresidentContainer);
    m_socialForm->addRow(QStringLiteral("A9.2 其他说明"), m_coresidentOther);
    m_socialForm->addRow(QStringLiteral("A9.3 是否有健在兄弟姐妹"), m_siblings);
    m_socialForm->addRow(QStringLiteral("A9.4 可获得支持帮助的密切朋友数"), m_friends);
    m_socialForm->addRow(QStringLiteral("A9.5 与邻居关系/关心程度"), m_neighbors);
    contentLayout->addWidget(socialGroup);

    contentLayout->addStretch(1);
    scroll->setWidget(content);
    outer->addWidget(scroll, 1);

    // ---------- 状态与操作 ----------
    auto *footer = new QHBoxLayout;
    footer->setSpacing(8);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    m_reloadButton = new QPushButton(QStringLiteral("重新加载"), this);
    m_saveButton = new QPushButton(QStringLiteral("保存草稿"), this);
    m_submitButton = new QPushButton(QStringLiteral("提交"), this);
    m_submitButton->setDefault(true);

    footer->addWidget(m_statusLabel, 1);
    footer->addWidget(m_reloadButton);
    footer->addWidget(m_saveButton);
    footer->addWidget(m_submitButton);
    outer->addLayout(footer);

    connect(m_reloadButton, &QPushButton::clicked, this, &GeneralInfoPage::load);
    connect(m_saveButton, &QPushButton::clicked, this, &GeneralInfoPage::saveAsDraft);
    connect(m_submitButton, &QPushButton::clicked, this, &GeneralInfoPage::submit);
}

void GeneralInfoPage::connectSignals()
{
    const auto mark = [this]() { markDirty(); };

    connect(m_name, &QLineEdit::textEdited, this, mark);
    connect(m_idCard, &QLineEdit::textEdited, this, mark);
    connect(m_address, &QLineEdit::textEdited, this, mark);
    connect(m_researcher, &QLineEdit::textEdited, this, mark);
    connect(m_diagnosis, &QLineEdit::textEdited, this, mark);
    connect(m_remark, &QLineEdit::textEdited, this, mark);
    connect(m_phone1, &QLineEdit::textEdited, this, mark);
    connect(m_phone2, &QLineEdit::textEdited, this, mark);
    connect(m_wechat, &QLineEdit::textEdited, this, mark);
    connect(m_coresidentOther, &QLineEdit::textEdited, this, mark);

    connect(m_consentSubjectSign, &QLineEdit::textEdited, this, mark);
    connect(m_consentInvestigatorSign, &QLineEdit::textEdited, this, mark);

    connect(m_startDate, &QDateEdit::dateChanged, this, mark);
    connect(m_startDate, &QDateEdit::dateChanged, this, &GeneralInfoPage::updateAgeLabel);
    connect(m_consentSubjectDate, &QDateEdit::dateChanged, this, mark);
    connect(m_consentInvestigatorDate, &QDateEdit::dateChanged, this, mark);

    connect(m_birthDate, &QDateEdit::dateChanged, this, [this]() {
        updateAgeLabel();
        markDirty();
    });

    connect(m_height, &QDoubleSpinBox::valueChanged, this, mark);
    connect(m_weight, &QDoubleSpinBox::valueChanged, this, mark);
    connect(m_education, &QSpinBox::valueChanged, this, mark);

    connect(m_gender, &QComboBox::currentIndexChanged, this, mark);
    connect(m_occupation, &QComboBox::currentIndexChanged, this, mark);
    connect(m_occupationOther, &QLineEdit::textEdited, this, mark);
    connect(m_occupationType, &QComboBox::currentIndexChanged, this, mark);
    connect(m_marital, &QComboBox::currentIndexChanged, this, mark);
    connect(m_caseSource, &QComboBox::currentIndexChanged, this, mark);
    connect(m_siblings, &QComboBox::currentIndexChanged, this, mark);
    connect(m_friends, &QComboBox::currentIndexChanged, this, mark);
    connect(m_neighbors, &QComboBox::currentIndexChanged, this, mark);

    connect(m_consentSigned, &QCheckBox::toggled, this, [this]() {
        updateConsentRows();
        markDirty();
    });

    connect(m_living, &QComboBox::currentIndexChanged, this, [this]() {
        updateConditionalRows();
        markDirty();
    });

    // A9.2 中“NA”与其他人员互斥，避免同一答案出现矛盾组合。
    for (auto it = m_coresidentChecks.cbegin(); it != m_coresidentChecks.cend(); ++it) {
        QCheckBox *check = it.value();
        connect(check, &QCheckBox::toggled, this, [this, check]() {
            if (!check->isChecked()) {
                updateConditionalRows();
                markDirty();
                return;
            }
            const int code = m_coresidentChecks.key(check);
            if (code == 9) {
                for (auto other = m_coresidentChecks.cbegin(); other != m_coresidentChecks.cend(); ++other) {
                    if (other.key() != 9 && other.value()->isChecked()) {
                        const QSignalBlocker blocker(other.value());
                        other.value()->setChecked(false);
                    }
                }
            } else {
                if (QCheckBox *na = m_coresidentChecks.value(9); na && na->isChecked()) {
                    const QSignalBlocker blocker(na);
                    na->setChecked(false);
                }
            }
            updateConditionalRows();
            markDirty();
        });
    }
}

void GeneralInfoPage::setEmbeddedData(const GeneralInfoData &data)
{
    m_headerLabel->hide();
    m_reloadButton->hide();
    m_saveButton->hide();
    m_submitButton->hide();
    m_statusLabel->clear();
    m_name->setReadOnly(true);
    m_data = data;
    applyDataToUi(data);
    setDirty(false);
}

bool GeneralInfoPage::collectValidated(bool forSubmit, GeneralInfoData &data)
{
    if (!runValidation(forSubmit))
        return false;
    data = collectDataFromUi();
    data.dropHiddenConditionalAnswers();
    m_statusLabel->clear();
    return true;
}

void GeneralInfoPage::setContext(int patientId, int visitId)
{
    m_patientId = patientId;
    m_visitId = visitId;
    refreshHeader();
}

bool GeneralInfoPage::load()
{
    if (!m_repository) {
        setStatus(QStringLiteral("未配置数据源，无法加载。"), true);
        return false;
    }

    if (m_patientId <= 0) {
        GeneralInfoData empty;
        empty.patientId = m_patientId;
        empty.visitId = m_visitId;
        m_data = empty;
        applyDataToUi(empty);
        setDirty(false);
        setStatus(QStringLiteral("新建记录：尚未保存。"));
        return true;
    }

    GeneralInfoData loaded;
    QString error;
    if (!m_repository->load(m_patientId, &loaded, &error)) {
        setStatus(error.isEmpty() ? QStringLiteral("加载失败。") : error, true);
        return false;
    }

    loaded.visitId = m_visitId;
    m_data = loaded;
    applyDataToUi(loaded);
    setDirty(false);
    setStatus(QStringLiteral("已加载患者 ID %1 的一般资料。").arg(m_patientId));
    return true;
}

bool GeneralInfoPage::saveAsDraft()
{
    if (!runValidation(false))
        return false;

    GeneralInfoData data = collectDataFromUi();
    data.dropHiddenConditionalAnswers();

    QString error;
    if (!m_repository || !m_repository->saveDraft(&data, &error)) {
        setStatus(error.isEmpty() ? QStringLiteral("保存草稿失败。") : error, true);
        return false;
    }

    m_data = data;
    m_patientId = data.patientId;
    m_visitId = data.visitId;
    refreshHeader();
    setDirty(false);
    setStatus(QStringLiteral("已保存草稿（患者 ID %1，数据源：内存 Mock）。").arg(m_patientId));
    emit saveRequested(data);
    return true;
}

bool GeneralInfoPage::submit()
{
    if (!runValidation(true))
        return false;

    GeneralInfoData data = collectDataFromUi();
    data.dropHiddenConditionalAnswers();

    QString error;
    if (!m_repository || !m_repository->submit(&data, &error)) {
        setStatus(error.isEmpty() ? QStringLiteral("提交失败。") : error, true);
        return false;
    }

    m_data = data;
    m_patientId = data.patientId;
    m_visitId = data.visitId;
    refreshHeader();
    setDirty(false);
    setStatus(QStringLiteral("已提交（患者 ID %1）。").arg(m_patientId));
    emit submitted(data);
    return true;
}

void GeneralInfoPage::applyDataToUi(const GeneralInfoData &data)
{
    m_loading = true;

    m_consentSigned->setChecked(data.consentSigned);
    m_consentSubjectSign->setText(data.consentSubjectSign);
    setDateValue(m_consentSubjectDate, data.consentSubjectDate);
    m_consentInvestigatorSign->setText(data.consentInvestigatorSign);
    setDateValue(m_consentInvestigatorDate, data.consentInvestigatorDate);

    m_name->setText(data.name);
    m_idCard->setText(data.idCard);
    m_address->setText(data.address);
    m_researcher->setText(data.researcher);
    setDateValue(m_startDate, data.startDate);
    m_diagnosis->setText(data.diagnosis);
    m_remark->setText(data.remark);

    setComboCode(m_gender, data.gender);
    setDateValue(m_birthDate, data.birthDate);
    m_height->setValue(data.heightCm.value_or(0.0));
    m_weight->setValue(data.weightKg.value_or(0.0));
    m_education->setValue(data.educationYears.value_or(-1));
    setComboCode(m_occupation, data.occupation);
    m_occupationOther->setText(data.occupation == 5 ? data.occupationOther : QString());
    setComboCode(m_occupationType, data.occupationType);
    setComboCode(m_marital, data.maritalStatus);
    setComboCode(m_caseSource, data.caseSource);
    m_phone1->setText(data.phone1);
    m_phone2->setText(data.phone2);
    m_wechat->setText(data.wechat);

    setComboCode(m_living, data.livingArrangement);
    for (auto it = m_coresidentChecks.cbegin(); it != m_coresidentChecks.cend(); ++it) {
        const QSignalBlocker blocker(it.value());
        it.value()->setChecked(data.coresidents.contains(it.key()));
    }
    m_coresidentOther->setText(data.coresidentsOther);
    setComboCode(m_siblings, data.siblings);
    setComboCode(m_friends, data.friends);
    setComboCode(m_neighbors, data.neighbors);

    updateConsentRows();
    updateConditionalRows();
    updateAgeLabel();

    m_loading = false;
}

GeneralInfoData GeneralInfoPage::collectDataFromUi() const
{
    GeneralInfoData data;
    data.patientId = m_patientId;
    data.visitId = m_visitId;

    data.consentSigned = m_consentSigned->isChecked();
    data.consentSubjectSign = m_consentSubjectSign->text().trimmed();
    data.consentSubjectDate = dateValue(m_consentSubjectDate);
    data.consentInvestigatorSign = m_consentInvestigatorSign->text().trimmed();
    data.consentInvestigatorDate = dateValue(m_consentInvestigatorDate);

    data.name = m_name->text().trimmed();
    data.idCard = m_idCard->text().trimmed().toUpper();
    data.address = m_address->text().trimmed();
    data.researcher = m_researcher->text().trimmed();
    data.startDate = dateValue(m_startDate);
    data.diagnosis = m_diagnosis->text().trimmed();
    data.remark = m_remark->text().trimmed();

    data.gender = comboCode(m_gender);
    data.birthDate = dateValue(m_birthDate);
    data.heightCm = m_height->value() > 0.0 ? std::optional<double>(m_height->value()) : std::nullopt;
    data.weightKg = m_weight->value() > 0.0 ? std::optional<double>(m_weight->value()) : std::nullopt;
    data.educationYears = m_education->value() >= 0 ? std::optional<int>(m_education->value()) : std::nullopt;
    data.occupation = comboCode(m_occupation);
    data.occupationOther = m_occupationOther->text().trimmed();
    data.occupationType = comboCode(m_occupationType);
    data.maritalStatus = comboCode(m_marital);
    data.caseSource = comboCode(m_caseSource);
    data.phone1 = m_phone1->text().trimmed();
    data.phone2 = m_phone2->text().trimmed();
    data.wechat = m_wechat->text().trimmed();

    data.livingArrangement = comboCode(m_living);
    for (auto it = m_coresidentChecks.cbegin(); it != m_coresidentChecks.cend(); ++it) {
        if (it.value()->isChecked())
            data.coresidents.append(it.key());
    }
    data.coresidentsOther = m_coresidentOther->text().trimmed();
    data.siblings = comboCode(m_siblings);
    data.friends = comboCode(m_friends);
    data.neighbors = comboCode(m_neighbors);

    return data;
}

QList<QPair<QWidget *, QString>> GeneralInfoPage::validate(bool forSubmit) const
{
    QList<QPair<QWidget *, QString>> errors;
    const GeneralInfoData data = collectDataFromUi();
    const QDate today = QDate::currentDate();

    if (forSubmit) {
        if (data.name.isEmpty())
            errors.append({m_name, QStringLiteral("封面：患者姓名必填")});
        if (!data.gender.has_value())
            errors.append({m_gender, QStringLiteral("A1 性别必选")});
        if (!data.livingArrangement.has_value())
            errors.append({m_living, QStringLiteral("A9.1 近一年居住安排必选")});
    }

    if (!data.idCard.isEmpty()) {
        static const QRegularExpression idPattern(QStringLiteral("^\\d{17}[\\dX]$"));
        if (!idPattern.match(data.idCard).hasMatch())
            errors.append({m_idCard, QStringLiteral("身份证号码应为 18 位数字，末位可为 X")});
    }

    if (data.birthDate.isValid() && data.birthDate > today)
        errors.append({m_birthDate, QStringLiteral("A3 出生日期不能晚于今天")});

    if (data.startDate.isValid() && data.startDate > today)
        errors.append({m_startDate, QStringLiteral("开始日期不能晚于今天")});

    if (data.startDate.isValid() && data.birthDate.isValid() && data.startDate < data.birthDate)
        errors.append({m_startDate, QStringLiteral("开始日期不应早于出生日期")});

    if (data.heightCm.has_value() && (*data.heightCm < 50.0 || *data.heightCm > 250.0))
        errors.append({m_height, QStringLiteral("A4 身高应在 50–250 cm 之间")});

    if (data.weightKg.has_value() && (*data.weightKg < 20.0 || *data.weightKg > 300.0))
        errors.append({m_weight, QStringLiteral("A5 体重应在 20–300 kg 之间")});

    const auto checkPhone = [&errors](QLineEdit *edit, const QString &value, const QString &fieldName) {
        if (value.isEmpty())
            return;
        static const QRegularExpression phonePattern(QStringLiteral("^1\\d{10}$"));
        if (!phonePattern.match(value).hasMatch())
            errors.append({edit, QStringLiteral("%1 应为 11 位手机号码").arg(fieldName)});
    };
    checkPhone(m_phone1, data.phone1, QStringLiteral("手机号码 1"));
    checkPhone(m_phone2, data.phone2, QStringLiteral("手机号码 2"));

    if (forSubmit && data.occupation == 5 && data.occupationOther.isEmpty())
        errors.append({m_occupationOther, QStringLiteral("A7 请填写具体职业")});

    if (forSubmit && data.consentSigned) {
        if (data.consentSubjectSign.isEmpty())
            errors.append({m_consentSubjectSign, QStringLiteral("已签署知情同意：受访者签名必填")});
        if (!data.consentSubjectDate.isValid())
            errors.append({m_consentSubjectDate, QStringLiteral("已签署知情同意：受访者签署日期必填")});
        if (data.consentInvestigatorSign.isEmpty())
            errors.append({m_consentInvestigatorSign, QStringLiteral("已签署知情同意：主试签名必填")});
        if (!data.consentInvestigatorDate.isValid())
            errors.append({m_consentInvestigatorDate, QStringLiteral("已签署知情同意：主试签署日期必填")});
    }

    if (forSubmit && data.livingArrangement == std::optional<int>(2)) {
        if (data.coresidents.isEmpty())
            errors.append({m_coresidentContainer, QStringLiteral("A9.1 为“与家人同住”时，A9.2 同住人员至少选择一项")});
        if (data.coresidents.contains(5) && data.coresidentsOther.isEmpty())
            errors.append({m_coresidentOther, QStringLiteral("A9.2 选择了“其他”，请填写其他同住人员说明")});
    }

    return errors;
}

QStringList GeneralInfoPage::validationMessages(bool forSubmit) const
{
    QStringList messages;
    const auto errors = validate(forSubmit);
    messages.reserve(errors.size());
    for (const auto &error : errors)
        messages.append(error.second);
    return messages;
}

bool GeneralInfoPage::runValidation(bool forSubmit)
{
    const auto errors = validate(forSubmit);
    if (errors.isEmpty())
        return true;

    QStringList messages;
    messages.reserve(errors.size());
    for (const auto &error : errors)
        messages.append(QStringLiteral("· ") + error.second);

    setStatus(QStringLiteral("请处理 %1 处问题，首项为 %2").arg(errors.size()).arg(messages.first()), true);
    errors.first().first->setFocus();
    if (auto *scroll = findChild<QScrollArea *>())
        scroll->ensureWidgetVisible(errors.first().first);
    return false;
}

void GeneralInfoPage::updateConditionalRows()
{
    const bool withFamily = comboCode(m_living) == std::optional<int>(2);
    m_socialForm->setRowVisible(kRowCoresidents, withFamily);

    const QCheckBox *otherCheck = m_coresidentChecks.value(5);
    const bool otherChecked = withFamily && otherCheck && otherCheck->isChecked();
    m_socialForm->setRowVisible(kRowCoresidentOther, otherChecked);

    // 条件不成立时清空子项，避免隐藏答案被当成有效答案保存。
    if (!withFamily) {
        for (auto it = m_coresidentChecks.cbegin(); it != m_coresidentChecks.cend(); ++it) {
            if (it.value()->isChecked()) {
                const QSignalBlocker blocker(it.value());
                it.value()->setChecked(false);
            }
        }
        if (!m_coresidentOther->text().isEmpty())
            m_coresidentOther->clear();
    } else if (!otherChecked && !m_coresidentOther->text().isEmpty()) {
        m_coresidentOther->clear();
    }
}

void GeneralInfoPage::updateConsentRows()
{
    const bool signed_ = m_consentSigned->isChecked();
    m_consentSubjectSign->setEnabled(signed_);
    m_consentSubjectDate->setEnabled(signed_);
    m_consentInvestigatorSign->setEnabled(signed_);
    m_consentInvestigatorDate->setEnabled(signed_);
}

void GeneralInfoPage::updateAgeLabel()
{
    const QDate birth = dateValue(m_birthDate);
    if (!birth.isValid()) {
        m_ageLabel->setText(QStringLiteral("未填写（由出生日期自动计算，不单独保存）"));
        return;
    }

    GeneralInfoData probe;
    probe.birthDate = birth;
    const QDate date = dateValue(m_startDate);
    if (const auto age = probe.age(date.isValid() ? date : QDate::currentDate()); age.has_value())
        m_ageLabel->setText(QStringLiteral("%1 岁（按%2计算）").arg(*age).arg(
            date.isValid() ? QStringLiteral("开始日期") : QStringLiteral("今天")));
    else
        m_ageLabel->setText(QStringLiteral("出生日期无效，无法计算年龄"));
}

void GeneralInfoPage::markDirty()
{
    if (m_loading)
        return;
    m_statusLabel->clear();
    setDirty(true);
}

void GeneralInfoPage::setDirty(bool dirty)
{
    if (m_dirty == dirty)
        return;
    m_dirty = dirty;
    emit dirtyChanged(m_dirty);
}

void GeneralInfoPage::setStatus(const QString &text, bool isError)
{
    if (isError) {
        const bool darkTheme = palette().color(QPalette::Window).lightness() < 128;
        m_statusLabel->setStyleSheet(QStringLiteral("color: %1;")
                                         .arg(darkTheme ? QStringLiteral("#ff8a80")
                                                        : QStringLiteral("#b00020")));
    } else {
        m_statusLabel->setStyleSheet(QString());
    }
    m_statusLabel->setText(text);
}

void GeneralInfoPage::refreshHeader()
{
    const QString patientText = m_patientId > 0 ? QStringLiteral("患者 ID %1").arg(m_patientId)
                                                : QStringLiteral("新建患者");
    const QString visitText = m_visitId > 0 ? QStringLiteral("随访 ID %1").arg(m_visitId)
                                            : QStringLiteral("未关联随访");
    m_headerLabel->setText(QStringLiteral("一般资料 · %1 · %2").arg(patientText, visitText));
}

} // namespace clinical
