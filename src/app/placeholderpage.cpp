#include "placeholderpage.h"
#include "app/imodule.h"
#include "common/apptypes.h"

#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace ads {

PlaceholderPage::PlaceholderPage(const IModule *module, QWidget *parent)
    : QWidget(parent)
{
    buildUi(module);
}

void PlaceholderPage::buildUi(const IModule *module)
{
    setObjectName(QStringLiteral("placeholderPage"));

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(36, 32, 36, 32);
    layout->setSpacing(18);

    m_title = new QLabel(module ? module->title() : QString(), this);
    m_title->setObjectName(QStringLiteral("placeholderTitle"));
    QFont titleFont = m_title->font();
    titleFont.setPointSize(20);
    titleFont.setBold(true);
    m_title->setFont(titleFont);
    layout->addWidget(m_title);

    m_badge = new QLabel(QStringLiteral("尚未实现 / NOT IMPLEMENTED"), this);
    m_badge->setObjectName(QStringLiteral("placeholderBadge"));
    layout->addWidget(m_badge);

    auto *note = new QLabel(
        QStringLiteral("本模块当前为占位入口，仅说明职责与进度，不提供实际功能。\n"
                       "请以左侧导航中标注为“可用”的模块作为第三阶段可验收成果。"),
        this);
    note->setObjectName(QStringLiteral("placeholderNote"));
    note->setWordWrap(true);
    layout->addWidget(note);

    auto *card = new QFrame(this);
    card->setObjectName(QStringLiteral("placeholderCard"));
    card->setFrameShape(QFrame::StyledPanel);
    m_details = new QFormLayout(card);
    m_details->setContentsMargins(20, 16, 20, 16);
    m_details->setSpacing(10);

    if (module) {
        auto addRow = [this, card](const QString &label, const QString &value) {
            auto *valueLabel = new QLabel(value, card);
            valueLabel->setWordWrap(true);
            valueLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
            m_details->addRow(label, valueLabel);
        };
        addRow(QStringLiteral("模块标识"), module->id());
        addRow(QStringLiteral("所属分类"), moduleCategoryName(module->category()));
        addRow(QStringLiteral("负责人"), module->owner());
        addRow(QStringLiteral("计划阶段"), module->plannedPhase());
        addRow(QStringLiteral("当前状态"), moduleStatusName(module->status()));
        addRow(QStringLiteral("功能说明"), module->description());
    }
    layout->addWidget(card);
    layout->addStretch(1);

    auto *buttonRow = new QHBoxLayout();
    m_back = new QPushButton(QStringLiteral("返回概览"), this);
    m_back->setObjectName(QStringLiteral("secondaryButton"));
    connect(m_back, &QPushButton::clicked, this, &PlaceholderPage::backRequested);
    buttonRow->addWidget(m_back);
    buttonRow->addStretch(1);
    layout->addLayout(buttonRow);
}

} // namespace ads
