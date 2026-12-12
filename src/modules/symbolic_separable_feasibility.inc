namespace separable {
struct Block {
    Json terms=Json::array();
    std::vector<SourceAtom> atoms;
    std::set<std::string> names;
};

void namesOf(ScalarContext& context,const Json& node,const std::vector<SourceAtom>& atoms,
             std::size_t& next,std::set<std::string>& names) {
    const auto op=conditional::text(node.at("op"));
    if(predicate::scalarTest(op)) {
        for(const auto& entry:atoms.at(next++).tests)collectVariables(context,entry.second,names);
    } else if(op=="not")namesOf(context,node.at("operand"),atoms,next,names);
    else if(op!="algebra_property")
        for(const auto& child:node.at("operands"))namesOf(context,child,atoms,next,names);
}

std::optional<Json> assess(ScalarContext& context,const Json& condition,const std::vector<SourceAtom>& atoms,
                           const std::set<std::string>& names) {
    if(names.size()<3||names.size()>maxVariables||condition.at("op")!="and")return {};
    std::vector<Block> blocks;
    std::size_t next=0;
    const auto collect=[&](const auto& visit,const Json& node)->void {
        if(node.at("op")=="and") {
            for(const auto& child:node.at("operands"))visit(visit,child);
            return;
        }
        Block block;
        const auto first=next;
        namesOf(context,node,atoms,next,block.names);
        block.atoms.insert(block.atoms.end(),atoms.begin()+first,atoms.begin()+next);
        block.terms.push_back(node);
        // A Boolean subtree under OR or NOT stays a single term.
        for(auto it=blocks.begin();it!=blocks.end();) {
            const bool overlapping=block.names.empty()?it->names.empty():
                std::ranges::any_of(it->names,[&](const auto& name){return block.names.contains(name);});
            if(!overlapping) { ++it; continue; }
            block.names.insert(it->names.begin(),it->names.end());
            block.atoms.insert(block.atoms.end(),it->atoms.begin(),it->atoms.end());
            for(auto& term:it->terms)block.terms.push_back(std::move(term));
            it=blocks.erase(it);
        }
        blocks.push_back(std::move(block));
    };
    collect(collect,condition);
    if(next!=atoms.size())throw Error(4,"Separable feasibility lost its source atoms.");
    if(std::ranges::count_if(blocks,[](const auto& b){return !b.names.empty();})<2)return {};
    std::sort(blocks.begin(),blocks.end(),[](const auto& a,const auto& b){return a.names<b.names;});
    auto proofs=Json::array(),witnesses=Json::array(),assignment=Json::object();
    bool feasible=true,contradictory=false,complete=true,partitions=true,rational=true;
    Integer total=1,truths=1,definedDecision=1,possiblyTrue=1;
    for(auto& block:blocks) {
        const auto sub=block.terms.size()==1?std::move(block.terms.front()):
            Json{{"op","and"},{"operands",std::move(block.terms)}};
        auto proof=assessUnboxed(context,sub,block.atoms,block.names,false);
        const bool hasWitness=proof.at("status")=="feasible";
        feasible=feasible&&hasWitness;
        contradictory=contradictory||proof.at("status")=="contradictory";
        const auto coverage=proof.at("coverage").get<std::string>();
        complete=complete&&coverage.starts_with("complete_");
        partitions=partitions&&proof.at("execution")=="completed";
        const Integer yes=proof.at("satisfying_cells").get<std::size_t>();
        const Integer undefined=proof.at("undefined_cells").get<std::size_t>();
        const Integer unknownCount=proof.at("unresolved_cells").get<std::size_t>();
        total*=proof.at("cells").size();
        truths*=yes;
        definedDecision*=yes+undefined;
        possiblyTrue*=yes+undefined+unknownCount;
        proof["block_variables"]=block.names;
        if(hasWitness) {
            const auto& value=proof.at("witness");
            const auto kind=value.at("kind");
            witnesses.push_back({{"variables",block.names},{"witness",value},{"polynomial",proof.at("polynomial")}});
            if(kind=="rational_tuple")assignment.update(value.at("assignment"));
            else if(kind=="rational")assignment[proof.at("variable").get<std::string>()]=value.at("sample");
            else if(kind!="closed")rational=false;
        }
        proofs.push_back(std::move(proof));
    }
    const bool counts=partitions&&total<=INT64_MAX;
    Json report={{"status",contradictory?"contradictory":feasible?"feasible":"unknown"},
        {"execution",complete||contradictory?"completed":"partial"},
        {"coverage",complete?"complete_separable_real":contradictory?"certified_separable_exclusion":"partial_separable_real"},
        {"evidence",contradictory||feasible?"exact_independent_block_certificates":"unchecked"},
        {"diagnostic",complete||contradictory?"":"At least one independent block was only partially decided."},
        {"variable",""},{"variables",names},{"polynomial",""},{"witness",Json::object()},
        {"cells",Json::array()},{"blocks",std::move(proofs)},{"cell_counts_exact",counts},
        {"satisfying_cells",counts?truths.convert_to<std::int64_t>():feasible?1:0},
        {"undefined_cells",counts?Integer(definedDecision-truths).convert_to<std::int64_t>():0},
        {"unresolved_cells",counts?Integer(possiblyTrue-definedDecision).convert_to<std::int64_t>():!contradictory?1:0}};
    if(counts)report["cartesian_cell_count"]=total.convert_to<std::int64_t>();
    if(feasible)report["witness"]=rational?
        Json{{"kind","rational_tuple"},{"assignment",std::move(assignment)}}:
        Json{{"kind","separable_tuple"},{"blocks",std::move(witnesses)}};
    return report;
}
} // namespace separable
