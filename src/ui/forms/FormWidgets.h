#ifndef FORMWIDGETS_H
#define FORMWIDGETS_H

#include <QElapsedTimer>
#include <QLabel>
#include <QString>
#include <QStringList>
#include <QTableWidget>
#include <QVector>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QProgressBar;
class QPushButton;
class QTimer;
class QVBoxLayout;

class StopwatchControl : public QWidget
{
    Q_OBJECT

public:
    explicit StopwatchControl(QWidget *parent = nullptr);

    int elapsedSeconds() const;
    bool isRunning() const;
    QString startedAt() const;
    QString endedAt() const;

    void start();
    void pause();
    void stop();
    void reset();
    void setElapsedSeconds(int seconds);

signals:
    void elapsedChanged(int seconds);
    void captured(int seconds);

private:
    void refresh();
    void syncButtons();

    QLabel *m_value = nullptr;
    QLabel *m_state = nullptr;
    QPushButton *m_start = nullptr;
    QPushButton *m_pause = nullptr;
    QPushButton *m_stop = nullptr;
    QPushButton *m_reset = nullptr;
    QTimer *m_timer = nullptr;
    QElapsedTimer m_clock;
    int m_accumulated = 0;
    bool m_running = false;
    QString m_startedAt;
    QString m_endedAt;
};

class ProgressControl : public QWidget
{
    Q_OBJECT

public:
    explicit ProgressControl(QWidget *parent = nullptr);

    void setCounts(int answered, int missing, int untouched, int total, int errors = 0);
    int percent() const;

private:
    QProgressBar *m_bar = nullptr;
    QLabel *m_percent = nullptr;
    QLabel *m_detail = nullptr;
    QLabel *m_state = nullptr;
    int m_percentValue = 0;
};

class PageNavigator : public QWidget
{
    Q_OBJECT

public:
    explicit PageNavigator(QWidget *parent = nullptr);

    void setPages(const QStringList &titles);
    void setCurrentPage(int index);
    void setPageState(int index, int filled, int total, bool hasError);
    int currentPage() const;
    int pageCount() const;

signals:
    void pageRequested(int index);

private:
    void updateTitles();
    QVBoxLayout *m_list = nullptr;
    QVector<QPushButton *> m_buttons;
    QStringList m_titles;
    QVector<int> m_filled;
    QVector<int> m_totals;
    QVector<bool> m_errors;
    int m_current = 0;
};

class ActionBar : public QWidget
{
    Q_OBJECT

public:
    explicit ActionBar(QWidget *parent = nullptr);

    QPushButton *previousButton() const;
    QPushButton *nextButton() const;
    QPushButton *saveButton() const;
    QPushButton *submitButton() const;
    QPushButton *clearButton() const;

signals:
    void previousRequested();
    void nextRequested();
    void saveRequested();
    void submitRequested();
    void clearRequested();

private:
    QPushButton *m_previous = nullptr;
    QPushButton *m_next = nullptr;
    QPushButton *m_save = nullptr;
    QPushButton *m_submit = nullptr;
    QPushButton *m_clear = nullptr;
};

struct MatrixCellSpec
{
    enum Kind
    {
        Empty,
        Check,
        Number
    };

    Kind kind = Empty;
    QString fieldCode;
    QString code;
    double minimum = 0.0;
    double maximum = 0.0;
    int decimals = 0;
};

struct MatrixGroupSpec
{
    QString title;
    int span = 1;
};

class MatrixTable : public QTableWidget
{
    Q_OBJECT

public:
    explicit MatrixTable(QWidget *parent = nullptr);

    void build(const QStringList &columnHeaders,
               const QVector<MatrixGroupSpec> &groups,
               const QStringList &rowHeaders,
               const QVector<QVector<MatrixCellSpec>> &cells);

    int dataRowCount() const;
    int dataColumnCount() const;

    bool isCellChecked(int row, int column) const;
    void setCellChecked(int row, int column, bool checked);
    double cellNumber(int row, int column) const;
    void setCellNumber(int row, int column, double value);
    MatrixCellSpec cellSpec(int row, int column) const;

    void setRowMarker(int row, const QString &text);

signals:
    void cellToggled(int row, int column, bool checked);

private:
    QVector<QVector<MatrixCellSpec>> m_cells;
    QVector<QVector<QCheckBox *>> m_boxes;
    QVector<QVector<QDoubleSpinBox *>> m_numbers;
    QStringList m_rowHeaders;
};

#endif
