#include "AnswerValue.h"
#include "FieldSpec.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QTextStream>

namespace {

int g_passed = 0;
int g_failed = 0;
FieldDictionary g_dict;

QTextStream &out()
{
    static QTextStream stream(stdout);
    return stream;
}

void check(const QString &name, bool ok, const QString &detail = QString())
{
    if (ok) {
        ++g_passed;
        out() << "PASS  " << name << Qt::endl;
        return;
    }

    ++g_failed;
    out() << "FAIL  " << name;
    if (!detail.isEmpty())
        out() << "  [" << detail << "]";
    out() << Qt::endl;
}

void expectOk(const QString &name, const FieldSpec &spec, const FieldAnswer &answer)
{
    const ValidationFeedback feedback = validateAnswer(spec, answer);
    check(name, feedback.ok, feedback.message);
}

void expectFail(const QString &name, const FieldSpec &spec, const FieldAnswer &answer)
{
    const ValidationFeedback feedback = validateAnswer(spec, answer);
    check(name, !feedback.ok, QStringLiteral("未报错"));
}

FieldAnswer answered(AnswerState state, const QJsonValue &value = QJsonValue(),
                     const QString &optionCode = QString())
{
    FieldAnswer answer;
    answer.collected = true;
    answer.state = state;
    answer.value = value;
    answer.optionCode = optionCode;

    return answer;
}

FieldAnswer choiceAnswer(const QString &code)
{
    return answered(AnswerState::Answered, QJsonValue(code));
}

FieldAnswer choicesAnswer(const QStringList &codes)
{
    QJsonArray array;
    for (const QString &code : codes)
        array.append(code);

    return answered(AnswerState::Answered, array);
}

const FieldSpec &spec(const char *scale, const char *fieldCode)
{
    static FieldSpec fallback;
    const FieldSpec *found = g_dict.field(QString::fromLatin1(scale), QString::fromLatin1(fieldCode));
    if (!found) {
        out() << "FAIL  字段缺失 " << scale << " / " << fieldCode << Qt::endl;
        ++g_failed;
        return fallback;
    }

    return *found;
}

void testDictionary()
{
    out() << "== 字典解析 ==" << Qt::endl;
    check(QStringLiteral("字典：943 个字段"), g_dict.fieldCount() == 943, QString::number(g_dict.fieldCount()));
    check(QStringLiteral("字典：26 份表单"), g_dict.scaleCount() == 26, QString::number(g_dict.scaleCount()));
    check(QStringLiteral("字典：gds15 标题非空"), !g_dict.scaleTitle(QStringLiteral("gds15")).isEmpty());
    check(QStringLiteral("字典：gds15 共 31 字段"), g_dict.fieldsOf(QStringLiteral("gds15")).size() == 31,
          QString::number(g_dict.fieldsOf(QStringLiteral("gds15")).size()));

    const FieldSpec *q1 = g_dict.field(QStringLiteral("gds15"), QStringLiteral("q1"));
    check(QStringLiteral("字典：gds15.q1 存在"), q1 != nullptr);
    if (q1) {
        check(QStringLiteral("字典：gds15.q1 为单选"), q1->valueType == QStringLiteral("choice"));
        check(QStringLiteral("字典：gds15.q1 核心字段"), q1->core);
        check(QStringLiteral("字典：gds15.q1 两个选项"), q1->options.size() == 2);
        check(QStringLiteral("字典：gds15.q1 选项码 1/0"), q1->optionCodes() == QStringList({"1", "0"}));
        check(QStringLiteral("字典：gds15.q1 无缺失选项"), !q1->hasMissingOption());
    }

    const FieldSpec *ecog = g_dict.field(QStringLiteral("ecog"), QStringLiteral("q1"));
    check(QStringLiteral("字典：ecog.q1 含缺失选项 NA"),
          ecog && ecog->missingStateOfOption(QStringLiteral("NA")) == QStringLiteral("na"));

    const FieldSpec *a92 = g_dict.field(QStringLiteral("baseline_profile"), QStringLiteral("a9_2"));
    check(QStringLiteral("字典：a9_2 互斥项为 6"), a92 && a92->exclusive == QStringList({QStringLiteral("6")}));

    const FieldSpec *mocab = g_dict.field(QStringLiteral("mocab"), QStringLiteral("immediate[immediate_1].words"));
    check(QStringLiteral("字典：mocab 词语数组允空"), mocab && mocab->allowEmpty && mocab->isMultiValue());

    const FieldSpec *score = g_dict.field(QStringLiteral("gds15"), QStringLiteral("total"));
    check(QStringLiteral("字典：gds15.total 上界 15"),
          score && score->hasMaximum && qFuzzyCompare(score->maximum, 15.0));
    check(QStringLiteral("字典：gds15.total 小数位 0"), score && score->decimals == 0);
    check(QStringLiteral("字典：gds15.total 派生用途"), score && score->purpose == QStringLiteral("derived"));

    const FieldSpec *duration = g_dict.field(QStringLiteral("mocab"), QStringLiteral("timing.elapsed"));
    check(QStringLiteral("字典：mocab 总用时为 duration"), duration && duration->valueType == QStringLiteral("duration"));

    check(QStringLiteral("字典：core 字段共 66 个"), [&]() {
        int total = 0;
        for (const QString &code : g_dict.scaleCodes())
            total += g_dict.coreFields(code).size();
        return total == 66;
    }());
}

void testCsv()
{
    out() << "== CSV 解析 ==" << Qt::endl;
    const QStringList parsed = FieldDictionary::parseCsvLine(
        QStringLiteral("a,\"b,c\",\"d\"\"e\","));
    check(QStringLiteral("CSV：4 列"), parsed.size() == 4, QString::number(parsed.size()));
    check(QStringLiteral("CSV：保留逗号"), parsed.value(1) == QStringLiteral("b,c"), parsed.value(1));
    check(QStringLiteral("CSV：还原双引号"), parsed.value(2) == QStringLiteral("d\"e"), parsed.value(2));
    check(QStringLiteral("CSV：尾列空串"), parsed.value(3).isEmpty());

    const QVector<QStringList> rows = FieldDictionary::parseCsv(
        QByteArray("x,y\r\n\"1\n2\",3\r\n"));
    check(QStringLiteral("CSV：跨行引号合并为两行"), rows.size() == 2, QString::number(rows.size()));
    check(QStringLiteral("CSV：引号内换行保留"), rows.value(1).value(0) == QStringLiteral("1\n2"));
}

void testStates()
{
    out() << "== answer_state 与本地四态 ==" << Qt::endl;
    check(QStringLiteral("状态：共 13 种"), answerStateCodes().size() == 13, QString::number(answerStateCodes().size()));
    check(QStringLiteral("状态：显式缺失 12 种"), explicitMissingStates().size() == 12);

    bool ok = true;
    for (const QString &code : answerStateCodes()) {
        AnswerState state = AnswerState::Answered;
        if (!parseAnswerState(code, &state) || answerStateCode(state) != code)
            ok = false;
    }
    check(QStringLiteral("状态：码值与枚举往返一致"), ok);
    check(QStringLiteral("状态：非法码不解析"), !parseAnswerState(QStringLiteral("done")));
    check(QStringLiteral("状态：na 的标签"), answerStateLabel(AnswerState::Na) == QStringLiteral("NA / 无法评定"));

    check(QStringLiteral("本地四态：有效 → answered"),
          localStatusOf(AnswerState::Answered) == LocalAnswerStatus::Valid);
    check(QStringLiteral("本地四态：NA → 不适用"),
          localStatusOf(AnswerState::Na) == LocalAnswerStatus::NotApplicable);
    check(QStringLiteral("本地四态：未施测 → 未检查"),
          localStatusOf(AnswerState::NotTested) == LocalAnswerStatus::NotExamined);
    check(QStringLiteral("本地四态：拒答 → 未填写"),
          localStatusOf(AnswerState::Refused) == LocalAnswerStatus::Unfilled);
    check(QStringLiteral("本地四态：反向映射"),
          answerStateOfLocal(LocalAnswerStatus::NotApplicable) == AnswerState::NotApplicable);
}

void testChoice()
{
    out() << "== 单选 ==" << Qt::endl;
    const FieldSpec &q1 = spec("gds15", "q1");
    expectOk(QStringLiteral("单选：合法码 1"), q1, choiceAnswer(QStringLiteral("1")));
    expectOk(QStringLiteral("单选：合法码 0（0 分仍算已作答）"), q1, choiceAnswer(QStringLiteral("0")));
    expectFail(QStringLiteral("单选：非字典码"), q1, choiceAnswer(QStringLiteral("9")));
    expectFail(QStringLiteral("单选：写数字而非字符串"),
               q1, answered(AnswerState::Answered, QJsonValue(1)));
    expectFail(QStringLiteral("单选：已作答却带 option_code"), q1,
               answered(AnswerState::Answered, QJsonValue(QStringLiteral("1")), QStringLiteral("1")));

    const FieldSpec &ecog = spec("ecog", "q1");
    expectOk(QStringLiteral("单选：缺失选项写 na + option_code"), ecog,
             answered(AnswerState::Na, QJsonValue(), QStringLiteral("NA")));
    expectFail(QStringLiteral("单选：缺失选项却写 answered"), ecog, choiceAnswer(QStringLiteral("NA")));
    expectFail(QStringLiteral("单选：缺失状态写错"), ecog,
               answered(AnswerState::Refused, QJsonValue(), QStringLiteral("NA")));
    expectFail(QStringLiteral("单选：缺失却带取值"), ecog,
               answered(AnswerState::Na, QJsonValue(QStringLiteral("NA")), QStringLiteral("NA")));
}

void testChoices()
{
    out() << "== 多选 ==" << Qt::endl;
    const FieldSpec &words = spec("mocab", "immediate[immediate_1].words");
    check(QStringLiteral("多选：选项 5 个"), words.options.size() == 5, QString::number(words.options.size()));
    expectOk(QStringLiteral("多选：允许空数组"), words, choicesAnswer({}));
    expectOk(QStringLiteral("多选：字典顺序子集"), words, choicesAnswer({QStringLiteral("1"), QStringLiteral("2")}));
    expectOk(QStringLiteral("多选：单个选项"), words, choicesAnswer({QStringLiteral("3")}));
    expectFail(QStringLiteral("多选：顺序颠倒"), words,
               choicesAnswer({QStringLiteral("2"), QStringLiteral("1")}));
    expectFail(QStringLiteral("多选：重复项"), words,
               choicesAnswer({QStringLiteral("1"), QStringLiteral("1")}));
    expectFail(QStringLiteral("多选：非字典码"), words, choicesAnswer({QStringLiteral("99")}));
    expectFail(QStringLiteral("多选：写字符串而非数组"), words,
               answered(AnswerState::Answered, QJsonValue(QStringLiteral("1"))));

    const FieldSpec &a92 = spec("baseline_profile", "a9_2");
    expectFail(QStringLiteral("多选：不允许空数组"), a92, choicesAnswer({}));
    expectOk(QStringLiteral("多选：互斥项单独选中"), a92, choicesAnswer({QStringLiteral("6")}));
    expectFail(QStringLiteral("多选：互斥项与其他并存"), a92,
               choicesAnswer({QStringLiteral("1"), QStringLiteral("6")}));
    expectOk(QStringLiteral("多选：普通组合"), a92,
             choicesAnswer({QStringLiteral("1"), QStringLiteral("2")}));
}

void testNumber()
{
    out() << "== 数值 ==" << Qt::endl;
    const FieldSpec &total = spec("gds15", "total");
    expectOk(QStringLiteral("数值：0 分合法"), total, answered(AnswerState::Answered, QJsonValue(0)));
    expectOk(QStringLiteral("数值：上界 15 合法"), total, answered(AnswerState::Answered, QJsonValue(15)));
    expectFail(QStringLiteral("数值：越上界"), total, answered(AnswerState::Answered, QJsonValue(16)));
    expectFail(QStringLiteral("数值：负数越下界"), total, answered(AnswerState::Answered, QJsonValue(-1)));
    expectFail(QStringLiteral("数值：小数位超限"), total, answered(AnswerState::Answered, QJsonValue(1.5)));
    expectFail(QStringLiteral("数值：写字符串"), total,
               answered(AnswerState::Answered, QJsonValue(QStringLiteral("15"))));

    const FieldSpec &freetext = spec("mocab", "fruit_count");
    check(QStringLiteral("数值：fruit_count 无上界"), freetext.hasMinimum && !freetext.hasMaximum);
    expectOk(QStringLiteral("数值：无上界时大数合法"), freetext,
             answered(AnswerState::Answered, QJsonValue(88)));
}

void testDurationAndDate()
{
    out() << "== 时长、日期、时间 ==" << Qt::endl;
    const FieldSpec &elapsed = spec("mocab", "timing.elapsed");
    expectOk(QStringLiteral("时长：94 秒"), elapsed, answered(AnswerState::Answered, QJsonValue(94)));
    expectOk(QStringLiteral("时长：0 秒"), elapsed, answered(AnswerState::Answered, QJsonValue(0)));
    expectFail(QStringLiteral("时长：小数秒"), elapsed, answered(AnswerState::Answered, QJsonValue(1.5)));
    expectFail(QStringLiteral("时长：负数"), elapsed, answered(AnswerState::Answered, QJsonValue(-3)));

    const FieldSpec &startDate = spec("baseline_profile", "start_date");
    expectOk(QStringLiteral("日期：标准格式"), startDate,
             answered(AnswerState::Answered, QJsonValue(QStringLiteral("2026-12-01"))));
    expectFail(QStringLiteral("日期：非法日历日"), startDate,
               answered(AnswerState::Answered, QJsonValue(QStringLiteral("2026-02-30"))));
    expectFail(QStringLiteral("日期：斜杠格式"), startDate,
               answered(AnswerState::Answered, QJsonValue(QStringLiteral("2026/12/01"))));

    const FieldSpec &startAt = spec("mocab", "timing.started_at");
    expectOk(QStringLiteral("时间：09:30:00"), startAt,
             answered(AnswerState::Answered, QJsonValue(QStringLiteral("09:30:00"))));
    expectFail(QStringLiteral("时间：缺秒"), startAt,
               answered(AnswerState::Answered, QJsonValue(QStringLiteral("09:30"))));
    expectFail(QStringLiteral("时间：越界小时"), startAt,
               answered(AnswerState::Answered, QJsonValue(QStringLiteral("24:10:00"))));
}

void testTextAndTexts()
{
    out() << "== 文本与词语原答 ==" << Qt::endl;
    const FieldSpec &note = spec("mocab", "payment_errors");
    expectOk(QStringLiteral("文本：正常内容"), note,
             answered(AnswerState::Answered, QJsonValue(QStringLiteral("第二次找零错误"))));
    expectFail(QStringLiteral("文本：空白内容"), note,
               answered(AnswerState::Answered, QJsonValue(QStringLiteral("   "))));

    const FieldSpec &fruits = spec("mocab", "fruits[fruit_1].words");
    expectOk(QStringLiteral("词语：保留重复词"), fruits,
             choicesAnswer({QStringLiteral("苹果"), QStringLiteral("香蕉"), QStringLiteral("苹果")}));
    expectOk(QStringLiteral("词语：允许空数组"), fruits, choicesAnswer({}));
    expectFail(QStringLiteral("词语：含空白词"), fruits,
               choicesAnswer({QStringLiteral("苹果"), QStringLiteral(" ")}));
    expectFail(QStringLiteral("词语：非数组"), fruits,
             answered(AnswerState::Answered, QJsonValue(QStringLiteral("苹果"))));
}

void testJson()
{
    out() << "== JSON 落库形态 ==" << Qt::endl;
    check(QStringLiteral("JSON：单选写成带引号字符串"),
          choiceAnswer(QStringLiteral("01")).jsonText() == QStringLiteral("\"01\""),
          choiceAnswer(QStringLiteral("01")).jsonText());
    check(QStringLiteral("JSON：多选写成数组"),
          choicesAnswer({QStringLiteral("01"), QStringLiteral("03")}).jsonText() == QStringLiteral("[\"01\",\"03\"]"),
          choicesAnswer({QStringLiteral("01"), QStringLiteral("03")}).jsonText());
    check(QStringLiteral("JSON：整数不带小数点"),
          answered(AnswerState::Answered, QJsonValue(8)).jsonText() == QStringLiteral("8"),
          answered(AnswerState::Answered, QJsonValue(8)).jsonText());
    check(QStringLiteral("JSON：小数保留"),
          answered(AnswerState::Answered, QJsonValue(0.5)).jsonText() == QStringLiteral("0.5"),
          answered(AnswerState::Answered, QJsonValue(0.5)).jsonText());
    check(QStringLiteral("JSON：空数组写成 []"), choicesAnswer({}).jsonText() == QStringLiteral("[]"),
          choicesAnswer({}).jsonText());
    check(QStringLiteral("JSON：明确缺失无取值"),
          answered(AnswerState::Na, QJsonValue(), QStringLiteral("NA")).jsonText().isEmpty());
    check(QStringLiteral("JSON：未采集无取值"), FieldAnswer().jsonText().isEmpty());
    check(QStringLiteral("JSON：中文词语转义正确"),
          choicesAnswer({QStringLiteral("苹果")}).jsonText() == QStringLiteral("[\"苹果\"]"),
          choicesAnswer({QStringLiteral("苹果")}).jsonText());
}
void testSheet()
{
    out() << "== 答卷汇总 ==" << Qt::endl;
    ScaleAnswerSheet sheet(g_dict.fieldsOf(QStringLiteral("gds15")));
    check(QStringLiteral("答卷：载入 31 个字段"), sheet.count() == 31, QString::number(sheet.count()));
    check(QStringLiteral("答卷：初始未采集 31"), sheet.untouchedCount() == 31);

    for (int index = 0; index < 15; ++index) {
        const int at = sheet.indexOf(QStringLiteral("q%1").arg(index + 1));
        FieldAnswer answer = choiceAnswer(index % 2 == 0 ? QStringLiteral("0") : QStringLiteral("1"));
        answer.fieldCode = QStringLiteral("q%1").arg(index + 1);
        sheet.setAnswerAt(at, answer);
    }
    check(QStringLiteral("答卷：15 题已作答"), sheet.answeredCount() == 15, QString::number(sheet.answeredCount()));
    check(QStringLiteral("答卷：核心字段已覆盖"), sheet.hasCoreAnswer());

    const int q2 = sheet.indexOf(QStringLiteral("q2"));
    FieldAnswer refused;
    refused.collected = true;
    refused.state = AnswerState::Refused;
    sheet.setAnswerAt(q2, refused);
    check(QStringLiteral("答卷：明确缺失计数"), sheet.explicitMissingCount() == 1);
    check(QStringLiteral("答卷：未采集计数"), sheet.untouchedCount() == 16, QString::number(sheet.untouchedCount()));
    check(QStringLiteral("答卷：无校验错误"), sheet.invalidCount() == 0);

    ScaleResponseRow response;
    response.hospitalId = QStringLiteral("QDU-H001");
    response.responseId = QStringLiteral("R-001");
    response.patientId = QStringLiteral("AD2026-0001");
    response.scaleCode = QStringLiteral("gds15");
    response.assessmentDate = QStringLiteral("2026-12-01");

    const QVector<ScaleResultRow> rows = sheet.resultRows(response);
    check(QStringLiteral("答卷：明细 15 行（14 作答 + 1 缺失）"), rows.size() == 15, QString::number(rows.size()));

    bool refusedRowOk = false;
    bool answeredRowOk = false;
    for (const ScaleResultRow &row : rows) {
        if (row.fieldCode == QLatin1String("q1")) {
            answeredRowOk = row.answerState == QLatin1String("answered") && !row.valueIsNull()
                && row.purpose == QLatin1String("response") && row.valueType == QLatin1String("choice")
                && row.occurrenceKey == QLatin1String("default");
        }
        if (row.fieldCode == QLatin1String("q2")) {
            refusedRowOk = row.answerState == QLatin1String("refused") && row.valueIsNull()
                && row.optionCode.isEmpty();
        }
    }
    check(QStringLiteral("答卷：已作答行字段齐全"), answeredRowOk);
    check(QStringLiteral("答卷：缺失行取值为 NULL 且无 option_code"), refusedRowOk);

    sheet.clearAnswerAt(sheet.indexOf(QStringLiteral("q1")));
    check(QStringLiteral("答卷：清除后未采集"), sheet.untouchedCount() == 17, QString::number(sheet.untouchedCount()));

    ScaleAnswerSheet coreOnly(g_dict.coreFields(QStringLiteral("mocab")));
    check(QStringLiteral("答卷：MoCA-B 核心候选 2 个"),
          coreOnly.count() == 2, QString::number(coreOnly.count()));
    check(QStringLiteral("答卷：未覆盖核心字段"), !coreOnly.hasCoreAnswer());
}

void testRealDictionarySweep()
{
    out() << "== 真实字典抽样 ==" << Qt::endl;

    int choiceChecked = 0;
    int choiceFailed = 0;
    int missingChecked = 0;
    int missingFailed = 0;

    for (const QString &scale : g_dict.scaleCodes()) {
        for (const FieldSpec &field : g_dict.fieldsOf(scale)) {
            if (field.valueType == QLatin1String("choice")) {
                const QString code = field.optionCodes().value(0);
                if (!code.isEmpty() && field.missingStateOfOption(code).isEmpty()) {
                    ++choiceChecked;
                    if (!validateAnswer(field, choiceAnswer(code)).ok)
                        ++choiceFailed;
                }
            }

            for (const FieldOption &option : field.options) {
                if (!option.isMissing())
                    continue;

                AnswerState state = AnswerState::Na;
                if (!parseAnswerState(option.missingState, &state)) {
                    ++missingFailed;
                    continue;
                }

                ++missingChecked;
                const ValidationFeedback feedback = validateAnswer(
                    field, answered(state, QJsonValue(), option.code));
                if (!feedback.ok)
                    ++missingFailed;
            }
        }
    }

    check(QStringLiteral("抽样：单选字段首个普通选项全部可写（%1 个）").arg(choiceChecked),
          choiceFailed == 0, QString::number(choiceFailed));
    check(QStringLiteral("抽样：缺失选项全部可按字典状态写入（%1 个）").arg(missingChecked),
          missingFailed == 0, QString::number(missingFailed));
}

}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    const QString path = QStringLiteral(ADSCALE_DICT_CSV);
    QString error;
    const bool loaded = g_dict.loadFromFile(path, &error);
    check(QStringLiteral("字典：文件加载成功"), loaded, error);
    if (!loaded) {
        out() << "无法继续，字典文件：" << path << Qt::endl;
        return 1;
    }

    testDictionary();
    testCsv();
    testStates();
    testChoice();
    testChoices();
    testNumber();
    testDurationAndDate();
    testTextAndTexts();
    testJson();
    testSheet();
    testRealDictionarySweep();

    out() << Qt::endl
          << "合计 " << (g_passed + g_failed) << " 项：通过 " << g_passed << "，失败 " << g_failed << Qt::endl;

    return g_failed == 0 ? 0 : 1;
}
