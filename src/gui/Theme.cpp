#include "Theme.h"

#include <QMap>

namespace Theme {

ThemePalette paletteFor(ThemeMode mode) {
    ThemePalette p;
    p.mode = mode;
    if (mode == ThemeMode::Dark) {
        p.window = QColor("#111827");
        p.surface = QColor("#1E293B");
        p.base = QColor("#0F172A");
        p.border = QColor("#334155");
        p.text = QColor("#E2E8F0");
        p.textMuted = QColor("#94A3B8");
        p.accent = QColor("#6366F1");
        p.accentText = QColor("#FFFFFF");
        p.normal = QColor("#64748B");
        p.inRange = QColor("#818CF8");
        p.compare = QColor("#FBBF24");
        p.swap = QColor("#FB6F5C");
        p.pivot = QColor("#A78BFA");
        p.sorted = QColor("#34D399");
        p.negative = QColor("#38BDF8");
        p.water = QColor("#0EA5E9");
    } else {
        p.window = QColor("#F8FAFC");
        p.surface = QColor("#FFFFFF");
        p.base = QColor("#FFFFFF");
        p.border = QColor("#CBD5E1");
        p.text = QColor("#0F172A");
        p.textMuted = QColor("#64748B");
        p.accent = QColor("#4F46E5");
        p.accentText = QColor("#FFFFFF");
        p.normal = QColor("#94A3B8");
        p.inRange = QColor("#6366F1");
        p.compare = QColor("#F59E0B");
        p.swap = QColor("#EF4F3C");
        p.pivot = QColor("#8B5CF6");
        p.sorted = QColor("#10B981");
        p.negative = QColor("#0284C7");
        p.water = QColor("#38BDF8");
    }
    return p;
}

QPalette makeQPalette(const ThemePalette& p) {
    QPalette pal;
    pal.setColor(QPalette::Window, p.window);
    pal.setColor(QPalette::WindowText, p.text);
    pal.setColor(QPalette::Base, p.base);
    pal.setColor(QPalette::AlternateBase, p.surface);
    pal.setColor(QPalette::Text, p.text);
    pal.setColor(QPalette::Button, p.surface);
    pal.setColor(QPalette::ButtonText, p.text);
    pal.setColor(QPalette::BrightText, QColor("#FFFFFF"));
    pal.setColor(QPalette::Highlight, p.accent);
    pal.setColor(QPalette::HighlightedText, p.accentText);
    pal.setColor(QPalette::ToolTipBase, p.surface);
    pal.setColor(QPalette::ToolTipText, p.text);
    pal.setColor(QPalette::PlaceholderText, p.textMuted);
    pal.setColor(QPalette::Link, p.accent);
    pal.setColor(QPalette::Light, p.surface.lighter(115));
    pal.setColor(QPalette::Mid, p.border);
    pal.setColor(QPalette::Dark, p.border.darker(130));
    pal.setColor(QPalette::Shadow, QColor(0, 0, 0));
    for (auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText}) {
        pal.setColor(QPalette::Disabled, role, p.textMuted);
    }
    return pal;
}

namespace {

QString rgba(const QColor& c, int alpha) {
    return QStringLiteral("rgba(%1, %2, %3, %4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(alpha);
}

}  // namespace

QString makeStyleSheet(const ThemePalette& p) {
    QString qss = QStringLiteral(R"(
QToolTip { background: @surface@; color: @text@; border: 1px solid @border@; padding: 4px 6px; }

QMainWindow, QDialog { background: @window@; }
QLabel { background: transparent; }

QTabWidget::pane { border: 1px solid @border@; border-radius: 8px; background: @window@; top: -1px; }
QTabBar { background: transparent; }
QTabBar::tab { background: transparent; color: @muted@; padding: 8px 20px; margin-right: 2px;
               border: 1px solid transparent; border-top-left-radius: 8px; border-top-right-radius: 8px; }
QTabBar::tab:hover:!selected { color: @text@; background: @surface@; }
QTabBar::tab:selected { color: @text@; background: @window@; border: 1px solid @border@;
                        border-bottom-color: @window@; border-top: 2px solid @accent@; font-weight: 600; }

QGroupBox { background: @surface@; border: 1px solid @border@; border-radius: 8px;
            margin-top: 12px; padding: 14px 8px 8px 8px; font-weight: 600; }
QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left; left: 10px; padding: 0 6px; color: @text@; }

QPushButton, QToolButton { background: @surface@; color: @text@; border: 1px solid @border@; border-radius: 6px;
                           padding: 5px 12px; min-height: 20px; }
QPushButton:hover, QToolButton:hover { border-color: @accent@; }
QPushButton:pressed, QToolButton:pressed { background: @window@; }
QPushButton:checked, QToolButton:checked { background: @accentSoft@; border-color: @accent@; color: @text@; }
QPushButton:disabled, QToolButton:disabled { color: @muted@; background: @window@; border-color: @border@; }
QToolButton#iconBtn { padding: 2px; min-height: 22px; }
QPushButton[accent="true"] { background: @accent@; color: @accentText@; border-color: @accent@; font-weight: 600; }
QPushButton[accent="true"]:hover { background: @accentHover@; }
QPushButton[accent="true"]:disabled { background: @border@; color: @muted@; }

QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QPlainTextEdit, QTextEdit {
    background: @base@; color: @text@; border: 1px solid @border@; border-radius: 6px; padding: 3px 8px;
    selection-background-color: @accent@; selection-color: @accentText@; min-height: 20px; }
QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus, QPlainTextEdit:focus, QTextEdit:focus {
    border: 1px solid @accent@; }
QLineEdit:disabled, QSpinBox:disabled, QComboBox:disabled { color: @muted@; background: @window@; }
QComboBox QAbstractItemView { background: @surface@; color: @text@; border: 1px solid @border@; outline: 0;
                              selection-background-color: @accent@; selection-color: @accentText@; }

QSpinBox { padding-right: 22px; }
QSpinBox::up-button, QSpinBox::down-button { subcontrol-origin: border; width: 20px; border: 0; background: transparent; }
QSpinBox::up-button { subcontrol-position: top right; border-top-right-radius: 6px; }
QSpinBox::down-button { subcontrol-position: bottom right; border-bottom-right-radius: 6px; }
QSpinBox::up-button:hover, QSpinBox::down-button:hover { background: @accentSoft@; }
QSpinBox::up-arrow { image: url(:/icons/chevron-up.svg); width: 10px; height: 10px; }
QSpinBox::down-arrow { image: url(:/icons/chevron-down.svg); width: 10px; height: 10px; }

QCheckBox { spacing: 8px; }
QCheckBox::indicator { width: 16px; height: 16px; border: 1px solid @muted@; border-radius: 4px; background: @base@; }
QCheckBox::indicator:hover { border-color: @accent@; }
QCheckBox::indicator:checked { background: @accent@; border-color: @accent@; image: url(:/icons/check.svg); }
QCheckBox::indicator:disabled { border-color: @border@; background: @window@; }
QCheckBox:disabled { color: @muted@; }

QHeaderView { background: @surface@; border: 0; }
QHeaderView::section { background: @surface@; color: @text@; border: 0; border-bottom: 1px solid @border@;
                       border-right: 1px solid @border@; padding: 6px 20px 6px 8px; font-weight: 600; }
QHeaderView::section:hover { background: @accentSoft@; }
QHeaderView::section:last { border-right: 0; }
QTableWidget, QTableView, QTreeView, QListView {
    background: @base@; color: @text@; border: 1px solid @border@; border-radius: 6px;
    gridline-color: @border@; alternate-background-color: @tableAlt@;
    selection-background-color: @accentSoft@; selection-color: @text@; outline: 0; }
QTableWidget::item, QTableView::item { padding: 4px 8px; border: 0; }
QTableWidget::item:selected, QTableView::item:selected { background: @accentSoft@; color: @text@; }
QTableCornerButton::section { background: @surface@; border: 0; border-bottom: 1px solid @border@;
                              border-right: 1px solid @border@; }

QSlider:horizontal { min-height: 26px; }
QSlider::groove:horizontal { height: 6px; background: @border@; border-radius: 3px; margin: 0 2px; }
QSlider::sub-page:horizontal { background: @accent@; border-radius: 3px; }
QSlider::handle:horizontal { background: @surface@; border: 2px solid @accent@; width: 14px; height: 14px;
                             margin: -6px -2px; border-radius: 9px; }
QSlider::handle:horizontal:hover { background: @accent@; }
QSlider::handle:horizontal:disabled { border-color: @border@; }

QScrollArea { background: transparent; border: 0; }
QAbstractScrollArea::corner { background: transparent; }
QScrollBar:vertical { background: transparent; width: 10px; margin: 0; }
QScrollBar::handle:vertical { background: @border@; border-radius: 5px; min-height: 28px; }
QScrollBar::handle:vertical:hover { background: @muted@; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 0; }
QScrollBar::handle:horizontal { background: @border@; border-radius: 5px; min-width: 28px; }
QScrollBar::handle:horizontal:hover { background: @muted@; }
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: transparent; }

QSplitter::handle { background: transparent; }
QSplitter::handle:horizontal { width: 8px; }
QSplitter::handle:hover { background: @accentSoft@; }

QFrame#banner { background: @bannerBg@; border: 1px solid @compare@; border-radius: 8px; }
QFrame#metricCard { background: @surface@; border: 1px solid @border@; border-radius: 8px; }
QFrame#playerBar { background: @surface@; border: 1px solid @border@; border-radius: 8px; }
QFrame#xrayPanel { background: @surface@; border: 1px solid @border@; border-radius: 8px; }
QFrame#raceToolbar { background: @surface@; border: 1px solid @border@; border-radius: 8px; }
QFrame#raceCard { background: @surface@; border: 1px solid @border@; border-radius: 8px; }
QFrame#benchToolbar { background: @surface@; border: 1px solid @border@; border-radius: 8px; }
QFrame#benchChartBar { background: @surface@; border: 1px solid @border@; border-radius: 6px; }
QFrame#debugNotice { background: @bannerBg@; border: 1px solid @compare@; border-radius: 6px; }
QFrame#algoScrollBox { background: @base@; border: 1px solid @border@; border-radius: 6px; }
QFrame#learnCard, QFrame#aboutCard { background: @surface@; border: 1px solid @border@; border-radius: 8px; }
QListWidget#algoNavList { background: @surface@; color: @text@; border: 1px solid @border@; border-radius: 8px; padding: 4px; outline: 0; }
QListWidget#algoNavList::item { padding: 6px 10px; border-radius: 5px; margin: 1px 0; }
QListWidget#algoNavList::item:hover:!selected { background: @tableAlt@; }
QListWidget#algoNavList::item:selected { background: @accentSoft@; color: @text@; font-weight: 600; }
QPushButton#quizOptionBtn { text-align: left; padding: 8px 14px; border-radius: 7px; background: @base@; border: 1px solid @border@; font-size: 13px; }
QPushButton#quizOptionBtn:hover:enabled { border-color: @accent@; background: @surface@; }
QPushButton#quizOptionBtn[state="selected"] { background: @accentSoft@; border: 1px solid @accent@; font-weight: 600; }
QPushButton#quizOptionBtn[state="correct"] { background: @okBg@; border: 1px solid @sorted@; font-weight: 600; }
QPushButton#quizOptionBtn[state="wrong"] { background: @errBg@; border: 1px solid @swap@; }
QFrame#quizExplain { background: @surface@; border: 1px solid @border@; border-radius: 8px; }
QFrame#quizExplain[kind="correct"] { background: @okBg@; border: 1px solid @sorted@; border-radius: 8px; }
QFrame#quizExplain[kind="wrong"] { background: @errBg@; border: 1px solid @swap@; border-radius: 8px; }
QPushButton#quizDotBtn { padding: 2px 0px; min-width: 28px; max-width: 34px; min-height: 22px; font-size: 11px; font-weight: 600; }
QPushButton#quizDotBtn[state="current"] { border: 1px solid @accent@; background: @accentSoft@; }
QPushButton#quizDotBtn[state="correct"] { border-color: @sorted@; background: @okBg@; color: @text@; }
QPushButton#quizDotBtn[state="wrong"] { border-color: @swap@; background: @errBg@; color: @text@; }
QProgressBar { background: @base@; border: 1px solid @border@; border-radius: 4px; text-align: center;
               min-height: 8px; max-height: 8px; }
QProgressBar::chunk { background: @accent@; border-radius: 3px; }
QProgressBar[finished="true"]::chunk { background: @sorted@; }
QProgressBar#benchProgress { min-height: 18px; max-height: 18px; border-radius: 6px; color: @text@; font-size: 11px; font-weight: 600; }
QProgressBar#benchProgress::chunk { border-radius: 5px; }
QPushButton#chipBtn { padding: 3px 6px; min-height: 18px; font-size: 11px; }
QLabel#sectionTitle { font-size: 12px; font-weight: 600; color: @text@; }
QLabel#errorHint { color: @swap@; font-size: 11px; }
QLabel#metricValue { font-size: 18px; font-weight: 700; }
QLabel#metricTitle { color: @muted@; font-size: 11px; }
QLabel#metricSub { color: @muted@; font-size: 10px; }
QLabel#hint { color: @muted@; }
QLabel#stubTitle { font-size: 20px; font-weight: 700; }
QPlainTextEdit#codeView { font-family: "Cascadia Mono", Consolas, "Courier New", monospace; font-size: 11px; }
)");

    const QMap<QString, QString> tokens{
        {QStringLiteral("window"), p.window.name()},
        {QStringLiteral("surface"), p.surface.name()},
        {QStringLiteral("base"), p.base.name()},
        {QStringLiteral("border"), p.border.name()},
        {QStringLiteral("text"), p.text.name()},
        {QStringLiteral("muted"), p.textMuted.name()},
        {QStringLiteral("accent"), p.accent.name()},
        {QStringLiteral("accentText"), p.accentText.name()},
        {QStringLiteral("accentHover"), p.accent.lighter(112).name()},
        {QStringLiteral("accentSoft"), rgba(p.accent, 55)},
        {QStringLiteral("compare"), p.compare.name()},
        {QStringLiteral("swap"), p.swap.name()},
        {QStringLiteral("sorted"), p.sorted.name()},
        {QStringLiteral("bannerBg"), rgba(p.compare, 36)},
        {QStringLiteral("okBg"), rgba(p.sorted, p.mode == ThemeMode::Dark ? 44 : 34)},
        {QStringLiteral("errBg"), rgba(p.swap, p.mode == ThemeMode::Dark ? 44 : 32)},
        {QStringLiteral("tableAlt"),
         (p.mode == ThemeMode::Dark ? QColor("#162033") : QColor("#F1F5F9")).name()},
    };
    for (auto it = tokens.cbegin(); it != tokens.cend(); ++it) {
        qss.replace(QStringLiteral("@%1@").arg(it.key()), it.value());
    }
    return qss;
}

}  // namespace Theme
