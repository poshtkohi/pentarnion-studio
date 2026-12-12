#pragma once

#include "runtime/interactive_controls.hpp"

#include <QColor>
#include <QCheckBox>
#include <QGuiApplication>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPen>
#include <QString>

#include <cmath>
#include <utility>

namespace penta::interactive_panel_theme {

inline double luminance(const QColor& color) {
    const auto linear = [](double c) {
        return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF()) +
        0.0722 * linear(color.blueF());
}

inline double contrast(const QColor& a, const QColor& b) {
    const auto [low, high] = std::minmax({luminance(a), luminance(b)});
    return (high + 0.05) / (low + 0.05);
}

inline QColor mix(const QColor& a, const QColor& b, double fraction) {
    const auto channel = [fraction](double x, double y) {
        return x + fraction * (y - x);
    };
    return QColor::fromRgbF(channel(a.redF(), b.redF()), channel(a.greenF(), b.greenF()),
                            channel(a.blueF(), b.blueF()));
}

inline QColor readableAccent(QColor requested, const QColor& background) {
    const QColor black(Qt::black), white(Qt::white);
    const auto target = contrast(background, black) > contrast(background, white) ? black : white;
    for (int step = 0; step < 10 && contrast(requested, background) < 4.5; ++step)
        requested = mix(requested, target, .20);
    return requested;
}

struct Colors {
    QColor surface, input, border, text, muted, track, chip, disabled, accent;
};

inline Colors colors(runtime::UiPanelTheme theme) {
    const bool dark = theme == runtime::UiPanelTheme::Graphite ||
        (theme == runtime::UiPanelTheme::Studio &&
         luminance(QGuiApplication::palette().color(QPalette::Window)) < .32);
    if (dark)
        return {QColor("#242a34"), QColor("#1b212b"), QColor("#4a5565"), QColor("#f0f4f8"),
                QColor("#bac6d4"), QColor("#4a596b"), QColor("#343f4e"), QColor("#a7b2c0"),
                QColor("#78c9dc")};
    if (theme == runtime::UiPanelTheme::Paper)
        return {QColor("#faf8f3"), QColor("#fffefa"), QColor("#d9d2c6"), QColor("#24241f"),
                QColor("#5b554a"), QColor("#ded6ca"), QColor("#efebe2"), QColor("#68635b"),
                QColor("#466379")};
    return {QColor("#f3f7fb"), QColor("#ffffff"), QColor("#d5deea"), QColor("#1b2939"),
            QColor("#4c5d70"), QColor("#d4dfeb"), QColor("#e6edf5"), QColor("#526376"),
            QColor("#186782")};
}

inline QColor accentColor(const runtime::UiPanelAppearance& appearance, const Colors& palette) {
    return appearance.accent.empty() ? palette.accent : QColor(QString::fromStdString(appearance.accent));
}

inline QColor contrastingInk(const QColor& background) {
    const QColor white(Qt::white), black(Qt::black);
    return contrast(background, white) >= contrast(background, black) ? white : black;
}

// Preserve Qt's native checkbox semantics, hit testing and keyboard handling.
// A tiny vector-painted indicator keeps checked and unchecked states legible
// under both desktop themes without requiring a themed image resource.
class Checkbox final : public QCheckBox {
public:
    using QCheckBox::QCheckBox;

    void setAppearance(const runtime::UiPanelAppearance& appearance) {
        m_colors = colors(appearance.theme);
        m_accent = accentColor(appearance, m_colors);
        m_focus = readableAccent(m_accent, m_colors.surface);
        update();
    }

    QSize sizeHint() const override { return {28,28}; }

protected:
    bool hitButton(const QPoint& point) const override { return QRect(0,0,width(),height()).contains(point); }

    void paintEvent(QPaintEvent*) override {
        const qreal x = layoutDirection() == Qt::LeftToRight ? 6.0 : width() - 22.0;
        const QRectF mark(x, (height() - 16) / 2.0, 16, 16);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        if (isEnabled() && hasFocus()) {
            painter.setPen(QPen(m_focus,1.7));
            painter.setBrush(Qt::NoBrush);
            painter.drawRoundedRect(mark.adjusted(-4,-4,4,4),5,5);
        }
        painter.setPen(QPen(isEnabled() ? m_focus : m_colors.disabled,1.2));
        painter.setBrush(isEnabled() ? (isChecked() ? m_accent : m_colors.input) : m_colors.chip);
        painter.drawRoundedRect(mark,3,3);
        if (isChecked()) {
            QPainterPath tick;
            tick.moveTo(mark.x() + 3.5, mark.y() + 8);
            tick.lineTo(mark.x() + 7, mark.y() + 11.2);
            tick.lineTo(mark.x() + 12.5, mark.y() + 4.7);
            painter.setPen(QPen(isEnabled() ? contrastingInk(m_accent) : m_colors.disabled,
                               1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter.drawPath(tick);
        }
    }

private:
    Colors m_colors;
    QColor m_accent, m_focus;
};

inline QString styleSheet(const runtime::UiPanelAppearance& appearance) {
    const auto palette = colors(appearance.theme);
    const auto accent = accentColor(appearance, palette);
    const auto accentInk = readableAccent(accent, palette.surface);
    const QColor white(Qt::white), black(Qt::black);
    const auto onAccent = contrastingInk(accent);
    const auto primaryHover = mix(accent, onAccent == white ? black : white, .12);
    const auto pendingBackground = mix(palette.surface, accentInk, .13);
    const auto pendingInk = readableAccent(accentInk, pendingBackground);
    QString css = QStringLiteral(R"QSS(
QFrame#interactiveControlPanel {
    background: @surface@; border: 1px solid @border@; border-radius: 8px;
}
#interactiveControlPanel QLabel {
    color: @text@; background: transparent; border: none;
}
#interactiveControlPanel QLabel#interactivePanelTitle { font-weight: bold; }
#interactiveControlPanel QLabel#interactivePanelStatus { color: @muted@; }
#interactiveControlPanel QLabel#interactiveControlValue {
    color: @muted@; background: @chip@; border-radius: 5px;
    padding: 3px 7px; min-width: 39px;
}
#interactiveControlPanel QLabel#interactiveControlValue[pending="true"] {
    color: @pendingInk@; background: @pending@; font-weight: bold;
}
#interactiveControlPanel QSlider {
    background: transparent; border: 2px solid transparent; border-radius: 5px; min-height: 25px;
}
#interactiveControlPanel QSlider:focus { border-color: @focus@; }
#interactiveControlPanel QSlider::groove:horizontal {
    background: @track@; height: 5px; border-radius: 2px;
}
#interactiveControlPanel QSlider::sub-page:horizontal { background: @focus@; border-radius: 2px; }
#interactiveControlPanel QSlider::handle:horizontal {
    background: @accent@; border: 2px solid @focus@;
    margin: -6px 0; width: 13px; border-radius: 8px;
}
#interactiveControlPanel QSlider::handle:horizontal:disabled,
#interactiveControlPanel QSlider::sub-page:horizontal:disabled { background: @track@; border-color: @disabled@; }
#interactiveControlPanel QComboBox, #interactiveControlPanel QPushButton {
    background: @input@; color: @text@; border: 1px solid @border@;
    border-radius: 5px; min-height: 24px; padding: 3px 10px;
}
#interactiveControlPanel QComboBox { padding-right: 23px; }
#interactiveControlPanel QComboBox QAbstractItemView {
    background: @input@; color: @text@; selection-background-color: @accent@;
    selection-color: @onAccent@;
}
#interactiveControlPanel QPushButton { min-width: 57px; }
#interactiveControlPanel QPushButton:hover { background: @chip@; }
#interactiveControlPanel QPushButton:pressed { background: @track@; }
#interactiveControlPanel QPushButton[primary="true"] {
    background: @accent@; color: @onAccent@; border-color: @focus@; font-weight: bold;
}
#interactiveControlPanel QPushButton[primary="true"]:hover,
#interactiveControlPanel QPushButton[primary="true"]:pressed { background: @hover@; }
#interactiveControlPanel QComboBox:focus, #interactiveControlPanel QPushButton:focus {
    border: 2px solid @focus@; padding-left: 9px; padding-top: 2px; padding-bottom: 2px;
}
#interactiveControlPanel QPushButton:focus { padding-right: 9px; }
#interactiveControlPanel QComboBox:focus { padding-right: 22px; }
#interactiveControlPanel QPushButton[primary="true"]:focus { border-color: @onAccent@; }
#interactiveControlPanel QComboBox:disabled, #interactiveControlPanel QPushButton:disabled,
#interactiveControlPanel QPushButton[primary="true"]:disabled {
    background: @chip@; color: @disabled@; border-color: @border@;
}
)QSS");
    const std::pair<const char*, QColor> replacements[] = {
        {"@surface@", palette.surface}, {"@input@", palette.input}, {"@border@", palette.border},
        {"@text@", palette.text}, {"@muted@", palette.muted}, {"@track@", palette.track},
        {"@chip@", palette.chip}, {"@disabled@", palette.disabled}, {"@accent@", accent},
        {"@focus@", accentInk}, {"@onAccent@", onAccent}, {"@hover@", primaryHover},
        {"@pending@", pendingBackground}, {"@pendingInk@", pendingInk}
    };
    for (const auto& [name, color] : replacements)
        css.replace(QString::fromLatin1(name), color.name());
    return css;
}
}
