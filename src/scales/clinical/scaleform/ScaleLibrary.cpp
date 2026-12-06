#include "ScaleLibrary.h"

namespace clinical {
namespace {

ScaleOption yesNoYes()
{
    return {QStringLiteral("1"), QStringLiteral("是"), 1.0, false};
}

ScaleOption yesNoNo()
{
    return {QStringLiteral("2"), QStringLiteral("否"), 0.0, false};
}

QList<ScaleOption> yesNoOptions()
{
    return {yesNoYes(), yesNoNo()};
}

//! 频率题：经常=1、偶尔=0.5、从未=0（原始评分说明，待医学负责人核对）。
QList<ScaleOption> frequencyOptions()
{
    return {
        {QStringLiteral("1"), QStringLiteral("经常"), 1.0, false},
        {QStringLiteral("2"), QStringLiteral("偶尔"), 0.5, false},
        {QStringLiteral("3"), QStringLiteral("从未"), 0.0, false},
    };
}

ScaleItem singleItem(const QString &code,
                     const QString &itemNo,
                     const QString &text,
                     const QList<ScaleOption> &options)
{
    ScaleItem item;
    item.code = code;
    item.itemNo = itemNo;
    item.text = text;
    item.type = ScaleItemType::SingleChoice;
    item.options = options;
    item.required = true;
    return item;
}

} // namespace

ScaleDefinition scdq9Definition()
{
    ScaleDefinition definition;
    definition.code = QStringLiteral("SCD_Q9");
    definition.name = QStringLiteral("主观认知下降自评量表（SCD-Q9）");
    definition.shortName = QStringLiteral("SCD-Q9");
    definition.version = QStringLiteral("基线表 p.7");
    definition.description = QStringLiteral("9 个条目，逐题单选；总分范围 0–9。");
    definition.instructions = QStringLiteral(
        "按原始基线表 D1–D9 逐题询问受访者本人。D4、D5、D7 为频率题，"
        "选项为“经常 / 偶尔 / 从未”；其余为“是 / 否”。");
    definition.hasTotal = true;
    definition.totalCode = QStringLiteral("SCD_Q9_TOTAL");
    definition.totalMax = 9.0;
    definition.scoreNote = QStringLiteral(
        "评分口径（是=1 / 否=0；经常=1 / 偶尔=0.5 / 从未=0）取自原表评分说明，"
        "总分 0–9；该口径仍标记为待医学负责人核对，核对后只需改本定义，不改界面。");

    ScaleSection section;
    section.title = QStringLiteral("SCD-Q9 条目（D1–D9）");
    section.description = QStringLiteral("请受访者根据近两年实际情况作答。");
    section.items = {
        singleItem(QStringLiteral("SCD_Q9_1"), QStringLiteral("D1"),
                   QStringLiteral("认为自己有记忆问题"), yesNoOptions()),
        singleItem(QStringLiteral("SCD_Q9_2"), QStringLiteral("D2"),
                   QStringLiteral("回忆 3–5 天前的对话是否困难"), yesNoOptions()),
        singleItem(QStringLiteral("SCD_Q9_3"), QStringLiteral("D3"),
                   QStringLiteral("认为近两年有记忆问题"), yesNoOptions()),
        singleItem(QStringLiteral("SCD_Q9_4"), QStringLiteral("D4"),
                   QStringLiteral("忘记重要日期的频率"), frequencyOptions()),
        singleItem(QStringLiteral("SCD_Q9_5"), QStringLiteral("D5"),
                   QStringLiteral("忘记常用号码的频率"), frequencyOptions()),
        singleItem(QStringLiteral("SCD_Q9_6"), QStringLiteral("D6"),
                   QStringLiteral("容易忘记要做或要说的事"), yesNoOptions()),
        singleItem(QStringLiteral("SCD_Q9_7"), QStringLiteral("D7"),
                   QStringLiteral("到商店忘记要买什么的频率"), frequencyOptions()),
        singleItem(QStringLiteral("SCD_Q9_8"), QStringLiteral("D8"),
                   QStringLiteral("认为记忆力比 5 年前差"), yesNoOptions()),
        singleItem(QStringLiteral("SCD_Q9_9"), QStringLiteral("D9"),
                   QStringLiteral("越来越记不住东西放在哪里"), yesNoOptions()),
    };

    definition.sections.append(section);
    return definition;
}

QList<ScaleDefinition> availableScales()
{
    return {scdq9Definition()};
}

} // namespace clinical
