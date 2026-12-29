#ifndef SCALEFORMWIDGET_H
#define SCALEFORMWIDGET_H

#include "ScaleDefinition.h"

#include <QHash>
#include <QVariantMap>
#include <QWidget>

class QAbstractButton;
class QCheckBox;
class QComboBox;
class QDateEdit;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QScrollArea;
class QVBoxLayout;

namespace clinical {

/*!
 * 数据驱动的量表表单渲染器。
 *
 * 输入一份 ScaleDefinition，输出可填写的界面；题型、选项、条件显示、
 * 校验与计分全部由定义驱动，不针对某个量表写死。
 *
 * 对宿主只暴露：setAnswers / answers / validate / showIssues / totalScore，
 * 不引用主窗口、导航或数据库，因此既可嵌进 ClinicalModulePage，
 * 也可用独立的 ScaleFormDemo 单跑。
 */
class ScaleFormWidget : public QWidget
{
    Q_OBJECT

public:
    explicit ScaleFormWidget(ScaleDefinition definition, QWidget *parent = nullptr);

    const ScaleDefinition &definition() const { return m_definition; }

    //! 当前作答，只包含可见且已作答的条目；未填写不产生键。
    QVariantMap answers() const;
    void setAnswers(const QVariantMap &answers);
    void clearAnswers();
    void markSaved() { setDirty(false); }

    QList<ScaleValidationIssue> validate(bool forSubmit) const;

    //! 非阻断的一致性提示，宿主可显示为提醒但不据此拒绝提交。
    QList<ScaleValidationIssue> consistencyWarnings() const;

    //! 展示校验结果并定位到第一条；返回展示的条数。
    int showIssues(const QList<ScaleValidationIssue> &issues);
    void clearIssues();

    double totalScore() const;
    bool isComplete() const;
    int answeredCount() const;
    int visibleCount() const;

    bool isDirty() const { return m_dirty; }

    //! 宿主用于把焦点移到指定条目（校验定位、跳题）。
    QWidget *itemAnchor(const QString &itemCode) const;

signals:
    void answersChanged();
    void dirtyChanged(bool dirty);
    void totalScoreChanged(double score);

private:
    struct ItemUi
    {
        QWidget *container = nullptr;
        QWidget *control = nullptr;
        QComboBox *missing = nullptr;
        QLabel *error = nullptr;
        QList<QAbstractButton *> buttons; // 单选 / 多选
        QDoubleSpinBox *number = nullptr;
        QLineEdit *text = nullptr;
        QDateEdit *date = nullptr;
        double sentinel = 0.0;            // 数值题的“未填写”哨兵值
    };

    void buildUi();
    QWidget *buildItem(const ScaleItem &item, QWidget *parent);
    void connectItem(const ScaleItem &item, ItemUi &ui);

    void updateVisibility();
    QVariantMap rawAnswers() const; //!< 不过滤可见性，供条件判断使用
    void clearItem(const QString &itemCode);
    void applyAnswer(const ScaleItem &item, const QVariant &value);
    bool itemHasStoredAnswer(const QString &itemCode) const;

    void markEdited();
    void setDirty(bool dirty);
    void refreshSummary();

    ScaleDefinition m_definition;
    QHash<QString, ItemUi> m_items;
    QHash<QString, bool> m_visible;
    QScrollArea *m_scroll = nullptr;
    QLabel *m_summaryLabel = nullptr;
    bool m_loading = false;
    bool m_dirty = false;
};

} // namespace clinical

#endif // SCALEFORMWIDGET_H
