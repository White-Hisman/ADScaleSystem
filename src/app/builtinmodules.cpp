#include "builtinmodules.h"
#include "app/homepage.h"
#include "app/modulecontext.h"
#include "app/moduleregistry.h"
#include "common/appconstants.h"
#include "common/appsettings.h"
#include "common/apptypes.h"
#include "services/demoservices.h"
#include "services/servicecontracts.h"
#include "app/placeholderpage.h"

#include <QComboBox>
#include <QDateEdit>
#include <QFont>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QDateEdit>

namespace ads {
namespace {

// ---------- 通用提示条 ----------
QLabel *makeBanner(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("infoBanner"));
    label->setWordWrap(true);
    return label;
}

// ---------- 医院管理页 ----------
QWidget *createHospitalPage(ModuleContext *context, QWidget *parent)
{
    auto *page = new QWidget(parent);
    page->setObjectName(QStringLiteral("hospitalPage"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(28, 24, 28, 24);
    layout->setSpacing(14);

    auto *title = new QLabel(QStringLiteral("医院管理（演示实现）"), page);
    title->setObjectName(QStringLiteral("pageHeader"));
    QFont font = title->font();
    font.setPointSize(18);
    font.setBold(true);
    title->setFont(font);
    layout->addWidget(title);
    layout->addWidget(makeBanner(
        QStringLiteral("当前为内存演示数据，尚未接入 SQLite。真实持久化由 C 的数据访问层实现后覆盖 IHospitalService 即可。"), page));

    auto *table = new QTableWidget(page);
    table->setColumnCount(4);
    table->setHorizontalHeaderLabels({QStringLiteral("ID"), QStringLiteral("编码"),
                                      QStringLiteral("名称"), QStringLiteral("地区")});
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    layout->addWidget(table, 1);

    auto *form = new QFormLayout();
    auto *codeEdit = new QLineEdit(page);
    auto *nameEdit = new QLineEdit(page);
    auto *regionEdit = new QLineEdit(page);
    form->addRow(QStringLiteral("医院编码"), codeEdit);
    form->addRow(QStringLiteral("医院名称"), nameEdit);
    form->addRow(QStringLiteral("所在地区"), regionEdit);
    layout->addLayout(form);

    auto *buttons = new QHBoxLayout();
    auto *addButton = new QPushButton(QStringLiteral("新增"), page);
    addButton->setObjectName(QStringLiteral("primaryButton"));
    auto *removeButton = new QPushButton(QStringLiteral("删除选中"), page);
    removeButton->setObjectName(QStringLiteral("secondaryButton"));
    buttons->addWidget(addButton);
    buttons->addWidget(removeButton);
    buttons->addStretch(1);
    layout->addLayout(buttons);

    IHospitalService *service = context ? context->service<IHospitalService>() : nullptr;

    auto reload = [table, service]() {
        table->setRowCount(0);
        if (!service) {
            return;
        }
        const QVector<HospitalRecord> items = service->listHospitals();
        table->setRowCount(items.size());
        for (int i = 0; i < items.size(); ++i) {
            const HospitalRecord &h = items.at(i);
            table->setItem(i, 0, new QTableWidgetItem(h.id));
            table->setItem(i, 1, new QTableWidgetItem(h.code));
            table->setItem(i, 2, new QTableWidgetItem(h.name));
            table->setItem(i, 3, new QTableWidgetItem(h.region));
        }
    };
    reload();

    QObject::connect(addButton, &QPushButton::clicked, page, [=]() {
        if (!service) {
            QMessageBox::warning(page, QStringLiteral("提示"), QStringLiteral("医院服务未注册"));
            return;
        }
        HospitalRecord record;
        record.code = codeEdit->text().trimmed();
        record.name = nameEdit->text().trimmed();
        record.region = regionEdit->text().trimmed();
        const ServiceResult result = service->addHospital(record);
        if (!result.ok) {
            QMessageBox::warning(page, QStringLiteral("无法新增"), result.message);
            return;
        }
        if (context) {
            context->settings()->setCurrentHospitalId(result.id);
        }
        reload();
        codeEdit->clear();
        nameEdit->clear();
        regionEdit->clear();
    });

    QObject::connect(removeButton, &QPushButton::clicked, page, [=]() {
        const int row = table->currentRow();
        if (!service || row < 0 || row >= table->rowCount()) {
            return;
        }
        const QString id = table->item(row, 0)->text();
        if (QMessageBox::question(page, QStringLiteral("确认删除"),
                                  QStringLiteral("删除医院 %1？").arg(id)) != QMessageBox::Yes) {
            return;
        }
        const ServiceResult result = service->removeHospital(id);
        if (!result.ok) {
            QMessageBox::warning(page, QStringLiteral("无法删除"), result.message);
            return;
        }
        reload();
    });

    return page;
}

// ---------- 随访管理页 ----------
QWidget *createVisitPage(ModuleContext *context, QWidget *parent)
{
    auto *page = new QWidget(parent);
    page->setObjectName(QStringLiteral("visitPage"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(28, 24, 28, 24);
    layout->setSpacing(14);

    auto *title = new QLabel(QStringLiteral("随访管理（演示实现）"), page);
    title->setObjectName(QStringLiteral("pageHeader"));
    QFont font = title->font();
    font.setPointSize(18);
    font.setBold(true);
    title->setFont(font);
    layout->addWidget(title);
    layout->addWidget(makeBanner(
        QStringLiteral("随访通过患者全局 ID 关联；当前为内存演示数据，尚未接入 SQLite。"), page));

    auto *table = new QTableWidget(page);
    table->setColumnCount(5);
    table->setHorizontalHeaderLabels({QStringLiteral("随访 ID"), QStringLiteral("患者 ID"),
                                      QStringLiteral("类型"), QStringLiteral("日期"),
                                      QStringLiteral("状态")});
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    layout->addWidget(table, 1);

    auto *form = new QFormLayout();
    auto *patientEdit = new QLineEdit(page);
    auto *typeCombo = new QComboBox(page);
    typeCombo->addItem(visitTypeName(VisitType::Baseline), QVariant::fromValue(VisitType::Baseline));
    typeCombo->addItem(visitTypeName(VisitType::FollowUp), QVariant::fromValue(VisitType::FollowUp));
    auto *dateEdit = new QDateEdit(QDate::currentDate(), page);
    dateEdit->setCalendarPopup(true);
    form->addRow(QStringLiteral("患者全局 ID"), patientEdit);
    form->addRow(QStringLiteral("随访类型"), typeCombo);
    form->addRow(QStringLiteral("随访日期"), dateEdit);
    layout->addLayout(form);

    auto *buttons = new QHBoxLayout();
    auto *addButton = new QPushButton(QStringLiteral("新增随访"), page);
    addButton->setObjectName(QStringLiteral("primaryButton"));
    auto *removeButton = new QPushButton(QStringLiteral("删除选中"), page);
    removeButton->setObjectName(QStringLiteral("secondaryButton"));
    buttons->addWidget(addButton);
    buttons->addWidget(removeButton);
    buttons->addStretch(1);
    layout->addLayout(buttons);

    IVisitService *service = context ? context->service<IVisitService>() : nullptr;

    auto reload = [table, service]() {
        table->setRowCount(0);
        if (!service) {
            return;
        }
        const QVector<VisitRecord> items = service->listVisits();
        table->setRowCount(items.size());
        for (int i = 0; i < items.size(); ++i) {
            const VisitRecord &v = items.at(i);
            table->setItem(i, 0, new QTableWidgetItem(v.uuid));
            table->setItem(i, 1, new QTableWidgetItem(v.patientUuid));
            table->setItem(i, 2, new QTableWidgetItem(visitTypeName(v.type)));
            table->setItem(i, 3, new QTableWidgetItem(v.date.toString(QStringLiteral("yyyy-MM-dd"))));
            table->setItem(i, 4, new QTableWidgetItem(v.status));
        }
    };
    reload();

    QObject::connect(addButton, &QPushButton::clicked, page, [=]() {
        if (!service) {
            QMessageBox::warning(page, QStringLiteral("提示"), QStringLiteral("随访服务未注册"));
            return;
        }
        VisitRecord record;
        record.patientUuid = patientEdit->text().trimmed();
        record.type = qvariant_cast<VisitType>(typeCombo->currentData());
        record.date = dateEdit->date();
        const ServiceResult result = service->addVisit(record);
        if (!result.ok) {
            QMessageBox::warning(page, QStringLiteral("无法新增"), result.message);
            return;
        }
        reload();
    });

    QObject::connect(removeButton, &QPushButton::clicked, page, [=]() {
        const int row = table->currentRow();
        if (!service || row < 0 || row >= table->rowCount()) {
            return;
        }
        const QString uuid = table->item(row, 0)->text();
        const ServiceResult result = service->removeVisit(uuid);
        if (!result.ok) {
            QMessageBox::warning(page, QStringLiteral("无法删除"), result.message);
            return;
        }
        reload();
    });

    return page;
}

// ---------- 系统设置页 ----------
QWidget *createSettingsPage(ModuleContext *context, QWidget *parent)
{
    auto *page = new QWidget(parent);
    page->setObjectName(QStringLiteral("settingsPage"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(28, 24, 28, 24);
    layout->setSpacing(14);

    auto *title = new QLabel(QStringLiteral("系统设置"), page);
    title->setObjectName(QStringLiteral("pageHeader"));
    QFont font = title->font();
    font.setPointSize(18);
    font.setBold(true);
    title->setFont(font);
    layout->addWidget(title);
    layout->addWidget(makeBanner(
        QStringLiteral("以下为本地配置。数据库实物由 C 的模块初始化；本页只读取配置，不写患者数据。"), page));

    auto *form = new QFormLayout();
    AppSettings *settings = context ? context->settings() : nullptr;
    auto addReadonly = [&](const QString &label, const QString &value) {
        auto *field = new QLineEdit(value, page);
        field->setReadOnly(true);
        form->addRow(label, field);
    };
    addReadonly(QStringLiteral("应用版本"), QString::fromLatin1(kApplicationVersion));
    addReadonly(QStringLiteral("数据库路径"), settings ? settings->databasePath() : QStringLiteral("未配置"));
    addReadonly(QStringLiteral("用户数据目录"), settings ? settings->dataDirectory() : QStringLiteral("未配置"));
    addReadonly(QStringLiteral("当前医院 ID"), settings && !settings->currentHospitalId().isEmpty()
                                                    ? settings->currentHospitalId()
                                                    : QStringLiteral("未选择"));
    addReadonly(QStringLiteral("当前操作人员"), settings && !settings->currentOperatorId().isEmpty()
                                                     ? settings->currentOperatorId()
                                                     : QStringLiteral("未设置"));
    addReadonly(QStringLiteral("数据模式"),
                settings && settings->demoMode() ? QStringLiteral("演示数据（未接入 SQLite）")
                                                 : QStringLiteral("正式数据"));
    layout->addLayout(form);
    layout->addStretch(1);

    return page;
}

} // namespace

// ---------- IModule 实现 ----------
QWidget *HomeModule::createWidget(ModuleContext *context, QWidget *parent)
{
    return new HomePage(context, context ? context->registry() : nullptr, parent);
}

QWidget *HospitalModule::createWidget(ModuleContext *context, QWidget *parent)
{
    return createHospitalPage(context, parent);
}

QWidget *VisitModule::createWidget(ModuleContext *context, QWidget *parent)
{
    return createVisitPage(context, parent);
}

QWidget *SettingsModule::createWidget(ModuleContext *context, QWidget *parent)
{
    return createSettingsPage(context, parent);
}

QWidget* NeuropsychModule::createWidget(ModuleContext *context, QWidget *parent)
{
    return new PlaceholderPage(context, this);
}

} // namespace ads
