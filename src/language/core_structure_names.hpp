#pragma once
#include <string_view>

namespace penta::language {
inline bool coreStructureBuiltin(std::string_view name) {
    constexpr std::string_view names[]{
        "sequence","seq_size","seq_get","seq_set","seq_push","seq_push_front","seq_peek","seq_pop","seq_pop_back",
        "bytes_hex","bytes_from_hex","bitset_new","bitset_get","bitset_set","bitset_count","bitset_combine",
        "keyed","keyed_put","keyed_add","keyed_get","keyed_values","keyed_contains","keyed_count",
        "keyed_keys","keyed_range","keyed_remove","set_combine",
        "struct_schema","struct_new","struct_set","variant_schema","variant_new","variant_tag","variant_get",
        "enum_schema","enum_value","enum_label","option_some","option_none","option_has","option_get",
        "result_ok","result_error","result_is_ok","result_get","result_get_error"
    };
    for (const auto entry:names) if(entry==name) return true;
    return false;
}
}
