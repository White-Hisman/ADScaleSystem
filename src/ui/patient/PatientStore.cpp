#include "PatientStore.h"

#include <QTime>

namespace {

const QStringList &sampleNames()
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

const QStringList &sampleGenders()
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

const QStringList &sampleOccupations()
{
    static const QStringList items{
        QStringLiteral("退休教师"), QStringLiteral("退休工人"), QStringLiteral("农民"),
        QStringLiteral("退休会计"), QStringLiteral("退休医生"), QStringLiteral("个体经营"),
        QStringLiteral("退休行政"), QStringLiteral("无业")
    };
    return items;
}

bool ageGroupMatches(int age, const QString &group)
{
    if (group.isEmpty() || group == QStringLiteral("全部"))
        return true;
    if (group == QStringLiteral("60 岁以下"))
        return age < 60;
    if (group == QStringLiteral("60-69 岁"))
        return age >= 60 && age < 70;
    if (group == QStringLiteral("70-79 岁"))
        return age >= 70 && age < 80;
    if (group == QStringLiteral("80 岁及以上"))
        return age >= 80;

    return true;
}

}

PatientStore::PatientStore()
{
    seed();
}

const QVector<Patient> &PatientStore::all() const
{
    return m_items;
}

int PatientStore::count() const
{
    return m_items.size();
}

int PatientStore::activeCount() const
{
    int total = 0;
    for (const Patient &item : m_items) {
        if (item.status == PatientStatus::Active)
            ++total;
    }
    return total;
}

bool PatientStore::contains(const QString &code) const
{
    return indexOf(code) >= 0;
}

Patient PatientStore::get(const QString &code) const
{
    const int index = indexOf(code);
    if (index < 0)
        return Patient();

    return m_items.at(index);
}

QString PatientStore::nextCode() const
{
    int maxNumber = 0;
    const QString prefix = QStringLiteral("AD%1-").arg(QDate::currentDate().year());

    for (const Patient &item : m_items) {
        const int dash = item.code.lastIndexOf(QChar('-'));
        if (dash < 0)
            continue;

        bool ok = false;
        const int number = item.code.mid(dash + 1).toInt(&ok);
        if (ok && number > maxNumber)
            maxNumber = number;
    }

    return prefix + QString("%1").arg(maxNumber + 1, 4, 10, QChar('0'));
}

void PatientStore::add(Patient value)
{
    if (value.code.isEmpty())
        value.code = nextCode();
    if (!value.createdAt.isValid())
        value.createdAt = QDate::currentDate();

    m_items.append(value);
}

bool PatientStore::update(const Patient &value)
{
    const int index = indexOf(value.code);
    if (index < 0)
        return false;

    m_items[index] = value;
    return true;
}

bool PatientStore::remove(const QString &code)
{
    const int index = indexOf(code);
    if (index < 0)
        return false;

    m_items.remove(index);
    return true;
}

QVector<Patient> PatientStore::query(const PatientQuery &condition) const
{
    QVector<Patient> result;
    const QString keyword = condition.keyword.trimmed();

    for (const Patient &item : m_items) {
        if (!keyword.isEmpty()) {
            const bool hit = item.name.contains(keyword, Qt::CaseInsensitive)
                || item.code.contains(keyword, Qt::CaseInsensitive)
                || item.phone.contains(keyword)
                || item.idCard.contains(keyword);
            if (!hit)
                continue;
        }

        if (!condition.gender.isEmpty() && condition.gender != QStringLiteral("全部")
            && item.gender != condition.gender)
            continue;

        if (!ageGroupMatches(item.age(), condition.ageGroup))
            continue;

        if (!condition.status.isEmpty() && condition.status != QStringLiteral("全部")
            && item.status != condition.status)
            continue;

        if (condition.from.isValid() && item.createdAt < condition.from)
            continue;

        if (condition.to.isValid() && item.createdAt > condition.to)
            continue;

        result.append(item);
    }

    return result;
}

int PatientStore::indexOf(const QString &code) const
{
    for (int index = 0; index < m_items.size(); ++index) {
        if (m_items.at(index).code == code)
            return index;
    }
    return -1;
}

void PatientStore::seed()
{
    const QStringList &names = sampleNames();
    const QStringList &genders = sampleGenders();
    const QStringList &occupations = sampleOccupations();
    const QStringList &educations = educationOptions();
    const QStringList &relations = relationOptions();
    const QDate base(2026, 1, 6);

    for (int index = 0; index < names.size(); ++index) {
        Patient item;
        item.code = QStringLiteral("AD2026-") + QString("%1").arg(index + 1, 4, 10, QChar('0'));
        item.name = names.at(index);
        item.gender = genders.at(index % genders.size());
        item.birth = QDate(2026 - (66 + index % 22), (index % 12) + 1, (index % 27) + 1);

        QString idCard = QStringLiteral("370202");
        idCard += item.birth.toString(QStringLiteral("yyyyMMdd"));
        idCard += QString("%1").arg(index + 1, 3, 10, QChar('0'));
        idCard += QString::number(index % 9 + 1);
        item.idCard = idCard;

        item.phone = QStringLiteral("138") + QString("%1").arg(10000000 + index * 137, 8, 10, QChar('0'));
        item.education = educations.at(index % educations.size());
        item.occupation = occupations.at(index % occupations.size());
        item.address = QStringLiteral("青岛市市南区闽江路 %1 号").arg(100 + index * 7);
        item.contactName = names.at((index + 7) % names.size());
        item.contactRelation = relations.at(index % relations.size());
        item.contactPhone = QStringLiteral("139") + QString("%1").arg(20000000 + index * 241, 8, 10, QChar('0'));
        item.hospital = (index % 2 == 0) ? QStringLiteral("青岛院区") : QStringLiteral("市南院区");
        item.createdAt = base.addDays(index * 13);
        item.status = (index % 5 == 4) ? PatientStatus::Archived : PatientStatus::Active;
        item.scaleTotal = 6;
        item.scaleDone = (index * 3) % 7;
        item.lastVisit = QDateTime(item.createdAt.addDays(30 + index), QTime(9 + index % 8, 30));
        item.note = (index % 4 == 0) ? QStringLiteral("需家属陪同完成量表") : QString();

        m_items.append(item);
    }
}
