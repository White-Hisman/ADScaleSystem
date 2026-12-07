#ifndef COMMONWIDGETS_H
#define COMMONWIDGETS_H

#include <QFrame>
#include <QLabel>
#include <QString>
#include <QWidget>

class QHBoxLayout;
class QPushButton;
class QVBoxLayout;

class SectionCard : public QFrame
{
    Q_OBJECT

public:
    explicit SectionCard(const QString &title, QWidget *parent = nullptr);

    QVBoxLayout *body() const;
    QLabel *titleLabel() const;

private:
    QLabel *m_title = nullptr;
    QVBoxLayout *m_body = nullptr;
};

class PageHeader : public QWidget
{
    Q_OBJECT

public:
    explicit PageHeader(const QString &title, const QString &subtitle, QWidget *parent = nullptr);

    void setTitle(const QString &text);
    void setSubtitle(const QString &text);
    QLabel *subtitleLabel() const;
    QPushButton *addAction(const QString &text, bool primary = false);

private:
    QLabel *m_title = nullptr;
    QLabel *m_subtitle = nullptr;
    QHBoxLayout *m_actions = nullptr;
};

class FormField : public QWidget
{
    Q_OBJECT

public:
    explicit FormField(const QString &label, QWidget *input, bool required = false,
                       QWidget *parent = nullptr);

    QWidget *input() const;
    void setError(const QString &message);
    void clearError();
    bool hasError() const;

private:
    QWidget *m_input = nullptr;
    QLabel *m_error = nullptr;
};

class StatusBadge : public QLabel
{
    Q_OBJECT

public:
    explicit StatusBadge(QWidget *parent = nullptr);

    void setStatus(const QString &status);

private:
    void applyState(const QString &state);
};

class Pager : public QWidget
{
    Q_OBJECT

public:
    explicit Pager(QWidget *parent = nullptr);

    void setTotal(int total, int pageSize);
    void setPage(int page);
    int page() const;
    int pageCount() const;

signals:
    void pageChanged(int page);

private:
    void refresh();

    QLabel *m_summary = nullptr;
    QLabel *m_indicator = nullptr;
    QPushButton *m_prev = nullptr;
    QPushButton *m_next = nullptr;
    int m_total = 0;
    int m_pageSize = 10;
    int m_page = 1;
};

#endif
