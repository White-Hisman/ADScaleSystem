#ifndef PAGEDFORM_H
#define PAGEDFORM_H

#include "AnswerValue.h"
#include "FieldSpec.h"

#include <QFrame>
#include <QString>
#include <QStringList>
#include <QVector>

class ActionBar;
class FieldRow;
class PageNavigator;
class ProgressControl;
class QLabel;
class QStackedWidget;
class StopwatchControl;

class PagedFormView : public QFrame
{
    Q_OBJECT

public:
    explicit PagedFormView(QWidget *parent = nullptr);

    void setScale(const FieldDictionary &dict, const QString &scaleCode, int fieldsPerPage = 5, bool responsesOnly = false);
    QString scaleCode() const;
    QString scaleTitle() const;
    ScaleAnswerSheet *sheet();
    const ScaleAnswerSheet *sheet() const;

    int pageCount() const;
    int currentPage() const;
    void goToPage(int index);
    void nextPage();
    void previousPage();

    bool submit();
    void clearCurrentPage();
    void refreshFromSheet();
    void syncFromRows();
    void refreshProgress();

    int errorCount() const;
    QStringList errorFields() const;

    FieldRow *rowOf(const QString &fieldCode) const;
    ActionBar *actionBar() const;
    PageNavigator *navigator() const;
    ProgressControl *progress() const;
    StopwatchControl *stopwatch() const;
    QLabel *statusLabel() const;

signals:
    void submitted(bool ok, int errors);
    void pageChanged(int index);
    void progressUpdated();
    void answersEdited();

private:
    void buildPages();
    void buildRail(QWidget *rail);
    void applyConditions();
    void writeAnswer(FieldRow *row);
    void updatePageStates();
    void showBanner(const QString &text, bool ok = false);

    ScaleAnswerSheet m_sheet;
    QVector<FieldSpec> m_fields;
    QVector<FieldRow *> m_rows;
    QVector<int> m_pageOfField;
    QVector<QWidget *> m_pages;
    QVector<QLabel *> m_emptyHints;
    QString m_scaleCode;
    QString m_scaleTitle;
    int m_fieldsPerPage = 5;
    int m_currentPage = 0;
    int m_errors = 0;

    QLabel *m_banner = nullptr;
    QLabel *m_statusLabel = nullptr;
    QStackedWidget *m_stack = nullptr;
    PageNavigator *m_navigator = nullptr;
    ProgressControl *m_progress = nullptr;
    StopwatchControl *m_stopwatch = nullptr;
    ActionBar *m_actions = nullptr;
    QWidget *m_rail = nullptr;
};

#endif
