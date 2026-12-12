// Primitive rational-chart polynomial gauges for the two-dimensional Riccati solver.
struct PrimitiveGauge {
    Poly p,q,w1,w2,first,upper,second;
};

Poly scalarResidual(const Poly& b,const Poly& rate,const Poly& xi,const Poly& p) {
    Poly error,term,derivative;
    fmpq_poly_derivative(derivative.value,p.value);
    fmpq_poly_mul(error.value,rate.value,derivative.value);
    fmpq_poly_derivative(derivative.value,derivative.value);
    fmpq_poly_mul(term.value,b.value,derivative.value);
    fmpq_poly_add(error.value,error.value,term.value);
    fmpq_poly_mul(term.value,xi.value,p.value);
    fmpq_poly_add(error.value,error.value,term.value);
    return error;
}

Poly columnResidual(const Poly& a,const Poly& b,const Poly& x,const Poly& y) {
    Poly result,term;
    fmpq_poly_mul(result.value,a.value,x.value);
    fmpq_poly_mul(term.value,b.value,y.value);
    fmpq_poly_add(result.value,result.value,term.value);
    fmpq_poly_derivative(term.value,x.value);
    fmpq_poly_sub(result.value,result.value,term.value);
    return result;
}

bool matchesColumn(const Poly& value,const Poly& x,const Poly& diagonal,
                   const Poly& y,const Poly& offDiagonal) {
    Poly product,term;
    fmpq_poly_mul(product.value,x.value,diagonal.value);
    fmpq_poly_mul(term.value,y.value,offDiagonal.value);
    fmpq_poly_add(product.value,product.value,term.value);
    return fmpq_poly_equal(value.value,product.value)!=0;
}

bool completeBasis(PrimitiveGauge& gauge,const Poly& a,const Poly& b,const Poly& c,const Poly& d) {
    Poly gcd,bezoutP,bezoutQ,determinant,term;
    fmpq_poly_xgcd(gcd.value,bezoutP.value,bezoutQ.value,gauge.p.value,gauge.q.value);
    if(!fmpq_poly_is_one(gcd.value))return false;
    fmpq_poly_neg(gauge.w1.value,bezoutQ.value);
    fmpq_poly_set(gauge.w2.value,bezoutP.value);
    fmpq_poly_mul(determinant.value,gauge.p.value,gauge.w2.value);
    fmpq_poly_mul(term.value,gauge.q.value,gauge.w1.value);
    fmpq_poly_sub(determinant.value,determinant.value,term.value);
    if(!fmpq_poly_is_one(determinant.value))
        throw Error(4,"The primitive vector completion lost its determinant-one identity.");
    // In the completed basis the second column of B is T^-1(A w - w').
    const auto r1=columnResidual(a,b,gauge.w1,gauge.w2);
    const auto r2=columnResidual(d,c,gauge.w2,gauge.w1);
    fmpq_poly_mul(gauge.upper.value,bezoutP.value,r1.value);
    fmpq_poly_mul(term.value,bezoutQ.value,r2.value);
    fmpq_poly_add(gauge.upper.value,gauge.upper.value,term.value);
    fmpq_poly_mul(gauge.second.value,gauge.p.value,r2.value);
    fmpq_poly_mul(term.value,gauge.q.value,r1.value);
    fmpq_poly_sub(gauge.second.value,gauge.second.value,term.value);
    if(!matchesColumn(r1,gauge.w1,gauge.second,gauge.p,gauge.upper)||
       !matchesColumn(r2,gauge.w2,gauge.second,gauge.q,gauge.upper))
        throw Error(4,"Exact polynomial substitution failed to verify the second gauge column.");
    return true;
}

std::optional<PrimitiveGauge> recoverVector(ScalarContext& context,const Poly& a,const Poly& b,
                                             const Poly& c,const Poly& d,const Poly& numerator,
                                             const Poly& l,bool& degreeLimit) {
    // For s=L+p'/p, the scalar equation has polynomial coefficients.
    Poly xi,rate,bPrime,term,derivative;
    fmpq_poly_derivative(bPrime.value,b.value);
    fmpq_poly_mul(xi.value,b.value,l.value);
    fmpq_poly_scalar_mul_si(rate.value,xi.value,2);
    fmpq_poly_sub(rate.value,rate.value,bPrime.value);
    fmpq_poly_mul(xi.value,xi.value,l.value);
    fmpq_poly_derivative(derivative.value,l.value);
    fmpq_poly_mul(term.value,b.value,derivative.value);
    fmpq_poly_add(xi.value,xi.value,term.value);
    fmpq_poly_mul(term.value,bPrime.value,l.value);
    fmpq_poly_sub(xi.value,xi.value,term.value);
    fmpq_poly_sub(xi.value,xi.value,numerator.value);
    const auto index=b.degree()+l.degree()-1;
    if(index<0||xi.degree()>index)return std::nullopt;

    Rational leading,m,coefficient,divisor;
    fmpq_poly_get_coeff_fmpq(leading.value,rate.value,index+1);
    fmpq_poly_get_coeff_fmpq(m.value,xi.value,index);
    fmpq_neg(m.value,m.value);
    fmpq_div(m.value,m.value,leading.value);
    if(!fmpz_is_one(fmpq_denref(m.value))||fmpz_sgn(fmpq_numref(m.value))<=0)
        return std::nullopt; // Constant p is already covered by the polynomial graph search.
    if(fmpz_cmp_si(fmpq_numref(m.value),128)>0) {
        degreeLimit=true;
        return std::nullopt;
    }
    const auto degree=fmpz_get_si(fmpq_numref(m.value));
    PrimitiveGauge gauge;
    fmpq_poly_set_coeff_si(gauge.p.value,degree,1);
    for(slong j=degree-1;j>=0;--j) {
        context.tick(static_cast<std::size_t>(degree+1));
        const auto error=scalarResidual(b,rate,xi,gauge.p);
        fmpq_poly_get_coeff_fmpq(coefficient.value,error.value,index+j);
        fmpq_mul_si(divisor.value,leading.value,degree-j);
        fmpq_div(coefficient.value,coefficient.value,divisor.value);
        if(fmpz_bits(fmpq_numref(coefficient.value))>4096||fmpz_bits(fmpq_denref(coefficient.value))>4096)
            throw Error(7,"Primitive-vector recurrence exceeded the exact coefficient size limit.");
        fmpq_poly_set_coeff_fmpq(gauge.p.value,j,coefficient.value);
    }
    if(!scalarResidual(b,rate,xi,gauge.p).zero())return std::nullopt;

    fmpq_poly_add(gauge.first.value,a.value,d.value);
    fmpq_poly_scalar_div_si(gauge.first.value,gauge.first.value,2);
    fmpq_poly_add(gauge.first.value,gauge.first.value,l.value);
    fmpq_poly_sub(term.value,gauge.first.value,a.value);
    fmpq_poly_mul(term.value,term.value,gauge.p.value);
    fmpq_poly_derivative(derivative.value,gauge.p.value);
    fmpq_poly_add(term.value,term.value,derivative.value);
    Poly remainder;
    fmpq_poly_divrem(gauge.q.value,remainder.value,term.value,b.value);
    if(!remainder.zero())return std::nullopt;
    if(gauge.q.degree()>128) {
        degreeLimit=true;
        return std::nullopt;
    }
    const Poly zero;
    if(!matchesColumn(columnResidual(a,b,gauge.p,gauge.q),gauge.p,gauge.first,gauge.q,zero)||
       !matchesColumn(columnResidual(d,c,gauge.q,gauge.p),gauge.q,gauge.first,gauge.p,zero))
        return std::nullopt;
    if(!completeBasis(gauge,a,b,c,d))return std::nullopt;
    return gauge;
}

Json basisCoefficients(ScalarContext& context,const PrimitiveGauge& gauge,bool swapped) {
    const Poly* rows[]={&gauge.p,&gauge.w1,&gauge.q,&gauge.w2};
    const auto columns=1+std::max({rows[0]->degree(),rows[1]->degree(),rows[2]->degree(),rows[3]->degree()});
    auto entries=Json::array();
    Rational coefficient;
    for(slong i=0;i<4;++i)for(slong k=0;k<columns;++k) {
        fmpq_poly_get_coeff_fmpq(coefficient.value,rows[swapped?(i+2)%4:i]->value,k);
        entries.push_back(irregular_stokes::source(context,coefficient));
    }
    return {{"rows",4},{"columns",columns},{"entries",std::move(entries)}};
}

Json primitiveConnection(ScalarContext& context,const Poly* input,const Point& rayA,const Point& rayB,
                                       const std::vector<Point>& waypoints,slong bits,slong maxSteps) {
    std::optional<Json> saved;
    bool zeroHead=false,degreeLimit=false;
    for(const bool swapped:{false,true}) {
        const auto& a=input[swapped?3:0];
        const auto& b=input[swapped?2:1];
        const auto& c=input[swapped?1:2];
        const auto& d=input[swapped?0:3];
        if(b.zero())continue;
        Poly h;
        fmpq_poly_sub(h.value,d.value,a.value);
        const auto numerator=riccatiNumerator(b,c,h);
        for(const auto& l:squareHeads(context,b,numerator)) {
            if(l.zero()) {zeroHead=true;continue;}
            const auto candidate=recoverVector(context,a,b,c,d,numerator,l,degreeLimit);
            if(!candidate)continue;
            const auto& gauge=*candidate;
            Poly first,second,phase;
            fmpq_poly_integral(first.value,gauge.first.value);
            fmpq_poly_integral(second.value,gauge.second.value);
            fmpq_poly_sub(phase.value,second.value,first.value);
            const auto degree=std::max<slong>({1,first.degree(),second.degree()});
            const auto terms=std::max<slong>(1,gauge.upper.degree()+1);
            const auto canTransport=degree<=8&&terms<=16&&
                (gauge.upper.zero()||(hasDecay(phase,rayA)&&hasDecay(phase,rayB)));
            Json result;
            if(canTransport) {
                std::vector<Point> modes(static_cast<std::size_t>(2*degree)),coupling(static_cast<std::size_t>(terms));
                slong covering=0;
                for(slong i=0;i<2;++i)for(slong k=1;k<=degree;++k) {
                    auto& value=modes[static_cast<std::size_t>(i*degree+k-1)];
                    fmpq_poly_get_coeff_fmpq(value.x.value,i==0?first.value:second.value,k);
                    if(!irregular_polynomial::zero(value))covering=std::gcd(covering,k);
                }
                for(slong k=0;k<terms;++k)
                    fmpq_poly_get_coeff_fmpq(coupling[static_cast<std::size_t>(k)].x.value,gauge.upper.value,k);
                result=irregular_polynomial::strict_upper::enclose(context,2,degree,terms,0,bits,maxSteps,
                    covering,modes,coupling,rayA,rayB,waypoints);
            } else {
                result=base("rigorous_enclosure","two_dimensional_primitive_polynomial_vectors");
                result.update({{"outcome","normal_form_only"},{"text","Verified a primitive polynomial basis."},
                    {"diagnostic","The verified basis is outside the degree or common-decay requirements for sector integration."}});
            }
            result.update({{"normalization_method","Exact primitive polynomial vector and verified sector transport"},
                {"normalization_verified",1},{"matrix_order",2},{"basis_swapped",swapped?1:0},
                {"vector_degree",std::max(gauge.p.degree(),gauge.q.degree())},
                {"gauge_basis",basisCoefficients(context,gauge,swapped)}});
            if(result.at("outcome")=="enclosed")return result;
            result["verification"]="exact_verified";
            result["evidence"]="exact_polynomial_gauge_identity";
            if(!saved)saved=std::move(result);
        }
    }
    if(saved)return std::move(*saved);
    auto result=base("rigorous_enclosure","two_dimensional_primitive_polynomial_vectors");
    result.update({{"normalization_method","Exact primitive polynomial vector search"},
        {"matrix_order",2},{"normalization_verified",0}});
    if(degreeLimit||zeroHead) {
        result.update({{"execution","partial"},{"outcome",degreeLimit?"vector_degree_limit":"zero_square_head_unresolved"},
            {"text",degreeLimit?"A candidate degree exceeded 128.":"A zero polynomial square head requires a different invariant-vector recurrence."}});
    } else {
        result.update({{"outcome","no_primitive_polynomial_vector"},{"verification","proved"},
            {"evidence","exact_nonzero_square_head_search"},
            {"text","Both coordinate charts excluded every primitive polynomial vector with a nonzero square head."}});
    }
    return result;
}
