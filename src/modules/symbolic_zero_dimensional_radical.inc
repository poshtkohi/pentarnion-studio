namespace zero_dimensional_radical {

constexpr std::size_t quotientLimit=24;
constexpr std::size_t candidateLimit=16'384;

std::vector<unsigned> leadingPurePowers(const Ring& ring,const Groebner& basis) {
    std::vector<unsigned> powers(ring.ids.size());
    for(const auto& generator:basis.generators) {
        const auto& leading=generator.rbegin()->first;
        const auto exponent=degree(leading);
        for(std::size_t coordinate=0;coordinate<powers.size();++coordinate) {
            if(leading[coordinate]==exponent&&(!powers[coordinate]||powers[coordinate]>exponent))
                powers[coordinate]=exponent;
        }
    }
    return powers;
}

std::optional<std::vector<Monomial>> standardMonomials(Ring& ring,const Groebner& basis,
                                                        const std::vector<unsigned>& powers,
                                                        std::size_t dimensionLimit=quotientLimit) {
    std::size_t candidates=1;
    for(const auto power:powers) {
        if(!power||candidates>candidateLimit/power)return {};
        candidates*=power;
    }
    std::vector<Monomial> monomials;
    for(std::size_t candidate=0;candidate<candidates;++candidate) {
        ring.context.tick(basis.generators.size()+1);
        auto index=candidate;
        Monomial monomial{};
        for(std::size_t coordinate=0;coordinate<powers.size();++coordinate) {
            monomial[coordinate]=static_cast<std::uint8_t>(index%powers[coordinate]);
            index/=powers[coordinate];
        }
        if(std::any_of(basis.generators.begin(),basis.generators.end(),[&](const auto& generator) {
            return divides(generator.rbegin()->first,monomial);
        }))continue;
        if(monomials.size()==dimensionLimit)return {};
        monomials.push_back(monomial);
    }
    return monomials;
}

class TraceForm {
public:
    TraceForm(Ring& ring,const Groebner& basis,const std::vector<Monomial>& monomials)
        : ring_(ring),basis_(basis),monomials_(monomials),traces_(monomials.size(),0) {
        for(std::size_t j=0;j<monomials_.size();++j) {
            positions_.emplace(monomials_[j],j);
            Rational& trace=traces_[j];
            for(const auto& input:monomials_) {
                ring_.context.tick();
                const auto& product=reducedProduct(input,monomials_[j]);
                if(const auto entry=product.find(input);entry!=product.end()) {
                    trace+=entry->second;
                    checkCoefficient(trace);
                }
            }
        }
        if(traces_.empty()||degree(monomials_.front())!=0||traces_.front()!=monomials_.size())
            throw Error(4,"The finite quotient trace of the identity disagrees with its dimension.");
    }

    ExactRows matrix(const Polynomial* weight=nullptr) {
        const auto size=monomials_.size();
        ExactRows rows(size,std::vector<Rational>(size,0));
        for(std::size_t i=0;i<size;++i)for(std::size_t j=i;j<size;++j) {
            const auto& quotientProduct=reducedProduct(monomials_[i],monomials_[j]);
            const auto weighted=weight?ring_.divide(ring_.multiply(quotientProduct,*weight),basis_.generators).remainder:
                quotientProduct;
            Rational trace=0;
            for(const auto& [monomial,coefficient]:weighted) {
                ring_.context.tick();
                const auto position=positions_.find(monomial);
                if(position==positions_.end())
                    throw Error(4,"A polynomial normal form escaped the standard monomial basis.");
                trace+=coefficient*traces_[position->second];
                checkCoefficient(trace);
            }
            rows[i][j]=rows[j][i]=std::move(trace);
        }
        return rows;
    }

private:
    const Polynomial& reducedProduct(const Monomial& a,const Monomial& b) {
        const auto monomial=productMonomial(a,b);
        if(const auto found=products_.find(monomial);found!=products_.end())return found->second;
        auto product=ring_.zero();
        ring_.addTerm(product,monomial,1);
        return products_.emplace(monomial,ring_.divide(std::move(product),basis_.generators).remainder).first->second;
    }

    Ring& ring_;
    const Groebner& basis_;
    const std::vector<Monomial>& monomials_;
    std::vector<Rational> traces_;
    std::map<Monomial,std::size_t> positions_;
    std::map<Monomial,Polynomial> products_;
};

struct Inertia {
    ExactRows change;
    std::vector<Rational> diagonal;
    std::size_t positive=0,negative=0;
    std::size_t rank() const { return positive+negative; }
    long signature() const { return static_cast<long>(positive)-static_cast<long>(negative); }
};

void addAxis(Ring& ring,ExactRows& form,ExactRows& change,std::size_t target,std::size_t source,
             const Rational& scale) {
    for(std::size_t i=0;i<form.size();++i) {
        ring.context.tick(2);
        form[i][target]+=form[i][source]*scale;
        change[i][target]+=change[i][source]*scale;
        checkCoefficient(form[i][target]);
        checkCoefficient(change[i][target]);
    }
    for(std::size_t i=0;i<form.size();++i) {
        ring.context.tick();
        form[target][i]+=form[source][i]*scale;
        checkCoefficient(form[target][i]);
    }
}

Inertia inertia(Ring& ring,const ExactRows& original) {
    auto form=original;
    const auto size=form.size();
    Inertia result{ExactRows(size,std::vector<Rational>(size,0)),std::vector<Rational>(size,0)};
    for(std::size_t i=0;i<size;++i)result.change[i][i]=1;
    for(std::size_t at=0;at<size;++at) {
        auto pivot=at;
        while(pivot<size&&form[pivot][pivot]==0) {
            ring.context.tick();
            ++pivot;
        }
        if(pivot==size) {
            // A residual block with zero diagonal can still contain a hyperbolic plane.
            std::size_t partner=size;
            for(std::size_t i=at;i<size&&partner==size;++i)
                for(std::size_t j=i+1;j<size;++j) {
                    ring.context.tick();
                    if(form[i][j]!=0) { pivot=i; partner=j; break; }
                }
            if(partner==size)break;
            addAxis(ring,form,result.change,pivot,partner,1);
        }
        std::swap(form[at],form[pivot]);
        for(std::size_t i=0;i<size;++i) {
            std::swap(form[i][at],form[i][pivot]);
            std::swap(result.change[i][at],result.change[i][pivot]);
        }
        const Rational value=form[at][at];
        if(value==0)throw Error(4,"The exact trace congruence selected a zero pivot.");
        result.diagonal[at]=value;
        if(value>0)++result.positive;
        else ++result.negative;
        for(std::size_t j=at+1;j<size;++j)if(form[at][j]!=0) {
            const Rational factor=-form[at][j]/value;
            addAxis(ring,form,result.change,j,at,factor);
        }
    }

    if(exactKernel(ring,result.change,size).rank!=size)
        throw Error(4,"The exact trace congruence change of basis is singular.");
    ExactRows transformed(size,std::vector<Rational>(size,0));
    for(std::size_t i=0;i<size;++i)for(std::size_t j=0;j<size;++j)
        for(std::size_t k=0;k<size;++k) {
            ring.context.tick();
            transformed[i][j]+=original[i][k]*result.change[k][j];
            checkCoefficient(transformed[i][j]);
        }
    for(std::size_t i=0;i<size;++i)for(std::size_t j=0;j<size;++j) {
        Rational residual=i==j?-result.diagonal[i]:Rational(0);
        for(std::size_t k=0;k<size;++k) {
            ring.context.tick();
            residual+=result.change[k][i]*transformed[k][j];
            checkCoefficient(residual);
        }
        if(residual!=0)throw Error(4,"The exact trace signature congruence did not reconstruct the diagonal form.");
    }
    return result;
}

Json encodedMatrix(const ExactRows& rows) {
    auto entries=Json::array();
    for(const auto& row:rows)for(const auto& value:row)entries.push_back(value.str());
    return {{"entries",std::move(entries)},{"rows",rows.size()},{"columns",rows.empty()?0:rows.front().size()}};
}

Json certificate(const ExactRows& form,const Inertia& inertia) {
    auto diagonal=Json::array();
    for(const auto& entry:inertia.diagonal)diagonal.push_back(entry.str());
    return {{"form",encodedMatrix(form)},{"change",encodedMatrix(inertia.change)},{"diagonal",std::move(diagonal)}};
}

bool nilpotent(Ring& ring,const Groebner& basis,Polynomial representative,std::size_t power) {
    auto value=ring.constant(1);
    for(;power;power/=2) {
        if(power%2)value=ring.divide(ring.multiply(value,representative),basis.generators).remainder;
        if(power>1)representative=ring.divide(ring.multiply(representative,representative),basis.generators).remainder;
    }
    return value.empty();
}

void countSigns(Ring& ring,const Groebner& basis,TraceForm& trace,const Polynomial& weight,
                long realCount,Json& report) {
    const auto squared=ring.divide(ring.multiply(weight,weight),basis.generators).remainder;
    const auto form=trace.matrix(&weight),squareForm=trace.matrix(&squared);
    const auto signedInertia=inertia(ring,form),nonzeroInertia=inertia(ring,squareForm);
    const auto balance=signedInertia.signature(),nonzero=nonzeroInertia.signature();
    if(nonzero<0||nonzero>realCount||balance < -nonzero||balance>nonzero||(nonzero+balance)%2)
        throw Error(4,"Weighted trace signatures gave inconsistent exact sign counts.");
    report["has_sign_counts"]=1;
    report["positive_points"]=(nonzero+balance)/2;
    report["negative_points"]=(nonzero-balance)/2;
    report["zero_points"]=realCount-nonzero;
    report["sign_trace_certificate"]=certificate(form,signedInertia);
    report["nonzero_trace_certificate"]=certificate(squareForm,nonzeroInertia);
}

Json analyze(Ring& ring,const std::vector<Polynomial>& originals,const std::optional<Polynomial>& weight,
             std::vector<Polynomial>* certifiedBasis=nullptr) {
    const auto basis=groebner(ring,originals);
    auto report=status("exact_leading_ideal_checked","complete_within_stated_domain_or_search_class");
    report["representation"]="exact_finite_radical";
    report["variables"]=ring.ids;
    report["has_point_counts"]=0;
    report["has_sign_counts"]=0;
    for(std::size_t i=0;i<basis.generators.size();++i)if(constantPolynomial(basis.generators[i])) {
        report["outcome"]="unit_ideal";
        report["verification"]="exact_unit_ideal_checked";
        report["has_point_counts"]=1;
        report["quotient_dimension"]=0;
        report["radical_dimension"]=0;
        report["distinct_real_points"]=0;
        report["distinct_complex_points"]=0;
        report["distinct_nonreal_points"]=0;
        report["is_radical"]=1;
        report["entries"]=ring.sources({basis.generators[i]});
        report["rows"]=report["columns"]=1;
        report["unit_certificate"]=ring.sources(basis.certificates[i]);
        if(certifiedBasis)*certifiedBasis={basis.generators[i]};
        if(weight) {
            report["has_sign_counts"]=1;
            report["positive_points"]=report["negative_points"]=report["zero_points"]=0;
        }
        report["text"]="The input ideal contains one. Its affine zero set is empty.";
        return report;
    }

    const auto powers=leadingPurePowers(ring,basis);
    report["leading_pure_powers"]=powers;
    if(std::ranges::find(powers,0)!=powers.end()) {
        report["outcome"]="positive_dimensional";
        report["coverage"]="dimension_verified_only";
        report["text"]="A coordinate has no pure power in the leading ideal. The affine zero set has positive dimension.";
        return report;
    }
    const auto monomials=standardMonomials(ring,basis,powers);
    if(!monomials) {
        report["execution"]="partial";
        report["coverage"]="dimension_verified_only";
        report["outcome"]="finite_quotient_limit";
        report["text"]="The ideal is zero-dimensional. Its candidate monomials or quotient dimension exceed the trace-analysis cap.";
        return report;
    }

    TraceForm trace(ring,basis,*monomials);
    const auto form=trace.matrix();
    const auto signature=inertia(ring,form);
    const auto dimension=monomials->size(),rank=signature.rank();
    const auto realCount=signature.signature();
    if(!rank||realCount<0||static_cast<std::size_t>(realCount)>rank)
        throw Error(4,"The exact trace rank and signature do not describe a nonempty finite zero set.");
    std::vector<Polynomial> monomialBasis;
    for(const auto& monomial:*monomials) {
        auto term=ring.zero();
        ring.addTerm(term,monomial,1);
        monomialBasis.push_back(std::move(term));
    }
    std::vector<Polynomial> nilpotents;
    auto radicalInput=originals;
    for(std::size_t column=0;column<dimension;++column) {
        if(signature.diagonal[column]!=0)continue;
        auto representative=ring.zero();
        for(std::size_t row=0;row<dimension;++row)
            ring.addScaled(representative,monomialBasis[row],{},signature.change[row][column]);
        if(representative.empty()||!nilpotent(ring,basis,representative,dimension))
            throw Error(4,"A trace-kernel generator did not verify as nilpotent modulo the input ideal.");
        nilpotents.push_back(representative);
        radicalInput.push_back(std::move(representative));
    }

    auto radicalBasis=nilpotents.empty()?basis:groebner(ring,radicalInput);
    const auto radicalMonomials=standardMonomials(ring,radicalBasis,leadingPurePowers(ring,radicalBasis));
    if(!radicalMonomials||radicalMonomials->size()!=rank)
        throw Error(4,"The computed radical quotient dimension disagrees with the verified trace rank.");
    for(const auto& original:originals) {
        const auto division=ring.divide(original,radicalBasis.generators);
        if(!division.remainder.empty())
            throw Error(4,"The computed radical ideal does not contain an original generator.");
        verifyCombination(ring,original,division.remainder,radicalBasis.generators,division.quotients);
    }
    if(weight) {
        const auto reduced=ring.divide(*weight,basis.generators).remainder;
        countSigns(ring,basis,trace,reduced,realCount,report);
    }

    report["outcome"]="radical_certified";
    report["verification"]="exact_trace_and_radical_checked";
    report["evidence"]="exact_trace_and_radical_checked";
    report["quotient_dimension"]=dimension;
    report["radical_dimension"]=rank;
    report["has_point_counts"]=1;
    report["distinct_real_points"]=realCount;
    report["distinct_complex_points"]=rank;
    report["distinct_nonreal_points"]=rank-static_cast<std::size_t>(realCount);
    report["is_radical"]=nilpotents.empty()?1:0;
    report["entries"]=ring.sources(radicalBasis.generators);
    if(certifiedBasis)*certifiedBasis=radicalBasis.generators;
    report["rows"]=radicalBasis.generators.size();
    report["columns"]=1;
    report["quotient_basis"]=ring.sources(monomialBasis);
    report["nilpotent_generators"]=ring.sources(nilpotents);
    report["nilpotence_exponent"]=dimension;
    report["trace_certificate"]=certificate(form,signature);
    report["text"]="The radical basis, distinct point counts and trace congruence were verified over the rationals.";
    return report;
}

Json compute(Ring& ring,const Json& request) {
    if(ring.ids.size()>5||ring.order!=Order::lex||ring.context.complex()||ring.context.approximate())
        throw Error(1,"Finite radical analysis takes up to five exact rational polynomial coordinates in lex order.");
    const auto originals=ring.polynomials(request.at("entries"),8);
    std::optional<Polynomial> weight;
    if(request.contains("sign"))weight=ring.polynomial(request.at("sign").get<std::string>());
    if(ring.context.approximate()||!ring.context.conditions().empty())
        throw Error(1,"Finite radical analysis requires polynomial expressions with no unresolved source conditions.");
    return analyze(ring,originals,weight);
}
} // namespace zero_dimensional_radical
