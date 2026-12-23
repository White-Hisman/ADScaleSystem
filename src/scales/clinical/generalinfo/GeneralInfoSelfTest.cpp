/*!
 * 一般资料页面测试数据执行器（D · 第三阶段交付物 3）。
 *
 * 读取 tests/data/general_info_cases.json，逐例执行：
 *   1. 用用例的 fields 预置数据源（内存 Mock）；
 *   2. 页面 setContext + load，检查加载结果与脏标记；
 *   3. 调 validationMessages(true) 核对错误条数与关键字；
 *   4. 调 submit() 核对是否放行；
 *   5. 放行时从数据源重读，核对每个期望落库值与不应出现的编码；
 *   6. ageFromBirth 为 true 时，用独立算法由出生日期推算年龄，与页面结果比对；
 *   7. 跑一组固定日期的年龄边界断言（含 2 月 29 日生日），不依赖运行日期。
 *
 * 用法：GeneralInfoSelfTest [用例文件路径] [--utf8 | --local]
 *   --utf8   强制 UTF-8 输出（在 Git Bash 里管道转发时用）
 *   --local  强制系统本地编码（简体中文 Windows 为 GBK）
 *   不加参数时自动判断：控制台/文件用 UTF-8，管道用本地编码（Qt Creator 需要）。
 * 退出码：0 全部通过；1 存在失败；2 用例文件读取/解析失败。
 */

#include "GeneralInfoData.h"
#include "GeneralInfoPage.h"
#include "MockGeneralInfoRepository.h"

#include <QApplication>
#include <QDate>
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
#include <optional>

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

#ifndef GENERALINFO_CASES
#define GENERALINFO_CASES "tests/data/general_info_cases.json"
#endif

using namespace clinical;

namespace {

enum class StdoutKind { Console, Pipe, File };

//! 区分“终端 / 管道 / 文件”三种标准输出，三者需要的编码不同。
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

/*!
 * 中文输出的编码按去向分开处理，否则在 IDE 里必然乱码：
 *   - 控制台（Git Bash / cmd）：切到 UTF-8 代码页后输出 UTF-8；
 *   - Qt Creator 的“应用程序输出”：它按系统 ANSI 代码页（简体中文为 GBK）解码，
 *     因此这里必须输出本地编码，输出 UTF-8 就会整屏乱码；
 *   - 重定向到文件：固定 UTF-8，便于用编辑器或 Python 读取。
 *
 * 命令行可用 --utf8 / --local 强制指定，覆盖自动判断。
 */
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
        useUtf8 = (kind != StdoutKind::Pipe); // 管道默认按本地编码，供 Qt Creator 解码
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

QString describe(const QVariant &value)
{
    return value.isValid() ? QStringLiteral("“%1”").arg(value.toString())
                           : QStringLiteral("<不存在>");
}

QVariant jsonToVariant(const QJsonValue &value)
{
    if (value.isBool())
        return value.toBool() ? 1 : 0;
    if (value.isDouble()) {
        const double number = value.toDouble();
        if (number == std::floor(number) && std::fabs(number) < 1e15)
            return static_cast<int>(number);
        return number;
    }
    return value.toString();
}

QVariantMap fieldsFromJson(const QJsonObject &object)
{
    QVariantMap fields;
    for (auto it = object.begin(); it != object.end(); ++it)
        fields.insert(it.key(), jsonToVariant(it.value()));
    return fields;
}

bool valueMatches(const QVariant &actual, const QJsonValue &expected)
{
    if (!actual.isValid())
        return false;
    if (expected.isDouble())
        return std::fabs(actual.toDouble() - expected.toDouble()) < 1e-6;
    return actual.toString() == expected.toString();
}

/*!
 * 与页面实现相互独立的年龄推算：把生日的“月/日”折算成 MMDD 整数后比较。
 *
 * 口径与页面一致：当年生日未到就减 1，且 2 月 29 日出生者在平年按 3 月 1 日满岁。
 * 这里刻意不用 QDate::addYears()——它会把 2 月 29 日折算成 2 月 28 日，
 * 与页面口径差一天，用它做参照会在闰日用例上给出错误期望。
 */
int ageByMonthDay(const QDate &birth, const QDate &today)
{
    if (!birth.isValid() || !today.isValid() || birth > today)
        return -1;
    const int birthKey = birth.month() * 100 + birth.day();
    const int todayKey = today.month() * 100 + today.day();
    return today.year() - birth.year() - (todayKey < birthKey ? 1 : 0);
}

/*!
 * 年龄边界固定用例（含闰日回归）。
 *
 * 这里把“今天”写死，所以结果不随运行日期变化。闰日生日的问题只在
 * 每年 1 月 1 日至 2 月 27 日之间暴露，靠 JSON 用例按当天推算抓不到，
 * 因此单列一组固定日期断言。
 */
void runAgeBoundaries(int *passed, int *failed)
{
    struct Row
    {
        const char *id;
        QDate birth;
        QDate today;
        std::optional<int> expected;
        QString title;
    };

    const QList<Row> rows = {
        {"AGE-01", QDate(1952, 2, 29), QDate(2026, 2, 1), 73,
         QStringLiteral("闰日生日：平年生日之前（旧实现误算为 74）")},
        {"AGE-02", QDate(1952, 2, 29), QDate(2026, 2, 27), 73,
         QStringLiteral("闰日生日：平年满岁日前一天")},
        {"AGE-03", QDate(1952, 2, 29), QDate(2026, 2, 28), 73,
         QStringLiteral("闰日生日：平年 2 月 28 日仍未满岁（与患者列表口径一致）")},
        {"AGE-04", QDate(1952, 2, 29), QDate(2026, 3, 1), 74,
         QStringLiteral("闰日生日：平年 3 月 1 日满岁")},
        {"AGE-05", QDate(1952, 2, 29), QDate(2024, 2, 28), 71,
         QStringLiteral("闰日生日：闰年生日前一天")},
        {"AGE-06", QDate(1952, 2, 29), QDate(2024, 2, 29), 72,
         QStringLiteral("闰日生日：闰年生日当天满岁")},
        {"AGE-07", QDate(2000, 2, 29), QDate(2025, 2, 28), 24,
         QStringLiteral("世纪闰日生日：平年 2 月 28 日仍未满岁")},
        {"AGE-08", QDate(1990, 6, 15), QDate(2026, 6, 14), 35,
         QStringLiteral("普通生日：生日前一天")},
        {"AGE-09", QDate(1990, 6, 15), QDate(2026, 6, 15), 36,
         QStringLiteral("普通生日：生日当天满岁")},
        {"AGE-10", QDate(2026, 12, 7), QDate(2026, 12, 7), 0,
         QStringLiteral("出生当天，年龄 0")},
        {"AGE-11", QDate(2026, 12, 8), QDate(2026, 12, 7), std::nullopt,
         QStringLiteral("出生日期晚于基准日期，应不计算")},
        {"AGE-12", QDate(), QDate(2026, 12, 7), std::nullopt,
         QStringLiteral("出生日期未填，应不计算")},
        {"AGE-13", QDate(2000, 2, 29), QDate(2025, 3, 1), 25,
         QStringLiteral("世纪闰日生日：平年 3 月 1 日满岁")},
    };

    out() << "年龄边界（固定日期，不随运行日期变化）\n";
    for (const Row &row : rows) {
        GeneralInfoData data;
        data.birthDate = row.birth;
        const std::optional<int> actual = data.age(row.today);
        const QString expectedText = row.expected.has_value() ? QString::number(*row.expected)
                                                             : QStringLiteral("<未计算>");
        const QString actualText = actual.has_value() ? QString::number(*actual)
                                                      : QStringLiteral("<未计算>");
        const QString birthText = row.birth.isValid() ? row.birth.toString(Qt::ISODate)
                                                      : QStringLiteral("<未填>");

        out() << "[" << row.id << "] " << row.title << "\n"
              << "       出生 " << birthText << "，基准 " << row.today.toString(Qt::ISODate)
              << "，期望 " << expectedText << "，实际 " << actualText << "\n";
        if (actual == row.expected) {
            out() << "       通过\n";
            ++*passed;
        } else {
            out() << "       失败 1 项\n";
            ++*failed;
        }
    }
    out().flush();
}

class CaseRunner
{
public:
    bool run(const QJsonObject &object, int index)
    {
        m_failures = 0;
        m_messages.clear();

        const QString id = object.value(QStringLiteral("id")).toString();
        out() << "[" << id << "] " << object.value(QStringLiteral("title")).toString() << "\n";

        const QJsonObject expect = object.value(QStringLiteral("expect")).toObject();
        const int patientId = 1000 + index;

        GeneralInfoData seed =
            GeneralInfoData::fromFieldMap(fieldsFromJson(object.value(QStringLiteral("fields")).toObject()));
        seed.patientId = patientId;

        MockGeneralInfoRepository repository;
        QString error;
        if (!repository.saveDraft(&seed, &error)) {
            fail(QStringLiteral("预置数据失败：%1").arg(error));
            return flush(id);
        }

        GeneralInfoPage page(&repository);
        page.setContext(patientId, -1);
        check(page.load(), QStringLiteral("load() 应成功"));
        check(!page.isDirty(), QStringLiteral("load() 后不应有未保存标记"));

        const QStringList messages = page.validationMessages(true);
        checkMessages(messages, expect);
        checkSubmit(page, expect, repository, patientId);

        return flush(id);
    }

private:
    void check(bool ok, const QString &what)
    {
        if (!ok)
            fail(QStringLiteral("未通过：%1").arg(what));
    }

    void fail(const QString &message)
    {
        ++m_failures;
        m_messages.append(message);
    }

    void checkMessages(const QStringList &messages, const QJsonObject &expect)
    {
        if (expect.contains(QStringLiteral("errorCount"))) {
            const int expectedCount = expect.value(QStringLiteral("errorCount")).toInt();
            check(messages.size() == expectedCount,
                  QStringLiteral("校验条数 期望 %1 条，实际 %2 条（%3）")
                      .arg(expectedCount)
                      .arg(messages.size())
                      .arg(messages.isEmpty() ? QStringLiteral("无错误")
                                              : messages.join(QStringLiteral("；"))));
        }

        const QJsonArray keywords = expect.value(QStringLiteral("errorContains")).toArray();
        for (const QJsonValue &value : keywords) {
            const QString keyword = value.toString();
            bool hit = false;
            for (const QString &message : messages) {
                if (message.contains(keyword)) {
                    hit = true;
                    break;
                }
            }
            check(hit, QStringLiteral("错误信息应包含“%1”").arg(keyword));
        }
    }

    void checkSubmit(GeneralInfoPage &page, const QJsonObject &expect,
                     MockGeneralInfoRepository &repository, int patientId)
    {
        const bool expectedSubmit = expect.value(QStringLiteral("submitOk")).toBool();
        const bool submitted = page.submit();
        check(submitted == expectedSubmit,
              QStringLiteral("submit() 期望%1，实际%2")
                  .arg(expectedSubmit ? QStringLiteral("放行") : QStringLiteral("被拒绝"),
                       submitted ? QStringLiteral("放行") : QStringLiteral("被拒绝")));

        if (!submitted)
            return;

        GeneralInfoData after;
        QString error;
        if (!repository.load(patientId, &after, &error)) {
            fail(QStringLiteral("提交后重读失败：%1").arg(error));
            return;
        }

        const QVariantMap saved = after.toFieldMap();

        const QJsonObject savedExpect = expect.value(QStringLiteral("saved")).toObject();
        for (auto it = savedExpect.begin(); it != savedExpect.end(); ++it) {
            const QVariant actual = saved.value(it.key());
            check(valueMatches(actual, it.value()),
                  QStringLiteral("%1 落库值 期望 “%2”，实际 %3")
                      .arg(it.key(), it.value().toVariant().toString(), describe(actual)));
        }

        const QJsonArray absent = expect.value(QStringLiteral("absent")).toArray();
        for (const QJsonValue &value : absent) {
            const QString code = value.toString();
            check(!saved.contains(code), QStringLiteral("%1 不应出现在落库结果中").arg(code));
        }

        if (expect.value(QStringLiteral("ageFromBirth")).toBool()) {
            const QDate birth = after.birthDate;
            check(birth.isValid(), QStringLiteral("ageFromBirth 用例必须提供有效的出生日期"));
            if (birth.isValid()) {
                const int expectedAge = ageByMonthDay(birth, QDate::currentDate());
                const std::optional<int> actualAge = page.data().age();
                check(actualAge == std::optional<int>(expectedAge),
                      QStringLiteral("A2 年龄 期望 %1（由 %2 推算），实际 %3")
                          .arg(expectedAge)
                          .arg(birth.toString(QStringLiteral("yyyy-MM-dd")))
                          .arg(actualAge.has_value() ? QString::number(*actualAge)
                                                     : QStringLiteral("<未计算>")));
            }
        }
    }

    bool flush(const QString &id)
    {
        out().flush();
        if (m_failures == 0) {
            out() << "       通过\n";
            return true;
        }
        for (const QString &message : m_messages)
            out() << "       - " << message << "\n";
        out() << "       失败 " << m_failures << " 项\n";
        out().flush();
        Q_UNUSED(id);
        return false;
    }

    int m_failures = 0;
    QStringList m_messages;
};

} // namespace

int main(int argc, char *argv[])
{
    // 先解析自己的参数，再构造 QApplication，保证 out() 首次使用时编码已定。
    QStringList positional;
    for (int i = 1; i < argc; ++i) {
        const QString arg = QString::fromLocal8Bit(argv[i]);
        if (arg == QLatin1String("--utf8")) {
            g_requestedEncoding = OutputEncoding::Utf8;
        } else if (arg == QLatin1String("--local")) {
            g_requestedEncoding = OutputEncoding::Local;
        } else if (arg == QLatin1String("--help") || arg == QLatin1String("-h")) {
            std::fputs("用法: GeneralInfoSelfTest [用例文件] [--utf8|--local]\n"
                       "  --utf8   强制 UTF-8 输出\n"
                       "  --local  强制系统本地编码（GBK）\n"
                       "  默认：控制台/文件 UTF-8；管道按本地编码（Qt Creator 输出面板需要）\n",
                       stdout);
            return 0;
        } else {
            positional.append(arg);
        }
    }

    QApplication app(argc, argv);

    QString dataFile = QStringLiteral(GENERALINFO_CASES);
    if (!positional.isEmpty())
        dataFile = positional.first();

    QFile file(dataFile);
    if (!file.open(QIODevice::ReadOnly)) {
        out() << "无法打开用例文件：" << dataFile << "\n";
        out().flush();
        return 2;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        out() << "用例 JSON 解析失败（偏移 " << parseError.offset << "）：" << parseError.errorString() << "\n";
        out().flush();
        return 2;
    }

    const QJsonArray cases = document.object().value(QStringLiteral("cases")).toArray();
    if (cases.isEmpty()) {
        out() << "用例文件中没有 cases 数组：" << dataFile << "\n";
        out().flush();
        return 2;
    }

    out() << "一般资料页面测试数据执行器\n"
          << "用例文件：" << dataFile << "\n"
          << "用例数：" << cases.size() << "（输出编码：" << g_encodingName << "）\n\n";
    out().flush();

    CaseRunner runner;
    int failed = 0;
    for (int i = 0; i < cases.size(); ++i) {
        if (!runner.run(cases.at(i).toObject(), i))
            ++failed;
    }

    out() << "\n";

    int agePassed = 0;
    int ageFailed = 0;
    runAgeBoundaries(&agePassed, &ageFailed);

    const int totalPassed = (cases.size() - failed) + agePassed;
    const int totalFailed = failed + ageFailed;
    out() << "\n";
    out() << "合计 " << cases.size() << " 例页面用例 + " << (agePassed + ageFailed)
          << " 项年龄边界：通过 " << totalPassed << "，失败 " << totalFailed << "\n";
    out().flush();

    return totalFailed == 0 ? 0 : 1;
}
