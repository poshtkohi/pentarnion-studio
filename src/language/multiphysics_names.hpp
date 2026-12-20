#pragma once
#include <string_view>

namespace penta::language {
// m model, g mesh, s study, f solution, t text, r scalar, n scalar/matrix/law, l law, v real matrix,
// a algebra definition, o optional final options record. Shared by the checker, editor and runtime.
struct MultiphysicsCommand { std::string_view name, signature; };
inline constexpr MultiphysicsCommand multiphysicsCommands[]{
    {"mpunknown","mto"}, {"mpweak","mto"}, {"mpessential","mttno"}, {"mplaw","mto"},
    {"mplink","mtto"}, {"mpweakproduct","mtttao"}, {"mpweaksolve","mo"}, {"mpverify","fto"}, {"mporder","vv"},
    {"mpmotion","mo"}, {"mpmovingtransport","mo"}, {"mpdynamics","mo"}, {"mpale","mo"},
    {"mpfsi","mmo"}, {"mpfsibenchmark","to"},
    {"mpions","gto"}, {"mpmembrane","gto"}, {"mpcell","gto"},
    {"mpflowrate","ft"}, {"mpframe","fr"}, {"mpstreamline","fvo"}, {"mppathline","fvo"},
    {"mpenergy","mtt"}, {"mpcoupling","mttto"}, {"mpforce","ft"}, {"mpslice","fo"},
    {"mpmodel","t"}, {"mpphysics","mtto"}, {"mpreaction","mtvlt"}, {"mpcomponent","mtgo"}, {"mpselect","mtto"}, {"mpindices","mt"},
    {"mpmaterial","mtto"}, {"mpproperty","mttnt"}, {"mpfield","mtto"},
    {"mpboundary","mttto"}, {"mpinterface","mttto"}, {"mpstudy","mto"},
    {"mpexchange","mttlt"}, {"mpequation","mto"}, {"mpcouple","mttt"}, {"mpresult","ft"},
    {"mpparameter","mtrt"}, {"mptransfer","mtttlto"}, {"mpkinetics","mtlo"},
    {"mpintegrate","fo"}, {"mpaverage","fo"}, {"mpflux","ft"}, {"mpbalance","f"},
    {"mptrace","fto"}, {"mpjump","fttto"}, {"mpprobe","fno"},
    {"mpevent","mto"}, {"mpsweep","mtvso"}, {"mpsave","fto"}, {"mpload","t"}, {"mpresume","fo"},
    {"mpconvergence","so"}, {"mpsolve","so"}, {"mpplot","fo"}, {"mpconvert","rtt"}
};
inline const MultiphysicsCommand* multiphysicsCommand(std::string_view name) noexcept {
    if (name.starts_with("mp"))
        for (const auto& cmd : multiphysicsCommands) if (name==cmd.name) return &cmd;
    return nullptr;
}
} // namespace penta::language
