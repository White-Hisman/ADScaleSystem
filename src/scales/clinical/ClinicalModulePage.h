#ifndef ADS_CLINICALMODULEPAGE_H
#define ADS_CLINICALMODULEPAGE_H

#include <QWidget>

#include <memory>

class QComboBox;
class QLabel;
class QPushButton;

namespace ads {
class ModuleContext;
}

namespace clinical {
class GeneralInfoPage;
class IGeneralInfoRepository;
}

namespace ads {

/*!
 * “临床资料与量表”模块的宿主页面（D · 第三阶段）。
 *
 * 职责划分：
 *  - 本页只做模块外壳：标题、状态说明、演示患者切换，以及把 GeneralInfoPage 放进来；
 *  - 真正的录入界面是 clinical::GeneralInfoPage，与独立自测程序用的是同一个类，
 *    不存在“演示一套、正式一套”。
 *
 * 第三阶段的边界：
 *  - 数据源为内存 Mock，不写 SQLite；C 的数据访问层合入后替换 repository 即可；
 *  - 患者上下文暂用演示 ID，第四阶段接入 IPatientService 与 IVisitService，
 *    届时改用患者的全局 uuid（与 A 的 PatientRecord 对齐）。
 */
class ClinicalModulePage : public QWidget
{
    Q_OBJECT

public:
    explicit ClinicalModulePage(ModuleContext *context, QWidget *parent = nullptr);
    ~ClinicalModulePage() override;

private:
    void buildUi();
    void seedDemoPatients();
    void reloadPatient();
    void onSaved(int patientId);
    void setStatus(const QString &text, bool isError = false);

    ModuleContext *m_context = nullptr;
    std::unique_ptr<clinical::IGeneralInfoRepository> m_repository;
    clinical::GeneralInfoPage *m_page = nullptr;
    QComboBox *m_patientBox = nullptr;
    QPushButton *m_reloadButton = nullptr;
    QLabel *m_statusLabel = nullptr;
};

} // namespace ads

#endif // ADS_CLINICALMODULEPAGE_H
