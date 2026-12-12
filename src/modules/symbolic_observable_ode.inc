Json observableEquation(Ring& ring,const Json& request) {
    const auto maximum=request.value("max_order",6u);
    const auto& entries=request.at("entries");
    if(ring.context.complex()||ring.context.approximate()||ring.ids.size()>5||maximum<1||maximum>8||
       !entries.is_array()||entries.size()!=ring.ids.size()+1)
        throw Error(1,"Use one exact polynomial per declared state followed by one observation. The limits are five states and derivative order 1..8.");
    auto field=ring.polynomials(entries,6);
    auto observation=std::move(field.back());
    field.pop_back();
    std::vector<Polynomial> chain{ring.constant(1),std::move(observation)};
    const auto validateDegree=[](const Polynomial& polynomial) {
        if(polynomial.size()>1024||std::any_of(polynomial.begin(),polynomial.end(),
              [](const auto& term){return degree(term.first)>32;}))
            throw Error(7,"The observable derivative exceeded degree 32 or 1024 sparse terms.");
    };
    for(const auto& polynomial:field)validateDegree(polynomial);
    validateDegree(chain.back());

    for(unsigned order=0;order<=maximum;++order) {
        ring.context.tick();
        const auto width=chain.size();
        std::map<Monomial,std::vector<Rational>,MonomialOrder> terms(MonomialOrder{ring.order});
        for(std::size_t column=0;column<width;++column)
            for(const auto& [monomial,coefficient]:chain[column]) {
                ring.context.tick();
                auto& row=terms.try_emplace(monomial,width,0).first->second;
                row[column]=coefficient;
            }
        ExactRows rows;
        for(auto& [monomial,row]:terms) {
            (void)monomial;
            rows.push_back(std::move(row));
        }
        auto kernel=exactKernel(ring,std::move(rows),width);
        if(!kernel.basis.empty()) {
            if(kernel.basis.size()!=1||kernel.freeColumns.front()!=width-1)
                throw Error(4,"The first observable relation failed independence verification.");
            const auto& relation=kernel.basis.front();
            auto identity=ring.zero();
            for(std::size_t i=0;i<width;++i)ring.addScaled(identity,chain[i],{},relation[i]);
            if(!identity.empty())
                throw Error(4,"The observable differential equation failed exact substitution.");

            std::vector<Polynomial> coefficients;
            std::string plain="y";
            std::string latex="y";
            if(order==1) {
                plain="dy/dt";
                latex="\\frac{dy}{dt}";
            } else if(order>1) {
                const auto d=std::to_string(order);
                plain="d^"+d+"y/dt^"+d;
                latex="\\frac{d^{"+d+"}y}{dt^{"+d+"}}";
            }
            plain+=" = ";
            latex+=" = ";
            bool any=false;
            for(std::size_t k=0;k+1<width;++k) {
                const Rational coefficient=-relation[k];
                coefficients.push_back(ring.constant(coefficient));
                if(coefficient==0)continue;
                const auto addSign=[&](std::string& text) {
                    if(any)text+=coefficient<0?" - ":" + ";
                    else if(coefficient<0)text+="-";
                };
                addSign(plain);
                addSign(latex);
                const auto magnitude=abs(coefficient);
                if(k==0||magnitude!=1) {
                    const auto constant=ring.expression(ring.constant(magnitude));
                    plain+=ring.context.plain(constant);
                    latex+=ring.context.latex(constant);
                    if(k>0){plain+=" ";latex+="\\,";}
                }
                if(k>0) {
                    const auto d=std::to_string(k-1);
                    plain+=k==1?"y":k==2?"dy/dt":"d^"+d+"y/dt^"+d;
                    latex+=k==1?"y":k==2?"\\frac{dy}{dt}":"\\frac{d^{"+d+"}y}{dt^{"+d+"}}";
                }
                any=true;
            }
            if(!any){plain+="0";latex+="0";}
            auto report=result(ring,coefficients,"algebraic_certificate_verified",
                               "minimal_within_constant_coefficient_observable_relations");
            report["evidence"]="exact_substitution_checked";
            report["derivative_order"]=order;
            report["searched_order"]=order;
            report["outcome"]="certified_equation";
            report["text"]=plain;
            report["latex"]=latex;
            report["lie_derivatives"]=ring.sources(std::vector<Polynomial>(chain.begin()+1,chain.end()));
            return report;
        }
        if(order==maximum)break;
        auto next=lieDerivative(ring,chain.back(),field);
        validateDegree(next);
        chain.push_back(std::move(next));
    }
    auto report=status("unchecked","no_relation_within_declared_search_bound");
    report["execution"]="partial";
    report["searched_order"]=maximum;
    report["outcome"]="no_relation_through_order_bound";
    report["text"]="No constant-coefficient observable equation was found through derivative order "+std::to_string(maximum)+".";
    report["lie_derivatives"]=ring.sources(std::vector<Polynomial>(chain.begin()+1,chain.end()));
    return report;
}
