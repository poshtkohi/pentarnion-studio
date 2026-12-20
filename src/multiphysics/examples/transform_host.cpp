#include "penta/model_file.hpp"
#include "penta/transform_edit.hpp"
#include <iostream>

int main() {
    using namespace penta::mp;
    builder::ModelFile document;
    document.model=builder::parse(R"(
        real spacing=2;
        record ball=cadsphere(spacing/2,0,0,0.25);
        record grid=cadmesh(ball,0.05);
    )");

    // Keep the centre formula editable. A drag along X adds a translation
    // before meshing, with the same output name used by the mesh step.
    gizmo::Transform move;
    move.delta={0.5,0,0};
    const auto focus=gizmo::commit(document.model,1,move);

    // A host can persist these bytes to a binary .pmp file. Decoding the
    // model does not run the script or require a geometry engine.
    const auto bytes=builder::encode(document);
    const auto saved=builder::decode(bytes);
    const auto& steps=saved.model.steps;
    if (saved.model!=document.model || focus!=2 ||
        steps.at(1).args.at(0)!="spacing/2" || steps.at(focus).call!="cadtranslate" ||
        steps.at(focus).args.at(1)!="0.5" || steps.at(3).args.at(0)!="ball") return 1;
    std::cout<<builder::source(saved.model);
}
