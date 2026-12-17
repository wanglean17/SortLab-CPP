#include <cstdio>

#include <QApplication>
#include <QCommandLineParser>
#include <QPixmap>
#include <QStyleFactory>
#include <QTimer>

#include "MainWindow.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("SortLab"));
    QApplication::setApplicationVersion(QStringLiteral("0.4.0"));
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));

    QCommandLineParser parser;
    const QCommandLineOption smoke(QStringLiteral("smoke-test"),
                                   QStringLiteral("Self-check of the visualizer pipeline, then exit."));
    const QCommandLineOption shot(QStringLiteral("screenshot"),
                                  QStringLiteral("Save a window snapshot to <file> and exit."),
                                  QStringLiteral("file"));
    const QCommandLineOption theme(QStringLiteral("theme"), QStringLiteral("light | dark."),
                                   QStringLiteral("mode"));
    const QCommandLineOption view(QStringLiteral("view"), QStringLiteral("0 bars | 1 sprites | 2 scatter."),
                                  QStringLiteral("index"), QStringLiteral("0"));
    const QCommandLineOption progress(QStringLiteral("progress"), QStringLiteral("Playback position 0..1."),
                                      QStringLiteral("fraction"), QStringLiteral("0.5"));
    parser.addOptions({smoke, shot, theme, view, progress});
    parser.process(app);

    MainWindow window;
    if (parser.isSet(theme)) {
        window.applyTheme(parser.value(theme) == QStringLiteral("light") ? ThemeMode::Light : ThemeMode::Dark);
    }

    if (parser.isSet(smoke)) {
        QString error;
        const bool ok = window.runSelfCheck(&error);
        window.show();
        if (ok) {
            std::fputs("SMOKE-TEST OK\n", stdout);
        } else {
            std::fprintf(stdout, "SMOKE-TEST FAILED: %s\n", error.toUtf8().constData());
        }
        std::fflush(stdout);
        QTimer::singleShot(0, &app, [ok] { QApplication::exit(ok ? 0 : 1); });
        return QApplication::exec();
    }

    window.show();
    if (parser.isSet(shot)) {
        window.showPreview(parser.value(view).toInt(), parser.value(progress).toDouble());
        const QString path = parser.value(shot);
        QTimer::singleShot(250, &app, [&window, path] {
            const bool saved = window.grab().save(path);
            QApplication::exit(saved ? 0 : 2);
        });
    }
    return QApplication::exec();
}
