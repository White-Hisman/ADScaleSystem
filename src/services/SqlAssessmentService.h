#ifndef ADS_SQLASSESSMENTSERVICE_H
#define ADS_SQLASSESSMENTSERVICE_H

#include "data/ScaleStore.h"
#include "services/servicecontracts.h"

namespace ads {

// =============================================================================
// 量表评估服务 · SQLite 实现（C，第六阶段 C-03 整改）。
//
// 设计原则：
//   1. 只做"契约结构体 ↔ ScaleStore 记录结构体"的字段映射，不重复实现写入规则；
//      草稿不写统一表、正式生效同事务、revision 严格递增、更正核对旧修订号后
//      删旧明细重写、作废级联清理等规则全部由 ScaleStore 保证，行为不变；
//   2. 不修改发布包 sqlite.sql 里的 scale_response / scale_result 表定义；
//   3. 失败通过 bool + err 回传中文原因，不抛异常。
//
// 与 A 契约的对应关系：
//   AssessmentSession    ↔ ScaleSessionRecord
//   AssessmentResultRow  ↔ ScaleResultRecord
//   AssessmentStatus     ↔ ScaleStore::SubmitStatus（逐值一一对应）
//   patientId 直接取 PatientRecord::uuid（A 裁定 CO-03），不使用自增整数。
// =============================================================================
class SqlAssessmentService : public IAssessmentService
{
    Q_OBJECT

public:
    explicit SqlAssessmentService(QObject *parent = nullptr);
    ~SqlAssessmentService() override = default;

    bool saveDraft(const AssessmentSession &session,
                   const QVector<AssessmentResultRow> &results,
                   QString *err = nullptr) override;

    AssessmentSession loadSession(const QString &hospitalId,
                                  const QString &responseId) const override;

    QVector<AssessmentResultRow> loadDraftResults(const QString &hospitalId,
                                                 const QString &responseId) const override;

    bool deleteDraft(const QString &hospitalId,
                     const QString &responseId,
                     QString *err = nullptr) override;

    AssessmentStatus submitResponse(const AssessmentSession &session,
                                    const QVector<AssessmentResultRow> &results,
                                    int expectedRevision,
                                    QString *err = nullptr) override;

    AssessmentStatus correctResponse(const AssessmentSession &session,
                                     const QVector<AssessmentResultRow> &results,
                                     int expectedRevision,
                                     QString *err = nullptr) override;

    AssessmentStatus voidResponse(const QString &hospitalId,
                                  const QString &responseId,
                                  int expectedRevision,
                                  QString *err = nullptr) override;

    AssessmentResponse getResponse(const QString &hospitalId,
                                   const QString &responseId) const override;

    QVector<AssessmentResultRow> listResults(const QString &hospitalId,
                                             const QString &responseId) const override;

    QVector<AssessmentSession> listSessions(const QString &scaleCode = QString(),
                                            const QString &patientId = QString(),
                                            const QString &dateFrom = QString(),
                                            const QString &dateTo = QString(),
                                            const QString &state = QString()) const override;

private:
    // 提交前统一校验：主键完整、患者标识为脱敏 UUID、明细非空。
    // 返回 false 时 err 里是可直接展示给界面的原因。
    static bool validateForSubmit(const AssessmentSession &session,
                                  const QVector<AssessmentResultRow> &results,
                                  QString *err);

    static ScaleSessionRecord toStoreSession(const AssessmentSession &session);
    static AssessmentSession toContractSession(const ScaleSessionRecord &session);
    static ScaleResultRecord toStoreRow(const AssessmentResultRow &row);
    static AssessmentResultRow toContractRow(const ScaleResultRecord &row);
    static AssessmentStatus toStatus(ScaleStore::SubmitStatus status);
};

} // namespace ads

#endif // ADS_SQLASSESSMENTSERVICE_H
