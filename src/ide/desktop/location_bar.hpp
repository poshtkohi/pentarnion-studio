// Adapted from GTG Cell Studio location_bar.hpp. See GTG_COMPONENT_PROVENANCE.txt.
#pragma once

#include <QStringList>
#include <QWidget>

#include <functional>

class QComboBox;
class QHBoxLayout;
class QScrollArea;
class QStackedWidget;
class QToolButton;

namespace penta::desktop {

class LocationBar final : public QWidget {
public:
    explicit LocationBar(QWidget* parent = nullptr);

    QString location() const { return path_; }
    bool setLocation(const QString& input);
    bool navigate(const QString& input);
    bool back();
    bool forward();
    bool up();
    void editPath();

    QComboBox* pathEditor() const { return editor_; }
    std::function<void(const QString&)> pathChanged;
    std::function<void(const QString&)> navigationError;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void rebuild();
    bool historyMove(int step);
    void displayBreadcrumbs();

    QString path_;
    QStringList history_;
    qsizetype historyIndex_ = -1;
    QToolButton* back_ = nullptr;
    QToolButton* forward_ = nullptr;
    QToolButton* up_ = nullptr;
    QToolButton* edit_ = nullptr;
    QComboBox* editor_ = nullptr;
    QStackedWidget* pages_ = nullptr;
    QScrollArea* scroll_ = nullptr;
    QWidget* crumbs_ = nullptr;
    QHBoxLayout* crumbLayout_ = nullptr;
};

} // namespace penta::desktop
