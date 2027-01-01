#ifndef FIELDEDITORS_H
#define FIELDEDITORS_H

#include "AnswerValue.h"
#include "FieldSpec.h"

#include <QFrame>
#include <QString>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QDateEdit;
class QDoubleSpinBox;
class QGridLayout;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QRadioButton;
class QSpinBox;
class StopwatchControl;

class IFieldEditor : public QWidget
{
    Q_OBJECT

public:
    explicit IFieldEditor(const FieldSpec &spec, QWidget *parent = nullptr);

    const FieldSpec &spec() const;
    virtual FieldAnswer answer() = 0;
    virtual void setAnswer(const FieldAnswer &answer) = 0;
    virtual void clearAnswer() = 0;
    virtual void flushPending();
    virtual void setLocked(bool locked);
    bool isLocked() const;

signals:
    void answerEdited();

protected:
    void notifyEdited();
    FieldSpec m_spec;
    bool m_locked = false;
};

class ChoiceEditor : public IFieldEditor
{
    Q_OBJECT

public:
    explicit ChoiceEditor(const FieldSpec &spec, QWidget *parent = nullptr);

    FieldAnswer answer() override;
    void setAnswer(const FieldAnswer &answer) override;
    void clearAnswer() override;
    void setLocked(bool locked) override;

    QString selectedCode() const;
    void selectCode(const QString &code);

private:
    QString codeAt(int index) const;

    QVector<QRadioButton *> m_radios;
    QStringList m_radioCodes;
    QComboBox *m_combo = nullptr;
    QStringList m_comboCodes;
};

class ChoicesEditor : public IFieldEditor
{
    Q_OBJECT

public:
    explicit ChoicesEditor(const FieldSpec &spec, QWidget *parent = nullptr);

    FieldAnswer answer() override;
    void setAnswer(const FieldAnswer &answer) override;
    void clearAnswer() override;
    void setLocked(bool locked) override;

    QStringList selectedCodes() const;

private:
    void applyExclusive(const QString &code);

    QVector<QCheckBox *> m_boxes;
    QVector<QString> m_codes;
    QCheckBox *m_emptyMark = nullptr;
};

class NumberEditor : public IFieldEditor
{
    Q_OBJECT

public:
    explicit NumberEditor(const FieldSpec &spec, QWidget *parent = nullptr);

    FieldAnswer answer() override;
    void setAnswer(const FieldAnswer &answer) override;
    void clearAnswer() override;

    void setNumericValue(double value);
    double numericValue() const;

private:
    QDoubleSpinBox *m_spin = nullptr;
    double m_sentinel = 0.0;
};

class TextEditor : public IFieldEditor
{
    Q_OBJECT

public:
    explicit TextEditor(const FieldSpec &spec, QWidget *parent = nullptr);

    FieldAnswer answer() override;
    void setAnswer(const FieldAnswer &answer) override;
    void clearAnswer() override;

    void setTextValue(const QString &text);
    QString textValue() const;

private:
    QLineEdit *m_line = nullptr;
    QPlainTextEdit *m_area = nullptr;
};

class DateEditor : public IFieldEditor
{
    Q_OBJECT

public:
    explicit DateEditor(const FieldSpec &spec, QWidget *parent = nullptr);

    FieldAnswer answer() override;
    void setAnswer(const FieldAnswer &answer) override;
    void clearAnswer() override;

    void setDateText(const QString &text);
    QString dateText() const;

private:
    QDateEdit *m_edit = nullptr;
};

class TimeEditor : public IFieldEditor
{
    Q_OBJECT

public:
    explicit TimeEditor(const FieldSpec &spec, QWidget *parent = nullptr);

    FieldAnswer answer() override;
    void setAnswer(const FieldAnswer &answer) override;
    void clearAnswer() override;

    void setTimeText(const QString &text);
    QString timeText() const;

private:
    QLineEdit *m_line = nullptr;
};

class DurationEditor : public IFieldEditor
{
    Q_OBJECT

public:
    explicit DurationEditor(const FieldSpec &spec, QWidget *parent = nullptr);

    FieldAnswer answer() override;
    void setAnswer(const FieldAnswer &answer) override;
    void clearAnswer() override;
    void setLocked(bool locked) override;

    void setSeconds(int seconds);
    int seconds() const;
    StopwatchControl *stopwatch() const;

private:
    StopwatchControl *m_stopwatch = nullptr;
    QSpinBox *m_spin = nullptr;
    QSpinBox *m_sleepHours = nullptr;
    QSpinBox *m_sleepMinutes = nullptr;
    bool m_touched = false;
};

class TextsEditor : public IFieldEditor
{
    Q_OBJECT

public:
    explicit TextsEditor(const FieldSpec &spec, QWidget *parent = nullptr);

    FieldAnswer answer() override;
    void setAnswer(const FieldAnswer &answer) override;
    void clearAnswer() override;
    void setLocked(bool locked) override;
    void flushPending() override;

    QStringList words() const;
    void addWord(const QString &word);
    void clearWords();

private:
    void refreshCount();

    QLineEdit *m_input = nullptr;
    QListWidget *m_list = nullptr;
    QLabel *m_count = nullptr;
    QCheckBox *m_emptyMark = nullptr;
};

IFieldEditor *createFieldEditor(const FieldSpec &spec, QWidget *parent = nullptr);

class FieldRow : public QFrame
{
    Q_OBJECT

public:
    FieldRow(const FieldSpec &spec, IFieldEditor *editor, QWidget *parent = nullptr,
             const QString &groupPrefix = {});

    const FieldSpec &spec() const;
    IFieldEditor *editor() const;
    QComboBox *stateCombo() const;

    FieldAnswer answer();
    FieldAnswer snapshot();
    void setAnswer(const FieldAnswer &answer);
    void clearAnswer();

    void setError(const QString &message);
    void clearError();
    bool hasError() const;
    QString errorMessage() const;

signals:
    void answerEdited();
    void submitted();

private:
    void onStateChanged();
    void syncStateFromEditor();

    FieldSpec m_spec;
    IFieldEditor *m_editor = nullptr;
    QComboBox *m_state = nullptr;
    QLabel *m_error = nullptr;
    QLabel *m_sequence = nullptr;
    QString m_errorText;
    bool m_stateFromOption = false;
};

#endif
