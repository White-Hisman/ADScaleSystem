#include "homepage.h"
#include "app/imodule.h"
#include "app/moduleregistry.h"
#include "app/modulecontext.h"
#include "common/appsettings.h"
#include "common/apptypes.h"

#include <QColor>
#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace ads {

HomePage::HomePage(ModuleContext *context, ModuleRegistry *registry, QWidget *parent)
    : QWidget(parent)
    , m_context(context)
    , m_registry(registry)
{
    buildUi();
    reloadModules();
}

void HomePage::buildUi()
{
    setObjectName(QStringLiteral("homePage"));
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(32, 28, 32, 28);
    layout->setSpacing(16);

    m_header = new QLabel(this);
    m_header->setObjectName(QStringLiteral("pageHeader"));
    QFont font = m_header->font();
    font.setPointSize(22);
    font.setBold(true);
    m_header->setFont(font);
    m_header->setText(QStringLiteral("老年痴呆症量表输入系统"));
    layout->addWidget(m_header);

    auto *subtitle = new QLabel(
        QStringLiteral("第三阶段 · 可运行 Qt 工程 / 主窗口框架 / 模块接口　|　负责人：A"),
        this);
    subtitle->setObjectName(QStringLiteral("pageSubtitle"));
    layout->addWidget(subtitle);

    m_dbInfo = new QLabel(this);
    m_dbInfo->setObjectName(QStringLiteral("infoBanner"));
    m_dbInfo->setWordWrap(true);
    if (m_context && m_context->settings()) {
        m_dbInfo->setText(QStringLiteral("数据库路径（配置值）：%1　|　当前模式：%2")
                              .arg(m_context->settings()->databasePath(),
                                   m_context->settings()->demoMode() ? QStringLiteral("演示数据（未接入 SQLite）")
                                                                     : QStringLiteral("正式数据")));
    }
    layout->addWidget(m_dbInfo);

    auto *intro = new QLabel(
        QStringLiteral("说明：标注“可用”的模块为本次可验收成果；“开发中”为演示实现；"
                       "“计划中”由对应负责人在后续阶段完成。点击模块行可跳转。"),
        this);
    intro->setWordWrap(true);
    intro->setObjectName(QStringLiteral("pageNote"));
    layout->addWidget(intro);

    m_table = new QTableWidget(this);
    m_table->setObjectName(QStringLiteral("moduleTable"));
    m_table->setColumnCount(5);
    m_table->setHorizontalHeaderLabels({QStringLiteral("模块"), QStringLiteral("分类"),
                                        QStringLiteral("状态"), QStringLiteral("负责人"),
                                        QStringLiteral("计划阶段")});
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    layout->addWidget(m_table, 1);

    auto *buttonRow = new QHBoxLayout();
    m_open = new QPushButton(QStringLiteral("打开选中模块"), this);
    m_open->setObjectName(QStringLiteral("primaryButton"));
    connect(m_open, &QPushButton::clicked, this, &HomePage::openSelected);
    connect(m_table, &QTableWidget::doubleClicked, this, &HomePage::openSelected);
    buttonRow->addWidget(m_open);
    buttonRow->addStretch(1);
    layout->addLayout(buttonRow);
}

void HomePage::reloadModules()
{
    if (!m_registry) {
        return;
    }
    const QVector<IModule *> modules = m_registry->modules();
    m_table->setRowCount(modules.size());
    for (int row = 0; row < modules.size(); ++row) {
        IModule *module = modules.at(row);
        m_table->setItem(row, 0, new QTableWidgetItem(module->title()));
        m_table->setItem(row, 1, new QTableWidgetItem(moduleCategoryName(module->category())));
        auto *statusItem = new QTableWidgetItem(moduleStatusName(module->status()));
        statusItem->setData(Qt::UserRole, module->id());
        if (module->status() == ModuleStatus::Available) {
            statusItem->setBackground(QColor(QStringLiteral("#e6f4ea")));
        } else if (module->status() == ModuleStatus::InProgress) {
            statusItem->setBackground(QColor(QStringLiteral("#fef7e0")));
        } else {
            statusItem->setBackground(QColor(QStringLiteral("#f1f3f4")));
        }
        m_table->setItem(row, 2, statusItem);
        m_table->setItem(row, 3, new QTableWidgetItem(module->owner()));
        m_table->setItem(row, 4, new QTableWidgetItem(module->plannedPhase()));
    }
}

void HomePage::openSelected()
{
    const int row = m_table->currentRow();
    if (row < 0 || row >= m_table->rowCount()) {
        return;
    }
    QTableWidgetItem *item = m_table->item(row, 2);
    if (!item) {
        return;
    }
    emit openModuleRequested(item->data(Qt::UserRole).toString());
}

} // namespace ads
