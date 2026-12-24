// 患者服务层用例（B-01 整改补充）：
// 验证界面适配层 PatientServiceAdapter 完全通过 IPatientService 读写患者数据，
// 覆盖字段映射、增删改查、失败传播与接口向后兼容（未覆盖 update/remove 的旧实现）。

#include "Patient.h"
#include "PatientServiceAdapter.h"
#include "services/demopatients.h"
#include "services/demoservices.h"
#include "services/servicecontracts.h"

#include <QCoreApplication>
#include <QTextStream>
#include <QVector>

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

// 只实现 listPatients/addPatient 的“旧实现”，用于验证接口新增方法带默认实现后不会编译失败。
class LegacyPatientService : public ads::IPatientService
{
public:
    LegacyPatientService() : m_items(ads::demoPatientRecords()) {}

    QVector<ads::PatientRecord> listPatients() const override { return m_items; }
    ads::ServiceResult addPatient(const ads::PatientRecord &patient) override
    {
        m_items.append(patient);
        return ads::ServiceResult::success(patient.uuid);
    }

private:
    QVector<ads::PatientRecord> m_items;
};

// 写入失败的实现，用于验证失败原因能透传到界面。
class RejectingPatientService : public ads::IPatientService
{
public:
    QVector<ads::PatientRecord> listPatients() const override { return ads::demoPatientRecords(); }
    ads::ServiceResult addPatient(const ads::PatientRecord &) override
    {
        return ads::ServiceResult::failure(QStringLiteral("院内编号已存在"));
    }
};

void testMapping()
{
    out() << "== 字段映射 ==" << Qt::endl;

    const QVector<ads::PatientRecord> records = ads::demoPatientRecords();
    check(QStringLiteral("演示记录 24 条"), records.size() == 24,
          QString::number(records.size()));
    if (records.isEmpty())
        return;

    const ads::PatientRecord &record = records.at(2);
    const Patient patient = PatientServiceAdapter::toPatient(record);

    check(QStringLiteral("映射：病历号取 localCode"),
          patient.code == record.localCode, patient.code);
    check(QStringLiteral("映射：姓名"), patient.name == record.name, patient.name);
    check(QStringLiteral("映射：性别"), patient.gender == record.gender, patient.gender);
    check(QStringLiteral("映射：出生日期"), patient.birth == record.birth,
          patient.birth.toString(QStringLiteral("yyyy-MM-dd")));
    check(QStringLiteral("映射：身份证"), patient.idCard == record.idCard);
    check(QStringLiteral("映射：电话"), patient.phone == record.phone);
    check(QStringLiteral("映射：文化程度"), patient.education == record.education);
    check(QStringLiteral("映射：职业"), patient.occupation == record.occupation);
    check(QStringLiteral("映射：现住址"), patient.address == record.address);
    check(QStringLiteral("映射：联系人"), patient.contactName == record.contactName);
    check(QStringLiteral("映射：与患者关系"), patient.contactRelation == record.contactRelation);
    check(QStringLiteral("映射：联系人电话"), patient.contactPhone == record.contactPhone);
    check(QStringLiteral("映射：医院显示名优先于医院 ID"),
          patient.hospital == record.hospitalName, patient.hospital);
    check(QStringLiteral("映射：建档日期"), patient.createdAt == record.createdAt);
    check(QStringLiteral("映射：状态"), patient.status == record.status, patient.status);
    check(QStringLiteral("映射：最近随访时间"), patient.lastVisit == record.lastVisit);
    check(QStringLiteral("映射：量表完成度"),
          patient.scaleDone == record.scaleDone && patient.scaleTotal == record.scaleTotal);

    const ads::PatientRecord back = PatientServiceAdapter::toRecord(patient);
    check(QStringLiteral("往返：字段无损"),
          back.uuid == record.uuid && back.localCode == record.localCode
              && back.name == record.name && back.gender == record.gender
              && back.birth == record.birth && back.idCard == record.idCard
              && back.phone == record.phone && back.education == record.education
              && back.occupation == record.occupation && back.address == record.address
              && back.contactName == record.contactName
              && back.contactRelation == record.contactRelation
              && back.contactPhone == record.contactPhone
              && back.hospitalName == record.hospitalName
              && back.status == record.status && back.note == record.note
              && back.createdAt == record.createdAt && back.lastVisit == record.lastVisit
              && back.scaleDone == record.scaleDone && back.scaleTotal == record.scaleTotal);
}

void testNoService()
{
    out() << "== 未接入服务 ==" << Qt::endl;

    PatientServiceAdapter adapter;
    check(QStringLiteral("未接入：isAvailable 为 false"), !adapter.isAvailable());
    check(QStringLiteral("未接入：读取返回空集合"), adapter.all().isEmpty());
    check(QStringLiteral("未接入：count 为 0"), adapter.count() == 0);
    check(QStringLiteral("未接入：给出可展示的提示"), !adapter.lastError().isEmpty(),
          adapter.lastError());

    QString error;
    Patient fresh;
    fresh.name = QStringLiteral("测试患者");
    check(QStringLiteral("未接入：新增返回失败"), !adapter.add(fresh, &error));
    check(QStringLiteral("未接入：失败原因透传"), !error.isEmpty(), error);
}

void testReadThroughService()
{
    out() << "== 读取通路 ==" << Qt::endl;

    ads::DemoPatientService service;
    PatientServiceAdapter adapter(&service);

    check(QStringLiteral("已接入：isAvailable 为 true"), adapter.isAvailable());
    check(QStringLiteral("读取：24 条患者"), adapter.count() == 24,
          QString::number(adapter.count()));
    check(QStringLiteral("读取：在访 20 条"), adapter.activeCount() == 20,
          QString::number(adapter.activeCount()));

    const Patient third = adapter.get(QStringLiteral("AD2026-0003"));
    check(QStringLiteral("读取：按病历号取到 李秀英"),
          third.name == QStringLiteral("李秀英"), third.name);
    check(QStringLiteral("读取：带出全局 ID"), !third.uuid.isEmpty(), third.uuid);
    check(QStringLiteral("读取：自动计算年龄 > 0"), third.age() > 0,
          QString::number(third.age()));

    check(QStringLiteral("读取：不存在的病历号返回空"),
          adapter.get(QStringLiteral("AD2026-9999")).code.isEmpty());
    check(QStringLiteral("读取：contains 命中"), adapter.contains(QStringLiteral("AD2026-0001")));

    check(QStringLiteral("编号：下一号 AD2026-0025"),
          adapter.nextCode() == QStringLiteral("AD2026-0025"), adapter.nextCode());
}

void testWriteThroughService()
{
    out() << "== 写入通路 ==" << Qt::endl;

    ads::DemoPatientService service;
    PatientServiceAdapter adapter(&service);

    Patient fresh;
    fresh.name = QStringLiteral("新增测试");
    fresh.gender = PatientGender::Female;
    fresh.birth = QDate(1952, 3, 4);
    fresh.phone = QStringLiteral("13800001111");
    fresh.education = QStringLiteral("本科");
    fresh.contactName = QStringLiteral("新增联系人");
    fresh.contactRelation = QStringLiteral("子女");
    fresh.contactPhone = QStringLiteral("13900002222");
    fresh.createdAt = QDate(2026, 12, 24);
    fresh.status = PatientStatus::Active;

    QString error;
    check(QStringLiteral("新增：返回成功"), adapter.add(fresh, &error), error);
    check(QStringLiteral("新增：服务内 25 条"), adapter.count() == 25,
          QString::number(adapter.count()));

    const Patient created = adapter.get(QStringLiteral("AD2026-0025"));
    check(QStringLiteral("新增：自动分配病历号 AD2026-0025"),
          created.code == QStringLiteral("AD2026-0025"), created.code);
    check(QStringLiteral("新增：文化程度写入服务"),
          created.education == QStringLiteral("本科"), created.education);
    check(QStringLiteral("新增：联系人关系写入服务"),
          created.contactRelation == QStringLiteral("子女"), created.contactRelation);
    check(QStringLiteral("新增：服务生成全局 ID"), !created.uuid.isEmpty(), created.uuid);

    Patient edited = created;
    edited.name = QStringLiteral("编辑后姓名");
    edited.status = PatientStatus::Archived;
    check(QStringLiteral("编辑：返回成功"), adapter.update(edited, &error), error);

    const Patient reloaded = adapter.get(QStringLiteral("AD2026-0025"));
    check(QStringLiteral("编辑：姓名已更新"),
          reloaded.name == QStringLiteral("编辑后姓名"), reloaded.name);
    check(QStringLiteral("编辑：状态已更新"),
          reloaded.status == PatientStatus::Archived, reloaded.status);
    check(QStringLiteral("编辑：全局 ID 未变"), reloaded.uuid == created.uuid,
          reloaded.uuid);

    check(QStringLiteral("删除：返回成功"), adapter.remove(QStringLiteral("AD2026-0025"), &error),
          error);
    check(QStringLiteral("删除：回到 24 条"), adapter.count() == 24,
          QString::number(adapter.count()));
    check(QStringLiteral("删除：记录已不存在"),
          adapter.get(QStringLiteral("AD2026-0025")).code.isEmpty());

    check(QStringLiteral("删除：不存在的病历号返回失败"),
          !adapter.remove(QStringLiteral("AD2026-9999"), &error), error);
    check(QStringLiteral("删除：失败原因含病历号"),
          error.contains(QStringLiteral("AD2026-9999")), error);
}

void testQuery()
{
    out() << "== 查询过滤 ==" << Qt::endl;

    ads::DemoPatientService service;
    PatientServiceAdapter adapter(&service);

    PatientQuery all;
    check(QStringLiteral("查询：无条件命中 24 条"), adapter.query(all).size() == 24,
          QString::number(adapter.query(all).size()));

    PatientQuery archived;
    archived.status = PatientStatus::Archived;
    check(QStringLiteral("查询：已归档 4 条"), adapter.query(archived).size() == 4,
          QString::number(adapter.query(archived).size()));

    PatientQuery female;
    female.gender = PatientGender::Female;
    check(QStringLiteral("查询：女性 12 条"), adapter.query(female).size() == 12,
          QString::number(adapter.query(female).size()));

    PatientQuery byCode;
    byCode.keyword = QStringLiteral("AD2026-0001");
    check(QStringLiteral("查询：病历号命中 1 条"), adapter.query(byCode).size() == 1);

    PatientQuery byName;
    byName.keyword = QStringLiteral("张伟");
    check(QStringLiteral("查询：姓名命中 1 条"), adapter.query(byName).size() == 1);

    PatientQuery byPhone;
    byPhone.keyword = QStringLiteral("13810000137");
    check(QStringLiteral("查询：电话命中 1 条"), adapter.query(byPhone).size() == 1,
          QString::number(adapter.query(byPhone).size()));

    PatientQuery byRange;
    byRange.from = QDate(2026, 1, 1);
    byRange.to = QDate(2026, 2, 1);
    check(QStringLiteral("查询：建档区间命中 3 条"), adapter.query(byRange).size() == 3,
          QString::number(adapter.query(byRange).size()));

    PatientQuery byAge;
    byAge.ageGroup = QStringLiteral("80 岁及以上");
    check(QStringLiteral("查询：80 岁及以上命中数 > 0"), adapter.query(byAge).size() > 0,
          QString::number(adapter.query(byAge).size()));
}

void testFailurePropagation()
{
    out() << "== 失败传播 ==" << Qt::endl;

    RejectingPatientService service;
    PatientServiceAdapter adapter(&service);

    Patient fresh;
    fresh.name = QStringLiteral("测试患者");

    QString error;
    check(QStringLiteral("失败：新增返回 false"), !adapter.add(fresh, &error));
    check(QStringLiteral("失败：服务原因透传到界面"),
          error == QStringLiteral("院内编号已存在"), error);
    check(QStringLiteral("失败：lastError 与错误一致"), adapter.lastError() == error);

    // 接口新增的 update/remove 带默认实现，旧实现（C 分支现有代码）不必修改即可编译，
    // 调用时得到明确的“未实现”提示，而不是静默成功。
    LegacyPatientService legacy;
    PatientServiceAdapter legacyAdapter(&legacy);
    check(QStringLiteral("兼容：旧实现可直接接入"), legacyAdapter.isAvailable());

    Patient value;
    value.code = QStringLiteral("AD2026-0001");
    value.name = QStringLiteral("张伟");
    check(QStringLiteral("兼容：未实现 update 时返回失败"),
          !legacyAdapter.update(value, &error));
    check(QStringLiteral("兼容：update 失败提示含“未实现”"),
          error.contains(QStringLiteral("未实现")), error);
    check(QStringLiteral("兼容：未实现 remove 时返回失败"),
          !legacyAdapter.remove(QStringLiteral("AD2026-0001"), &error));
    check(QStringLiteral("兼容：remove 失败提示含“未实现”"),
          error.contains(QStringLiteral("未实现")), error);
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    testMapping();
    testNoService();
    testReadThroughService();
    testWriteThroughService();
    testQuery();
    testFailurePropagation();

    out() << Qt::endl;
    out() << "合计 " << (g_passed + g_failed) << " 项，通过 " << g_passed
          << " 项，失败 " << g_failed << " 项" << Qt::endl;

    return g_failed == 0 ? 0 : 1;
}
