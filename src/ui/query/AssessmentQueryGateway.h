#ifndef ADS_ASSESSMENTQUERYGATEWAY_H
#define ADS_ASSESSMENTQUERYGATEWAY_H

// 量表结果查询入口（B，第六阶段）。
//
// 设计依据：
//   1. A 裁定 CO-08 / CO-15：查询走 IAssessmentService，listSessions 的过滤参数
//      自统一基线起定稿（量表编码 / 患者 / 日期区间 / 状态），服务端实现后由
//      C 的 SqlAssessmentService 提供；
//   2. C 的正式实现尚未交付，D 在 ClinicalRecordStore 中已采用「服务未注册时
//      回落到 C 的 ScaleStore（同一 SQLite 连接）」的口径，本层沿用同一做法，
//      保证查询统计页面在联调前就能对真实统一结果库工作；
//   3. 界面只依赖本层，不直接拼 SQL，也不再判断服务是否注册。

#include "services/servicecontracts.h"

#include <QString>
#include <QStringList>
#include <QVector>

namespace ads {
class IAssessmentService;
}

// 查询条件：空字符串表示不过滤。
struct AssessmentQueryFilter
{
    QString scaleCode; // 公共字典 scale_code
    QString patientId; // 患者 UUID（与 PatientRecord::uuid / AssessmentSession::patientId 等价）
    QString state;     // draft / submitted / voided
    QString dateFrom;  // yyyy-MM-dd
    QString dateTo;    // yyyy-MM-dd
    QString keyword;   // 模糊匹配患者标识、答卷标识、医院编码
};

class AssessmentQueryGateway
{
public:
    explicit AssessmentQueryGateway(ads::IAssessmentService *service = nullptr);

    void setService(ads::IAssessmentService *service);
    ads::IAssessmentService *service() const;

    // 服务已注册，或本地统一结果库已打开，二者任一即可查询。
    bool isAvailable() const;
    bool usingService() const;
    // 数据来源说明，直接显示在页面上，避免把演示数据当成正式数据。
    QString sourceLabel() const;

    // 按条件取答卷（本地会话层，含状态、修订号、计时与备注）。
    // 结果按评估日期倒序、同日期按答卷标识升序，保证界面顺序稳定。
    QVector<ads::AssessmentSession> sessions(const AssessmentQueryFilter &filter,
                                             QString *error = nullptr) const;

    // 取某份答卷的明细：草稿读本地草稿明细，已生效/已作废读统一结果表。
    QVector<ads::AssessmentResultRow> rows(const ads::AssessmentSession &session,
                                           QString *error = nullptr) const;

    // 库中出现过的量表编码（去重、升序），用于筛选下拉框。
    QStringList scaleCodes(QString *error = nullptr) const;

private:
    ads::IAssessmentService *m_service = nullptr;
};

#endif
