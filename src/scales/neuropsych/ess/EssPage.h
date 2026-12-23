#ifndef ADS_ESSPAGE_H
#define ADS_ESSPAGE_H

#include "EssData.h"

#include <QWidget>

class QComboBox;
class QLabel;
class QPushButton;

namespace ads {

class ModuleContext;

/*!
 * ESS（SC16）录入页面 —— E 模块第一个神经心理量表页面。
 *
 * 覆盖范围：
 *  - 8 个题项的单选录入，0 分是有效答案，与“未填写”严格区分；
 *  - 未开始 → 草稿 → 已提交 的状态流转，已提交后全部控件只读；
 *  - 总分只累加有效答案，不适用/未查不计分。
 *
 * 边界：
 *  - 尚未接入 C 的数据访问层，保存与提交只改内存，页面明确标注演示模式；
 *  - 患者/随访上下文在第四阶段接入，当前使用固定演示 ID；
 *  - 后续量表沿用本页面的“数据 + 页面”结构，不在此处扩展其他量表。
 */
class EssPage : public QWidget
{
    Q_OBJECT

public:
    explicit EssPage(ModuleContext *context, QWidget *parent = nullptr);
    ~EssPage() override;

private:
    void buildUi();
    void loadDemoRecord();
    void applyRecordToUi();
    void refreshSummary();
    void updateBadge();
    void setEditingEnabled(bool enabled);
    void setStatus(const QString &text, bool isError = false);
    void onAnswerChanged(int index);
    void onSaveDraft();
    void onSubmit();
    void onReload();

    ModuleContext *m_context = nullptr;
    ess::Record m_record;      //!< 当前编辑中的记录
    ess::Record m_savedRecord; //!< 最近一次加载/保存的快照，用于“重新载入”
    bool m_loading = false;
    bool m_dirty = false;

    QComboBox *m_answers[ess::kItemCount] = {};
    QLabel *m_badge = nullptr;
    QLabel *m_scoreLabel = nullptr;
    QLabel *m_progressLabel = nullptr;
    QLabel *m_referenceLabel = nullptr;
    QLabel *m_statusLabel = nullptr;
    QPushButton *m_saveButton = nullptr;
    QPushButton *m_submitButton = nullptr;
    QPushButton *m_reloadButton = nullptr;
};

} // namespace ads

#endif // ADS_ESSPAGE_H
