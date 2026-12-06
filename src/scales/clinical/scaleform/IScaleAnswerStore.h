#ifndef ISCALEANSWERSTORE_H
#define ISCALEANSWERSTORE_H

#include <QString>
#include <QVariantMap>

namespace clinical {

//! 一次读取的结果。status：0 草稿、1 已提交（与 t_scale_record.status 对齐）。
struct ScaleAnswerSnapshot
{
    QVariantMap answers;
    int status = 0;
    bool found = false;
};

/*!
 * 量表作答的存取抽象。
 *
 * 与一般资料页面同一思路：界面只认识这个接口，不认识 SQL。
 * 当前实现为进程内 Mock；C 的 DAO 合入后新增 SqlScaleAnswerStore，
 * 换构造参数即可，ScaleFormWidget 与量表定义都不改动。
 *
 * 写入语义按映射表规则：未作答的条目不写行；同一 record 的 item_code 唯一，
 * 因此 saveDraft/submit 都必须是 upsert，而不是追加。
 */
class IScaleAnswerStore
{
public:
    virtual ~IScaleAnswerStore() = default;

    virtual ScaleAnswerSnapshot load(int patientId, int visitId, const QString &scaleCode) const = 0;
    virtual bool saveDraft(int patientId, int visitId, const QString &scaleCode,
                           const QVariantMap &answers) = 0;
    virtual bool submit(int patientId, int visitId, const QString &scaleCode,
                        const QVariantMap &answers, double totalScore) = 0;
};

} // namespace clinical

#endif // ISCALEANSWERSTORE_H
