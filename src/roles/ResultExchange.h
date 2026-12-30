#ifndef ADS_RESULTEXCHANGE_H
#define ADS_RESULTEXCHANGE_H

#include <QString>
#include <QStringList>
#include <QVector>

// v1.0.0 统一结果库答卷交换（A 的适配层，不改 B/C/D/E 源码）。
//
// 对应实践项目要求第 4、5 条：
//   4. 离线也可使用，数据保存在本地，上线后完成数据上传合并；
//   5. 多个医院使用，数据可方便地合并，以便进行分析。
//
// 交换粒度是「一份答卷」= scale_response 一行 + 其 scale_result 全部明细，
// 主键 (hospital_id, response_id) 由发布包 v1.0.0 统一定义，因此各医院、各设备
// 独立录入不会撞主键；汇总时按 revision 判定新旧，避免旧数据覆盖新数据。
//
// 导出的 .sql 包本身是合法 SQLite 脚本（含 PRAGMA foreign_keys = ON 与事务），
// 既能由本程序「导入并合并」，也能直接用 sqlite3 在空总库上执行。
class ResultExchange
{
public:
    struct SheetRow {
        QString hospitalId;
        QString responseId;
        QString patientId;
        QString scaleCode;
        QString assessmentDate;
        int revision = 1;
        int detailCount = 0;
        QString key() const { return hospitalId + QLatin1Char('|') + responseId; }
    };

    struct DetailRow {
        QString hospitalId;
        QString responseId;
        QString fieldCode;
        QString occurrenceKey;
        QString purpose;
        QString valueType;
        QString value;       // JSON 文本；valueNull 为 true 时表示 SQL NULL
        bool valueNull = true;
        QString answerState;
        QString optionCode;  // 为空表示 SQL NULL
    };

    struct PackageSheet {
        SheetRow sheet;
        QVector<DetailRow> details;
    };

    // 按医院 + 量表的汇总（用于「以便进行分析」）。
    struct SummaryRow {
        QString hospitalId;
        QString scaleCode;
        int sheets = 0;
        int details = 0;
    };

    struct Stats {
        int exportedSheets = 0;
        int exportedDetails = 0;
        int addedSheets = 0;
        int updatedSheets = 0;
        int unchangedSheets = 0;
        int conflictSheets = 0;
        int verifyIssues = 0;
        QStringList notes;
    };

    explicit ResultExchange(const QString &dbPath);

    // 列出本机统一结果表中的答卷（按医院、答卷编号排序）。
    static QVector<SheetRow> listSheets(const QString &dbPath, QString *err = nullptr);
    QVector<SheetRow> listSheets(QString *err = nullptr) const;

    // 读取某份答卷的逐题明细（scale_result），用于查看合并后的答案内容。
    static QVector<DetailRow> listDetails(const QString &hospitalId, const QString &responseId,
                                          QString *err = nullptr);
    // 按医院 + 量表汇总答卷数与明细数，用于多院数据合并后的分析。
    static QVector<SummaryRow> listSummary(const QString &dbPath, QString *err = nullptr);

    // 导出答卷包。selectedKeys 为空表示导出全部答卷；键格式见 SheetRow::key()。
    bool exportPackage(const QString &targetPath, const QStringList &selectedKeys,
                       Stats *stats, QString *err) const;

    // 解析并合并答卷包到当前库（按 revision 判定，冲突不覆盖本地）。
    bool importPackage(const QString &packagePath, Stats *stats, QString *err) const;

    // 用独立连接执行发布包 v1.0.0 的 scripts/verify-sqlite.sql 验收。
    // 验收脚本会建立临时表，必须在独立连接执行并在结束后关闭连接。
    // 返回 true 表示脚本执行成功；问题行写入 report，数量写入 stats->verifyIssues。
    bool verify(Stats *stats, QString *report, QString *err) const;

    // 包内答卷解析（供测试与命令行复用）。
    static bool parsePackage(const QString &content, QVector<PackageSheet> *out, QString *err);
    static QString escapeSql(const QString &text);

private:
    QString m_dbPath;
};

#endif // ADS_RESULTEXCHANGE_H
