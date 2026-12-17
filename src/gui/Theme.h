#pragma once
// Light / dark theme: color palette (Slate / Indigo), QPalette and QSS generation.

#include <QColor>
#include <QPalette>
#include <QString>

enum class ThemeMode { Light, Dark };

struct ThemePalette {
    ThemeMode mode = ThemeMode::Dark;

    // UI surfaces
    QColor window;      // window background
    QColor surface;     // cards, canvas, group boxes
    QColor base;        // input fields
    QColor border;
    QColor text;
    QColor textMuted;
    QColor accent;      // indigo
    QColor accentText;

    // Element states in the visualizer
    QColor normal;
    QColor inRange;     // active subarray
    QColor compare;     // amber
    QColor swap;        // coral (swap / write)
    QColor pivot;       // violet
    QColor sorted;      // emerald
    QColor negative;    // cold tint for negative values
    QColor water;       // "water line" of the sprite view
};

namespace Theme {

[[nodiscard]] ThemePalette paletteFor(ThemeMode mode);
[[nodiscard]] QPalette makeQPalette(const ThemePalette& p);
[[nodiscard]] QString makeStyleSheet(const ThemePalette& p);

}  // namespace Theme
