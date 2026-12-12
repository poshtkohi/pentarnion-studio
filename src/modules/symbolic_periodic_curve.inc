// Included after the planar Arb periodic-orbit adapter.
namespace periodic_curve {

using periodic_orbit::Guard;

std::string freshName(std::set<std::string>& names,std::string name) {
    while(!names.insert(name).second)name+='_';
    return name;
}

Json polynomialReport(ScalarContext& context,const std::vector<std::string>& coordinates,
                      const std::vector<Expr>& expressions) {
    auto entries=Json::array();
    for(const auto& expr:expressions)entries.push_back(context.source(expr));
    return executePolynomials(context,{{"variables",coordinates},{"entries",std::move(entries)}},
                              "polynomial_info").value();
}

class CurveProof {
public:
    CurveProof(ScalarContext& context,const Json& request,const std::vector<std::string>& variables,
               const Rational& radius,const std::vector<Rational>& center,slong bits)
        : context_(context),bits_(bits) {
        std::vector<Expr> ambient,graph;
        for(const auto& source:request.at("entries")) {
            if(!source.is_string())throw Error(1,"Supply exact rational polynomial vector-field components.");
            ambient.push_back(context_.parse(source.get_ref<const std::string&>()));
        }
        for(const auto& source:request.at("graph")) {
            if(!source.is_string())throw Error(1,"Supply exact polynomial graph components.");
            graph.push_back(context_.parse(source.get_ref<const std::string&>()));
        }
        const auto sourceGuards=context_.conditions();
        if(context_.approximate())throw Error(1,"Periodic curves require exact rational polynomial coefficients.");
        (void)polynomialReport(context_,variables,ambient);
        (void)polynomialReport(context_,{variables[0],variables[1]},graph);

        std::set<std::string> names(variables.begin(),variables.end());
        for(const auto& guard:sourceGuards) {
            const auto symbols=context_.symbols(guard.expression);
            names.insert(symbols.begin(),symbols.end());
        }
        chartNames_={freshName(names,"pentaCurveCos"),freshName(names,"pentaCurveSin")};
        const auto c=context_.variable(chartNames_[0]),s=context_.variable(chartNames_[1]);
        circle_=context_.sub(context_.add(context_.pow(c,2),context_.pow(s,2)),context_.integer(1));
        const Substitutions graphCoordinates{{variables[0],c},{variables[1],s}};
        for(auto& entry:graph)entry=context_.substitute(entry,graphCoordinates);
        std::vector<Expr> fromCircle;
        for(const auto& entry:graph)fromCircle.push_back(normalForm(entry));
        const auto forms=polynomialReport(context_,chartNames_,fromCircle);
        for(const auto& component:forms.at("polynomials")) {
            const auto& degree=component.at("total_degree");
            if(degree.is_number()&&degree.get<unsigned>()>1)nonplanar_=true;
        }

        const auto r=context_.rational(nonlinear_flow::rationalSource(radius));
        Substitutions ambientToNormal;
        ambientToNormal.emplace(variables[0],context_.add(context_.rational(nonlinear_flow::rationalSource(center[0])),context_.mul(r,c)));
        ambientToNormal.emplace(variables[1],context_.add(context_.rational(nonlinear_flow::rationalSource(center[1])),context_.mul(r,s)));
        for(std::size_t i=0;i<graph.size();++i) {
            errorNames_.push_back(freshName(names,"pentaCurveNormal"+std::to_string(i)));
            zeroErrors_.emplace(errorNames_.back(),context_.integer(0));
            ambientToNormal.emplace(variables[i+2],context_.add(graph[i],context_.variable(errorNames_.back())));
        }
        for(auto& entry:ambient)entry=context_.substitute(entry,ambientToNormal);
        const auto dc=context_.div(ambient[0],r),ds=context_.div(ambient[1],r);
        normalRates_.push_back(context_.mul(context_.integer(2),context_.add(context_.mul(c,dc),context_.mul(s,ds))));
        for(std::size_t i=0;i<graph.size();++i) {
            const auto dcTerm=context_.mul(context_.diff(graph[i],chartNames_[0]),dc);
            const auto dsTerm=context_.mul(context_.diff(graph[i],chartNames_[1]),ds);
            normalRates_.push_back(context_.sub(ambient[i+2],context_.add(dcTerm,dsTerm)));
        }
        for(const auto& rate:normalRates_) {
            const auto remainder=normalForm(context_.substitute(rate,zeroErrors_));
            residuals_.push_back(context_.source(remainder));
            if(!context_.isZero(remainder))invariant_=false;
        }
        if(!invariant_)return;

        std::size_t remaining=2048;
        const auto omega=context_.sub(context_.mul(c,ds),context_.mul(s,dc));
        speed_.emplace(compile(normalForm(context_.substitute(omega,zeroErrors_)),remaining));
        for(const auto& guard:sourceGuards) {
            if(guard.relation!="nonzero"&&guard.relation!="positive"&&guard.relation!="nonnegative")
                throw Error(1,"The periodic curve proof supports nonzero and strict source guards.");
            const auto mapped=context_.substitute(context_.substitute(guard.expression,ambientToNormal),zeroErrors_);
            guards_.push_back({compile(mapped,remaining),guard.relation=="nonzero"});
        }
    }

    bool invariant() const {return invariant_;}
    bool nonplanar() const {return nonplanar_;}
    const Json& residuals() const {return residuals_;}

    bool domain(const Balls& point) const {
        Ball value;
        return std::all_of(guards_.begin(),guards_.end(),[&](const auto& guard) {
            return guard.expression.evaluate(context_,point,value.value,bits_)&&
                (guard.nonzero?arb_is_nonzero(value.value):arb_is_positive(value.value));
        });
    }

    bool angular(const Balls& point,arb_t value) const {
        return speed_->evaluate(context_,point,value,bits_);
    }

    void prepareStability() {
        const auto c=context_.variable(chartNames_[0]),s=context_.variable(chartNames_[1]);
        std::size_t remaining=2048;
        for(const auto& rate:normalRates_) {
            std::vector<IntervalExpression> row;
            // At fixed angle d(c,s)/d(c*c+s*s-1)=(c,s)/2 on the circle.
            const auto radial=context_.add(context_.mul(c,context_.diff(rate,chartNames_[0])),
                                           context_.mul(s,context_.diff(rate,chartNames_[1])));
            const auto derivative=[&](const Expr& entry) {
                return compile(normalForm(context_.substitute(entry,zeroErrors_)),remaining);
            };
            row.push_back(derivative(context_.div(radial,context_.integer(2))));
            for(const auto& error:errorNames_)row.push_back(derivative(context_.diff(rate,error)));
            normalMatrix_.push_back(std::move(row));
        }
    }

    bool transverse(const Balls& point,bool backwards,arb_t value) const {
        for(std::size_t i=0;i<normalMatrix_.size();++i) {
            Ball margin,offDiagonal;
            if(!normalMatrix_[i][i].evaluate(context_,point,margin.value,bits_))return false;
            if(!backwards)arb_neg(margin.value,margin.value);
            for(std::size_t j=0;j<normalMatrix_.size();++j) {
                if(i==j)continue;
                if(!normalMatrix_[i][j].evaluate(context_,point,offDiagonal.value,bits_))return false;
                arb_abs(offDiagonal.value,offDiagonal.value);
                arb_sub(margin.value,margin.value,offDiagonal.value,bits_);
            }
            if(i==0)arb_set(value,margin.value);
            else arb_min(value,value,margin.value,bits_);
        }
        return arb_is_finite(value)!=0;
    }

private:
    Expr normalForm(const Expr& expression) {
        auto result=executePolynomials(context_,{{"variables",chartNames_},
            {"entries",Json::array({context_.source(expression)})},
            {"rhs",Json::array({context_.source(circle_)})}},"polynomial_divide").value();
        return context_.parse(result.at("entries").at(0).get_ref<const std::string&>());
    }

    IntervalExpression compile(const Expr& expression,std::size_t& remaining) const {
        return IntervalExpression(expressionGraph(context_,expression),chartNames_,bits_,remaining);
    }

    ScalarContext& context_;
    slong bits_;
    std::vector<std::string> chartNames_,errorNames_;
    Substitutions zeroErrors_;
    Expr circle_;
    std::vector<Expr> normalRates_;
    std::vector<Guard> guards_;
    std::optional<IntervalExpression> speed_;
    std::vector<std::vector<IntervalExpression>> normalMatrix_;
    Json residuals_=Json::array();
    bool invariant_=true,nonplanar_=false;
};

Balls chart(arb_srcptr t,std::size_t quadrant,slong bits) {
    Ball square,denominator,cosine,sine;
    arb_sqr(square.value,t,bits);
    arb_add_ui(denominator.value,square.value,1,bits);
    arb_neg(cosine.value,square.value);
    arb_add_ui(cosine.value,cosine.value,1,bits);
    arb_div(cosine.value,cosine.value,denominator.value,bits);
    arb_mul_2exp_si(sine.value,t,1);
    arb_div(sine.value,sine.value,denominator.value,bits);
    Balls result(2);
    arb_set(result[0].value,quadrant%2?sine.value:cosine.value);
    arb_set(result[1].value,quadrant%2?cosine.value:sine.value);
    if(quadrant==1||quadrant==2)arb_neg(result[0].value,result[0].value);
    if(quadrant>=2)arb_neg(result[1].value,result[1].value);
    return result;
}

// Use angular width computed from the exact chart endpoints, rather than
// an interval approximation to d(theta)/dt of the chart.
void addPeriodPanel(arb_t total,const ExactInterval& panel,const arb_t speed,slong bits) {
    Ball lo,hi,width;
    arb_set_fmpq(lo.value,panel.lower.value,bits);
    arb_set_fmpq(hi.value,panel.upper.value,bits);
    arb_atan(lo.value,lo.value,bits);
    arb_atan(hi.value,hi.value,bits);
    arb_sub(width.value,hi.value,lo.value,bits);
    arb_mul_2exp_si(width.value,width.value,1);
    arb_div(width.value,width.value,speed,bits);
    arb_add(total,total,width.value,bits);
}

struct Cover {
    std::string_view status="not_checked";
    std::size_t visited=0,accepted=0;
    Ball period;
    periodic_orbit::EnclosedRange margin;

    Json report() const {return {{"status",status},{"visited",visited},{"accepted",accepted}};}
};

void cover(ScalarContext& context,const CurveProof& proof,int direction,bool stability,bool backwards,
           std::size_t& cells,std::size_t depthLimit,slong bits,Cover& result) {
    struct Panel {std::size_t quadrant,depth; Box bound;};
    std::vector<Panel> pending;
    for(std::size_t q=4;q-- >0;) {
        Box bound(1);
        fmpq_one(bound[0].upper.value);
        pending.push_back({q,0,std::move(bound)});
    }
    result.status="certified";
    while(!pending.empty()) {
        if(cells==0) {result.status="cell_budget";return;}
        --cells;
        ++result.visited;
        context.tick();
        auto panel=std::move(pending.back());
        pending.pop_back();
        const Enclosure input(panel.bound,bits);
        const auto points=chart(input.box[0].value,panel.quadrant,bits);
        Ball bound;
        const bool domain=stability||proof.domain(points);
        const bool evaluated=domain&&(stability?proof.transverse(points,backwards,bound.value):proof.angular(points,bound.value));
        if(evaluated&&!stability&&direction<0)arb_neg(bound.value,bound.value);
        if(evaluated&&arb_is_positive(bound.value)&&(stability||panel.depth>=std::min<std::size_t>(3,depthLimit))) {
            result.margin.include(bound.value,bits);
            if(!stability)addPeriodPanel(result.period.value,panel.bound[0],bound.value,bits);
            ++result.accepted;
            continue;
        }
        if(panel.depth>=depthLimit) {
            result.status=!domain?"source_guard_unresolved":stability?"transverse_unresolved":"angular_sign_unresolved";
            return;
        }
        // A nonpositive point proves this panel cannot pass the requested
        // uniform sign bound. An uncertain point triggers further subdivision.
        const auto middlePoint=chart(input.center[0].value,panel.quadrant,bits);
        const bool evaluatedCenter=stability?proof.transverse(middlePoint,backwards,bound.value):proof.angular(middlePoint,bound.value);
        if(evaluatedCenter&&!stability&&direction<0)arb_neg(bound.value,bound.value);
        if(evaluatedCenter&&arb_is_nonpositive(bound.value)) {
            result.status=stability?"transverse_unresolved":"angular_sign_unresolved";
            return;
        }
        Rational middle;
        midpoint(middle,panel.bound[0]);
        auto left=panel.bound,right=std::move(panel.bound);
        fmpq_set(left[0].upper.value,middle.value);
        fmpq_set(right[0].lower.value,middle.value);
        pending.push_back({panel.quadrant,panel.depth+1,std::move(right)});
        pending.push_back({panel.quadrant,panel.depth+1,std::move(left)});
    }
}

void boundPeriod(Json& result,const Ball& period,slong bits) {
    Endpoint lower,upper;
    arb_get_lbound_arf(lower.value,period.value,bits);
    arb_get_ubound_arf(upper.value,period.value,bits);
    result["period_bounds"]=Json::array({dyadic(lower),dyadic(upper)});
    const auto a=arf_get_d(lower.value,ARF_RND_FLOOR),b=arf_get_d(upper.value,ARF_RND_CEIL);
    if(a>0&&std::isfinite(a)&&std::isfinite(b)) {
        result["period_lower"]=a;
        result["period_upper"]=b;
        result["has_binary64_period"]=1;
    }
}

Json certify(ScalarContext& context,const Json& request) {
    const auto variables=request.at("variables").get<std::vector<std::string>>();
    const auto& entries=request.at("entries");
    const auto& graph=request.at("graph");
    const auto timeDirection=request.value("time_direction",std::string("forward"));
    const auto bits=request.value("bits",std::size_t{128});
    const auto depth=request.value("max_depth",std::size_t{18});
    const auto maxCells=request.value("max_cells",std::size_t{8192});
    const auto checkStability=request.value("prove_stability",std::size_t{1});
    if(context.complex()||context.approximate()||variables.size()<3||variables.size()>6||
       std::set<std::string>(variables.begin(),variables.end()).size()!=variables.size()||
       !entries.is_array()||entries.size()!=variables.size()||!graph.is_array()||graph.size()+2!=variables.size()||
       bits<32||bits>1024||depth>26||maxCells<1||maxCells>32768||checkStability>1||
       (timeDirection!="forward"&&timeDirection!="backward"))
        throw Error(1,"Use 3 to 6 distinct exact real coordinates, matching field and graph columns, and bounded options.");

    ScalarContext geometry(false,[&](std::size_t work){context.tick(work);});
    Rational radius;
    readRational(geometry,request.value("radius",Json("1")),radius.value);
    if(fmpq_sgn(radius.value)<=0)throw Error(1,"The projected circle radius must be strictly positive.");
    std::vector<Rational> center(2);
    if(const auto it=request.find("center");it!=request.end()) {
        if(!it->is_array()||it->size()!=2)throw Error(1,"The circle center needs two exact rational constants.");
        for(std::size_t i=0;i<2;++i)readRational(geometry,it->at(i),center[i].value);
    }
    if(geometry.approximate()||!geometry.conditions().empty())
        throw Error(1,"Circle geometry requires unguarded exact rational constants.");

    const auto precision=static_cast<slong>(bits);
    const auto backwards=timeDirection=="backward";
    CurveProof proof(context,request,variables,radius,center,precision);
    Cover orbit,transverse;
    auto cells=maxCells;
    int direction=0;
    if(proof.invariant()) {
        Balls seed(2);
        arb_one(seed[0].value);
        Ball speed;
        if(!proof.domain(seed))orbit.status="source_guard_unresolved";
        else if(proof.angular(seed,speed.value)) {
            direction=arb_is_positive(speed.value)?1:arb_is_negative(speed.value)?-1:0;
            if(direction)cover(context,proof,direction,false,false,cells,depth,precision,orbit);
            else orbit.status="angular_sign_unresolved";
        } else orbit.status="angular_sign_unresolved";
    }
    const bool exists=orbit.status=="certified";
    if(exists&&checkStability&&cells>0) {
        try {
            proof.prepareStability();
            cover(context,proof,direction,true,backwards,cells,depth,precision,transverse);
        } catch(const Error& error) {
            if(error.status!=7)throw;
            transverse.status="resource_limit";
        }
    }
    const bool stable=transverse.status=="certified";
    const auto outcome=!proof.invariant()?"invariance_disproved":exists?"periodic_curve_certified":orbit.status;
    auto result=base("rigorous_embedded_periodic_curve",exists?"complete_for_declared_scope":"partial");
    result["execution"]=exists||!proof.invariant()?"completed":"partial";
    result["verification"]=exists?"interval_certified":!proof.invariant()?"algebraic_certificate_verified":"unchecked";
    result["evidence"]=result.at("verification");
    result["outcome"]=outcome;
    result["orbit_exists"]=exists?1:0;
    result["invariance_verified"]=proof.invariant()?1:0;
    result["nonplanar_proved"]=proof.nonplanar()?1:0;
    result["ambient_dimension"]=variables.size();
    result["transverse_certified"]=stable?1:0;
    result["direction"]=exists?(direction>0?"ccw":"cw"):"unproved";
    result["time_direction"]=timeDirection;
    result["stability"]=stable?(backwards?"hyperbolic_repeller":"hyperbolic_attractor"):"unproved";
    result["visited_cells"]=maxCells-cells;
    result["working_precision_bits"]=bits;
    result["method"]="Exact normal residuals modulo the circle and Arb reciprocal-speed integration";
    result["has_binary64_period"]=0;
    result["period_lower"]=0.;
    result["period_upper"]=0.;
    result["normal_residuals"]=proof.residuals();
    auto report=Json{{"orbit_cover",orbit.report()},{"transverse_cover",transverse.report()}};
    if(stable)report["transverse_log_norm_margin"]=transverse.margin.endpoints();
    result["proof"]=report;
    result["proof_report"]=report.dump();
    if(exists)boundPeriod(result,orbit.period,precision);
    result["text"]=!proof.invariant()?"An exact nonzero normal residual disproves invariance of the supplied curve.":
        exists?(stable?(backwards?"Certified an embedded hyperbolic repelling cycle.":"Certified an embedded hyperbolic attracting cycle."):
            "Certified an embedded periodic orbit and its period bounds."):
        "Exact tangency holds, but the interval cover did not certify the periodic orbit.";
    result["latex"]="\\text{"+result.at("text").get<std::string>()+'}';
    return result;
}

} // namespace periodic_curve
