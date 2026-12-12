#pragma once

#include <QStringList>
#include <QWidget>

#include <functional>
#include <utility>
#include <vector>

class QToolButton;

namespace penta {

class WorksheetSymbolPanel final : public QWidget {
    Q_OBJECT
public:
    using Insert = std::function<void(const QString&)>;

    WorksheetSymbolPanel(Insert insertLiteral, Insert insertTemplate, QWidget* parent = nullptr);
    [[nodiscard]] QStringList expandedSections() const;
    void setExpandedSections(const QStringList& sections);

signals:
    void expansionChanged();

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    std::vector<std::pair<QString,QToolButton*>> m_sectionHeaders;
};

} // namespace penta
