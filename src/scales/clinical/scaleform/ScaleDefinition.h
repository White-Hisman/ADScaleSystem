#ifndef SCALEDEFINITION_H
#define SCALEDEFINITION_H

#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace clinical {

/*!
 * 量表定义的数据结构（与界面、数据库无关）。
 *
 * 设计目的：HAMD / HAMA / GDS / SCD-Q9 等量表在结构上是同一类东西——
 * 一组按顺序排列的题目，每题有题型、选项、分值，部分题目带条件显示。
 * 因此把“量表长什么样”描述成数据，界面由 ScaleFormWidget 统一渲染，
 * 新增量表只需要新增一份定义（ScaleLibrary.cpp），不再重复写页面代码。
 *
 * 字段编码与 docs/system-design/D-临床字段设计.md 完全一致：
 *  - item.code 就是字段编码，例如 SCD_Q9_1；
 *  - 单选/多选的 answer 值是选项编码（字符串），不是下标；
 *  - 数值用 double，空表示未填写；文本用 QString。
 */

enum class ScaleItemType {
    SingleChoice, // 单选：是/否、频率等
    MultiChoice,  // 多选：编码逗号分隔存 answer_code
    Number,       // 数值：量表得分、年限、剂量等
    Text,         // 自由文本
    Date          // 日期，统一按 yyyy-MM-dd 输出
};

struct ScaleOption
{
    QString code;          //!< 原表选项编码，如 "1"
    QString label;         //!< 原表选项文字，不自行改写
    double score = 0.0;    //!< 该选项对应分值，仅用于计分题
    bool exclusive = false;//!< 互斥项（如 NA）：勾选后清除其他选项
};

struct ScaleItem
{
    QString code;                    //!< 字段编码，落库时的 item_code
    QString itemNo;                  //!< 原表题号，如 D1
    QString text;                    //!< 题干
    QString hint;                    //!< 补充说明，可为空
    ScaleItemType type = ScaleItemType::SingleChoice;
    QList<ScaleOption> options;

    // 数值题使用；hasRange 为 false 时不做范围校验。
    double minimum = 0.0;
    double maximum = 0.0;
    bool hasRange = false;
    int decimals = 0;
    QString unit;

    // 条件显示：父条目取值为 visibleValues 之一时显示；父条目为空表示无条件。
    QString visibleParent;
    QStringList visibleValues;

    bool required = false;           //!< 提交时是否必填（草稿不校验）

    const ScaleOption *option(const QString &code) const;
    QStringList selectedCodes(const QVariantMap &answers) const;
    bool hasAnswer(const QVariantMap &answers) const;
    bool isVisible(const QVariantMap &answers) const;
    double scoreOf(const QVariantMap &answers) const;
};

struct ScaleSection
{
    QString title;
    QString description;
    QList<ScaleItem> items;
};

struct ScaleValidationIssue
{
    QString itemCode;
    QString message;
};

struct ScaleDefinition
{
    QString code;          //!< scale_code，如 SCD_Q9
    QString name;
    QString shortName;
    QString version;       //!< 版本/来源说明，便于追溯
    QString description;
    QString instructions;
    QList<ScaleSection> sections;

    bool hasTotal = false;
    QString totalCode;     //!< 总分字段编码，如 SCD_Q9_TOTAL
    double totalMax = 0.0;
    QString scoreNote;     //!< 评分口径说明，含“待核对”等保留意见

    QList<const ScaleItem *> allItems() const;
    const ScaleItem *findItem(const QString &code) const;

    /*!
     * 校验。
     * @param forSubmit true 时校验必填项；false 仅校验格式（草稿允许留空）。
     * @return 每个问题一条，itemCode 用于界面定位。
     */
    QList<ScaleValidationIssue> validate(const QVariantMap &answers, bool forSubmit) const;

    //! 可见且已作答的条目分值之和；隐藏条目的残留答案不计分。
    double totalScore(const QVariantMap &answers) const;

    int answeredCount(const QVariantMap &answers) const;
    int visibleCount(const QVariantMap &answers) const;
    bool isComplete(const QVariantMap &answers) const;
};

} // namespace clinical

#endif // SCALEDEFINITION_H
