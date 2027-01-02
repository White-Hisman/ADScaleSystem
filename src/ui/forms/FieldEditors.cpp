#include "ui/forms/FormOption.h"
#include "OptionGrid.h"
#include "FieldEditors.h"

#include "FormWidgets.h"
#include "ui/theme/Theme.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>
#include <QtMath>

namespace {

bool prefersDropdown(const FieldSpec &spec)
{
    if (spec.options.size() > 4)
        return true;

    for (const FieldOption &option : spec.options) {
        if (option.meaning.size() > 12)
            return true;
    }

    return false;
}

bool prefersMultiline(const FieldSpec &spec)
{
    if (spec.label.size() > 26)
        return true;

    static const QStringList hints{QStringLiteral("说明"), QStringLiteral("备注"),
                                   QStringLiteral("描述"), QStringLiteral("其他"),
                                   QStringLiteral("错误"), QStringLiteral("记录")};
    for (const QString &hint : hints) {
        if (spec.label.contains(hint))
            return true;
    }

    return false;
}

QString optionText(const FieldOption &option)
{
    if (option.meaning.isEmpty())
        return option.code;

    return option.meaning;
}

}

IFieldEditor::IFieldEditor(const FieldSpec &spec, QWidget *parent)
    : QWidget(parent)
    , m_spec(spec)
{
}

const FieldSpec &IFieldEditor::spec() const
{
    return m_spec;
}

void IFieldEditor::flushPending()
{
}

void IFieldEditor::setLocked(bool locked)
{
    m_locked = locked;
    setEnabled(!locked);
}

bool IFieldEditor::isLocked() const
{
    return m_locked;
}

void IFieldEditor::notifyEdited()
{
    emit answerEdited();
}

ChoiceEditor::ChoiceEditor(const FieldSpec &spec, QWidget *parent)
    : IFieldEditor(spec, parent)
{
    if (prefersDropdown(spec)) {
        auto *layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(8);

        m_combo = new QComboBox(this);
        m_combo->setObjectName(QStringLiteral("choiceCombo"));
        m_combo->addItem(QStringLiteral("请选择"), QString());
        m_combo->setMinimumWidth(320);
        m_combo->setCursor(Qt::PointingHandCursor);
        connect(m_combo, &QComboBox::currentIndexChanged, this, [this](int) { notifyEdited(); });

        layout->addWidget(m_combo);
        layout->addStretch(1);

        m_comboCodes.append(QString());
        for (const FieldOption &option : spec.options) {
            m_combo->addItem(optionText(option));
            m_comboCodes.append(option.code);
        }

        return;
    }

    auto *layout = new OptionGrid(this, spec.options.size());
    auto *group = new QButtonGroup(this);
    for (const FieldOption &option : spec.options) {
        auto *radio = new FormOption<QRadioButton>(optionText(option), this);
        radio->setCursor(Qt::PointingHandCursor);
        group->addButton(radio);
        connect(radio, &QRadioButton::toggled, this, [this](bool checked) {
            if (checked)
                notifyEdited();
        });
        layout->addWidget(radio);
        m_radios.append(radio);
        m_radioCodes.append(option.code);
    }
}

QString ChoiceEditor::codeAt(int index) const
{
    if (m_combo)
        return index >= 0 && index < m_comboCodes.size() ? m_comboCodes.at(index) : QString();

    for (int position = 0; position < m_radios.size(); ++position) {
        if (m_radios.at(position)->isChecked())
            return m_radioCodes.at(position);
    }

    return QString();
}

QString ChoiceEditor::selectedCode() const
{
    if (m_combo)
        return m_combo->currentIndex() > 0 ? codeAt(m_combo->currentIndex()) : QString();

    return codeAt(0);
}

void ChoiceEditor::selectCode(const QString &code)
{
    if (m_combo) {
        const int index = m_comboCodes.indexOf(code);
        m_combo->setCurrentIndex(index > 0 ? index : 0);
        return;
    }

    for (int index = 0; index < m_radios.size(); ++index) {
        const bool matched = m_radioCodes.at(index) == code;
        const QSignalBlocker blocker(m_radios.at(index));
        m_radios.at(index)->setChecked(matched);
    }
}

FieldAnswer ChoiceEditor::answer()
{
    FieldAnswer result;
    result.fieldCode = m_spec.fieldCode;

    const QString code = selectedCode();
    if (code.isEmpty())
        return result;

    const FieldOption *option = m_spec.option(code);
    result.collected = true;
    if (option && option->isMissing()) {
        AnswerState state = AnswerState::Na;
        if (!parseAnswerState(option->missingState, &state))
            state = AnswerState::Na;
        result.state = state;
        result.optionCode = code;
        return result;
    }

    result.state = AnswerState::Answered;
    result.value = QJsonValue(code);

    return result;
}

void ChoiceEditor::setAnswer(const FieldAnswer &answer)
{
    if (!answer.collected || answer.state != AnswerState::Answered) {
        selectCode(answer.optionCode);
        return;
    }

    selectCode(answer.value.toString());
}

void ChoiceEditor::clearAnswer()
{
    selectCode(QString());
}

void ChoiceEditor::setLocked(bool locked)
{
    IFieldEditor::setLocked(locked);
}

ChoicesEditor::ChoicesEditor(const FieldSpec &spec, QWidget *parent)
    : IFieldEditor(spec, parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);

    auto *grid = new QGridLayout();
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(18);
    grid->setVerticalSpacing(6);

    int row = 0;
    int column = 0;
    for (const FieldOption &option : spec.options) {
        auto *box = new FormOption<QCheckBox>(optionText(option), this);
        box->setCursor(Qt::PointingHandCursor);
        connect(box, &QCheckBox::toggled, this, [this, code = option.code](bool checked) {
            if (checked)
                applyExclusive(code);
            notifyEdited();
        });
        grid->addWidget(box, row, column);
        m_boxes.append(box);
        m_codes.append(option.code);

        ++column;
        if (column == 3) {
            column = 0;
            ++row;
        }
    }

    layout->addLayout(grid);

    if (spec.allowEmpty) {
        m_emptyMark = new FormOption<QCheckBox>(QStringLiteral("明确为空"), this);
        m_emptyMark->setCursor(Qt::PointingHandCursor);
        connect(m_emptyMark, &QCheckBox::toggled, this, [this](bool checked) {
            if (!checked)
                return;
            for (QCheckBox *box : m_boxes) {
                if (box->isChecked()) {
                    const QSignalBlocker blocker(box);
                    box->setChecked(false);
                }
            }
            notifyEdited();
        });
        layout->addWidget(m_emptyMark);
    }

    if (spec.exclusive.isEmpty() && !spec.allowEmpty)
        layout->addStretch(1);
}

void ChoicesEditor::applyExclusive(const QString &code)
{
    if (m_spec.exclusive.contains(code)) {
        for (int index = 0; index < m_boxes.size(); ++index) {
            if (m_codes.at(index) == code)
                continue;
            if (!m_boxes.at(index)->isChecked())
                continue;
            const QSignalBlocker blocker(m_boxes.at(index));
            m_boxes.at(index)->setChecked(false);
        }
    } else {
        for (int index = 0; index < m_boxes.size(); ++index) {
            if (!m_spec.exclusive.contains(m_codes.at(index)))
                continue;
            if (!m_boxes.at(index)->isChecked())
                continue;
            const QSignalBlocker blocker(m_boxes.at(index));
            m_boxes.at(index)->setChecked(false);
        }
    }

    if (m_emptyMark && m_emptyMark->isChecked()) {
        const QSignalBlocker blocker(m_emptyMark);
        m_emptyMark->setChecked(false);
    }
}

QStringList ChoicesEditor::selectedCodes() const
{
    QStringList selected;
    for (int index = 0; index < m_boxes.size(); ++index) {
        if (m_boxes.at(index)->isChecked())
            selected.append(m_codes.at(index));
    }

    return selected;
}

FieldAnswer ChoicesEditor::answer()
{
    FieldAnswer result;
    result.fieldCode = m_spec.fieldCode;

    if (m_emptyMark && m_emptyMark->isChecked()) {
        result.collected = true;
        result.state = AnswerState::Answered;
        result.value = QJsonArray();
        return result;
    }

    const QStringList selected = selectedCodes();
    if (selected.isEmpty())
        return result;

    QJsonArray array;
    for (const QString &code : selected)
        array.append(code);

    result.collected = true;
    result.state = AnswerState::Answered;
    result.value = array;

    return result;
}

void ChoicesEditor::setAnswer(const FieldAnswer &answer)
{
    for (QCheckBox *box : m_boxes) {
        const QSignalBlocker blocker(box);
        box->setChecked(false);
    }
    if (m_emptyMark) {
        const QSignalBlocker blocker(m_emptyMark);
        m_emptyMark->setChecked(false);
    }

    if (!answer.collected || answer.state != AnswerState::Answered)
        return;

    const QJsonArray array = answer.value.toArray();
    if (array.isEmpty()) {
        if (m_emptyMark) {
            const QSignalBlocker blocker(m_emptyMark);
            m_emptyMark->setChecked(true);
        }
        return;
    }

    for (const QJsonValue &value : array) {
        for (int index = 0; index < m_codes.size(); ++index) {
            if (m_codes.at(index) != value.toString() || !m_boxes.at(index)->isEnabled())
                continue;
            const QSignalBlocker blocker(m_boxes.at(index));
            m_boxes.at(index)->setChecked(true);
        }
    }
}

void ChoicesEditor::clearAnswer()
{
    for (QCheckBox *box : m_boxes) {
        const QSignalBlocker blocker(box);
        box->setChecked(false);
    }
    if (m_emptyMark) {
        const QSignalBlocker blocker(m_emptyMark);
        m_emptyMark->setChecked(false);
    }
}

void ChoicesEditor::setLocked(bool locked)
{
    IFieldEditor::setLocked(locked);
}

NumberEditor::NumberEditor(const FieldSpec &spec, QWidget *parent)
    : IFieldEditor(spec, parent)
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    const int decimals = spec.decimals >= 0 ? spec.decimals : 2;
    const double step = decimals == 0 ? 1.0 : 1.0 / qPow(10.0, decimals);
    const double lower = -1000000000.0;
    const double upper = 1000000000.0;
    m_sentinel = lower;

    m_spin = new QDoubleSpinBox(this);
    m_spin->setObjectName(QStringLiteral("numberSpin"));
    m_spin->setDecimals(decimals);
    m_spin->setRange(lower, upper);
    m_spin->setSingleStep(step);
    m_spin->setSpecialValueText(QStringLiteral("未填"));
    m_spin->setValue(m_sentinel);
    m_spin->setMinimumWidth(160);
    m_spin->setKeyboardTracking(false);
    connect(m_spin, &QDoubleSpinBox::valueChanged, this, [this](double) { notifyEdited(); });

    if (spec.scaleCode == "mmse" && spec.fieldCode.startsWith("score_")) {
        m_spin->hide();
        auto *group = new QButtonGroup(this);
        for (int score : {1, 0}) {
            auto *button = new FormOption<QRadioButton>(score ? "正确  ·  1 分" : "错误  ·  0 分", this);
            group->addButton(button, score);
            layout->addWidget(button);
            connect(button, &QRadioButton::clicked, this, [this, score] { setNumericValue(score); });
        }
        connect(m_spin, &QDoubleSpinBox::valueChanged, this, [group](double value) {
            group->setExclusive(false);
            for (auto *button : group->buttons()) button->setChecked(group->id(button) == value);
            group->setExclusive(true);
        });
        layout->addStretch();
        return;
    }
    layout->addWidget(m_spin);

    if (spec.hasMinimum || spec.hasMaximum) {
        const QString lowerText = spec.hasMinimum ? QString::number(spec.minimum, 'g', 12) : QStringLiteral("-∞");
        const QString upperText = spec.hasMaximum ? QString::number(spec.maximum, 'g', 12) : QStringLiteral("+∞");
        auto *hint = new QLabel(QStringLiteral("范围 %1 ~ %2").arg(lowerText, upperText), this);
        hint->setObjectName(QStringLiteral("muted"));
        layout->addWidget(hint);
    }

    if (!spec.unit.isEmpty()) {
        auto *unit = new QLabel(spec.unit, this);
        unit->setObjectName(QStringLiteral("muted"));
        layout->addWidget(unit);
    }

    layout->addStretch(1);
}

void NumberEditor::setNumericValue(double value)
{
    m_spin->setValue(value);
}

double NumberEditor::numericValue() const
{
    const double value = m_spin->value();

    return qFuzzyCompare(value, m_sentinel) ? m_sentinel : value;
}

FieldAnswer NumberEditor::answer()
{
    FieldAnswer result;
    result.fieldCode = m_spec.fieldCode;

    const double value = m_spin->value();
    if (qFuzzyCompare(value, m_sentinel))
        return result;

    result.collected = true;
    result.state = AnswerState::Answered;
    result.value = value;

    return result;
}

void NumberEditor::setAnswer(const FieldAnswer &answer)
{
    if (answer.collected && answer.state == AnswerState::Answered && answer.value.isDouble()) {
        m_spin->setValue(answer.value.toDouble());
        return;
    }

    m_spin->setValue(m_sentinel);
}

void NumberEditor::clearAnswer()
{
    m_spin->setValue(m_sentinel);
}

TextEditor::TextEditor(const FieldSpec &spec, QWidget *parent)
    : IFieldEditor(spec, parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);

    if (prefersMultiline(spec)) {
        m_area = new QPlainTextEdit(this);
        m_area->setPlaceholderText(QStringLiteral("请输入文字，避免填写可识别个人身份的内容"));
        m_area->setFixedHeight(78);
        connect(m_area, &QPlainTextEdit::textChanged, this, [this]() { notifyEdited(); });
        layout->addWidget(m_area);
        return;
    }

    m_line = new QLineEdit(this);
    m_line->setPlaceholderText(QStringLiteral("请输入文字"));
    m_line->setMaxLength(200);
    connect(m_line, &QLineEdit::textChanged, this, [this](const QString &) { notifyEdited(); });
    layout->addWidget(m_line);
}

void TextEditor::setTextValue(const QString &text)
{
    if (m_area)
        m_area->setPlainText(text);
    else
        m_line->setText(text);
}

QString TextEditor::textValue() const
{
    if (m_area)
        return m_area->toPlainText().trimmed();

    return m_line->text().trimmed();
}

FieldAnswer TextEditor::answer()
{
    FieldAnswer result;
    result.fieldCode = m_spec.fieldCode;

    const QString text = textValue();
    if (text.isEmpty())
        return result;

    result.collected = true;
    result.state = AnswerState::Answered;
    result.value = text;

    return result;
}

void TextEditor::setAnswer(const FieldAnswer &answer)
{
    if (answer.collected && answer.state == AnswerState::Answered)
        setTextValue(answer.value.toString());
    else
        clearAnswer();
}

void TextEditor::clearAnswer()
{
    setTextValue(QString());
}

DateEditor::DateEditor(const FieldSpec &spec, QWidget *parent)
    : IFieldEditor(spec, parent)
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    m_edit = new QDateEdit(this);
    m_edit->setCalendarPopup(true);
    m_edit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    m_edit->setMinimumDate(QDate(1900, 1, 1));
    m_edit->setMaximumDate(QDate(2999, 12, 31));
    m_edit->setSpecialValueText(QStringLiteral("未填"));
    m_edit->setDate(QDate(1900, 1, 1));
    m_edit->setMinimumWidth(180);
    connect(m_edit, &QDateEdit::dateChanged, this, [this](const QDate &) { notifyEdited(); });

    layout->addWidget(m_edit);
    layout->addStretch(1);
}

void DateEditor::setDateText(const QString &text)
{
    const QDate date = QDate::fromString(text, QStringLiteral("yyyy-MM-dd"));
    m_edit->setDate(date.isValid() ? date : QDate(1900, 1, 1));
}

QString DateEditor::dateText() const
{
    if (m_edit->date() == QDate(1900, 1, 1))
        return QString();

    return m_edit->date().toString(QStringLiteral("yyyy-MM-dd"));
}

FieldAnswer DateEditor::answer()
{
    FieldAnswer result;
    result.fieldCode = m_spec.fieldCode;

    const QString text = dateText();
    if (text.isEmpty())
        return result;

    result.collected = true;
    result.state = AnswerState::Answered;
    result.value = text;

    return result;
}

void DateEditor::setAnswer(const FieldAnswer &answer)
{
    if (answer.collected && answer.state == AnswerState::Answered)
        setDateText(answer.value.toString());
    else
        clearAnswer();
}

void DateEditor::clearAnswer()
{
    m_edit->setDate(QDate(1900, 1, 1));
}

TimeEditor::TimeEditor(const FieldSpec &spec, QWidget *parent)
    : IFieldEditor(spec, parent)
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    m_line = new QLineEdit(this);
    m_line->setPlaceholderText(QStringLiteral("HH:mm:ss，如 09:30:00"));
    m_line->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("^([01]\\d|2[0-3]):[0-5]\\d:[0-5]\\d$")), this));
    m_line->setFixedWidth(212);
    connect(m_line, &QLineEdit::textChanged, this, [this](const QString &) { notifyEdited(); });

    layout->addWidget(m_line);
    layout->addStretch(1);
}

void TimeEditor::setTimeText(const QString &text)
{
    m_line->setText(text);
}

QString TimeEditor::timeText() const
{
    return m_line->text().trimmed();
}

FieldAnswer TimeEditor::answer()
{
    FieldAnswer result;
    result.fieldCode = m_spec.fieldCode;

    const QString text = timeText();
    if (text.isEmpty())
        return result;

    result.collected = true;
    result.state = AnswerState::Answered;
    result.value = text;

    return result;
}

void TimeEditor::setAnswer(const FieldAnswer &answer)
{
    if (answer.collected && answer.state == AnswerState::Answered)
        setTimeText(answer.value.toString());
    else
        clearAnswer();
}

void TimeEditor::clearAnswer()
{
    m_line->clear();
}

DurationEditor::DurationEditor(const FieldSpec &spec, QWidget *parent)
    : IFieldEditor(spec, parent)
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);

    m_stopwatch = new StopwatchControl(this);

    m_spin = new QSpinBox(this);
    m_spin->setObjectName(QStringLiteral("durationSpin"));
    m_spin->setRange(-1, 2147483647);
    m_spin->setSpecialValueText("未填");
    m_spin->setValue(-1);
    m_spin->setSuffix(QStringLiteral(" 秒"));
    m_spin->setMinimumWidth(120);
    connect(m_spin, &QSpinBox::valueChanged, this, [this](int value) {
        m_touched = value >= 0;
        if (m_stopwatch)
            m_stopwatch->setElapsedSeconds(value);
        notifyEdited();
    });

    connect(m_stopwatch, &StopwatchControl::elapsedChanged, this, [this](int seconds) {
        m_touched = m_touched || seconds > 0;
        const QSignalBlocker blocker(m_spin);
        m_spin->setValue(seconds);
        notifyEdited();
    });

    connect(m_stopwatch, &StopwatchControl::captured, this, [this](int seconds) {
        m_touched = true;
        const QSignalBlocker blocker(m_spin);
        m_spin->setValue(seconds);
        notifyEdited();
    });

    if (spec.scaleCode == "psqi" && spec.fieldCode == "q4") {
        // 睡眠时长按小时、分钟录入；公共字典的 duration 仍以整数秒存储。
        m_stopwatch->hide();
        m_spin->hide();
        auto *hours = m_sleepHours = new QSpinBox(this);
        auto *minutes = m_sleepMinutes = new QSpinBox(this);
        hours->setRange(-1, 24);
        hours->setSpecialValueText("未填");
        hours->setValue(-1);
        hours->setSuffix(" 小时");
        minutes->setRange(0, 59);
        minutes->setSuffix(" 分钟");
        layout->addWidget(hours);
        layout->addWidget(minutes);
        layout->addStretch();
        auto update = [=, this] {
            if (hours->value() == -1 && minutes->value()) hours->setValue(0);
            minutes->setMaximum(hours->value() == 24 ? 0 : 59);
            m_spin->setValue(hours->value() < 0 ? -1 : hours->value()*3600 + minutes->value()*60);
        };
        connect(hours, &QSpinBox::valueChanged, this, update);
        connect(minutes, &QSpinBox::valueChanged, this, update);
    } else {
        layout->addWidget(m_stopwatch, 1);
        layout->addWidget(m_spin);
    }
}

void DurationEditor::setSeconds(int seconds)
{
    m_touched = seconds >= 0;
    const QSignalBlocker blocker(m_spin);
    m_spin->setValue(qMax(-1, seconds));
    if (m_sleepHours) {
        const QSignalBlocker h(m_sleepHours), m(m_sleepMinutes);
        m_sleepHours->setValue(seconds < 0 ? -1 : seconds / 3600);
        m_sleepMinutes->setMaximum(m_sleepHours->value() == 24 ? 0 : 59);
        m_sleepMinutes->setValue(qMax(0, seconds) / 60 % 60);
    }
    if (m_stopwatch)
        m_stopwatch->setElapsedSeconds(qMax(0, seconds));
}

int DurationEditor::seconds() const
{
    return m_spin->value();
}

StopwatchControl *DurationEditor::stopwatch() const
{
    return m_stopwatch;
}

FieldAnswer DurationEditor::answer()
{
    FieldAnswer result;
    result.fieldCode = m_spec.fieldCode;

    if (!m_touched)
        return result;

    result.collected = true;
    result.state = AnswerState::Answered;
    result.value = m_spin->value();

    return result;
}

void DurationEditor::setAnswer(const FieldAnswer &answer)
{
    if (answer.collected && answer.state == AnswerState::Answered && answer.value.isDouble()) {
        setSeconds(static_cast<int>(answer.value.toDouble()));
        return;
    }

    clearAnswer();
}

void DurationEditor::clearAnswer()
{
    setSeconds(-1);
    if (m_stopwatch) {
        const QSignalBlocker silent(m_stopwatch);
        m_stopwatch->reset();
    }
}

void DurationEditor::setLocked(bool locked)
{
    IFieldEditor::setLocked(locked);
    if (m_stopwatch)
        m_stopwatch->setEnabled(!locked);
    m_spin->setEnabled(!locked);
}

TextsEditor::TextsEditor(const FieldSpec &spec, QWidget *parent)
    : IFieldEditor(spec, parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);

    auto *inputRow = new QHBoxLayout();
    inputRow->setContentsMargins(0, 0, 0, 0);
    inputRow->setSpacing(8);

    m_input = new QLineEdit(this);
    m_input->setPlaceholderText(QStringLiteral("输入一个词后按回车或点“添加”"));
    m_input->setMaxLength(60);

    auto *add = new QPushButton(QStringLiteral("添加"), this);
    add->setCursor(Qt::PointingHandCursor);
    auto *remove = new QPushButton(QStringLiteral("删除所选"), this);
    remove->setCursor(Qt::PointingHandCursor);
    auto *clear = new QPushButton(QStringLiteral("清空"), this);
    clear->setCursor(Qt::PointingHandCursor);

    m_count = new QLabel(QStringLiteral("0 个词"), this);
    m_count->setObjectName(QStringLiteral("muted"));

    inputRow->addWidget(m_input, 1);
    inputRow->addWidget(add);
    inputRow->addWidget(remove);
    inputRow->addWidget(clear);
    inputRow->addWidget(m_count);

    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("wordList"));
    m_list->setFixedHeight(92);
    m_list->setFlow(QListView::LeftToRight);
    m_list->setWrapping(true);
    m_list->setResizeMode(QListView::Adjust);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);

    layout->addLayout(inputRow);
    layout->addWidget(m_list);

    if (spec.allowEmpty) {
        m_emptyMark = new FormOption<QCheckBox>(QStringLiteral("已施测但未说出任何词"), this);
        m_emptyMark->setCursor(Qt::PointingHandCursor);
        connect(m_emptyMark, &QCheckBox::toggled, this, [this](bool checked) {
            if (checked) {
                const QSignalBlocker blocker(m_list);
                m_list->clear();
                refreshCount();
            }
            notifyEdited();
        });
        layout->addWidget(m_emptyMark);
    }

    connect(add, &QPushButton::clicked, this, [this]() { flushPending(); });
    connect(m_input, &QLineEdit::returnPressed, this, [this]() { flushPending(); });
    connect(remove, &QPushButton::clicked, this, [this]() {
        QListWidgetItem *item = m_list->currentItem();
        if (!item)
            return;
        delete m_list->takeItem(m_list->row(item));
        refreshCount();
        notifyEdited();
    });
    connect(clear, &QPushButton::clicked, this, [this]() { clearWords(); });
    connect(m_input, &QLineEdit::textChanged, this, [this](const QString &) { notifyEdited(); });
}

void TextsEditor::flushPending()
{
    const QString word = m_input->text().trimmed();
    if (word.isEmpty())
        return;

    addWord(word);
    m_input->clear();
}

void TextsEditor::addWord(const QString &word)
{
    const QString trimmed = word.trimmed();
    if (trimmed.isEmpty())
        return;

    if (m_emptyMark && m_emptyMark->isChecked()) {
        const QSignalBlocker blocker(m_emptyMark);
        m_emptyMark->setChecked(false);
    }

    auto *item = new QListWidgetItem(trimmed, m_list);
    item->setFlags(item->flags() | Qt::ItemIsSelectable);
    refreshCount();
    notifyEdited();
}

void TextsEditor::clearWords()
{
    m_list->clear();
    refreshCount();
    notifyEdited();
}

QStringList TextsEditor::words() const
{
    QStringList result;
    for (int row = 0; row < m_list->count(); ++row)
        result.append(m_list->item(row)->text());

    return result;
}

void TextsEditor::refreshCount()
{
    const int total = m_list->count();
    m_count->setText(QStringLiteral("%1 个词").arg(total));
}

FieldAnswer TextsEditor::answer()
{
    FieldAnswer result;
    result.fieldCode = m_spec.fieldCode;

    if (m_emptyMark && m_emptyMark->isChecked()) {
        result.collected = true;
        result.state = AnswerState::Answered;
        result.value = QJsonArray();
        return result;
    }

    const QStringList words = this->words();
    if (words.isEmpty())
        return result;

    QJsonArray array;
    for (const QString &word : words)
        array.append(word);

    result.collected = true;
    result.state = AnswerState::Answered;
    result.value = array;

    return result;
}

void TextsEditor::setAnswer(const FieldAnswer &answer)
{
    const QSignalBlocker blocker(m_list);
    m_list->clear();
    if (m_emptyMark) {
        const QSignalBlocker markBlocker(m_emptyMark);
        m_emptyMark->setChecked(false);
    }

    if (answer.collected && answer.state == AnswerState::Answered) {
        const QJsonArray array = answer.value.toArray();
        if (array.isEmpty() && m_emptyMark) {
            const QSignalBlocker markBlocker(m_emptyMark);
            m_emptyMark->setChecked(true);
        }
        for (const QJsonValue &value : array)
            new QListWidgetItem(value.toString(), m_list);
    }

    refreshCount();
}

void TextsEditor::clearAnswer()
{
    clearWords();
}

void TextsEditor::setLocked(bool locked)
{
    IFieldEditor::setLocked(locked);
}

IFieldEditor *createFieldEditor(const FieldSpec &spec, QWidget *parent)
{
    if (spec.valueType == QLatin1String("choice"))
        return new ChoiceEditor(spec, parent);
    if (spec.valueType == QLatin1String("choices"))
        return new ChoicesEditor(spec, parent);
    if (spec.valueType == QLatin1String("number"))
        return new NumberEditor(spec, parent);
    if (spec.valueType == QLatin1String("text"))
        return new TextEditor(spec, parent);
    if (spec.valueType == QLatin1String("texts"))
        return new TextsEditor(spec, parent);
    if (spec.valueType == QLatin1String("date"))
        return new DateEditor(spec, parent);
    if (spec.valueType == QLatin1String("time"))
        return new TimeEditor(spec, parent);
    if (spec.valueType == QLatin1String("duration"))
        return new DurationEditor(spec, parent);

    return new TextEditor(spec, parent);
}

FieldRow::FieldRow(const FieldSpec &spec, IFieldEditor *editor, QWidget *parent,
                   const QString &groupPrefix)
    : QFrame(parent)
    , m_spec(spec)
    , m_editor(editor)
{
    setObjectName(QStringLiteral("fieldRow"));

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(5);

    auto *top = new QHBoxLayout();
    top->setContentsMargins(0, 0, 0, 0);
    top->setSpacing(8);

    m_sequence = new QLabel(this);
    m_sequence->setObjectName(QStringLiteral("fieldSeq"));
    m_sequence->setAlignment(Qt::AlignCenter);
    m_sequence->setText(spec.sourceNo.isEmpty() ? QStringLiteral("—") : spec.sourceNo);

    QString question = spec.label;
    if (!groupPrefix.isEmpty() && question.startsWith(groupPrefix))
        question.remove(0, groupPrefix.size());
    // 基线表 H2（第 14–15 页）。说明只供评定者参考，不改变字典或计分。
    if (spec.scaleCode == "mmse") {
        const int n = spec.fieldCode.mid(6).toInt();
        m_sequence->setText(n > 0 ? QString::number(n) : QString());
        const QStringList prompts = {"现在是哪一年？", "现在是什么季节？", "现在是几月份？", "今天是几号？",
            "今天是星期几？", "我们现在在哪个城市？", "我们现在在哪个城区？",
            "我们现在在哪条街道？（单位附近的街道也算正确）", "我们现在在第几层楼？", "我们现在在什么地方？"};
        if (n >= 1 && n <= 10) question = prompts[n - 1];
        if (n >= 11 && n <= 13) question += "\n请受试者复述并记住三个词，按第一遍复述评分。";
        if (n >= 14 && n <= 18) question += "\n从 100 开始每次减 7。按上次回答继续计算，每一步单独评分。";
        if (n >= 19 && n <= 21) question += "\n请受试者回忆刚才的三个词，不提示词名。";
        if (n == 25) question += "「请闭上您的眼睛」\n念对并完成闭眼动作才给分。";
        if (n >= 26 && n <= 28) question = "执行指令 · 第 " + QString::number(n - 25) + " 步  " + question
            + "\n一次说完指令：用右手拿纸，双手对折，放在左腿上。";
        if (n == 29) question += "\n须独立写出有意义的完整句子，语法和标点不作要求。";
        if (n == 30) question += "\n核对十个角、两个五边形交叉及四边形交叠区，忽略线条不平滑。";
        if (spec.fieldCode == "total") question = "总分 · 完成全部 30 项有效评分后自动汇总";
    }
    auto *caption = new QLabel(question, this);
    if (!groupPrefix.isEmpty())
        caption->setAccessibleName(spec.label);
    caption->setObjectName(QStringLiteral("fieldCaption"));
    caption->setWordWrap(true);

    auto *typeBadge = new QLabel(spec.scaleCode == "mmse" ? QString("评分") : spec.typeBadge(), this);
    typeBadge->setObjectName(QStringLiteral("typeBadge"));
    typeBadge->setAlignment(Qt::AlignCenter);

    auto *heading = new QHBoxLayout;
    heading->setContentsMargins(0, 0, 0, 0);
    heading->setSpacing(10);
    // 一、两位题号共用固定列宽，较长的原表编号按内容撑开。
    if (m_sequence->text().isEmpty()) {
        m_sequence->hide();
    } else {
        m_sequence->setFixedHeight(26);
        if (m_sequence->text().size() <= 2)
            m_sequence->setFixedWidth(26);
        else
            m_sequence->setMinimumWidth(26);
        m_sequence->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        heading->addWidget(m_sequence, 0, Qt::AlignVCenter);
    }
    heading->addWidget(caption, 1);
    top->addLayout(heading, 1);
    top->addWidget(typeBadge, 0, Qt::AlignTop);

    if (spec.core) {
        auto *coreBadge = new QLabel(QStringLiteral("核心"), this);
        coreBadge->setObjectName(QStringLiteral("coreBadge"));
        coreBadge->setAlignment(Qt::AlignCenter);
        coreBadge->setToolTip(QStringLiteral("最低公共字段集合候选：每份答卷至少写入其中一项"));
        top->addWidget(coreBadge, 0, Qt::AlignTop);
    }

    m_state = new QComboBox(this);
    m_state->setObjectName(QStringLiteral("stateCombo"));
    m_state->addItem(QStringLiteral("状态：作答"), QStringLiteral("answered"));
    for (AnswerState state : explicitMissingStates())
        m_state->addItem(QStringLiteral("状态：%1").arg(answerStateLabel(state)), answerStateCode(state));
    m_state->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_state->setToolTip("如无法作答，请选择具体原因。");
    connect(m_state, &QComboBox::currentIndexChanged, this, [this](int) { onStateChanged(); });

    top->addWidget(m_state, 0, Qt::AlignTop);

    m_editor->setParent(this);
    layout->addLayout(top);
    layout->addWidget(m_editor);

    m_error = new QLabel(this);
    m_error->setObjectName(QStringLiteral("errorText"));
    m_error->setWordWrap(true);
    m_error->setVisible(false);
    m_error->setContentsMargins(46, 0, 0, 0);
    layout->addWidget(m_error);

    connect(m_editor, &IFieldEditor::answerEdited, this, [this]() {
        if (!m_errorText.isEmpty())
            clearError();
        syncStateFromEditor();
        emit answerEdited();
    });
}

const FieldSpec &FieldRow::spec() const
{
    return m_spec;
}

IFieldEditor *FieldRow::editor() const
{
    return m_editor;
}

QComboBox *FieldRow::stateCombo() const
{
    return m_state;
}

FieldAnswer FieldRow::answer()
{
    m_editor->flushPending();

    return snapshot();
}

FieldAnswer FieldRow::snapshot()
{
    if (m_state->currentIndex() > 0) {
        const auto choice = m_editor->answer();
        if (!choice.optionCode.isEmpty() && choice.state == explicitMissingStates().at(m_state->currentIndex()-1))
            return choice;
        FieldAnswer missing;
        missing.fieldCode = m_spec.fieldCode;
        missing.collected = true;
        missing.state = explicitMissingStates().at(m_state->currentIndex() - 1);
        return missing;
    }

    FieldAnswer result = m_editor->answer();
    result.fieldCode = m_spec.fieldCode;
    syncStateFromEditor();

    return result;
}

void FieldRow::setAnswer(const FieldAnswer &answer)
{
    if (answer.collected && answer.state != AnswerState::Answered && answer.optionCode.isEmpty()) {
        const int index = static_cast<int>(explicitMissingStates().indexOf(answer.state)) + 1;
        const QSignalBlocker blocker(m_state);
        m_state->setCurrentIndex(index);
        m_editor->clearAnswer();
        m_editor->setLocked(true);
        return;
    }

    {
        const QSignalBlocker blocker(m_state);
        m_state->setCurrentIndex(0);
    }
    m_editor->setLocked(false);
    m_editor->setAnswer(answer);
    clearError();
}

void FieldRow::clearAnswer()
{
    {
        const QSignalBlocker blocker(m_state);
        m_state->setCurrentIndex(0);
    }
    m_editor->setLocked(false);
    m_editor->clearAnswer();
    clearError();
}

void FieldRow::onStateChanged()
{
    const bool missing = m_state->currentIndex() > 0;
    if (m_stateFromOption) {
        m_stateFromOption = false;
        const QSignalBlocker blocker(m_editor);
        m_editor->clearAnswer();
    }
    m_editor->setLocked(missing);
    clearError();
    emit answerEdited();
}

void FieldRow::syncStateFromEditor()
{
    const FieldAnswer probe = m_editor->answer();

    if (probe.collected && probe.state != AnswerState::Answered && !probe.optionCode.isEmpty()) {
        const int index = static_cast<int>(explicitMissingStates().indexOf(probe.state)) + 1;
        if (index > 0) {
            const QSignalBlocker blocker(m_state);
            m_state->setCurrentIndex(index);
        }
        m_stateFromOption = true;
        return;
    }

    if (m_stateFromOption && probe.collected && probe.state == AnswerState::Answered) {
        const QSignalBlocker blocker(m_state);
        m_state->setCurrentIndex(0);
        m_stateFromOption = false;
    }
}

void FieldRow::setError(const QString &message)
{
    m_errorText = message;
    m_error->setText(message);
    m_error->setVisible(!message.isEmpty());

    const bool invalid = !message.isEmpty();
    QVector<QWidget *> targets = m_editor->findChildren<QWidget *>();
    targets.prepend(m_editor);
    for (QWidget *target : targets) {
        target->setProperty("invalid", invalid);
        target->style()->unpolish(target);
        target->style()->polish(target);
    }
}

void FieldRow::clearError()
{
    setError(QString());
}

bool FieldRow::hasError() const
{
    return !m_errorText.isEmpty();
}

QString FieldRow::errorMessage() const
{
    return m_errorText;
}
