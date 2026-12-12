// Included inside spatial_orbit after the affine-section search.
namespace regional {

struct Cut {
    std::size_t axis;
    Rational position;
};

struct RegionPanel {
    Box box;
    std::string path;
};

struct Exclusion {
    const char* method;
    Json evidence;
};

Json weakLyapunovExclusion(ScalarContext& context,const Json& request) {
    if(!request.contains("lyapunov"))return nullptr;
    const auto& settings=request.at("lyapunov");
    if(!settings.is_object()||!settings.contains("observable"))
        throw Error(1,"Supply an observable for the exact regional Lyapunov check.");
    for(const auto& [key,value]:settings.items()) {
        (void)value;
        if(key!="observable"&&key!="squares"&&key!="sign"&&key!="max_rounds")
            throw Error(1,"Unsupported regional Lyapunov check option: "+key);
    }
    if(!context.conditions().empty())
        return {{"outcome","field_has_source_guards"},{"orbit_excluded",0}};
    auto input=settings;
    for(const auto* key:{"variables","entries","lower","upper"})input[key]=request.at(key);
    ScalarContext exact(false,[&](std::size_t cost){context.tick(cost);});
    try {
        auto result=executePolynomials(exact,input,"exclude_periodic_lyapunov");
        if(!result)throw Error(4,"The exact regional Lyapunov verifier is unavailable.");
        return std::move(*result);
    } catch(const Error& failure) {
        if(failure.status!=1&&failure.status!=2&&failure.status!=7)throw;
        return {{"outcome",failure.status==7?"symbolic_work_limit":"unsupported_weak_lyapunov_input"},
                {"orbit_excluded",0},{"diagnostic",failure.what()}};
    }
}

std::optional<Exclusion> exclude(const Field& field,const Box& box,const Rational& maximumPeriod,slong bits) {
    const auto n=box.size();
    const Enclosure enclosure(box,bits);
    Balls values(n),jacobian(n*n);
    if(!field.value(enclosure.box,values))return {};
    for(std::size_t i=0;i<n;++i)
        if(arb_is_nonzero(values[i].value))return Exclusion{"strict_coordinate_drift",
            {{"coordinate",i+1},{"derivative",bounds(values,bits).at(i)}}};
    if(!field.linearization(enclosure.box,jacobian))return {};

    bool contracting=true,expanding=true;
    Ball squareSum;
    Balls symmetricMargins(n);
    for(std::size_t i=0;i<n;++i) {
        Ball radius;
        for(std::size_t j=0;j<n;++j) {
            const auto entry=jacobian[i*n+j].value;
            arb_addmul(squareSum.value,entry,entry,bits);
            if(i==j)continue;
            Ball symmetric;
            arb_add(symmetric.value,entry,jacobian[j*n+i].value,bits);
            arb_mul_2exp_si(symmetric.value,symmetric.value,-1);
            arb_abs(symmetric.value,symmetric.value);
            arb_add(radius.value,radius.value,symmetric.value,bits);
        }
        Ball negativeMargin,positiveMargin;
        const auto diagonal=jacobian[i*n+i].value;
        arb_add(negativeMargin.value,diagonal,radius.value,bits);
        arb_sub(positiveMargin.value,diagonal,radius.value,bits);
        contracting=contracting&&arb_is_negative(negativeMargin.value);
        expanding=expanding&&arb_is_positive(positiveMargin.value);
        arb_union(symmetricMargins[i].value,positiveMargin.value,negativeMargin.value,bits);
    }
    if(contracting||expanding)
        return Exclusion{contracting?"strict_jacobian_contraction":"strict_jacobian_expansion",
            {{"symmetric_row_intervals",bounds(symmetricMargins,bits)}}};

    // Wirtinger's inequality for x' gives T sup ||DF||_2 >= 2*pi.
    // The Frobenius bound is conservative and 6 is a strict rational lower bound for 2*pi.
    Ball horizon,scaled,threshold;
    arb_set_fmpq(horizon.value,maximumPeriod.value,bits);
    arb_mul(scaled.value,squareSum.value,horizon.value,bits);
    arb_mul(scaled.value,scaled.value,horizon.value,bits);
    arb_set_ui(threshold.value,36);
    if(arb_lt(scaled.value,threshold.value)) {
        Balls witness(1);
        arb_set(witness.front().value,scaled.value);
        return Exclusion{"wirtinger_short_period_bound",{{"squared_time_jacobian_bound",bounds(witness,bits).front()}}};
    }
    return {};
}

Section makeSection(const Cut& cut,std::size_t dimensions,slong bits) {
    std::vector<Rational> normal(dimensions);
    fmpq_one(normal[cut.axis].value);
    return Section(normal,cut.position,cut.axis,bits);
}

struct TraceStep {
    Balls start,finish,tube;
};

struct Witness {
    std::size_t section=0;
    SectionRoot root;
    std::vector<TraceStep> trace{};
    Balls hull{};
    std::string_view status="unproved";
    std::string_view kind="cover";
};

Balls copyBalls(const Balls& source) {
    Balls result(source.size());
    for(std::size_t i=0;i<source.size();++i)arb_set(result[i].value,source[i].value);
    return result;
}

bool within(arb_srcptr coordinate,const ExactInterval& interval,slong bits) {
    Ball lower,upper;
    arb_set_fmpq(lower.value,interval.lower.value,bits);
    arb_set_fmpq(upper.value,interval.upper.value,bits);
    return arb_ge(coordinate,lower.value)&&arb_le(coordinate,upper.value);
}

void traceOrbit(const Field& field,const Section& section,Witness& orbit,const Box& region,
                const SearchSettings& cfg,std::size_t tracePieces,std::size_t& attempted) {
    const auto bits=section.bits;
    const Enclosure limits(region,bits);
    const auto& image=orbit.root.enclosure;
    if(image.empty())return;
    orbit.hull=section.node(image,0);
    bool inside=true,outside=false;
    for(std::size_t segment=0;segment<cfg.segments;++segment) {
        auto state=section.node(image,segment);
        for(std::size_t piece=0;piece<tracePieces;++piece) {
            TraceStep step;
            step.start=copyBalls(state);
            const auto inspect=[&](const Balls& tube) {
                step.tube=copyBalls(tube);
                for(std::size_t i=0;i<tube.size();++i) {
                    arb_union(orbit.hull[i].value,orbit.hull[i].value,tube[i].value,bits);
                    inside=within(tube[i].value,region[i],bits)&&inside;
                    outside=outside||arb_lt(tube[i].value,limits.lower[i].value)||
                        arb_gt(tube[i].value,limits.upper[i].value);
                }
                return true;
            };
            if(!field.flow(state,image.back().value,cfg.segments*tracePieces,1,cfg.order,cfg.maximum,
                           attempted,nullptr,inspect)) {
                orbit.hull.clear();  // A partial hull cannot prove two complete orbits disjoint.
                return;
            }
            step.finish=copyBalls(state);
            orbit.trace.push_back(std::move(step));
            if(outside) {
                // One certified outside slab is enough for regional exclusion.
                // Keep its prefix available for identity tests, without claiming a complete hull.
                orbit.status="outside";
                orbit.hull.clear();
                return;
            }
        }
    }
    orbit.status=inside?"inside":"unproved";
}

int cutSign(arb_srcptr value,arb_srcptr offset) {
    return arb_lt(value,offset)?-1:arb_gt(value,offset)?1:0;
}

bool fitsTarget(const Balls& tube,const Witness& target,const Cut& cut,slong bits) {
    for(std::size_t i=0,j=0;i<tube.size();++i)
        if(i!=cut.axis&&!within(tube[i].value,target.root.domain[j++],bits))return false;
    return true;
}

std::optional<Json> nearbyBridge(const Field& field,const Section& origin,const Witness& source,
                                 const Witness& target,const Cut& cut,const SearchSettings& cfg,
                                 std::size_t& attempted) {
    const auto bits=origin.bits;
    if(attempted==cfg.maximum||!within(source.root.enclosure.back().value,target.root.domain.back(),bits))return {};
    auto state=origin.node(source.root.enclosure,0);
    Ball offset;
    arb_set_fmpq(offset.value,cut.position.value,bits);
    const auto first=cutSign(state[cut.axis].value,offset.value);
    if(!first)return {};
    Balls velocity(state.size());
    if(!field.value(state,velocity)||!arb_is_nonzero(velocity[cut.axis].value))return {};
    const auto center=[](arb_srcptr value){return arf_get_d(arb_midref(value),ARF_RND_NEAR);};
    const auto timespan=2*(center(offset.value)-center(state[cut.axis].value))/center(velocity[cut.axis].value);
    if(!std::isfinite(timespan)||timespan==0||std::abs(timespan)>center(source.root.enclosure.back().value)/4)
        return {};
    Ball horizon;
    arb_set_d(horizon.value,std::abs(timespan));
    Balls crossing;
    const auto inspect=[&](const Balls& tube) {
        crossing=copyBalls(tube);
        return fitsTarget(tube,target,cut,bits);
    };
    if(!field.flow(state,horizon.value,1,1,cfg.order,cfg.maximum,attempted,nullptr,inspect,
                   timespan<0?Field::Direction::backward:Field::Direction::forward)||
       cutSign(state[cut.axis].value,offset.value)!=-first)return {};
    Endpoint exactTime;
    arf_set_d(exactTime.value,timespan);
    return Json{{"signed_time_span",dyadic(exactTime)},{"cut_axis",cut.axis+1},
        {"start_sign",first},{"end_sign",-first},{"crossing_tube",bounds(crossing,bits)}};
}

std::optional<Json> connects(const Witness& source,const Witness& target,const Cut& cut,slong bits) {
    if(source.trace.empty()||!within(source.root.enclosure.back().value,target.root.domain.back(),bits))return {};
    Ball offset;
    arb_set_fmpq(offset.value,cut.position.value,bits);
    for(std::size_t first=0;first<source.trace.size();++first) {
        const auto initialSign=cutSign(source.trace[first].start[cut.axis].value,offset.value);
        if(!initialSign)continue;
        auto tube=copyBalls(source.trace[first].tube);
        for(auto last=first;last<std::min(first+4,source.trace.size());++last) {
            if(last>first)
                for(std::size_t i=0;i<tube.size();++i)
                    arb_union(tube[i].value,tube[i].value,source.trace[last].tube[i].value,bits);
            if(cutSign(source.trace[last].finish[cut.axis].value,offset.value)!=-initialSign)continue;
            if(fitsTarget(tube,target,cut,bits))return Json{{"from_slab",first+1},{"through_slab",last+1},
                {"cut_axis",cut.axis+1},{"start_sign",initialSign},{"end_sign",-initialSign},
                {"crossing_tube",bounds(tube,bits)}};
            break;
        }
    }
    return {};
}

#include "symbolic_regional_orbit_probes.inc"
#include "symbolic_automatic_orbit_window.inc"

Json scanRegion(ScalarContext& context,const Json& request,const OrbitWindowProposal* proposal=nullptr) {
    const auto variables=request.at("variables").get<std::vector<std::string>>();
    const auto n=variables.size();
    const auto& entries=request.at("entries");
    const auto& lower=request.at("lower");
    const auto& upper=request.at("upper");
    const auto& periods=request.at("period");
    const auto bits=request.value("bits",std::size_t{128});
    const auto depth=request.value("region_depth",std::size_t{2});
    const auto initialDepth=request.value("initial_depth",std::size_t{0});
    const auto tracePieces=request.value("trace_pieces",std::size_t{16});
    const auto sectionBoxes=request.value("section_boxes",std::size_t{31});
    const auto sectionDepth=request.value("section_depth",std::size_t{8});
    const auto probeBudget=request.value("probe_budget",std::size_t{0});
    const auto probePieces=request.value("probe_rk_pieces",n>4?std::size_t{96}:std::size_t{384});
    const auto returnLinearization=request.value("return_linearization",std::size_t{0});
    if(returnLinearization>1)throw Error(1,"Use return_linearization=0 or 1.");
    const SearchSettings settings{request.value("segments",std::size_t{8}),request.value("pieces",std::size_t{16}),
        request.value("order",std::size_t{8}),request.value("max_steps",std::size_t{8192}),
        true,request.value("least_period_pieces",std::size_t{96}),returnLinearization!=0};
    const auto sized=[](const Json& array,std::size_t length){return array.is_array()&&array.size()==length;};
    auto identifiers=variables;
    std::sort(identifiers.begin(),identifiers.end());
    if(n<2||n>maxSpatialStates||std::adjacent_find(identifiers.begin(),identifiers.end())!=identifiers.end()||
       !sized(entries,n)||!sized(lower,n)||!sized(upper,n)||!sized(periods,2)||bits<64||bits>512||
       depth>4||initialDepth>depth||tracePieces>128||sectionBoxes<1||sectionBoxes>63||sectionDepth>24||
       probeBudget>8||probePieces<32||probePieces>1024||
       settings.maximum<1||settings.maximum>32768||settings.segments<2||settings.segments>16||
       settings.pieces<2||settings.pieces>96||settings.order<3||settings.order>8||
       settings.leastPeriodPieces<8||settings.leastPeriodPieces>512)
        throw Error(1,"Use a rational region with two to six states, a positive period interval and bounded regional search settings.");
    ScalarContext exact(false,[&](std::size_t cost){context.tick(cost);});
    Box region(n);
    for(std::size_t i=0;i<n;++i) {
        readRational(exact,lower.at(i),region[i].lower.value);
        readRational(exact,upper.at(i),region[i].upper.value);
        if(fmpq_cmp(region[i].lower.value,region[i].upper.value)>=0)
            throw Error(1,"Each regional state interval needs positive width.");
    }
    ExactInterval period;
    readRational(exact,periods.at(0),period.lower.value);
    readRational(exact,periods.at(1),period.upper.value);
    Rational probeRadius;
    readRational(exact,request.value("probe_radius",Json(n>4?"1/500000":"1/25000000")),probeRadius.value);
    if(fmpq_sgn(period.lower.value)<=0||fmpq_cmp(period.lower.value,period.upper.value)>=0||
       fmpq_sgn(probeRadius.value)<=0||
       exact.approximate()||!exact.conditions().empty())
        throw Error(1,"Regional bounds and the increasing positive period interval need unconditional exact rational constants.");
    const auto precision=static_cast<slong>(bits);
    const Field field(context,entries,variables,precision);
    auto proof=Json{{"region",exactBox(region)},{"return_period",exactBox({period}).front()},
        {"leaves",Json::array()},{"splits",Json::array()},{"sections",Json::array()},{"probes",Json::array()},
        {"witnesses",Json::array()},{"identity_relations",Json::array()},
        {"probe_settings",{{"budget",probeBudget},{"rk_pieces",probePieces},
                           {"radius",nonlinear_flow::rationalSource(probeRadius)}}}};
    auto weakLyapunov=weakLyapunovExclusion(context,request);
    const bool exactExclusion=!weakLyapunov.is_null()&&weakLyapunov.at("orbit_excluded")==1;
    if(!weakLyapunov.is_null())proof["lyapunov_exclusion"]=std::move(weakLyapunov);
    std::vector<RegionPanel> pending{{region,{}}};
    std::vector<Cut> cuts;
    if(proposal) {
        cuts.push_back(proposal->cut);
        proof["automatic_window"]={{"kind","numerical_proposal_checked_by_validated_scan"},
            {"axis",proposal->cut.axis+1},{"coordinate",nonlinear_flow::rationalSource(proposal->cut.position)},
            {"pilot_steps",proposal->completedSteps},{"nominal_return",nonlinear_flow::rationalSource(proposal->nominalReturn)}};
    }
    std::size_t examined=0,open=0;
    bool exhausted=false;
    for(std::size_t index=0;index<pending.size();++index) {
        auto panel=std::move(pending[index]);
        std::optional<Exclusion> witness;
        if(!exhausted)try {
            context.tick();
            ++examined;
            if(exactExclusion)
                witness=Exclusion{"exact_weak_lyapunov",{{"proof_reference","lyapunov_exclusion"}}};
            else witness=exclude(field,panel.box,period.upper,precision);
        } catch(const Error& failure) {
            if(failure.status!=7)throw;
            exhausted=true;
        }
        if(!exhausted&&panel.path.size()<depth&&(!witness||panel.path.size()<initialDepth)) {
            const auto axis=splitCoordinate(panel.box);
            Cut cut{axis,{}};
            midpoint(cut.position,panel.box[axis]);
            auto other=panel.box;
            fmpq_set(panel.box[axis].upper.value,cut.position.value);
            fmpq_set(other[axis].lower.value,cut.position.value);
            const auto existing=std::find_if(cuts.begin(),cuts.end(),[&](const Cut& c) {
                return c.axis==axis&&fmpq_equal(c.position.value,cut.position.value);
            });
            const auto section=existing==cuts.end()?cuts.size():static_cast<std::size_t>(existing-cuts.begin());
            if(existing==cuts.end())cuts.push_back(std::move(cut));
            proof["splits"].push_back({{"path",panel.path},{"section",section+1},
                {"axis",axis+1},{"coordinate",nonlinear_flow::rationalSource(cuts[section].position)}});
            pending.push_back({std::move(panel.box),panel.path+"0"});
            pending.push_back({std::move(other),panel.path+"1"});
        } else {
            open+=!witness;
            proof["leaves"].push_back({{"path",panel.path},{"box",exactBox(panel.box)},
                {"classification",witness?witness->method:exhausted?"symbolic_work_limit":"unresolved"},
                {"evidence",witness?witness->evidence:Json::object()}});
        }
    }
    std::vector<Witness> roots;
    const auto totalBudget=settings.maximum;
    const auto searchBudget=tracePieces&&totalBudget>16?totalBudget*3/4:totalBudget;
    std::size_t attempted=0,completeSections=0,leastPeriods=0,probesAttempted=0,probesVerified=0,verifiedReturnMaps=0;
    for(std::size_t i=0;i<cuts.size();++i) {
        const auto& cut=cuts[i];
        auto section=makeSection(cut,n,precision);
        Box seed;
        for(std::size_t j=0;j<n;++j)if(j!=cut.axis)seed.push_back(region[j]);
        seed.push_back(period);
        Json normal=Json::array();
        for(std::size_t j=0;j<n;++j)normal.push_back(j==cut.axis?"1":"0");
        const Json localOptions={{"variables",variables},{"section",normal},{"max_boxes",sectionBoxes},
            {"max_depth",sectionDepth},{"offset",nonlinear_flow::rationalSource(cut.position)}};
        auto localSettings=settings;
        localSettings.maximum=(searchBudget-attempted)/(cuts.size()-i);
        std::size_t probeSteps=0;
        auto probing=localSettings;
        probing.maximum=localSettings.maximum/2;
        for(std::size_t probe=0;probe<2&&probesAttempted<probeBudget&&!exhausted&&probeSteps<probing.maximum;++probe) {
            ++probesAttempted;
            Json diagnostic={{"section",i+1},{"probe",probe+1},{"status","no_numerical_candidate"}};
            try {
                const auto* proposed=proposal&&i==0&&probe==0?&proposal->guess:nullptr;
                if(const auto estimate=refineProbe(field,section,seed,probe,probePieces,proposed)) {
                    diagnostic["status"]="candidate_not_certified";
                    if(auto candidate=certifyProbeBox(*estimate,seed,probeRadius)) {
                        auto tried=analyzeCell(context,field,section,*candidate,probing,probeSteps);
                        diagnostic["box"]=exactBox(*candidate);
                        diagnostic["reason"]=tried.reason;
                        if(tried.status==CellResult::Status::root) {
                            diagnostic["status"]="certified";
                            if(returnLinearizationProved(tried.certificate))++verifiedReturnMaps;
                            diagnostic["certificate"]=std::move(tried.certificate);
                            Witness witness{i,{std::move(*candidate),std::move(tried.certified),proof["probes"].size()+1,tried.least}};
                            witness.kind="probe";
                            roots.push_back(std::move(witness));
                            ++probesVerified;
                            leastPeriods+=tried.least;
                        }
                    }
                }
            } catch(const Error& error) {
                if(error.status!=7)throw;
                exhausted=true;
                diagnostic["status"]="symbolic_work_limit";
            }
            proof["probes"].push_back(std::move(diagnostic));
        }
        localSettings.maximum-=probeSteps;
        std::vector<SectionRoot> localRoots;
        auto report=search(context,localOptions,field,section,std::move(seed),localSettings,&localRoots);
        attempted+=probeSteps+report.at("steps_attempted").get<std::size_t>();
        completeSections+=report.at("coverage_complete")==1;
        leastPeriods+=report.at("least_period_verified_count").get<std::size_t>();
        verifiedReturnMaps+=report.at("return_map_verified_count").get<std::size_t>();
        for(auto& root:localRoots)roots.push_back({i,std::move(root)});
        auto ledger=std::move(report.at("data"));
        ledger["axis"]=cut.axis+1;
        ledger["coverage_complete"]=report.at("coverage_complete");
        proof["sections"].push_back(std::move(ledger));
    }

    constexpr std::size_t traceLimit=16;
    const auto traced=std::min(roots.size(),traceLimit);
    for(std::size_t i=0;i<traced&&tracePieces;++i)try {
        traceOrbit(field,makeSection(cuts[roots[i].section],n,precision),roots[i],region,settings,tracePieces,attempted);
    } catch(const Error& failure) {
        if(failure.status!=7)throw;
        roots[i].hull.clear();
        break;
    }
    const auto pairCount=[](std::size_t count){return count>1?count*(count-1)/2:0;};
    std::size_t same=0,distinct=0,unknown=pairCount(roots.size())-pairCount(traced),inside=0,outside=0;
    for(std::size_t i=0;i<roots.size();++i) {
        const auto& first=roots[i];
        inside+=first.status=="inside";
        outside+=first.status=="outside";
        proof["witnesses"].push_back({{"section",first.section+1},{"section_root",first.root.index},{"source",first.kind},
            {"least_period_verified",first.root.least},{"containment",first.status},
            {"validated_slabs",first.trace.size()}});
        for(std::size_t j=i+1;j<traced;++j) {
            const auto& next=roots[j];
            const bool firstFits=sameSection(first,next,precision);
            const bool nextFits=!firstFits&&sameSection(next,first,precision);
            if(firstFits||nextFits) {
                proof["identity_relations"].push_back({{"first",i+1},{"second",j+1},
                    {"status","same_root_by_same_section_enclosure"},{"reverse",nextFits}});
                ++same;
            } else if(first.root.least&&next.root.least&&
               !arb_overlaps(first.root.enclosure.back().value,next.root.enclosure.back().value)) {
                proof["identity_relations"].push_back({{"first",i+1},{"second",j+1},{"status","distinct_least_periods"}});
                ++distinct;
            } else if(!first.hull.empty()&&!next.hull.empty()&&separatedCoordinate(first.hull,next.hull)) {
                proof["identity_relations"].push_back({{"first",i+1},{"second",j+1},{"status","distinct_disjoint_orbit_enclosures"}});
                ++distinct;
            } else {
                auto bridge=connects(first,next,cuts[next.section],precision);
                bool reverse=false;
                if(!bridge&&!exhausted)try {
                    bridge=nearbyBridge(field,makeSection(cuts[first.section],n,precision),first,
                        next,cuts[next.section],settings,attempted);
                } catch(const Error& failure) {
                    if(failure.status!=7)throw;
                    exhausted=true;
                }
                if(!bridge) {
                    bridge=connects(next,first,cuts[first.section],precision);
                    reverse=true;
                }
                if(!bridge&&!exhausted)try {
                    bridge=nearbyBridge(field,makeSection(cuts[next.section],n,precision),next,
                        first,cuts[first.section],settings,attempted);
                } catch(const Error& failure) {
                    if(failure.status!=7)throw;
                    exhausted=true;
                }
                if(bridge) {
                    proof["identity_relations"].push_back({{"first",i+1},{"second",j+1},
                        {"status","same_orbit_by_certified_section_crossing"},{"reverse",reverse},
                        {"evidence",std::move(*bridge)}});
                    ++same;
                } else ++unknown;
            }
        }
    }
    const bool complete=open==0&&completeSections==cuts.size();
    if(exactExclusion&&inside!=0)
        throw Error(4,"A validated contained return disagrees with the exact regional Lyapunov certificate.");
    const bool excluded=exactExclusion||(complete&&outside==roots.size());
    auto result=base("validated_automatic_regional_spatial_orbit_scan",
        complete?"complete_within_stated_domain_or_search_class":"partial");
    result["coverage_complete"]=static_cast<int>(complete);
    result["orbit_excluded"]=static_cast<int>(excluded);
    result["outcome"]=excluded?"regional_exclusion_proved":complete?"return_coverage_proved":"regional_scan_incomplete";
    result["verification"]=complete?(exactExclusion&&cuts.empty()?"algebraic_certificate_verified":
        "interval_certified"):"unresolved";
    result["lyapunov_exclusion_proved"]=static_cast<int>(exactExclusion);
    result["automatic_region_proposed"]=proposal?1:0;
    result["pilot_status"]=proposal?"window_proposed":"not_requested";
    result["state_count"]=n;
    result["sections_generated"]=cuts.size();
    result["sections_complete"]=completeSections;
    result["region_boxes_examined"]=examined;
    result["unresolved_region_boxes"]=open;
    result["steps_attempted"]=attempted;
    result["root_count"]=roots.size();
    result["probes_attempted"]=probesAttempted;
    result["probes_certified"]=probesVerified;
    result["least_period_verified_count"]=leastPeriods;
    result["return_map_verified_count"]=verifiedReturnMaps;
    result["contained_returns"]=inside;
    result["outside_returns"]=outside;
    result["unresolved_containment"]=roots.size()-inside-outside;
    result["same_orbit_pairs"]=same;
    result["distinct_orbit_pairs"]=distinct;
    result["unresolved_identity_pairs"]=unknown;
    result["method"]=exactExclusion?"Exact closed-box Lyapunov exclusion with optional validated section returns":
        "Exact region partition, local periodic exclusion and validated coordinate-section returns";
    result["text"]=std::to_string(roots.size())+" certified section returns in "+std::to_string(cuts.size())+
        " generated sections. "+std::to_string(open)+" regional leaf boxes remain unclassified.";
    result["proof_report"]=proof.dump();
    result["data"]=std::move(proof);
    return result;
}

Json scan(ScalarContext& context,const Json& request) {
    const bool automatic=request.contains("seed")||request.contains("horizon")||request.contains("pilot_steps");
    if(!automatic)return scanRegion(context,request);
    if(!request.contains("seed")||!request.contains("horizon")||request.contains("lower")||
       request.contains("upper")||request.contains("period"))
        throw Error(1,"Specify exact seed and horizon for automatic windows, or lower, upper and period for an explicit region.");
    auto plan=proposeOrbitWindow(context,request);
    if(!plan.region) {
        auto result=base("validated_automatic_regional_spatial_orbit_scan","partial");
        result["execution"]="partial";
        result["verification"]="unresolved";
        result["outcome"]="automatic_window_unresolved";
        result["pilot_status"]=plan.status;
        result["state_count"]=request.at("variables").size();
        result["automatic_region_proposed"]=0;
        result["coverage_complete"]=0;
        result["orbit_excluded"]=0;
        result["root_count"]=0;
        const Json proof={{"automatic_window",{{"kind","no_certified_conclusion"},{"pilot_status",plan.status}}}};
        result["proof_report"]=proof.dump();
        result["data"]=proof;
        result["text"]="The numerical pilot did not propose a usable return window.";
        return result;
    }

    auto effective=request;
    effective["lower"]=Json::array();
    effective["upper"]=Json::array();
    for(const auto& axis:plan.region->region) {
        effective["lower"].push_back(nonlinear_flow::rationalSource(axis.lower));
        effective["upper"].push_back(nonlinear_flow::rationalSource(axis.upper));
    }
    effective["period"]={nonlinear_flow::rationalSource(plan.region->period.lower),
                         nonlinear_flow::rationalSource(plan.region->period.upper)};
    if(!effective.contains("probe_budget"))effective["probe_budget"]=2;
    return scanRegion(context,effective,&*plan.region);
}

} // namespace regional
