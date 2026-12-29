#ifndef ADS_NEUROPSYCH_MODULE_PAGE_H
#define ADS_NEUROPSYCH_MODULE_PAGE_H

#include "ui/forms/FieldSpec.h"

#include <QHash>
#include <QStringList>
#include <QWidget>

class QLabel;
class QListWidget;
class QStackedWidget;

namespace ads {

class ModuleContext;

namespace neuropsych {

class NeuropsychScalePage;

//! E 模块入口页：左侧 17 个量表导航，右侧按需创建 NeuropsychScalePage。
//! 仅创建当前选中的量表页面，避免启动时一次性构造 683 个字段控件。
class NeuropsychModulePage : public QWidget
{
    Q_OBJECT

public:
    explicit NeuropsychModulePage(ModuleContext *context, QWidget *parent = nullptr);
    NeuropsychModulePage(const FieldDictionary &dictionary,
                         ModuleContext *context,
                         QWidget *parent = nullptr);

    bool dictionaryLoaded() const;
    QString dictionaryError() const;
    QStringList availableScaleCodes() const;
    NeuropsychScalePage *openScale(const QString &scaleCode);
    NeuropsychScalePage *currentScalePage() const;
    QListWidget *scaleList() const;

private:
    void initUi();
    void showScaleAt(int index);

    ModuleContext *m_context = nullptr;
    FieldDictionary m_dictionary;
    bool m_dictionaryOk = false;
    QString m_dictionaryError;
    QListWidget *m_list = nullptr;
    QStackedWidget *m_stack = nullptr;
    QLabel *m_errorLabel = nullptr;
    QHash<QString, NeuropsychScalePage *> m_pages;
};

} // namespace neuropsych
} // namespace ads

#endif // ADS_NEUROPSYCH_MODULE_PAGE_H
