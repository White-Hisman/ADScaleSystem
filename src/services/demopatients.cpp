#include "demopatients.h"

#include <QDate>
#include <QDateTime>
#include <QStringList>
#include <QTime>

namespace ads {

namespace {

// 虚构姓名、职业与学历取值。数据全部由程序生成，用于界面演示与自动化测试。
const QStringList &demoNames()
{
    static const QStringList names{
        QStringLiteral("张伟"), QStringLiteral("王芳"), QStringLiteral("李秀英"),
        QStringLiteral("刘建国"), QStringLiteral("陈淑珍"), QStringLiteral("杨志强"),
        QStringLiteral("赵桂兰"), QStringLiteral("黄文斌"), QStringLiteral("周美华"),
        QStringLiteral("吴天龙"), QStringLiteral("徐凤英"), QStringLiteral("孙德明"),
        QStringLiteral("马玉兰"), QStringLiteral("朱国华"), QStringLiteral("胡秀珍"),
        QStringLiteral("郭建军"), QStringLiteral("何丽娟"), QStringLiteral("高振宇"),
        QStringLiteral("林素梅"), QStringLiteral("罗志刚"), QStringLiteral("郑秀兰"),
        QStringLiteral("梁晓明"), QStringLiteral("谢红梅"), QStringLiteral("韩立国")
    };
    return names;
}

const QStringList &demoGenders()
{
    static const QStringList genders{
        QStringLiteral("男"), QStringLiteral("女"), QStringLiteral("女"),
        QStringLiteral("男"), QStringLiteral("女"), QStringLiteral("男"),
        QStringLiteral("女"), QStringLiteral("男"), QStringLiteral("女"),
        QStringLiteral("男"), QStringLiteral("女"), QStringLiteral("男"),
        QStringLiteral("女"), QStringLiteral("男"), QStringLiteral("女"),
        QStringLiteral("男"), QStringLiteral("女"), QStringLiteral("男"),
        QStringLiteral("女"), QStringLiteral("男"), QStringLiteral("女"),
        QStringLiteral("男"), QStringLiteral("女"), QStringLiteral("男")
    };
    return genders;
}

const QStringList &demoEducations()
{
    static const QStringList items{
        QStringLiteral("未上学"), QStringLiteral("小学"), QStringLiteral("初中"),
        QStringLiteral("高中/中专"), QStringLiteral("大专"), QStringLiteral("本科"),
        QStringLiteral("硕士及以上")
    };
    return items;
}

const QStringList &demoOccupations()
{
    static const QStringList items{
        QStringLiteral("退休教师"), QStringLiteral("退休工人"), QStringLiteral("农民"),
        QStringLiteral("退休会计"), QStringLiteral("退休医生"), QStringLiteral("个体经营"),
        QStringLiteral("退休行政"), QStringLiteral("无业")
    };
    return items;
}

const QStringList &demoRelations()
{
    static const QStringList items{
        QStringLiteral("配偶"), QStringLiteral("子女"), QStringLiteral("父母"),
        QStringLiteral("兄弟姐妹"), QStringLiteral("其他亲属"), QStringLiteral("其他")
    };
    return items;
}

QString demoHospitalName(int index)
{
    const QVector<HospitalRecord> hospitals = demoHospitalRecords();
    if (hospitals.isEmpty())
        return QString();
    return hospitals.at(index % hospitals.size()).name;
}

const QString &demoHospitalId(int index)
{
    static const QString qingdao = QStringLiteral("HOSP-DEMO-001");
    static const QString shinan = QStringLiteral("HOSP-DEMO-002");
    return (index % 2 == 0) ? qingdao : shinan;
}

} // namespace

QVector<HospitalRecord> demoHospitalRecords()
{
    // 与 demopatients 的 hospitalId 一一对应；名称标「示例」，不使用真实机构名。
    QVector<HospitalRecord> records;
    records.append({QStringLiteral("HOSP-DEMO-001"), QStringLiteral("DEMO-HOSP-001"),
                    QStringLiteral("青岛院区（示例）"), QStringLiteral("示例地区")});
    records.append({QStringLiteral("HOSP-DEMO-002"), QStringLiteral("DEMO-HOSP-002"),
                    QStringLiteral("市南院区（示例）"), QStringLiteral("示例地区")});
    return records;
}

QVector<PatientRecord> demoPatientRecords()
{
    const QStringList &names = demoNames();
    const QStringList &genders = demoGenders();
    const QStringList &educations = demoEducations();
    const QStringList &occupations = demoOccupations();
    const QStringList &relations = demoRelations();
    const QDate base(2026, 1, 6);

    QVector<PatientRecord> records;
    records.reserve(names.size());

    for (int index = 0; index < names.size(); ++index) {
        PatientRecord record;
        record.uuid = QStringLiteral("PT-DEMO-") + QStringLiteral("%1").arg(index + 1, 4, 10, QChar('0'));
        record.hospitalId = demoHospitalId(index);
        record.hospitalName = demoHospitalName(index);
        record.localCode = QStringLiteral("AD2026-") + QStringLiteral("%1").arg(index + 1, 4, 10, QChar('0'));
        record.name = names.at(index);
        record.gender = genders.at(index % genders.size());
        record.birth = QDate(2026 - (66 + index % 22), (index % 12) + 1, (index % 27) + 1);

        QString idCard = QStringLiteral("370202");
        idCard += record.birth.toString(QStringLiteral("yyyyMMdd"));
        idCard += QStringLiteral("%1").arg(index + 1, 3, 10, QChar('0'));
        idCard += QString::number(index % 9 + 1);
        record.idCard = idCard;

        record.phone = QStringLiteral("138")
            + QStringLiteral("%1").arg(10000000 + index * 137, 8, 10, QChar('0'));
        record.education = educations.at(index % educations.size());
        record.occupation = occupations.at(index % occupations.size());
        record.address = QStringLiteral("青岛市市南区闽江路 %1 号").arg(100 + index * 7);
        record.contactName = names.at((index + 7) % names.size());
        record.contactRelation = relations.at(index % relations.size());
        record.contactPhone = QStringLiteral("139")
            + QStringLiteral("%1").arg(20000000 + index * 241, 8, 10, QChar('0'));

        record.createdAt = base.addDays(index * 13);
        record.status = (index % 5 == 4) ? QStringLiteral("已归档") : QStringLiteral("在访");
        record.scaleTotal = 6;
        record.scaleDone = (index * 3) % 7;
        record.lastVisit = QDateTime(record.createdAt.addDays(30 + index),
                                     QTime(9 + index % 8, 30));
        record.note = (index % 4 == 0) ? QStringLiteral("需家属陪同完成量表") : QString();

        records.append(record);
    }

    return records;
}

} // namespace ads
