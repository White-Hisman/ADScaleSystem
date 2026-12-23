/*!
 * SCD-Q9 量表自测执行器（D · 第四阶段交付物 2）。
 *
 * 读取 tests/data/scdq9_cases.json，逐例核对三件事：
 *   1. ScaleDefinition 的计分 / 必填校验 / 完整性；
 *   2. 一份不读取 ScaleOption 分值的独立参照算法（按字段编码判断题型）；
 *   3. ScaleFormWidget 装载同一批答案后的往返一致性与计分一致性。
 * 另外核对量表定义元数据，防止“待核”表述回归。
 *
 * 用法：ScaleFormSelfTest [用例文件路径] [--utf8 | --local]
 * 退出码：0 全部通过；1 存在失败；2 用例文件读取/解析失败。
 */

#include "ScaleDefinition.h"
#include "ScaleFormWidget.h"
#include "ScaleLibrary.h"

#include <QApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QStringConverter>
#include <QStringList>
#include <QTextStream>

#include <cmath>
#include <cstdio>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  define WIN32_LEAN_AND_MEAN
#  include <io.h>
#  include <windows.h>
#else
#  include <unistd.h>
#endif

#ifndef SCDQ9_CASES
#define SCDQ9_CASES "tests/data/scdq9_cases.json"
#endif

#ifndef PAST_HISTORY_CASES
#define PAST_HISTORY_CASES "tests/data/past_history_cases.json"
#endif

#ifndef PERSONAL_HISTORY_CASES
#define PERSONAL_HISTORY_CASES "tests/data/personal_history_cases.json"
#endif

using namespace clinical;

namespace {

enum class StdoutKind { Console, Pipe, File };

StdoutKind stdoutKind()
{
#ifdef Q_OS_WIN
    const DWORD type = GetFileType(GetStdHandle(STD_OUTPUT_HANDLE));
    if (type == FILE_TYPE_PIPE)
        return StdoutKind::Pipe;
    if (type == FILE_TYPE_DISK)
        return StdoutKind::File;
    return StdoutKind::Console;
#else
    return ::isatty(fileno(stdout)) ? StdoutKind::Console : StdoutKind::Pipe;
#endif
}

enum class OutputEncoding { Auto, Utf8, Local };
OutputEncoding g_requestedEncoding = OutputEncoding::Auto;
QString g_encodingName = QStringLiteral("UTF-8");

QTextStream &out()
{
    static QTextStream stream(stdout);
    static const bool ready = [] {
        bool useUtf8 = true;
#ifdef Q_OS_WIN
        const StdoutKind kind = stdoutKind();
        useUtf8 = (kind != StdoutKind::Pipe);
        if (kind == StdoutKind::Console)
            SetConsoleOutputCP(CP_UTF8);
#else
        Q_UNUSED(stdoutKind());
#endif
        if (g_requestedEncoding == OutputEncoding::Utf8)
            useUtf8 = true;
        else if (g_requestedEncoding == OutputEncoding::Local)
            useUtf8 = false;

        g_encodingName = useUtf8 ? QStringLiteral("UTF-8") : QStringLiteral("系统本地编码（GBK）");
        stream.setEncoding(useUtf8 ? QStringConverter::Utf8 : QStringConverter::System);
        return true;
    }();
    Q_UNUSED(ready)
    return stream;
}

bool isFrequencyItem(const QString &code)
{
    return code == QStringLiteral("SCD_Q9_4") || code == QStringLiteral("SCD_Q9_5")
           || code == QStringLiteral("SCD_Q9_7");
}

/*!
 * 独立计分参照：只用字段编码区分频率题与是非题，分值写死在测试里。
 * 这样 ScaleOption 分值被误改时，本参照不会跟着一起错。
 */
double oracleScore(const QString &code, const QString &answer)
{
    // 既往史等非计分量表不在此参照的范围内，统一记 0。
    if (!code.startsWith(QStringLiteral("SCD_Q9_")))
        return 0.0;
    if (isFrequencyItem(code)) {
        if (answer == QStringLiteral("1"))
            return 1.0;
        if (answer == QStringLiteral("2"))
            return 0.5;
        return 0.0; // “3”=从未；其他编码不记分，由校验层报错
    }
    return answer == QStringLiteral("1") ? 1.0 : 0.0;
}

double oracleTotal(const QVariantMap &answers)
{
    double sum = 0.0;
    for (auto it = answers.constBegin(); it != answers.constEnd(); ++it)
        sum += oracleScore(it.key(), it.value().toString());
    return sum;
}

QVariantMap answersFromJson(const QJsonObject &object)
{
    QVariantMap answers;
    for (auto it = object.begin(); it != object.end(); ++it) {
        // 数值题保留 double，与 QDoubleSpinBox 的回读类型一致；
        // 其余按字符串处理，保证“1”这类选项编码不被当成数值。
        if (it.value().isDouble())
            answers.insert(it.key(), it.value().toDouble());
        else
            answers.insert(it.key(), it.value().toString());
    }
    return answers;
}

bool approximatelyEqual(double a, double b)
{
    return std::fabs(a - b) < 1e-9;
}

struct Counters
{
    int passed = 0;
    int failed = 0;
};

void check(Counters *counters, bool ok, const QString &description)
{
    if (ok) {
        ++counters->passed;
        return;
    }
    ++counters->failed;
    out() << "       失败：" << description << "\n";
}

void runScdDefinitionChecks(const ScaleDefinition &definition, Counters *counters)
{
    out() << "定义元数据（SCD-Q9）\n";
    check(counters, definition.code == QStringLiteral("SCD_Q9"), "scale_code 应为 SCD_Q9");
    check(counters, definition.shortName == QStringLiteral("SCD-Q9"), "简称应为 SCD-Q9");
    check(counters, definition.allItems().size() == 9, "条目数应为 9");
    check(counters, definition.hasTotal, "应启用总分");
    check(counters, definition.totalCode == QStringLiteral("SCD_Q9_TOTAL"),
          "总分编码应为 SCD_Q9_TOTAL");
    check(counters, approximatelyEqual(definition.totalMax, 9.0), "总分上限应为 9");
    check(counters, !definition.scoreNote.contains(QStringLiteral("待核")),
          "scoreNote 不应残留“待核”表述（定稿 D4）");
    check(counters, definition.scoreNote.contains(QStringLiteral("D4")),
          "scoreNote 应标明依据定稿 D4");

    const QStringList frequencyCodes = {QStringLiteral("SCD_Q9_4"),
                                        QStringLiteral("SCD_Q9_5"),
                                        QStringLiteral("SCD_Q9_7")};
    for (const QString &code : frequencyCodes) {
        const ScaleItem *item = definition.findItem(code);
        check(counters, item != nullptr, code + " 应存在");
        if (!item)
            continue;
        check(counters, item->options.size() == 3, code + " 应有 3 个频率选项");
        const ScaleOption *often = item->option(QStringLiteral("1"));
        const ScaleOption *sometimes = item->option(QStringLiteral("2"));
        const ScaleOption *never = item->option(QStringLiteral("3"));
        check(counters, often && often->label == QStringLiteral("经常") && approximatelyEqual(often->score, 1.0),
              code + " 编码 1 应为“经常”记 1 分");
        check(counters, sometimes && sometimes->label == QStringLiteral("偶尔")
                            && approximatelyEqual(sometimes->score, 0.5),
              code + " 编码 2 应为“偶尔”记 0.5 分");
        check(counters, never && never->label == QStringLiteral("从未") && approximatelyEqual(never->score, 0.0),
              code + " 编码 3 应为“从未”记 0 分");
    }

    const ScaleItem *yesNo = definition.findItem(QStringLiteral("SCD_Q9_1"));
    check(counters, yesNo && yesNo->options.size() == 2, "D1 应有 2 个是非选项");
    const ScaleOption *yes = yesNo ? yesNo->option(QStringLiteral("1")) : nullptr;
    const ScaleOption *no = yesNo ? yesNo->option(QStringLiteral("2")) : nullptr;
    check(counters, yes && yes->label == QStringLiteral("是") && approximatelyEqual(yes->score, 1.0),
          "编码 1 应为“是”记 1 分");
    check(counters, no && no->label == QStringLiteral("否") && approximatelyEqual(no->score, 0.0),
          "编码 2 应为“否”记 0 分");

    const QList<ScaleDefinition> library = availableScales();
    check(counters, library.size() == 5 && library.first().code == QStringLiteral("SCD_Q9")
                       && library.at(1).code == QStringLiteral("PAST_HISTORY")
                       && library.at(2).code == QStringLiteral("PERSONAL_HISTORY"),
          "availableScales 应返回 SCD-Q9、既往史、个人史及两份情绪量表定义");
    out().flush();
}

void runPastHistoryDefinitionChecks(const ScaleDefinition &definition, Counters *counters)
{
    out() << "定义元数据（既往史）\n";
    check(counters, definition.code == QStringLiteral("PAST_HISTORY"), "scale_code 应为 PAST_HISTORY");
    check(counters, definition.sections.size() == 13, "应有 13 个分组（B1–B13）");
    check(counters, definition.allItems().size() == 52, "应有 52 个字段编码");
    check(counters, !definition.hasTotal, "既往史为病史采集，不应启用总分");
    double maxOptionScore = 0.0;
    for (const ScaleItem *item : definition.allItems()) {
        for (const ScaleOption &option : item->options) {
            if (std::fabs(option.score) > maxOptionScore)
                maxOptionScore = std::fabs(option.score);
        }
    }
    check(counters, maxOptionScore < 1e-9, "既往史所有选项分值应为 0（不计总分）");
    check(counters, !definition.scoreNote.contains(QStringLiteral("待核")),
          "scoreNote 不应残留“待核”表述");

    QStringList codes;
    int conditionalCount = 0;
    for (const ScaleItem *item : definition.allItems()) {
        codes.append(item->code);
        if (!item->visibleParent.isEmpty())
            ++conditionalCount;
    }
    codes.removeDuplicates();
    check(counters, codes.size() == 52, "52 个字段编码应互不重复");
    check(counters, conditionalCount == 39, "应有 39 个条件显示子项（B1–B12）");

    struct ParentSpec
    {
        const char *parent;
        int children;
    };
    const QList<ParentSpec> parents = {
        {"PAST_B1_CVD", 5},       {"PAST_B2_HTN", 5},          {"PAST_B3_DIABETES", 3},
        {"PAST_B4_CAD", 4},       {"PAST_B5_HYPERLIPID", 3},   {"PAST_B6_ANEMIA", 3},
        {"PAST_B7_CO", 3},        {"PAST_B8_ANESTHESIA", 3},   {"PAST_B9_THYROID", 4},
        {"PAST_B10_HEAD_INJURY", 3}, {"PAST_B11_DEMENTIA_FH", 2},
    };
    for (const ParentSpec &spec : parents) {
        const ScaleItem *parent = definition.findItem(QString::fromLatin1(spec.parent));
        check(counters, parent != nullptr, QStringLiteral("父项 %1 应存在").arg(spec.parent));
        check(counters, parent && parent->visibleParent.isEmpty() && parent->required,
              QStringLiteral("父项 %1 应无条件且必填").arg(spec.parent));
        int children = 0;
        for (const ScaleItem *item : definition.allItems()) {
            if (item->visibleParent == QString::fromLatin1(spec.parent))
                ++children;
        }
        check(counters, children == spec.children,
              QStringLiteral("父项 %1 应展开 %2 个子项，实际 %3")
                  .arg(spec.parent)
                  .arg(spec.children)
                  .arg(children));
    }

    // B6 子项题号保留原表 CB.1–CB.3（定稿 D2）
    const QList<QPair<QString, QString>> cbNumbers = {
        {QStringLiteral("PAST_B6_1_ANEMIA_YEARS"), QStringLiteral("CB.1")},
        {QStringLiteral("PAST_B6_2_ANEMIA_MED"), QStringLiteral("CB.2")},
        {QStringLiteral("PAST_B6_3_ANEMIA_STABLE"), QStringLiteral("CB.3")},
    };
    for (const auto &pair : cbNumbers) {
        const ScaleItem *item = definition.findItem(pair.first);
        check(counters, item && item->itemNo == pair.second,
              QStringLiteral("%1 的 itemNo 应为 %2").arg(pair.first, pair.second));
    }

    // B11 人数必须是数值题；B2.2/B2.4 血压必须是文本；B12 不是“是/否”题。
    const ScaleItem *firstDegree = definition.findItem(QStringLiteral("PAST_B11_1_FIRST_DEGREE_COUNT"));
    const ScaleItem *secondDegree = definition.findItem(QStringLiteral("PAST_B11_2_SECOND_DEGREE_COUNT"));
    check(counters, firstDegree && firstDegree->type == ScaleItemType::Number
                       && firstDegree->unit == QStringLiteral("人"),
          "B11.1 人数应为 Number 题（answer_num）");
    check(counters, secondDegree && secondDegree->type == ScaleItemType::Number
                       && secondDegree->unit == QStringLiteral("人"),
          "B11.2 人数应为 Number 题（answer_num）");
    for (const QString &code : {QStringLiteral("PAST_B2_2_MAX_BP"), QStringLiteral("PAST_B2_4_USUAL_BP")}) {
        const ScaleItem *item = definition.findItem(code);
        check(counters, item && item->type == ScaleItemType::Text,
              code + " 血压应为 Text 题（answer_text）");
    }
    const ScaleItem *mri = definition.findItem(QStringLiteral("PAST_B12_MRI_CONTRA"));
    check(counters, mri && mri->options.size() == 2 && mri->option(QStringLiteral("1"))
                              && mri->option(QStringLiteral("1"))->label == QStringLiteral("无")
                              && mri->option(QStringLiteral("2"))
                              && mri->option(QStringLiteral("2"))->label == QStringLiteral("有"),
          "B12 选项应为 1无 / 2有，不得复用是非题");
    check(counters, mri && !mri->required, "B12 应为可选");
    const ScaleItem *other = definition.findItem(QStringLiteral("PAST_B13_OTHER"));
    check(counters, other && other->type == ScaleItemType::Text && !other->required,
          "B13 应为可选文本题");
    out().flush();
}

void runPersonalHistoryDefinitionChecks(const ScaleDefinition &definition, Counters *counters)
{
    out() << "定义元数据（个人史）\n";
    check(counters, definition.code == QStringLiteral("PERSONAL_HISTORY"),
          "scale_code 应为 PERSONAL_HISTORY");
    check(counters, definition.sections.size() == 3, "应有 3 个分组（C1–C3）");
    check(counters, definition.allItems().size() == 21, "应有 21 个字段编码");
    check(counters, !definition.hasTotal, "个人史不计总分");
    double maxOptionScore = 0.0;
    int conditionalCount = 0;
    for (const ScaleItem *item : definition.allItems()) {
        if (!item->visibleParent.isEmpty())
            ++conditionalCount;
        for (const ScaleOption &option : item->options) {
            if (std::fabs(option.score) > maxOptionScore)
                maxOptionScore = std::fabs(option.score);
        }
    }
    check(counters, maxOptionScore < 1e-9, "个人史所有选项分值应为 0");
    check(counters, conditionalCount == 14, "应有 14 个条件子项（8 条规则）");

    struct ParentSpec
    {
        const char *parent;
        int children;
    };
    const QList<ParentSpec> parents = {
        {"PERSONAL_C1_SMOKING", 3},       {"PERSONAL_C1_3_QUIT_SMOKING", 1},
        {"PERSONAL_C2_ALCOHOL_HISTORY", 5}, {"PERSONAL_C2_3_QUIT_ALCOHOL", 1},
        {"PERSONAL_C3_2_DRINKS", 1},       {"PERSONAL_C3_3_TEA", 1},
        {"PERSONAL_C3_4_COFFEE", 1},       {"PERSONAL_C3_5_FISH", 1},
    };
    for (const ParentSpec &spec : parents) {
        const ScaleItem *parent = definition.findItem(QString::fromLatin1(spec.parent));
        check(counters, parent != nullptr, QStringLiteral("父项 %1 应存在").arg(spec.parent));
        int children = 0;
        for (const ScaleItem *item : definition.allItems()) {
            if (item->visibleParent == QString::fromLatin1(spec.parent))
                ++children;
        }
        check(counters, children == spec.children,
              QStringLiteral("父项 %1 应展开 %2 个子项，实际 %3")
                  .arg(spec.parent)
                  .arg(spec.children)
                  .arg(children));
    }

    check(counters, definition.findItem(QStringLiteral("PERSONAL_C1_SMOKING"))->required
                       && definition.findItem(QStringLiteral("PERSONAL_C2_ALCOHOL_HISTORY"))->required,
          "C1/C2 为必填建议");
    for (const QString &code : {QStringLiteral("PERSONAL_C3_1_DIET"),
                                QStringLiteral("PERSONAL_C3_2_DRINKS"),
                                QStringLiteral("PERSONAL_C3_3_TEA"),
                                QStringLiteral("PERSONAL_C3_4_COFFEE"),
                                QStringLiteral("PERSONAL_C3_5_FISH")}) {
        const ScaleItem *item = definition.findItem(code);
        check(counters, item && !item->required, code + " 应为可选");
    }

    const ScaleItem *frequency = definition.findItem(QStringLiteral("PERSONAL_C3_2_1_DRINK_FREQ"));
    check(counters, frequency && frequency->options.size() == 5, "C3.2.1 应有 5 档频率选项");
    check(counters, frequency && frequency->option(QStringLiteral("5"))
                       && frequency->option(QStringLiteral("5"))->label == QStringLiteral("从不"),
          "C3.2.1 编码 5 应为“从不”（定稿 D3）");
    check(counters, frequency && frequency->consistencyCode == QStringLiteral("5")
                       && !frequency->consistencyHint.isEmpty(),
          "C3.2.1 选“从不”应配置非阻断一致性提示");

    QVariantMap conflict;
    conflict.insert(QStringLiteral("PERSONAL_C1_SMOKING"), QStringLiteral("2"));
    conflict.insert(QStringLiteral("PERSONAL_C2_ALCOHOL_HISTORY"), QStringLiteral("2"));
    conflict.insert(QStringLiteral("PERSONAL_C3_2_DRINKS"), QStringLiteral("1"));
    conflict.insert(QStringLiteral("PERSONAL_C3_2_1_DRINK_FREQ"), QStringLiteral("5"));
    check(counters, definition.consistencyWarnings(conflict).size() == 1,
          "C3.2=是 且频率=从不 应产生 1 条非阻断提示");
    check(counters, definition.validate(conflict, true).isEmpty(),
          "一致性提示不应阻断提交");
    conflict.insert(QStringLiteral("PERSONAL_C3_2_DRINKS"), QStringLiteral("2"));
    check(counters, definition.consistencyWarnings(conflict).isEmpty(),
          "C3.2=否 时频率题隐藏，不应再提示");
    out().flush();
}

void runDefinitionChecks(const ScaleDefinition &definition, Counters *counters)
{
    if (definition.code == QStringLiteral("SCD_Q9"))
        runScdDefinitionChecks(definition, counters);
    else if (definition.code == QStringLiteral("PAST_HISTORY"))
        runPastHistoryDefinitionChecks(definition, counters);
    else
        runPersonalHistoryDefinitionChecks(definition, counters);
}

bool runCase(const QJsonObject &object, const ScaleDefinition &definition, Counters *counters)
{
    const QString id = object.value(QStringLiteral("id")).toString();
    const QJsonObject expect = object.value(QStringLiteral("expect")).toObject();
    const QVariantMap answers = answersFromJson(object.value(QStringLiteral("answers")).toObject());
    const double expectedTotal = expect.value(QStringLiteral("total")).toDouble();
    const int expectedErrors = expect.value(QStringLiteral("errorCount")).toInt();
    const int expectedDraftErrors = expect.value(QStringLiteral("draftErrorCount")).toInt();
    const bool expectedComplete = expect.value(QStringLiteral("complete")).toBool();
    const int expectedAnswered = expect.value(QStringLiteral("answeredCount")).toInt();

    out() << "[" << id << "] " << object.value(QStringLiteral("title")).toString() << "\n";

    const int before = counters->failed;

    // 定义层：计分、独立参照、校验、完整性。
    check(counters, approximatelyEqual(definition.totalScore(answers), expectedTotal), "总分与用例期望不一致");
    check(counters, approximatelyEqual(oracleTotal(answers), expectedTotal), "独立参照总分与用例期望不一致");
    check(counters, approximatelyEqual(definition.totalScore(answers), oracleTotal(answers)),
          "定义层计分与独立参照不一致");
    check(counters, definition.validate(answers, true).size() == expectedErrors,
          QStringLiteral("提交态校验条数期望 %1，实际 %2")
              .arg(expectedErrors)
              .arg(definition.validate(answers, true).size()));
    check(counters, definition.validate(answers, false).size() == expectedDraftErrors,
          QStringLiteral("草稿态校验条数期望 %1，实际 %2")
              .arg(expectedDraftErrors)
              .arg(definition.validate(answers, false).size()));
    const int expectedWarnings = expect.value(QStringLiteral("warningCount")).toInt(0);
    const QList<ScaleValidationIssue> warnings = definition.consistencyWarnings(answers);
    check(counters, warnings.size() == expectedWarnings,
          QStringLiteral("非阻断提示条数期望 %1，实际 %2").arg(expectedWarnings).arg(warnings.size()));
    const QJsonArray warningKeywords = expect.value(QStringLiteral("warningContains")).toArray();
    for (const QJsonValue &value : warningKeywords) {
        const QString keyword = value.toString();
        bool hit = false;
        for (const ScaleValidationIssue &warning : warnings) {
            if (warning.message.contains(keyword)) {
                hit = true;
                break;
            }
        }
        check(counters, hit, QStringLiteral("非阻断提示应包含“%1”").arg(keyword));
    }
    check(counters, definition.isComplete(answers) == expectedComplete, "完整性判定不一致");
    check(counters, definition.answeredCount(answers) == expectedAnswered,
          QStringLiteral("已答数期望 %1，实际 %2")
              .arg(expectedAnswered)
              .arg(definition.answeredCount(answers)));
    if (expect.contains(QStringLiteral("visibleCount"))) {
        const int expectedVisible = expect.value(QStringLiteral("visibleCount")).toInt();
        check(counters, definition.visibleCount(answers) == expectedVisible,
              QStringLiteral("可见题数期望 %1，实际 %2")
                  .arg(expectedVisible)
                  .arg(definition.visibleCount(answers)));
    }

    // 界面层：同一批答案装载后，计分与校验应与定义层一致。
    ScaleFormWidget form(definition);
    form.setAnswers(answers);
    const QVariantMap rendered = form.answers();
    check(counters, approximatelyEqual(form.totalScore(), expectedTotal), "渲染器总分与用例期望不一致");
    check(counters, form.isComplete() == definition.isComplete(rendered),
          "渲染器完整性与定义层不一致");
    check(counters, form.validate(true).size() == definition.validate(rendered, true).size(),
          "渲染器提交态校验条数与定义层不一致");
    check(counters, form.consistencyWarnings().size() == definition.consistencyWarnings(rendered).size(),
          "渲染器非阻断提示条数与定义层不一致");
    check(counters, !form.isDirty(), "以程序方式装载答案不应置脏标记");

    const bool roundTrip = expect.value(QStringLiteral("roundTrip")).toBool(true);
    if (roundTrip) {
        check(counters, rendered == answers, "渲染器往返结果应与输入一致");
    } else {
        const QJsonArray dropped = expect.value(QStringLiteral("droppedFromRenderer")).toArray();
        for (const QJsonValue &value : dropped) {
            const QString code = value.toString();
            check(counters, !rendered.contains(code), code + " 应被渲染器回退为未填写");
        }
        const int rendererAnswered = expect.value(QStringLiteral("rendererAnsweredCount"))
                                         .toInt(expectedAnswered);
        check(counters, form.answeredCount() == rendererAnswered,
              QStringLiteral("渲染器已答数期望 %1，实际 %2")
                  .arg(rendererAnswered)
                  .arg(form.answeredCount()));
    }

    if (counters->failed == before) {
        out() << "       通过\n";
        return true;
    }
    out().flush();
    return false;
}

/*!
 * 执行一个用例文件。scale 字段决定使用哪份量表定义；
 * 不传用例文件时，main 会依次执行 SCD-Q9 与既往史两套用例。
 * @return true 表示文件可读可解析；用例失败只体现在 counters 与 failedCases 中。
 */
bool runSuite(const QString &dataFile, Counters *counters, int *totalCases, int *failedCases)
{
    QFile file(dataFile);
    if (!file.open(QIODevice::ReadOnly)) {
        out() << "无法打开用例文件：" << dataFile << "\n";
        out().flush();
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        out() << "用例 JSON 解析失败（偏移 " << parseError.offset << "）："
              << parseError.errorString() << "\n";
        out().flush();
        return false;
    }

    const QJsonObject root = document.object();
    const QString scaleCode = root.value(QStringLiteral("scale")).toString(QStringLiteral("SCD_Q9"));
    ScaleDefinition definition;
    if (scaleCode == QStringLiteral("SCD_Q9"))
        definition = scdq9Definition();
    else if (scaleCode == QStringLiteral("PAST_HISTORY"))
        definition = pastHistoryDefinition();
    else if (scaleCode == QStringLiteral("PERSONAL_HISTORY"))
        definition = personalHistoryDefinition();
    else {
        out() << "用例文件声明了未知的 scale：" << scaleCode << "\n";
        out().flush();
        return false;
    }

    const QJsonArray cases = root.value(QStringLiteral("cases")).toArray();
    if (cases.isEmpty()) {
        out() << "用例文件中没有 cases 数组：" << dataFile << "\n";
        out().flush();
        return false;
    }

    out() << "量表自测执行器：" << definition.name << "\n"
          << "用例文件：" << dataFile << "\n"
          << "用例数：" << cases.size() << "（输出编码：" << g_encodingName << "）\n\n";
    out().flush();

    runDefinitionChecks(definition, counters);
    out() << "\n用例执行\n";
    int failed = 0;
    for (int i = 0; i < cases.size(); ++i) {
        if (!runCase(cases.at(i).toObject(), definition, counters))
            ++failed;
    }
    *totalCases += cases.size();
    *failedCases += failed;

    out() << "\n本套 " << cases.size() << " 例：通过 " << (cases.size() - failed)
          << "，失败 " << failed << "\n";
    out().flush();
    return true;
}

} // namespace

int main(int argc, char *argv[])
{
    // 先解析参数再构造 QApplication，保证 out() 首次使用时编码已确定。
    QStringList positional;
    for (int i = 1; i < argc; ++i) {
        const QString arg = QString::fromLocal8Bit(argv[i]);
        if (arg == QLatin1String("--utf8")) {
            g_requestedEncoding = OutputEncoding::Utf8;
        } else if (arg == QLatin1String("--local")) {
            g_requestedEncoding = OutputEncoding::Local;
        } else if (arg == QLatin1String("--help") || arg == QLatin1String("-h")) {
            std::fputs("用法: ScaleFormSelfTest [用例文件] [--utf8|--local]\n"
                       "  --utf8   强制 UTF-8 输出\n"
                       "  --local  强制系统本地编码（GBK）\n",
                       stdout);
            return 0;
        } else {
            positional.append(arg);
        }
    }

    QApplication app(argc, argv);

    Counters counters;
    int totalCases = 0;
    int failedCases = 0;
    if (!positional.isEmpty()) {
        if (!runSuite(positional.first(), &counters, &totalCases, &failedCases))
            return 2;
    } else {
        if (!runSuite(QStringLiteral(SCDQ9_CASES), &counters, &totalCases, &failedCases))
            return 2;
        if (!runSuite(QStringLiteral(PAST_HISTORY_CASES), &counters, &totalCases, &failedCases))
            return 2;
        if (!runSuite(QStringLiteral(PERSONAL_HISTORY_CASES), &counters, &totalCases, &failedCases))
            return 2;
    }

    out() << "\n总计 " << totalCases << " 例：通过 " << (totalCases - failedCases)
          << "，失败 " << failedCases << "；断言通过 " << counters.passed
          << "，失败 " << counters.failed << "\n";
    out().flush();

    return counters.failed == 0 ? 0 : 1;
}
