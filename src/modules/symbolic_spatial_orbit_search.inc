// Included in the spatial_orbit namespace after the multiple-shooting kernel.

struct SearchSettings {
    std::size_t segments,pieces,order,maximum;
    bool verifyLeastPeriod;
    std::size_t leastPeriodPieces;
    bool returnLinearization=false;
};

#include "symbolic_poincare_derivatives.inc"

std::optional<std::size_t> separatedCoordinate(const Balls& a,const Balls& b) {
    for(std::size_t i=0;i<a.size();++i)
        if(!arb_overlaps(a[i].value,b[i].value))return i;
    return {};
}

Json leastPeriod(const Field& field,const Section& section,const Balls& enclosure,
                 const SearchSettings& cfg,std::size_t& attempted) {
    const auto bits=section.bits;
    Endpoint upper;
    arb_get_ubound_arf(upper.value,enclosure.back().value,bits);
    arf_mul_2exp_si(upper.value,upper.value,-1);
    Ball horizon;
    arb_set_arf(horizon.value,upper.value);
    auto start=section.node(enclosure,0);
    auto state=section.node(enclosure,0);
    Json result={{"status","unresolved"},{"searched_through",dyadic(upper)},{"slabs_checked",0},
                 {"method","Monotone departure and continuous validated state separation through half the period upper bound"}};
    std::size_t visited=0,departure=0;
    int direction=0;
    bool leftDeparture=false,overlap=false;
    const auto nonreturn=[&](const Balls& tube) {
        ++visited;
        if(separatedCoordinate(tube,start)) {
            leftDeparture=true;
            return true;
        }
        // Before the first separated slab, one strict sign over all slabs
        // makes the section functional strictly monotone from t=0.
        Ball speed;
        if(!leftDeparture&&section.normalSpeed(field,tube,speed)) {
            const int next=arb_is_positive(speed.value)?1:-1;
            if(direction==0||direction==next) {
                direction=next;
                ++departure;
                return true;
            }
        }
        overlap=true;
        return false;
    };
    if(field.flow(state,horizon.value,1,cfg.leastPeriodPieces,cfg.order,cfg.maximum,attempted,nullptr,nonreturn))
        result["status"]="proved";
    else
        result["reason"]=overlap?"early_return_not_excluded":
            attempted==cfg.maximum?"step_budget_exhausted":"nonreturn_flow_unproved";
    result["slabs_checked"]=visited;
    result["monotone_departure_slabs"]=departure;
    return result;
}

Json exactBox(const Box& domain) {
    Json ranges=Json::array();
    for(const auto& interval:domain)
        ranges.push_back(Json::array({nonlinear_flow::rationalSource(interval.lower),
                                      nonlinear_flow::rationalSource(interval.upper)}));
    return ranges;
}

bool outwardBox(ExactInterval& result,const Ball& coordinate,slong bits) {
    // A small absolute pad also gives singleton trajectory coordinates
    // a nonzero width in the subsequent shooting proof.
    Ball padded,pad;
    arb_set(padded.value,coordinate.value);
    nonlinear_flow::inflate(padded.value);
    arb_one(pad.value);
    arb_mul_2exp_si(pad.value,pad.value,-bits/2);
    arb_add_error(padded.value,pad.value);
    Endpoint bound;
    arb_get_lbound_arf(bound.value,padded.value,bits);
    arf_get_fmpq(result.lower.value,bound.value);
    arb_get_ubound_arf(bound.value,padded.value,bits);
    arf_get_fmpq(result.upper.value,bound.value);
    return fmpq_cmp(result.lower.value,result.upper.value)<0;
}

struct CellResult {
    enum class Status { unresolved, excluded, root };
    Status status=Status::unresolved;
    std::string_view reason;
    Json certificate=Json::object();
    bool least=false;
    Balls certified{};
};

CellResult analyzeCell(ScalarContext& context,const Field& field,const Section& section,
                       const Box& cell,const SearchSettings& cfg,std::size_t& attempted) {
    const auto n=cell.size();
    const auto bits=section.bits;
    const auto size=n*cfg.segments;
    const Enclosure boundsOfCell(cell,bits);
    auto forward=section.node(boundsOfCell.box,0);
    auto backward=section.node(boundsOfCell.box,0);
    Box shootingDomain(cell.begin(),cell.end()-1);
    shootingDomain.resize(size-1);
    shootingDomain.push_back(cell.back());
    const auto period=boundsOfCell.box.back().value;
    // On a closed orbit the final state is also in the section cell. Bound
    // each intermediate node from the nearest endpoint to limit wrapping.
    bool nodesEnclosed=true;
    const auto retainNode=[&](std::size_t i,const Balls& state) {
        for(std::size_t j=0;j<n;++j)
            nodesEnclosed=outwardBox(shootingDomain[i*n-1+j],state[j],bits)&&nodesEnclosed;
    };
    const auto middle=cfg.segments/2;
    for(std::size_t i=1;i<=middle;++i) {
        if(!field.flow(forward,period,cfg.segments,cfg.pieces,cfg.order,cfg.maximum,attempted,nullptr))
            return {CellResult::Status::unresolved,"forward_flow_unproved"};
        if(i<middle)retainNode(i,forward);
    }
    for(std::size_t i=cfg.segments;i>middle;--i) {
        if(!field.flow(backward,period,cfg.segments,cfg.pieces,cfg.order,cfg.maximum,attempted,nullptr,
                       {},Field::Direction::backward))
            return {CellResult::Status::unresolved,"backward_flow_unproved"};
        if(i-1>middle)retainNode(i-1,backward);
    }
    if(const auto separated=separatedCoordinate(forward,backward)) {
        const auto i=*separated;
        return {CellResult::Status::excluded,"disjoint_middle_flow_coordinate",
                {{"coordinate",i+1},{"forward_middle",bounds(forward,bits).at(i)},
                 {"backward_middle",bounds(backward,bits).at(i)}}};
    }
    Balls middleNode(n);
    for(std::size_t j=0;j<n;++j)
        if(!arb_intersection(middleNode[j].value,forward[j].value,backward[j].value,bits))
            return {CellResult::Status::unresolved,"intermediate_intersection_unproved"};
    retainNode(middle,middleNode);
    if(!nodesEnclosed)return {CellResult::Status::unresolved,"intermediate_nodes_unproved"};

    const Enclosure seed(shootingDomain,bits);
    Balls residual(size),range(size),jacobian(size*size),noDerivative;
    if(!shooting(field,section,seed.center,cfg.segments,cfg.pieces,cfg.order,cfg.maximum,attempted,residual,noDerivative)||
       !shooting(field,section,seed.box,cfg.segments,cfg.pieces,cfg.order,cfg.maximum,attempted,range,jacobian))
        return {CellResult::Status::unresolved,"validated_shooting_flow_unproved"};
    if(const auto entry=std::find_if(range.begin(),range.end(),[](const Ball& x){return arb_is_nonzero(x.value);});
       entry!=range.end()) {
        const auto index=static_cast<std::size_t>(entry-range.begin());
        Balls retained(1);
        arb_set(retained.front().value,entry->value);
        return {CellResult::Status::excluded,"nonzero_shooting_residual",
                {{"residual_coordinate",index+1},{"residual",bounds(retained,bits).front()}}};
    }
    Balls image(size),factor(1);
    std::optional<std::size_t> separated;
    const auto outcome=closeOrbit(context,seed,residual,jacobian,bits,image,factor.front(),&separated);
    if(separated) {
        const auto i=*separated;
        return {CellResult::Status::excluded,"disjoint_krawczyk_image",
                {{"shooting_coordinate",i+1},{"box_interval",bounds(seed.box,bits).at(i)},
                 {"image_interval",bounds(image,bits).at(i)}}};
    }
    if(outcome!="periodic_orbit_discovered")
        return {CellResult::Status::unresolved,outcome,
                {{"contraction_bound",bounds(factor,bits).front().back()}}};
    Balls speed(1);
    if(!section.transverse(field,image,speed.front())) {
        auto evidence=Json::object();
        if(cfg.returnLinearization)
            evidence["return_map"]={{"status","unresolved"},{"reason","section_transversality_unproved"}};
        return {CellResult::Status::unresolved,"section_transversality_unproved",std::move(evidence)};
    }

    Json proof={{"initial_state",bounds(section.node(image,0),bits)},
                {"section_speed",bounds(speed,bits).front()},
                {"shooting_enclosure",bounds(image,bits)},
                {"contraction_bound",bounds(factor,bits).front().back()}};
    periodic_discovery::retainInterval(proof,"period_bounds","period_lower","period_upper","has_binary64_period",
                                       image.back().value,bits);
    Json least={{"status","not_requested"}};
    if(cfg.verifyLeastPeriod) {
        try {
            least=leastPeriod(field,section,image,cfg,attempted);
        } catch(const Error& error) {
            if(error.status!=7)throw;
            least={{"status","unresolved"},{"reason","symbolic_work_limit"}};
        }
    }
    const bool fundamental=least.at("status")=="proved";
    proof["least_period"]=std::move(least);
    if(cfg.returnLinearization)
        proof["return_map"]=checkedReturnLinearization(context,field,section,image,cfg,attempted,fundamental);
    return {CellResult::Status::root,"certified_unique_transverse_return",std::move(proof),fundamental,std::move(image)};
}

struct SearchCell {
    Box domain;
    std::string path;
};

std::size_t splitCoordinate(const Box& domain) {
    std::size_t index=0;
    Rational largest,width;
    for(std::size_t i=0;i<domain.size();++i) {
        fmpq_sub(width.value,domain[i].upper.value,domain[i].lower.value);
        if(fmpq_cmp(width.value,largest.value)>0) {
            fmpq_set(largest.value,width.value);
            index=i;
        }
    }
    return index;
}

struct SectionRoot {
    Box domain;
    Balls enclosure;
    std::size_t index;
    bool least;
};

Json search(ScalarContext& context,const Json& request,const Field& field,const Section& section,
            Box initial,const SearchSettings& cfg,std::vector<SectionRoot>* witnesses=nullptr) {
    const auto maxBoxes=request.value("max_boxes",std::size_t{31});
    const auto maxDepth=request.value("max_depth",std::size_t{8});
    if(maxBoxes<1||maxBoxes>255||maxDepth>24)
        throw Error(1,"Use 1..255 processed spatial search boxes and subdivision depth 0..24.");
    if(request.contains("nodes")||request.contains("node_radius"))
        throw Error(1,"The bounded search verifies the intermediate shooting boxes itself.");
    Json proof={{"search_box",exactBox(initial)},
                {"section_pivot",request.at("variables").at(section.pivot)},
                {"section_normal",request.at("section")},{"section_offset",request.value("offset",Json("0"))},
                {"roots",Json::array()},{"excluded",Json::array()},{"unresolved",Json::array()},
                {"splits",Json::array()}};
    std::vector<SearchCell> pending;
    pending.push_back({std::move(initial),{}});
    std::size_t attempted=0,visited=0,verifiedLeastPeriods=0,verifiedReturnMaps=0;
    bool outOfWork=false;
    for(std::size_t cursor=0;cursor<pending.size();++cursor) {
        auto cell=std::move(pending[cursor]);
        CellResult trial;
        if(outOfWork)trial.reason="symbolic_work_limit";
        else if(attempted==cfg.maximum)trial.reason="step_budget_exhausted";
        else if(visited==maxBoxes)trial.reason="box_budget_exhausted";
        else {
            ++visited;
            try {
                context.tick(cell.domain.size());
                trial=analyzeCell(context,field,section,cell.domain,cfg,attempted);
            } catch(const Error& error) {
                if(error.status!=7)throw;
                outOfWork=true;
                trial.reason="symbolic_work_limit";
            }
            if(trial.status==CellResult::Status::unresolved) {
                if(attempted==cfg.maximum)trial.reason="step_budget_exhausted";
                else if(!outOfWork&&cell.path.size()<maxDepth&&visited<maxBoxes) {
                    const auto axis=splitCoordinate(cell.domain);
                    Rational middle;
                    midpoint(middle,cell.domain[axis]);
                    trial.certificate["reason"]=trial.reason;
                    trial.certificate["path"]=cell.path;
                    trial.certificate["axis"]=axis+1;
                    trial.certificate["midpoint"]=nonlinear_flow::rationalSource(middle);
                    proof["splits"].push_back(std::move(trial.certificate));
                    auto right=cell.domain;
                    fmpq_set(cell.domain[axis].upper.value,middle.value);
                    fmpq_set(right[axis].lower.value,middle.value);
                    pending.push_back({std::move(cell.domain),cell.path+"0"});
                    pending.push_back({std::move(right),cell.path+"1"});
                    continue;
                }
            }
        }
        const char* key=trial.status==CellResult::Status::root?"roots":
            trial.status==CellResult::Status::excluded?"excluded":"unresolved";
        trial.certificate["reason"]=trial.reason;
        trial.certificate["path"]=cell.path;
        trial.certificate["box"]=exactBox(cell.domain);
        if(witnesses&&trial.status==CellResult::Status::root)
            witnesses->push_back({cell.domain,std::move(trial.certified),proof[key].size()+1,trial.least});
        if(returnLinearizationProved(trial.certificate))++verifiedReturnMaps;
        proof[key].push_back(std::move(trial.certificate));
        if(trial.least)++verifiedLeastPeriods;
    }
    const auto roots=proof["roots"].size();
    const auto excluded=proof["excluded"].size();
    const auto open=proof["unresolved"].size();
    auto result=base("rigorous_bounded_spatial_orbit_search",
                     open==0?"complete_within_stated_domain_or_search_class":"partial");
    result["outcome"]=open==0?"search_complete":"search_incomplete";
    result["verification"]=open==0?"interval_certified":"unresolved";
    result["coverage_complete"]=open==0?1:0;
    result["root_count"]=roots;
    result["excluded_boxes"]=excluded;
    result["unresolved_boxes"]=open;
    result["boxes_examined"]=visited;
    result["steps_attempted"]=attempted;
    result["least_period_verified_count"]=verifiedLeastPeriods;
    result["return_map_verified_count"]=verifiedReturnMaps;
    result["state_count"]=section.normal.size();
    result["working_precision_bits"]=section.bits;
    result["method"]="Validated affine-section and period subdivision with return-flow and multiple-shooting tests";
    result["text"]="Bounded spatial search found "+std::to_string(roots)+" certified section returns, "+
        std::to_string(excluded)+" excluded boxes, and "+std::to_string(open)+" unresolved boxes.";
    result["proof_report"]=proof.dump();
    result["data"]=std::move(proof);
    return result;
}
