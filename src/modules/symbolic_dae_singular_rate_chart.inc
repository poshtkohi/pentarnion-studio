// Verify factor products, then certify the original source on every
// accepted chart. The selected equations are used only to construct it.
#ifdef PENTA_HAVE_FLINT
struct RateFactorChoices {
    std::vector<PolynomialList> choices;
    Json factorizations=Json::array();
    bool factoringIncomplete=false;
};

RateFactorChoices factorRateSeeds(Ring& source,const PolynomialList& equations,
                                 const std::vector<Rational>& anchor,differential_decomposition::Texts& text) {
    RateFactorChoices result;
    for(std::size_t i=0;i<equations.size();++i) {
        const auto& equation=equations[i];
        auto& options=result.choices.emplace_back(PolynomialList{equation});
        if(constantPolynomial(equation))continue;
        std::vector<PolynomialFactor> factors;
        try {
            factors=differential_decomposition::factors(source,equation);
        } catch(const Error& error) {
            if(error.status!=7)throw;
            result.factoringIncomplete=true;
            continue;
        }
        if(factors.size()==1&&factors.front().multiplicity==1)continue;
        options.clear();
        auto powers=Json::array();
        for(const auto& factor:factors) {
            const auto value=exactAt(source,factor.value,anchor);
            powers.push_back({{"factor",text.encode(source,factor.value)},{"multiplicity",factor.multiplicity},
                              {"anchor_value",value.str()}});
            if(value==0)options.push_back(factor.value);
        }
        if(options.empty())throw Error(4,"The verified factor product has no factor vanishing at the source anchor.");
        result.factorizations.push_back({{"generator_index",i+1},{"source_product",text.encode(source,equation)},
            {"unit",equation.rbegin()->second.str()},{"factors",std::move(powers)}});
    }
    return result;
}

std::optional<Json> certifyRateFactorBranches(Ring& source,const differential_jet_ring::Layout& layout,
        const PolynomialList& residuals,const PolynomialList& seeds,const Groebner* basis,
        const std::vector<Rational>& required,const Rational& timeInitial) {
    using differential_decomposition::Texts;
    Texts text{};
    auto anchor=required;
    if(!layout.time.empty())anchor.push_back(timeInitial);
    const auto alternatives=factorRateSeeds(source,seeds,anchor,text);
    if(alternatives.factorizations.empty())return {};

    constexpr std::size_t branchLimit=16;
    std::size_t attempts{};
    bool truncated=false,overBudget=false;
    auto verified=Json::array(),excluded=Json::array();
    std::optional<Json> primary;
    PolynomialList selected;
    const auto search=[&](const auto& recurse,std::size_t index) -> void {
        if(attempts>=branchLimit) {
            truncated=true;
            return;
        }
        if(index<alternatives.choices.size()) {
            for(const auto& equation:alternatives.choices[index]) {
                selected.push_back(equation);
                recurse(recurse,index+1);
                selected.pop_back();
                if(truncated)break;
            }
            return;
        }
        ++attempts;
        std::optional<Json> result;
        try {
            result=discoverImplicitRateChart(source,layout,residuals,required,timeInitial,&selected);
        } catch(const Error& error) {
            if(error.status!=7)throw;
            overBudget=true;
            return;
        }
        if(!result)return;
        if(result->at("outcome")=="initial_jet_mismatch") {
            auto witness=Json{{"regularized_equations",text.list(source,selected)},
                              {"certificate",result->at("chart_certificate")}};
            const auto bytes=witness.dump().size();
            if(bytes>differential_decomposition::maxCertificateBytes-text.bytes) {
                overBudget=true;
                return;
            }
            text.account(bytes);
            excluded.push_back(std::move(witness));
            return;
        }
        auto branch=Json{{"regularized_equations",text.list(source,selected)},
            {"variables",result->at("variables")},{"jet_formulas",result->at("entries")},
            {"chart_rates",result->at("chart_rates")},{"determinant_at_anchor",result->at("determinant_at_anchor")},
            {"certificate",result->at("chart_certificate")}};
        const auto bytes=branch.dump().size();
        if(bytes>differential_decomposition::maxCertificateBytes-text.bytes) {
            overBudget=true;
            return;
        }
        text.account(bytes);
        verified.push_back(std::move(branch));
        if(!primary)primary=std::move(*result);
    };
    search(search,0);
    const bool searchIncomplete=truncated||overBudget||alternatives.factoringIncomplete;
    const bool rejected=!searchIncomplete&&attempts>0&&excluded.size()==attempts;
    if(!primary&&!rejected)return {};

    auto report=Json{{"method",basis?"verified_ideal_basis_factorization":"source_factorization"},
        {"source_generators",text.list(source,residuals)},{"factorized_generators",text.list(source,seeds)},
        {"factorizations",alternatives.factorizations},{"tested_factor_assignments",attempts},
        {"branch_search_truncated",searchIncomplete},{"verified_branches",std::move(verified)},
        {"excluded_branches",std::move(excluded)}};
    if(basis) {
        auto memberships=Json::array();
        for(std::size_t i=0;i<seeds.size();++i) {
            verifyCombination(source,seeds[i],source.zero(),residuals,basis->certificates[i]);
            memberships.push_back(text.list(source,basis->certificates[i]));
        }
        report["ideal_membership_certificates"]=std::move(memberships);
    }
    if(rejected)
        primary=outcome("initial_jet_mismatch",
            "Each factor branch forces an exact higher jet different from the supplied values.");
    (*primary)["regularized_branch_count"]=report.at("verified_branches").size();
    (*primary)["chart_method"]="automatic_regularized_implicit_rate_chart";
    (*primary)["chart_certificate"]["singular_rate_regularization"]=std::move(report);
    return primary;
}
#endif

std::optional<Json> discoverSingularRateChart(Ring& source,const differential_jet_ring::Layout& layout,
        const PolynomialList& residuals,const std::vector<Rational>& required,const Rational& timeInitial,
        bool tryIdealBasis) {
#ifdef PENTA_HAVE_FLINT
    try {
        if(auto direct=certifyRateFactorBranches(source,layout,residuals,residuals,nullptr,required,timeInitial))
            return direct;
        if(tryIdealBasis) {
            const auto basis=dae_decomposition::reducedJetBasis(source,residuals);
            return certifyRateFactorBranches(source,layout,residuals,basis.generators,&basis,required,timeInitial);
        }
    } catch(const Error& error) {
        if(error.status!=7)throw;
    }
#else
    (void)source;
    (void)layout;
    (void)residuals;
    (void)required;
    (void)timeInitial;
    (void)tryIdealBasis;
#endif
    return {};
}
