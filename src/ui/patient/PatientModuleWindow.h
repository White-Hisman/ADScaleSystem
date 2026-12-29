#ifndef PATIENTMODULEWINDOW_H
#define PATIENTMODULEWINDOW_H

#include <QWidget>

#include <functional>

namespace ads {
class IHospitalService;
class IPatientService;
}

class PatientDetailPage;
class PatientFormPage;
class PatientListPage;
class PatientQueryPage;
class PatientServiceAdapter;

class QButtonGroup;
class QLabel;
class QListWidget;
class QStackedWidget;

class PatientModuleWindow : public QWidget
{
    Q_OBJECT

public:
    // 通过服务注入构造：患者数据全部经 IPatientService 读写，建档医院经
    // IHospitalService 读取（为空时表单拦截保存并说明原因）。
    // service 为空时界面进入“未接入服务”状态，只读且给出明确提示。
    explicit PatientModuleWindow(ads::IPatientService *service, ads::IHospitalService *hospitals,
                                 bool embedded = false, QWidget *parent = nullptr);
    // 兼容旧调用：不注入医院服务。
    explicit PatientModuleWindow(ads::IPatientService *service, bool embedded = false,
                                 QWidget *parent = nullptr);
    // 兼容旧调用的无服务构造，等价于传入 nullptr。
    explicit PatientModuleWindow(bool embedded = false, QWidget *parent = nullptr);

    void showList();
    void showQuery();
    void openCreate();
    void openEdit(const QString &code);
    void openDetail(const QString &code, int returnIndex);
    PatientFormPage *formPage() const;
    PatientDetailPage *detailPage() const;

    bool hasPatientService() const;

    // 跨模块跳转（量表录入）由外部注入，界面层不直接依赖 ModuleContext。
    void setActivationHandler(std::function<void(const QString &)> handler);
    // 供测试与调试直接触发一次跳转，返回是否已交给外部处理。
    bool triggerOpenScale(const QString &patientUuid);

private:
    void setup(ads::IPatientService *service, ads::IHospitalService *hospitals, bool embedded);
    QWidget *buildSideBar();
    QWidget *buildTabStrip();
    void syncNav(int index);
    void reloadHospitals();

    void backToList();

    PatientServiceAdapter *m_repo = nullptr;
    ads::IHospitalService *m_hospitals = nullptr;
    PatientListPage *m_listPage = nullptr;
    PatientQueryPage *m_queryPage = nullptr;
    PatientFormPage *m_formPage = nullptr;
    PatientDetailPage *m_detailPage = nullptr;
    QLabel *m_serviceNotice = nullptr;
    QStackedWidget *m_stack = nullptr;
    QListWidget *m_nav = nullptr;
    QButtonGroup *m_tabs = nullptr;
    bool m_embedded = false;
    int m_detailReturn = 0;
    std::function<void(const QString &)> m_activation;
};

#endif
