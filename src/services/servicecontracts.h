#ifndef ADS_SERVICECONTRACTS_H
#define ADS_SERVICECONTRACTS_H

// 跨模块服务契约（接口说明的代码形式）。
// 约定：
//   1. 各负责人只依赖本头文件中的抽象接口，不直接 include 其他成员的实现头文件。
//   2. 服务由应用启动时通过 ModuleContext::registerService() 注册，按接口名取用。
//   3. 阶段三仅定义接口；真实实现由 B/C/D/E 在后续阶段提供。
//      框架内注册的是演示实现（Demo*），数据为虚构数据，且明确标注未完成。

#include "domain/domainmodels.h"

#include <QObject>
#include <QString>
#include <QtGlobal>
#include <QVector>

namespace ads {

// 通用操作结果，避免用异常跨模块传递错误。
struct ServiceResult
{
    bool ok = false;
    QString message;
    QString id; // 新建记录时返回全局 ID

    static ServiceResult success(const QString &id = QString(), const QString &message = QString())
    {
        ServiceResult r;
        r.ok = true;
        r.id = id;
        r.message = message;
        return r;
    }

    static ServiceResult failure(const QString &message)
    {
        ServiceResult r;
        r.ok = false;
        r.message = message;
        return r;
    }
};

// 医院数据服务（A 负责）。
class IHospitalService : public QObject
{
    Q_OBJECT
public:
    explicit IHospitalService(QObject *parent = nullptr) : QObject(parent) {}
    ~IHospitalService() override = default;

    virtual QVector<HospitalRecord> listHospitals() const = 0;
    virtual ServiceResult addHospital(const HospitalRecord &hospital) = 0;
    virtual ServiceResult updateHospital(const HospitalRecord &hospital) = 0;
    virtual ServiceResult removeHospital(const QString &id) = 0;
};

// 随访数据服务（A 负责，依赖 C 的数据访问实现持久化）。
class IVisitService : public QObject
{
    Q_OBJECT
public:
    explicit IVisitService(QObject *parent = nullptr) : QObject(parent) {}
    ~IVisitService() override = default;

    virtual QVector<VisitRecord> listVisits(const QString &patientUuid = QString()) const = 0;
    virtual ServiceResult addVisit(const VisitRecord &visit) = 0;
    virtual ServiceResult updateVisit(const VisitRecord &visit) = 0;
    virtual ServiceResult removeVisit(const QString &uuid) = 0;
};

// 患者数据服务契约（B 使用，C 提供数据库实现）。
// 说明：B 的患者管理界面只通过本接口读写患者数据（经 PatientServiceAdapter），
//       不直接依赖任何内存仓库；C 在 SqlPatientService 中实现四个方法后，
//       界面即与数据库通路贯通。
// 第六阶段裁定（A，CO-03 / CO-11 / CO-13）：查询分工为 listPatients() 返回全集、
// 页面侧过滤；SqlPatientService 覆盖四个方法并在 registerDemoServices() 之后注册，
// 自动替换演示服务。
class IPatientService : public QObject
{
    Q_OBJECT
public:
    explicit IPatientService(QObject *parent = nullptr) : QObject(parent) {}
    ~IPatientService() override = default;

    virtual QVector<PatientRecord> listPatients() const = 0;
    virtual ServiceResult addPatient(const PatientRecord &patient) = 0;

    // 编辑与删除：为保证接口扩展不破坏既有实现，这里给出返回失败的默认实现；
    // 真实实现（C）与演示实现必须覆盖，否则界面会收到明确的“未实现”错误提示。
    virtual ServiceResult updatePatient(const PatientRecord &patient)
    {
        Q_UNUSED(patient)
        return ServiceResult::failure(
            QStringLiteral("患者数据服务未实现 updatePatient()，暂时无法编辑患者"));
    }

    virtual ServiceResult removePatient(const QString &uuid)
    {
        Q_UNUSED(uuid)
        return ServiceResult::failure(
            QStringLiteral("患者数据服务未实现 removePatient()，暂时无法删除患者"));
    }
};

// =============================================================================
// 量表评估服务契约（A 定义接口，C 负责实现，第六阶段联调前闭环）
//
// 设计依据：《AD 量表统一结果数据库 v1.0.0》发布包与 A_Phase5_接口检查报告。
// 下列数据结构与 C 的 ScaleResponseRecord / ScaleResultRecord / ScaleSessionRecord
// 及 B 的 ScaleResultRow 字段语义一一对应，仅供跨模块依赖，不直接包含任一成员
// 的实现头文件；C 实现时按字段逐一映射，不得改动统一结果两表的结构。
//
// 统一口径：
//   1. 仅正式生效答卷写入 scale_response / scale_result；草稿只写本地扩展层；
//   2. hospital_id 用医院编码，response_id 用答卷标识，patient_id 用脱敏稳定标识；
//      A 裁定（CO-03）：AssessmentSession::patientId / AssessmentResponse::patientId
//      与 PatientRecord::uuid 直接等价，不作转换、不另设映射表；localCode 仅用于界面显示；
//   3. field_code 原样保留点号、方括号与大小写，每份答卷至少写入一个 core=1 字段；
//   4. 有效 0 分按 answered 处理；未采集不生成明细行；明确缺失写 SQL NULL 并标注
//      公共 answer_state；NA 以 option_code 表达；本地四态须转换为公共 13 态；
//   5. 首次生效 revision=1，更正须核对预期旧 revision 并严格递增，作废级联清理。
// =============================================================================

// 统一结果层 · 答卷主记录（对应 scale_response）。
struct AssessmentResponse
{
    QString hospitalId;     // 医院编码，1~96 字符，不得使用自增 ID
    QString responseId;     // 答卷标识，1~128 字符；重试与更正时保持稳定
    QString patientId;      // 院内稳定的脱敏患者标识，1~128 字符
    QString scaleCode;      // 公共字典 scale_code，原样写入（如 mocab、gds15）
    QString assessmentDate; // 实际评估日期 YYYY-MM-DD
    int     revision = 1;   // 首次为 1，每次已生效内容变更严格递增
};

// 统一结果层 · 字段明细（对应 scale_result / B 的 ScaleResultRow）。
struct AssessmentResultRow
{
    QString hospitalId;     // 与答卷主记录完全一致
    QString responseId;     // 与答卷主记录完全一致
    QString fieldCode;      // 字典完整字段路径，保留点号、方括号及大小写
    QString occurrenceKey = QStringLiteral("default"); // default 或 1、2…
    QString purpose;        // response/rating/derived/clinical/diagnosis/follow_up
    QString valueType;      // number/choice/choices/text/texts/date/time/duration
    QString valueJson;      // 已作答：合法 JSON 文本；明确缺失：留空（落库为 SQL NULL）
    QString answerState;    // 公共 13 态之一
    QString optionCode;     // 仅选中缺失选项时填写，其余留空（SQL NULL）
};

// 本地扩展层 · 会话记录（对应 t_scale_session）。
// 版本、录入者、评定者、计时、草稿与状态挂在本层，不进入统一结果两表。
struct AssessmentSession
{
    QString hospitalId;
    QString responseId;
    QString patientId;      // 与 PatientRecord::uuid 等价（CO-03 裁定）
    QString scaleCode;
    QString assessmentDate; // 评估日期 YYYY-MM-DD
    QString scaleVersion;   // 量表版本号
    QString submitterId;    // 录入者标识
    QString evaluatorId;    // 专业评定者标识
    QString state;          // draft / submitted / voided
    qint64  elapsedMs = 0;  // 整套作答计时（字典未覆盖，仅留本地）
    qint64  createdAtMs = 0;
    qint64  updatedAtMs = 0;
    QString notes;
    int     revision = 1;
};

// 量表服务操作状态（对应 C 的 ScaleStore::SubmitStatus）。
enum class AssessmentStatus
{
    Ok,               // 生效成功（首次生效 / 更正完成 / 相同内容幂等重试）
    Conflict,         // 持旧修订号试图覆盖新记录，或相同修订号内容不一致
    RevisionMismatch, // 预期修订号与当前记录不一致，写入中止
    NotFound,         // 答卷不存在（更正 / 作废时）
    Failed            // 数据库写入失败，详情见 err
};

// 量表评估服务接口：B/D/E 各模块以此统一保存、提交、更正、作废与查询答卷。
// A 裁定（CO-08 / CO-15）：本 10 个方法签名自第六阶段统一联调基线起定稿；
// listSessions 的过滤参数采用带默认值扩展，既有 listSessions() / listSessions(scaleCode)
// 调用保持源码兼容，同时由 C 在服务端一次性支持按患者、日期区间与状态过滤。
class IAssessmentService : public QObject
{
    Q_OBJECT
public:
    explicit IAssessmentService(QObject *parent = nullptr) : QObject(parent) {}
    ~IAssessmentService() override = default;

    // ---- 草稿（只写本地扩展层，不写统一结果表）----
    virtual bool saveDraft(const AssessmentSession &session,
                           const QVector<AssessmentResultRow> &results,
                           QString *err = nullptr) = 0;
    virtual AssessmentSession loadSession(const QString &hospitalId,
                                          const QString &responseId) const = 0;
    virtual QVector<AssessmentResultRow> loadDraftResults(const QString &hospitalId,
                                                          const QString &responseId) const = 0;
    virtual bool deleteDraft(const QString &hospitalId,
                             const QString &responseId,
                             QString *err = nullptr) = 0;

    // ---- 正式生效 ----
    // 首次提交或幂等重试：expectedRevision 首次传 1，重试传当前修订号。
    virtual AssessmentStatus submitResponse(const AssessmentSession &session,
                                            const QVector<AssessmentResultRow> &results,
                                            int expectedRevision,
                                            QString *err = nullptr) = 0;
    // 更正已生效答卷：核对预期旧 revision，确认影响 1 行后删旧明细重写，revision +1。
    virtual AssessmentStatus correctResponse(const AssessmentSession &session,
                                             const QVector<AssessmentResultRow> &results,
                                             int expectedRevision,
                                             QString *err = nullptr) = 0;
    // 作废已生效答卷：核对修订号后删主表，明细级联删除，本地会话置 voided。
    virtual AssessmentStatus voidResponse(const QString &hospitalId,
                                          const QString &responseId,
                                          int expectedRevision,
                                          QString *err = nullptr) = 0;

    // ---- 查询 ----
    virtual AssessmentResponse getResponse(const QString &hospitalId,
                                           const QString &responseId) const = 0;
    virtual QVector<AssessmentResultRow> listResults(const QString &hospitalId,
                                                     const QString &responseId) const = 0;
    virtual QVector<AssessmentSession> listSessions(const QString &scaleCode = QString(),
                                                    const QString &patientId = QString(),
                                                    const QString &dateFrom = QString(),
                                                    const QString &dateTo = QString(),
                                                    const QString &state = QString()) const = 0;
};

} // namespace ads

#endif // ADS_SERVICECONTRACTS_H
