// Quantify over complete sign-invariant stacks without sampling across cells.
CellTruth foldQuantifier(CellTruth previous,CellTruth next,bool existential) {
    const auto decisive=existential?CellTruth::True:CellTruth::False;
    if(previous==decisive||next==decisive)return decisive;
    if(previous==CellTruth::Unproved||next==CellTruth::Unproved)return CellTruth::Unproved;
    if(previous==CellTruth::Undefined||next==CellTruth::Undefined)return CellTruth::Undefined;
    return existential?CellTruth::False:CellTruth::True;
}

CellTruth storedCellTruth(const Json& label) {
    if(label=="true")return CellTruth::True;
    if(label=="false")return CellTruth::False;
    if(label=="undefined")return CellTruth::Undefined;
    if(label=="unknown")return CellTruth::Unproved;
    throw Error(4,"The exact projection received an invalid cell truth value.");
}

CellTruth quantifierIdentity(bool existential) { return existential?CellTruth::False:CellTruth::True; }

double regionPlotCoordinate(const Json& proof) {
    const auto coordinate=proof.contains("sample")?Rational(proof.at("sample").get<std::string>()):
        (Rational(proof.at("lower").get<std::string>())+Rational(proof.at("upper").get<std::string>()))/2;
    return coordinate.convert_to<double>();
}

int regionTruthCode(CellTruth truth) {
    return truth==CellTruth::True?1:truth==CellTruth::False?0:truth==CellTruth::Undefined?-2:-1;
}

Json connectedRegions(const Json& stacks,const std::vector<CellTruth>& truth) {
    const auto point=[&](std::size_t i)->const Json& { return stacks.at(i).at("base"); };
    const auto boundary=[&](std::size_t i,const char* ordinal)->Json {
        const auto& cell=point(i);
        if(cell.at("kind")=="section")return cell;
        const auto root=cell.at(ordinal).get<std::size_t>();
        return root?point(2*root-1):Json(nullptr);
    };
    Json regions=Json::array();
    for(std::size_t first=0;first<truth.size();) {
        if(truth[first]!=CellTruth::True) {
            ++first;
            continue;
        }
        auto last=first;
        while(last+1<truth.size()&&truth[last+1]==CellTruth::True)++last;
        auto sample=first;
        if(point(sample).at("kind")=="section"&&sample<last)++sample;
        const bool lowerClosed=point(first).at("kind")=="section";
        const bool upperClosed=point(last).at("kind")=="section";
        regions.push_back({{"kind",first==last&&lowerClosed?"point":"interval"},
                           {"lower",boundary(first,"left_root")},{"upper",boundary(last,"right_root")},
                           {"lower_closed",lowerClosed},{"upper_closed",upperClosed},
                           {"first_cell",first+1},{"last_cell",last+1},{"sample",point(sample)}});
        first=last+1;
    }
    return regions;
}

Json projectQuantifiers(ScalarContext& context,Json report,const std::vector<RealQuantifier>& prefix,
                        const std::string& parameter) {
    const bool nested=prefix.size()==2;
    const auto& base=nested?report.at("base_partition"):report;
    const auto& stacks=base.at("stacks");
    const auto polynomial=base.at("polynomial").get<std::string>();
    auto lifted=std::move(report.at("cells"));
    std::vector<CellTruth> reduced(stacks.size(),quantifierIdentity(prefix[0].existential));
    Json innerCells=Json::array();
    if(nested) {
        const auto inner=prefix[1].existential;
        std::vector<std::vector<CellTruth>> surfaces;
        for(const auto& stack:stacks)
            surfaces.emplace_back(stack.at("fibre").size(),quantifierIdentity(inner));
        for(const auto& cell:lifted) {
            context.tick();
            auto& truth=surfaces.at(cell.at("base_cell").get<std::size_t>()-1)
                                .at(cell.at("surface_cell").get<std::size_t>()-1);
            truth=foldQuantifier(truth,storedCellTruth(cell.at("truth")),inner);
        }
        for(std::size_t i=0;i<surfaces.size();++i)
            for(std::size_t j=0;j<surfaces[i].size();++j) {
                context.tick();
                reduced[i]=foldQuantifier(reduced[i],surfaces[i][j],prefix[0].existential);
                innerCells.push_back({{"base_cell",i+1},{"surface_cell",j+1},
                                      {"truth",cellTruthLabel(surfaces[i][j])}});
            }
    } else {
        for(const auto& cell:lifted) {
            context.tick();
            auto& truth=reduced.at(cell.at("base_cell").get<std::size_t>()-1);
            truth=foldQuantifier(truth,storedCellTruth(cell.at("truth")),prefix[0].existential);
        }
    }

    Json cells=Json::array(),samples=Json::array(),witness=Json::object(),quantifiers=Json::array();
    for(const auto& quantifier:prefix)
        quantifiers.push_back({{"kind",quantifier.existential?"exists":"forall"},{"variable",quantifier.variable}});
    std::size_t satisfying=0,undefined=0,unresolved=0;
    for(std::size_t i=0;i<stacks.size();++i) {
        context.tick();
        const auto& proof=stacks.at(i).at("base");
        const auto truth=reduced[i];
        auto cell=proof;
        cell["truth"]=cellTruthLabel(truth);
        cells.push_back(std::move(cell));
        const auto plotted=regionPlotCoordinate(proof);
        if(std::isfinite(plotted))samples.push_back({plotted,regionTruthCode(truth)});
        if(truth==CellTruth::True&&satisfying++==0) {
            witness=proof;
            witness["kind"]=proof.contains("sample")?"rational":"isolated_real_root";
        }
        if(truth==CellTruth::Undefined)++undefined;
        if(truth==CellTruth::Unproved)++unresolved;
    }
    auto regions=connectedRegions(stacks,reduced);
    const auto regionCount=regions.size();
    report.update({{"status",satisfying?"feasible":unresolved?"unknown":"contradictory"},
                   {"coverage",unresolved?"partial_real_quantifier_projection":"complete_real_quantifier_projection"},
                   {"execution",unresolved?"partial":"completed"},
                   {"evidence","exact_cylindrical_quantifier_projection"},
                   {"diagnostic",unresolved?"A projected cell depends on unproved predicate evidence.":""},
                   {"variable",parameter},{"polynomial",polynomial},{"quantifiers",std::move(quantifiers)},
                   {"cells",std::move(cells)},{"lifted_cells",std::move(lifted)},
                   {"regions",std::move(regions)},{"region_count",regionCount},{"projection_complete",unresolved==0},
                   {"parameter_dimension",1},{"region_connectivity_complete",unresolved==0},
                   {"region_samples",std::move(samples)},{"witness",std::move(witness)},
                   {"satisfying_cells",satisfying},{"undefined_cells",undefined},{"unresolved_cells",unresolved}});
    if(nested)report["inner_quantified_cells"]=std::move(innerCells);
    return report;
}
