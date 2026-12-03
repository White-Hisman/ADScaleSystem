#include "ClinicalModulePage.h"

#include "app/modulecontext.h"
#include "generalinfo/GeneralInfoPage.h"
#include "generalinfo/MockGeneralInfoRepository.h"

#include <QComboBox>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QPalette>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <QVariantMap>

using clinical::GeneralInfoData;
using clinical::GeneralInfoPage;
using clinical::MockGeneralInfoRepository;

namespace ads {
namespace {

//! 用字段编码构造演示患者——与测试数据用的是同一套编码，避免出现“两套写法”。
GeneralInfoData demoPatient(int patientId, const QVariantMap &fields)
{
    GeneralInfoData data = GeneralInfoData::fromFieldMap(fields);
    data.patientId = patientId;
    return data;
}

} // namespace

ClinicalModulePage::ClinicalModulePage(ModuleContext *context, QWidget *parent)
    : QWidget(parent)
    , m_context(context)
{
    auto repository = std::make_unique<MockGeneralInfoRepository>();
    m_repository = std::move(repository);

    buildUi();
    seedDemoPatients();

    // 默认打开第一例演示患者，便于评审时直接看到有数据的表单。
    {
        const QSignalBlocker blocker(m_patientBox);
        if (m_patientBox->count() > 1)
            m_patientBox->setCurrentIndex(1);
    }
    reloadPatient();
}

ClinicalModulePage::~ClinicalModulePage() = default;

void ClinicalModulePage::buildUi()
{
    setObjectName(QStringLiteral("clinicalModulePage"));

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(10);

    auto *title = new QLabel(QStringLiteral("临床资料与量表"), this);
    title->setObjectName(QStringLiteral("pageHeader"));
    QFont titleFont = title->font();
    titleFont.setPointSize(18);
    titleFont.setBold(true);
    title->setFont(titleFont);
    layout->addWidget(title);

    auto *subtitle = new QLabel(
        QStringLiteral("第三阶段 · 一般资料页面初版　|　负责人：D　|　状态：开发中，"
                       "既往史、个人史、SCD-Q9、HAMD、HAMA、GDS 待第四、五阶段补齐"),
        this);
    subtitle->setObjectName(QStringLiteral("pageSubtitle"));
    subtitle->setWordWrap(true);
    layout->addWidget(subtitle);

    auto *banner = new QLabel(this);
    banner->setObjectName(QStringLiteral("infoBanner"));
    banner->setWordWrap(true);
    banner->setForegroundRole(QPalette::PlaceholderText);
    banner->setText(
        QStringLiteral("演示数据：录入内容保存在内存中，关闭程序即丢失；患者与随访上下文在第四阶段接入，"
                       "落库由 C 的数据访问层提供。"));
    layout->addWidget(banner);

    auto *toolbar = new QHBoxLayout();
    toolbar->setSpacing(8);
    toolbar->addWidget(new QLabel(QStringLiteral("演示患者："), this));

    m_patientBox = new QComboBox(this);
    m_patientBox->setMinimumWidth(240);
    m_patientBox->addItem(QStringLiteral("新建档案（空表）"), 0);
    toolbar->addWidget(m_patientBox);

    m_reloadButton = new QPushButton(QStringLiteral("重新加载"), this);
    toolbar->addWidget(m_reloadButton);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setForegroundRole(QPalette::PlaceholderText);
    toolbar->addSpacing(8);
    toolbar->addWidget(m_statusLabel, 1);
    layout->addLayout(toolbar);

    m_page = new GeneralInfoPage(m_repository.get(), this);
    layout->addWidget(m_page, 1);

    connect(m_patientBox, &QComboBox::currentIndexChanged, this, [this](int) { reloadPatient(); });
    connect(m_reloadButton, &QPushButton::clicked, this, [this]() { reloadPatient(); });
    connect(m_page, &GeneralInfoPage::saveRequested, this,
            [this](const GeneralInfoData &) { onSaved(m_page->patientId()); });
    connect(m_page, &GeneralInfoPage::submitted, this,
            [this](const GeneralInfoData &) { onSaved(m_page->patientId()); });
}

void ClinicalModulePage::seedDemoPatients()
{
    QVariantMap first;
    first.insert(QStringLiteral("GENERAL_NAME"), QStringLiteral("王秀兰"));
    first.insert(QStringLiteral("GENERAL_ID_CARD"), QStringLiteral("330106194703120028"));
    first.insert(QStringLiteral("GENERAL_START_DATE"), QStringLiteral("2026-11-20"));
    first.insert(QStringLiteral("GENERAL_RESEARCHER"), QStringLiteral("张医生"));
    first.insert(QStringLiteral("CONSENT_SIGNED"), 1);
    first.insert(QStringLiteral("CONSENT_SUBJECT_SIGN"), QStringLiteral("王秀兰"));
    first.insert(QStringLiteral("CONSENT_SUBJECT_DATE"), QStringLiteral("2026-11-20"));
    first.insert(QStringLiteral("CONSENT_INVESTIGATOR_SIGN"), QStringLiteral("张医生"));
    first.insert(QStringLiteral("CONSENT_INVESTIGATOR_DATE"), QStringLiteral("2026-11-20"));
    first.insert(QStringLiteral("GENERAL_A1_GENDER"), 2);
    first.insert(QStringLiteral("GENERAL_A3_BIRTH_DATE"), QStringLiteral("1947-03-12"));
    first.insert(QStringLiteral("GENERAL_A4_HEIGHT"), 158.5);
    first.insert(QStringLiteral("GENERAL_A5_WEIGHT"), 55.2);
    first.insert(QStringLiteral("GENERAL_A6_EDUCATION_YEARS"), 6);
    first.insert(QStringLiteral("GENERAL_A9_1_LIVING"), 2);
    first.insert(QStringLiteral("GENERAL_A9_2_CORESIDENTS"), QStringLiteral("2,3"));
    first.insert(QStringLiteral("GENERAL_PHONE1"), QStringLiteral("13800000001"));
    first.insert(QStringLiteral("GENERAL_A10_CASE_SOURCE"), 1);

    QVariantMap second;
    second.insert(QStringLiteral("GENERAL_NAME"), QStringLiteral("李国强"));
    second.insert(QStringLiteral("GENERAL_START_DATE"), QStringLiteral("2026-11-22"));
    second.insert(QStringLiteral("GENERAL_A1_GENDER"), 1);
    second.insert(QStringLiteral("GENERAL_A3_BIRTH_DATE"), QStringLiteral("1952-08-05"));
    second.insert(QStringLiteral("GENERAL_A6_EDUCATION_YEARS"), 0); // 有效值 0，不是“未填写”
    second.insert(QStringLiteral("GENERAL_A9_1_LIVING"), 1);
    second.insert(QStringLiteral("GENERAL_A10_CASE_SOURCE"), 2);

    struct Seed
    {
        int patientId;
        const char *label;
        QVariantMap fields;
    };
    const Seed seeds[] = {
        {1, "王秀兰（演示，ID 1）", first},
        {2, "李国强（演示，ID 2）", second},
    };

    for (const Seed &seed : seeds) {
        GeneralInfoData data = demoPatient(seed.patientId, seed.fields);
        m_repository->saveDraft(&data, nullptr);
        m_patientBox->addItem(QString::fromUtf8(seed.label), seed.patientId);
    }
}

void ClinicalModulePage::reloadPatient()
{
    const int patientId = m_patientBox->currentData().toInt();

    QStringList notes;
    if (m_page->isDirty())
        notes << QStringLiteral("已放弃未保存的修改");

    m_page->setContext(patientId, -1);
    if (!m_page->load()) {
        setStatus(QStringLiteral("加载患者（ID %1）失败").arg(patientId), true);
        return;
    }

    // 页面自身已提示“已加载患者…/新建档案”，这里只补充切换时的额外说明。
    if (patientId <= 0)
        notes << QStringLiteral("新建档案：填写后点“保存草稿”");
    setStatus(notes.join(QStringLiteral("；")));
}

void ClinicalModulePage::onSaved(int patientId)
{
    if (patientId <= 0)
        return;

    // 新建档案保存后由 Mock 分配 ID，补进下拉框，避免上下文丢失。
    if (m_patientBox->findData(patientId) < 0) {
        const QSignalBlocker blocker(m_patientBox);
        m_patientBox->addItem(QStringLiteral("新建患者（ID %1）").arg(patientId), patientId);
        m_patientBox->setCurrentIndex(m_patientBox->count() - 1);
    }
}

void ClinicalModulePage::setStatus(const QString &text, bool isError)
{
    if (m_statusLabel) {
        m_statusLabel->setText(text);
        if (!isError) {
            m_statusLabel->setStyleSheet(QString());
        } else {
            const bool darkTheme = palette().color(QPalette::Window).lightness() < 128;
            m_statusLabel->setStyleSheet(QStringLiteral("color: %1;")
                                             .arg(darkTheme ? QStringLiteral("#ff8a80")
                                                            : QStringLiteral("#b00020")));
        }
    }
    if (m_context)
        m_context->requestStatusMessage(text);
}

} // namespace ads
