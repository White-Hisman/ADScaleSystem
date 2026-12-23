#ifndef GENERALINFOPAGE_H
#define GENERALINFOPAGE_H

#include "GeneralInfoData.h"

#include <QList>
#include <QMap>
#include <QPair>
#include <QStringList>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QDateEdit;
class QDoubleSpinBox;
class QFormLayout;
class QGroupBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;

namespace clinical {

class IGeneralInfoRepository;

/*!
 * 一般资料页面初版（D · 第三阶段）。
 *
 * 设计约束：
 *  - 只依赖 Qt Widgets 与 IGeneralInfoRepository，不引用主窗口、导航、数据库 DAO；
 *    因此即使 A 的框架或 C 的数据访问层有变动，本页面也能独立编译、独立运行
 *    （独立调试入口见 demo_main.cpp）。
 *  - 对框架只暴露 setContext/load/saveAsDraft/submit 与 3 个信号；
 *    已由 src/scales/clinical/ClinicalModulePage.cpp 转接进主窗口导航，
 *    接入代码不侵入本页面。
 *  - 数据落地全部经过 IGeneralInfoRepository；当前使用内存 Mock，
 *    C 的 DAO 合入后换成 SqlGeneralInfoRepository 即可。
 *
 * 覆盖范围：封面（p.1）、知情同意（p.2）、一般资料 A1–A10（p.3）。
 * 不含 HAMD/HAMA/SCD-Q9/GDS 及各量表计分（第四、五阶段）。
 */
class GeneralInfoPage : public QWidget
{
    Q_OBJECT

public:
    explicit GeneralInfoPage(IGeneralInfoRepository *repository, QWidget *parent = nullptr);
    ~GeneralInfoPage() override;

    //! 设置当前患者/随访上下文；patientId <= 0 表示新建，不会自动加载。
    void setContext(int patientId, int visitId);
    int patientId() const { return m_patientId; }
    int visitId() const { return m_visitId; }

    //! 从数据源加载当前上下文的数据；无上下文时清空为新建状态。
    bool load();
    bool saveAsDraft();
    bool submit();

    // 主程序统一管理六张表的操作栏与随访上下文。
    void setEmbeddedData(const GeneralInfoData &data);
    bool collectValidated(bool forSubmit, GeneralInfoData &data);

    bool isDirty() const { return m_dirty; }
    const GeneralInfoData &data() const { return m_data; }

    /*!
     * 只做校验、不在界面提示，返回可读的错误描述列表（空表示通过）。
     * 供测试数据自动核对与“保存前预检”使用，不改变页面状态。
     * forSubmit 为 true 时校验必填项，false 时只校验已填内容的格式。
     */
    QStringList validationMessages(bool forSubmit) const;

signals:
    void saveRequested(const clinical::GeneralInfoData &data);
    void submitted(const clinical::GeneralInfoData &data);
    void dirtyChanged(bool dirty);

private:
    void buildUi();
    void connectSignals();
    void applyDataToUi(const GeneralInfoData &data);
    GeneralInfoData collectDataFromUi() const;

    //! forSubmit 为 true 时校验必填项，false 时只校验已填内容的格式（草稿允许不完整）。
    QList<QPair<QWidget *, QString>> validate(bool forSubmit) const;
    bool runValidation(bool forSubmit);

    void updateConditionalRows();
    void updateConsentRows();
    void updateAgeLabel();
    void markDirty();
    void setDirty(bool dirty);
    void setStatus(const QString &text, bool isError = false);
    void refreshHeader();

    IGeneralInfoRepository *m_repository = nullptr;
    GeneralInfoData m_data;
    int m_patientId = -1;
    int m_visitId = -1;
    bool m_dirty = false;
    bool m_loading = false;

    QLabel *m_headerLabel = nullptr;
    QLabel *m_statusLabel = nullptr;
    QLabel *m_ageLabel = nullptr;
    QPushButton *m_saveButton = nullptr;
    QPushButton *m_submitButton = nullptr;
    QPushButton *m_reloadButton = nullptr;

    QFormLayout *m_socialForm = nullptr;

    QCheckBox *m_consentSigned = nullptr;
    QLineEdit *m_consentSubjectSign = nullptr;
    QDateEdit *m_consentSubjectDate = nullptr;
    QLineEdit *m_consentInvestigatorSign = nullptr;
    QDateEdit *m_consentInvestigatorDate = nullptr;

    QLineEdit *m_name = nullptr;
    QLineEdit *m_idCard = nullptr;
    QLineEdit *m_address = nullptr;
    QLineEdit *m_researcher = nullptr;
    QDateEdit *m_startDate = nullptr;
    QLineEdit *m_diagnosis = nullptr;
    QLineEdit *m_remark = nullptr;

    QComboBox *m_gender = nullptr;
    QDateEdit *m_birthDate = nullptr;
    QDoubleSpinBox *m_height = nullptr;
    QDoubleSpinBox *m_weight = nullptr;
    QSpinBox *m_education = nullptr;
    QComboBox *m_occupation = nullptr;
    QLineEdit *m_occupationOther = nullptr;
    QComboBox *m_occupationType = nullptr;
    QComboBox *m_marital = nullptr;
    QComboBox *m_caseSource = nullptr;
    QLineEdit *m_phone1 = nullptr;
    QLineEdit *m_phone2 = nullptr;
    QLineEdit *m_wechat = nullptr;

    QComboBox *m_living = nullptr;
    QWidget *m_coresidentContainer = nullptr;
    QMap<int, QCheckBox *> m_coresidentChecks; // 编码 -> 复选框
    QLineEdit *m_coresidentOther = nullptr;
    QComboBox *m_siblings = nullptr;
    QComboBox *m_friends = nullptr;
    QComboBox *m_neighbors = nullptr;
};

} // namespace clinical

#endif // GENERALINFOPAGE_H
