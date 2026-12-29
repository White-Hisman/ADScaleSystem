#ifndef ROLEDB_H
#define ROLEDB_H

#include "services/servicecontracts.h"
#include "domain/domainmodels.h"

#include <QDate>
#include <QHash>
#include <QPair>
#include <QString>
#include <QStringList>
#include <QVector>

// 角色界面的数据接入层：把登录、患者填表端与医生工作站接到 C 的真实数据层
// （DbConnection / Dao / ScaleStore / SqlPatientService / SqlAssessmentService），
// 并在其上叠加 A 的迁移补丁（账号、审计、待填任务、答案提供者）。
//
// 重要：本类不修改 C 的任何源文件，也不改 schema.sql / scale_schema.sql；
// 补丁表只通过 src/auth/sql 下的编号迁移脚本新增。
class RoleDb
{
public:
    struct DictOption {
        QString code;
        QString label;
        QString missing;   // 缺失语义（如 na），非空表示这是"未作答"类选项
    };
    struct DictField {
        QString scaleCode;
        QString fieldCode;
        QString label;
        QString purpose;
        QString valueType;
        int core = 0;
        QVector<DictOption> options;
    };

    struct User {
        QString hospitalCode;
        QString hospitalName;
        QString account;
        QString displayName;
        QString role;         // admin / doctor
        bool active = true;
        QString createdAt;
    };

    struct HospitalRow {
        QString code;
        QString name;
        QString address;
        QString contactPerson;
        QString contactPhone;
        int doctorCount = 0;
        int patientCount = 0;
    };

    // 待填任务：医生为「患者 + 随访 + 量表」分配的一条记录。
    // code 只是任务编号，登录不再使用它（患者凭身份证号进入）。
    struct FillCode {
        QString code;
        QString hospitalCode;
        QString patientUuid;
        QString patientName;
        QString patientInfo;
        QString visitUuid;
        QString visitLabel;
        QString scaleCode;
        QString scaleTitle;
        QString respondentHint;   // self / family / clinician
        QString status;           // active / revoked
        QString sessionState;     // 无会话 / draft / submitted
        QString createdBy;
        QString createdAt;
        QString expiresAt;
    };

    // 患者凭身份证号登录后拿到的身份信息。
    struct PatientInfo {
        QString uuid;
        QString name;
        QString idCard;
        QString gender;
        QString birthDate;
        int age = -1;
        QString localCode;
        QString phone;
        QString address;
        QString hospitalCode;
        QString hospitalName;
        QString lastVisit;
        QString status;
    };

    struct VisitRow {
        QString uuid;
        QString patientUuid;
        QString patientName;
        int seq = 1;
        QString type;        // 基线 / 随访
        QString date;
        QString researcher;
        QString status;
    };

    struct AuditRow {
        QString at;
        QString actor;
        QString action;
        QString target;
        QString detail;
        QString rowHash;
    };

    // 答卷明细里的一道题。
    struct AnswerItem {
        QString fieldCode;
        QString label;
        QString answerText;   // 已翻译成中文的选项文本
        QString answerState;  // answered / na / 未作答
    };

    // 一份答卷的完整内容（医生"查看答卷"用）。
    struct ResponseDetail {
        FillCode task;
        QString responseId;
        QString state;          // draft / submitted
        QString assessmentDate;
        int revision = 1;
        QString respondentType; // patient / informant / clinician
        QString respondentText; // 患者本人 / 家属知情者 / 医生评定
        QString respondentRelation;
        QString operatorType;
        QString operatorId;
        QString recordedAt;
        QVector<AnswerItem> items;
        int answered = 0;
        int total = 0;
    };

    // 初始化：按版本执行迁移、装载量表字典，并在没有任何账号时创建引导管理员。
    // 数据库连接若尚未打开会按 dbPath 打开；已打开则直接复用。
    bool initialize(const QString &dbPath, QString *err);

    QString databasePath() const { return m_dbPath; }
    QStringList appliedMigrations() const { return m_appliedMigrations; }

    // 首次启动时创建的引导账号（仅当次进程内有效，用于在登录页提示）。
    QString bootstrapAccount() const { return m_bootstrapAccount; }
    QString bootstrapPassword() const { return m_bootstrapPassword; }
    QString bootstrapHospital() const { return m_bootstrapHospital; }

    // ---- 医院 / 账号 / 审计 ----
    QVector<QPair<QString, QString>> hospitals() const;   // 编码, 名称
    QVector<HospitalRow> hospitalRows() const;
    bool authenticate(const QString &hospitalCode, const QString &account,
                      const QString &password, User *out, QString *err) const;
    QVector<User> users() const;
    QVector<AuditRow> auditRows(int limit = 50) const;

    // 管理端：医院与医生账号的增删改（只操作 A 的迁移表与 C 的 t_hospital）
    bool updateHospital(const QString &code, const QString &name, const QString &address,
                        const QString &contactPerson, const QString &contactPhone,
                        QString *err) const;
    bool deleteHospital(const QString &code, QString *err) const;
    bool createUser(const QString &hospitalCode, const QString &account,
                    const QString &displayName, const QString &password,
                    const QString &role, QString *err) const;
    bool updateUser(const QString &hospitalCode, const QString &account,
                    const QString &displayName, const QString &role, QString *err) const;
    bool setUserPassword(const QString &hospitalCode, const QString &account,
                         const QString &password, QString *err) const;
    bool setUserActive(const QString &hospitalCode, const QString &account,
                       bool active, QString *err) const;
    bool deleteUser(const QString &hospitalCode, const QString &account, QString *err) const;
    void writeAudit(const QString &actorType, const QString &actorId, const QString &hospitalCode,
                    const QString &action, const QString &targetType, const QString &targetId,
                    const QString &detail) const;

    // ---- 患者凭身份证号进入 ----
    // 校验身份证格式（18 位 + 校验码），再按 id_card 查本地患者。
    static bool isValidIdCard(const QString &idCard, QString *err = nullptr);
    bool verifyIdCard(const QString &idCard, PatientInfo *out, QString *err) const;
    PatientInfo patientInfo(const QString &patientUuid) const;

    // ---- 待填任务 ----
    QVector<FillCode> fillCodes() const;
    QVector<FillCode> tasksForPatient(const QString &patientUuid) const;
    bool createFillCode(const QString &hospitalCode, const QString &patientUuid,
                        const QString &visitUuid, const QString &scaleCode,
                        const QString &respondentHint, const QString &createdBy,
                        QString *codeOut, QString *err) const;
    bool revokeFillCode(const QString &code, QString *err) const;

    // ---- 量表字典 ----
    QString scaleTitle(const QString &scaleCode) const;
    QStringList scaleCodes() const { return m_scaleOrder; }
    QVector<DictField> scaleFields(const QString &scaleCode) const;

    // ---- 患者与随访（走 C 的真实服务）----
    QVector<ads::PatientRecord> patients() const;
    QVector<VisitRow> visits() const;
    QString latestVisitUuid(const QString &patientUuid) const;
    bool addPatient(const ads::PatientRecord &record, QString *err) const;
    bool addVisit(const QString &patientUuid, const QDate &date, int visitType,
                  const QString &researcher, QString *err) const;
    bool addHospital(const QString &code, const QString &name, const QString &address,
                     QString *err) const;

    // ---- 答卷读写 ----
    // 读取某份答卷已保存的答案：fieldCode → 选项编码。
    QHash<QString, QString> draftAnswers(const FillCode &fc) const;
    // 读取答卷明细（含答案提供者），医生"查看答卷"用。
    bool responseDetail(const FillCode &fc, ResponseDetail *out, QString *err) const;

    // 保存草稿（只写本地扩展层）与正式提交（写统一结果表）。
    bool saveDraft(const FillCode &fc, const QString &respondentType, const QString &operatorId,
                   const QHash<QString, QString> &answers, QString *err) const;
    bool submit(const FillCode &fc, const QString &respondentType, const QString &operatorId,
                const QHash<QString, QString> &answers, QString *err) const;

    // ---- 备份 ----
    bool backupDatabase(const QString &targetPath, QString *err) const;

    // ---- 统计 ----
    // 按答案提供者统计已记录答案提供者的答卷数：类型编码, 份数。
    QVector<QPair<QString, int>> respondentStats() const;

    // ---- 多医院合并 ----
    // 生成一个"外院数据包"样例库（含新增记录与一条冲突记录），用于演练合并流程。
    bool createExternalSample(const QString &path, QString *err) const;
    // 按全局 UUID 合并外院库；冲突不覆盖，只列清单。
    bool mergeFrom(const QString &externalPath, QString *report, QString *err) const;

    static QString responseIdFor(const FillCode &fc);

private:
    bool runMigrations(QString *err);
    bool applyMigration(int version, const QString &name, const QString &resourcePath, QString *err);
    bool ensureBootstrapAdmin(QString *err);
    void loadDictionary();
    static QStringList splitStatements(const QString &script);
    static QByteArray pbkdf2(const QString &password, const QByteArray &salt, int iterations);
    static QString sha256Hex(const QByteArray &data);
    ads::AssessmentSession makeSession(const FillCode &fc) const;
    QVector<ads::AssessmentResultRow> buildRows(const FillCode &fc,
                                                const QHash<QString, QString> &answers) const;
    bool writeResponseParty(const FillCode &fc, const QString &respondentType,
                            const QString &operatorType, const QString &operatorId,
                            QString *err) const;
    QString optionLabel(const QString &scaleCode, const QString &fieldCode,
                        const QString &optionCode) const;

    QString m_dbPath;
    QStringList m_appliedMigrations;
    QString m_bootstrapAccount;
    QString m_bootstrapPassword;
    QString m_bootstrapHospital;
    QVector<DictField> m_fields;      // 全部字典字段（按 scale_code 分组查询）
    QStringList m_scaleOrder;
    QHash<QString, QString> m_scaleTitles;
};

#endif
