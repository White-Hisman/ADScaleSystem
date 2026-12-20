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

//! 频率题：经常=1、偶尔=0.5、从未=0（基线表 p.7 原表评分说明；字段设计定稿 D4）。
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

//! B12 的选项与一般的是非题不同：1=无、2=有，不能复用 yesNoOptions()。
QList<ScaleOption> noYesOptions()
{
    return {
        {QStringLiteral("1"), QStringLiteral("无"), 0.0, false},
        {QStringLiteral("2"), QStringLiteral("有"), 0.0, false},
    };
}

QList<ScaleOption> cvdTypeOptions()
{
    return {
        {QStringLiteral("1"), QStringLiteral("多发脑梗死"), 0.0, false},
        {QStringLiteral("2"), QStringLiteral("关键部位梗死"), 0.0, false},
        {QStringLiteral("3"), QStringLiteral("腔隙性脑梗死/白质变性"), 0.0, false},
        {QStringLiteral("4"), QStringLiteral("脑出血"), 0.0, false},
        {QStringLiteral("5"), QStringLiteral("其他"), 0.0, false},
    };
}

//! 既往史的“是/否”是病史事实，不是计分选项，分值必须为 0。
QList<ScaleOption> pastYesNoOptions()
{
    return {
        {QStringLiteral("1"), QStringLiteral("是"), 0.0, false},
        {QStringLiteral("2"), QStringLiteral("否"), 0.0, false},
    };
}

//! 个人史 C3 的五档频率选项：1每天，2每周多次，3每周一次，4很少，5从不。
QList<ScaleOption> lifeFrequencyOptions()
{
    return {
        {QStringLiteral("1"), QStringLiteral("每天"), 0.0, false},
        {QStringLiteral("2"), QStringLiteral("每周多次"), 0.0, false},
        {QStringLiteral("3"), QStringLiteral("每周一次"), 0.0, false},
        {QStringLiteral("4"), QStringLiteral("很少"), 0.0, false},
        {QStringLiteral("5"), QStringLiteral("从不"), 0.0, false},
    };
}

QList<ScaleOption> dietOptions()
{
    return {
        {QStringLiteral("1"), QStringLiteral("素食"), 0.0, false},
        {QStringLiteral("2"), QStringLiteral("肉食"), 0.0, false},
        {QStringLiteral("3"), QStringLiteral("普通饮食"), 0.0, false},
    };
}

ScaleItem yesNoItem(const QString &code, const QString &itemNo, const QString &text)
{
    return singleItem(code, itemNo, text, pastYesNoOptions());
}

//! C3 各题在原表中标为可选，父题留空不应阻断提交。
ScaleItem optionalSingleItem(const QString &code, const QString &itemNo, const QString &text,
                             const QList<ScaleOption> &options)
{
    ScaleItem item = singleItem(code, itemNo, text, options);
    item.required = false;
    return item;
}

ScaleItem numberItem(const QString &code, const QString &itemNo, const QString &text,
                     const QString &unit)
{
    ScaleItem item;
    item.code = code;
    item.itemNo = itemNo;
    item.text = text;
    item.type = ScaleItemType::Number;
    item.minimum = 0.0;
    item.maximum = 999999.0;
    item.hasRange = true;
    item.decimals = 0;
    item.unit = unit;
    item.required = true;
    return item;
}

ScaleItem textItem(const QString &code, const QString &itemNo, const QString &text,
                   const QString &hint = QString())
{
    ScaleItem item;
    item.code = code;
    item.itemNo = itemNo;
    item.text = text;
    item.hint = hint;
    item.type = ScaleItemType::Text;
    item.required = true;
    return item;
}

//! 父条目选“是”时展开子项；隐藏时残留答案不计分、不校验、不落库。
ScaleItem childOf(ScaleItem item, const QString &parentCode)
{
    item.visibleParent = parentCode;
    item.visibleValues = {QStringLiteral("1")};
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
        "评分口径（是=1 / 否=0；经常=1 / 偶尔=0.5 / 从未=0）取自基线表 p.7 原表评分说明，"
        "总分 0–9；原表第二个“否”为印刷笔误，对应频率题“从未”。见字段设计定稿 D4；"
        "若口径调整只需改本定义，不改界面与落库结构。");

    ScaleSection section;
    section.title = QStringLiteral("SCD-Q9 条目（D1–D9）");
    section.description = QStringLiteral("请受访者按各题指定的时间范围作答。");
    section.items = {
        singleItem(QStringLiteral("SCD_Q9_1"), QStringLiteral("D1"),
                   QStringLiteral("你认为自己有记忆问题吗？"), yesNoOptions()),
        singleItem(QStringLiteral("SCD_Q9_2"), QStringLiteral("D2"),
                   QStringLiteral("你回忆 3-5 天前的对话有困难吗？"), yesNoOptions()),
        singleItem(QStringLiteral("SCD_Q9_3"), QStringLiteral("D3"),
                   QStringLiteral("你觉得自己近两年有记忆问题吗？"), yesNoOptions()),
        singleItem(QStringLiteral("SCD_Q9_4"), QStringLiteral("D4"),
                   QStringLiteral("下列问题经常发生吗：忘记对个人来说重要的日期（如生日等）"), frequencyOptions()),
        singleItem(QStringLiteral("SCD_Q9_5"), QStringLiteral("D5"),
                   QStringLiteral("下列问题经常发生吗：忘记常用号码"), frequencyOptions()),
        singleItem(QStringLiteral("SCD_Q9_6"), QStringLiteral("D6"),
                   QStringLiteral("总的来说，你是否认为自己对要做的事或要说的话容易忘记？"), yesNoOptions()),
        singleItem(QStringLiteral("SCD_Q9_7"), QStringLiteral("D7"),
                   QStringLiteral("下列问题经常发生吗：到了商店忘记要买什么"), frequencyOptions()),
        singleItem(QStringLiteral("SCD_Q9_8"), QStringLiteral("D8"),
                   QStringLiteral("你认为自己的记忆力比 5 年前要差吗？"), yesNoOptions()),
        singleItem(QStringLiteral("SCD_Q9_9"), QStringLiteral("D9"),
                   QStringLiteral("你认为自己越来越记不住东西放哪儿了吗？"), yesNoOptions()),
    };

    definition.sections.append(section);
    return definition;
}

ScaleDefinition pastHistoryDefinition()
{
    ScaleDefinition definition;
    definition.code = QStringLiteral("PAST_HISTORY");
    definition.name = QStringLiteral("既往史");
    definition.shortName = QStringLiteral("既往史");
    definition.version = QStringLiteral("基线表 p.4–p.6");
    definition.description = QStringLiteral("B1–B13 共 13 组、52 项；B1–B11 选“是”后展开对应子项。");
    definition.instructions = QStringLiteral(
        "按基线表逐题询问。B1–B11 选“是”时填写子项，选“否”时子项不适用。"
        "年限与亲属人数填整数，血压按“收缩压/舒张压”原文录入。");
    definition.hasTotal = false;
    definition.scoreNote = QStringLiteral(
        "本表为病史采集，不计总分。年限与亲属人数是数值题（落 answer_num），"
        "血压与其他既往史是文本（落 answer_text）；B6 子项题号保留原表 CB.1–CB.3（定稿 D2）。");

    const auto bpHint = QStringLiteral("收缩压/舒张压，mmHg；按报告原文录入，如 150/95");

    ScaleSection b1;
    b1.title = QStringLiteral("B1 脑血管病史");
    b1.description = QStringLiteral("选“是”后展开 5 个子项");
    b1.items = {
        yesNoItem(QStringLiteral("PAST_B1_CVD"), QStringLiteral("B1"), QStringLiteral("是否有脑血管病史")),
        childOf(numberItem(QStringLiteral("PAST_B1_1_CVD_YEARS"), QStringLiteral("B1.1"),
                           QStringLiteral("脑血管病患病年限"), QStringLiteral("年")),
                QStringLiteral("PAST_B1_CVD")),
        childOf(singleItem(QStringLiteral("PAST_B1_2_CVD_TYPE"), QStringLiteral("B1.2"),
                           QStringLiteral("脑血管病类型"), cvdTypeOptions()),
                QStringLiteral("PAST_B1_CVD")),
        childOf(yesNoItem(QStringLiteral("PAST_B1_3_CVD_MED"), QStringLiteral("B1.3"),
                          QStringLiteral("脑血管病是否规律服药")), QStringLiteral("PAST_B1_CVD")),
        childOf(yesNoItem(QStringLiteral("PAST_B1_4_CVD_STABLE"), QStringLiteral("B1.4"),
                          QStringLiteral("脑血管病是否稳定")), QStringLiteral("PAST_B1_CVD")),
        childOf(yesNoItem(QStringLiteral("PAST_B1_5_CVD_ACUTE_COG"), QStringLiteral("B1.5"),
                          QStringLiteral("脑血管病是否导致急性认知障碍")), QStringLiteral("PAST_B1_CVD")),
    };

    ScaleSection b2;
    b2.title = QStringLiteral("B2 高血压史");
    b2.description = QStringLiteral("选“是”后展开 5 个子项");
    b2.items = {
        yesNoItem(QStringLiteral("PAST_B2_HTN"), QStringLiteral("B2"), QStringLiteral("是否有高血压病史")),
        childOf(numberItem(QStringLiteral("PAST_B2_1_HTN_YEARS"), QStringLiteral("B2.1"),
                           QStringLiteral("高血压患病年限"), QStringLiteral("年")),
                QStringLiteral("PAST_B2_HTN")),
        childOf(textItem(QStringLiteral("PAST_B2_2_MAX_BP"), QStringLiteral("B2.2"),
                         QStringLiteral("最高血压"), bpHint), QStringLiteral("PAST_B2_HTN")),
        childOf(yesNoItem(QStringLiteral("PAST_B2_3_HTN_MED"), QStringLiteral("B2.3"),
                          QStringLiteral("高血压是否规律服药")), QStringLiteral("PAST_B2_HTN")),
        childOf(textItem(QStringLiteral("PAST_B2_4_USUAL_BP"), QStringLiteral("B2.4"),
                         QStringLiteral("平素血压"), bpHint), QStringLiteral("PAST_B2_HTN")),
        childOf(yesNoItem(QStringLiteral("PAST_B2_5_HTN_STABLE"), QStringLiteral("B2.5"),
                          QStringLiteral("血压是否稳定")), QStringLiteral("PAST_B2_HTN")),
    };

    for (auto &item : b2.items) {
        if (item.type == ScaleItemType::Text)
            item.textPattern = QStringLiteral("^[0-9]{1,3}\\s*/\\s*[0-9]{1,3}$");
    }

    ScaleSection b3;
    b3.title = QStringLiteral("B3 糖尿病史");
    b3.description = QStringLiteral("选“是”后展开 3 个子项");
    b3.items = {
        yesNoItem(QStringLiteral("PAST_B3_DIABETES"), QStringLiteral("B3"), QStringLiteral("是否有糖尿病史")),
        childOf(numberItem(QStringLiteral("PAST_B3_1_DIAB_YEARS"), QStringLiteral("B3.1"),
                           QStringLiteral("糖尿病患病年限"), QStringLiteral("年")),
                QStringLiteral("PAST_B3_DIABETES")),
        childOf(yesNoItem(QStringLiteral("PAST_B3_2_DIAB_MED"), QStringLiteral("B3.2"),
                          QStringLiteral("糖尿病是否规律服药")), QStringLiteral("PAST_B3_DIABETES")),
        childOf(yesNoItem(QStringLiteral("PAST_B3_3_DIAB_STABLE"), QStringLiteral("B3.3"),
                          QStringLiteral("血糖是否稳定")), QStringLiteral("PAST_B3_DIABETES")),
    };

    ScaleSection b4;
    b4.title = QStringLiteral("B4 冠心病史");
    b4.description = QStringLiteral("选“是”后展开 4 个子项");
    b4.items = {
        yesNoItem(QStringLiteral("PAST_B4_CAD"), QStringLiteral("B4"), QStringLiteral("是否有冠心病史")),
        childOf(numberItem(QStringLiteral("PAST_B4_1_CAD_YEARS"), QStringLiteral("B4.1"),
                           QStringLiteral("冠心病患病年限"), QStringLiteral("年")),
                QStringLiteral("PAST_B4_CAD")),
        childOf(yesNoItem(QStringLiteral("PAST_B4_2_CAD_MED"), QStringLiteral("B4.2"),
                          QStringLiteral("冠心病是否规律服药")), QStringLiteral("PAST_B4_CAD")),
        childOf(yesNoItem(QStringLiteral("PAST_B4_3_CAD_STABLE"), QStringLiteral("B4.3"),
                          QStringLiteral("冠心病病情是否稳定")), QStringLiteral("PAST_B4_CAD")),
        childOf(yesNoItem(QStringLiteral("PAST_B4_4_HEART_FAILURE"), QStringLiteral("B4.4"),
                          QStringLiteral("是否有心功能不全")), QStringLiteral("PAST_B4_CAD")),
    };

    ScaleSection b5;
    b5.title = QStringLiteral("B5 高脂血症史");
    b5.description = QStringLiteral("选“是”后展开 3 个子项");
    b5.items = {
        yesNoItem(QStringLiteral("PAST_B5_HYPERLIPID"), QStringLiteral("B5"), QStringLiteral("是否有高脂血症史")),
        childOf(numberItem(QStringLiteral("PAST_B5_1_HYPERLIPID_YEARS"), QStringLiteral("B5.1"),
                           QStringLiteral("高脂血症患病年限"), QStringLiteral("年")),
                QStringLiteral("PAST_B5_HYPERLIPID")),
        childOf(yesNoItem(QStringLiteral("PAST_B5_2_HYPERLIPID_MED"), QStringLiteral("B5.2"),
                          QStringLiteral("高脂血症是否规律服药")), QStringLiteral("PAST_B5_HYPERLIPID")),
        childOf(yesNoItem(QStringLiteral("PAST_B5_3_HYPERLIPID_STABLE"), QStringLiteral("B5.3"),
                          QStringLiteral("高脂血症是否稳定")), QStringLiteral("PAST_B5_HYPERLIPID")),
    };

    ScaleSection b6;
    b6.title = QStringLiteral("B6 贫血史");
    b6.description = QStringLiteral("选“是”后展开 3 个子项");
    b6.items = {
        yesNoItem(QStringLiteral("PAST_B6_ANEMIA"), QStringLiteral("B6"), QStringLiteral("是否有贫血史")),
        childOf(numberItem(QStringLiteral("PAST_B6_1_ANEMIA_YEARS"), QStringLiteral("CB.1"),
                           QStringLiteral("贫血患病年限"), QStringLiteral("年")),
                QStringLiteral("PAST_B6_ANEMIA")),
        childOf(yesNoItem(QStringLiteral("PAST_B6_2_ANEMIA_MED"), QStringLiteral("CB.2"),
                          QStringLiteral("贫血是否规律服药")), QStringLiteral("PAST_B6_ANEMIA")),
        childOf(yesNoItem(QStringLiteral("PAST_B6_3_ANEMIA_STABLE"), QStringLiteral("CB.3"),
                          QStringLiteral("贫血是否稳定")), QStringLiteral("PAST_B6_ANEMIA")),
    };

    ScaleSection b7;
    b7.title = QStringLiteral("B7 CO 中毒史");
    b7.description = QStringLiteral("选“是”后展开 3 个子项");
    b7.items = {
        yesNoItem(QStringLiteral("PAST_B7_CO"), QStringLiteral("B7"), QStringLiteral("是否有 CO 中毒史")),
        childOf(numberItem(QStringLiteral("PAST_B7_1_CO_YEARS"), QStringLiteral("B7.1"),
                           QStringLiteral("CO 中毒发生年限"), QStringLiteral("年")),
                QStringLiteral("PAST_B7_CO")),
        childOf(yesNoItem(QStringLiteral("PAST_B7_2_CO_ACUTE_COG"), QStringLiteral("B7.2"),
                          QStringLiteral("CO 中毒是否导致急性认知障碍")), QStringLiteral("PAST_B7_CO")),
        childOf(yesNoItem(QStringLiteral("PAST_B7_3_CO_WORSEN_COG"), QStringLiteral("B7.3"),
                          QStringLiteral("CO 中毒是否加重原有认知障碍")), QStringLiteral("PAST_B7_CO")),
    };

    ScaleSection b8;
    b8.title = QStringLiteral("B8 手术全麻史");
    b8.description = QStringLiteral("选“是”后展开 3 个子项");
    b8.items = {
        yesNoItem(QStringLiteral("PAST_B8_ANESTHESIA"), QStringLiteral("B8"), QStringLiteral("是否有手术全麻史")),
        childOf(numberItem(QStringLiteral("PAST_B8_1_ANESTHESIA_YEARS"), QStringLiteral("B8.1"),
                           QStringLiteral("曾有手术全麻的年限"), QStringLiteral("年")),
                QStringLiteral("PAST_B8_ANESTHESIA")),
        childOf(yesNoItem(QStringLiteral("PAST_B8_2_ANESTHESIA_ACUTE_COG"), QStringLiteral("B8.2"),
                          QStringLiteral("全麻是否导致急性认知障碍")), QStringLiteral("PAST_B8_ANESTHESIA")),
        childOf(yesNoItem(QStringLiteral("PAST_B8_3_ANESTHESIA_WORSEN_COG"), QStringLiteral("B8.3"),
                          QStringLiteral("麻醉是否加重原有认知障碍")), QStringLiteral("PAST_B8_ANESTHESIA")),
    };

    ScaleSection b9;
    b9.title = QStringLiteral("B9 甲状腺功能异常史");
    b9.description = QStringLiteral("选“是”后展开 4 个子项");
    b9.items = {
        yesNoItem(QStringLiteral("PAST_B9_THYROID"), QStringLiteral("B9"), QStringLiteral("是否有甲状腺功能异常史")),
        childOf(numberItem(QStringLiteral("PAST_B9_1_THYROID_YEARS"), QStringLiteral("B9.1"),
                           QStringLiteral("诊断甲状腺功能异常年限"), QStringLiteral("年")),
                QStringLiteral("PAST_B9_THYROID")),
        childOf(yesNoItem(QStringLiteral("PAST_B9_2_THYROID_MED"), QStringLiteral("B9.2"),
                          QStringLiteral("甲状腺功能异常是否规律服药")), QStringLiteral("PAST_B9_THYROID")),
        childOf(yesNoItem(QStringLiteral("PAST_B9_3_THYROID_ACUTE_COG"), QStringLiteral("B9.3"),
                          QStringLiteral("甲状腺功能异常是否导致急性认知障碍")), QStringLiteral("PAST_B9_THYROID")),
        childOf(yesNoItem(QStringLiteral("PAST_B9_4_THYROID_WORSEN_COG"), QStringLiteral("B9.4"),
                          QStringLiteral("甲状腺功能异常是否加重认知障碍")), QStringLiteral("PAST_B9_THYROID")),
    };

    ScaleSection b10;
    b10.title = QStringLiteral("B10 脑外伤史");
    b10.description = QStringLiteral("选“是”后展开 3 个子项（子项跨 p.5–p.6）");
    b10.items = {
        yesNoItem(QStringLiteral("PAST_B10_HEAD_INJURY"), QStringLiteral("B10"), QStringLiteral("是否有脑外伤史")),
        childOf(numberItem(QStringLiteral("PAST_B10_1_HEAD_INJURY_YEARS"), QStringLiteral("B10.1"),
                           QStringLiteral("脑外伤患病年限"), QStringLiteral("年")),
                QStringLiteral("PAST_B10_HEAD_INJURY")),
        childOf(yesNoItem(QStringLiteral("PAST_B10_2_HEAD_INJURY_ACUTE_COG"), QStringLiteral("B10.2"),
                          QStringLiteral("脑外伤是否导致急性认知障碍")), QStringLiteral("PAST_B10_HEAD_INJURY")),
        childOf(yesNoItem(QStringLiteral("PAST_B10_3_HEAD_INJURY_WORSEN_COG"), QStringLiteral("B10.3"),
                          QStringLiteral("脑外伤是否加重认知障碍")), QStringLiteral("PAST_B10_HEAD_INJURY")),
    };

    ScaleSection b11;
    b11.title = QStringLiteral("B11 痴呆家族史");
    b11.description = QStringLiteral("选“是”后分别填写一级和二级亲属人数");
    b11.items = {
        yesNoItem(QStringLiteral("PAST_B11_DEMENTIA_FH"), QStringLiteral("B11"), QStringLiteral("是否有痴呆家族史")),
        childOf(numberItem(QStringLiteral("PAST_B11_1_FIRST_DEGREE_COUNT"), QStringLiteral("B11.1"),
                           QStringLiteral("患病一级亲属人数"), QStringLiteral("人")),
                QStringLiteral("PAST_B11_DEMENTIA_FH")),
        childOf(numberItem(QStringLiteral("PAST_B11_2_SECOND_DEGREE_COUNT"), QStringLiteral("B11.2"),
                           QStringLiteral("患病二级亲属人数"), QStringLiteral("人")),
                QStringLiteral("PAST_B11_DEMENTIA_FH")),
    };

    ScaleSection b12;
    b12.title = QStringLiteral("B12 MRI 禁忌");
    b12.items = {
        singleItem(QStringLiteral("PAST_B12_MRI_CONTRA"), QStringLiteral("B12"),
                   QStringLiteral("是否有 MRI 禁忌（支架/假牙等）"), noYesOptions()),
    };
    b12.items.first().required = false;
    auto details = textItem(QStringLiteral("PAST_B12_DETAILS"), QStringLiteral("B12"),
                            QStringLiteral("不能做 MRI 的具体情况（选填）"));
    details.visibleParent = QStringLiteral("PAST_B12_MRI_CONTRA");
    details.visibleValues = {QStringLiteral("2")};
    details.required = false;
    b12.items.append(details);

    ScaleSection b13;
    b13.title = QStringLiteral("B13 其他既往史");
    b13.items = {
        textItem(QStringLiteral("PAST_B13_OTHER"), QStringLiteral("B13"),
                 QStringLiteral("其他既往史"), QStringLiteral("可补充其他病史")),
    };
    b13.items.first().required = false; // B13 可选

    definition.sections = {b1, b2, b3, b4, b5, b6, b7, b8, b9, b10, b11, b12, b13};
    return definition;
}

ScaleDefinition personalHistoryDefinition()
{
    ScaleDefinition definition;
    definition.code = QStringLiteral("PERSONAL_HISTORY");
    definition.name = QStringLiteral("个人史");
    definition.shortName = QStringLiteral("个人史");
    definition.version = QStringLiteral("基线表 p.6–p.7");
    definition.description = QStringLiteral("C1–C3 共 21 项；C1/C2 必填，C3 各题为可选。");
    definition.instructions = QStringLiteral(
        "按基线表逐题询问。C1/C2 选“是”时填写子项；C1.3/C2.3 选“是”时再填戒烟/戒酒年限。"
        "C3 为可选的生活习惯题，选“是”时填写对应频率。");
    definition.hasTotal = false;
    definition.scoreNote = QStringLiteral(
        "个人史为生活史采集，不计总分；年限与各类饮酒量为数值题（落 answer_num）。"
        "C3.2.1 保留原表“从不”选项，与 C3.2=是 的冲突按定稿 D3 只给非阻断提示，不自动改写 C3.2。");

    ScaleSection c1;
    c1.title = QStringLiteral("C1 吸烟史");
    c1.description = QStringLiteral("选“是”后展开 3 个子项；已戒烟时再填 C1.4");
    c1.items = {
        yesNoItem(QStringLiteral("PERSONAL_C1_SMOKING"), QStringLiteral("C1"), QStringLiteral("是否有吸烟史")),
        childOf(numberItem(QStringLiteral("PERSONAL_C1_1_SMOKING_YEARS"), QStringLiteral("C1.1"),
                           QStringLiteral("吸烟年限"), QStringLiteral("年")),
                QStringLiteral("PERSONAL_C1_SMOKING")),
        childOf(numberItem(QStringLiteral("PERSONAL_C1_2_CIGARETTES_DAY"), QStringLiteral("C1.2"),
                           QStringLiteral("每日吸烟量"), QStringLiteral("支/日")),
                QStringLiteral("PERSONAL_C1_SMOKING")),
        childOf(yesNoItem(QStringLiteral("PERSONAL_C1_3_QUIT_SMOKING"), QStringLiteral("C1.3"),
                          QStringLiteral("是否已戒烟")), QStringLiteral("PERSONAL_C1_SMOKING")),
        childOf(numberItem(QStringLiteral("PERSONAL_C1_4_QUIT_SMOKING_YEARS"), QStringLiteral("C1.4"),
                           QStringLiteral("戒烟年限"), QStringLiteral("年")),
                QStringLiteral("PERSONAL_C1_3_QUIT_SMOKING")),
    };

    ScaleSection c2;
    c2.title = QStringLiteral("C2 饮酒史");
    c2.description = QStringLiteral("选“是”后展开 3 类酒量、饮酒年限与戒酒情况；已戒酒时再填 C2.3.1");
    c2.items = {
        yesNoItem(QStringLiteral("PERSONAL_C2_ALCOHOL_HISTORY"), QStringLiteral("C2"), QStringLiteral("是否有饮酒史")),
        childOf(numberItem(QStringLiteral("PERSONAL_C2_1_RED_WINE"), QStringLiteral("C2.1"),
                           QStringLiteral("红酒日饮酒量"), QStringLiteral("两/日")),
                QStringLiteral("PERSONAL_C2_ALCOHOL_HISTORY")),
        childOf(numberItem(QStringLiteral("PERSONAL_C2_1_BAIJIU"), QStringLiteral("C2.1"),
                           QStringLiteral("白酒日饮酒量"), QStringLiteral("两/日")),
                QStringLiteral("PERSONAL_C2_ALCOHOL_HISTORY")),
        childOf(numberItem(QStringLiteral("PERSONAL_C2_1_BEER"), QStringLiteral("C2.1"),
                           QStringLiteral("啤酒日饮酒量"), QStringLiteral("瓶/日")),
                QStringLiteral("PERSONAL_C2_ALCOHOL_HISTORY")),
        childOf(numberItem(QStringLiteral("PERSONAL_C2_2_ALCOHOL_YEARS"), QStringLiteral("C2.2"),
                           QStringLiteral("饮酒年限"), QStringLiteral("年")),
                QStringLiteral("PERSONAL_C2_ALCOHOL_HISTORY")),
        childOf(yesNoItem(QStringLiteral("PERSONAL_C2_3_QUIT_ALCOHOL"), QStringLiteral("C2.3"),
                          QStringLiteral("是否已戒酒")), QStringLiteral("PERSONAL_C2_ALCOHOL_HISTORY")),
        childOf(numberItem(QStringLiteral("PERSONAL_C2_3_1_QUIT_ALCOHOL_YEARS"), QStringLiteral("C2.3.1"),
                           QStringLiteral("戒酒年限"), QStringLiteral("年")),
                QStringLiteral("PERSONAL_C2_3_QUIT_ALCOHOL")),
    };

    // C2.1 三种饮酒量允许小数，年限和每日吸烟支数仍为整数。
    for (auto &item : c2.items) {
        if (item.itemNo == QStringLiteral("C2.1"))
            item.decimals = 2;
    }

    ScaleItem drinkFrequency = childOf(
        singleItem(QStringLiteral("PERSONAL_C3_2_1_DRINK_FREQ"), QStringLiteral("C3.2.1"),
                   QStringLiteral("平时饮酒频率"), lifeFrequencyOptions()),
        QStringLiteral("PERSONAL_C3_2_DRINKS"));
    drinkFrequency.hint = QStringLiteral(
        "如果已戒酒，请核对当前饮酒情况。");
    drinkFrequency.consistencyCode = QStringLiteral("5");
    drinkFrequency.consistencyHint = QStringLiteral(
        "C3.2 选了“是”，但饮酒频率为“从不”。请核对，此提示不阻断提交。");

    ScaleSection c3;
    c3.title = QStringLiteral("C3 生活习惯与饮食");
    c3.description = QStringLiteral("均为可选；选“是”时填写对应频率");
    c3.items = {
        optionalSingleItem(QStringLiteral("PERSONAL_C3_1_DIET"), QStringLiteral("C3.1"),
                           QStringLiteral("饮食偏好"), dietOptions()),
        optionalSingleItem(QStringLiteral("PERSONAL_C3_2_DRINKS"), QStringLiteral("C3.2"),
                           QStringLiteral("平时是否饮酒"), pastYesNoOptions()),
        drinkFrequency,
        optionalSingleItem(QStringLiteral("PERSONAL_C3_3_TEA"), QStringLiteral("C3.3"),
                           QStringLiteral("平时是否喝茶"), pastYesNoOptions()),
        childOf(singleItem(QStringLiteral("PERSONAL_C3_3_1_TEA_FREQ"), QStringLiteral("C3.3.1"),
                           QStringLiteral("喝茶频率"), lifeFrequencyOptions()),
                QStringLiteral("PERSONAL_C3_3_TEA")),
        optionalSingleItem(QStringLiteral("PERSONAL_C3_4_COFFEE"), QStringLiteral("C3.4"),
                           QStringLiteral("平时是否喝咖啡"), pastYesNoOptions()),
        childOf(singleItem(QStringLiteral("PERSONAL_C3_4_1_COFFEE_FREQ"), QStringLiteral("C3.4.1"),
                           QStringLiteral("喝咖啡频率"), lifeFrequencyOptions()),
                QStringLiteral("PERSONAL_C3_4_COFFEE")),
        optionalSingleItem(QStringLiteral("PERSONAL_C3_5_FISH"), QStringLiteral("C3.5"),
                           QStringLiteral("平时是否吃鱼"), pastYesNoOptions()),
        childOf(singleItem(QStringLiteral("PERSONAL_C3_5_1_FISH_FREQ"), QStringLiteral("C3.5.1"),
                           QStringLiteral("吃鱼频率"), lifeFrequencyOptions()),
                QStringLiteral("PERSONAL_C3_5_FISH")),
    };

    definition.sections = {c1, c2, c3};
    return definition;
}

namespace {

// 分级文字按 fields.csv v1.0.0 的 levels 顺序排列，0 分也有独立选项。
ScaleItem rating(const QString &prefix, const QString &section, int index,
                 const QString &label, const QStringList &levels)
{
    QList<ScaleOption> options;
    for (int i = 0; i < levels.size(); ++i) {
        options.append({QString::number(i), QStringLiteral("%1 分 · %2").arg(i).arg(levels.at(i)),
                        double(i), false});
    }
    return singleItem(prefix + QString::number(index), section + QString::number(index),
                      label, options);
}

} // namespace

ScaleDefinition hamdDefinition()
{
    ScaleDefinition d;
    d.code = QStringLiteral("HAMD");
    d.name = QStringLiteral("汉密尔顿抑郁量表（17 项）");
    d.shortName = QStringLiteral("HAMD");
    d.version = QStringLiteral("基线表 F9 · v1.0.0");
    d.instructions = QStringLiteral("由医务人员结合访谈与观察，按受访者近两周的表现独立评分。");
    d.hasTotal = true;
    d.totalCode = QStringLiteral("HAMD_TOTAL");
    d.totalMax = 52;
    ScaleSection section;
    section.title = QStringLiteral("抑郁症状评定");
    const auto add = [&](const QString &label, const QStringList &levels) {
        section.items.append(rating(QStringLiteral("HAMD_"), QStringLiteral("F9."),
                                    section.items.size() + 1, label, levels));
    };
    add("忧郁情绪", {"无", "问到才说", "自发表达忧郁", "表情音调中流露", "言行极著"});
    add("有罪感", {"无", "责备自己", "反复思考自己过失", "有罪恶妄想", "威胁幻觉"});
    add("自杀", {"无", "感生活没意义", "常想与死相关的事", "自杀念头", "有严重自杀行为"});
    add("入睡困难", {"无", "有时有", "每晚有"});
    add("睡眠不深", {"无", "轻度", "严重"});
    add("早醒", {"无", "醒后能睡", "醒后不能睡"});
    add("工作和兴趣", {"无", "问到才说", "自发表达兴趣减退", "活动少，效率降", "停止工作"});
    add("阻滞（缓慢）", {"无", "轻度缓慢", "明显缓慢", "交谈困难", "木僵"});
    add("激越", {"无", "有点心神不定", "明显心神不定", "不能静坐", "小动作多"});
    add("精神性焦虑", {"无", "问到才说", "自发表达", "表情音调中流露", "明显惊恐"});
    add("躯体性焦虑", {"无", "轻度", "中度", "重度", "影响生活"});
    add("胃肠道症状", {"无", "食欲减退", "需要用消化药"});
    add("全身症状", {"无", "疼痛或疲倦", "症状明显"});
    add("性症状", {"无", "性欲减退", "症状明显"});
    add("疑病", {"无", "过分关注身体", "反复考虑健康问题", "有疑病妄想", "同时有幻觉"});
    add("体重减轻", {"无", "可能有", "肯定有"});
    add("自知力", {"无", "承认有病", "否认有病"});
    d.sections.append(section);
    return d;
}

ScaleDefinition hamaDefinition()
{
    ScaleDefinition d;
    d.code = QStringLiteral("HAMA");
    d.name = QStringLiteral("汉密尔顿焦虑量表（14 项）");
    d.shortName = QStringLiteral("HAMA");
    d.version = QStringLiteral("基线表 F10 · v1.0.0");
    d.instructions = QStringLiteral("由医务人员逐项评定。最后一项根据会谈时的行为表现评分。");
    d.hasTotal = true;
    d.totalCode = QStringLiteral("HAMA_TOTAL");
    d.totalMax = 56;
    ScaleSection section;
    section.title = QStringLiteral("焦虑症状评定");
    const QStringList levels = {"无", "症状轻微", "有肯定症状但不影响生活与活动",
                                "症状重需加处理", "症状极重严重影响生活"};
    const QList<QPair<QString, QString>> items = {
        {"焦虑心境", "担心、担忧，感到有最坏的事要发生，容易激惹"},
        {"紧张", "紧张感、易疲劳、不能放松、易哭、颤抖、感到不安"},
        {"害怕", "害怕黑暗、陌生人、独处、动物、乘车或旅行及人多的场合"},
        {"失眠", "难以入睡、易醒、睡得不深、多梦、夜惊、醒后疲劳感"},
        {"认知功能", "注意力不能集中、记忆力差"},
        {"抑郁心境", "丧失兴趣、对以往爱好缺乏快感、抑郁、早醒、昼重夜轻"},
        {"躯体性焦虑（肌肉系统）", "肌肉酸痛、活动不灵活、肌肉抽动、牙齿打颤、声音发颤"},
        {"躯体性焦虑（感觉系统）", "视物模糊、发冷发热、软弱无力感、浑身刺痛"},
        {"心血管系统症状", "心动过速、心悸、胸痛、血管跳动感、昏倒感、心搏脱漏"},
        {"呼吸系统症状", "胸闷、窒息感、叹息、呼吸困难"},
        {"胃肠道症状", "吞咽困难、嗳气、消化不良、肠动感、肠鸣、腹泻、体重减轻、便秘"},
        {"生殖泌尿系统症状", "尿意频数、尿急、停经、性冷淡、早泄、阳痿"},
        {"植物神经系统症状", "口干、潮红、苍白、易出汗、起鸡皮疙瘩、紧张性头痛、毛发竖起"},
        {"会谈时行为表现", "观察紧张、坐立不安、手抖、皱眉、肌张力高、叹息样呼吸及出汗等表现"},
    };
    for (int i = 0; i < items.size(); ++i) {
        auto item = rating(QStringLiteral("HAMA_"), QStringLiteral("F10."),
                           i + 1, items.at(i).first, levels);
        item.hint = items.at(i).second;
        section.items.append(item);
    }
    section.items.last().itemNo = QStringLiteral("F.14");
    d.sections.append(section);
    return d;
}

QList<ScaleDefinition> availableScales()
{
    return {scdq9Definition(), pastHistoryDefinition(), personalHistoryDefinition(),
            hamdDefinition(), hamaDefinition()};
}

} // namespace clinical
