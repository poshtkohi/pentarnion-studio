#pragma once
#include <penta/gizmo.hpp>
#include <QWidget>

class QComboBox;
class QDoubleSpinBox;
class QButtonGroup;
class QPainter;

namespace penta::ide {
// The widget owns transient pointer state only. A gesture is committed by
// Model Builder on release. No model or CAD references survive an event.
class ModelGizmo final : public QWidget {
public:
    explicit ModelGizmo(QWidget* parent);
    std::function<void()> refresh;
    bool editing() const;
    void clearHover();
    bool hover(const mp::gizmo::Frame&,QPointF);
    bool begin(const mp::gizmo::Frame&,QPointF,bool onObject,std::vector<std::size_t>);
    void move(QPointF,std::span<const mp::scene::Body>);
    bool cancel();
    bool dragging() const { return pressed!=mp::gizmo::Handle::None; }
    bool affects(std::size_t i) const;
    const mp::gizmo::Transform& transform() const { return result.transform; }
    void draw(QPainter&,const mp::gizmo::Frame&,QSize,bool grouped) const;
    QString instruction() const;
private:
    mp::gizmo::Mode mode() const;
    mp::gizmo::Settings settings() const;
    mp::gizmo::Handle pressed=mp::gizmo::Handle::None,hot=mp::gizmo::Handle::None;
    mp::gizmo::Frame start;
    mp::gizmo::Pixel down{};
    mp::gizmo::Drag result;
    std::vector<std::size_t> group;
    QButtonGroup* tools;
    QComboBox* snap;
    QDoubleSpinBox* grid;
};
} // namespace penta::ide
