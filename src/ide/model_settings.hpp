#pragma once
#include "penta/builder_catalog.hpp"
#include "penta/transform_edit.hpp"
#include <QWidget>
#include <functional>
#include <memory>

namespace penta::ide {
class ModelSettings : public QWidget {
public:
    explicit ModelSettings(QWidget* parent = nullptr);
    ~ModelSettings() override;

    enum class Page { Object, Dimensions, Position, Rotation, Scale };
    void edit(const mp::builder::Step&, const mp::builder::Model& context, bool grouped=false);
    void editPlacement(Page, const mp::builder::Step& body, const mp::gizmo::Placement&);
    mp::gizmo::Placement placement() const;
    void clear();
    mp::builder::Step step() const;
    bool changed() const;
    std::function<void()> onApply;
    std::function<void()> onDraftChanged;

private:
    struct Form;
    std::unique_ptr<Form> form;
};
} // namespace penta::ide
