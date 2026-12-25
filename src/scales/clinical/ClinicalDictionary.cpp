#include "ClinicalDictionary.h"
#include "scaleform/ScaleLibrary.h"
#include "ui/forms/AnswerValue.h"

#include <QFile>

namespace clinical {
namespace {
const QHash<QString, QString> pages = {
    {"GENERAL", "baseline_profile"}, {"PAST_HISTORY", "baseline_profile"},
    {"PERSONAL_HISTORY", "baseline_profile"}, {"SCD_Q9", "scd_q9"},
    {"HAMD", "hamd17"}, {"HAMA", "hama14"}, {"GDS", "gds15"},
    {"SCENARIO", "scenario"}, {"EXAM_DIAGNOSIS", "exam_diagnosis"},
    {"PRESENT_ILLNESS", "present_illness"}, {"STRUCTURED_INTERVIEW", "structured_interview"}
};

const QHash<QString, QString> examParents = {
    {"i1_1", "i1"}, {"i1_1_2", "i1_1"}, {"i1_1_3", "i1_1"},
    {"i1_2_2", "i1"}, {"i1_2_2_1", "i1_2_2"}, {"i1_2_2_2", "i1_2_2"},
    {"i1_2_3", "i1"}, {"i1_2_3_location", "i1_2_3"},
    {"i2_result", "i2"}, {"i3_result", "i3"}, {"i6_result", "i6"},
    {"plasma_result", "plasma"}
};

// 基线原表第 31–32 页。题号按原件保留，认知部分没有第 2 题。
const QHash<QString, QString> stories = {
    {"cognitive_1.severity", "在过去一个月内，张亮在看电视、阅读杂志、打牌或下棋时都能集中注意力。但是每周都有一次会忘记把钥匙或眼镜放在哪里，但每次都能在 5 分钟之内找到。"},
    {"cognitive_3.severity", "刘军喜欢照着菜谱学做新菜，但做菜时经常做错。他/她经常要回去再读好几遍才能学会这个菜的做法。"},
    {"cognitive_4.severity", "在过去一个月内，李伟集中注意力的时间每次不超过 15 分钟，别人跟他/她说话的时候他很难专心去听。每次他要做一件事的时候，都做不完，常常忘记自己要做的是什么，不过当他认识新的人的时候，能记住人家的名字。"},
    {"emotional_1.severity", "唐静喜欢她的工作，也有不少朋友，一般来说对自己的生活感到满意。但是每隔三个星期，她就会有一两天感到郁闷，对她平时喜欢的事物丧失兴趣。这种情况并不妨碍她继续做日常活动。"},
    {"emotional_2.severity", "在过去一个月内，李峰感到紧张和焦虑，对未来很悲观。但是，当与别人在一起的时候，或者做一些真正令他感兴趣的事情时，心情会好一些。而当他一个人呆着的时候，他会感到自己毫无价值，很空虚。"},
    {"emotional_3.severity", "在过去一个月内，郑波在大多数时候都会感到抑郁。他经常哭，并对未来没有希望，觉得自己已经成为别人的负担，而死是他最好的选择。"}
};
}

const ClinicalDictionary &ClinicalDictionary::instance()
{
    static const ClinicalDictionary dict;
    return dict;
}

QString ClinicalDictionary::local(const QString &scale, const QString &path) const
{
    return m_codes.value(scale + "/" + path);
}

QString ClinicalDictionary::publicScale(const QString &page) const
{
    return pages.value(page);
}

const ScaleDefinition *ClinicalDictionary::definition(const QString &page) const
{
    for (const auto &form : forms)
        if (form.code == page)
            return &form;
    return nullptr;
}

ClinicalDictionary::ClinicalDictionary()
{
    if (!fields.loadFromFile(":/dict/fields.csv", &error))
        return;
    QFile file(":/dict/field_mapping.csv");
    if (!file.open(QIODevice::ReadOnly)) {
        error = "无法读取临床字段映射表";
        return;
    }
    const auto records = FieldDictionary::parseCsv(file.readAll());
    for (const auto &row : records) {
        if (row.size() < 10 || !pages.values().contains(row[0]))
            continue;
        const auto key = row[0] + "/" + row[2];
        const auto *spec = fields.field(row[0], row[2]);
        if (!spec || row[8].isEmpty() || row[9].isEmpty() || m_codes.contains(key)
            || spec->purpose != row[4] || spec->valueType != row[5] || spec->core != (row[6] == "1")) {
            error = "请核对临床字段映射：" + key;
            return;
        }
        m_codes.insert(key, row[8]);
    }
    for (const QString &scale : pages) {
        for (const auto &spec : fields.fieldsOf(scale)) {
            if (local(scale, spec.fieldCode).isEmpty()) {
                error = "缺少临床字段映射：" + scale + "/" + spec.fieldCode;
                return;
            }
        }
    }
    forms = {pastHistoryDefinition(), personalHistoryDefinition(), scdq9Definition(),
             hamdDefinition(), hamaDefinition(), build("GDS", "GDS-15"),
             build("SCENARIO", "情景选择题"), build("EXAM_DIAGNOSIS", "检查与诊断"),
             build("PRESENT_ILLNESS", "现病史"), build("STRUCTURED_INTERVIEW", "结构性访谈")};
}

ScaleDefinition ClinicalDictionary::build(const QString &page, const QString &title) const
{
    ScaleDefinition d;
    d.code = page;
    const auto scale = publicScale(page);
    d.version = "v1.0.0";
    d.shortName = title;
    d.name = fields.scaleTitle(scale);
    d.instructions = "只记录已采集的答案。文本请去除姓名、证件号码及联系方式。";
    if (page == "PRESENT_ILLNESS")
        d.description = "主诉、认知障碍表现和精神行为症状至少记录一项。";
    if (page == "STRUCTURED_INTERVIEW")
        d.description = "请至少记录记忆力、语言与找词困难中的一项。选择“是”后填写该项追问。";
    if (page == "EXAM_DIAGNOSIS")
        d.description = "G1、G2、J 至少记录一项。未查请选择“未查”，未采集时保留空白。";
    if (page == "GDS") {
        d.hasTotal = true;
        d.totalMax = 15;
        d.totalCode = "GDS_TOTAL";
        d.instructions = "按受访者的实际回答逐题记录。15 题答完后计算总分。";
        d.scoreNote = "第 1、5、7、11、13 题答否计 1 分，其余题答是计 1 分。";
    } else if (page == "SCENARIO") {
        d.instructions = "请逐段阅读情景，再选择主人公遇到困难的程度。";
    } else if (page == "EXAM_DIAGNOSIS") {
        d.instructions = "化验检查按近 1 年结果填写。诊断照录医生意见，预计随访时间按原表填写。自由文本请去除姓名、证件号码及联系方式。";
    }
    for (const auto &f : fields.fieldsOf(scale)) {
        if (f.purpose == "derived")
            continue;
        const QString path = f.fieldCode;
        ScaleItem i;
        i.code = local(scale, path);
        i.itemNo = f.sourceNo;
        i.text = f.label;
        i.unit = f.unit;
        i.type = f.valueType == "text" ? ScaleItemType::Text
               : f.valueType == "number" ? ScaleItemType::Number
               : f.valueType == "date" ? ScaleItemType::Date : ScaleItemType::SingleChoice;
        i.hasRange = i.type == ScaleItemType::Number;
        i.minimum = f.minimum;
        i.maximum = f.hasMaximum ? f.maximum : 1000000;
        i.decimals = qMax(0, f.decimals);
        i.required = d.hasTotal || page == "SCENARIO";
        if (f.core && !i.required)
            d.coreItems.append(i.code);
        for (const auto &opt : f.options) {
            ScaleOption o{opt.code, opt.meaning};
            if (page == "GDS") {
                const bool reversed = QList<int>{1, 5, 7, 11, 13}.contains(f.sourceNo.toInt());
                o.score = opt.code == (reversed ? "0" : "1") ? 1 : 0;
            }
            i.options.append(o);
        }
        auto when = [&](const QString &parent, QStringList values = {"1"}) {
            i.visibleParent = local(scale, parent);
            i.visibleValues = values;
        };
        QString section = title;
        if (page == "SCENARIO") {
            section = path.startsWith("cognitive") ? "认知情景" : "情绪情景";
            i.text = stories.value(path) + f.label.section(" / ", -1);
        } else if (page == "EXAM_DIAGNOSIS") {
            section = path.startsWith("g") ? "G  化验检查" :
                      path == "j" || path == "k_date" ? "J / K  诊断及预计随访" : "I  生物标记物";
            if (examParents.contains(path)) {
                when(examParents.value(path));
                i.required = path != "i6_result" && path != "plasma_result";
            }
            if (path == "plasma_result")
                i.hint = "如已知，请照录报告中的数值和单位。";
        } else if (page == "STRUCTURED_INTERVIEW") {
            const auto domain = path.section('.', 0, 0);
            const auto part = path.section('.', 1);
            section = path.startsWith("initial_") ? "受访者初答 · 与以往相比是否下降"
                    : path.startsWith("patient_") ? "受访者访谈"
                    : path.startsWith("informant_") ? "知情者观察" : "附加信息";
            if (path == "informant_status") {
                // 有知情者时只写关系与实际观察，不生成字典之外的状态码。
                i.options.prepend({"provided", "有知情者提供信息"});
            } else if (path == "informant_relation_other") {
                when("informant_relation", {"other"});
                i.required = true;
            } else if (path == "informant_relation" || (domain.startsWith("informant_") && part == "decline")) {
                when("informant_status", {"provided"});
                i.required = path == "informant_relation";
            } else if (!part.isEmpty() && part != "decline") {
                when(domain + ".decline");
            }
        }
        if (!i.required && !f.hasMissingOption() && path != "informant_status") {
            for (auto state : explicitMissingStates())
                i.missingOptions.append({answerStateCode(state), answerStateLabel(state)});
        }
        if (d.sections.isEmpty() || d.sections.last().title != section)
            d.sections.append(ScaleSection{section, {}, {}});
        d.sections.last().items.append(i);
    }
    return d;
}
} // namespace clinical
