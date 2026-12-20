#ifndef GENERALINFODATA_H
#define GENERALINFODATA_H

#include <QDate>
#include <QList>
#include <QMetaType>
#include <QString>
#include <QVariantMap>

#include <optional>

namespace clinical {

/*!
 * 一般资料（基线表封面、知情同意、A1–A10）的数据载体。
 *
 * 编码约定来自 docs/system-design/D-临床字段设计.md 第 3 节：
 *  - 单选/多选使用原表编码（从 1 开始），因此 std::optional 为空表示“未填写”；
 *  - 数值使用 std::optional，保证有效数值 0（如受教育年限 0 年）不会被当成未填写；
 *  - 日期使用 QDate，无效日期表示“未填写”，统一按 YYYY-MM-DD 存储；
 *  - 文本使用 QString，空串表示“未填写”。
 *
 * 本结构只负责“装数据”和“与字段编码互转”，不依赖界面，也不依赖数据库。
 */
struct GeneralInfoData
{
    int patientId = -1; // t_patient.patient_id，<0 表示尚未入库
    int visitId = -1;   // t_visit.visit_id，<0 表示尚无关联随访

    // ---- 封面（基线表 p.1）----
    QString name;      // GENERAL_NAME
    QString idCard;    // GENERAL_ID_CARD
    QString address;   // GENERAL_ADDRESS
    QString researcher; // GENERAL_RESEARCHER
    QDate startDate;   // GENERAL_START_DATE
    QString diagnosis; // GENERAL_DIAGNOSIS
    QString remark;    // GENERAL_REMARK

    // ---- 知情同意（p.2）----
    bool consentSigned = false;      // CONSENT_SIGNED 0/1
    QString consentSubjectSign;      // CONSENT_SUBJECT_SIGN
    QDate consentSubjectDate;        // CONSENT_SUBJECT_DATE
    QString consentInvestigatorSign; // CONSENT_INVESTIGATOR_SIGN
    QDate consentInvestigatorDate;   // CONSENT_INVESTIGATOR_DATE

    // ---- 一般资料 A（p.3）----
    std::optional<int> gender;            // A1  1 男 2 女
    QDate birthDate;                      // A3
    std::optional<double> heightCm;       // A4
    std::optional<double> weightKg;       // A5
    std::optional<int> educationYears;    // A6  0 为有效值
    std::optional<int> occupation;        // A7
    QString occupationOther;              // A7 选 5 时填写
    std::optional<int> occupationType;    // A7.1
    std::optional<int> maritalStatus;     // A8
    std::optional<int> livingArrangement; // A9.1 1 独居 2 与家人同住
    QList<int> coresidents;               // A9.2 多选，5 其他、9 NA
    QString coresidentsOther;             // A9.2 “其他”说明（设计补充字段）
    std::optional<int> siblings;          // A9.3
    std::optional<int> friends;           // A9.4
    std::optional<int> neighbors;         // A9.5
    QString phone1;                       // GENERAL_PHONE1
    QString phone2;                       // GENERAL_PHONE2
    QString wechat;                       // GENERAL_WECHAT
    std::optional<int> caseSource;        // A10 1 社区 2 医院

    // A2 年龄由出生日期计算，不落库（见字段映射表），仅用于显示与导出。
    //! 按系统当天推算；出生日期无效或晚于今天时返回 std::nullopt。
    std::optional<int> age() const;
    /*!
     * 按指定日期推算年龄，口径与 age() 相同。
     * 供固定日期的回归测试使用，避免用例随运行日期失效。
     */
    std::optional<int> age(const QDate &today) const;

    /*!
     * 清理条件不成立时残留的答案：
     *  - A9.1 不是“与家人同住”时清空 A9.2 及“其他”说明；
     *  - 同住人员不含“其他(5)”时清空“其他”说明。
     * 保存草稿与提交前调用，避免隐藏字段被当成有效答案。
     */
    void dropHiddenConditionalAnswers();

    //! 字段编码 -> 取值，只包含已填写项；可直接写入第四阶段的 t_scale_answer。
    QVariantMap toFieldMap() const;
    static GeneralInfoData fromFieldMap(const QVariantMap &fields);
};

} // namespace clinical

Q_DECLARE_METATYPE(clinical::GeneralInfoData)

#endif // GENERALINFODATA_H
