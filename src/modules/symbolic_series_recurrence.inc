namespace series_recurrence {

Json reconstruct(Ring& ring,const Json& request) {
    const auto& entries=request.at("entries");
    const auto orderLimit=request.value("max_order",4u);
    const auto degreeLimit=request.value("max_degree",2u);
    const auto holdout=request.value("holdout",3u);
    if(ring.ids.size()!=1||!entries.is_array()||entries.size()<6||entries.size()>128||
       orderLimit<1||orderLimit>4||degreeLimit>4||holdout<1||holdout>=entries.size()-2)
        throw Error(1,"Use 6..128 exact coefficients, maximum recurrence order 1..4, degree 0..4 and a nonempty holdout.");
    std::vector<Rational> coefficients;
    for(const auto& entry:entries) {
        const auto polynomial=ring.polynomial(entry);
        if(!polynomial.empty()&&(polynomial.size()!=1||polynomial.begin()->first!=Monomial{}))
            throw Error(1,"Recurrence reconstruction uses rational series coefficients without parameters.");
        coefficients.push_back(polynomial.empty()?Rational(0):polynomial.begin()->second);
    }
    differential_operator::requireExact(ring);
    const auto training=coefficients.size()-holdout;
    bool attempted=false,ambiguous=false;
    for(unsigned order=1;order<=orderLimit;++order) {
        if(order>=training)break;
        const auto rows=training-order;
        for(unsigned degree=0;degree<=degreeLimit;++degree) {
            const auto stride=degree+1;
            const auto width=(order+1)*stride;
            if(rows<width-1)continue;
            attempted=true;
            ExactRows matrix(rows,std::vector<Rational>(width));
            for(std::size_t n=0;n<rows;++n) {
                Rational power=1;
                for(unsigned j=0;j<=degree;++j) {
                    for(unsigned k=0;k<=order;++k) {
                        ring.context.tick();
                        auto& entry=matrix[n][k*stride+j];
                        entry=power*coefficients[n+k];
                        checkCoefficient(entry);
                    }
                    power*=n;
                }
            }
            const auto kernel=exactKernel(ring,std::move(matrix),width);
            if(kernel.basis.empty())continue;
            if(kernel.basis.size()!=1) {
                ambiguous=true;
                continue;
            }
            const auto& relation=kernel.basis.front();
            if(std::none_of(relation.begin()+order*stride,relation.end(),[](const auto& x){return x!=0;}))
                continue;
            std::vector<Polynomial> recurrence(order+1,ring.zero());
            for(unsigned k=0;k<=order;++k)for(unsigned j=0;j<=degree;++j) {
                Monomial exponent{};
                exponent[0]=static_cast<std::uint8_t>(j);
                ring.addTerm(recurrence[k],exponent,relation[k*stride+j]);
            }
            // Re-evaluate coefficient polynomials independently, then check the
            // held-out tail. Candidate selection never uses the held-out rows.
            const auto residual=[&](std::size_t n) {
                Rational value=0;
                for(unsigned k=0;k<=order;++k) {
                    ring.context.tick();
                    value+=atPoint(ring,recurrence[k],Rational(n))*coefficients[n+k];
                    checkCoefficient(value);
                }
                return value;
            };
            for(std::size_t n=0;n<rows;++n)
                if(residual(n)!=0)throw Error(4,"The reconstructed recurrence failed exact training substitution.");
            std::size_t checked=0;
            for(std::size_t n=rows;n<coefficients.size()-order;++n) {
                const auto defect=residual(n);
                if(defect!=0) {
                    auto out=status("exact_holdout_rejected","finite_supplied_series_only");
                    out["outcome"]="holdout_rejected";
                    out["recurrence_order"]=order;
                    out["coefficient_degree"]=degree;
                    out["training_equations"]=rows;
                    out["holdout_equations_checked"]=checked;
                    out["first_failed_index"]=n;
                    out["holdout_residual"]=defect.str();
                    out["text"]="The first uniquely fitted recurrence failed exact substitution on the held-out coefficients.";
                    return out;
                }
                ++checked;
            }
            auto out=result(ring,recurrence,"exact_heldout_coefficients_verified","finite_supplied_series_only");
            out["outcome"]="candidate_verified_on_samples";
            out["evidence"]="exact_training_rank_and_independent_holdout";
            out["recurrence_order"]=order;
            out["coefficient_degree"]=degree;
            out["training_equations"]=rows;
            out["holdout_equations_checked"]=checked;
            out["first_failed_index"]=-1;
            out["text"]="A recurrence candidate matches the supplied coefficients, including the held-out tail.";
            return out;
        }
    }
    auto out=status("unchecked","finite_supplied_series_only");
    out["execution"]="partial";
    out["outcome"]=!attempted?"insufficient_training":ambiguous?"no_unique_candidate":"no_candidate";
    out["text"]="No unique recurrence candidate was fitted within the stated bounds.";
    return out;
}

Json fromOperator(Ring& ring,const Json& request) {
    if(ring.ids.size()!=2)
        throw Error(1,"An operator recurrence needs separate spatial and coefficient index symbols.");
    const auto coefficients=differential_operator::readOperator(ring,request.at("entries"));
    differential_operator::requireExact(ring);
    const auto order=differential_operator::operatorOrder(coefficients);
    if(order<0||order>8)
        throw Error(1,"Use a nonzero polynomial differential operator through order eight.");
    struct OperatorTerm {int derivative,power;Rational scalar;};
    std::vector<OperatorTerm> terms;
    int lowest=0,highest=0;
    for(int j=0;j<=order;++j)for(const auto& [powers,scalar]:coefficients[static_cast<std::size_t>(j)]) {
        if(powers[1]||powers[0]>16)
            throw Error(1,"Operator coefficients may only use the first declared symbol through degree sixteen.");
        const int k=powers[0];
        lowest=std::min(lowest,j-k);
        highest=std::max(highest,j-k);
        terms.push_back({j,k,scalar});
    }
    const int offset=-lowest;
    const auto width=static_cast<std::size_t>(highest-lowest+1);
    Monomial index{};
    index[1]=1;
    std::vector<Polynomial> recurrence(width,ring.zero());
    for(const auto& term:terms) {
        const int shift=offset+term.derivative-term.power;
        auto polynomial=ring.constant(term.scalar);
        for(int i=0;i<term.derivative;++i) {
            auto factor=ring.constant(Rational(shift-i));
            ring.addTerm(factor,index,1);
            polynomial=ring.multiply(polynomial,factor);
        }
        ring.addScaled(recurrence[static_cast<std::size_t>(shift)],polynomial,{},1);
    }
    const auto direct=[&](int equation,int exponent) {
        Rational entry=0;
        for(const auto& term:terms) {
            ring.context.tick();
            if(exponent+term.power-term.derivative!=equation||exponent<term.derivative)continue;
            Rational product=term.scalar;
            for(int j=0;j<term.derivative;++j)product*=exponent-j;
            checkCoefficient(product);
            entry+=product;
            checkCoefficient(entry);
        }
        return entry;
    };
    // Both sides have degree at most the differential order in n. A full
    // set of distinct exact evaluation points checks every coefficient.
    for(int n=0;n<=order;++n)for(std::size_t k=0;k<width;++k)
        if(atPoint(ring,recurrence[k],Rational(n))!=direct(n+offset,n+static_cast<int>(k)))
            throw Error(4,"The operator recurrence disagrees with its exact action on monomials.");
    const auto initialColumns=offset?static_cast<std::size_t>(offset+order):0;
    std::vector<Polynomial> initial;
    for(int n=0;n<offset;++n)for(std::size_t k=0;k<initialColumns;++k)
        initial.push_back(ring.constant(direct(n,static_cast<int>(k))));
    auto out=result(ring,recurrence,"algebraic_certificate_verified","formal_homogeneous_power_series");
    out["outcome"]="exact_operator_recurrence";
    out["evidence"]="independent_monomial_coefficient_action";
    out["recurrence_order"]=width-1;
    out["coefficient_degree"]=order;
    out["equation_offset"]=offset;
    auto matrix=result(ring,initial,"algebraic_certificate_verified");
    matrix["rows"]=offset;
    matrix["columns"]=initialColumns;
    out["initial_constraints"]=std::move(matrix);
    return out;
}

} // namespace series_recurrence