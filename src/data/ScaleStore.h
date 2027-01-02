#include <functional>
#ifndef ADS_SCALESTORE_H
#define ADS_SCALESTORE_H

#include "data/scale_records.h"

#include <QSqlDatabase>
#include <QString>
#include <QVector>

namespace ads {

// =============================================================================
// 量表结果写入层（第四、五阶段，C 负责）。
//
// 职责：
//   1. 统一结果表安装：scale_response / scale_result（发布包 v1.0.0 原样建表，
//      只执行一次，不并入启动初始化脚本）；
//   2. 草稿保存与加载：未生效答案只写本地扩展层，不碰统一结果表；
//   3. 正式生效：同一事务内写主表 + 全部明细；revision 递增、冲突检测、
//      更正删旧明细重写、作废级联删除；
//   4. 查询：答卷主记录、明细、本地会话列表。
//
// 约束：
//   - 所有 SQL 只出现在本类实现里，界面/模块只依赖这里的结构体与枚举；
//   - 失败通过 err 回传中文原因，不抛异常；
//   - 跨模块只依赖本头文件，不直接 include 其他成员的实现头文件。
// =============================================================================
class ScaleStore
{
public:
    // 写入结果。
    enum class SubmitStatus
    {
        Ok,               // 生效成功（首次生效 / 更正完成 / 相同内容重试成功）
        Conflict,         // 持旧修订号试图覆盖新记录；或相同修订号内容不一致
        RevisionMismatch, // 预期修订号与当前记录不一致，写入中止
        NotFound,         // 答卷不存在（更正 / 作废时）
        Failed            // 数据库写入失败，详情见 err
    };

    // 安装统一结果表。表已存在时直接返回成功（一次性安装的幂等保护）。
    bool installUnifiedSchema(QString *err = nullptr);

    // ---- 草稿（本地扩展层，不写统一表）--------------------------------------

    // 保存草稿：upsert 会话记录，并用本次答案整体替换旧草稿明细。
    // 可选的同事务写入，用于任务身份、计数和审计。失败时整笔回滚。
    using BeforeCommit = std::function<bool()>;
    bool saveDraft(const ScaleSessionRecord &session,
                   const QVector<ScaleResultRecord> &results,
                   QString *err = nullptr, const BeforeCommit &beforeCommit = {});

    // 读取本地会话记录；不存在返回空结构。
    ScaleSessionRecord loadSession(const QString &hospitalId,
                                   const QString &responseId) const;

    // 读取某份答卷的草稿明细；不存在返回空列表。
    QVector<ScaleResultRecord> loadDraftResults(const QString &hospitalId,
                                                 const QString &responseId) const;

    // 删除草稿（会话记录与草稿明细一并删除）。统一表不受影响。
    bool deleteDraft(const QString &hospitalId, const QString &responseId,
                     QString *err = nullptr);

    // ---- 正式生效 ----

    /**
     * @brief 首次提交 / 幂等重试一份答卷
     * @param session         会话元信息（患者、量表、填写者、计时等）
     * @param results         本次完整有效明细
     * @param expectedRevision 调用方持有的修订号；首次传 1，重试传当前修订号
     * @param err             失败原因
     *
     * 规则：
     *  - 库中无记录：插入主表（revision=1）+ 明细，会话置 submitted；
     *  - 库中有记录且修订号一致、内容相同：返回 Ok（幂等重试）；
     *  - 库中有记录但持旧修订号，或修订号一致但内容不同：返回 Conflict，
     *    内容修改请走 correctResponse 更正接口。
     */
    SubmitStatus submitResponse(const ScaleSessionRecord &session,
                                const QVector<ScaleResultRecord> &results,
                                int expectedRevision,
                                QString *err = nullptr, const BeforeCommit &beforeCommit = {});

    /**
     * @brief 更正一份已生效答卷（revision 递增、删旧明细重写）
     * @param expectedRevision 更正前的当前修订号；不一致返回 RevisionMismatch
     *
     * 按完整主键 + 预期旧 revision 更新主表；确认影响一行后删除该答卷全部旧
     * 明细，再写入新修订完整明细；更新零行立即中止并回滚。
     */
    SubmitStatus correctResponse(const ScaleSessionRecord &session,
                                 const QVector<ScaleResultRecord> &results,
                                 int expectedRevision,
                                 QString *err = nullptr);

    /**
     * @brief 作废一份已生效答卷
     * @param expectedRevision 预期修订号；不一致返回 RevisionMismatch
     *
     * 核对修订号后删除主表，外键级联清理明细；本地会话状态置 voided。
     */
    SubmitStatus voidResponse(const QString &hospitalId, const QString &responseId,
                              int expectedRevision, QString *err = nullptr);

    // ---- 查询 ----

    // 读取统一结果层主记录；不存在返回空结构。
    ScaleResponseRecord getResponse(const QString &hospitalId,
                                    const QString &responseId) const;

    // 读取统一结果层明细；不存在返回空列表。
    QVector<ScaleResultRecord> listResults(const QString &hospitalId,
                                           const QString &responseId) const;

    // 本地会话列表。
    // 五个过滤参数均为可选（带默认值，保持既有 listSessions() / listSessions(scaleCode)
    // 调用源码兼容）：量表编码、脱敏患者标识、评估日期起止（含端点，YYYY-MM-DD）、
    // 会话状态（draft / submitted / voided）。第六阶段由 IAssessmentService 一次性暴露。
    QVector<ScaleSessionRecord> listSessions(const QString &scaleCode = QString(),
                                             const QString &patientId = QString(),
                                             const QString &dateFrom = QString(),
                                             const QString &dateTo = QString(),
                                             const QString &state = QString()) const;

private:
    // 整批写入统一结果明细；会话主键以 session 为准回填到每条明细。
    bool insertResultRows(QSqlDatabase &db, const QString &hospitalId, const QString &responseId,
                          const QVector<ScaleResultRecord> &results, QString *err);

    // upsert 本地会话记录并置为 submitted。
    bool upsertSessionSubmitted(QSqlDatabase &db, const ScaleSessionRecord &session,
                                int revision, QString *err);

    // 正式生效后清理本地草稿明细。
    void clearDraft(QSqlDatabase &db, const QString &hospitalId, const QString &responseId);
};

} // namespace ads

#endif // ADS_SCALESTORE_H
