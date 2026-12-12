// Included after the existing FLINT periodic-orbit helpers.
namespace periodic_discovery {

struct Chart {
    ScalarContext& context;
    slong bits;
    std::vector<IntervalExpression> expressions;
    std::vector<periodic_orbit::Guard> guards;

    Chart(ScalarContext& scalar,const std::vector<Expr>& ambient,
          const std::vector<std::string>& variables,const std::vector<Rational>& center,
          const std::vector<std::string>& coordinates,std::size_t sector,int direction,
          slong precision,const std::vector<Condition>& sourceGuards)
        :context(scalar),bits(precision) {
        const auto r=context.variable(coordinates[0]),q=context.variable(coordinates[1]);
        const auto one=context.integer(1),two=context.integer(2);
        const auto qSquared=context.pow(q,2);
        const auto denominator=context.add(one,qSquared);
        const auto cosine=context.div(context.sub(one,qSquared),denominator);
        const auto sine=context.div(context.mul(two,q),denominator);
        const bool swap=(sector%2)!=0;
        const auto c=sector==1||sector==2?context.neg(swap?sine:cosine):swap?sine:cosine;
        const auto s=(sector>=2)!=(direction<0)?context.neg(swap?cosine:sine):swap?cosine:sine;
        const auto x=context.mul(r,c),y=context.mul(r,s);
        const Substitutions substitute{
            {variables[0],context.add(x,context.rational(nonlinear_flow::rationalSource(center[0])))},
            {variables[1],context.add(y,context.rational(nonlinear_flow::rationalSource(center[1])))}
        };
        const auto fx=context.substitute(ambient[0],substitute);
        const auto fy=context.substitute(ambient[1],substitute);
        const auto radial=context.add(context.mul(x,fx),context.mul(y,fy));
        const auto angular=context.mul(context.integer(direction),
            context.sub(context.mul(x,fy),context.mul(y,fx)));
        const auto qSpeed=context.div(two,denominator);
        const auto dr=context.div(context.mul(context.mul(qSpeed,r),radial),angular);
        const auto dt=context.div(context.mul(qSpeed,context.pow(r,2)),angular);
        // Cancel exact common factors before interval evaluation. The original
        // source guards are evaluated on each full tube independently.
        const auto reduced=executePolynomials(context,{{"variables",coordinates},{"rows",2},{"columns",1},
            {"entries",{context.source(dr),context.source(dt)}}},"rational_field").value();
        if(!reduced.contains("entries")||reduced.at("entries").size()!=2)
            throw Error(4,"Exact radial shooting normalization returned no usable field.");
        const auto rate=context.parse(reduced.at("entries").at(0).get<std::string>());
        const auto elapsed=context.parse(reduced.at("entries").at(1).get<std::string>());
        std::size_t remaining=2048;
        const auto compile=[&](const Expr& expression) {
            return IntervalExpression(expressionGraph(context,expression),coordinates,bits,remaining);
        };
        expressions.push_back(compile(rate));
        expressions.push_back(compile(elapsed));
        expressions.push_back(compile(context.diff(rate,coordinates[0])));
        expressions.push_back(compile(context.diff(rate,coordinates[1])));
        for(const auto& guard:sourceGuards) {
            if(guard.relation!="nonzero"&&guard.relation!="positive"&&guard.relation!="nonnegative")
                throw Error(1,"Validated shooting supports rational nonzero and sign guards.");
            guards.push_back({compile(context.substitute(guard.expression,substitute)),guard.relation=="nonzero"});
        }
    }

    bool evaluate(const arb_t radius,const arb_t parameter,arb_t dr,arb_t dt,
                  arb_t dRadius,arb_t dParameter,bool derivatives) const {
        if(!arb_is_positive(radius)||!nonlinear_flow::bounded(radius))return false;
        Balls inputs(2);
        arb_set(inputs[0].value,radius);
        arb_set(inputs[1].value,parameter);
        Ball value;
        for(const auto& guard:guards) {
            if(!guard.expression.evaluate(context,inputs,value.value,bits)||
               (guard.nonzero?!arb_is_nonzero(value.value):!arb_is_positive(value.value)))return false;
        }
        const auto eval=[&](std::size_t index,arb_t answer) {
            return expressions[index].evaluate(context,inputs,answer,bits)&&nonlinear_flow::bounded(answer);
        };
        return eval(0,dr)&&eval(1,dt)&&arb_is_positive(dt)&&
            (!derivatives||(eval(2,dRadius)&&eval(3,dParameter)));
    }
};

struct Step {
    Ball radius;
    Ball elapsed;
    Ball variation;
};

nonlinear_flow::StepFailure step(const Chart& chart,const arb_t initial,
    const Rational& parameter,const Rational& size,Step& output) {
    using Failure=nonlinear_flow::StepFailure;
    const auto bits=chart.bits;
    Rational end;
    fmpq_add(end.value,parameter.value,size.value);
    Ball q0,q1,qSpan,h,offsets,middle,initialSlope,rate,elapsed,dr,dq;
    arb_set_fmpq(q0.value,parameter.value,bits);
    arb_set_fmpq(q1.value,end.value,bits);
    arb_union(qSpan.value,q0.value,q1.value,bits);
    arb_set_fmpq(h.value,size.value,bits);
    arb_union(offsets.value,offsets.value,h.value,bits);
    arb_set_arf(middle.value,arb_midref(initial));
    if(!chart.evaluate(middle.value,q0.value,initialSlope.value,elapsed.value,dr.value,dq.value,false))
        return Failure::start_domain;
    Ball tube;
    arb_set(tube.value,initial);
    arb_addmul(tube.value,offsets.value,initialSlope.value,bits);
    arb_union(tube.value,tube.value,initial,bits);
    nonlinear_flow::inflate(tube.value);

    for(std::size_t attempt=0;attempt<8;++attempt) {
        if(!chart.evaluate(tube.value,qSpan.value,rate.value,elapsed.value,dr.value,dq.value,true))
            return Failure::tube_domain;
        Ball picard;
        arb_set(picard.value,initial);
        arb_addmul(picard.value,offsets.value,rate.value,bits);
        if(!arb_contains(tube.value,picard.value)) {
            arb_union(tube.value,tube.value,picard.value,bits);
            nonlinear_flow::inflate(tube.value);
            continue;
        }

        arb_mul(output.variation.value,h.value,dr.value,bits);
        Magnitude product;
        arb_get_mag(product.value,output.variation.value);
        if(mag_cmp_2exp_si(product.value,0)>=0)return Failure::contraction;

        // Bound the midpoint solution to second order. Its whole initial
        // interval is then transported by the enclosed scalar flow derivative
        // exp(integral dr'/dr), rather than repeating a dependent interval sum.
        Ball acceleration,halfH2,propagation,taylor,integral;
        arb_set(acceleration.value,dq.value);
        arb_addmul(acceleration.value,dr.value,rate.value,bits);
        arb_mul(halfH2.value,h.value,h.value,bits);
        arb_mul_2exp_si(halfH2.value,halfH2.value,-1);
        arb_set(taylor.value,middle.value);
        arb_addmul(taylor.value,h.value,initialSlope.value,bits);
        arb_addmul(taylor.value,halfH2.value,acceleration.value,bits);
        arb_exp(propagation.value,output.variation.value,bits);
        arb_get_mag(product.value,propagation.value);
        mag_mul(product.value,product.value,arb_radref(initial));
        arb_add_error_mag(taylor.value,product.value);
        arb_set(integral.value,initial);
        arb_addmul(integral.value,h.value,rate.value,bits);
        if(!nonlinear_flow::bounded(taylor.value)||!nonlinear_flow::bounded(integral.value))
            return Failure::range;
        if(!arb_intersection(output.radius.value,taylor.value,integral.value,bits))
            throw Error(4,"The validated shooting endpoint enclosures failed their consistency check.");
        arb_mul(output.elapsed.value,h.value,elapsed.value,bits);
        return Failure::none;
    }
    return Failure::inclusion;
}

struct Shot {
    Step result;
    std::string_view termination="not_attempted";

    bool complete() const {return termination=="completed";}
};

void shoot(const std::vector<Chart>& charts,const arb_t initial,std::size_t pieces,
           std::size_t& remaining,Shot& shot) {
    constexpr std::size_t maxHalvings=10;
    const auto bits=charts.front().bits;
    arb_set(shot.result.radius.value,initial);
    Rational baseline;
    fmpq_set_si(baseline.value,1,static_cast<ulong>(pieces));
    struct Piece {Rational size;std::size_t depth;};
    for(const auto& chart:charts) {
        Rational position;
        for(std::size_t i=0;i<pieces;++i) {
            std::vector<Piece> queue{{baseline,0}};
            while(!queue.empty()) {
                if(remaining==0) {shot.termination="step_budget_exhausted";return;}
                --remaining;
                chart.context.tick();
                const auto current=queue.back();
                queue.pop_back();
                Step accepted;
                const auto failure=step(chart,shot.result.radius.value,position,current.size,accepted);
                if(failure!=nonlinear_flow::StepFailure::none) {
                    if(failure==nonlinear_flow::StepFailure::start_domain||current.depth==maxHalvings) {
                        shot.termination=nonlinear_flow::label(failure);
                        return;
                    }
                    Rational half;
                    fmpq_div_2exp(half.value,current.size.value,1);
                    queue.push_back({half,current.depth+1});
                    queue.push_back({half,current.depth+1});
                    continue;
                }
                fmpq_add(position.value,position.value,current.size.value);
                arb_swap(shot.result.radius.value,accepted.radius.value);
                arb_add(shot.result.elapsed.value,shot.result.elapsed.value,accepted.elapsed.value,bits);
                arb_add(shot.result.variation.value,shot.result.variation.value,accepted.variation.value,bits);
            }
        }
        if(!fmpq_is_one(position.value))throw Error(4,"A certified shot did not cover the full angular chart.");
    }
    shot.termination="completed";
}

int sign(const arb_t value) {
    return arb_is_positive(value)?1:arb_is_negative(value)?-1:0;
}

struct ReturnSign {
    int direction=0;
    std::string_view termination="not_attempted";
    Json range=Json();
};

ReturnSign displacement(const std::vector<Chart>& charts,const Rational& initial,
                       std::size_t pieces,std::size_t& remaining) {
    const auto bits=charts.front().bits;
    Ball input;
    arb_set_fmpq(input.value,initial.value,bits);
    Shot shot;
    shoot(charts,input.value,pieces,remaining,shot);
    if(!shot.complete())return {0,shot.termination,Json()};
    Ball change;
    arb_sub(change.value,shot.result.radius.value,input.value,bits);
    periodic_orbit::EnclosedRange range;
    range.include(change.value,bits);
    return {sign(change.value),shot.termination,range.endpoints()};
}

void retainInterval(Json& out,const char* key,const char* lowerKey,const char* upperKey,
                    const char* presentKey,const arb_t interval,slong bits) {
    periodic_orbit::EnclosedRange range;
    range.include(interval,bits);
    out[key]=range.endpoints();
    const auto lower=arf_get_d(range.lower.value,ARF_RND_FLOOR);
    const auto upper=arf_get_d(range.upper.value,ARF_RND_CEIL);
    if(std::isfinite(lower)&&std::isfinite(upper)) {
        out[lowerKey]=lower;
        out[upperKey]=upper;
        out[presentKey]=1;
    }
}

Json discover(ScalarContext& context,const Json& request) {
    const auto vars=request.at("variables").get<std::vector<std::string>>();
    const auto& entries=request.at("entries");
    const auto requested=request.value("direction",std::string("either"));
    const auto bits= request.value("bits",std::size_t{128});
    const auto pieces=request.value("pieces",std::size_t{48});
    const auto maximum=request.value("max_steps",std::size_t{4096});
    const auto refinements=request.value("refine_rounds",std::size_t{6});
    if(context.approximate()||context.complex()||vars.size()!=2||vars[0]==vars[1]||
       !entries.is_array()||entries.size()!=2||bits<32||bits>1024||pieces<4||pieces>256||
       maximum<1||maximum>32768||refinements>24||
       (requested!="either"&&requested!="ccw"&&requested!="cw"))
        throw Error(1,"Use two exact real states, 4..256 slabs per quadrant, and bounded return refinements.");

    ScalarContext endpoints(false,[&](std::size_t work){context.tick(work);});
    ExactInterval section;
    std::vector<Rational> center(2);
    readRational(endpoints,request.at("inner_radius"),section.lower.value);
    readRational(endpoints,request.at("outer_radius"),section.upper.value);
    if(fmpq_sgn(section.lower.value)<=0||fmpq_cmp(section.lower.value,section.upper.value)>=0)
        throw Error(1,"The two section radii must satisfy 0 < inner_radius < outer_radius.");
    if(const auto position=request.find("center");position!=request.end()) {
        if(!position->is_array()||position->size()!=2)throw Error(1,"Use a two-entry exact rational center.");
        for(std::size_t i=0;i<2;++i)readRational(endpoints,position->at(i),center[i].value);
    }
    if(endpoints.approximate()||!endpoints.conditions().empty())
        throw Error(1,"Section geometry must consist of unguarded exact rational constants.");

    // Keep original assumptions and denominator exclusions separate from
    // the new chart variables and from algebraic normalization.
    std::vector<Expr> ambient;
    for(const auto& value:entries) {
        if(!value.is_string())throw Error(1,"Use exact rational field components.");
        ambient.push_back(context.parse(value.get<std::string>()));
    }
    if(context.approximate())throw Error(1,"Validated shooting requires exact rational coefficients.");
    const auto guards=context.conditions();
    auto out=base("rigorous_periodic_orbit_discovery","partial");
    out["orbit_exists"]=0;
    out["unique_on_section"]=0;
    out["has_binary64_period"]=0;
    out["has_binary64_radius"]=0;
    out["working_precision_bits"]=bits;
    out["direction"]="unproved";
    out["stability"]="unproved";
    out["method"]="Arb radial return map with interval Picard and mean-value Taylor shooting";
    auto proof=Json::object();
    auto remaining=maximum;
    const auto resolve=[&](std::string_view outcome,bool found) {
        out["outcome"]=outcome;
        out["steps_attempted"]=maximum-remaining;
        out["execution"]=found?"completed":"partial";
        out["coverage"]=found?"complete_for_declared_scope":"partial";
        out["verification"]=found?"interval_certified":"unchecked";
        out["evidence"]=out["verification"];
        out["text"]=found?"Certified a periodic orbit in the returned section interval.":
                           "The radial shooting calculation did not certify a periodic orbit.";
        out["proof"]=proof;
        out["proof_report"]=proof.dump();
        return out;
    };
    const auto precision=static_cast<slong>(bits);
    std::size_t expressionBudget=2048;
    const IntervalExpression vertical(expressionGraph(context,ambient[1]),vars,precision,expressionBudget);
    Rational middle;
    midpoint(middle,section);
    fmpq_add(middle.value,middle.value,center[0].value);
    Balls point(2);
    arb_set_fmpq(point[0].value,middle.value,precision);
    arb_set_fmpq(point[1].value,center[1].value,precision);
    Ball speed;
    if(!vertical.evaluate(context,point,speed.value,precision)||!sign(speed.value))
        return resolve("rotation_unresolved",false);
    const int direction=sign(speed.value);
    if((requested=="ccw"&&direction<0)||(requested=="cw"&&direction>0))
        return resolve("rotation_unresolved",false);

    std::set<std::string> occupied(vars.begin(),vars.end());
    const auto addSymbols=[&](const Expr& expression) {
        const auto symbols=context.symbols(expression);
        occupied.insert(symbols.begin(),symbols.end());
    };
    for(const auto& expression:ambient)addSymbols(expression);
    for(const auto& guard:guards)addSymbols(guard.expression);
    const std::vector<std::string> coordinates{periodic_curve::freshName(occupied,"pentaShootingRadius"),
                                              periodic_curve::freshName(occupied,"pentaShootingPhase")};
    std::vector<Chart> charts;
    charts.reserve(4);
    for(std::size_t sector=0;sector<4;++sector)
        charts.emplace_back(context,ambient,vars,center,coordinates,sector,direction,precision,guards);

    auto left=displacement(charts,section.lower,pieces,remaining);
    auto right=displacement(charts,section.upper,pieces,remaining);
    const auto remember=[&] {
        proof["lower_return"]={{"radius",nonlinear_flow::rationalSource(section.lower)},
            {"status",left.termination},{"displacement_sign",left.direction},{"displacement_bounds",left.range}};
        proof["upper_return"]={{"radius",nonlinear_flow::rationalSource(section.upper)},
            {"status",right.termination},{"displacement_sign",right.direction},{"displacement_bounds",right.range}};
    };
    remember();
    if(left.termination!="completed"||right.termination!="completed")
        return resolve("return_flow_unproved",false);
    if(!left.direction||!right.direction||left.direction==right.direction)
        return resolve("return_signs_unproved",false);

    const auto retainSign=[&](const Rational& probe,ReturnSign evaluation) {
        if(!evaluation.direction||fmpq_cmp(probe.value,section.lower.value)<=0||
           fmpq_cmp(probe.value,section.upper.value)>=0)return false;
        if(evaluation.direction==left.direction) {
            fmpq_set(section.lower.value,probe.value);
            left=std::move(evaluation);
        } else {
            fmpq_set(section.upper.value,probe.value);
            right=std::move(evaluation);
        }
        return true;
    };
    std::size_t accepted=0;
    for(std::size_t trial=0;trial<refinements&&remaining>8*pieces;++trial) {
        midpoint(middle,section);
        bool narrowed=retainSign(middle,displacement(charts,middle,pieces,remaining));
        if(!narrowed&&remaining>8*pieces) {
            // An unresolved midpoint can lie close to the actual crossing.
            // Nearby strict signs can still shrink the bracket around it.
            Rational leftProbe,rightProbe;
            fmpq_add(leftProbe.value,section.lower.value,middle.value);
            fmpq_div_2exp(leftProbe.value,leftProbe.value,1);
            fmpq_add(rightProbe.value,section.upper.value,middle.value);
            fmpq_div_2exp(rightProbe.value,rightProbe.value,1);
            narrowed=retainSign(leftProbe,displacement(charts,leftProbe,pieces,remaining));
            if(remaining>8*pieces&&fmpq_cmp(rightProbe.value,section.upper.value)<0)
                narrowed=retainSign(rightProbe,displacement(charts,rightProbe,pieces,remaining))||narrowed;
        }
        if(!narrowed)break;
        ++accepted;
    }
    remember();
    out["refinements_accepted"]=accepted;
    const Enclosure initial(Box{section},precision);
    Shot full;
    shoot(charts,initial.box.front().value,pieces,remaining,full);
    proof["whole_section_flow"]=full.termination;
    if(!full.complete())return resolve("section_continuity_unproved",false);

    out["orbit_exists"]=1;
    out["direction"]=direction>0?"ccw":"cw";
    retainInterval(out,"section_radius_bounds","radius_lower","radius_upper","has_binary64_radius",
                   initial.box.front().value,precision);
    Balls pointBounds(2);
    arb_set_fmpq(pointBounds[0].value,center[0].value,precision);
    arb_add(pointBounds[0].value,pointBounds[0].value,initial.box.front().value,precision);
    arb_set_fmpq(pointBounds[1].value,center[1].value,precision);
    out["section_bounds"]=bounds(pointBounds,precision);
    retainInterval(out,"period_bounds","period_lower","period_upper","has_binary64_period",
                   full.result.elapsed.value,precision);
    periodic_orbit::EnclosedRange variation;
    variation.include(full.result.variation.value,precision);
    proof["log_return_derivative_bounds"]=variation.endpoints();
    if(const auto variationSign=sign(full.result.variation.value)) {
        out["unique_on_section"]=1;
        out["stability"]=variationSign<0?"hyperbolic_attractor":"hyperbolic_repeller";
    }
    return resolve("periodic_orbit_discovered",true);
}

} // namespace periodic_discovery
