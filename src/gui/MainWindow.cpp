#include "MainWindow.h"

#include <QFuture>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QSvgRenderer>
#include <QVBoxLayout>
#include <QWidget>
#include <QtConcurrent/QtConcurrentRun>

#include "core/ArrayGenerator.h"

namespace {

constexpr char kLogoSvg[] =
    R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 80 40">)"
    R"(<rect x="2"  y="30" width="12" height="8"  fill="#4caf50"/>)"
    R"(<rect x="18" y="22" width="12" height="16" fill="#4caf50"/>)"
    R"(<rect x="34" y="14" width="12" height="24" fill="#4caf50"/>)"
    R"(<rect x="50" y="8"  width="12" height="30" fill="#4caf50"/>)"
    R"(<rect x="66" y="2"  width="12" height="36" fill="#4caf50"/></svg>)";

}  // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("SortLab"));

    auto* central = new QWidget(this);
    auto* layout = new QVBoxLayout(central);

    // Exercise Qt Svg: render the inline logo into a pixmap.
    QSvgRenderer renderer{QByteArray(kLogoSvg)};
    QPixmap pixmap(160, 80);
    pixmap.fill(Qt::transparent);
    {
        QPainter painter(&pixmap);
        renderer.render(&painter);
    }
    auto* logo = new QLabel(central);
    logo->setPixmap(pixmap);
    layout->addWidget(logo, 0, Qt::AlignHCenter);

    // Exercise Qt Concurrent + sortlab_core linkage.
    QFuture<std::size_t> future = QtConcurrent::run([] {
        sortlab::GeneratorConfig config;
        config.size = 1000;
        return sortlab::ArrayGenerator::generate(config).size();
    });
    const auto generated = static_cast<qulonglong>(future.result());

#ifdef SORTLAB_HAS_MULTIMEDIA
    const QString audio = QStringLiteral("Qt Multimedia");
#else
    const QString audio = QStringLiteral("резервный (winmm / заглушка)");
#endif

    auto* info = new QLabel(QStringLiteral("SortLab — каркас этапа 1\nQt %1, звук: %2\n"
                                           "Тестовый массив: %3 элементов")
                                .arg(QString::fromLatin1(qVersion()), audio)
                                .arg(generated),
                            central);
    info->setAlignment(Qt::AlignCenter);
    layout->addWidget(info);

    setCentralWidget(central);
    resize(640, 400);
}
