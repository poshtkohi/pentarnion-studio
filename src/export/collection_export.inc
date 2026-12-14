    std::optional<std::string> portableCollectionInteger(const Expr& value) const {
        if(python()||value.type!=Type::Integer)return {};
        const Expr* literal=&value;
        std::string sign;
        if(value.kind==ExprKind::Unary&&(value.text=="+"||value.text=="-")){
            if(value.text=="-")sign="-";
            literal=value.children.front().get();
            while(literal->kind==ExprKind::Group)literal=literal->children.front().get();
        }
        if(literal->kind!=ExprKind::IntegerLiteral)return {};
        std::string_view digits=literal->text;
        const auto significant=digits.find_first_not_of('0');
        if(significant==std::string_view::npos)return {};
        digits.remove_prefix(significant);
        constexpr std::string_view threshold="9007199254740992";
        if(digits.size()<threshold.size()||
           (digits.size()==threshold.size()&&digits<threshold))return {};
        return helper("collection",{q("int64_decimal"),q(sign+std::string(digits))});
    }

    std::optional<std::string> portableCollection(const Expr& value) {
        static const std::set<std::string_view> supported{
            "sequence","seq_size","seq_get","seq_set","seq_push","seq_push_front","seq_peek","seq_pop","seq_pop_back",
            "bytes_hex","bytes_from_hex","bitset_new","bitset_get","bitset_set","bitset_count","bitset_combine",
            "keyed","keyed_put","keyed_add","keyed_get","keyed_values","keyed_contains","keyed_count",
            "keyed_keys","keyed_range","keyed_remove","set_combine",
            "struct_schema","struct_new","struct_set","variant_schema","variant_new","variant_tag","variant_get",
            "enum_schema","enum_value","enum_label","option_some","option_none","option_has","option_get",
            "result_ok","result_error","result_is_ok","result_get","result_get_error",
            "table_column","table_create","table_get","table_set","table_rows",
            "tree_create","tree_add","tree_children","tree_parent","tree_subtree","tree_set_parent","tree_value","tree_set_value",
            "trie_create","trie_insert","trie_remove","trie_contains","trie_prefix","trie_key",
            "interval_index","interval_query","interval_insert","interval_remove",
            "spatial_index","spatial_query","spatial_nearest","spatial_box","spatial_insert","spatial_remove",
            "disjoint_set","disjoint_find","disjoint_union","disjoint_connected","disjoint_groups"
        };
        if(!supported.contains(value.text))return {};
        collectionsUsed_=true;
        if(value.text=="variant_new"&&value.children[1]->kind!=ExprKind::StringLiteral)
            unsupported("Portable variant construction requires a literal checked case.",value.children[1]->span);
        std::vector<std::string> args{q(value.text)};
        for(const auto& child:value.children)args.push_back(expression(child));
        return helper("collection",args);
    }
