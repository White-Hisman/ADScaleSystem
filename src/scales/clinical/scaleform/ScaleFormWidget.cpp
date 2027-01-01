#include "ui/forms/FormOption.h"
#include "ui/forms/OptionGrid.h"
#include "ScaleFormWidget.h"

#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QCalendarWidget>
#include <QDateEdit>
#include <QDoubleSpinBox>
#include <QFont>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPalette>
#include <QRadioButton>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <cmath>
#include <utility>

namespace clinical {
namespace {

QColor errorColor(const QWidget *widget)
{
    const bool dark = widget->palette().color(QPalette::Window).lightness() < 128;
    return dark ? QColor(QStringLiteral("#ff8a80")) : QColor(QStringLiteral("#b00020"));
}

QString formatScore(double value)
{
    return QString::number(value, 'g', 4);
}

} // namespace

ScaleFormWidget::ScaleFormWidget(ScaleDefinition definition, QWidget *parent)
    : QWidget(parent)
    , m_definition(std::move(definition))
{
    buildUi();
    m_dirty = false;
    refreshSummary();
}

void ScaleFormWidget::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    root->addWidget(m_scroll);

    auto *content = new QWidget(m_scroll);
    auto *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(2, 6, 10, 6);
    contentLayout->setSpacing(12);
    m_scroll->setWidget(content);

    auto *title = new QLabel(m_definition.name, content);
    title->setObjectName("scaleTitle");
    QFont titleFont = title->font();
    titleFont.setPointSizeF(titleFont.pointSizeF() + 3.0);
    titleFont.setBold(true);
    title->setFont(titleFont);
    title->setWordWrap(true);
    contentLayout->addWidget(title);

    QStringList subtitleParts;
    if (!m_definition.version.isEmpty())
        subtitleParts.append(m_definition.version);
    subtitleParts.append(QStringLiteral("* 为提交必填项"));
    auto *subtitle = new QLabel(subtitleParts.join(QStringLiteral(" · ")), content);
    subtitle->setForegroundRole(QPalette::PlaceholderText);
    subtitle->setWordWrap(true);
    contentLayout->addWidget(subtitle);

    if (!m_definition.description.isEmpty()) {
        auto *description = new QLabel(m_definition.description, content);
        description->setWordWrap(true);
        contentLayout->addWidget(description);
    }

    if (!m_definition.instructions.isEmpty()) {
        auto *instructions = new QLabel(m_definition.instructions, content);
        instructions->setWordWrap(true);
        instructions->setForegroundRole(QPalette::PlaceholderText);
        contentLayout->addWidget(instructions);
    }

    m_summaryLabel = new QLabel(content);
    QFont summaryFont = m_summaryLabel->font();
    summaryFont.setBold(true);
    m_summaryLabel->setFont(summaryFont);
    contentLayout->addWidget(m_summaryLabel);

    for (const ScaleSection &section : m_definition.sections) {
        auto *box = new QGroupBox(section.title, content);
        box->setObjectName("questionGroup");
        auto *boxLayout = new QVBoxLayout(box);
        boxLayout->setContentsMargins(18, 14, 18, 16);
        boxLayout->setSpacing(14);

        if (!section.description.isEmpty()) {
            auto *description = new QLabel(section.description, box);
            description->setObjectName("groupHint");
            description->setWordWrap(true);
            description->setForegroundRole(QPalette::PlaceholderText);
            boxLayout->addWidget(description);
        }

        for (const ScaleItem &item : section.items) {
            QWidget *itemWidget = buildItem(item, box);
            boxLayout->addWidget(itemWidget);
        }

        contentLayout->addWidget(box);
    }

    contentLayout->addStretch(1);

    for (const ScaleSection &section : m_definition.sections) {
        for (const ScaleItem &item : section.items) {
            if (item.visibleParent.isEmpty())
                continue;
            m_visible.insert(item.code, m_definition.isItemVisible(item, rawAnswers()));
            if (auto *container = m_items.value(item.code).container)
                container->setVisible(m_visible.value(item.code));
        }
    }
}

QWidget *ScaleFormWidget::buildItem(const ScaleItem &item, QWidget *parent)
{
    auto *container = new QWidget(parent);
    auto *layout = new QVBoxLayout(container);
    const bool child = !item.visibleParent.isEmpty();
    container->setObjectName(child ? "childQuestion" : "mainQuestion");
    container->setAttribute(Qt::WA_StyledBackground);
    layout->setContentsMargins(child ? 18 : 0, 0, 0, 0);
    layout->setSpacing(7);

    auto *heading = new QHBoxLayout;
    heading->setSpacing(10);
    if (!item.itemNo.isEmpty()) {
        auto *number = new QLabel(item.itemNo, container);
        number->setObjectName("questionNumber");
        number->setMinimumWidth(child ? 38 : 24);
        heading->addWidget(number, 0, Qt::AlignVCenter);
    }
    auto *label = new QLabel(item.text, container);
    label->setObjectName("fieldCaption");
    label->setWordWrap(true);
    heading->addWidget(label, 0, Qt::AlignVCenter);
    if (item.required) {
        auto *required = new QLabel("*", container);
        required->setObjectName("requiredMark");
        required->setAccessibleName("必填");
        heading->addWidget(required, 0, Qt::AlignVCenter);
    }
    heading->addStretch(1);
    layout->addLayout(heading);

    if (!item.hint.isEmpty()) {
        auto *hint = new QLabel(item.hint, container);
        hint->setObjectName("groupHint");
        hint->setWordWrap(true);
        hint->setForegroundRole(QPalette::PlaceholderText);
        QFont hintFont = hint->font();
        hintFont.setPointSizeF(hintFont.pointSizeF() - 1.0);
        hint->setFont(hintFont);
        layout->addWidget(hint);
    }

    ItemUi ui;
    ui.container = container;

    switch (item.type) {
    case ScaleItemType::SingleChoice: {
        auto *gridHost = new QWidget(container);

        auto addRadio = [&](const QString &code, const QString &text, bool checked) {
            auto *button = new FormOption<QRadioButton>(text, gridHost);
            button->setAccessibleName(item.text + " " + text);
            button->setProperty("code", code);
            button->setProperty("unanswered", code.isEmpty());
            button->setChecked(checked);
            ui.buttons.append(button);
        };

        addRadio(QString(), QStringLiteral("未填写"), true);
        for (const ScaleOption &option : item.options)
            addRadio(option.code, option.label, false);

        const int columns = ui.buttons.size() <= 3 ? ui.buttons.size() : 2;
        auto *grid = new OptionGrid(gridHost, columns);
        for (auto *button : ui.buttons)
            grid->addWidget(button);

        ui.control = gridHost;
        layout->addWidget(gridHost);
        break;
    }
    case ScaleItemType::MultiChoice: {
        auto *boxHost = new QWidget(container);
        auto *boxLayout = new QVBoxLayout(boxHost);
        boxLayout->setContentsMargins(0, 0, 0, 0);
        boxLayout->setSpacing(4);
        for (const ScaleOption &option : item.options) {
            auto *button = new FormOption<QCheckBox>(option.label, boxHost);
            button->setProperty("code", option.code);
            ui.buttons.append(button);
            boxLayout->addWidget(button);
        }
        ui.control = boxHost;
        layout->addWidget(boxHost);
        break;
    }
    case ScaleItemType::Number: {
        const double step = std::pow(10.0, -item.decimals);
        ui.sentinel = (item.hasRange ? item.minimum : 0.0) - step;

        auto *spin = new QDoubleSpinBox(container);
        spin->setDecimals(item.decimals);
        spin->setRange(ui.sentinel, item.hasRange ? item.maximum : 1.0e6);
        spin->setSingleStep(step);
        spin->setSpecialValueText(QStringLiteral("未填写"));
        spin->setValue(ui.sentinel);
        if (!item.unit.isEmpty())
            spin->setSuffix(QStringLiteral(" ") + item.unit);
        spin->setMaximumWidth(240);

        ui.number = spin;
        ui.control = spin;
        layout->addWidget(spin);
        break;
    }
    case ScaleItemType::Text: {
        auto *edit = new QLineEdit(container);
        edit->setPlaceholderText(QStringLiteral("未填写"));
        edit->setClearButtonEnabled(true);
        ui.text = edit;
        ui.control = edit;
        layout->addWidget(edit);
        break;
    }
    case ScaleItemType::Date: {
        auto *edit = new QDateEdit(container);
        edit->setCalendarPopup(true);
        edit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
        edit->setSpecialValueText(QStringLiteral("未填写"));
        edit->setDate(edit->minimumDate());
        edit->calendarWidget()->setCurrentPage(QDate::currentDate().year(), QDate::currentDate().month());
        edit->setMaximumWidth(200);
        ui.date = edit;
        ui.control = edit;
        auto *line = new QHBoxLayout;
        line->addWidget(edit);
        auto *reset = new QPushButton("清除日期", container);
        connect(reset, &QPushButton::clicked, edit, [edit] { edit->setDate(edit->minimumDate()); });
        line->addWidget(reset);
        line->addStretch();
        layout->addLayout(line);
        break;
    }
    }

    ui.control->setAccessibleName(item.text);
    if (!item.missingOptions.isEmpty()) {
        auto *reason = new QComboBox(container);
        reason->setAccessibleName(item.text + " · 缺失原因");
        reason->addItem("正常录入 / 未采集", QString());
        for (const auto &state : item.missingOptions)
            reason->addItem(state.label, state.code);
        reason->setMaximumWidth(260);
        layout->addWidget(reason);
        ui.missing = reason;
        connect(reason, &QComboBox::currentIndexChanged, this, [this, control = ui.control](int index) {
            control->setDisabled(index > 0);
            markEdited();
        });
    }
    auto *error = new QLabel(container);
    error->setWordWrap(true);
    error->setVisible(false);
    QFont errorFont = error->font();
    errorFont.setPointSizeF(errorFont.pointSizeF() - 1.0);
    error->setFont(errorFont);
    error->setStyleSheet(QStringLiteral("color: %1;").arg(errorColor(error).name()));
    ui.error = error;
    layout->addWidget(error);

    m_items.insert(item.code, ui);
    connectItem(item, m_items[item.code]);

    return container;
}

void ScaleFormWidget::connectItem(const ScaleItem &item, ItemUi &ui)
{
    const QString code = item.code;

    switch (item.type) {
    case ScaleItemType::SingleChoice:
        for (QAbstractButton *button : ui.buttons) {
            connect(button, &QAbstractButton::toggled, this, [this, button](bool checked) {
                if (m_loading || !checked)
                    return;
                markEdited();
            });
        }
        break;
    case ScaleItemType::MultiChoice:
        for (QAbstractButton *button : ui.buttons) {
            connect(button, &QAbstractButton::toggled, this, [this, code, button](bool checked) {
                if (m_loading)
                    return;

                // 互斥项（NA）与具体选项不能同时成立。
                const ScaleItem *definition = m_definition.findItem(code);
                const ScaleOption *option = definition ? definition->option(button->property("code").toString())
                                                       : nullptr;
                if (checked && option && option->exclusive) {
                    for (QAbstractButton *other : m_items.value(code).buttons) {
                        if (other == button)
                            continue;
                        QSignalBlocker blocker(other);
                        other->setChecked(false);
                    }
                } else if (checked && option && !option->exclusive) {
                    for (QAbstractButton *other : m_items.value(code).buttons) {
                        const ScaleOption *otherOption = definition->option(other->property("code").toString());
                        if (otherOption && otherOption->exclusive) {
                            QSignalBlocker blocker(other);
                            other->setChecked(false);
                        }
                    }
                }

                markEdited();
            });
        }
        break;
    case ScaleItemType::Number:
        connect(ui.number, &QDoubleSpinBox::valueChanged, this, [this](double) {
            if (!m_loading)
                markEdited();
        });
        break;
    case ScaleItemType::Text:
        connect(ui.text, &QLineEdit::textChanged, this, [this](const QString &) {
            if (!m_loading)
                markEdited();
        });
        break;
    case ScaleItemType::Date:
        connect(ui.date, &QDateEdit::dateChanged, this, [this](const QDate &) {
            if (!m_loading)
                markEdited();
        });
        break;
    }
}

QVariantMap ScaleFormWidget::rawAnswers() const
{
    QVariantMap result;

    for (const ScaleSection &section : m_definition.sections) {
        for (const ScaleItem &item : section.items) {
            const ItemUi &ui = m_items.value(item.code);

            if (ui.missing && ui.missing->currentIndex() > 0) {
                result.insert(item.code, QVariantMap{{"missing", ui.missing->currentData()}});
                continue;
            }
            switch (item.type) {
            case ScaleItemType::SingleChoice: {
                QString chosen;
                for (QAbstractButton *button : ui.buttons) {
                    if (button->isChecked()) {
                        chosen = button->property("code").toString();
                        break;
                    }
                }
                if (!chosen.isEmpty())
                    result.insert(item.code, chosen);
                break;
            }
            case ScaleItemType::MultiChoice: {
                QStringList chosen;
                for (QAbstractButton *button : ui.buttons) {
                    if (button->isChecked())
                        chosen.append(button->property("code").toString());
                }
                if (!chosen.isEmpty())
                    result.insert(item.code, chosen.join(QLatin1Char(',')));
                break;
            }
            case ScaleItemType::Number:
                if (ui.number && ui.number->value() != ui.sentinel)
                    result.insert(item.code, ui.number->value());
                break;
            case ScaleItemType::Text:
                if (ui.text && !ui.text->text().trimmed().isEmpty())
                    result.insert(item.code, ui.text->text().trimmed());
                break;
            case ScaleItemType::Date:
                if (ui.date && ui.date->date() != ui.date->minimumDate())
                    result.insert(item.code, ui.date->date().toString(QStringLiteral("yyyy-MM-dd")));
                break;
            }
        }
    }

    return result;
}

QVariantMap ScaleFormWidget::answers() const
{
    const QVariantMap raw = rawAnswers();
    QVariantMap visible;

    for (auto it = raw.constBegin(); it != raw.constEnd(); ++it) {
        if (m_visible.value(it.key(), true))
            visible.insert(it.key(), it.value());
    }

    return visible;
}

void ScaleFormWidget::setAnswers(const QVariantMap &answers)
{
    clearIssues();
    m_loading = true;

    for (const ScaleSection &section : m_definition.sections) {
        for (const ScaleItem &item : section.items)
            clearItem(item.code);
    }

    for (auto it = answers.constBegin(); it != answers.constEnd(); ++it) {
        const ScaleItem *item = m_definition.findItem(it.key());
        if (!item)
            continue;

        // 多选既接受逗号分隔字符串，也接受 QStringList。
        if (item->type == ScaleItemType::MultiChoice && it.value().canConvert<QStringList>()) {
            applyAnswer(*item, it.value().toStringList().join(QLatin1Char(',')));
        } else {
            applyAnswer(*item, it.value());
        }
    }

    m_loading = false;

    updateVisibility();
    setDirty(false);
    refreshSummary();
    emit answersChanged();
}

void ScaleFormWidget::clearAnswers()
{
    setAnswers(QVariantMap());
}

void ScaleFormWidget::applyAnswer(const ScaleItem &item, const QVariant &value)
{
    const ItemUi &ui = m_items.value(item.code);
    if (!ui.container)
        return;
    if (ui.missing && value.typeId() == QMetaType::QVariantMap) {
        ui.missing->setCurrentIndex(ui.missing->findData(value.toMap().value("missing")));
        return;
    }

    switch (item.type) {
    case ScaleItemType::SingleChoice: {
        const QString code = value.toString().trimmed();
        bool matched = false;
        for (QAbstractButton *button : ui.buttons) {
            QSignalBlocker blocker(button);
            const bool isMatch = !code.isEmpty() && button->property("code").toString() == code;
            button->setChecked(isMatch);
            matched = matched || isMatch;
        }
        if (!matched) {
            for (QAbstractButton *button : ui.buttons) {
                QSignalBlocker blocker(button);
                button->setChecked(button->property("code").toString().isEmpty());
            }
        }
        break;
    }
    case ScaleItemType::MultiChoice: {
        const QStringList codes = value.toString().split(QLatin1Char(','), Qt::SkipEmptyParts);
        for (QAbstractButton *button : ui.buttons) {
            QSignalBlocker blocker(button);
            button->setChecked(codes.contains(button->property("code").toString().trimmed()));
        }
        break;
    }
    case ScaleItemType::Number:
        if (ui.number) {
            QSignalBlocker blocker(ui.number);
            bool ok = false;
            const double number = value.toDouble(&ok);
            ui.number->setValue(ok ? number : ui.sentinel);
        }
        break;
    case ScaleItemType::Text:
        if (ui.text) {
            QSignalBlocker blocker(ui.text);
            ui.text->setText(value.toString());
        }
        break;
    case ScaleItemType::Date:
        if (ui.date) {
            QSignalBlocker blocker(ui.date);
            const QDate date = QDate::fromString(value.toString(), QStringLiteral("yyyy-MM-dd"));
            ui.date->setDate(date.isValid() ? date : ui.date->minimumDate());
        }
        break;
    }
}

void ScaleFormWidget::clearItem(const QString &itemCode)
{
    const ScaleItem *item = m_definition.findItem(itemCode);
    const ItemUi &ui = m_items.value(itemCode);
    if (!item || !ui.container)
        return;

    if (ui.missing) {
        QSignalBlocker blocker(ui.missing);
        ui.missing->setCurrentIndex(0);
        ui.control->setEnabled(true);
    }
    QSignalBlocker containerBlocker(ui.container);
    Q_UNUSED(containerBlocker)

    switch (item->type) {
    case ScaleItemType::SingleChoice:
        for (QAbstractButton *button : ui.buttons) {
            QSignalBlocker blocker(button);
            button->setChecked(button->property("code").toString().isEmpty());
        }
        break;
    case ScaleItemType::MultiChoice:
        for (QAbstractButton *button : ui.buttons) {
            QSignalBlocker blocker(button);
            button->setChecked(false);
        }
        break;
    case ScaleItemType::Number:
        if (ui.number) {
            QSignalBlocker blocker(ui.number);
            ui.number->setValue(ui.sentinel);
        }
        break;
    case ScaleItemType::Text:
        if (ui.text) {
            QSignalBlocker blocker(ui.text);
            ui.text->clear();
        }
        break;
    case ScaleItemType::Date:
        if (ui.date) {
            QSignalBlocker blocker(ui.date);
            ui.date->setDate(ui.date->minimumDate());
            const auto today = QDate::currentDate();
            ui.date->calendarWidget()->setCurrentPage(today.year(), today.month());
        }
        break;
    }
}

void ScaleFormWidget::updateVisibility()
{
    const QList<const ScaleItem *> items = m_definition.allItems();

    for (int pass = 0; pass < 4; ++pass) {
        bool changed = false;
        const QVariantMap snapshot = rawAnswers();

        for (const ScaleItem *item : items) {
            if (item->visibleParent.isEmpty())
                continue;

            const bool visible = m_definition.isItemVisible(*item, snapshot);
            if (m_visible.value(item->code, true) != visible) {
                m_visible.insert(item->code, visible);
                if (auto *container = m_items.value(item->code).container)
                    container->setVisible(visible);
                changed = true;
            }

            if (!visible && snapshot.contains(item->code)) {
                clearItem(item->code);
                changed = true;
            }
        }

        if (!changed)
            break;
    }
}

void ScaleFormWidget::markEdited()
{
    if (m_loading)
        return;

    clearIssues();
    updateVisibility();
    setDirty(true);
    refreshSummary();
    emit answersChanged();
}

void ScaleFormWidget::setDirty(bool dirty)
{
    if (m_dirty == dirty)
        return;
    m_dirty = dirty;
    emit dirtyChanged(m_dirty);
}

void ScaleFormWidget::refreshSummary()
{
    const QVariantMap current = answers();
    const int answered = m_definition.answeredCount(current);
    const int visible = m_definition.visibleCount(current);

    QString text;
    if (m_definition.hasTotal) {
        if (visible > 0 && answered == visible)
            text = QStringLiteral("总分 %1 / %2（%3/%3 已答）")
                       .arg(formatScore(totalScore()))
                       .arg(formatScore(m_definition.totalMax))
                       .arg(visible);
        else
            text = QStringLiteral("总分 —（%1/%2 已答）").arg(answered).arg(visible);
    } else {
        text = QStringLiteral("已答 %1 / %2").arg(answered).arg(visible);
    }

    if (m_summaryLabel && m_summaryLabel->text() != text)
        m_summaryLabel->setText(text);

    emit totalScoreChanged(totalScore());
}

QList<ScaleValidationIssue> ScaleFormWidget::validate(bool forSubmit) const
{
    return m_definition.validate(answers(), forSubmit);
}

QList<ScaleValidationIssue> ScaleFormWidget::consistencyWarnings() const
{
    return m_definition.consistencyWarnings(answers());
}

int ScaleFormWidget::showIssues(const QList<ScaleValidationIssue> &issues)
{
    clearIssues();

    QWidget *firstAnchor = nullptr;
    for (const ScaleValidationIssue &issue : issues) {
        const ItemUi &ui = m_items.value(issue.itemCode);
        if (!ui.error)
            continue;
        ui.error->setText(issue.message);
        ui.error->setVisible(true);

        if (!firstAnchor) {
            firstAnchor = ui.container;
            if (!ui.buttons.isEmpty())
                ui.buttons.first()->setFocus();
            else if (ui.control)
                ui.control->setFocus();
        }
    }

    if (firstAnchor && m_scroll)
        m_scroll->ensureWidgetVisible(firstAnchor);

    return issues.size();
}

void ScaleFormWidget::clearIssues()
{
    for (auto it = m_items.begin(); it != m_items.end(); ++it) {
        if (it->error) {
            it->error->clear();
            it->error->setVisible(false);
        }
    }
}

double ScaleFormWidget::totalScore() const
{
    return m_definition.totalScore(answers());
}

bool ScaleFormWidget::isComplete() const
{
    return m_definition.isComplete(answers());
}

int ScaleFormWidget::answeredCount() const
{
    return m_definition.answeredCount(answers());
}

int ScaleFormWidget::visibleCount() const
{
    return m_definition.visibleCount(answers());
}

QWidget *ScaleFormWidget::itemAnchor(const QString &itemCode) const
{
    const ItemUi ui = m_items.value(itemCode);
    return ui.container ? ui.container : ui.control;
}

} // namespace clinical
