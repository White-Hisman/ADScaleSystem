#ifndef PATIENT_H
#define PATIENT_H

#include <QDate>
#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QVector>

namespace PatientStatus {
inline const QString Active = QStringLiteral("在访");
inline const QString Archived = QStringLiteral("已归档");
}

namespace PatientGender {
inline const QString Male = QStringLiteral("男");
inline const QString Female = QStringLiteral("女");
}

inline const QStringList &genderOptions()
{
    static const QStringList options{PatientGender::Male, PatientGender::Female};
    return options;
}

inline const QStringList &statusOptions()
{
    static const QStringList options{PatientStatus::Active, PatientStatus::Archived};
    return options;
}

inline const QStringList &educationOptions()
{
    static const QStringList options{
        QStringLiteral("未上学"),
        QStringLiteral("小学"),
        QStringLiteral("初中"),
        QStringLiteral("高中/中专"),
        QStringLiteral("大专"),
        QStringLiteral("本科"),
        QStringLiteral("硕士及以上")
    };
    return options;
}

inline const QStringList &relationOptions()
{
    static const QStringList options{
        QStringLiteral("配偶"),
        QStringLiteral("子女"),
        QStringLiteral("父母"),
        QStringLiteral("兄弟姐妹"),
        QStringLiteral("其他亲属"),
        QStringLiteral("其他")
    };
    return options;
}

inline const QStringList &ageGroupOptions()
{
    static const QStringList options{
        QStringLiteral("全部"),
        QStringLiteral("60 岁以下"),
        QStringLiteral("60-69 岁"),
        QStringLiteral("70-79 岁"),
        QStringLiteral("80 岁及以上")
    };
    return options;
}

struct Patient
{
    QString uuid;   // 全局唯一 ID，来自患者数据服务，用于编辑与删除定位记录
    QString code;
    QString name;
    QString gender;
    QDate birth;
    QString idCard;
    QString phone;
    QString education;
    QString occupation;
    QString address;
    QString contactName;
    QString contactRelation;
    QString contactPhone;
    QString hospitalId; // 所属医院编码（与 PatientRecord::hospitalId 一致，写库必填）
    QString hospital;   // 所属医院显示名，仅用于界面
    QDate createdAt;
    QString status = PatientStatus::Active;
    QString note;
    int scaleDone = 0;
    int scaleTotal = 0;
    QDateTime lastVisit;

    int age() const;
    double completion() const;
    QString maskedName() const;
    QString maskedIdCard() const;
    QString maskedPhone() const;
};

// 建档医院选项：id 为医院记录主键（写库用，等同 PatientRecord::hospitalId），
// code 为医院编码，name 为显示名。
struct HospitalOption
{
    QString id;
    QString name;
    QString code;

    QString display() const
    {
        const QString label = name.isEmpty() ? id : name;
        if (code.isEmpty())
            return label;
        return QStringLiteral("%1（%2）").arg(label, code);
    }
};


struct PatientQuery
{
    QString keyword;
    QString gender;
    QString ageGroup;
    QString status;
    QDate from;
    QDate to;
};

inline constexpr int PatientPageSize = 10;

#endif
