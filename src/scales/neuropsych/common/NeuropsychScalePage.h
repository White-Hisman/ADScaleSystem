#ifndef ADS_NEUROPSYCH_SCALE_PAGE_H
#define ADS_NEUROPSYCH_SCALE_PAGE_H

#include "data/ScaleStore.h"

#include <QWidget>

class FieldDictionary;
class PagedFormView;
class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QPushButton;

namespace ads {

class ModuleContext;

namespace neuropsych {

//! E 侧 17 个量表共用的字典驱动录入页面（第六阶段整改 E-02）。
//!
//! 页面完全由 resources/dict/fields.csv 的字段定义生成：
//!  - 使用 B 的 PagedFormView / FieldEditors 渲染 choice / choices /
//!    number / text / texts / date / time / duration 八种类型；
//!  - 上下文使用脱敏后的医院编码、患者标识、答卷标识与评估日期；
//!  - 草稿只调用 ScaleStore::saveDraft（本地扩展表）；
//!  - 通过校验（至少一个 core=1 字段已采集）后调用 ScaleStore::submitResponse
//!    写入统一结果层；
//!  - 已提交答卷只读，可“新建空白答卷”或从“已保存答卷”载入草稿/已提交卷。
//!
//! 本页面不自行修改量表评分规则：除 MMSE 总分外，派生/评定字段由录入者按
//! 数据字典填写；STT 练习耗时仅本地可见，不进入统一结果行。
class NeuropsychScalePage : public QWidget
{
    Q_OBJECT

public:
    bool canChangeRecord();
    explicit NeuropsychScalePage(const QString &scaleCode,
                                 const FieldDictionary *dictionary,
                                 ModuleContext *context = nullptr,
                                 QWidget *parent = nullptr);

    QString scaleCode() const;
    QString scaleTitle() const;
    PagedFormView *form() const;

    //! "none"（未保存）/ "draft" / "submitted" / "voided"
    QString savedState() const;
    int revision() const;
    QString responseId() const;
    QString patientId() const;
    QString statusMessage() const;
    QString lastError() const;
    bool lastPersistOk() const;

    //! 测试与跨模块跳转使用：直接设置当前答卷上下文。
    void setResponseContext(const QString &hospitalId,
                            const QString &patientId,
                            const QString &responseId,
                            const QString &assessmentDate);

    //! 保存草稿（本地扩展层）；返回是否成功。
    bool saveDraft();

    //! 校验并提交到统一结果表（首次提交 revision=1）。
    bool submitCurrent();

    //! 从本地会话/统一结果层载入已保存答卷。
    bool loadSaved(const QString &hospitalId, const QString &responseId);

    //! 清空页面并生成新的答卷标识。
    void startNewResponse();

private:
    void buildUi();
    void refreshSavedSessions();
    void updateEditingState();
    void syncSheetFromRows();
    void onFormSubmitted(bool ok, int errors);
    void onSaveDraftClicked();
    void onLoadClicked();
    void onNewClicked();
    bool buildSessionAndRecords(ScaleSessionRecord *session,
                                QVector<ScaleResultRecord> *records,
                                QString *error);
    QString generateResponseId() const;
    void setStatus(const QString &text, bool isError = false);

    ModuleContext *m_context = nullptr;
    const FieldDictionary *m_dictionary = nullptr;
    QString m_scaleCode;
    QString m_operatorId;
    QString m_statusText;
    QString m_lastError;
    QString m_state = QStringLiteral("none");
    int m_revision = 1;
    bool m_lastPersistOk = false;

    PagedFormView *m_form = nullptr;
    QLineEdit *m_hospitalEdit = nullptr;
    QLineEdit *m_patientEdit = nullptr;
    QLineEdit *m_responseEdit = nullptr;
    QDateEdit *m_dateEdit = nullptr;
    QString m_staffHospital;
    QComboBox *m_patientBox = nullptr;
    void refreshPatients();
    bool m_dirty = false;
    QComboBox *m_savedCombo = nullptr;
    QPushButton *m_loadButton = nullptr;
    QPushButton *m_newButton = nullptr;
    QLabel *m_statusLabel = nullptr;
    QVector<ScaleSessionRecord> m_savedSessions;
    ScaleStore m_store;
};

} // namespace neuropsych
} // namespace ads

#endif // ADS_NEUROPSYCH_SCALE_PAGE_H
