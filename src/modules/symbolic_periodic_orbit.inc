// Included after the rational interval and endpoint helpers in the FLINT adapter.
namespace periodic_orbit {

enum class Claim { domain, rotation, inner_boundary, outer_boundary, divergence };

struct Guard {
    IntervalExpression expression;
    bool nonzero;
};

struct EnclosedRange {
    Endpoint lower, upper;
    bool populated=false;

    void include(const arb_t value,slong bits) {
        Endpoint lo,hi;
        arb_get_lbound_arf(lo.value,value,bits);
        arb_get_ubound_arf(hi.value,value,bits);
        if(!populated||arf_cmp(lo.value,lower.value)<0)arf_set(lower.value,lo.value);
        if(!populated||arf_cmp(hi.value,upper.value)>0)arf_set(upper.value,hi.value);
        populated=true;
    }

    Json endpoints() const {return Json::array({dyadic(lower),dyadic(upper)});}
};

class AnnulusField {
public:
    AnnulusField(ScalarContext& context,const Json& entries,const std::vector<std::string>& variables,
                 const std::vector<Rational>& center,const Rational& inner,const Rational& outer,
                 bool reverse,slong bits)
        : context_(context),bits_(bits),reverse_(reverse) {
        Rational width;
        fmpq_sub(width.value,outer.value,inner.value);
        arb_set_fmpq(inner_.value,inner.value,bits_);
        arb_set_fmpq(width_.value,width.value,bits_);
        std::vector<Expr> components;
        for(const auto& source:entries) {
            if(!source.is_string())throw Error(1,"Periodic-orbit certification needs two exact rational field components.");
            components.push_back(context_.parse(source.get_ref<const std::string&>()));
        }
        // Freeze original guards before translation, then translate them once
        // alongside the field. Fresh coordinates avoid applying assumptions
        // on the original variables to their shifted counterparts.
        const auto sourceGuards=context_.conditions();
        std::set<std::string> occupied(variables.begin(),variables.end());
        const auto reserve=[&](const Expr& expr) {
            const auto symbols=context_.symbols(expr);
            occupied.insert(symbols.begin(),symbols.end());
        };
        for(const auto& component:components)reserve(component);
        for(const auto& guard:sourceGuards)reserve(guard.expression);
        std::vector<std::string> coordinateNames;
        std::vector<Expr> offsets;
        Substitutions translate;
        for(std::size_t i=0;i<2;++i) {
            auto name="pentaOrbitOffset"+std::to_string(i);
            while(!occupied.insert(name).second)name+='_';
            coordinateNames.push_back(name);
            offsets.push_back(context_.variable(name));
            translate.emplace(variables[i],
                context_.add(offsets.back(),context_.rational(nonlinear_flow::rationalSource(center[i]))));
        }
        std::size_t remaining=2048;
        const auto compile=[&](const Expr& expr) {
            return IntervalExpression(expressionGraph(context_,expr),coordinateNames,bits_,remaining);
        };
        for(auto& component:components) {
            component=context_.substitute(component,translate);
            field_.push_back(compile(component));
        }
        for(const auto& guard:sourceGuards) {
            if(guard.relation!="nonzero"&&guard.relation!="positive"&&guard.relation!="nonnegative")
                throw Error(1,"Periodic-orbit certification supports exact nonzero and strict source-domain guards.");
            guards_.push_back({compile(context_.substitute(guard.expression,translate)),guard.relation=="nonzero"});
        }
        // Form the exact observables in coordinates relative to the center.
        // This preserves cancellations within and between the components.
        const auto radial=context_.add(context_.mul(offsets[0],components[0]),context_.mul(offsets[1],components[1]));
        const auto angular=context_.sub(context_.mul(offsets[0],components[1]),context_.mul(offsets[1],components[0]));
        const auto divergence=context_.add(context_.diff(components[0],coordinateNames[0]),
                                           context_.diff(components[1],coordinateNames[1]));
        observables_.push_back(compile(context_.expand(radial)));
        observables_.push_back(compile(context_.expand(angular)));
        observables_.push_back(compile(context_.expand(divergence)));
        if(context_.approximate())throw Error(1,"Periodic-orbit certification requires exact real rational coefficients.");
    }

    // The first input is the fractional radial coordinate and the second
    // parameterizes the first quadrant by a rational half-angle chart.
    bool evaluate(Claim claim,std::size_t sector,const Balls& input,int direction,arb_t value) const {
        Ball radius,denominator,cosine,sine;
        arb_mul(radius.value,width_.value,input[0].value,bits_);
        arb_add(radius.value,radius.value,inner_.value,bits_);
        arb_sqr(denominator.value,input[1].value,bits_);
        arb_neg(cosine.value,denominator.value);
        arb_add_ui(cosine.value,cosine.value,1,bits_);
        arb_add_ui(denominator.value,denominator.value,1,bits_);
        arb_div(cosine.value,cosine.value,denominator.value,bits_);
        arb_mul_2exp_si(sine.value,input[1].value,1);
        arb_div(sine.value,sine.value,denominator.value,bits_);
        const bool swap=sector%2!=0;
        Balls coordinates(2);
        arb_mul(coordinates[0].value,radius.value,swap?sine.value:cosine.value,bits_);
        arb_mul(coordinates[1].value,radius.value,swap?cosine.value:sine.value,bits_);
        if(sector==1||sector==2)arb_neg(coordinates[0].value,coordinates[0].value);
        if(sector>=2)arb_neg(coordinates[1].value,coordinates[1].value);
        if(claim==Claim::domain) {
            for(const auto& guard:guards_)
                if(!guard.expression.evaluate(context_,coordinates,value,bits_)||
                   (guard.nonzero?!arb_is_nonzero(value):!arb_is_positive(value)))return false;
            return std::all_of(field_.begin(),field_.end(),[&](const auto& entry) {
                return entry.evaluate(context_,coordinates,value,bits_)&&nonlinear_flow::bounded(value);
            });
        }

        const bool angular=claim==Claim::rotation;
        const bool divergence=claim==Claim::divergence;
        const auto& observable=observables_[angular?1:divergence?2:0];
        if(!observable.evaluate(context_,coordinates,value,bits_))return false;
        if(angular) {
            arb_sqr(radius.value,radius.value,bits_);
            arb_div(value,value,radius.value,bits_);
            if(direction<0)arb_neg(value,value);
        } else if((claim!=Claim::inner_boundary)!=reverse_) {
            arb_neg(value,value);
        }
        return nonlinear_flow::bounded(value);
    }

private:
    ScalarContext& context_;
    slong bits_;
    bool reverse_;
    Ball inner_,width_;
    std::vector<IntervalExpression> field_,observables_;
    std::vector<Guard> guards_;
};

Box chart(Claim claim) {
    Box panel(2);
    fmpq_one(panel[1].upper.value);
    if(claim!=Claim::inner_boundary)fmpq_one(panel[0].upper.value);
    if(claim==Claim::outer_boundary)fmpq_one(panel[0].lower.value);
    return panel;
}

struct Cover {
    std::string_view status="not_checked";
    std::size_t visited=0;
    std::size_t accepted=0;
    EnclosedRange range;

    Json report(bool includeRange) const {
        auto data=Json{{"status",status},{"visited",visited},{"accepted",accepted}};
        if(includeRange&&status=="certified")data["signed_range"]=range.endpoints();
        return data;
    }
};

void cover(ScalarContext& context,const AnnulusField& field,Claim claim,int direction,
           std::size_t& cells,std::size_t depthLimit,slong bits,Cover& result,bool tightenRotation=false) {
    struct Panel {std::size_t sector;std::size_t depth;Box bounds;};
    std::vector<Panel> pending;
    for(std::size_t i=4;i-- >0;)pending.push_back({i,0,chart(claim)});
    result.status="certified";
    while(!pending.empty()) {
        if(cells==0) {
            result.status="cell_budget";
            return;
        }
        context.tick();
        --cells;
        ++result.visited;
        const auto panel=std::move(pending.back());
        pending.pop_back();
        const Enclosure input(panel.bounds,bits);
        Ball value;
        const bool domain=claim==Claim::domain;
        if(field.evaluate(claim,panel.sector,input.box,direction,value.value)&&
           (domain||arb_is_positive(value.value))) {
            if(!domain) {
                Endpoint lower;
                arb_get_lbound_arf(lower.value,value.value,bits);
                Endpoint upper,twiceLower;
                if(tightenRotation) {
                    arb_get_ubound_arf(upper.value,value.value,bits);
                    arf_mul_2exp_si(twiceLower.value,lower.value,1);
                }
                if(arf_sgn(lower.value)>0&&(!tightenRotation||arf_cmp(upper.value,twiceLower.value)<=0)) {
                    result.range.include(value.value,bits);
                    ++result.accepted;
                    continue;
                }
            } else {
                ++result.accepted;
                continue;
            }
        }
        if(!domain&&field.evaluate(claim,panel.sector,input.center,direction,value.value)&&
           arb_is_nonpositive(value.value)) {
            result.status="nonpositive_sample";
            return;
        }
        const auto axis=trapping_region::widestAxis(panel.bounds);
        if(panel.depth==depthLimit||axis==panel.bounds.size()) {
            result.status="depth_limit";
            return;
        }
        Rational middle;
        midpoint(middle,panel.bounds[axis]);
        auto left=panel.bounds,right=panel.bounds;
        fmpq_set(left[axis].upper.value,middle.value);
        fmpq_set(right[axis].lower.value,middle.value);
        pending.push_back({panel.sector,panel.depth+1,std::move(right)});
        pending.push_back({panel.sector,panel.depth+1,std::move(left)});
    }
}

int rotationDirection(const AnnulusField& field,const std::string& requested) {
    if(requested=="ccw")return 1;
    if(requested=="cw")return -1;
    Balls sample(2);
    arb_one(sample[0].value);
    arb_mul_2exp_si(sample[0].value,sample[0].value,-1);
    Ball omega;
    if(!field.evaluate(Claim::rotation,0,sample,1,omega.value))return 0;
    return arb_is_positive(omega.value)?1:arb_is_negative(omega.value)?-1:0;
}

void reportPeriod(Json& result,const EnclosedRange& omega,slong bits) {
    Ball turn;
    arb_const_pi(turn.value,bits);
    arb_mul_2exp_si(turn.value,turn.value,1);
    Endpoint angleLower,angleUpper,periodLower,periodUpper;
    arb_get_lbound_arf(angleLower.value,turn.value,bits);
    arb_get_ubound_arf(angleUpper.value,turn.value,bits);
    arf_div(periodLower.value,angleLower.value,omega.upper.value,bits,ARF_RND_FLOOR);
    arf_div(periodUpper.value,angleUpper.value,omega.lower.value,bits,ARF_RND_CEIL);
    result["period_bounds"]=Json::array({dyadic(periodLower),dyadic(periodUpper)});
    const double lower=arf_get_d(periodLower.value,ARF_RND_FLOOR);
    const double upper=arf_get_d(periodUpper.value,ARF_RND_CEIL);
    if(std::isfinite(lower)&&std::isfinite(upper)) {
        result["period_lower"]=lower;
        result["period_upper"]=upper;
        result["has_binary64_period"]=1;
    }
}

Json certify(ScalarContext& context,const Json& request) {
    const auto variables=request.at("variables").get<std::vector<std::string>>();
    const auto& entries=request.at("entries");
    const auto requested=request.value("direction",std::string("either"));
    const auto timeDirection=request.value("time_direction",std::string("forward"));
    const auto bits=request.value("bits",std::size_t{128});
    const auto cellLimit=request.value("max_cells",std::size_t{8192});
    const auto depthLimit=request.value("max_depth",std::size_t{20});
    const auto uniqueness=request.value("prove_uniqueness",std::size_t{1});
    if(context.approximate()||context.complex()||variables.size()!=2||variables[0]==variables[1]||
       !entries.is_array()||entries.size()!=2||bits<32||bits>1024||
       cellLimit<1||cellLimit>32768||depthLimit>28||uniqueness>1||
       (requested!="either"&&requested!="cw"&&requested!="ccw")||
       (timeDirection!="forward"&&timeDirection!="backward"))
        throw Error(1,"Use two distinct exact real states, a supported rotation and time direction, and bounded interval options.");
    for(const auto& variable:variables)(void)context.variable(variable);
    ScalarContext endpoints(false,[&](std::size_t work){context.tick(work);});
    Rational inner,outer;
    readRational(endpoints,request.at("inner_radius"),inner.value);
    readRational(endpoints,request.at("outer_radius"),outer.value);
    if(fmpq_sgn(inner.value)<=0||fmpq_cmp(inner.value,outer.value)>=0)
        throw Error(1,"Periodic-orbit annuli require 0 < inner_radius < outer_radius.");
    std::vector<Rational> center(2);
    if(const auto position=request.find("center");position!=request.end()) {
        if(!position->is_array()||position->size()!=2)throw Error(1,"The annulus center must contain two exact rational coordinates.");
        for(std::size_t i=0;i<2;++i)readRational(endpoints,position->at(i),center[i].value);
    }
    if(endpoints.approximate()||!endpoints.conditions().empty())
        throw Error(1,"The annulus geometry must consist of unguarded exact rational constants.");
    const auto precision=static_cast<slong>(bits);
    const bool reverse=timeDirection=="backward";
    const AnnulusField field(context,entries,variables,center,inner,outer,reverse,precision);
    Cover domain,rotation,innerBoundary,outerBoundary,divergence;
    auto cells=cellLimit;
    int direction=0;
    std::string_view outcome="domain_unresolved";
    cover(context,field,Claim::domain,direction,cells,depthLimit,precision,domain);
    if(domain.status=="certified") {
        outcome="rotation_unresolved";
        direction=rotationDirection(field,requested);
        if(direction)cover(context,field,Claim::rotation,direction,cells,depthLimit,precision,rotation);
    }
    if(rotation.status=="certified") {
        outcome="boundary_unresolved";
        cover(context,field,Claim::inner_boundary,direction,cells,depthLimit,precision,innerBoundary);
        if(innerBoundary.status=="certified")
            cover(context,field,Claim::outer_boundary,direction,cells,depthLimit,precision,outerBoundary);
    }
    const bool exists=outerBoundary.status=="certified";
    if(exists) {
        outcome="periodic_orbit_certified";
        if(uniqueness)cover(context,field,Claim::divergence,direction,cells,depthLimit,precision,divergence);
    }
    const bool unique=divergence.status=="certified";
    // A sign proof alone may leave an arbitrarily weak lower speed bound.
    // Refine separately so a limited period refinement cannot lose existence.
    Cover tighterRotation;
    if(exists&&cells>0) {
        Endpoint twiceLower;
        arf_mul_2exp_si(twiceLower.value,rotation.range.lower.value,1);
        if(arf_cmp(rotation.range.upper.value,twiceLower.value)>0) {
            const auto refinementBudget=std::min<std::size_t>(cells,4096);
            auto remaining=refinementBudget;
            cover(context,field,Claim::rotation,direction,remaining,depthLimit,precision,tighterRotation,true);
            cells-=refinementBudget-remaining;
        }
    }
    auto result=base("rigorous_periodic_orbit",exists?"complete_for_declared_scope":"partial");
    result["execution"]=exists?"completed":"partial";
    result["verification"]=exists?"interval_certified":"unchecked";
    result["evidence"]=exists?"interval_certified":"unchecked";
    result["outcome"]=outcome;
    result["orbit_exists"]=exists?1:0;
    result["unique_in_annulus"]=unique?1:0;
    result["direction"]=rotation.status=="certified"?(direction>0?"ccw":"cw"):"unproved";
    result["time_direction"]=timeDirection;
    result["stability"]=unique?(reverse?"hyperbolic_repeller":"hyperbolic_attractor"):"unproved";
    result["visited_cells"]=cellLimit-cells;
    result["working_precision_bits"]=bits;
    result["method"]="Arb annulus cover and Poincare return-map fixed point";
    result["has_binary64_period"]=0;
    result["period_lower"]=0.;
    result["period_upper"]=0.;
    auto proof=Json{{"domain",domain.report(false)},{"rotation",rotation.report(true)},
                    {"inner_boundary",innerBoundary.report(true)},{"outer_boundary",outerBoundary.report(true)},
                    {"negative_divergence_in_checked_time",divergence.report(true)},
                    {"rotation_refinement",tighterRotation.report(true)}};
    result["proof"]=proof;
    result["proof_report"]=proof.dump();
    if(exists) {
        if(tighterRotation.status=="certified") {
            if(arf_cmp(tighterRotation.range.lower.value,rotation.range.lower.value)>0)
                arf_set(rotation.range.lower.value,tighterRotation.range.lower.value);
            if(arf_cmp(tighterRotation.range.upper.value,rotation.range.upper.value)<0)
                arf_set(rotation.range.upper.value,tighterRotation.range.upper.value);
        }
        reportPeriod(result,rotation.range,precision);
    }
    result["text"]=exists?(unique?(reverse?
        "Certified a unique hyperbolic repelling periodic orbit in the annulus.":
        "Certified a unique hyperbolic attracting periodic orbit in the annulus."):
        "Certified at least one periodic orbit in the annulus."):
        "The annulus proof did not certify a periodic orbit.";
    result["latex"]="\\text{"+result.at("text").get<std::string>()+'}';
    return result;
}

} // namespace periodic_orbit
