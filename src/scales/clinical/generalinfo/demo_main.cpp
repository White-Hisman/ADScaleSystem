// 一般资料页面的独立自测入口（D · 第三阶段）。
//
// 目的：脱离主窗口单独调试页面本身（布局、条件显示、校验），不启动 A 的框架。
// 正式程序已通过 src/scales/clinical/ClinicalModule.cpp 接入导航；
// 本文件只参与 GeneralInfoDemo 目标，不参与发布目标。
#include "GeneralInfoPage.h"
#include "MockGeneralInfoRepository.h"

#include <QApplication>
#include <QComboBox>
#include <QDate>
#include <QLabel>
#include <QMainWindow>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

using clinical::GeneralInfoData;
using clinical::GeneralInfoPage;
using clinical::MockGeneralInfoRepository;

namespace {

int seedPatient(MockGeneralInfoRepository *repository, const GeneralInfoData &data)
{
    GeneralInfoData copy = data;
    QString error;
    if (!repository->saveDraft(&copy, &error))
        qWarning("写入演示数据失败：%s", qUtf8Printable(error));
    return copy.patientId;
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    MockGeneralInfoRepository repository;

    // 以下均为虚构演示数据，不含真实患者信息。
    GeneralInfoData withFamily;
    withFamily.name = QStringLiteral("王秀兰");
    withFamily.gender = 2;
    withFamily.birthDate = QDate(1948, 3, 12);
    withFamily.heightCm = 158.0;
    withFamily.weightKg = 55.5;
    withFamily.educationYears = 6;
    withFamily.occupation = 3;
    withFamily.occupationType = 2;
    withFamily.maritalStatus = 1;
    withFamily.livingArrangement = 2;   // 与家人同住 -> A9.2 显示
    withFamily.coresidents = {1, 2, 5};
    withFamily.coresidentsOther = QStringLiteral("保姆");  // 含“其他” -> 说明显示
    withFamily.siblings = 2;
    withFamily.friends = 3;
    withFamily.neighbors = 4;
    withFamily.phone1 = QStringLiteral("13800000001");
    withFamily.address = QStringLiteral("示例市示例区示例路 1 号");
    withFamily.researcher = QStringLiteral("示例研究者");
    withFamily.startDate = QDate(2026, 12, 2);
    withFamily.caseSource = 2;
    withFamily.consentSigned = true;
    withFamily.consentSubjectSign = QStringLiteral("王秀兰");
    withFamily.consentSubjectDate = QDate(2026, 12, 2);
    withFamily.consentInvestigatorSign = QStringLiteral("示例研究者");
    withFamily.consentInvestigatorDate = QDate(2026, 12, 2);
    const int idWithFamily = seedPatient(&repository, withFamily);

    GeneralInfoData livingAlone;
    livingAlone.name = QStringLiteral("李国强");
    livingAlone.gender = 1;
    livingAlone.birthDate = QDate(1942, 11, 5);
    livingAlone.educationYears = 0;      // 有效数值 0，必须能与“未填写”区分
    livingAlone.livingArrangement = 1;   // 独居 -> A9.2 隐藏并清空
    livingAlone.siblings = 1;
    livingAlone.friends = 1;
    livingAlone.neighbors = 1;
    livingAlone.caseSource = 1;
    livingAlone.startDate = QDate(2026, 12, 1);
    const int idLivingAlone = seedPatient(&repository, livingAlone);

    auto *window = new QMainWindow;
    window->setWindowTitle(QStringLiteral("一般资料页面自测（D · 第三阶段）"));

    auto *central = new QWidget;
    auto *layout = new QVBoxLayout(central);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(6);

    auto *hint = new QLabel(
        QStringLiteral("数据源：内存 Mock（C 的数据访问层合入后替换为 SqlGeneralInfoRepository，页面无需改动）"),
        central);
    hint->setWordWrap(true);
    hint->setForegroundRole(QPalette::PlaceholderText);

    auto *patientBox = new QComboBox(central);
    patientBox->addItem(QStringLiteral("王秀兰（与家人同住，含“其他”说明）"), idWithFamily);
    patientBox->addItem(QStringLiteral("李国强（独居，受教育年限 0 年）"), idLivingAlone);

    auto *page = new GeneralInfoPage(&repository, central);

    layout->addWidget(hint);
    layout->addWidget(patientBox);
    layout->addWidget(page, 1);
    window->setCentralWidget(central);

    QObject::connect(patientBox, &QComboBox::currentIndexChanged, page, [page, patientBox]() {
        page->setContext(patientBox->currentData().toInt(), -1);
        page->load();
    });

    page->setContext(idWithFamily, -1);
    page->load();

    window->resize(900, 820);
    window->show();

    // 可选：--shot <文件> 导出界面截图后退出，便于阶段验收与 PR 附件留证。
    const QStringList arguments = QCoreApplication::arguments();
    const int shotIndex = arguments.indexOf(QStringLiteral("--shot"));
    if (shotIndex >= 0 && shotIndex + 1 < arguments.size()) {
        const QString target = arguments.at(shotIndex + 1);
        QTimer::singleShot(800, window, [window, target]() {
            QCoreApplication::processEvents();
            window->repaint();
            const bool saved = window->grab().save(target);
            qInfo("截图%s：%s", saved ? "已保存" : "保存失败", qUtf8Printable(target));
            QCoreApplication::quit();
        });
    }

    return QApplication::exec();
}
