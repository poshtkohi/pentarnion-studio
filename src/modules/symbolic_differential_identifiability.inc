// Included after the exact rational differential helpers.
namespace differential_identifiability {
using Matrix=metric_geometry::Matrix;
using Reduction=quadratic_field::CertifiedReduction<RationalFunction>;

Matrix transpose(const Matrix& input) {
    Matrix result(input.columns,input.rows);
    for(std::size_t row=0;row<input.rows;++row)
        for(std::size_t col=0;col<input.columns;++col)
            result(col,row)=input(row,col);
    return result;
}

struct Input {
    std::vector<std::string> states,parameters,coordinates,ringSymbols,inputJets;
    std::string clock;
    std::size_t observationCount=0,orderLimit=0,inputColumns=0;
};

void checkSourceJetSupport(const Ring::Fraction& fraction,const Input& input) {
    const auto inputStart=input.ringSymbols.size()-input.inputJets.size();
    for(std::size_t i=0;i<input.inputJets.size();++i)
        if(i%input.inputColumns!=0&&
           (differential_elimination::usesCoordinate(fraction.numerator,inputStart+i)||
            differential_elimination::usesCoordinate(fraction.denominator,inputStart+i)))
            throw Error(1,"Source dynamics, observations, combinations and guards may use the known input values but must not use higher input jets.");
}

Input readInput(ScalarContext& context,const Json& request) {
    Input result;
    result.states=request.at("variables").get<std::vector<std::string>>();
    result.parameters=request.value("parameters",std::vector<std::string>{});
    result.coordinates=result.states;
    result.coordinates.insert(result.coordinates.end(),result.parameters.begin(),result.parameters.end());
    result.clock=request.value("time",std::string{});
    result.inputJets=request.value("input_jets",std::vector<std::string>{});
    result.inputColumns=request.value("input_jet_columns",std::size_t{0});
    result.ringSymbols=result.coordinates;
    if(!result.clock.empty())result.ringSymbols.push_back(result.clock);
    result.ringSymbols.insert(result.ringSymbols.end(),result.inputJets.begin(),result.inputJets.end());
    const auto order=request.value("max_order",int(result.coordinates.size()));
    const auto& entries=request.at("entries");
    const auto combinations=request.value("combinations",Json::array());
    if(context.approximate()||context.complex()||result.states.empty()||
       result.ringSymbols.size()>maxVariables||order<0||order>8||!entries.is_array()||
       entries.size()<=result.states.size()||entries.size()>result.states.size()+4||
       !combinations.is_array()||combinations.size()>8)
        throw Error(1,"Supply exact real rational dynamics, 1..4 observations, up to eight total symbols and max_order in 0..8.");
    if(result.inputJets.empty()?result.inputColumns!=0:
       (result.inputColumns==0||result.inputColumns>maxVariables||
        result.inputJets.size()%result.inputColumns!=0))
        throw Error(1,"The input-jet matrix must have one row per known input and consecutive derivative orders starting at zero.");
    if(std::set<std::string>(result.ringSymbols.begin(),result.ringSymbols.end()).size()!=result.ringSymbols.size())
        throw Error(1,"State, parameter, clock and input-jet symbols must be distinct.");
    result.observationCount=entries.size()-result.states.size();
    result.orderLimit=static_cast<std::size_t>(order);
    return result;
}

using JetColumn=std::vector<RationalFunction>;

JetColumn gradient(ParameterField& field,const RationalFunction& value,std::size_t dimensions) {
    JetColumn result;
    result.reserve(dimensions);
    for(std::size_t i=0;i<dimensions;++i)
        result.push_back(metric_geometry::derivative(field,value,i));
    return result;
}

Matrix gradientMatrix(const std::vector<JetColumn>& gradients,std::size_t dimensions) {
    Matrix transposeJacobian(dimensions,gradients.size());
    for(std::size_t i=0;i<gradients.size();++i)
        for(std::size_t j=0;j<dimensions;++j)
            transposeJacobian(j,i)=gradients.at(i).at(j);
    return transposeJacobian;
}

Reduction checkedRank(ParameterField& field,const Matrix& jacobianTranspose) {
    auto reduction=quadratic_field::exactReduce(field,jacobianTranspose);
    quadratic_field::checkReduction(field,jacobianTranspose,reduction);
    return reduction;
}

struct Jets {
    JetColumn formulas;
    std::vector<JetColumn> gradients;
    std::vector<std::size_t> ranks;
    std::size_t order=0;
    std::string closureReason="order_limit";
};

using KnownRates=std::vector<std::pair<std::size_t,RationalFunction>>;

KnownRates knownRates(ParameterField& field,const Input& input) {
    KnownRates rates;
    if(!input.clock.empty())rates.emplace_back(input.coordinates.size(),RationalFunction{1,{}});
    const auto inputStart=input.ringSymbols.size()-input.inputJets.size();
    for(std::size_t i=0;i<input.inputJets.size();++i) {
        if(i%input.inputColumns==input.inputColumns-1)continue;
        Monomial powers{};
        powers[inputStart+i+1]=1;
        auto variable=field.ring.zero();
        field.ring.addTerm(variable,powers,1);
        rates.emplace_back(inputStart+i,field.fromFraction({std::move(variable),field.ring.constant(1)}));
    }
    return rates;
}

JetColumn nextOrder(ParameterField& field,const Jets& jets,const JetColumn& dynamics,const KnownRates& rates,
                    std::size_t outputCount) {
    JetColumn result(outputCount);
    for(std::size_t output=0;output<outputCount;++output) {
        const auto previous=jets.formulas.size()-outputCount+output;
        const auto& gradient=jets.gradients.at(previous);
        for(std::size_t state=0;state<dynamics.size();++state)
            result[output]=field.add(result[output],field.multiply(gradient[state],dynamics[state]));
        for(const auto& [coordinate,rate]:rates) {
            const auto derivative=metric_geometry::derivative(field,jets.formulas.at(previous),coordinate);
            result[output]=field.add(result[output],field.multiply(derivative,rate));
        }
    }
    return result;
}

void appendOrder(ParameterField& field,Jets& jets,JetColumn formulas,std::size_t dimensions) {
    for(auto& value:formulas) {
        const auto fraction=field.toFraction(value);
        differential_elimination::checkJetBudget(fraction.numerator);
        differential_elimination::checkJetBudget(fraction.denominator);
        jets.gradients.push_back(gradient(field,value,dimensions));
        jets.formulas.push_back(std::move(value));
    }
}

Reduction prolong(ParameterField& field,Jets& jets,const Input& input,const JetColumn& dynamics) {
    const auto dimensions=input.coordinates.size();
    const auto rates=knownRates(field,input);
    for(;;++jets.order) {
        const auto transposed=gradientMatrix(jets.gradients,dimensions);
        auto reduced=checkedRank(field,transposed);
        const auto rank=reduced.pivots.size();
        jets.ranks.push_back(rank);
        if(rank==dimensions)jets.closureReason="full_rank";
        else if(jets.order&&rank==jets.ranks[jets.order-1]) {
            // The trailing columns are the differentials of all next-order
            // output jets. Rank stability plus independent reconstruction
            // verifies closure of the preceding span under the total derivation.
            // Relative differentiation holds all clock and input jets fixed.
            // The derivation extends formally to higher known jets, so these
            // identities carry over to every subsequent output order.
            if(std::any_of(reduced.pivots.begin(),reduced.pivots.end(),
                [&](std::size_t pivot){return pivot>=jets.gradients.size()-input.observationCount;}))
                throw Error(4,"A new jet pivot contradicts the reported closure order.");
            jets.closureReason="lie_closed";
        }
        if(jets.closureReason!="order_limit"||jets.order==input.orderLimit)return reduced;
        if(input.inputColumns&&jets.order+1>=input.inputColumns) {
            jets.closureReason="input_jet_limit";
            return reduced;
        }
        appendOrder(field,jets,nextOrder(field,jets,dynamics,rates,input.observationCount),dimensions);
    }
}

Matrix verifySpan(ParameterField& field,const Matrix& transposed,const Reduction& reduction) {
    const auto rank=reduction.pivots.size();
    Matrix generators(transposed.rows,rank);
    Matrix coordinates(rank,transposed.columns);
    for(std::size_t r=0;r<rank;++r) {
        for(std::size_t col=0;col<transposed.columns;++col)
            coordinates(r,col)=reduction.rref(r,col);
        for(std::size_t j=0;j<transposed.rows;++j)
            generators(j,r)=transposed(j,reduction.pivots[r]);
    }
    if(quadratic_field::exactProduct(field,generators,coordinates)!=transposed)
        throw Error(4,"Exact reconstruction of the output jet differentials failed.");
    return coordinates;
}

Matrix verifyFibre(ParameterField& field,const Matrix& transposed,const Reduction& reduction) {
    const auto rank=reduction.pivots.size();
    Matrix directions(transposed.rows,transposed.rows-rank);
    for(std::size_t col=0;col<directions.columns;++col)
        for(std::size_t row=0;row<directions.rows;++row)
            directions(row,col)=reduction.transform(rank+col,row);
    if(quadratic_field::exactProduct(field,transpose(transposed),directions)!=Matrix(transposed.columns,directions.columns))
        throw Error(4,"A reported ambiguity direction did not annihilate the jet differentials.");
    return directions;
}

RationalFunction fibreDerivative(ParameterField& field,const Matrix& directions,const JetColumn& gradient) {
    for(std::size_t col=0;col<directions.columns;++col) {
        RationalFunction residual;
        for(std::size_t row=0;row<directions.rows;++row)
            residual=field.add(residual,field.multiply(directions(row,col),gradient[row]));
        if(residual!=RationalFunction{})return residual;
    }
    return {};
}

class Certificate {
public:
    explicit Certificate(ParameterField& field) : field_(field) {}

    std::string source(const RationalFunction& value) {
        auto text=field_.source(value);
        spend(text);
        return text;
    }

    Json entries(const JetColumn& values) {
        auto encoded=Json::array();
        for(const auto& entry:values) encoded.push_back(source(entry));
        return encoded;
    }

    Json matrix(const Matrix& values) {
        return {{"rows",values.rows},{"columns",values.columns},{"entries",entries(values.entries)}};
    }

    Json guards(std::size_t first,std::size_t last) {
        auto result=Json::array();
        auto& context=field_.ring.context;
        for(std::size_t i=first;i<last;++i) {
            const auto& condition=context.conditions()[i];
            auto text=context.source(condition.expression);
            spend(text);
            result.push_back({{"relation",condition.relation},{"expression",std::move(text)}});
        }
        return result;
    }

private:
    void spend(const std::string& text) {
        used_+=text.size();
        if(used_>1048576)throw Error(7,"The differential identifiability certificate exceeds its size allowance.");
    }
    ParameterField& field_;
    std::size_t used_=0;
};

std::string classification(const RationalFunction& residual,bool closed) {
    if(residual==RationalFunction{})return "locally_identifiable";
    return closed?"locally_ambiguous":"unresolved_beyond_order";
}

Json analyze(ScalarContext& context,const Json& request) {
    const auto input=readInput(context,request);
    const auto dimensions=input.coordinates.size();
    Ring ring(context,{{"variables",input.ringSymbols},{"order","lex"}});
    ParameterField field{ring};
    const auto read=[&](const Json& entry) {
        const auto fraction=readRationalFunction(ring,entry);
        checkSourceJetSupport(fraction,input);
        differential_elimination::checkJetBudget(fraction.numerator);
        differential_elimination::checkJetBudget(fraction.denominator);
        return field.fromFraction(fraction);
    };
    JetColumn dynamics,observations,combinations;
    for(const auto& entry:request.at("entries")) {
        auto& values=dynamics.size()<input.states.size()?dynamics:observations;
        values.push_back(read(entry));
    }
    if(request.contains("combinations"))
        for(const auto& entry:request.at("combinations"))combinations.push_back(read(entry));

    // Materialize every source exclusion before rank pivots add regularity guards.
    const auto sourceGuards=context.conditions();
    for(const auto& guard:sourceGuards) {
        if(guard.relation!="nonzero"&&guard.relation!="positive")
            throw Error(1,"Identifiability is certified only on open real domains, with rational nonzero or positive source guards.");
        const auto fraction=ring.fraction(expressionGraph(context,guard.expression));
        checkSourceJetSupport(fraction,input);
        if(fraction.numerator.empty())
            throw Error(2,"A source guard is identically zero on the declared domain.");
        differential_elimination::checkJetBudget(fraction.numerator);
        differential_elimination::checkJetBudget(fraction.denominator);
        context.condition("nonzero",ring.expression(fraction.denominator));
    }
    if(context.approximate())
        throw Error(1,"Differential identifiability requires exact real rational source.");
    Certificate certificate(field);
    const auto sourceGuardCount=context.conditions().size();
    const auto domain=certificate.guards(0,sourceGuardCount);
    Jets jets;
    appendOrder(field,jets,std::move(observations),dimensions);
    const auto reduction=prolong(field,jets,input,dynamics);
    const auto rank=reduction.pivots.size();
    const bool closed=jets.closureReason=="full_rank"||jets.closureReason=="lie_closed";
    const auto transposed=gradientMatrix(jets.gradients,dimensions);
    const auto span=verifySpan(field,transposed,reduction);
    const auto directions=verifyFibre(field,transposed,reduction);
    const auto stateRank=input.parameters.empty()?rank:
        checkedRank(field,gradientMatrix(jets.gradients,input.states.size())).pivots.size();
    if(stateRank>rank||rank-stateRank>input.parameters.size())
        throw Error(4,"The state-only and augmented rank certificates are inconsistent.");

    auto parameterStatuses=Json::array(),combinationStatuses=Json::array();
    std::size_t identifiedParameters=0,identifiedCombinations=0,ambiguousCombinations=0;
    for(std::size_t i=0;i<input.parameters.size();++i) {
        JetColumn coordinate(dimensions);
        coordinate[input.states.size()+i]={1,{}};
        const auto residual=fibreDerivative(field,directions,coordinate);
        parameterStatuses.push_back({{"parameter",input.parameters[i]},
            {"status",classification(residual,closed)},{"directional_witness",certificate.source(residual)}});
        if(residual==RationalFunction{})++identifiedParameters;
        else if(closed)context.condition("nonzero",ring.expression(field.toFraction(residual).numerator));
    }
    for(const auto& value:combinations) {
        const auto residual=fibreDerivative(field,directions,gradient(field,value,dimensions));
        combinationStatuses.push_back({{"expression",certificate.source(value)},
            {"status",classification(residual,closed)},{"directional_witness",certificate.source(residual)}});
        if(residual==RationalFunction{})++identifiedCombinations;
        else if(closed) {
            ++ambiguousCombinations;
            context.condition("nonzero",ring.expression(field.toFraction(residual).numerator));
        }
    }
    auto pivots=Json::array();
    for(const auto i:reduction.pivots)pivots.push_back(i+1);

    auto report=status("algebraic_certificate_verified",closed?"generic_all_orders":"finite_jet_order");
    report.update({{"representation","verified_observability_identifiability"},
        {"evidence","exact_rank_span_and_fibre_checked"},
        {"outcome",closed?"generic_local_analysis_certified":"finite_jet_analysis_certified"},
        {"closure",closed},{"closure_reason",jets.closureReason},
        {"generic_rank",rank},{"unknown_count",dimensions},{"state_rank",stateRank},{"parameter_rank",rank-stateRank},
        {"derivative_order",jets.order},{"rank_by_order",jets.ranks},{"pivot_jet_indices",std::move(pivots)},
        {"identified_parameters",identifiedParameters},{"identified_combinations",identifiedCombinations},
        {"ambiguous_combinations",ambiguousCombinations},{"parameter_statuses",std::move(parameterStatuses)},
        {"combination_statuses",std::move(combinationStatuses)},{"coordinates",input.coordinates},
        {"time",input.clock},{"has_explicit_clock",input.clock.empty()?0:1},
        {"input_count",input.inputColumns?input.inputJets.size()/input.inputColumns:0},
        {"input_jet_columns",input.inputColumns},{"input_jets",input.inputJets},
        {"input_convention",input.inputJets.empty()?"none":"independent_known_input_jets"},
        {"rows",jets.order+1},{"columns",input.observationCount},{"entries",certificate.entries(jets.formulas)},
        {"jet_jacobian",certificate.matrix(transpose(transposed))},{"span_coefficients",certificate.matrix(span)},
        {"ambiguity_directions",certificate.matrix(directions)},{"domain_conditions",domain},{"conditions",domain},
        {"scope","Generic local analytic trajectories with unknown initial states and parameters on the regular open domain. Clock and input jets are known and held fixed. Global coincidences, singular loci and additional input laws are unresolved."}});
    report["regularity_conditions"]=certificate.guards(sourceGuardCount,context.conditions().size());
    return report;
}
} // namespace differential_identifiability
