#include <cstdio>

#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>
#include <QPixmap>
#include <QStyleFactory>
#include <QTimer>

#include "MainWindow.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("SortLab"));
    QApplication::setApplicationVersion(QStringLiteral("1.0.1"));
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/app-icon.svg")));

    QCommandLineParser parser;
    const QCommandLineOption smoke(QStringLiteral("smoke-test"),
                                   QStringLiteral("Self-check of all tabs and pipelines, then exit."));
    const QCommandLineOption shot(QStringLiteral("screenshot"),
                                  QStringLiteral("Save a window snapshot to <file> and exit."),
                                  QStringLiteral("file"));
    const QCommandLineOption theme(QStringLiteral("theme"), QStringLiteral("light | dark."),
                                   QStringLiteral("mode"));
    const QCommandLineOption tab(QStringLiteral("tab"),
                                 QStringLiteral("vis | race | bench | learn | about."),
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
    const QCommandLineOption algo(QStringLiteral("algo"), QStringLiteral("Algorithm id (e.g. heap, tim)."),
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
    const QCommandLineOption benchSubTab(
        QStringLiteral("bench-subtab"),
        QStringLiteral("time | ops | speedup | memory | table."), QStringLiteral("name"),
        QStringLiteral("time"));
    const QCommandLineOption benchPreset(
        QStringLiteral("bench-preset"),
        QStringLiteral("default | inplace | all."), QStringLiteral("name"));
    const QCommandLineOption benchSizes(
        QStringLiteral("bench-sizes"),
        QStringLiteral("Comma-separated sizes for bench preview."), QStringLiteral("list"));
    const QCommandLineOption benchSort(
        QStringLiteral("bench-sort"),
        QStringLiteral("Sort summary table by column index."), QStringLiteral("col"),
        QStringLiteral("-1"));
    const QCommandLineOption linearScale(QStringLiteral("linear-scale"),
                                         QStringLiteral("Use Linear scale instead of Log-Log."));
    const QCommandLineOption noRefSlopes(QStringLiteral("no-ref-slopes"),
                                         QStringLiteral("Hide O(n)/O(n log n)/O(n^2) reference lines."));
    const QCommandLineOption learnSubTab(
        QStringLiteral("learn-subtab"),
        QStringLiteral("guide | matrix | quiz | guess."), QStringLiteral("name"),
        QStringLiteral("guide"));

    parser.addOptions({smoke, shot, theme, tab, view, sizeOpt, raceLayout, progress, algo, dist,
                       sprite, stability, code, midSwap, benchSubTab, benchPreset, benchSizes,
                       benchSort, linearScale, noRefSlopes, learnSubTab});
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
        const QString tabName = parser.value(tab);
        if (tabName == QStringLiteral("about")) {
            const QString aboutPath = parser.value(shot);
            QTimer::singleShot(150, &app, [&window, aboutPath] {
                QApplication::exit(window.saveAboutScreenshot(aboutPath) ? 0 : 2);
            });
            return QApplication::exec();
        }
        if (tabName == QStringLiteral("race")) {
            opts.tabIndex = 1;
        } else if (tabName == QStringLiteral("bench")) {
            opts.tabIndex = 2;
        } else if (tabName == QStringLiteral("learn")) {
            opts.tabIndex = 3;
        } else {
            opts.tabIndex = 0;
        }

        const QString bs = parser.value(benchSubTab);
        if (bs == QStringLiteral("ops")) {
            opts.benchSubTab = 1;
        } else if (bs == QStringLiteral("speedup")) {
            opts.benchSubTab = 2;
        } else if (bs == QStringLiteral("memory")) {
            opts.benchSubTab = 3;
        } else if (bs == QStringLiteral("table") || bs == QStringLiteral("tables")) {
            opts.benchSubTab = 4;
        } else {
            opts.benchSubTab = 0;
        }

        const QString ls = parser.value(learnSubTab);
        if (ls == QStringLiteral("matrix")) {
            opts.learnSubTab = 1;
        } else if (ls == QStringLiteral("quiz")) {
            opts.learnSubTab = 2;
        } else if (ls == QStringLiteral("guess")) {
            opts.learnSubTab = 3;
        } else {
            opts.learnSubTab = 0;
        }

        opts.benchLogScale = !parser.isSet(linearScale);
        opts.benchRefSlopes = !parser.isSet(noRefSlopes);
        opts.benchPreset = parser.value(benchPreset);
        opts.benchSizes = parser.value(benchSizes);
        opts.benchSortCol = parser.value(benchSort).toInt();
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
