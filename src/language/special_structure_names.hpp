#pragma once
#include <array>
#include <string_view>

namespace penta::language {
inline constexpr auto specialStructureNames=std::to_array<std::string_view>({
    "table_column","table_create","table_get","table_set","table_rows",
    "tree_create","tree_add","tree_children","tree_parent","tree_subtree",
    "tree_set_parent","tree_value","tree_set_value",
    "trie_create","trie_insert","trie_remove","trie_contains","trie_prefix","trie_key",
    "interval_index","interval_query","interval_insert","interval_remove",
    "spatial_index","spatial_query","spatial_nearest","spatial_box","spatial_insert","spatial_remove",
    "disjoint_set","disjoint_find","disjoint_union","disjoint_connected","disjoint_groups"
});
inline bool specialStructureBuiltin(std::string_view name) {
    for(const auto candidate:specialStructureNames)
        if(candidate==name)return true;
    return false;
}
}
