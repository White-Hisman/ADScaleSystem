#include "Patient.h"
#include "PatientRules.h"
#include "PatientServiceAdapter.h"
#include "services/demoservices.h"

#include <QCoreApplication>
#include <QTextStream>

namespace {

int g_passed = 0;
int g_failed = 0;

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

void expectEmpty(const QString &name, const QString &actual)
{
    check(name, actual.isEmpty(), actual);
}

void expectError(const QString &name, const QString &actual)
{
    check(name, !actual.isEmpty(), QStringLiteral("未报错"));
}

}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    const QDate today = QDate::currentDate();

    out() << "== 姓名 ==" << Qt::endl;
    expectError(QStringLiteral("姓名：空值报错"), PatientRules::nameError(QString()));
    expectError(QStringLiteral("姓名：单字报错"), PatientRules::nameError(QStringLiteral("张")));
    expectEmpty(QStringLiteral("姓名：两字通过"), PatientRules::nameError(QStringLiteral("张伟")));
    expectError(QStringLiteral("姓名：含数字报错"), PatientRules::nameError(QStringLiteral("张伟3")));
    expectError(QStringLiteral("姓名：21 字报错"),
                PatientRules::nameError(QStringLiteral("张伟张伟张伟张伟张伟张伟张伟张伟张伟张伟张")));
    expectEmpty(QStringLiteral("姓名：20 字通过"),
                PatientRules::nameError(QStringLiteral("张伟张伟张伟张伟张伟张伟张伟张伟张伟张伟")));

    out() << "== 性别 ==" << Qt::endl;
    expectError(QStringLiteral("性别：未选报错"), PatientRules::genderError(0));
    expectEmpty(QStringLiteral("性别：已选通过"), PatientRules::genderError(1));

    out() << "== 出生日期 ==" << Qt::endl;
    expectError(QStringLiteral("出生日期：未来日期报错"),
                PatientRules::birthError(today.addDays(1), today));
    expectError(QStringLiteral("出生日期：1900 年报错"),
                PatientRules::birthError(QDate(1900, 1, 1), today));
    expectEmpty(QStringLiteral("出生日期：1960 年通过"),
                PatientRules::birthError(QDate(1960, 1, 1), today));
    expectError(QStringLiteral("出生日期：非法值报错"),
                PatientRules::birthError(QDate(), today));

    out() << "== 身份证 ==" << Qt::endl;
    expectEmpty(QStringLiteral("身份证：空值通过"), PatientRules::idCardError(QString()));
    expectError(QStringLiteral("身份证：17 位报错"),
                PatientRules::idCardError(QStringLiteral("37020219600101001")));
    expectEmpty(QStringLiteral("身份证：18 位数字通过"),
                PatientRules::idCardError(QStringLiteral("370202196001010011")));
    expectEmpty(QStringLiteral("身份证：末位 X 通过"),
                PatientRules::idCardError(QStringLiteral("37020219600101001X")));
    expectEmpty(QStringLiteral("身份证：末位小写 x 通过"),
                PatientRules::idCardError(QStringLiteral("37020219600101001x")));
    expectError(QStringLiteral("身份证：末位字母报错"),
                PatientRules::idCardError(QStringLiteral("37020219600101001A")));

    out() << "== 联系电话 ==" << Qt::endl;
    expectError(QStringLiteral("电话：空值报错"), PatientRules::phoneError(QString()));
    expectEmpty(QStringLiteral("电话：手机 11 位通过"),
                PatientRules::phoneError(QStringLiteral("13800138000")));
    expectError(QStringLiteral("电话：手机 10 位报错"),
                PatientRules::phoneError(QStringLiteral("1380013800")));
    expectEmpty(QStringLiteral("电话：座机带横线通过"),
                PatientRules::phoneError(QStringLiteral("0532-88886666")));
    expectEmpty(QStringLiteral("电话：座机无横线通过"),
                PatientRules::phoneError(QStringLiteral("053288886666")));
    expectError(QStringLiteral("电话：非 1 开头报错"),
                PatientRules::phoneError(QStringLiteral("23800138000")));

    out() << "== 联系人 ==" << Qt::endl;
    expectError(QStringLiteral("联系人：有姓名未选关系报错"),
                PatientRules::contactRelationError(QStringLiteral("张伟"), 0));
    expectEmpty(QStringLiteral("联系人：有姓名已选关系通过"),
                PatientRules::contactRelationError(QStringLiteral("张伟"), 1));
    expectError(QStringLiteral("联系人：有电话无姓名报错"),
                PatientRules::contactNameError(QString(), QStringLiteral("13900139000")));
    expectEmpty(QStringLiteral("联系人：均空通过"),
                PatientRules::contactNameError(QString(), QString()));
    expectError(QStringLiteral("联系人电话：有姓名缺电话报错"),
                PatientRules::contactPhoneError(QStringLiteral("张伟"), QString()));
    expectError(QStringLiteral("联系人电话：格式错误报错"),
                PatientRules::contactPhoneError(QStringLiteral("张伟"), QStringLiteral("12345")));
    expectEmpty(QStringLiteral("联系人电话：格式正确通过"),
                PatientRules::contactPhoneError(QStringLiteral("张伟"), QStringLiteral("13900139000")));
    expectEmpty(QStringLiteral("联系人电话：无姓名时跳过"),
                PatientRules::contactPhoneError(QString(), QString()));

    out() << "== 建档日期 ==" << Qt::endl;
    expectError(QStringLiteral("建档日期：未来报错"),
                PatientRules::createdError(today.addDays(1), today));
    expectEmpty(QStringLiteral("建档日期：今天通过"),
                PatientRules::createdError(today, today));
    expectEmpty(QStringLiteral("建档日期：过去通过"),
                PatientRules::createdError(QDate(2026, 1, 6), today));

    out() << "== 服务适配层（IPatientService） ==" << Qt::endl;
    // 整改后患者数据统一经 IPatientService 读取：这里用演示服务做数据源，
    // 校验适配层在服务通路上的查询、新增与编辑结果与整改前一致。
    ads::DemoPatientService service;
    PatientServiceAdapter store(&service);
    check(QStringLiteral("适配层：已接入服务"), store.isAvailable());
    check(QStringLiteral("仓库：种子共 24 条"), store.count() == 24,
          QString::number(store.count()));
    check(QStringLiteral("仓库：在访 20 条"), store.activeCount() == 20,
          QString::number(store.activeCount()));

    PatientQuery all;
    check(QStringLiteral("查询：无条件命中 24 条"), store.query(all).size() == 24,
          QString::number(store.query(all).size()));

    PatientQuery byStatus;
    byStatus.status = PatientStatus::Archived;
    check(QStringLiteral("查询：已归档命中 4 条"), store.query(byStatus).size() == 4,
          QString::number(store.query(byStatus).size()));

    PatientQuery byGender;
    byGender.gender = PatientGender::Female;
    const int femaleCount = store.query(byGender).size();
    check(QStringLiteral("查询：女性命中 12 条"), femaleCount == 12,
          QString::number(femaleCount));

    PatientQuery byKeyword;
    byKeyword.keyword = QStringLiteral("AD2026-0001");
    check(QStringLiteral("查询：病历号精确命中 1 条"), store.query(byKeyword).size() == 1,
          QString::number(store.query(byKeyword).size()));

    PatientQuery byName;
    byName.keyword = QStringLiteral("张伟");
    check(QStringLiteral("查询：姓名命中 1 条"), store.query(byName).size() == 1,
          QString::number(store.query(byName).size()));

    PatientQuery byRange;
    byRange.from = QDate(2026, 1, 1);
    byRange.to = QDate(2026, 2, 1);
    const int rangeCount = store.query(byRange).size();
    check(QStringLiteral("查询：建档区间 2026-01-01~02-01 命中 3 条"), rangeCount == 3,
          QString::number(rangeCount));

    PatientQuery byAge;
    byAge.ageGroup = QStringLiteral("80 岁及以上");
    check(QStringLiteral("查询：80 岁及以上命中数 > 0"), store.query(byAge).size() > 0,
          QString::number(store.query(byAge).size()));

    out() << "== 新增与脱敏 ==" << Qt::endl;
    const int before = store.count();
    Patient fresh;
    fresh.name = QStringLiteral("测试患者");
    fresh.gender = PatientGender::Female;
    fresh.birth = QDate(1950, 5, 5);
    fresh.phone = QStringLiteral("13812345678");
    fresh.createdAt = today;
    store.add(fresh);
    check(QStringLiteral("仓库：新增后 25 条"), store.count() == before + 1,
          QString::number(store.count()));

    const Patient added = store.get(QStringLiteral("AD2026-0025"));
    check(QStringLiteral("仓库：新增自动生成编号 AD2026-0025"),
          added.code == QStringLiteral("AD2026-0025"), added.code);

    Patient edited = added;
    edited.name = QStringLiteral("测试患者二");
    store.update(edited);
    check(QStringLiteral("仓库：编辑后姓名已更新"),
          store.get(QStringLiteral("AD2026-0025")).name == QStringLiteral("测试患者二"),
          store.get(QStringLiteral("AD2026-0025")).name);

    Patient sample;
    sample.name = QStringLiteral("张伟");
    sample.phone = QStringLiteral("13800138000");
    sample.idCard = QStringLiteral("370202196001010011");
    check(QStringLiteral("脱敏：姓名 张伟 -> 张*"),
          sample.maskedName() == QStringLiteral("张*"), sample.maskedName());
    check(QStringLiteral("脱敏：电话 138****8000"),
          sample.maskedPhone() == QStringLiteral("138****8000"), sample.maskedPhone());
    check(QStringLiteral("脱敏：身份证前 3 后 4"),
          sample.maskedIdCard() == QStringLiteral("370***********0011"), sample.maskedIdCard());

    Patient ageSample;
    ageSample.birth = today.addYears(-70);
    check(QStringLiteral("年龄：出生 70 年前算得 70 岁"), ageSample.age() == 70,
          QString::number(ageSample.age()));

    Patient doneSample;
    doneSample.scaleDone = 3;
    doneSample.scaleTotal = 6;
    check(QStringLiteral("完成度：3/6 为 0.5"),
          qAbs(doneSample.completion() - 0.5) < 1e-9,
          QString::number(doneSample.completion()));

    check(QStringLiteral("分页：24 条按每页 10 条分 3 页"),
          (store.count() - 1) / PatientPageSize + 1 == 3,
          QString::number((store.count() - 1) / PatientPageSize + 1));

    out() << Qt::endl;
    out() << "合计 " << (g_passed + g_failed) << " 项，通过 " << g_passed
          << " 项，失败 " << g_failed << " 项" << Qt::endl;

    return g_failed == 0 ? 0 : 1;
}
