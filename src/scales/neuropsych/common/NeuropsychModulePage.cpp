#include "NeuropsychModulePage.h"

#include "NeuropsychScaleCatalog.h"
#include "NeuropsychScalePage.h"

#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace ads {
namespace neuropsych {

NeuropsychModulePage::NeuropsychModulePage(ModuleContext *context, QWidget *parent)
    : QWidget(parent)
    , m_context(context)
{
    m_dictionaryOk = m_dictionary.loadFromFile(QStringLiteral(":/dict/fields.csv"),
                                               &m_dictionaryError);
    initUi();
}

NeuropsychModulePage::NeuropsychModulePage(const FieldDictionary &dictionary,
                                           ModuleContext *context,
                                           QWidget *parent)
    : QWidget(parent)
    , m_context(context)
    , m_dictionary(dictionary)
    , m_dictionaryOk(dictionary.fieldCount() > 0)
{
    if (!m_dictionaryOk)
        m_dictionaryError = QStringLiteral("传入的字段字典为空");
    initUi();
}

void NeuropsychModulePage::initUi()
{
    setObjectName(QStringLiteral("neuropsychModulePage"));

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(20, 16, 20, 12);
    outer->setSpacing(8);

    auto *title = new QLabel(QStringLiteral("神经心理、功能与睡眠量表"), this);
    title->setObjectName(QStringLiteral("pageHeader"));
    QFont titleFont = title->font();
    titleFont.setPointSize(18);
    titleFont.setBold(true);
    title->setFont(titleFont);
    outer->addWidget(title);

    auto *subtitle = new QLabel(
        QStringLiteral("E 模块 · 17 个公共 scale_code · 683 个字段 · 字典驱动分页录入 · "
                       "草稿写本地扩展表，提交写统一结果库 scale_response / scale_result"),
        this);
    subtitle->setObjectName(QStringLiteral("pageSubtitle"));
    subtitle->setWordWrap(true);
    outer->addWidget(subtitle);

    if (m_dictionaryOk) {
        QStringList missing;
        for (const QString &code : scaleCodes()) {
            if (m_dictionary.fieldsOf(code).isEmpty())
                missing.append(code);
        }
        if (!missing.isEmpty()) {
            m_dictionaryOk = false;
            m_dictionaryError = QStringLiteral("字段字典缺少 E 侧量表：%1").arg(missing.join(QStringLiteral("、")));
        }
    }

    if (!m_dictionaryOk) {
        m_errorLabel = new QLabel(
            QStringLiteral("无法加载字段字典（:/dict/fields.csv）：%1").arg(m_dictionaryError),
            this);
        m_errorLabel->setWordWrap(true);
        m_errorLabel->setStyleSheet(QStringLiteral("color: #b42318;"));
        outer->addWidget(m_errorLabel);
        outer->addStretch(1);
        return;
    }

    auto *body = new QHBoxLayout();
    body->setSpacing(12);

    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("neuropsychScaleList"));
    m_list->setFixedWidth(270);
    m_list->setAlternatingRowColors(true);
    for (const QString &code : scaleCodes()) {
        auto *item = new QListWidgetItem(shortNameForScale(code), m_list);
        item->setData(Qt::UserRole, code);
        item->setToolTip(QStringLiteral("%1 · %2").arg(code, hintForScale(code)));
    }
    body->addWidget(m_list);

    m_stack = new QStackedWidget(this);
    body->addWidget(m_stack, 1);
    outer->addLayout(body, 1);

    connect(m_list, &QListWidget::currentRowChanged,
            this, &NeuropsychModulePage::showScaleAt);

    if (m_list->count() > 0)
        m_list->setCurrentRow(0);
}

bool NeuropsychModulePage::dictionaryLoaded() const
{
    return m_dictionaryOk;
}

QString NeuropsychModulePage::dictionaryError() const
{
    return m_dictionaryError;
}

QStringList NeuropsychModulePage::availableScaleCodes() const
{
    return m_dictionaryOk ? scaleCodes() : QStringList();
}

QListWidget *NeuropsychModulePage::scaleList() const
{
    return m_list;
}

void NeuropsychModulePage::showScaleAt(int index)
{
    if (!m_dictionaryOk || !m_list || index < 0 || index >= m_list->count())
        return;
    const QString code = m_list->item(index)->data(Qt::UserRole).toString();
    NeuropsychScalePage *page = m_pages.value(code, nullptr);
    if (!page) {
        page = new NeuropsychScalePage(code, &m_dictionary, m_context, m_stack);
        m_pages.insert(code, page);
        m_stack->addWidget(page);
    }
    m_stack->setCurrentWidget(page);
}

NeuropsychScalePage *NeuropsychModulePage::openScale(const QString &scaleCode)
{
    if (!m_dictionaryOk || !m_list)
        return nullptr;
    const int index = scaleCodes().indexOf(scaleCode);
    if (index < 0 || index >= m_list->count())
        return nullptr;
    m_list->setCurrentRow(index);
    return currentScalePage();
}

NeuropsychScalePage *NeuropsychModulePage::currentScalePage() const
{
    return m_stack ? qobject_cast<NeuropsychScalePage *>(m_stack->currentWidget()) : nullptr;
}

} // namespace neuropsych
} // namespace ads
