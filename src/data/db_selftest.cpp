// 数据层自测执行器（C，第三阶段交付物之一）。
//
// 作用：在临时目录里真实建库，把第三阶段的验收点逐条断言一遍：
//       建表 / 字典初始化 / 医院增改查 / 患者增改查与软删除 / 随访增改查 /
//       外键与唯一约束 / 事务回滚 / 二次启动幂等。
// 退出码 0 表示全部通过，可直接作为阶段验收与后续回归的证据。
//
// 用法：DbSelfTest              （使用编译进程序的 :/db/schema.sql）
//       DbSelfTest <schema.sql> （指定磁盘脚本，改脚本后可即时验证）
//
// 全部数据写在 QTemporaryDir 里，不接触真实患者库，也不改写用户数据目录。

#include "data/Dao.h"
#include "data/DbConnection.h"

#include <QCoreApplication>
#include <QDir>
#include <QSqlQuery>
#include <QStringList>
#include <QTemporaryDir>
#include <QTextStream>
#include <QVariant>

namespace {

int g_passed = 0;
int g_failed = 0;
QStringList g_failures;

QTextStream &out()
{
    static QTextStream stream(stdout);
    return stream;
}

void section(const QString &title)
{
    out() << "\n--- " << title << " ---\n";
    out().flush();
}

void check(bool ok, const QString &name, const QString &detail = QString())
{
    if (ok) {
        ++g_passed;
        out() << "[PASS] " << name << "\n";
    } else {
        ++g_failed;
        QString line = QStringLiteral("[FAIL] %1").arg(name);
        if (!detail.isEmpty()) {
            line += QStringLiteral("  →  %1").arg(detail);
        }
        g_failures.append(line);
        out() << line << "\n";
    }
    out().flush();
}

int scalarInt(const QString &sql)
{
    QSqlQuery query(ads::DbConnection::instance().database());
    if (!query.exec(sql) || !query.next()) {
        return -1;
    }
    return query.value(0).toInt();
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("ADScaleSystemSelfTest"));
    QCoreApplication::setApplicationName(QStringLiteral("ADScaleSystemSelfTest"));

    QTemporaryDir tmp;
    if (!tmp.isValid()) {
        out() << "无法创建临时目录，自测终止。\n";
        return 2;
    }

    const QString schemaOverride = (argc > 1) ? QString::fromLocal8Bit(argv[1]) : QString();
    const QString schemaSource = schemaOverride.isEmpty()
                                     ? QString::fromLatin1(ads::DbConnection::kDefaultSchemaSource)
                                     : schemaOverride;
    const QString dbPath = QDir(tmp.path()).filePath(QStringLiteral("data/adscale_test.sqlite"));

    out() << "ADScaleSystem 数据层自测（第三阶段：医院 / 患者 / 随访）\n";
    out() << "建库脚本：" << schemaSource << "\n";
    out() << "数据库  ：" << dbPath << "\n";
    out().flush();

    ads::DbConnection &db = ads::DbConnection::instance();
    ads::HospitalDao hospitalDao;
    ads::PatientDao patientDao;
    ads::VisitDao visitDao;

    // ------------------------------------------------------------ 建库与初始化
    section(QStringLiteral("建库与初始化"));
    check(db.open(dbPath, schemaSource), QStringLiteral("T01 首次启动建库成功"), db.lastError());
    check(db.isOpen(), QStringLiteral("T02 isOpen() 为真"), db.lastError());

    const QStringList expectedTables = {
        QStringLiteral("t_hospital"), QStringLiteral("t_patient"), QStringLiteral("t_visit"),
        QStringLiteral("t_sync_meta"), QStringLiteral("t_code_dict")};
    for (const QString &table : expectedTables) {
        const int found = scalarInt(
            QStringLiteral("SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND name='%1'").arg(table));
        check(found == 1, QStringLiteral("T03 表已创建：%1").arg(table));
    }

    const int dictCount = scalarInt(QStringLiteral("SELECT COUNT(*) FROM t_code_dict"));
    check(dictCount >= 20, QStringLiteral("T04 编码字典已初始化（%1 条）").arg(dictCount));

    const int fkOn = scalarInt(QStringLiteral("PRAGMA foreign_keys"));
    check(fkOn == 1, QStringLiteral("T04b 外键约束已开启"),
          QStringLiteral("PRAGMA foreign_keys=%1").arg(fkOn));

    // ------------------------------------------------------------ 医院
    section(QStringLiteral("医院表"));
    QVariantMap hospital;
    hospital.insert(QStringLiteral("hospital_code"), QStringLiteral("QD-001"));
    hospital.insert(QStringLiteral("hospital_name"), QStringLiteral("青岛市某三甲医院神经内科"));
    hospital.insert(QStringLiteral("address"), QStringLiteral("青岛市市南区"));
    hospital.insert(QStringLiteral("contact_person"), QStringLiteral("张主任"));

    QString err;
    const bool hospitalInserted = hospitalDao.insert(hospital, &err);
    check(hospitalInserted, QStringLiteral("T05 新增医院成功"), err);
    const int hospitalId = hospital.value(QStringLiteral("hospital_id")).toInt();
    check(hospitalId > 0, QStringLiteral("T05b 回写本机主键"),
          QStringLiteral("hospital_id=%1").arg(hospitalId));
    check(!hospital.value(QStringLiteral("hospital_uuid")).toString().isEmpty(),
          QStringLiteral("T05c 自动生成全局 UUID"));

    QVariantMap duplicate;
    duplicate.insert(QStringLiteral("hospital_code"), QStringLiteral("QD-001"));
    duplicate.insert(QStringLiteral("hospital_name"), QStringLiteral("重复编码的医院"));
    err.clear();
    check(!hospitalDao.insert(duplicate, &err), QStringLiteral("T06 医院编码重复被拒绝"), err);
    check(err.contains(QStringLiteral("已存在")), QStringLiteral("T06b 重复编码给出中文提示"), err);

    QVariantMap missingName;
    missingName.insert(QStringLiteral("hospital_code"), QStringLiteral("QD-999"));
    err.clear();
    check(!hospitalDao.insert(missingName, &err), QStringLiteral("T06c 缺必填字段被拒绝"), err);

    hospital.insert(QStringLiteral("hospital_name"), QStringLiteral("青岛市某三甲医院（改名）"));
    err.clear();
    check(hospitalDao.update(hospital, &err), QStringLiteral("T07 修改医院成功"), err);
    const QVariantMap hospitalAfterUpdate = hospitalDao.getById(hospitalId);
    check(hospitalAfterUpdate.value(QStringLiteral("hospital_name")).toString()
              == QStringLiteral("青岛市某三甲医院（改名）"),
          QStringLiteral("T07b 改名已落库"));
    check(hospitalAfterUpdate.value(QStringLiteral("row_version")).toInt() == 2,
          QStringLiteral("T07c row_version 自增为 2"),
          QStringLiteral("实际=%1").arg(hospitalAfterUpdate.value(QStringLiteral("row_version")).toInt()));

    QVariantMap notExist = hospital;
    notExist.insert(QStringLiteral("hospital_id"), 9999);
    err.clear();
    check(!hospitalDao.update(notExist, &err), QStringLiteral("T08 更新不存在的医院返回失败"), err);
    check(err.contains(QStringLiteral("未找到")), QStringLiteral("T08b 失败原因可读"), err);

    // ------------------------------------------------------------ 患者
    section(QStringLiteral("患者表"));
    QVariantMap patient;
    patient.insert(QStringLiteral("hospital_id"), hospitalId);
    patient.insert(QStringLiteral("patient_no"), QStringLiteral("P0001"));
    patient.insert(QStringLiteral("name"), QStringLiteral("张某某"));
    patient.insert(QStringLiteral("gender"), 1);
    patient.insert(QStringLiteral("birth_date"), QStringLiteral("1948-03-12"));
    patient.insert(QStringLiteral("education_years"), 9);
    patient.insert(QStringLiteral("phone1"), QStringLiteral("13800001111"));
    patient.insert(QStringLiteral("consent_signed"), 1);
    patient.insert(QStringLiteral("consent_date"), QStringLiteral("2026-12-01"));

    err.clear();
    const bool patientInserted = patientDao.insert(patient, &err);
    check(patientInserted, QStringLiteral("T10 新增患者成功"), err);
    const int patientId = patient.value(QStringLiteral("patient_id")).toInt();
    const QString patientUuid = patient.value(QStringLiteral("patient_uuid")).toString();
    check(patientId > 0 && !patientUuid.isEmpty(), QStringLiteral("T10b 回写主键与 UUID"));

    const QVariantMap loaded = patientDao.getByUuid(patientUuid);
    check(loaded.value(QStringLiteral("name")).toString() == QStringLiteral("张某某"),
          QStringLiteral("T11 按 UUID 读取患者"));
    check(loaded.value(QStringLiteral("education_years")).toInt() == 9,
          QStringLiteral("T11b 数值字段读写一致"));
    check(loaded.value(QStringLiteral("birth_date")).toString() == QStringLiteral("1948-03-12"),
          QStringLiteral("T11c 日期字段按 YYYY-MM-DD 存取"));

    check(patientDao.search(QStringLiteral("张"), -1).size() == 1,
          QStringLiteral("T12 按姓名模糊查询命中 1 条"),
          QStringLiteral("实际 %1 条").arg(patientDao.search(QStringLiteral("张"), -1).size()));
    check(patientDao.search(QStringLiteral("1380000"), -1).size() == 1,
          QStringLiteral("T12b 按手机号片段查询命中 1 条"));
    check(patientDao.search(QStringLiteral("P0001"), -1).size() == 1,
          QStringLiteral("T12c 按院内编号查询命中 1 条"));
    check(patientDao.search(QStringLiteral("%"), -1).isEmpty(),
          QStringLiteral("T12d 关键词 % 被转义，不会误命中全表"),
          QStringLiteral("实际 %1 条").arg(patientDao.search(QStringLiteral("%"), -1).size()));
    check(patientDao.search(QString(), hospitalId).size() == 1,
          QStringLiteral("T12e 按医院过滤查询命中 1 条"));

    QVariantMap sameLocalCode;
    sameLocalCode.insert(QStringLiteral("hospital_id"), hospitalId);
    sameLocalCode.insert(QStringLiteral("patient_no"), QStringLiteral("P0001"));
    sameLocalCode.insert(QStringLiteral("name"), QStringLiteral("李某某"));
    err.clear();
    check(!patientDao.insert(sameLocalCode, &err),
          QStringLiteral("T13 同一医院内院内编号重复被拒绝"), err);

    QVariantMap orphan;
    orphan.insert(QStringLiteral("hospital_id"), 9999);
    orphan.insert(QStringLiteral("name"), QStringLiteral("无医院患者"));
    err.clear();
    check(!patientDao.insert(orphan, &err), QStringLiteral("T14 建档医院不存在时外键拦截"), err);

    QVariantMap patientEdit = loaded;
    patientEdit.insert(QStringLiteral("occupation"), QStringLiteral("教师"));
    err.clear();
    check(patientDao.update(patientEdit, &err), QStringLiteral("T15 修改患者成功"), err);
    check(patientDao.getById(patientId).value(QStringLiteral("row_version")).toInt() == 2,
          QStringLiteral("T15b 患者 row_version 自增为 2"));
    check(patientDao.getById(patientId).value(QStringLiteral("occupation")).toString()
              == QStringLiteral("教师"),
          QStringLiteral("T15c 修改内容已落库"));

    // ------------------------------------------------------------ 随访
    section(QStringLiteral("随访表"));
    QVariantMap baseline;
    baseline.insert(QStringLiteral("patient_id"), patientId);
    baseline.insert(QStringLiteral("visit_date"), QStringLiteral("2026-12-01"));
    baseline.insert(QStringLiteral("researcher_name"), QStringLiteral("王某"));
    baseline.insert(QStringLiteral("informant_present"), 1);
    err.clear();
    check(visitDao.insert(baseline, &err), QStringLiteral("T16 新增基线随访成功"), err);
    check(baseline.value(QStringLiteral("visit_seq")).toInt() == 1,
          QStringLiteral("T16b 首访序号自动为 1"));
    check(baseline.value(QStringLiteral("hospital_id")).toInt() == hospitalId,
          QStringLiteral("T16c 医院按患者所属自动补齐"));
    check(baseline.value(QStringLiteral("status")).toInt() == 1,
          QStringLiteral("T16d 状态默认为 1 进行中"));

    QVariantMap followUp;
    followUp.insert(QStringLiteral("patient_id"), patientId);
    followUp.insert(QStringLiteral("visit_date"), QStringLiteral("2026-12-20"));
    followUp.insert(QStringLiteral("visit_type"), 2);
    err.clear();
    check(visitDao.insert(followUp, &err), QStringLiteral("T17 新增随访成功"), err);
    check(followUp.value(QStringLiteral("visit_seq")).toInt() == 2,
          QStringLiteral("T17b 第二个随访序号自动为 2"),
          QStringLiteral("实际=%1").arg(followUp.value(QStringLiteral("visit_seq")).toInt()));

    const QList<QVariantMap> visits = visitDao.listByPatient(patientId);
    check(visits.size() == 2, QStringLiteral("T18 按患者查到 2 条随访"));
    const QVariantMap latest = visitDao.latestByPatient(patientId);
    check(latest.value(QStringLiteral("visit_date")).toString() == QStringLiteral("2026-12-20"),
          QStringLiteral("T18b 最近随访按就诊日期取到 12-20"));
    check(visitDao.listByHospital(hospitalId).size() == 2,
          QStringLiteral("T18c 按医院查到 2 条随访"));

    QVariantMap visitEdit = latest;
    visitEdit.insert(QStringLiteral("status"), 2);
    err.clear();
    check(visitDao.update(visitEdit, &err), QStringLiteral("T19 修改随访状态成功"), err);
    check(visitDao.getById(latest.value(QStringLiteral("visit_id")).toInt())
              .value(QStringLiteral("status")).toInt() == 2,
          QStringLiteral("T19b 状态已改为 2 已完成"));

    // ------------------------------------------------------------ 事务
    section(QStringLiteral("事务"));
    check(db.beginTransaction(), QStringLiteral("T20 开启事务"), db.lastError());
    QVariantMap rolledBack;
    rolledBack.insert(QStringLiteral("hospital_code"), QStringLiteral("QD-TX"));
    rolledBack.insert(QStringLiteral("hospital_name"), QStringLiteral("事务回滚测试医院"));
    check(hospitalDao.insert(rolledBack), QStringLiteral("T20b 事务内插入成功"));
    check(db.rollback(), QStringLiteral("T20c 回滚事务"), db.lastError());
    check(hospitalDao.listAll().size() == 1, QStringLiteral("T20d 回滚后医院数仍为 1"),
          QStringLiteral("实际 %1 家").arg(hospitalDao.listAll().size()));

    // ------------------------------------------------------------ 软删除
    section(QStringLiteral("软删除"));
    check(patientDao.softDelete(patientId, &err), QStringLiteral("T21 软删除患者成功"), err);
    check(patientDao.getById(patientId).isEmpty(), QStringLiteral("T21b 软删除后按主键查不到"));
    check(patientDao.search(QString(), -1).isEmpty(), QStringLiteral("T21c 软删除后不出现在查询结果"));
    check(scalarInt(QStringLiteral("SELECT COUNT(*) FROM t_patient WHERE is_deleted=1")) == 1,
          QStringLiteral("T21d 只置标记不物理删行"));
    err.clear();
    check(!patientDao.softDelete(patientId, &err), QStringLiteral("T21e 重复删除返回失败"), err);

    // ------------------------------------------------------------ 幂等回归
    section(QStringLiteral("二次启动（幂等回归）"));
    db.close();
    check(!db.isOpen(), QStringLiteral("T22 关闭数据库"));
    err.clear();
    check(db.open(dbPath, schemaSource), QStringLiteral("T23 二次启动可正常打开数据库"), db.lastError());
    check(scalarInt(QStringLiteral("SELECT COUNT(*) FROM t_code_dict")) == dictCount,
          QStringLiteral("T23b 二次启动字典不重复插入"),
          QStringLiteral("首启 %1 条，二启 %2 条")
              .arg(dictCount)
              .arg(scalarInt(QStringLiteral("SELECT COUNT(*) FROM t_code_dict"))));

    check(hospitalDao.listAll().size() == 1, QStringLiteral("T24 二次启动后数据仍在"));
    QVariantMap secondHospital;
    secondHospital.insert(QStringLiteral("hospital_code"), QStringLiteral("QD-002"));
    secondHospital.insert(QStringLiteral("hospital_name"), QStringLiteral("第二家医院"));
    err.clear();
    check(hospitalDao.insert(secondHospital, &err), QStringLiteral("T24b 二次启动后可继续写入"), err);

    db.close();

    // ------------------------------------------------------------ 汇总
    out() << "\n=====================================\n";
    out() << "通过 " << g_passed << " 项，失败 " << g_failed << " 项\n";
    if (g_failed > 0) {
        out() << "失败明细：\n";
        for (const QString &line : g_failures) {
            out() << "  " << line << "\n";
        }
    } else {
        out() << "全部通过，退出码 0。\n";
    }
    out().flush();
    return g_failed == 0 ? 0 : 1;
}