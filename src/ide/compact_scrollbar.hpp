#pragma once

#include <QAbstractScrollArea>
#include <QApplication>
#include <QScrollBar>

namespace penta {
inline constexpr int compactScrollBarExtent = 8;

inline const QString& compactScrollBarStyleSheet() {
    static const auto style = QStringLiteral(
        "QScrollBar:vertical {background:#f1f4f6;width:%1px;margin:0;}"
        "QScrollBar:horizontal {background:#f1f4f6;height:%1px;margin:0;}"
        "QScrollBar::handle:vertical {background:#a1b3bf;border:1px solid #f1f4f6;border-radius:4px;min-height:24px;}"
        "QScrollBar::handle:horizontal {background:#a1b3bf;border:1px solid #f1f4f6;border-radius:4px;min-width:24px;}"
        "QScrollBar::handle:hover {background:#7899ad;}"
        "QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical {height:0;}"
        "QScrollBar::add-line:horizontal,QScrollBar::sub-line:horizontal {width:0;}"
        "QScrollBar::add-page,QScrollBar::sub-page {background:none;}"
    ).arg(compactScrollBarExtent);
    return style;
}

inline void installStudioScrollBarStyle(QApplication& application) {
    application.setStyleSheet(application.styleSheet()+QLatin1Char('\n')+compactScrollBarStyleSheet());
}

inline void setCompactScrollBar(QScrollBar& scrollBar) {
    scrollBar.setStyleSheet(compactScrollBarStyleSheet());
    scrollBar.setCursor(Qt::ArrowCursor);
}

inline void setCompactScrollBars(QAbstractScrollArea& area) {
    setCompactScrollBar(*area.horizontalScrollBar());
    setCompactScrollBar(*area.verticalScrollBar());
}
}
