#pragma once

#include <QFont>
#include <QFontInfo>
#include <QWheelEvent>

#include <algorithm>

namespace penta {

inline qreal editorPointSize(const QFont& font) {
    if (font.pointSizeF() > 0) return font.pointSizeF();
    const auto points = QFontInfo(font).pointSizeF();
    return points > 0 ? points : 12.0;
}

inline QFont boundedEditorFont(QFont font) {
    font.setPointSizeF(std::clamp(editorPointSize(font), 7.0, 72.0));
    return font;
}

// High-resolution wheels can send fractional notches. Retain them for this
// editor, and use a bounded pixel conversion when angleDelta is unavailable.
inline bool editorWheelZoom(QWheelEvent& event, int& remainder, QFont& adjusted) {
    if (!event.modifiers().testFlag(Qt::ControlModifier)) {
        remainder = 0;
        return false;
    }
    const int angle = event.angleDelta().y();
    const int pixels = event.pixelDelta().y();
    if (!angle && !pixels) return false;
    remainder += angle ? std::clamp(angle, -1200, 1200) : 8 * std::clamp(pixels, -150, 150);
    const int steps = remainder / 120;
    remainder %= 120;
    if (steps)
        adjusted.setPointSizeF(std::clamp(editorPointSize(adjusted) + steps, 7.0, 72.0));
    event.accept();
    return true;
}

} // namespace penta

