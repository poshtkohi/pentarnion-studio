#pragma once
#include <penta/gizmo.hpp>
#include <QImage>
#include <QWidget>
#include <memory>

namespace penta::ide {
class ModelScene final : public QWidget {
    Q_OBJECT
public:
    explicit ModelScene(QWidget* parent=nullptr);
    ~ModelScene() override;
    void setData(mp::scene::Mesh,std::vector<mp::scene::Field>);
    void setBodies(std::vector<mp::scene::Body>,std::vector<std::size_t> owners={});
    void enableTransforms();
    std::optional<mp::gizmo::Frame> gizmoFrame() const;
    void setEditingEnabled(bool);
    bool cancelDrag();
    std::function<void(std::size_t,const mp::gizmo::Transform&)> onTransform;
    std::function<void(std::size_t,QPoint)> onContextMenu;
    const std::vector<mp::scene::Body>& bodies() const;
    void highlightBody(const std::string& name);
    std::function<void(const std::string&)> onBodyPicked;
    void clear();
    QImage renderFrame(QSize);
    int frameCount() const;
    int frame() const;
    void pause();
    void setFrame(int zeroBased);
    mp::scene::Summary summary() const;
    int fieldIndex() const;
    void setFieldIndex(int);
    const mp::scene::Mesh& mesh() const;
    const std::vector<mp::scene::Field>& fields() const;
    std::pair<mp::scene::Point,mp::scene::Point> bounds() const;
    std::optional<mp::scene::Pick> selection() const;
    void setPickMode(const std::string&);
    std::function<void(const mp::scene::Pick&)> onPick;
    std::function<void()> onFrameChanged;
private:
    struct Impl;
    std::unique_ptr<Impl> d;
};
} // namespace penta::ide
