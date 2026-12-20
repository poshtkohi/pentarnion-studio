#include "model_preview.hpp"
#include "cad_backend.hpp"
#include "language/cad_names.hpp"
#include <stdexcept>

namespace penta::cad {
namespace {
std::string_view signature(std::string_view call) {
    if (call=="cadmesh" || call=="cadgroups" || call=="cadplot" ||
        call=="cadwrite" || call=="cadmeshwrite") return {};
    const auto* cmd=language::cadCommand(call);
    return cmd?cmd->signature:std::string_view{};
}
}
struct ModelPreview::Entry {
    mp::preview::Operation op;
    Shape shape;
    std::shared_ptr<const Preview> surface;
};

mp::preview::Display ModelPreview::build(const mp::builder::Model& modelData,
    const std::filesystem::path& base,std::size_t through,const Check& check) {
    auto plan=mp::preview::plan(modelData,signature,through,check);
    mp::preview::Display result;
    result.notes=std::move(plan.notes);
    std::vector<std::shared_ptr<const Entry>> next;
    std::size_t bytes=0,points=0,facets=0,lines=0;
    for (const auto& op:plan.operations) {
        if (check) check();
        const auto i=next.size();
        try {
            const auto* prev=i<cache.size()?cache[i].get():nullptr;
            bool reusable=prev && op.call!="cadread" && prev->op.call==op.call &&
                prev->op.numbers==op.numbers && prev->op.columns==op.columns &&
                prev->op.points==op.points && prev->op.inputs==op.inputs;
            for (auto j:op.inputs) reusable=reusable && cache.at(j)==next.at(j);
            if (reusable && (!op.visible || prev->surface)) next.push_back(cache[i]);
            else {
                auto entry=std::make_shared<Entry>();
                entry->op=op;
                if (reusable) entry->shape=prev->shape;
                else if (op.call=="cadread") {
                    const auto path=std::filesystem::path(std::u8string(op.file.begin(),op.file.end()));
                    entry->shape=import_shape(base/path,check);
                } else {
                    std::vector<std::string> inputs;
                    for (auto j:op.inputs) inputs.push_back(next.at(j)->shape.brep);
                    Table array{op.columns?op.points.size()/op.columns:0,op.columns,op.points};
                    entry->shape=cad::model(op.call,op.numbers,inputs,array,check);
                }
                if (op.visible) entry->surface=std::make_shared<const Preview>(preview(entry->shape.brep,check));
                next.push_back(std::move(entry));
            }
            const auto& entry=*next.back();
            bytes+=entry.shape.brep.size();
            if (bytes>64*1024*1024) throw std::runtime_error("Live model exceeds 64 MiB of CAD data.");
            if (!op.visible) continue;
            const auto& surface=*entry.surface;
            points+=surface.points.size();
            facets+=surface.triangles.size();
            lines+=surface.edges.size();
            if (points>Preview::limit || facets>Preview::limit || lines>Preview::limit)
                throw std::runtime_error("Select an earlier geometry step to preview a smaller model.");
            mp::scene::Body body;
            body.dimension=entry.shape.dim;
            body.cadBounds=entry.shape.bounds;
            body.points=surface.points;
            body.triangles=surface.triangles;
            body.edges=surface.edges;
            mp::preview::append(result,op,std::move(body),surface.parts);
        } catch (const std::exception& e) {
            throw std::runtime_error("Step "+std::to_string(op.step+1)+" ("+op.name+"): "+e.what());
        }
    }
    if (check) check();
    cache=std::move(next);
    return result;
}
} // namespace penta::cad
