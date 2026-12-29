#include "PatientServiceAdapter.h"

#include "services/servicecontracts.h"

#include <QDate>

namespace {

// 服务未接入时给界面展示的统一文案。
QString noServiceMessage()
{
    return QStringLiteral("未接入患者数据服务（IPatientService），请检查服务注册");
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

} // namespace

PatientServiceAdapter::PatientServiceAdapter(ads::IPatientService *service)
    : m_service(service)
{
}

void PatientServiceAdapter::setService(ads::IPatientService *service)
{
    m_service = service;
    m_lastError.clear();
}

ads::IPatientService *PatientServiceAdapter::service() const
{
    return m_service;
}

bool PatientServiceAdapter::isAvailable() const
{
    return m_service != nullptr;
}

QString PatientServiceAdapter::lastError() const
{
    return m_lastError;
}

QVector<Patient> PatientServiceAdapter::all() const
{
    m_lastError.clear();

    if (!m_service) {
        m_lastError = noServiceMessage();
        return {};
    }

    const QVector<ads::PatientRecord> records = m_service->listPatients();
    QVector<Patient> result;
    result.reserve(records.size());
    for (const ads::PatientRecord &record : records)
        result.append(toPatient(record));

    return result;
}

int PatientServiceAdapter::count() const
{
    return all().size();
}

int PatientServiceAdapter::activeCount() const
{
    int total = 0;
    const QVector<Patient> items = all();
    for (const Patient &item : items) {
        if (item.status == PatientStatus::Active)
            ++total;
    }
    return total;
}

int PatientServiceAdapter::indexOf(const QVector<Patient> &items, const QString &code) const
{
    for (int index = 0; index < items.size(); ++index) {
        if (items.at(index).code == code || items.at(index).uuid == code)
            return index;
    }
    return -1;
}

bool PatientServiceAdapter::contains(const QString &code) const
{
    return indexOf(all(), code) >= 0;
}

Patient PatientServiceAdapter::get(const QString &code) const
{
    const QVector<Patient> items = all();
    const int index = indexOf(items, code);
    if (index < 0)
        return Patient();

    return items.at(index);
}

QString PatientServiceAdapter::nextCode() const
{
    int maxNumber = 0;
    const QString prefix = QStringLiteral("AD%1-").arg(QDate::currentDate().year());
    const QVector<Patient> items = all();

    for (const Patient &item : items) {
        const int dash = item.code.lastIndexOf(QChar('-'));
        if (dash < 0)
            continue;

        bool ok = false;
        const int number = item.code.mid(dash + 1).toInt(&ok);
        if (ok && number > maxNumber)
            maxNumber = number;
    }

    return prefix + QStringLiteral("%1").arg(maxNumber + 1, 4, 10, QChar('0'));
}

bool PatientServiceAdapter::add(const Patient &value, QString *error)
{
    m_lastError.clear();

    if (!m_service) {
        m_lastError = noServiceMessage();
        if (error)
            *error = m_lastError;
        return false;
    }

    Patient record = value;
    if (record.code.isEmpty())
        record.code = nextCode();

    const ads::PatientRecord payload = toRecord(record);
    const ads::ServiceResult result = m_service->addPatient(payload);
    if (result.ok) {
        if (error)
            error->clear();
        return true;
    }

    m_lastError = result.message.isEmpty() ? QStringLiteral("新增患者失败") : result.message;
    if (error)
        *error = m_lastError;
    return false;
}

bool PatientServiceAdapter::update(const Patient &value, QString *error)
{
    m_lastError.clear();

    if (!m_service) {
        m_lastError = noServiceMessage();
        if (error)
            *error = m_lastError;
        return false;
    }

    const QVector<Patient> items = all();
    const int index = indexOf(items, value.code);
    if (index < 0) {
        m_lastError = QStringLiteral("未找到病历号为 %1 的患者").arg(value.code);
        if (error)
            *error = m_lastError;
        return false;
    }

    ads::PatientRecord payload = toRecord(value);
    payload.uuid = items.at(index).uuid;

    const ads::ServiceResult result = m_service->updatePatient(payload);
    if (result.ok) {
        if (error)
            error->clear();
        return true;
    }

    m_lastError = result.message.isEmpty() ? QStringLiteral("更新患者失败") : result.message;
    if (error)
        *error = m_lastError;
    return false;
}

bool PatientServiceAdapter::remove(const QString &code, QString *error)
{
    m_lastError.clear();

    if (!m_service) {
        m_lastError = noServiceMessage();
        if (error)
            *error = m_lastError;
        return false;
    }

    const QVector<Patient> items = all();
    const int index = indexOf(items, code);
    if (index < 0) {
        m_lastError = QStringLiteral("未找到病历号为 %1 的患者").arg(code);
        if (error)
            *error = m_lastError;
        return false;
    }

    const ads::ServiceResult result = m_service->removePatient(items.at(index).uuid);
    if (result.ok) {
        if (error)
            error->clear();
        return true;
    }

    m_lastError = result.message.isEmpty() ? QStringLiteral("删除患者失败") : result.message;
    if (error)
        *error = m_lastError;
    return false;
}

QVector<Patient> PatientServiceAdapter::query(const PatientQuery &condition) const
{
    QVector<Patient> result;
    const QString keyword = condition.keyword.trimmed();

    const QVector<Patient> items = all();
    for (const Patient &item : items) {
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

Patient PatientServiceAdapter::toPatient(const ads::PatientRecord &record)
{
    Patient value;
    value.uuid = record.uuid;
    value.code = record.localCode.isEmpty() ? record.uuid : record.localCode;
    value.name = record.name;
    value.gender = record.gender;
    value.birth = record.birth;
    value.idCard = record.idCard;
    value.phone = record.phone;
    value.education = record.education;
    value.occupation = record.occupation;
    value.address = record.address;
    value.contactName = record.contactName;
    value.contactRelation = record.contactRelation;
    value.contactPhone = record.contactPhone;
    value.hospitalId = record.hospitalId;
    value.hospital = record.hospitalName.isEmpty() ? record.hospitalId : record.hospitalName;
    value.createdAt = record.createdAt;
    value.status = record.status.isEmpty() ? PatientStatus::Active : record.status;
    value.note = record.note;
    value.scaleDone = record.scaleDone;
    value.scaleTotal = record.scaleTotal;
    value.lastVisit = record.lastVisit;

    return value;
}

ads::PatientRecord PatientServiceAdapter::toRecord(const Patient &value)
{
    ads::PatientRecord record;
    record.uuid = value.uuid;
    record.localCode = value.code;
    record.name = value.name;
    record.gender = value.gender;
    record.birth = value.birth;
    record.idCard = value.idCard;
    record.phone = value.phone;
    record.education = value.education;
    record.occupation = value.occupation;
    record.address = value.address;
    record.contactName = value.contactName;
    record.contactRelation = value.contactRelation;
    record.contactPhone = value.contactPhone;
    // 建档医院：编码写 hospitalId（统一结果库按医院编码归集），名称只作显示。
    // D 反馈的「新建患者 hospitalId 为空」即在此补齐。
    record.hospitalId = value.hospitalId;
    record.hospitalName = value.hospital;
    record.status = value.status;
    record.note = value.note;
    record.createdAt = value.createdAt;
    record.lastVisit = value.lastVisit;
    record.scaleDone = value.scaleDone;
    record.scaleTotal = value.scaleTotal;

    return record;
}
