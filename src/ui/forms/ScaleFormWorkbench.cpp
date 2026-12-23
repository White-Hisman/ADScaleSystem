#include "ScaleFormWorkbench.h"

#include "FieldEditors.h"
#include "FormWidgets.h"
#include "PagedForm.h"
#include "ui/theme/Theme.h"
#include "ui/widgets/CommonWidgets.h"

#include <QComboBox>
#include <QDate>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace {

const QString kAvltScale = QStringLiteral("avlt");
const QString kGdsScale = QStringLiteral("gds15");
const QString kMocabScale = QStringLiteral("mocab");

FieldSpec specOrFallback(const FieldDictionary &dict, const QString &scale, const QString &fieldCode)
{
    const FieldSpec *spec = dict.field(scale, fieldCode);
    if (spec)
        return *spec;

    FieldSpec fallback;
    fallback.scaleCode = scale;
    fallback.fieldCode = fieldCode;
    fallback.label = fieldCode;
    fallback.valueType = QStringLiteral("text");
    fallback.purpose = QStringLiteral("response");

    return fallback;
}

bool hitColumnTitle(const QString &fieldCode, QString *group, QString *title)
{
    const QString tag = fieldCode.section(QLatin1Char('['), 1).section(QLatin1Char(']'), 0, 0);

    if (fieldCode.startsWith(QStringLiteral("learning["))) {
        *group = QStringLiteral("学习阶段");
        *title = QStringLiteral("第 %1 轮").arg(tag.mid(1));
        return true;
    }

    if (fieldCode.startsWith(QStringLiteral("delayed["))) {
        *group = QStringLiteral("延迟回忆");
        *title = QStringLiteral("第 %1 轮").arg(tag.mid(1));
        return true;
    }

    if (fieldCode.startsWith(QStringLiteral("cues["))) {
        *group = QStringLiteral("线索回忆");
        const QString name = tag.section(QLatin1Char('_'), 1);
        if (name == QLatin1String("flowers"))
            *title = QStringLiteral("花");
        else if (name == QLatin1String("occupations"))
            *title = QStringLiteral("职业");
        else if (name == QLatin1String("clothes"))
            *title = QStringLiteral("衣着");
        else
            *title = name;
        return true;
    }

    *group = QStringLiteral("其它");
    *title = fieldCode;
    return false;
}

QString mappingText(){
    return QStringLiteral(
        "<b>value_type → 控件</b><br>"
        "choice：选项 ≤4 且文案短用单选按钮，否则用下拉框；缺失选项（如 ecog.q1 的 NA）"
        "自动写入 answer_state 与 option_code。<br>"
        "choices：复选组，按字典顺序去重写入数组；exclusive 选项只能单选；"
        "allow_empty=1 时提供“明确为空（[]）”。<br>"
        "number：数值框，范围取自 minimum/maximum，小数位取自 decimals，未填显示“未填”。<br>"
        "text：单行或多行文本框，去除首尾空白，空串视为未采集。<br>"
        "texts：词语原答控件，按录入顺序保留重复词。<br>"
        "date：日期控件，输出 YYYY-MM-DD。<br>"
        "time：HH:mm:ss 输入框，24 小时制。<br>"
        "duration：计时控件 + 秒数框，统一写整数秒。");
}

}

FormsWorkbenchWindow::FormsWorkbenchWindow(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("contentArea"));

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    auto *header = new PageHeader(QStringLiteral("通用表单控件与字段类型适配"),
                                  QStringLiteral("字段字典驱动 · 分页表单 · 计时与进度 · 复杂表格"), this);
    m_dictLabel = header->subtitleLabel();
    layout->addWidget(header);

    auto *tabs = new QHBoxLayout();
    tabs->setContentsMargins(0, 0, 0, 0);
    tabs->setSpacing(6);

    const QStringList titles{QStringLiteral("分页表单 · GDS-15"),
                             QStringLiteral("字段类型适配 · MoCA-B / ECOG"),
                             QStringLiteral("复杂表格 · AVLT 矩阵")};
    for (int index = 0; index < titles.size(); ++index) {
        auto *button = new QPushButton(titles.at(index), this);
        button->setObjectName(QStringLiteral("segButton"));
        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        button->setChecked(index == 0);
        connect(button, &QPushButton::clicked, this, [this, index]() { showPage(index); });
        tabs->addWidget(button);
        m_tabs.append(button);
    }
    tabs->addStretch(1);
    layout->addLayout(tabs);

    m_stack = new QStackedWidget(this);
    layout->addWidget(m_stack, 1);

    m_stack->addWidget(buildFormPage());
    m_stack->addWidget(buildTypePage());
    m_stack->addWidget(buildMatrixPage());
}

bool FormsWorkbenchWindow::loadDictionaryFromResource()
{
    return loadDictionary(QStringLiteral(":/dict/fields.csv"));
}

bool FormsWorkbenchWindow::loadDictionary(const QString &path)
{
    if (!m_dict.loadFromFile(path))
        return false;

    m_form->setScale(m_dict, kGdsScale, 5);
    populateTypeRows();
    buildMatrix();

    if (m_dictLabel) {
        m_dictLabel->setText(QStringLiteral("字典 %1 份表单 · %2 个字段 · 按 value_type 自动适配控件")
                                 .arg(m_dict.scaleCount())
                                 .arg(m_dict.fieldCount()));
    }

    return true;
}

QString FormsWorkbenchWindow::dictionarySummary() const
{
    return QStringLiteral("%1 份表单 / %2 个字段").arg(m_dict.scaleCount()).arg(m_dict.fieldCount());
}

QWidget *FormsWorkbenchWindow::buildFormPage()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_form = new PagedFormView(page);
    layout->addWidget(m_form);

    connect(m_form, &PagedFormView::submitted, this, [this](bool ok, int errors) {
        Q_UNUSED(errors);
        if (ok)
            m_form->statusLabel()->setText(QStringLiteral("校验通过，可写入统一结果表"));
    });

    return page;
}

QWidget *FormsWorkbenchWindow::buildTypePage()
{
    auto *page = new QWidget(this);
    auto *layout = new QHBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(14);

    auto *area = new QScrollArea(page);
    area->setWidgetResizable(true);
    area->setFrameShape(QFrame::NoFrame);
    m_typeArea = area;

    auto *content = new QWidget(area);
    auto *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 6, 0);
    contentLayout->setSpacing(12);

    auto *card = new SectionCard(QStringLiteral("八种 value_type 的控件实例"), content);

    m_typeContainer = new QWidget(card);
    m_typeLayout = new QVBoxLayout(m_typeContainer);
    m_typeLayout->setContentsMargins(0, 0, 0, 0);
    m_typeLayout->setSpacing(10);
    card->body()->addWidget(m_typeContainer);

    contentLayout->addWidget(card);
    contentLayout->addStretch(1);
    area->setWidget(content);
    layout->addWidget(area, 1);

    auto *rail = new QWidget(page);
    rail->setFixedWidth(320);
    auto *railLayout = new QVBoxLayout(rail);
    railLayout->setContentsMargins(0, 0, 0, 0);
    railLayout->setSpacing(12);

    auto *mappingCard = new SectionCard(QStringLiteral("适配规则"), rail);
    auto *mapping = new QLabel(mappingText(), mappingCard);
    mapping->setObjectName(QStringLiteral("muted"));
    mapping->setWordWrap(true);
    mapping->setTextFormat(Qt::RichText);
    mappingCard->body()->addWidget(mapping);
    railLayout->addWidget(mappingCard);
    railLayout->addStretch(1);

    layout->addWidget(rail);

    return page;
}

QWidget *FormsWorkbenchWindow::buildMatrixPage()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);

    auto *card = new SectionCard(QStringLiteral("AVLT 学习与线索回忆 · 12 词 × 8 栏矩阵"), page);

    auto *hint = new QLabel(QStringLiteral("每格对应一个 choices 字段的选项码，“—”表示该栏不含该词。"
                                           "勾选后按字典顺序生成数组，写入 learning[nX].hits 或 cues[nX].hits。"),
                            card);
    hint->setObjectName(QStringLiteral("muted"));
    hint->setWordWrap(true);
    card->body()->addWidget(hint);

    m_matrix = new MatrixTable(card);
    m_matrix->setMinimumHeight(470);
    connect(m_matrix, &MatrixTable::cellToggled, this, &FormsWorkbenchWindow::onMatrixToggled);
    card->body()->addWidget(m_matrix);

    m_matrixSummary = new QLabel(card);
    m_matrixSummary->setObjectName(QStringLiteral("muted"));
    card->body()->addWidget(m_matrixSummary);

    layout->addWidget(card, 1);

    auto *previewCard = new SectionCard(QStringLiteral("生成的 scale_result 明细"), page);
    m_preview = new QPlainTextEdit(previewCard);
    m_preview->setReadOnly(true);
    m_preview->setFixedHeight(132);
    m_preview->setObjectName(QStringLiteral("sqlPreview"));
    previewCard->body()->addWidget(m_preview);
    layout->addWidget(previewCard);

    return page;
}

void FormsWorkbenchWindow::populateTypeRows()
{
    if (!m_typeLayout)
        return;

    for (FieldRow *row : m_typeRows) {
        m_typeLayout->removeWidget(row);
        delete row;
    }
    m_typeRows.clear();

    struct Entry
    {
        const char *scale;
        const char *field;
    };

    const Entry entries[] = {
        {"mocab", "timing.started_at"},
        {"mocab", "timing.elapsed"},
        {"mocab", "executive_score"},
        {"mocab", "immediate[immediate_1].words"},
        {"mocab", "fruits[fruit_1].words"},
        {"mocab", "payment_errors"},
        {"baseline_profile", "start_date"},
        {"ecog", "q1"},
        {"mocab", "recall.free"},
    };

    for (const Entry &entry : entries) {
        const FieldSpec spec = specOrFallback(m_dict, QString::fromLatin1(entry.scale),
                                              QString::fromLatin1(entry.field));
        auto *row = new FieldRow(spec, createFieldEditor(spec, m_typeContainer), m_typeContainer);
        m_typeLayout->addWidget(row);
        m_typeRows.append(row);
    }
}

void FormsWorkbenchWindow::buildMatrix()
{
    if (!m_matrix)
        return;

    QVector<FieldSpec> hitFields;
    for (const FieldSpec &spec : m_dict.fieldsOf(kAvltScale)) {
        if (spec.fieldCode.endsWith(QStringLiteral(".hits")))
            hitFields.append(spec);
    }

    m_matrixSheet.setFields(hitFields);

    if (hitFields.isEmpty()) {
        m_matrix->build(QStringList(), QVector<MatrixGroupSpec>(), QStringList(),
                        QVector<QVector<MatrixCellSpec>>());
        return;
    }

    const FieldSpec *base = nullptr;
    for (const FieldSpec &spec : hitFields) {
        if (spec.fieldCode == QStringLiteral("learning[n1].hits"))
            base = &spec;
    }
    if (!base)
        base = &hitFields.first();

    QStringList columnHeaders;
    QVector<MatrixGroupSpec> groups;
    QStringList groupNames;
    QVector<int> groupSpans;

    for (const FieldSpec &spec : hitFields) {
        QString group;
        QString title;
        hitColumnTitle(spec.fieldCode, &group, &title);
        columnHeaders.append(title);

        if (groupNames.isEmpty() || groupNames.last() != group) {
            groupNames.append(group);
            groupSpans.append(1);
        } else {
            groupSpans.last() += 1;
        }
    }

    for (int index = 0; index < groupNames.size(); ++index)
        groups.append({groupNames.at(index), groupSpans.at(index)});

    QStringList rowHeaders;
    for (const FieldOption &option : base->options)
        rowHeaders.append(QStringLiteral("%1  %2").arg(option.code, option.meaning));

    QVector<QVector<MatrixCellSpec>> cells;
    for (int row = 0; row < rowHeaders.size(); ++row) {
        QVector<MatrixCellSpec> rowCells;
        const QString code = base->options.at(row).code;
        for (const FieldSpec &spec : hitFields) {
            MatrixCellSpec cell;
            cell.fieldCode = spec.fieldCode;
            cell.code = code;
            cell.kind = spec.option(code) ? MatrixCellSpec::Check : MatrixCellSpec::Empty;
            rowCells.append(cell);
        }
        cells.append(rowCells);
    }

    m_matrix->build(columnHeaders, groups, rowHeaders, cells);
    refreshPreview();
}

void FormsWorkbenchWindow::onMatrixToggled(int row, int column, bool checked)
{
    const MatrixCellSpec cell = m_matrix->cellSpec(row, column);
    const int index = m_matrixSheet.indexOf(cell.fieldCode);
    if (index < 0)
        return;

    const FieldSpec &spec = m_matrixSheet.specAt(index);
    QStringList codes;
    for (const FieldOption &option : spec.options) {
        for (int dataRow = 0; dataRow < m_matrix->dataRowCount(); ++dataRow) {
            if (!m_matrix->isCellChecked(dataRow, column))
                continue;
            const MatrixCellSpec current = m_matrix->cellSpec(dataRow, column);
            if (current.code == option.code) {
                codes.append(option.code);
                break;
            }
        }
    }

    FieldAnswer answer;
    answer.fieldCode = spec.fieldCode;
    if (codes.isEmpty()) {
        m_matrixSheet.clearAnswerAt(index);
    } else {
        QJsonArray array;
        for (const QString &code : codes)
            array.append(code);
        answer.collected = true;
        answer.state = AnswerState::Answered;
        answer.value = array;
        m_matrixSheet.setAnswerAt(index, answer);
    }

    refreshPreview();
}

void FormsWorkbenchWindow::refreshPreview()
{
    ScaleResponseRow response;
    response.hospitalId = QStringLiteral("QDU-H001");
    response.responseId = QStringLiteral("R-2026-0012");
    response.patientId = QStringLiteral("AD2026-0001");
    response.scaleCode = kAvltScale;
    response.assessmentDate = QStringLiteral("2026-12-01");
    response.revision = 1;

    const QVector<ScaleResultRow> rows = m_matrixSheet.resultRows(response);

    QStringList lines;
    lines.append(QStringLiteral("field_code                          occurrence  purpose/type     value                  answer_state  option_code"));
    for (const ScaleResultRow &row : rows) {
        lines.append(QStringLiteral("%1  %2  %3/%4  %5  %6  %7")
                         .arg(row.fieldCode, -34)
                         .arg(row.occurrenceKey, -10)
                         .arg(row.purpose, -9)
                         .arg(row.valueType, -12)
                         .arg(row.valueIsNull() ? QStringLiteral("NULL") : row.valueJson, -22)
                         .arg(row.answerState, -12)
                         .arg(row.optionCode));
    }

    if (rows.isEmpty())
        lines.append(QStringLiteral("（尚未勾选任何格子，未采集的字段不写明细行）"));
    else
        lines.append(QStringLiteral("共 %1 条明细，主键 (hospital_id, response_id, field_code, occurrence_key)").arg(rows.size()));

    m_preview->setPlainText(lines.join(QLatin1Char('\n')));

    if (m_matrixSummary) {
        int checked = 0;
        for (int row = 0; row < m_matrix->dataRowCount(); ++row) {
            for (int column = 0; column < m_matrix->dataColumnCount(); ++column) {
                if (m_matrix->isCellChecked(row, column))
                    ++checked;
            }
        }
        m_matrixSummary->setText(QStringLiteral("已勾选 %1 格 · 覆盖 %2 个字段 · 明细 %3 条")
                                     .arg(checked)
                                     .arg(m_matrixSheet.answeredCount())
                                     .arg(rows.size()));
    }
}

void FormsWorkbenchWindow::showPage(int index)
{
    if (index < 0 || index >= m_stack->count())
        return;

    m_stack->setCurrentIndex(index);
    for (int position = 0; position < m_tabs.size(); ++position)
        m_tabs.at(position)->setChecked(position == index);
}

int FormsWorkbenchWindow::currentPage() const
{
    return m_stack->currentIndex();
}

void FormsWorkbenchWindow::setTypePageScroll(int percent)
{
    if (!m_typeArea)
        return;

    QScrollBar *bar = m_typeArea->verticalScrollBar();
    const int range = bar->maximum() - bar->minimum();
    const int target = bar->minimum() + qBound(0, range, range * qBound(0, percent, 100) / 100);
    bar->setValue(target);
}

PagedFormView *FormsWorkbenchWindow::formView() const
{
    return m_form;
}

MatrixTable *FormsWorkbenchWindow::matrixTable() const
{
    return m_matrix;
}

QVector<FieldRow *> FormsWorkbenchWindow::typeRows() const
{
    return m_typeRows;
}

QPlainTextEdit *FormsWorkbenchWindow::resultPreview() const
{
    return m_preview;
}

void FormsWorkbenchWindow::fillGdsSample()
{
    if (!m_form)
        return;

    for (int index = 0; index < 15; ++index) {
        FieldRow *row = m_form->rowOf(QStringLiteral("q%1").arg(index + 1));
        if (!row)
            continue;
        if (index == 3) {
            row->stateCombo()->setCurrentIndex(1);
            continue;
        }
        auto *editor = dynamic_cast<ChoiceEditor *>(row->editor());
        if (editor)
            editor->selectCode(index % 2 == 0 ? QStringLiteral("0") : QStringLiteral("1"));
    }

    m_form->syncFromRows();
}

void FormsWorkbenchWindow::fillTypeSample()
{
    for (FieldRow *row : m_typeRows) {
        const QString code = row->spec().fieldCode;
        if (code == QLatin1String("timing.started_at")) {
            if (auto *editor = dynamic_cast<TimeEditor *>(row->editor()))
                editor->setTimeText(QStringLiteral("09:30:12"));
        } else if (code == QLatin1String("timing.elapsed")) {
            if (auto *editor = dynamic_cast<DurationEditor *>(row->editor()))
                editor->setSeconds(94);
        } else if (code == QLatin1String("executive_score")) {
            if (auto *editor = dynamic_cast<NumberEditor *>(row->editor()))
                editor->setNumericValue(1.0);
        } else if (code == QLatin1String("immediate[immediate_1].words")) {
            if (auto *editor = dynamic_cast<ChoicesEditor *>(row->editor())) {
                FieldAnswer answer;
                answer.collected = true;
                answer.state = AnswerState::Answered;
                QJsonArray array;
                array.append(QStringLiteral("1"));
                array.append(QStringLiteral("3"));
                array.append(QStringLiteral("4"));
                answer.value = array;
                editor->setAnswer(answer);
            }
        } else if (code == QLatin1String("fruits[fruit_1].words")) {
            if (auto *editor = dynamic_cast<TextsEditor *>(row->editor())) {
                editor->addWord(QStringLiteral("苹果"));
                editor->addWord(QStringLiteral("香蕉"));
                editor->addWord(QStringLiteral("苹果"));
            }
        } else if (code == QLatin1String("payment_errors")) {
            if (auto *editor = dynamic_cast<TextEditor *>(row->editor()))
                editor->setTextValue(QStringLiteral("第二次找零错误"));
        } else if (code == QLatin1String("start_date")) {
            if (auto *editor = dynamic_cast<DateEditor *>(row->editor()))
                editor->setDateText(QStringLiteral("2026-12-01"));
        } else if (code == QLatin1String("q1") && row->spec().scaleCode == QLatin1String("ecog")) {
            if (auto *editor = dynamic_cast<ChoiceEditor *>(row->editor()))
                editor->selectCode(QStringLiteral("NA"));
        } else if (code == QLatin1String("recall.free")) {
            row->stateCombo()->setCurrentIndex(5);
        }
    }
}

void FormsWorkbenchWindow::fillGdsScores()
{
    if (!m_form)
        return;

    int total = 0;
    for (int index = 0; index < 15; ++index) {
        if (index == 3)
            continue;

        const int score = index % 2 == 0 ? 0 : 1;
        total += score;

        FieldRow *row = m_form->rowOf(QStringLiteral("q%1_score").arg(index + 1));
        if (!row)
            continue;
        if (auto *editor = dynamic_cast<NumberEditor *>(row->editor()))
            editor->setNumericValue(score);
    }

    if (FieldRow *row = m_form->rowOf(QStringLiteral("total"))) {
        if (auto *editor = dynamic_cast<NumberEditor *>(row->editor()))
            editor->setNumericValue(total);
    }

    m_form->syncFromRows();
}

void FormsWorkbenchWindow::fillMatrixSample()
{
    for (int row = 0; row < m_matrix->dataRowCount(); ++row) {
        for (int column = 0; column < 3; ++column) {
            if ((row + column) % 3 == 0)
                m_matrix->setCellChecked(row, column, true);
        }
    }

    for (int column = 5; column < 8; ++column) {
        for (int row = 0; row < m_matrix->dataRowCount(); ++row) {
            if (row % 3 != 1)
                continue;
            if (m_matrix->cellSpec(row, column).kind != MatrixCellSpec::Check)
                continue;
            m_matrix->setCellChecked(row, column, true);
        }
    }

    refreshPreview();
}
