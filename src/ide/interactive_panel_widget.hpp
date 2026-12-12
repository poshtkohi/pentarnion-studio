#pragma once

#include "interactive_panel_theme.hpp"
#include "runtime/interactive_controls.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QCursor>
#include <QEvent>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QStyle>
#include <QTimer>

#include <limits>
#include <map>
#include <optional>

namespace penta {

// Presentation only. The worker owns all Studio slots and callback execution.
class InteractivePanelWidget final : public QFrame {
public:
    using Submit = std::function<bool(const runtime::UiInput&)>;
    using Persist = std::function<void(const runtime::UiPanelSnapshot&)>;
    using Stop = std::function<void()>;

    InteractivePanelWidget(runtime::UiPanelSnapshot spec, bool active,
                       Submit submit, Persist persist, Stop stop, QWidget* parent, bool resumeOnInput=false)
        : QFrame(parent), m_spec(std::move(spec)), m_live(active), m_resumeOnInput(resumeOnInput),
          m_submit(std::move(submit)), m_persist(std::move(persist)), m_stop(std::move(stop)) {
        setObjectName(QStringLiteral("interactiveControlPanel"));
        setProperty("panelKey", QString::fromStdString(m_spec.key));
        setFrameShape(QFrame::StyledPanel);
        setCursor(Qt::ArrowCursor);
        auto* form = new QFormLayout(this);
        form->setContentsMargins(14, 12, 14, 12);
        form->setHorizontalSpacing(16);
        form->setVerticalSpacing(8);
        form->setRowWrapPolicy(QFormLayout::WrapLongRows);
        form->setLabelAlignment(Qt::AlignLeft);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        m_title = new QLabel(this);
        m_title->setObjectName(QStringLiteral("interactivePanelTitle"));
        m_title->setTextFormat(Qt::PlainText);
        m_title->setWordWrap(true);
        form->addRow(m_title);
        bool stagedInputs = false;
        QPushButton* runButton = nullptr;
        for (const auto& control : m_spec.controls) {
            auto widget = makeControl(control);
            if (widget) {
                widget->setAccessibleName(QString::fromStdString(control.label));
                widget->setProperty("controlKey", QString::fromStdString(control.key));
                if (control.kind == runtime::UiControlKind::Button) {
                    if (control.runRole) runButton = static_cast<QPushButton*>(widget);
                    else {
                        auto* actionRow = new QWidget(this);
                        auto* actions = new QHBoxLayout(actionRow);
                        actions->setContentsMargins(0, 0, 0, 0);
                        actions->addStretch();
                        actions->addWidget(widget);
                        form->addRow(actionRow);
                    }
                } else {
                    auto* holder = new QWidget(this);
                    auto* box = new QHBoxLayout(holder);
                    box->setContentsMargins(0, 0, 0, 0);
                    box->addWidget(widget, 1);
                    auto& entry = m_controls.at(control.key);
                    entry.annotation = new QLabel(holder);
                    entry.annotation->setTextFormat(Qt::PlainText);
                    entry.annotation->setObjectName(QStringLiteral("interactiveControlValue"));
                    entry.annotation->setAlignment(Qt::AlignCenter);
                    entry.annotation->setProperty("pending",false);
                    box->addWidget(entry.annotation);
                    auto* label = new QLabel(QString::fromStdString(control.label), this);
                    label->setTextFormat(Qt::PlainText);
                    label->setBuddy(widget);
                    form->addRow(label, holder);
                }
            }
            stagedInputs = stagedInputs || control.update == runtime::UiUpdate::Run;
            if (control.staged) m_drafts.emplace(control.key, *control.staged);
        }
        if (stagedInputs && !runButton) {
            runButton = new QPushButton(tr("Run"), this);
            runButton->setObjectName(QStringLiteral("implicitInteractiveRun"));
            runButton->setEnabled(active);
            connect(runButton, &QPushButton::clicked, this, [this]{ action({}, true); });
        }
        m_status = new QLabel(this);
        m_status->setObjectName(QStringLiteral("interactivePanelStatus"));
        m_status->setTextFormat(Qt::PlainText);
        m_status->setWordWrap(true);
        auto* footer = new QWidget(this);
        auto* footerLayout = new QHBoxLayout(footer);
        footerLayout->setContentsMargins(0, 0, 0, 0);
        footerLayout->addWidget(m_status, 1);
        auto* stopButton = new QPushButton(tr("Stop"), footer);
        stopButton->setEnabled(active);
        footerLayout->addWidget(stopButton);
        if (runButton) {
            runButton->setProperty("primary",true);
            footerLayout->addWidget(runButton);
        }
        connect(stopButton, &QPushButton::clicked, this, [this] {
            if (m_stop) m_stop();
            else stopPendingInputs();
        });
        form->addRow(footer);
        m_dragTimer.setInterval(50);
        m_dragTimer.setSingleShot(true);
        connect(&m_dragTimer, &QTimer::timeout, this, [this]{ flushMotion(); });
        applyAppearance();
        refresh();
        auto status = active ? readyText() : tr("Saved settings. Run the defining group to enable controls.");
        if (resumeOnInput && m_drafts.empty()) status=tr("Ready · calculations resume on first use");
        if (!m_spec.restoreDiagnostic.empty())
            status += QStringLiteral(" · ") + QString::fromStdString(m_spec.restoreDiagnostic);
        setStatus(status);
    }

    void accept(const runtime::UiPanelSnapshot& spec) {
        const bool restyle = m_spec.appearance != spec.appearance;
        m_spec = spec;
        if (restyle) applyAppearance();
        for (auto it=m_submitted.begin(); it!=m_submitted.end();) {
            const auto* item = find(it->first);
            if (!item || item->value!=it->second) { ++it; continue; }
            if (m_resumeOnInput) {
                const auto draft=m_drafts.find(it->first);
                if (draft!=m_drafts.end() && draft->second==it->second) m_drafts.erase(draft);
            }
            it=m_submitted.erase(it);
        }
        refresh();
        saveDisplay();
    }

    void finished(const QString& failure, bool cancelled, bool pending) {
        if (!failure.isEmpty() || cancelled) {
            m_motion.clear();
            m_submitted.clear();
            refresh();
        }
        setStatus(cancelled ? tr("Cancelled") : !failure.isEmpty()
            ? tr("Failed. Showing the last successful result. %1").arg(failure)
            : pending ? tr("Running") : readyText());
    }

    void stopPendingInputs() {
        m_dragTimer.stop();
        m_motion.clear();
        m_submitted.clear();
        refresh();
        setStatus(tr("Cancelled"));
    }

    const runtime::UiPanelSnapshot& spec() const { return m_spec; }

protected:
    void changeEvent(QEvent* event) override {
        QFrame::changeEvent(event);
        if (event->type() == QEvent::ApplicationPaletteChange && m_title &&
            m_spec.appearance.theme == runtime::UiPanelTheme::Studio)
            applyAppearance();
    }

private:
    void applyAppearance() {
        const auto& appearance = m_spec.appearance;
        const auto theme = runtime::uiPanelThemeName(appearance.theme);
        setProperty("panelTheme",QString::fromLatin1(theme.data(),static_cast<qsizetype>(theme.size())));
        m_title->setText(QString::fromStdString(appearance.title.empty() ? m_spec.key : appearance.title));
        for (const auto& item : m_spec.controls) {
            if (item.kind == runtime::UiControlKind::Checkbox)
                static_cast<interactive_panel_theme::Checkbox*>(m_controls.at(item.key).input)->setAppearance(appearance);
        }
        setStyleSheet(interactive_panel_theme::styleSheet(appearance));
    }

    using Value = runtime::UiValue;
    struct ControlWidget { QWidget* input = nullptr; QLabel* annotation = nullptr; };

    static QString displayValue(const Value& value) {
        return std::visit([](const auto& item) -> QString {
            using T = std::decay_t<decltype(item)>;
            if constexpr (std::is_same_v<T, std::string>) return QString::fromStdString(item);
            else if constexpr (std::is_same_v<T, bool>) return item ? QStringLiteral("true") : QStringLiteral("false");
            else if constexpr (std::is_same_v<T, double>) return QString::number(item, 'g', 10);
            else return QString::number(static_cast<qlonglong>(item));
        }, value);
    }

    const runtime::UiControlSpec* find(const std::string& key) const {
        for (const auto& control : m_spec.controls) if (control.key == key) return &control;
        return nullptr;
    }

    std::optional<Value> shown(const runtime::UiControlSpec& item) const {
        if (const auto it=m_drafts.find(item.key); it!=m_drafts.end()) return it->second;
        if (const auto it=m_motion.find(item.key); it!=m_motion.end()) return it->second;
        if (const auto it=m_submitted.find(item.key); it!=m_submitted.end()) return it->second;
        return item.value;
    }

    QWidget* makeControl(const runtime::UiControlSpec& item) {
        QWidget* widget = nullptr;
        const auto key = item.key;
        if (item.kind == runtime::UiControlKind::Slider) {
            auto* slider = new QSlider(Qt::Horizontal, this);
            slider->setObjectName(QStringLiteral("interactiveSlider"));
            slider->setTracking(true);
            try { slider->setRange(0, checkedSliderCount(item)); }
            catch (const std::exception&) { slider->setRange(0, 0); }
            connect(slider, &QSlider::valueChanged, this, [this,key,slider](int position) {
                const auto* control = find(key);
                if (!control) return;
                const auto value = runtime::uiSliderValue(*control, static_cast<std::size_t>(position));
                if (control->update == runtime::UiUpdate::Release && slider->isSliderDown()) {
                    annotation(*control, value, false);
                    return;
                }
                input(key, value, slider->isSliderDown());
            });
            connect(slider, &QSlider::sliderReleased, this, [this,key,slider] {
                const auto* control = find(key);
                if (control)
                    input(key, runtime::uiSliderValue(*control, static_cast<std::size_t>(slider->value())), false);
            });
            widget = slider;
        } else if (item.kind == runtime::UiControlKind::Checkbox) {
            auto* box = new interactive_panel_theme::Checkbox(this);
            box->setObjectName(QStringLiteral("interactiveCheckbox"));
            connect(box, &QCheckBox::toggled, this, [this,key](bool checked) { input(key, checked, false); });
            widget = box;
        } else if (item.kind == runtime::UiControlKind::Dropdown) {
            auto* dropdown = new QComboBox(this);
            dropdown->setObjectName(QStringLiteral("interactiveDropdown"));
            for (const auto& choice : item.choices) dropdown->addItem(QString::fromStdString(choice.label));
            connect(dropdown, &QComboBox::activated, this, [this,key](int index) {
                const auto* control = find(key);
                if (control && index >= 0 && static_cast<std::size_t>(index) < control->choices.size())
                    input(key, control->choices[static_cast<std::size_t>(index)].value, false);
            });
            widget = dropdown;
        } else {
            auto* button = new QPushButton(QString::fromStdString(item.label), this);
            button->setObjectName(QStringLiteral("interactiveButton"));
            connect(button, &QPushButton::clicked, this, [this,key,run=item.runRole] { action(key, run); });
            widget = button;
        }
        m_controls.emplace(key, ControlWidget{widget, nullptr});
        return widget;
    }

    static int checkedSliderCount(const runtime::UiControlSpec& item) {
        const auto count=runtime::uiSliderCount(item);
        if (count > static_cast<std::size_t>(std::numeric_limits<int>::max()))
            throw std::invalid_argument("Slider grid exceeds the desktop range.");
        return static_cast<int>(count);
    }

    void annotation(const runtime::UiControlSpec& item, const std::optional<Value>& value, bool pending) {
        const auto found = m_controls.find(item.key);
        if (found == m_controls.end() || !found->second.annotation) return;
        auto* badge = found->second.annotation;
        auto label = item.kind == runtime::UiControlKind::Slider && value ? displayValue(*value) : QString();
        if (pending) label += label.isEmpty() ? tr("Pending") : tr(" · Pending");
        if (badge->property("pending").toBool() != pending) {
            badge->setProperty("pending",pending);
            badge->style()->unpolish(badge);
            badge->style()->polish(badge);
        }
        badge->setText(label);
        badge->setVisible(!label.isEmpty());
    }

    void refresh() {
        for (const auto& item : m_spec.controls) {
            const auto found = m_controls.find(item.key);
            if (found == m_controls.end()) continue;
            auto* widget = found->second.input;
            const QSignalBlocker silent(widget);
            widget->setEnabled(m_live && item.error.empty());
            widget->setToolTip(QString::fromStdString(item.error));
            const auto value = shown(item);
            if (value) {
                if (auto* slider = qobject_cast<QSlider*>(widget)) {
                    if (slider->isSliderDown()) continue;
                    try { slider->setValue(static_cast<int>(runtime::uiSliderPosition(item, *value))); }
                    catch (const std::exception&) { widget->setEnabled(false); }
                } else if (auto* box = qobject_cast<QCheckBox*>(widget)) {
                    if (const auto* checked=std::get_if<bool>(&*value)) box->setChecked(*checked);
                } else if (auto* combo = qobject_cast<QComboBox*>(widget)) {
                    combo->setCurrentIndex(-1);
                    for (std::size_t i=0; i<item.choices.size(); ++i) {
                        if (item.choices[i].value == *value) {
                            combo->setCurrentIndex(static_cast<int>(i));
                            break;
                        }
                    }
                }
            }
            annotation(item, value, m_drafts.contains(item.key));
        }
    }

    void input(const std::string& key, const Value& value, bool moving) {
        const auto* item = find(key);
        if (!m_live || !item || !item->error.empty()) return;
        if (item->update == runtime::UiUpdate::Run) {
            if (item->value == value) m_drafts.erase(key);
            else m_drafts.insert_or_assign(key,value);
            annotation(*item, value, m_drafts.contains(key));
            saveDisplay();
            setStatus(readyText());
            return;
        }
        const auto before = shown(*item);
        if (before != value) m_motion.insert_or_assign(key, value);
        annotation(*item, value, false);
        if (item->update == runtime::UiUpdate::Drag && moving) {
            if (!m_dragTimer.isActive() && !m_motion.empty()) m_dragTimer.start();
        } else {
            m_dragTimer.stop();
            flushMotion();
        }
    }

    bool flushMotion() {
        if (m_motion.empty()) return true;
        runtime::UiInput event{};
        event.panel = m_spec.id;
        event.kind = runtime::UiInputKind::Change;
        event.changes = m_motion;
        if (!m_submit || !m_submit(event)) {
            m_motion.clear();
            refresh();
            setStatus(tr("Busy. Try the change again."));
            return false;
        }
        for (const auto& [key,value] : m_motion) m_submitted.insert_or_assign(key,value);
        m_motion.clear();
        setStatus(tr("Running"));
        return true;
    }

    void action(const std::string& key, bool run) {
        m_dragTimer.stop();
        if (!m_live || !flushMotion()) return;
        runtime::UiInput event{};
        event.panel = m_spec.id;
        event.kind = run ? runtime::UiInputKind::Run : runtime::UiInputKind::Button;
        event.action = key;
        if (run) event.changes = m_drafts;
        // A deliberate button uses the settings the user saw on acceptance.
        // Prior queued live edits are visible. Unapplied drafts require Run.
        for (const auto& control : m_spec.controls) {
            if (control.kind==runtime::UiControlKind::Button || !control.value) continue;
            const auto current = m_submitted.find(control.key);
            event.captured.emplace(control.key,current==m_submitted.end() ? *control.value : current->second);
        }
        if (!m_submit || !m_submit(event)) {
            setStatus(tr("Busy. Try the action again."));
            return;
        }
        if (run) {
            for (const auto& [name,value] : m_drafts) m_submitted.insert_or_assign(name,value);
            if (!m_resumeOnInput) m_drafts.clear();
            refresh();
            saveDisplay();
        }
        setStatus(tr("Running"));
    }

    void saveDisplay() {
        if (!m_persist) return;
        auto snapshot = m_spec;
        for (auto& item : snapshot.controls) {
            if (auto it=m_drafts.find(item.key); it!=m_drafts.end()) item.staged = it->second;
            else item.staged.reset();
        }
        m_persist(snapshot);
    }

    QString readyText() const { return m_drafts.empty() ? tr("Ready") : tr("Pending · press Run to apply"); }
    void setStatus(const QString& state) { m_status->setText(state); }

    runtime::UiPanelSnapshot m_spec;
    bool m_live = false;
    bool m_resumeOnInput = false;
    Submit m_submit;
    Persist m_persist;
    Stop m_stop;
    std::map<std::string, ControlWidget> m_controls;
    std::map<std::string, Value> m_drafts, m_motion, m_submitted;
    QLabel* m_title = nullptr;
    QLabel* m_status = nullptr;
    QTimer m_dragTimer;
};
}
