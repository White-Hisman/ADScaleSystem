#ifndef ADS_SCALE_RECORDS_H
#define ADS_SCALE_RECORDS_H

#include <QString>

namespace ads {

// =============================================================================
// 第四、五阶段 · 量表结果数据结构（C 负责）
//
// 数据分两层，对应发布包《AD 量表统一结果数据库 v1.0.0》：
//
//  统一结果层（对外）：scale_response / scale_result
//      - 由全组共用，是跨院合并、字段交换与验收的唯一载体；
//      - 只写公共字典（resources/dict/fields.csv）中已定义的字段；
//      - 内部编码、版本、计时、填写者等信息一律不进这两张表。
//
//  本地扩展层（组内）：t_scale_session / t_scale_draft_result
//      - 保存版本、录入者、评定者、计时、草稿与状态，通过
//        (hospital_id, response_id) 与统一结果表关联；
//      - 不参与对外交换，后续复核、权限、历史记录也可继续挂在这一层。
//
//  本头文件只定义纯数据结构，不含业务逻辑；持久化由 ScaleStore 负责。
// =============================================================================

// 统一结果层 · 答卷主记录（scale_response，每份当前生效答卷一行）。
struct ScaleResponseRecord
{
    QString hospitalId;     // 医院编码，1~96 字符，不得使用自增 ID
    QString responseId;     // 答卷标识，1~128 字符；重试与更正时保持稳定
    QString patientId;       // 院内稳定的脱敏患者标识，1~128 字符
    QString scaleCode;      // 字典量表编码，原样写入（如 mocab、gds15）
    QString assessmentDate;  // 实际评估日期 YYYY-MM-DD
    int     revision = 1;    // 修订号：首次为 1，每次已生效内容变更严格递增
};

// 统一结果层 · 字段明细（scale_result，每个有效字段实例一行）。
struct ScaleResultRecord
{
    QString hospitalId;     // 与主记录完全一致
    QString responseId;     // 与主记录完全一致
    QString fieldCode;     // 字典完整字段路径，保留点号、方括号及大小写
    QString occurrenceKey = QStringLiteral("default"); // default 或 1、2…
    QString purpose;      // response/rating/derived/clinical/diagnosis/follow_up
    QString valueType;     // number/choice/choices/text/texts/date/time/duration
    QString valueJson;     // 已作答：合法 JSON 文本；明确缺失：留空（落库为 SQL NULL）
    QString answerState;  // answered/blank/unknown/... 共 13 种
    QString optionCode;    // 仅选中缺失选项时填写，其余留空（SQL NULL）
};

// 本地扩展层 · 会话记录（t_scale_session）。
// 草稿、填写者、整套计时、复核冻结等本地信息挂在这里，不进统一结果表。
struct ScaleSessionRecord
{
    QString hospitalId;
    QString responseId;
    QString patientId;
    QString scaleCode;
    QString assessmentDate; // 评估日期 YYYY-MM-DD（与主表一致）
    QString scaleVersion;  // 量表版本号
    QString submitterId;    // 录入者标识
    QString evaluatorId;    // 专业评定者标识
    QString state;          // draft（草稿）/ submitted（已生效）/ voided（已作废）
    qint64  elapsedMs = 0;  // 整套作答计时（字典未覆盖，仅留本地）
    qint64  createdAtMs = 0;
    qint64  updatedAtMs = 0;
    QString notes;          // 备注
    int     revision = 1;
};

} // namespace ads

#endif // ADS_SCALE_RECORDS_H
