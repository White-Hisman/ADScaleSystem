#include "AnswerValue.h"
#include "FieldEditors.h"
#include "FieldSpec.h"
#include "FormWidgets.h"
#include "PagedForm.h"
#include "ScaleFormWorkbench.h"

#include <QCheckBox>
#include <QComboBox>
#include <QJsonArray>
#include <QPlainTextEdit>
#include <QRadioButton>
#include <QSignalSpy>
#include <QTest>

class FormsUiTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void dictionaryDrivesPages();
    void choiceClickWritesAnswer();
    void submitBlocksMissingCore();
    void submitReportsRangeError();
    void missingStateLocksEditor();
    void choicesKeepExclusiveOption();
    void textsEditorKeepsOrder();
    void stopwatchCaptures();
    void matrixWritesArray();
    void progressPercent();

private:
    FieldDictionary m_dict;
};

void FormsUiTest::initTestCase()
{
    QString error;
    const bool loaded = m_dict.loadFromFile(QStringLiteral(":/dict/fields.csv"), &error);
    QVERIFY2(loaded, qPrintable(error));
    QCOMPARE(m_dict.scaleCount(), 26);
    QCOMPARE(m_dict.fieldCount(), 943);
}

void FormsUiTest::dictionaryDrivesPages()
{
    PagedFormView form;
    form.setScale(m_dict, QStringLiteral("gds15"), 5);

    QCOMPARE(form.pageCount(), 7);
    QCOMPARE(form.navigator()->pageCount(), 7);
    QCOMPARE(form.currentPage(), 0);
    QCOMPARE(form.sheet()->count(), 31);

    form.nextPage();
    QCOMPARE(form.currentPage(), 1);
    form.goToPage(6);
    QCOMPARE(form.currentPage(), 6);
}

void FormsUiTest::choiceClickWritesAnswer()
{
    PagedFormView form;
    form.setScale(m_dict, QStringLiteral("gds15"), 5);
    form.resize(1200, 780);
    form.show();

    FieldRow *row = form.rowOf(QStringLiteral("q1"));
    QVERIFY(row);
    auto *editor = dynamic_cast<ChoiceEditor *>(row->editor());
    QVERIFY(editor);

    const QList<QRadioButton *> radios = editor->findChildren<QRadioButton *>();
    QCOMPARE(radios.size(), 2);
    QTest::mouseClick(radios.first(), Qt::LeftButton);

    const FieldAnswer answer = row->answer();
    QVERIFY(answer.collected);
    QCOMPARE(answer.value.toString(), QStringLiteral("1"));
    QCOMPARE(form.sheet()->answeredCount(), 1);
    QVERIFY(form.sheet()->hasCoreAnswer());
}

void FormsUiTest::submitBlocksMissingCore()
{
    PagedFormView form;
    form.setScale(m_dict, QStringLiteral("mocab"), 8);

    QSignalSpy spy(&form, &PagedFormView::submitted);
    const bool ok = form.submit();

    QVERIFY(!ok);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(form.errorCount(), 0);
    QVERIFY(!form.sheet()->hasCoreAnswer());
}

void FormsUiTest::submitReportsRangeError()
{
    PagedFormView form;
    form.setScale(m_dict, QStringLiteral("gds15"), 5);
    form.resize(1200, 780);
    form.show();

    auto *q1 = dynamic_cast<ChoiceEditor *>(form.rowOf(QStringLiteral("q1"))->editor());
    QVERIFY(q1);
    q1->selectCode(QStringLiteral("1"));
    form.syncFromRows();

    FieldRow *scoreRow = form.rowOf(QStringLiteral("q1_score"));
    QVERIFY(scoreRow);
    auto *score = dynamic_cast<NumberEditor *>(scoreRow->editor());
    QVERIFY(score);
    score->setNumericValue(5.0);

    const bool ok = form.submit();
    QVERIFY(!ok);
    QCOMPARE(form.errorCount(), 1);
    QCOMPARE(form.errorFields(), QStringList({QStringLiteral("q1_score")}));
    QCOMPARE(form.currentPage(), 3);

    score->setNumericValue(1.0);
    QVERIFY(form.submit());
    QCOMPARE(form.errorCount(), 0);
    QVERIFY(form.sheet()->answeredCount() >= 2);
}

void FormsUiTest::missingStateLocksEditor()
{
    PagedFormView form;
    form.setScale(m_dict, QStringLiteral("gds15"), 5);
    form.resize(1200, 780);
    form.show();

    FieldRow *row = form.rowOf(QStringLiteral("q2"));
    QVERIFY(row);

    const int refusedIndex = static_cast<int>(explicitMissingStates().indexOf(AnswerState::Refused)) + 1;
    row->stateCombo()->setCurrentIndex(refusedIndex);

    QVERIFY(row->editor()->isLocked());
    const FieldAnswer answer = row->answer();
    QVERIFY(answer.collected);
    QVERIFY(answer.state == AnswerState::Refused);
    QVERIFY(answer.value.isNull());
    QCOMPARE(answerStateCode(answer.state), QStringLiteral("refused"));

    row->stateCombo()->setCurrentIndex(0);
    QVERIFY(!row->editor()->isLocked());
    QVERIFY(!row->answer().collected);
}

void FormsUiTest::choicesKeepExclusiveOption()
{
    const FieldSpec *spec = m_dict.field(QStringLiteral("baseline_profile"), QStringLiteral("a9_2"));
    QVERIFY(spec);

    ChoicesEditor editor(*spec);
    const QList<QCheckBox *> boxes = editor.findChildren<QCheckBox *>();
    QCOMPARE(boxes.size(), spec->options.size());

    QTest::mouseClick(boxes.at(0), Qt::LeftButton);
    QCOMPARE(editor.selectedCodes(), QStringList({QStringLiteral("1")}));

    QTest::mouseClick(boxes.at(5), Qt::LeftButton);
    QCOMPARE(editor.selectedCodes(), QStringList({QStringLiteral("6")}));

    QTest::mouseClick(boxes.at(1), Qt::LeftButton);
    QCOMPARE(editor.selectedCodes(), QStringList({QStringLiteral("2")}));
    QVERIFY(!boxes.at(5)->isChecked());
}

void FormsUiTest::textsEditorKeepsOrder()
{
    const FieldSpec *spec = m_dict.field(QStringLiteral("mocab"), QStringLiteral("fruits[fruit_1].words"));
    QVERIFY(spec);

    TextsEditor editor(*spec);
    editor.addWord(QStringLiteral("苹果"));
    editor.addWord(QStringLiteral("香蕉"));
    editor.addWord(QStringLiteral("苹果"));

    const FieldAnswer answer = editor.answer();
    QVERIFY(answer.collected);
    const QJsonArray array = answer.value.toArray();
    QCOMPARE(array.size(), 3);
    QCOMPARE(array.at(0).toString(), QStringLiteral("苹果"));
    QCOMPARE(array.at(1).toString(), QStringLiteral("香蕉"));
    QCOMPARE(array.at(2).toString(), QStringLiteral("苹果"));
    QVERIFY(validateAnswer(*spec, answer).ok);

    editor.clearWords();
    QVERIFY(!editor.answer().collected);
}

void FormsUiTest::stopwatchCaptures()
{
    StopwatchControl watch;
    watch.start();
    QVERIFY(watch.isRunning());
    QTest::qWait(1100);
    watch.stop();

    QVERIFY(!watch.isRunning());
    QVERIFY(watch.elapsedSeconds() >= 1);
    QVERIFY(!watch.startedAt().isEmpty());
    QVERIFY(!watch.endedAt().isEmpty());

    watch.reset();
    QCOMPARE(watch.elapsedSeconds(), 0);
}

void FormsUiTest::matrixWritesArray()
{
    FormsWorkbenchWindow window;
    QVERIFY(window.loadDictionaryFromResource());
    window.resize(1440, 900);
    window.show();
    window.showPage(2);

    MatrixTable *matrix = window.matrixTable();
    QVERIFY(matrix);
    QCOMPARE(matrix->dataRowCount(), 12);
    QCOMPARE(matrix->dataColumnCount(), 8);

    matrix->setCellChecked(0, 0, true);
    matrix->setCellChecked(1, 0, true);
    matrix->setCellChecked(0, 1, true);

    const QString preview = window.resultPreview()->toPlainText();
    QVERIFY(preview.contains(QStringLiteral("learning[n1].hits")));
    QVERIFY(preview.contains(QStringLiteral("[\"01\",\"02\"]")));
    QVERIFY(preview.contains(QStringLiteral("learning[n2].hits")));
}

void FormsUiTest::progressPercent()
{
    ProgressControl control;
    control.setCounts(10, 2, 3, 15, 0);
    QCOMPARE(control.percent(), 80);

    control.setCounts(10, 2, 3, 15, 4);
    QCOMPARE(control.percent(), 80);

    control.setCounts(0, 0, 0, 0, 0);
    QCOMPARE(control.percent(), 0);
}

QTEST_MAIN(FormsUiTest)

#include "forms_ui_test.moc"
