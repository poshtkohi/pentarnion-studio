namespace dae_analytic_lift {
using PolynomialList=std::vector<Polynomial>;
using Functions=std::vector<RationalFunction>;
using differential_elimination::checkJetBudget;

struct Chart {
    std::vector<Rational> initial;
    Functions rates,embedding;
    PolynomialList constraints;
    Polynomial excluded;
    std::size_t freeCoordinates{};
    std::string_view method;
};

Rational constant(Ring& ring,const Json& entry) {
    const auto polynomial=ring.polynomial(entry);
    if(!constantPolynomial(polynomial))throw Error(1,"An analytic DAE initial value must be an exact rational constant.");
    return constantCoefficient(polynomial);
}

std::vector<Rational> point(Ring& ring,const Json& entries,std::size_t count) {
    if(!entries.is_array()||entries.size()!=count)
        throw Error(1,"The analytic DAE anchor must give exactly one value per declared coordinate.");
    std::vector<Rational> values;
    for(const auto& entry:entries)values.push_back(constant(ring,entry));
    return values;
}

RationalFunction asFunction(Ring& ring,ParameterField& field,const Polynomial& polynomial) {
    return field.fromFraction({polynomial,ring.constant(1)});
}

RationalFunction quotient(Ring& ring,ParameterField& field,const Polynomial& numerator,const Polynomial& denominator) {
    checkJetBudget(numerator);
    checkJetBudget(denominator);
    return field.fromFraction(canonicalRationalFunction(ring,{numerator,denominator}));
}

RationalFunction derive(ParameterField& field,const RationalFunction& value,const Functions& rates) {
    RationalFunction sum;
    for(std::size_t i=0;i<rates.size();++i) {
        const auto derivative=metric_geometry::derivative(field,value,i);
        sum=field.add(sum,field.multiply(derivative,rates[i]));
    }
    const auto parts=field.toFraction(sum);
    checkJetBudget(parts.numerator);
    checkJetBudget(parts.denominator);
    return sum;
}

RationalFunction substitute(ParameterField& field,const Polynomial& polynomial,
                            const Functions& mapped) {
    RationalFunction sum;
    for(const auto& [powers,coefficient]:polynomial) {
        RationalFunction term{coefficient,{}};
        for(std::size_t i=0;i<mapped.size();++i)
            if(powers[i])term=field.multiply(term,differential_elimination::power(field,mapped[i],powers[i]));
        sum=field.add(sum,term);
    }
    const auto parts=field.toFraction(sum);
    checkJetBudget(parts.numerator);
    checkJetBudget(parts.denominator);
    return sum;
}

Rational valueAt(Ring& ring,ParameterField& field,const RationalFunction& value,
                 const std::vector<Rational>& anchor) {
    const auto parts=field.toFraction(value);
    const auto denominator=exactAt(ring,parts.denominator,anchor);
    if(denominator==0)throw Error(4,"A constructed analytic expression has an unexpected pole at the anchor.");
    return exactAt(ring,parts.numerator,anchor)/denominator;
}

Json outcome(std::string_view state,std::string_view reason) {
    auto report=status(state=="verified"?"algebraic_certificate_verified":"unresolved","local_analytic_lifting_through_verified_charts");
    report["outcome"]=state;
    if(!reason.empty())report["diagnostic"]=reason;
    return report;
}

std::optional<Json> residualProof(Ring& chart,const PolynomialList& constraints,const Polynomial& excluded,
                                  const PolynomialList& numerators) {
    std::vector<std::string> names=chart.ids;
    const auto check=[&](std::size_t offset) -> std::optional<Json> {
        differential_elimination::BranchIdeal ideal(chart.context,names,offset,constraints,excluded);
        auto certificates=Json::array();
        for(const auto& numerator:numerators) {
            auto lifted=differential_elimination::liftPolynomial(ideal.ring,numerator,offset,chart.ids.size());
            const auto division=ideal.ring.divide(lifted,ideal.basis.generators);
            if(!division.remainder.empty())return {};
            auto membership=PolynomialList(ideal.generators.size(),ideal.ring.zero());
            for(std::size_t i=0;i<division.quotients.size();++i)
                for(std::size_t j=0;j<membership.size();++j)
                    ideal.ring.addScaled(membership[j],ideal.ring.multiply(division.quotients[i],
                                                                         ideal.basis.certificates[i][j]),{},1);
            verifyCombination(ideal.ring,lifted,division.remainder,ideal.generators,membership);
            certificates.push_back({{"numerator",ideal.ring.source(lifted)},
                                    {"membership",ideal.ring.sources(membership)}});
        }
        return Json{{"coordinates",names},{"generators",ideal.ring.sources(ideal.generators)},
                    {"residual_certificates",std::move(certificates)},{"localized",offset!=0}};
    };
    auto direct=check(0);
    if(direct||constantPolynomial(excluded)||names.size()==maxVariables)return direct;
    names.insert(names.begin(),dae_decomposition::uniqueCoordinate(names,"penta_analytic_dae_inverse"));
    return check(1);
}

std::vector<std::size_t> highestRateOrders(Ring& source,const differential_jet_ring::Layout& layout,
                                          const PolynomialList& residuals) {
    const differential_jet_ring::JetDerivation jet(layout,source);
    std::vector<std::size_t> orders(layout.states,1);
    for(std::size_t state=0;state<layout.states;++state)
        for(const auto& equation:residuals)
            orders[state]=std::max(orders[state],jet.order(equation,state));
    return orders;
}

ExactRows rateJacobianAt(Ring& source,const differential_jet_ring::Layout& layout,
                         const PolynomialList& residuals,const std::vector<std::size_t>& orders,
                         const std::vector<Rational>& anchor) {
    const differential_jet_ring::JetDerivation jet(layout,source);
    ExactRows jacobian;
    for(const auto& eq:residuals) {
        auto& row=jacobian.emplace_back();
        for(std::size_t state=0;state<layout.states;++state)
            row.push_back(exactAt(source,source.derivative(eq,jet.at(state,orders[state])),anchor));
    }
    return jacobian;
}

std::size_t anchorRank(Ring& source,const differential_jet_ring::Layout& layout,
                       const PolynomialList& residuals,const std::vector<Rational>& anchor) {
    const auto orders=highestRateOrders(source,layout,residuals);
    return exactKernel(source,rateJacobianAt(source,layout,residuals,orders,anchor),layout.states).rank;
}

Json certify(Ring& source,Ring& chart,const differential_jet_ring::Layout& layout,
             const PolynomialList& residuals,Chart plan,const std::vector<Rational>& required) {
    ParameterField field{chart};
    const bool clocked=!layout.time.empty();
    const auto dependent=plan.constraints.size();
    for(const auto& eq:plan.constraints)
        if(exactAt(chart,eq,plan.initial)!=0)
            return outcome("anchor_outside_chart","The anchor does not satisfy the chart equations exactly.");
    auto jacobianValue=Rational(1);
    auto determinant=chart.constant(1);
    if(dependent) {
        dae_decomposition::Matrix jacobian;
        Functions imposed;
        auto freelyMoving=plan.rates;
        freelyMoving.resize(chart.ids.size());
        if(clocked)freelyMoving.back()={1,{}};
        for(const auto& eq:plan.constraints) {
            auto& row=jacobian.emplace_back();
            for(std::size_t j=0;j<dependent;++j)
                row.push_back(chart.derivative(eq,plan.freeCoordinates+j));
            imposed.push_back(field.negate(derive(field,asFunction(chart,field,eq),freelyMoving)));
        }
        determinant=dae_decomposition::determinant(chart,jacobian);
        jacobianValue=exactAt(chart,determinant,plan.initial);
        if(jacobianValue==0)
            return outcome("chart_jacobian_singular","The dependent-coordinate Jacobian is singular at the proposed anchor.");
        differential_elimination::retainNonzero(chart,plan.excluded,determinant);
        for(std::size_t column=0;column<dependent;++column) {
            RationalFunction rate;
            for(std::size_t row=0;row<dependent;++row) {
                const auto sign=(row+column)%2?-1:1;
                dae_decomposition::Matrix minor;
                for(std::size_t i=0;i<dependent;++i) {
                    if(i==row)continue;
                    auto& reduced=minor.emplace_back();
                    for(std::size_t j=0;j<dependent;++j)
                        if(j!=column)reduced.push_back(jacobian[i][j]);
                }
                auto cofactor=dae_decomposition::determinant(chart,minor);
                if(sign<0)for(auto& term:cofactor)term.second=-term.second;
                rate=field.add(rate,field.multiply(asFunction(chart,field,cofactor),imposed[row]));
            }
            plan.rates.push_back(field.multiply(rate,quotient(chart,field,chart.constant(1),determinant)));
        }
    }
    if(clocked)plan.rates.push_back({1,{}});
    for(const auto& eq:plan.constraints)
        if(derive(field,asFunction(chart,field,eq),plan.rates)!=RationalFunction{})
            throw Error(4,"The analytic chart rates failed exact tangency verification.");
    Functions jets;
    for(auto entry:plan.embedding) {
        jets.push_back(entry);
        for(std::size_t order=1;order<layout.columns;++order) {
            entry=derive(field,entry,plan.rates);
            jets.push_back(entry);
        }
    }
    const auto jetCount=jets.size();
    if(clocked) {
        Monomial power{};
        power[chart.ids.size()-1]=1;
        auto clock=chart.zero();
        chart.addTerm(clock,power,1);
        jets.push_back(asFunction(chart,field,clock));
    }
    for(const auto* group:{&plan.rates,&jets})
        for(const auto& expression:*group)
            differential_elimination::retainNonzero(chart,plan.excluded,field.toFraction(expression).denominator);
    if(exactAt(chart,plan.excluded,plan.initial)==0)
        return outcome("chart_pole_at_anchor","A chart denominator or source nonzero condition vanishes at the anchor.");
    std::vector<Rational> anchor;
    for(const auto& jet:jets)anchor.push_back(valueAt(chart,field,jet,plan.initial));
    if(!required.empty()&&!std::equal(required.begin(),required.end(),anchor.begin())) {
        auto result=outcome("initial_jet_mismatch","The analytically generated jet differs from the requested initial jet.");
        auto generated=Json::array(),initial=Json::array();
        for(std::size_t i=0;i<required.size();++i)generated.push_back(anchor[i].str());
        for(const auto& value:plan.initial)initial.push_back(value.str());
        result["chart_certificate"]={{"chart_equations",chart.sources(plan.constraints)},
            {"chart_rates",Json::array()},{"chart_variables",chart.ids},{"anchor",std::move(initial)},
            {"determinant_at_anchor",jacobianValue.str()},{"generated_initial_jet",std::move(generated)}};
        for(const auto& rate:plan.rates)result["chart_certificate"]["chart_rates"].push_back(field.source(rate));
        return result;
    }
    PolynomialList numerators;
    for(const auto& residual:residuals)
        numerators.push_back(field.toFraction(substitute(field,residual,jets)).numerator);
    auto proof=residualProof(chart,plan.constraints,plan.excluded,numerators);
    if(!proof)
        return outcome("residual_membership_unresolved","Exact local polynomial membership did not verify every pulled-back DAE equation.");
    auto report=outcome("verified",{});
    report["rows"]=layout.states;
    report["columns"]=layout.columns;
    report["entries"]=Json::array();
    report["initial_jet"]=Json::array();
    for(std::size_t i=0;i<jetCount;++i) {
        report["entries"].push_back(field.source(jets[i]));
        report["initial_jet"].push_back(chart.source(chart.constant(anchor[i])));
    }
    report["variables"]=chart.ids;
    report["chart_rates"]=Json::array();
    for(const auto& rate:plan.rates)report["chart_rates"].push_back(field.source(rate));
    const auto rank=anchorRank(source,layout,residuals,anchor);
    report["source_jet_rank"]=rank;
    report["source_jet_singular"]=rank<layout.states?1:0;
    report["unique_in_chart"]=1;
    report["jet_order"]=layout.columns-1;
    report["independent_coordinates"]=plan.freeCoordinates;
    report["algebraic_coordinates"]=dependent;
    report["chart_method"]=plan.method;
    report["chart_determinant"]=chart.source(determinant);
    report["determinant_at_anchor"]=chart.source(chart.constant(jacobianValue));
    report["conditions"]=Json::array();
    if(!constantPolynomial(plan.excluded))
        report["conditions"].push_back({{"relation","nonzero"},{"expression",chart.source(plan.excluded)}});
    report["chart_certificate"]=std::move(*proof);
    report["chart_certificate"]["type"]="exact_tangency_and_membership_analytic_implicit_function";
    report["chart_certificate"]["chart_equations"]=chart.sources(plan.constraints);
    report["chart_certificate"]["guard"]=chart.source(plan.excluded);
    report["chart_certificate"]["anchor"]=Json::array();
    for(const auto& x:plan.initial)report["chart_certificate"]["anchor"].push_back(chart.source(chart.constant(x)));
    return report;
}

std::optional<Ring::Fraction> linearGraph(Ring& source,Ring& chart,const Polynomial& equation,
                                          std::size_t solved) {
    auto constantPart=chart.zero(),coefficient=chart.zero();
    for(const auto& [powers,value]:equation) {
        if(powers[solved]>1)return {};
        Monomial exponent{};
        exponent[0]=powers[1-solved];
        if(powers[solved])chart.addTerm(coefficient,exponent,value);
        else chart.addTerm(constantPart,exponent,-value);
    }
    if(coefficient.empty())return {};
    source.context.tick();
    return Ring::Fraction{std::move(constantPart),std::move(coefficient)};
}

Json automatic(Ring& source,const differential_jet_ring::Layout& layout,const PolynomialList& residuals,
               const std::vector<Rational>& anchor) {
    if(layout.states!=1||layout.columns!=2||!layout.time.empty()||anchor.size()!=2)
        throw Error(1,"Automatic analytic lifting requires one autonomous first-order state and an exact initial jet.");
    for(const auto& residual:residuals)
        if(exactAt(source,residual,anchor)!=0)
            return outcome("initial_jet_mismatch","The requested initial jet fails a source residual exactly.");
    auto candidates=residuals;
#ifdef PENTA_HAVE_FLINT
    for(const auto& equation:residuals) {
        if(constantPolynomial(equation)||std::ranges::any_of(equation,[](const auto& term) {
               return degree(term.first)>16;
           }))continue;
        requireBoundedFactorInput(source,equation,2,16);
        auto recomposed=source.constant(equation.rbegin()->second);
        const auto first=candidates.size();
        for(const auto& factor:factorWithFlint(source,equation,false,16)) {
            recomposed=source.multiply(recomposed,source.power(factor.value,factor.multiplicity));
            if(exactAt(source,factor.value,anchor)==0&&std::find(candidates.begin(),candidates.end(),factor.value)==candidates.end())
                candidates.push_back(factor.value);
        }
        if(recomposed!=equation)throw Error(4,"The analytic branch factorization did not reconstruct its source polynomial.");
        if(candidates.size()-first>16||candidates.size()>32)
            throw Error(7,"The analytic scalar branch search exceeds its factor budget.");
    }
#endif
    for(const auto solved:{std::size_t(1),std::size_t(0)}) {
        const auto free=1-solved;
        Ring chart(source.context,{{"variables",{layout.jets[free]}}});
        ParameterField field{chart};
        const std::vector<Rational> initial{anchor[free]};
        Monomial exponent{};
        exponent[0]=1;
        auto coordinate=chart.zero();
        chart.addTerm(coordinate,exponent,1);
        const auto independent=asFunction(chart,field,coordinate);
        for(const auto& equation:candidates) {
            auto graph=linearGraph(source,chart,equation,solved);
            if(!graph||exactAt(chart,graph->denominator,initial)==0)continue;
            const auto shape=quotient(chart,field,graph->numerator,graph->denominator);
            if(valueAt(chart,field,shape,initial)!=anchor[solved])continue;
            Chart plan{initial,{shape},{independent},{},graph->denominator,1,"automatic_velocity_graph"};
            if(solved==0) {
                const auto slope=field.toFraction(metric_geometry::derivative(field,shape,0));
                if(slope.numerator.empty())continue;
                plan.embedding={shape};
                plan.rates={quotient(chart,field,chart.multiply(coordinate,slope.denominator),slope.numerator)};
                plan.method="automatic_state_graph_with_removable_pivot";
            }
            auto candidate=certify(source,chart,layout,residuals,std::move(plan),anchor);
            if(candidate.at("outcome")=="verified")return candidate;
        }
    }
    if(anchor[1]==0) {
        // The autonomous constant state itself is a witness when the source jet vanishes.
        Ring chart(source.context,{{"variables",{layout.jets.front()}}});
        Chart plan{{anchor[0]},{RationalFunction{}},{RationalFunction{anchor[0],{}}},{},
                   chart.constant(1),1,"automatic_stationary_lift"};
        return certify(source,chart,layout,residuals,std::move(plan),anchor);
    }
    return outcome("no_supported_chart_found","No candidate graph verified a local analytic lift of the requested jet.");
}

#include "symbolic_dae_contact_chart.inc"
#include "symbolic_dae_implicit_rate_chart.inc"
#include "symbolic_dae_singular_rate_chart.inc"
#ifdef PENTA_HAVE_FLINT
#include "symbolic_dae_implicit_state_contact.inc"
#endif

Json compute(ScalarContext& context,const Json& request) {
    const differential_jet_ring::Layout layout(request,true);
    if(!layout.parameters.empty())
        throw Error(1,"Analytic DAE source parameters must be specialized exactly before certification.");
    auto coordinates=layout.jets;
    if(!layout.time.empty())coordinates.push_back(layout.time);
    Ring source(context,{{"variables",coordinates}});
    if(context.complex()||context.approximate()||!context.conditions().empty())
        throw Error(1,"Analytic DAE source residuals require unconditional rational polynomials.");
    const auto residuals=source.polynomials(request.at("entries"),12);
    if(residuals.empty())throw Error(1,"Supply one or more source residuals.");
    for(const auto& residual:residuals)checkJetBudget(residual);
    auto required=request.contains("initial_jet")?point(source,request.at("initial_jet"),layout.jets.size()):
                                                std::vector<Rational>{};
    if(!request.contains("chart")) {
        const auto anchorTime=request.contains("time_initial")&&!layout.time.empty()?
            constant(source,request.at("time_initial")):Rational(0);
#ifdef PENTA_HAVE_FLINT
        if(auto contact=discoverImplicitStateContact(source,layout,residuals,required,anchorTime))
            return std::move(*contact);
#endif
        if(layout.columns>2&&required.size()==layout.jets.size()) {
            auto initial=required;
            if(!layout.time.empty())initial.push_back(anchorTime);
            for(const auto& equation:residuals)
                if(exactAt(source,equation,initial)!=0)
                    return outcome("initial_jet_mismatch","The requested initial jet fails a source residual exactly.");
            if(anchorRank(source,layout,residuals,initial)<layout.states)
                if(auto branches=discoverSingularRateChart(source,layout,residuals,required,anchorTime,false))
                    return std::move(*branches);
        }
        auto result=layout.states==1&&layout.columns==2&&layout.time.empty()?
            automatic(source,layout,residuals,required):
            discoverContactChart(source,layout,residuals,required,anchorTime);
        if(result.at("outcome")=="no_supported_chart_found") {
            if(auto implicit=discoverImplicitRateChart(source,layout,residuals,required,anchorTime))
                result=std::move(*implicit);
            else if(auto regularized=discoverSingularRateChart(source,layout,residuals,required,anchorTime,true))
                return std::move(*regularized);
            else result["diagnostic"]="The bounded rational, implicit and regularized contact searches did not verify a local analytic lift.";
        }
        if(result.at("outcome")=="verified"&&result.at("source_jet_singular")==1)
            if(auto branches=discoverSingularRateChart(source,layout,residuals,required,anchorTime,false)) {
                result["regularized_branch_count"]=branches->at("regularized_branch_count");
                result["chart_certificate"]["singular_rate_regularization"]=
                    std::move(branches->at("chart_certificate").at("singular_rate_regularization"));
            }
        return result;
    }
    auto chartNames=request.at("chart").get<std::vector<std::string>>();
    const bool clocked=!layout.time.empty();
    if(clocked)chartNames.push_back(layout.time);
    const auto independent=request.at("rates").size();
    Ring chart(context,{{"variables",chartNames}});
    const auto chartCount=chartNames.size()-clocked;
    auto constraints=request.contains("constraints")?chart.polynomials(request.at("constraints"),4):PolynomialList{};
    if(independent==0||independent+constraints.size()!=chartCount||request.at("embedding").size()!=layout.states)
        throw Error(1,"Supply one rate per independent chart coordinate, one equation per dependent coordinate and one embedding per DAE state.");
    auto anchor=point(chart,request.at("initial"),chartCount);
    if(clocked)anchor.push_back(request.contains("time_initial")?constant(chart,request.at("time_initial")):Rational(0));
    ParameterField field{chart};
    Chart plan{std::move(anchor),{},{},std::move(constraints),chart.constant(1),independent,"supplied_analytic_chart"};
    const auto load=[&](const Json& expressions,Functions& values) {
        if(!expressions.is_array())throw Error(1,"Expected an exact rational chart expression column.");
        for(const auto& expression:expressions) {
            const auto parts=chart.fraction(chart.graph(expression));
            differential_elimination::retainNonzero(chart,plan.excluded,parts.denominator);
            values.push_back(quotient(chart,field,parts.numerator,parts.denominator));
        }
    };
    load(request.at("rates"),plan.rates);
    load(request.at("embedding"),plan.embedding);
    if(request.contains("chart_conditions"))
        for(const auto& guard:request.at("chart_conditions")) {
            if(guard.at("relation")!="nonzero")
                throw Error(1,"Only nonzero source conditions are supported in analytic chart expressions.");
            const auto parts=chart.fraction(chart.graph(guard.at("expression")));
            differential_elimination::retainNonzero(chart,plan.excluded,parts.denominator);
            if(parts.numerator.empty())return outcome("chart_pole_at_anchor","An input chart condition requires zero to be nonzero.");
            differential_elimination::retainNonzero(chart,plan.excluded,parts.numerator);
        }
    return certify(source,chart,layout,residuals,std::move(plan),required);
}
} // namespace dae_analytic_lift
