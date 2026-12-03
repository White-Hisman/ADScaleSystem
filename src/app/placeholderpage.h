#ifndef ADS_PLACEHOLDERPAGE_H
#define ADS_PLACEHOLDERPAGE_H

#include <QWidget>

class QFormLayout;
class QLabel;
class QPushButton;

namespace ads {

class IModule;

// 占位页：显示"未实现"说明而不是空白内容，满足第三阶段验收要求。
class PlaceholderPage : public QWidget
{
    Q_OBJECT

public:
    explicit PlaceholderPage(const IModule *module, QWidget *parent = nullptr);

signals:
    void backRequested();

private:
    void buildUi(const IModule *module);

    QLabel *m_title = nullptr;
    QLabel *m_badge = nullptr;
    QFormLayout *m_details = nullptr;
    QPushButton *m_back = nullptr;
};

} // namespace ads

#endif // ADS_PLACEHOLDERPAGE_H
