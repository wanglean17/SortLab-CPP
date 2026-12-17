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
    QApplication::setApplicationVersion(QStringLiteral("0.5.0"));
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));

    QCommandLineParser parser;
    const QCommandLineOption smoke(QStringLiteral("smoke-test"),
                                   QStringLiteral("Self-check of the visualizer pipeline, then exit."));
    const QCommandLineOption shot(QStringLiteral("screenshot"),
                                  QStringLiteral("Save a window snapshot to <file> and exit."),
                                  QStringLiteral("file"));
    const QCommandLineOption theme(QStringLiteral("theme"), QStringLiteral("light | dark."),
                                   QStringLiteral("mode"));
    const QCommandLineOption tab(QStringLiteral("tab"), QStringLiteral("vis | race."),
                                 QStringLiteral("name"), QStringLiteral("vis"));
    const QCommandLineOption view(QStringLiteral("view"),
                                  QStringLiteral("0 bars | 1 sprites | 2 scatter | 3 image."),
                                  QStringLiteral("index"), QStringLiteral("0"));
    const QCommandLineOption sizeOpt(QStringLiteral("size"), QStringLiteral("Array size n."),
                                     QStringLiteral("n"), QStringLiteral("-1"));
    const QCommandLineOption raceLayout(QStringLiteral("race-layout"),
                                        QStringLiteral("1x2 | 1x4 | 2x2."), QStringLiteral("grid"),
                                        QStringLiteral("2x2"));
    const QCommandLineOption progress(QStringLiteral("progress"), QStringLiteral("Playback position 0..1."),
                                      QStringLiteral("fraction"), QStringLiteral("0.5"));
    const QCommandLineOption algo(QStringLiteral("algo"), QStringLiteral("Algorithm id (e.g. heap, radix)."),
                                  QStringLiteral("id"));
    const QCommandLineOption dist(QStringLiteral("dist"), QStringLiteral("Distribution index (0..6)."),
                                  QStringLiteral("index"), QStringLiteral("-1"));
    const QCommandLineOption sprite(QStringLiteral("sprite"), QStringLiteral("Sprite index (0..3)."),
                                    QStringLiteral("index"), QStringLiteral("-1"));
    const QCommandLineOption stability(QStringLiteral("stability"),
                                       QStringLiteral("Enable stability strip/badges."));
    const QCommandLineOption code(QStringLiteral("code"), QStringLiteral("pseudo | cpp."),
                                  QStringLiteral("mode"), QStringLiteral("pseudo"));
    const QCommandLineOption midSwap(QStringLiteral("mid-swap"),
                                     QStringLiteral("Freeze at a Swap event at t = 0.5."));
    parser.addOptions(
        {smoke, shot, theme, tab, view, sizeOpt, raceLayout, progress, algo, dist, sprite, stability, code, midSwap});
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
        PreviewOptions opts;
        opts.tabIndex = (parser.value(tab) == QStringLiteral("race")) ? 1 : 0;
        opts.rendererIndex = parser.value(view).toInt();
        opts.size = parser.value(sizeOpt).toInt();
        opts.progress = parser.value(progress).toDouble();
        opts.algoId = parser.value(algo);
        opts.distIndex = parser.value(dist).toInt();
        opts.spriteIndex = parser.value(sprite).toInt();
        opts.showStability = parser.isSet(stability);
        opts.cppMode = (parser.value(code) == QStringLiteral("cpp"));
        opts.midSwap = parser.isSet(midSwap);
        const QString rl = parser.value(raceLayout);
        opts.raceLayout = (rl == QStringLiteral("1x2")) ? 0 : ((rl == QStringLiteral("1x4")) ? 1 : 2);
        window.showPreview(opts);
        const QString path = parser.value(shot);
        QTimer::singleShot(250, &app, [&window, path] {
            const bool saved = window.grab().save(path);
            QApplication::exit(saved ? 0 : 2);
        });
    }
    return QApplication::exec();
}
