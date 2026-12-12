// A planar projection retains the exact cylindrical cells and their connectivity.
struct PlaneComponents {
    std::vector<std::size_t> representatives;
    explicit PlaneComponents(std::size_t count):representatives(count) {
        std::iota(representatives.begin(),representatives.end(),std::size_t{0});
    }
    std::size_t root(std::size_t cell) {
        while(representatives[cell]!=cell) {
            representatives[cell]=representatives[representatives[cell]];
            cell=representatives[cell];
        }
        return cell;
    }
    void join(std::size_t first,std::size_t second) {
        first=root(first);
        second=root(second);
        representatives[std::max(first,second)]=std::min(first,second);
    }
};

Real exactAxisSection(Ring& oneVariable,const Json& proof) {
    if(proof.contains("sample"))return fromRational(Rational(proof.at("sample").get<std::string>()));
    const auto low=fromRational(Rational(proof.at("lower").get<std::string>()));
    const auto high=fromRational(Rational(proof.at("upper").get<std::string>()));
    const auto roots=realRoots(oneVariable,oneVariable.polynomial(proof.at("polynomial").get<std::string>()));
    const auto found=std::find_if(roots.begin(),roots.end(),[&](const auto& root) {
        return qqbar_cmp_re(low.value,root.value)<0&&qqbar_cmp_re(root.value,high.value)<0;
    });
    if(found==roots.end()||std::any_of(found+1,roots.end(),[&](const auto& root) {
        return qqbar_cmp_re(low.value,root.value)<0&&qqbar_cmp_re(root.value,high.value)<0;
    }))throw Error(4,"The planar certificate could not reopen a unique boundary section.");
    return *found;
}

Polynomial atVerticalSeparator(Ring& horizontal,const Polynomial& polynomial,const Rational& separator) {
    auto specialized=horizontal.zero();
    for(const auto& [power,value]:polynomial) {
        Monomial exponent{};
        exponent[0]=power[0];
        horizontal.addTerm(specialized,exponent,value*scalarPower(horizontal,separator,power[1]));
    }
    return specialized;
}

Rational betweenSections(ScalarContext& context,const Real& first,const Real& second) {
    const bool increasing=qqbar_cmp_re(first.value,second.value)<0;
    const auto& left=increasing?first:second;
    const auto& right=increasing?second:first;
    for(slong bits=32;bits<=1024;bits*=2) {
        context.tick(16);
        const auto lower=boundsAt(left,bits),upper=boundsAt(right,bits);
        if(lower.high<upper.low)return (lower.high+upper.low)/2;
    }
    throw LocalLimit{};
}

Json certifyVerticalLimits(ScalarContext& context,const std::vector<std::string>& parameters,
                           const Json& base,const Json& approaching,const Json& boundary) {
    Ring surface(context,{{"variables",parameters}});
    Ring horizontal(context,{{"variables",{parameters[0]}}}),vertical(context,{{"variables",{parameters[1]}}});
    const auto x=exactAxisSection(horizontal,boundary.at("base"));
    auto near=fromRational(Rational(approaching.at("base").at("sample").get<std::string>()));
    const int direction=qqbar_cmp_re(near.value,x.value);
    if(!direction)throw Error(4,"An open base-cell sample lies on its boundary.");
    std::vector<Polynomial> factors;
    for(const auto& item:base.at("factor_basis")) {
        auto factor=surface.polynomial(item.get<std::string>());
        if(!polynomial_chart::onlyParameter(factor,0))factors.push_back(std::move(factor));
    }

    // Each rational separator lies strictly between the exact roots on the
    // boundary stack. Move to a rational point closer to the boundary than
    // every crossing of these separators. On that short interval no root
    // can change separator band. Its finite limit is the unique boundary
    // root in that band, and the two unbounded bands encode escape.
    const auto& fibre=boundary.at("fibre");
    std::vector<Real> separators;
    for(std::size_t j=0;j<fibre.size();j+=2) {
        const Rational separator(fibre.at(j).at("sample").get<std::string>());
        separators.push_back(fromRational(separator));
        for(const auto& factor:factors) {
            const auto specialized=atVerticalSeparator(horizontal,factor,separator);
            if(specialized.empty())throw Error(4,"A vertical separator is identically a polynomial root.");
            for(const auto& crossing:realRoots(horizontal,specialized)) {
                const int side=qqbar_cmp_re(crossing.value,x.value);
                if(!side)throw Error(4,"A vertical separator lies on a critical fibre root.");
                if(side*direction>0&&qqbar_cmp_re(crossing.value,near.value)*direction<0)
                    near=crossing;
            }
        }
    }
    const auto nearby=betweenSections(context,x,near);
    const auto roots=fibreRoots(surface,vertical,fromRational(nearby),factors);
    if(2*roots.size()+1!=approaching.at("fibre").size())
        throw Error(4,"Nearby lifting disagrees with the original open stack.");
    std::vector<std::size_t> limits;
    for(const auto& root:roots) {
        context.tick();
        const auto band=std::lower_bound(separators.begin(),separators.end(),root,[](const auto& a,const auto& b) {
            return qqbar_cmp_re(a.value,b.value)<0;
        });
        if(band!=separators.end()&&!qqbar_cmp_re(band->value,root.value))
            throw Error(4,"Certified near-boundary lifting met a separator.");
        limits.push_back(static_cast<std::size_t>(band-separators.begin()));
    }
    return {{"nearby_parameter",nearby.str()},{"vertical_root_limits",std::move(limits)},
            {"positive_infinity",separators.size()}};
}

void joinCertifiedFibreClosures(PlaneComponents& components,const std::vector<std::size_t>& offset,
                               const std::vector<std::vector<CellTruth>>& truth,std::size_t approaching,
                               std::size_t boundary,const Json& certificate) {
    const auto limits=certificate.at("vertical_root_limits").get<std::vector<std::size_t>>();
    const auto infinity=certificate.at("positive_infinity").get<std::size_t>();
    for(std::size_t j=0;j<truth[approaching].size();++j) {
        if(truth[approaching][j]!=CellTruth::True)continue;
        std::size_t begin,end;
        if(j%2) {
            const auto limit=limits.at(j/2);
            if(limit==0||limit==infinity)continue;
            begin=2*limit-1;
            end=begin+1;
        } else {
            const auto lower=j?limits.at(j/2-1):0;
            const auto upper=j/2<limits.size()?limits.at(j/2):infinity;
            begin=lower==0?0:lower==infinity?truth[boundary].size():2*lower-1;
            end=upper==0?0:upper==infinity?truth[boundary].size():2*upper;
        }
        for(std::size_t k=begin;k<end;++k)
            if(truth[boundary][k]==CellTruth::True)
                components.join(offset[approaching]+j,offset[boundary]+k);
    }
}

Json planeSample(const std::vector<std::string>& parameters,const Json& x,const Json& y) {
    if(x.contains("sample")&&y.contains("sample"))
        return {{"kind","rational_tuple"},{"assignment",{{parameters[0],x.at("sample")},{parameters[1],y.at("sample")}}}};
    return {{"kind","bivariate_algebraic_tuple"},{"coordinates",{{parameters[0],x},{parameters[1],y}}}};
}

Json projectParameterPlane(ScalarContext& context,Json report,const RealQuantifier& quantifier,
                           const std::vector<std::string>& parameters,std::size_t topologyAllowance) {
    const auto& base=report.at("base_partition");
    const auto& stacks=base.at("stacks");
    auto lifted=std::move(report.at("cells"));
    std::vector<std::vector<CellTruth>> truth;
    std::vector<std::size_t> offset{0};
    for(const auto& stack:stacks) {
        truth.emplace_back(stack.at("fibre").size(),quantifierIdentity(quantifier.existential));
        offset.push_back(offset.back()+truth.back().size());
    }
    for(const auto& cell:lifted) {
        context.tick();
        auto& value=truth.at(cell.at("base_cell").get<std::size_t>()-1)
                         .at(cell.at("surface_cell").get<std::size_t>()-1);
        value=foldQuantifier(value,storedCellTruth(cell.at("truth")),quantifier.existential);
    }

    PlaneComponents components(offset.back());
    std::vector<std::size_t> firstTrue(stacks.size());
    std::vector<bool> completeFibres(stacks.size());
    for(std::size_t i=0;i<truth.size();++i) {
        const auto found=std::find(truth[i].begin(),truth[i].end(),CellTruth::True);
        firstTrue[i]=static_cast<std::size_t>(found-truth[i].begin());
        completeFibres[i]=std::ranges::all_of(truth[i],[](auto value){return value==CellTruth::True;});
        for(std::size_t j=1;j<truth[i].size();++j)
            if(truth[i][j]==CellTruth::True&&truth[i][j-1]==CellTruth::True)
                components.join(offset[i]+j-1,offset[i]+j);
    }

    bool topologyComplete=true,parentBudgetError=false;
    Json adjacency=Json::array();
    ScalarContext topology(false,[&](std::size_t units) {
        if(units>topologyAllowance)throw LocalLimit{};
        topologyAllowance-=units;
        try { context.tick(units); }
        catch(const Error& failure) { parentBudgetError=failure.status==7;throw; }
    });
    for(std::size_t i=1;i<stacks.size();++i) {
        context.tick();
        if(firstTrue[i-1]==truth[i-1].size()||firstTrue[i]==truth[i].size())continue;
        const auto& left=stacks.at(i-1);
        if(completeFibres[i-1]&&completeFibres[i]) {
            components.join(offset[i-1],offset[i]);
            adjacency.push_back({{"left_stack",i},{"right_stack",i+1},{"proof","whole_vertical_fibres"}});
            continue;
        }
        const auto incoming=left.at("base").at("kind")=="sector"?i-1:i;
        const auto boundary=incoming==i?i-1:i;
        try {
            parentBudgetError=false;
            auto proof=certifyVerticalLimits(topology,parameters,base,stacks.at(incoming),stacks.at(boundary));
            joinCertifiedFibreClosures(components,offset,truth,incoming,boundary,proof);
            proof.update({{"approaching_stack",incoming+1},{"boundary_stack",boundary+1},
                          {"proof","exact_vertical_root_limits"}});
            adjacency.push_back(std::move(proof));
        } catch(const LocalLimit&) {
            topologyComplete=false;
        } catch(const Error& failure) {
            if((failure.status==7&&!parentBudgetError)||failure.status==PENTA_NUMERIC_ARGUMENT)topologyComplete=false;
            else throw;
        }
    }

    Json cells=Json::array(),samples=Json::array(),witness=Json::object();
    std::map<std::size_t,Json> componentsByRoot;
    std::size_t satisfying=0,undefined=0,unresolved=0;
    for(std::size_t i=0;i<truth.size();++i)
        for(std::size_t j=0;j<truth[i].size();++j) {
            context.tick();
            const auto value=truth[i][j];
            cells.push_back({{"base_cell",i+1},{"surface_cell",j+1},{"truth",cellTruthLabel(value)}});
            const auto& x=stacks.at(i).at("base");
            const auto& y=stacks.at(i).at("fibre").at(j);
            const auto xPlot=regionPlotCoordinate(x),yPlot=regionPlotCoordinate(y);
            if(std::isfinite(xPlot)&&std::isfinite(yPlot))
                samples.push_back({xPlot,yPlot,regionTruthCode(value)});
            if(value==CellTruth::Undefined)++undefined;
            if(value==CellTruth::Unproved)++unresolved;
            if(value!=CellTruth::True)continue;
            const auto sample=planeSample(parameters,x,y);
            if(satisfying++==0)witness=sample;
            const auto [component,created]=componentsByRoot.try_emplace(components.root(offset[i]+j),
                 Json{{"kind","plane_component"},{"sample",sample},{"cells",Json::array()}});
            (void)created;
            component->second.at("cells").push_back({i+1,j+1});
        }
    Json regions=Json::array();
    for(auto& component:componentsByRoot)regions.push_back(std::move(component.second));
    const auto count=regions.size();
    report.update({{"status",satisfying?"feasible":unresolved?"unknown":"contradictory"},
                   {"coverage",unresolved?"partial_real_parameter_plane_projection":"complete_real_parameter_plane_projection"},
                   {"execution",unresolved?"partial":"completed"},
                   {"evidence","exact_cylindrical_quantifier_projection"},
                   {"diagnostic",unresolved?"A projected cell depends on unproved predicate evidence.":
                       topologyComplete?"":"Some exact closure incidences exceeded the connectivity budget."},
                   {"variable",parameters[0]},{"parameters",parameters},{"parameter_dimension",2},
                   {"quantifiers",Json::array({{{"kind",quantifier.existential?"exists":"forall"},{"variable",quantifier.variable}}})},
                   {"cells",std::move(cells)},{"lifted_cells",std::move(lifted)},
                   {"regions",std::move(regions)},{"region_count",count},{"projection_complete",unresolved==0},
                   {"region_connectivity_complete",topologyComplete&&unresolved==0},{"adjacency",std::move(adjacency)},
                   {"region_samples",std::move(samples)},{"witness",std::move(witness)},
                   {"satisfying_cells",satisfying},{"undefined_cells",undefined},{"unresolved_cells",unresolved}});
    return report;
}
