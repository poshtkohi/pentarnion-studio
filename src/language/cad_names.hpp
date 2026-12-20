#pragma once
#include <string_view>

namespace penta::language {
// One signature list drives token classification, arity and dispatch.
// s = shape, m = generated mesh, r = real scalar, p = matrix, t = text,
// o = options. Only the last argument of mesh and plot is optional.
struct CadCommand { std::string_view name, signature; };
inline constexpr CadCommand cadCommands[]{
    {"cadrectangle","rrrr"}, {"caddisk","rrr"}, {"cadellipse","rrrr"}, {"cadpolygon","p"},
    {"cadbox","rrrrrr"}, {"cadsphere","rrrr"}, {"cadcylinder","rrrrr"},
    {"cadcone","rrrrrr"}, {"cadtorus","rrrrr"},
    {"cadunion","ss"}, {"cadintersect","ss"}, {"caddifference","ss"}, {"cadfragment","ss"},
    {"cadtranslate","srrr"}, {"cadrotate","srrrrrrr"}, {"cadscale","sr"}, {"cadmirror","srrrrrr"},
    {"cadextrude","srrr"}, {"cadrevolve","srrrrrrr"}, {"cadloft","ss"}, {"cadsweep","sp"},
    {"cadsew","sr"}, {"cadfillet","sr"}, {"cadchamfer","sr"},
    {"cadread","t"}, {"cadwrite","st"}, {"cadmesh","sro"}, {"cadplot","mr"},
    {"cadmeshwrite","mt"}, {"cadgroups","mt"}
};
inline const CadCommand* cadCommand(std::string_view name) noexcept {
    if (name.starts_with("cad"))
        for (const auto& cmd : cadCommands) if (name==cmd.name) return &cmd;
    return nullptr;
}
} // namespace penta::language
