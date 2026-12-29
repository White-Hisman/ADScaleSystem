#ifndef ADS_SCALESTATPAGE_H
#define ADS_SCALESTATPAGE_H

// 量表统计页（B，第六阶段）：按公共 scale_code 汇总答卷数、状态分布、覆盖患者与
// 日期区间，数据与量表查询页同源（AssessmentQueryGateway）。

#include "AssessmentQueryGateway.h"

#include <QWidget>

class PageHeader;

class QComboBox;
class QLabel;
class QTableWidget;

class ScaleStatPage : public QWidget
{
    Q_OBJECT

public:
    explicit ScaleStatPage(AssessmentQueryGateway *gateway, QWidget *parent = nullptr);

    void refresh();

    int tableRowCount() const;

    // 供测试核对：按量表编码取答卷数，未找到返回 -1。
    int countFor(const QString &scaleCode) const;

signals:
    void openScaleRequested(const QString &patientUuid);

private:
    void buildUi();
    QWidget *buildStatCard(const QString &caption, QLabel **valueLabel);
    void fillTable();

    AssessmentQueryGateway *m_gateway = nullptr;

    QLabel *m_totalValue = nullptr;
    QLabel *m_submittedValue = nullptr;
    QLabel *m_draftValue = nullptr;
    QLabel *m_patientValue = nullptr;
    QLabel *m_sourceLabel = nullptr;
    QComboBox *m_scope = nullptr;

    QTableWidget *m_table = nullptr;
    QLabel *m_empty = nullptr;
};

#endif
