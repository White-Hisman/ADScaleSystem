#include "NeuropsychScaleCatalog.h"

namespace ads {
namespace neuropsych {
namespace {

QVector<ScaleCatalogEntry> buildCatalog()
{
    return {
        {QStringLiteral("mmse"), QStringLiteral("MMSE · 简易精神状态检查"),
         QStringLiteral("30 个 0/1 计分题项；全部有效作答后自动汇总总分 total（满分 30）。")},
        {QStringLiteral("mocab"), QStringLiteral("MoCA-B · 蒙特利尔认知评估基础量表"),
         QStringLiteral("含成套计时（开始/结束时刻、总用时）、多选、词语原答与派生得分；"
                        "单题计时字典未收录，不写统一结果表。")},
        {QStringLiteral("cdr"), QStringLiteral("CDR · 临床痴呆评定量表"),
         QStringLiteral("含家属/受试者访谈与 6 个维度评分；带 unknown/not_applicable 缺失选项，"
                        "CDR 分级与 CDR-SB 由评定者按字典字段录入。")},
        {QStringLiteral("adas_cog"), QStringLiteral("ADAS-Cog · 阿尔茨海默病评定量表认知分表"),
         QStringLiteral("156 个字段（单词回忆、词语辨认、定向、结构等）分页录入；"
                        "总分及各分项按字典字段记录。")},
        {QStringLiteral("handedness"), QStringLiteral("Handedness · 爱丁堡利手量表"),
         QStringLiteral("10 项用手的单选（选项码含斜杠，保留原样）与利手指数；"
                        "多选值按字典顺序写入。")},
        {QStringLiteral("logical_memory"), QStringLiteral("Logical Memory · 逻辑记忆测试"),
         QStringLiteral("即时/延迟故事单元与主题单元判定（多选）及对应派生得分；"
                        "多选按字典选项顺序保存。")},
        {QStringLiteral("stt"), QStringLiteral("STT · 形状连线测验"),
         QStringLiteral("A/B 练习耗时与正式耗时（整数秒）。按统一指南 2.6，练习耗时仅本地记录，"
                        "不写统一结果表；正式耗时（core）写入。")},
        {QStringLiteral("avlt"), QStringLiteral("AVLT · 听觉词汇学习测验"),
         QStringLiteral("三轮学习、延迟回忆、线索回忆与再认；词语多选按字典选项顺序保存，"
                        "正确数/表头总分按字典字段记录。")},
        {QStringLiteral("vft"), QStringLiteral("VFT · 动物词语流畅性"),
         QStringLiteral("4 个时间段分别记录词语原答数组（保留顺序与重复词），"
                        "有效数与得分按字典字段另行录入。")},
        {QStringLiteral("bnt"), QStringLiteral("BNT · 波士顿命名测试"),
         QStringLiteral("30 张图片的首次回答、提示后回答与辨认；"
                        "首次回答及命名总分为 core 字段。")},
        {QStringLiteral("mes"), QStringLiteral("MES · 记忆与执行功能量表"),
         QStringLiteral("句子学习要点多选、厨房词语原答与各轮得分、总分；"
                        "多选按字典选项顺序写入。")},
        {QStringLiteral("faq"), QStringLiteral("FAQ · 功能活动问卷"),
         QStringLiteral("知情者信息与 10 题功能活动；q1–q10 的 NA 选项写 answer_state=na、"
                        "value=NULL、option_code=NA。")},
        {QStringLiteral("npi"), QStringLiteral("NPI · 神经精神量表"),
         QStringLiteral("12 个症状维度（有无/频率/严重度/痛苦度等）与总分；"
                        "数字选项按字典范围校验。")},
        {QStringLiteral("ecog"), QStringLiteral("ECOG · 日常认知量表"),
         QStringLiteral("知情者信息与 12 个日常认知题项；NA 选项写 answer_state=na、"
                        "value=NULL、option_code=NA。")},
        {QStringLiteral("psqi"), QStringLiteral("PSQI · 匹兹堡睡眠质量指数"),
         QStringLiteral("睡眠时间、时长、各分项与总分；时间写 HH:mm:ss，时长写整数秒，"
                        "原说明分档有歧义时按实际评定结果录入。")},
        {QStringLiteral("rbdsq"), QStringLiteral("RBDSQ · 快速眼动睡眠期行为障碍量表"),
         QStringLiteral("14 个是非栏与总分；总分按已评定结果写入，不由界面自行累加 14 行。")},
        {QStringLiteral("ess"), QStringLiteral("ESS · 爱泼沃斯嗜睡量表"),
         QStringLiteral("8 个情境 0–3 分；0 分为有效答案。原有专用 EssPage/EssAnswerAdapter "
                        "保留为回归适配层，本页使用通用字典驱动录入与统一库写入。")}
    };
}

} // namespace

bool ScaleCatalogEntry::hasTiming() const
{
    return code == QLatin1String("mocab") || code == QLatin1String("stt");
}

const QVector<ScaleCatalogEntry> &scaleCatalog()
{
    static const QVector<ScaleCatalogEntry> catalog = buildCatalog();
    return catalog;
}

QStringList scaleCodes()
{
    QStringList codes;
    for (const ScaleCatalogEntry &entry : scaleCatalog())
        codes.append(entry.code);
    return codes;
}

bool isKnownScaleCode(const QString &scaleCode)
{
    for (const ScaleCatalogEntry &entry : scaleCatalog()) {
        if (entry.code == scaleCode)
            return true;
    }
    return false;
}

QString shortNameForScale(const QString &scaleCode)
{
    for (const ScaleCatalogEntry &entry : scaleCatalog()) {
        if (entry.code == scaleCode)
            return entry.shortName;
    }
    return scaleCode;
}

QString hintForScale(const QString &scaleCode)
{
    for (const ScaleCatalogEntry &entry : scaleCatalog()) {
        if (entry.code == scaleCode)
            return entry.hint;
    }
    return QString();
}

bool isLocalOnlyField(const QString &scaleCode, const QString &fieldCode)
{
    return scaleCode == QLatin1String("stt")
        && (fieldCode == QLatin1String("a_practice_elapsed")
            || fieldCode == QLatin1String("b_practice_elapsed"));
}

QStringList localTimingFieldCodes(const QString &scaleCode)
{
    if (scaleCode == QLatin1String("mocab")) {
        // 数据字典/操作说明中提到的单题计时（H15-03、H15-07）未进入 fields.csv。
        return {QStringLiteral("item_timer_H15_03"), QStringLiteral("item_timer_H15_07")};
    }
    return {};
}

} // namespace neuropsych
} // namespace ads
