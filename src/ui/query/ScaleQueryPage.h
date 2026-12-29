#ifndef ADS_SCALEQUERYPAGE_H
#define ADS_SCALEQUERYPAGE_H

// 量表查询页（B，第六阶段）：按患者、量表编码、评估日期与状态检索统一结果库中的答卷，
// 选中一份答卷查看字段级明细。数据统一经 AssessmentQueryGateway 读取。

#include "AssessmentQueryGateway.h"

#include <QWidget>

#include <QVector>

class PageHeader;
class SectionCard;

class QComboBox;
class QLabel;
class QLineEdit;
class QTableWidget;

class ScaleQueryPage : public QWidget
{
    Q_OBJECT

public:
    explicit ScaleQueryPage(AssessmentQueryGateway *gateway, QWidget *parent = nullptr);

    void refresh();
    void runQuery();
    // 打开当前选中答卷对应的患者（双击或回车触发）。
    void openSelected();

    // 供自动化测试读取当前结果与明细行数。
    int resultRowCount() const;
    int detailRowCount() const;

signals:
    // 双击某份答卷：带上患者标识跳转到量表录入模块（与患者详情页同一跳转口径）。
    void openScaleRequested(const QString &patientUuid);

private:
    void buildUi();
    QWidget *buildStatCard(const QString &caption, QLabel **valueLabel);
    void reloadScaleCodes();
    void fillTable();
    void showDetail(int row);
    void clearDetail(const QString &message);

    AssessmentQueryGateway *m_gateway = nullptr;

    PageHeader *m_header = nullptr;
    QLineEdit *m_keyword = nullptr;
    QComboBox *m_scaleCode = nullptr;
    QComboBox *m_state = nullptr;
    QLineEdit *m_fromText = nullptr;
    QLineEdit *m_toText = nullptr;

    QLabel *m_totalValue = nullptr;
    QLabel *m_submittedValue = nullptr;
    QLabel *m_draftValue = nullptr;
    QLabel *m_patientValue = nullptr;
    QLabel *m_sourceLabel = nullptr;

    QTableWidget *m_table = nullptr;
    QLabel *m_empty = nullptr;

    QLabel *m_detailTitle = nullptr;
    QTableWidget *m_detailTable = nullptr;
    QLabel *m_detailHint = nullptr;

    QVector<ads::AssessmentSession> m_result;
    int m_selectedRow = -1;
};

#endif
