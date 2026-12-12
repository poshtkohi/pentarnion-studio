#pragma once

#include "runtime/interpreter.hpp"

#include <QWidget>
#include <functional>
#include <vector>

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QShowEvent;
class QHideEvent;
class QTimer;
class QTreeWidget;

namespace penta::desktop {

class BackgroundJobsPanel final : public QWidget {
public:
    using Snapshot = runtime::BackgroundJobSnapshot;
    struct Archived : Snapshot {
        QString worksheet;
        bool current = false;
    };
    struct Actions {
        std::function<std::vector<Snapshot>()> read;
        std::function<bool(std::uint64_t)> cancel;
        std::function<void()> cancelAll;
        std::function<bool(const Snapshot&)> isCurrent;
        std::function<void(const Snapshot&)> openSource;
        std::function<void()> updated;
        std::function<std::vector<Archived>()> readArchived;
        std::function<void(const Archived&)> openArchivedSource;
        std::function<bool(const Archived&)> canRestoreResult;
        std::function<void(const Archived&)> restoreResult;
    };

    explicit BackgroundJobsPanel(Actions actions, QWidget* parent = nullptr);
    void detachOwner();
    void refresh();
    std::size_t activeCount(std::string_view document = {}) const;

protected:
    void showEvent(QShowEvent*) override;
    void hideEvent(QHideEvent*) override;

private:
    const Archived* selected() const;
    bool isCurrent(const Archived&) const;
    static QString rowKey(const Archived&);
    void updateSelection();
    Actions m_actions;
    std::vector<Archived> m_jobs;
    QTreeWidget* m_table;
    QLabel* m_summary;
    QPlainTextEdit* m_details;
    QPushButton* m_stop;
    QPushButton* m_stopAll;
    QPushButton* m_source;
    QPushButton* m_copy;
    QPushButton* m_restore;
    QTimer* m_timer;
};

} // namespace penta::desktop
