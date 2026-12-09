#ifndef PATIENTMODULEWINDOW_H
#define PATIENTMODULEWINDOW_H

#include <QWidget>

class PatientDetailPage;
class PatientFormPage;
class PatientListPage;
class PatientQueryPage;
class PatientStore;

class QButtonGroup;
class QListWidget;
class QStackedWidget;

class PatientModuleWindow : public QWidget
{
    Q_OBJECT

public:
    explicit PatientModuleWindow(bool embedded = false, QWidget *parent = nullptr);

    void showList();
    void showQuery();
    void openCreate();
    void openEdit(const QString &code);
    void openDetail(const QString &code, int returnIndex);
    PatientFormPage *formPage() const;

private:
    QWidget *buildSideBar();
    QWidget *buildTabStrip();
    void syncNav(int index);

    void backToList();

    PatientStore *m_store = nullptr;
    PatientListPage *m_listPage = nullptr;
    PatientQueryPage *m_queryPage = nullptr;
    PatientFormPage *m_formPage = nullptr;
    PatientDetailPage *m_detailPage = nullptr;
    QStackedWidget *m_stack = nullptr;
    QListWidget *m_nav = nullptr;
    QButtonGroup *m_tabs = nullptr;
    bool m_embedded = false;
    int m_detailReturn = 0;
};

#endif