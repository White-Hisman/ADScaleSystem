#ifndef SCALEFORMWORKBENCH_H
#define SCALEFORMWORKBENCH_H

#include "AnswerValue.h"
#include "FieldSpec.h"

#include <QVector>
#include <QWidget>

class FieldRow;
class MatrixTable;
class PagedFormView;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class QVBoxLayout;

class FormsWorkbenchWindow : public QWidget
{
    Q_OBJECT

public:
    explicit FormsWorkbenchWindow(QWidget *parent = nullptr);

    bool loadDictionaryFromResource();
    bool loadDictionary(const QString &path);

    void showPage(int index);
    int currentPage() const;
    void setTypePageScroll(int percent);

    PagedFormView *formView() const;
    MatrixTable *matrixTable() const;
    QVector<FieldRow *> typeRows() const;
    QPlainTextEdit *resultPreview() const;

    void fillGdsSample();
    void fillGdsScores();
    void fillTypeSample();
    void fillMatrixSample();
    void refreshPreview();

    QString dictionarySummary() const;

private:
    QWidget *buildFormPage();
    QWidget *buildTypePage();
    QWidget *buildMatrixPage();
    void buildMatrix();
    void populateTypeRows();
    void onMatrixToggled(int row, int column, bool checked);

    FieldDictionary m_dict;
    PagedFormView *m_form = nullptr;
    QStackedWidget *m_stack = nullptr;
    QScrollArea *m_typeArea = nullptr;
    QWidget *m_typeContainer = nullptr;
    QVBoxLayout *m_typeLayout = nullptr;
    QVector<QPushButton *> m_tabs;
    QVector<FieldRow *> m_typeRows;
    MatrixTable *m_matrix = nullptr;
    ScaleAnswerSheet m_matrixSheet;
    QPlainTextEdit *m_preview = nullptr;
    QLabel *m_matrixSummary = nullptr;
    QLabel *m_dictLabel = nullptr;
};

#endif
