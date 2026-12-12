#ifdef PENTA_HAVE_FLINT

namespace generic_primary {

using Coefficient=RationalFunction;
using FibrePolynomial=std::map<Monomial,Coefficient>;
using Matrix=quadratic_field::CertifiedMatrix<Coefficient>;
constexpr std::size_t wideVariableLimit=7;
constexpr unsigned wideFactorDegree=64;
constexpr std::size_t denseTraceLimit=16;

// The coefficient ring is a field already. Inverting a nonzero polynomial
// here must not impose a domain guard on the original, global decomposition.
struct Field : ParameterField {
    explicit Field(Ring& parameters):ParameterField{parameters} {}

    Coefficient reciprocal(const Coefficient& value) {
        const auto data=toFraction(value);
        if(data.numerator.empty())throw Error(4,"A generic fibre pivot was identically zero.");
        return fromFraction(canonicalRationalFunction(ring,{data.denominator,data.numerator}));
    }
};

struct Coordinates {
    std::vector<std::string> dependent,parameters;
    std::vector<std::string> order() const {
        auto result=dependent;
        result.insert(result.end(),parameters.begin(),parameters.end());
        return result;
    }
};

std::vector<Coordinates> independentCandidates(Ring& ring,const std::vector<Polynomial>& basis) {
    std::vector<unsigned> supports;
    const auto n=ring.ids.size();
    for(const auto& polynomial:basis) {
        unsigned mask=0;
        for(std::size_t i=0;i<n;++i)
            if(polynomial.rbegin()->first[i])mask|=1u<<i;
        supports.push_back(mask);
    }
    std::vector<Coordinates> candidates;
    for(unsigned mask=(1u<<n)-2u;mask;--mask) {
        ring.context.tick(supports.size()+1);
        if(std::ranges::any_of(supports,[&](auto head){return (head&mask)==head;}))continue;
        Coordinates candidate;
        for(std::size_t i=0;i<n;++i)
            (mask&(1u<<i)?candidate.parameters:candidate.dependent).push_back(ring.ids[i]);
        candidates.push_back(std::move(candidate));
    }
    std::stable_sort(candidates.begin(),candidates.end(),[](const auto& a,const auto& b) {
        return a.parameters.size()>b.parameters.size();
    });
    return candidates;
}

// Group a polynomial ordered in dependent/parameter blocks by its dependent
// exponents. The first block is lexicographically decisive, so the monic
// images of a block basis form a Gröbner basis over Q(parameters).
std::map<Monomial,Polynomial> collect(Ring& params,const Polynomial& polynomial,std::size_t dependent) {
    std::map<Monomial,Polynomial> out;
    for(const auto& [term,coefficient]:polynomial) {
        Monomial head{},tail{};
        std::copy_n(term.begin(),dependent,head.begin());
        std::copy_n(term.begin()+static_cast<std::ptrdiff_t>(dependent),params.ids.size(),tail.begin());
        auto at=out.try_emplace(head,params.zero()).first;
        params.addTerm(at->second,tail,coefficient);
    }
    return out;
}

Polynomial leadingProduct(Ring& block,Ring& params,const std::vector<Polynomial>& basis,std::size_t dependent) {
    std::set<Polynomial> initials;
    for(const auto& polynomial:basis) {
        auto parts=collect(params,polynomial,dependent);
        if(parts.rbegin()->first==Monomial{})
            throw Error(4,"A claimed nonzero generic fibre contains a parameter-only polynomial.");
        auto initial=params.monic(parts.rbegin()->second);
        if(!constantPolynomial(initial))initials.insert(std::move(initial));
    }
    auto product=params.constant(1);
    for(const auto& initial:initials) {
        const auto quotient=canonicalRationalFunction(params,{product,initial});
        product=params.multiply(product,quotient.denominator);
    }
    return transport(block,params,product);
}

class Quotient {
public:
    Field field;
    std::vector<FibrePolynomial> basis;
    std::vector<Monomial> standard;

    explicit Quotient(Ring& parameters):field(parameters) {}

    void add(FibrePolynomial& result,const Monomial& powers,const Coefficient& value) {
        field.ring.context.tick();
        if(value==Coefficient{})return;
        const auto at=result.try_emplace(powers).first;
        at->second=field.add(at->second,value);
        if(at->second==Coefficient{})result.erase(at);
        if(result.size()>maxTerms)throw Error(7,"A generic normal form exceeded its sparse term allowance.");
    }

    FibrePolynomial normal(FibrePolynomial pending) {
        FibrePolynomial result;
        while(!pending.empty()) {
            field.ring.context.tick(basis.size()+1);
            const auto& [head,coefficient]=*pending.rbegin();
            const auto divisor=std::ranges::find_if(basis,[&](const auto& polynomial) {
                return divides(polynomial.rbegin()->first,head);
            });
            if(divisor==basis.end()) {
                result.insert(pending.extract(head));
                continue;
            }
            const auto exponent=quotientMonomial(head,divisor->rbegin()->first);
            const auto scale=field.negate(coefficient);
            for(const auto& [term,value]:*divisor)
                add(pending,productMonomial(term,exponent),field.multiply(value,scale));
        }
        return result;
    }

    FibrePolynomial multiply(const FibrePolynomial& left,const FibrePolynomial& right) {
        FibrePolynomial product;
        for(const auto& [a,x]:left)for(const auto& [b,y]:right)
            add(product,productMonomial(a,b),field.multiply(x,y));
        return normal(std::move(product));
    }

    FibrePolynomial monomialPower(const Monomial& powers) const {
        return {{powers,Coefficient{1}}};
    }

    Matrix traceForm() {
        Matrix trace(standard.size(),standard.size());
        std::map<Monomial,Coefficient> traces;
        for(std::size_t row=0;row<standard.size();++row)
            for(std::size_t column=row;column<standard.size();++column) {
                const auto term=productMonomial(standard[row],standard[column]);
                const auto [at,fresh]=traces.try_emplace(term);
                if(fresh)for(const auto& v:standard) {
                    const auto image=normal(monomialPower(productMonomial(term,v)));
                    if(const auto entry=image.find(v);entry!=image.end())
                        at->second=field.add(at->second,entry->second);
                }
                trace(row,column)=trace(column,row)=at->second;
            }
        if(trace(0,0)!=Coefficient{Rational(standard.size())})
            throw Error(4,"The generic multiplication trace did not recover the quotient dimension.");
        return trace;
    }

    FibrePolynomial minimalPolynomial(const FibrePolynomial& linear) {
        const auto n=standard.size();
        Matrix krylov(n,n+1);
        auto power=monomialPower({});
        for(std::size_t column=0;column<=n;++column) {
            for(const auto& [term,value]:power) {
                const auto at=std::find(standard.begin(),standard.end(),term);
                if(at==standard.end())throw Error(4,"A generic Krylov vector escaped its standard basis.");
                krylov(static_cast<std::size_t>(at-standard.begin()),column)=value;
            }
            if(column<n)power=multiply(power,linear);
        }
        const auto reduced=quadratic_field::exactReduce(field,krylov);
        quadratic_field::checkReduction(field,krylov,reduced);
        const auto kernel=quadratic_field::exactRightKernel(field,reduced);
        FibrePolynomial minimum;
        for(std::size_t exponent=0;exponent<=n;++exponent) {
            Monomial powerOfT{};
            powerOfT[0]=static_cast<std::uint8_t>(exponent);
            add(minimum,powerOfT,kernel(exponent,0));
        }
        verifyRelation(minimum,linear);
        return minimum;
    }

    FibrePolynomial sparseMinimalPolynomial(const FibrePolynomial& linear) {
        // Each pivot pairs a reduced quotient element with the same
        // linear combination of powers of the prospective primitive.
        struct Pivot {
            FibrePolynomial image, relation;
        };
        std::map<Monomial,Pivot> pivots;
        const auto n=standard.size();
        auto power=monomialPower({});
        for(std::size_t exponent=0;exponent<=n;++exponent) {
            Monomial powerOfT{};
            powerOfT[0]=static_cast<std::uint8_t>(exponent);
            auto relation=monomialPower(powerOfT);
            auto remainder=power;
            while(!remainder.empty()) {
                const auto head=remainder.rbegin()->first;
                const auto pivot=pivots.find(head);
                if(pivot==pivots.end())break;
                const auto scale=field.negate(remainder.rbegin()->second);
                for(const auto& [term,value]:pivot->second.image)
                    add(remainder,term,field.multiply(value,scale));
                for(const auto& [term,value]:pivot->second.relation)
                    add(relation,term,field.multiply(value,scale));
            }
            if(remainder.empty()) {
                // The first exact dependence gives the minimal polynomial even when the powers do not span A.
                verifyRelation(relation,linear);
                if(relation.rbegin()->first!=powerOfT)
                    throw Error(4,"The generic cyclic relation has the wrong degree.");
                return relation;
            }
            const auto head=remainder.rbegin()->first;
            if(exponent==n||std::find(standard.begin(),standard.end(),head)==standard.end())
                throw Error(4,"A generic cyclic Krylov pivot escaped its standard basis.");
            const auto scale=field.reciprocal(remainder.rbegin()->second);
            for(auto& [term,value]:remainder) {
                (void)term;
                value=field.multiply(value,scale);
            }
            for(auto& [term,value]:relation) {
                (void)term;
                value=field.multiply(value,scale);
            }
            pivots.emplace(head,Pivot{std::move(remainder),std::move(relation)});
            power=multiply(power,linear);
        }
        throw Error(4,"The generic sparse Krylov search did not terminate.");
    }

    FibrePolynomial evaluate(const FibrePolynomial& polynomial,const FibrePolynomial& element) {
        FibrePolynomial evaluated;
        if(polynomial.empty())return evaluated;
        for(unsigned exponent=polynomial.rbegin()->first[0]+1;exponent>0;--exponent) {
            evaluated=multiply(evaluated,element);
            Monomial term{};
            term[0]=static_cast<std::uint8_t>(exponent-1);
            if(const auto at=polynomial.find(term);at!=polynomial.end())add(evaluated,{},at->second);
        }
        return evaluated;
    }

    FibrePolynomial squareFreePart(const FibrePolynomial& polynomial) {
        const auto repeated=univariateGcd(polynomial,univariateDerivative(polynomial));
        auto [squareFree,remainder]=univariateDivide(polynomial,repeated);
        const auto check=univariateGcd(squareFree,univariateDerivative(squareFree));
        if(!remainder.empty()||squareFree.empty()||squareFree.rbegin()->second!=Coefficient{1}||
           check!=monomialPower({}))
            throw Error(4,"A generic coordinate square-free relation failed exact verification.");
        return squareFree;
    }

    unsigned verifiedMultiplicityBound(FibrePolynomial annihilator,const FibrePolynomial& squareFree) {
        unsigned exponent=0;
        while(annihilator!=monomialPower({})) {
            const auto common=univariateGcd(annihilator,squareFree);
            if(common==monomialPower({}))
                throw Error(4,"A square-free relation lost a factor of its original annihilator.");
            auto [quotient,remainder]=univariateDivide(std::move(annihilator),common);
            if(!remainder.empty())
                throw Error(4,"A square-free multiplicity step failed exact division.");
            annihilator=std::move(quotient);
            ++exponent;
        }
        return exponent;
    }

    bool nilpotent(const FibrePolynomial& element) {
        auto base=element;
        auto power=monomialPower({});
        for(auto exponent=standard.size();exponent;exponent/=2) {
            if(exponent%2)power=multiply(power,base);
            if(power.empty())return true;
            if(exponent>1)base=multiply(base,base);
        }
        return false;
    }

private:
    FibrePolynomial univariateDerivative(const FibrePolynomial& polynomial) {
        FibrePolynomial derivative;
        for(const auto& [term,coefficient]:polynomial) {
            if(!term[0])continue;
            auto lower=term;
            --lower[0];
            add(derivative,lower,field.multiply(coefficient,Coefficient{Rational(term[0])}));
        }
        return derivative;
    }

    std::pair<FibrePolynomial,FibrePolynomial> univariateDivide(FibrePolynomial dividend,
                                                               const FibrePolynomial& divisor) {
        if(divisor.empty())throw Error(4,"A generic univariate divisor was zero.");
        FibrePolynomial quotient;
        const auto divisorDegree=divisor.rbegin()->first[0];
        const auto inverse=field.reciprocal(divisor.rbegin()->second);
        while(!dividend.empty()&&dividend.rbegin()->first[0]>=divisorDegree) {
            const auto degree=dividend.rbegin()->first[0];
            const auto scale=field.multiply(dividend.rbegin()->second,inverse);
            Monomial shift{};
            shift[0]=static_cast<std::uint8_t>(degree-divisorDegree);
            add(quotient,shift,scale);
            const auto subtract=field.negate(scale);
            for(const auto& [term,coefficient]:divisor)
                add(dividend,productMonomial(term,shift),field.multiply(coefficient,subtract));
            if(!dividend.empty()&&dividend.rbegin()->first[0]>=degree)
                throw Error(4,"A generic univariate remainder failed to reduce its degree.");
        }
        return {std::move(quotient),std::move(dividend)};
    }

    FibrePolynomial univariateGcd(FibrePolynomial left,FibrePolynomial right) {
        while(!right.empty()) {
            auto remainder=univariateDivide(std::move(left),right).second;
            left=std::move(right);
            right=std::move(remainder);
        }
        if(left.empty())throw Error(4,"A generic univariate GCD was zero.");
        const auto scale=field.reciprocal(left.rbegin()->second);
        for(auto& term:left)term.second=field.multiply(term.second,scale);
        return left;
    }

    void verifyRelation(const FibrePolynomial& minimum,const FibrePolynomial& linear) {
        if(minimum.empty()||minimum.rbegin()->first[0]==0||minimum.rbegin()->second!=Coefficient{1})
            throw Error(4,"The generic minimal polynomial is missing its monic Krylov relation.");
        if(!evaluate(minimum,linear).empty())
            throw Error(4,"The generic minimal polynomial failed exact substitution.");
    }
};

bool makeQuotient(Ring& block,Quotient& quotient,const std::vector<Polynomial>& basis,
                 const Coordinates& coordinates,std::size_t dimensionLimit) {
    const auto n=coordinates.dependent.size();
    Groebner heads;
    Ring variables(block.context,{{"variables",coordinates.dependent}});
    for(const auto& polynomial:basis) {
        const auto coefficients=collect(quotient.field.ring,polynomial,n);
        const auto& [head,initial]=*coefficients.rbegin();
        if(head==Monomial{})return false;
        heads.generators.push_back(monomial(variables,head));
        FibrePolynomial monic;
        const auto inverse=quotient.field.reciprocal(quotient.field.fromFraction(
            {initial,quotient.field.ring.constant(1)}));
        for(const auto& [exponent,value]:coefficients) {
            const auto coefficient=quotient.field.fromFraction({value,quotient.field.ring.constant(1)});
            quotient.add(monic,exponent,quotient.field.multiply(coefficient,inverse));
        }
        if(monic.rbegin()->first!=head||monic.rbegin()->second!=Coefficient{1})
            throw Error(4,"A block Gröbner generator was not normalized over the generic field.");
        quotient.basis.push_back(std::move(monic));
    }
    const auto powers=zero_dimensional_radical::leadingPurePowers(variables,heads);
    auto standard=zero_dimensional_radical::standardMonomials(variables,heads,powers,dimensionLimit);
    if(!standard||standard->empty())return false;
    quotient.standard=std::move(*standard);
    return true;
}

Polynomial clearDenominators(Ring& target,Field& field,const FibrePolynomial& polynomial) {
    auto common=field.ring.constant(1);
    for(const auto& [term,coefficient]:polynomial) {
        (void)term;
        if(!coefficient.fraction)continue;
        const auto part=canonicalRationalFunction(field.ring,{common,coefficient.fraction->denominator});
        common=field.ring.multiply(common,part.denominator);
    }
    auto lifted=target.zero();
    for(const auto& [term,coefficient]:polynomial) {
        const auto [numerator,denominator]=field.toFraction(coefficient);
        const auto weighted=field.ring.multiply(numerator,field.ring.exactQuotient(common,denominator));
        target.addScaled(lifted,transport(target,field.ring,weighted),term,1);
    }
    return target.monic(lifted);
}

Polynomial evaluateFactor(Ring& block,Ring& univariate,const Polynomial& factor,const Polynomial& linear) {
    auto result=block.zero();
    for(const auto& [powers,coefficient]:factor) {
        auto parameters=powers;
        parameters[0]=0;
        auto term=univariate.zero();
        univariate.addTerm(term,parameters,coefficient);
        block.addScaled(result,block.multiply(transport(block,univariate,term),block.power(linear,powers[0])),{},1);
    }
    return result;
}

std::vector<Polynomial> contract(Ring& block,Ring& params,const std::vector<Polynomial>& generators,
                                std::size_t dependent) {
    const auto basis=compactBasis(block,groebner(block,generators).generators);
    const auto product=leadingProduct(block,params,basis,dependent);
    return saturation(block,basis,product);
}

// In characteristic zero the trace kernel is the nilradical. Verify
// nilpotence directly before using it to construct the prime contractions.
std::vector<Polynomial> traceNilradical(Ring& block,Quotient& quotient,const Matrix& kernel) {
    auto& field=quotient.field;
    std::vector<Polynomial> nilradical;
    for(std::size_t column=0;column<kernel.columns;++column) {
        FibrePolynomial element;
        for(std::size_t row=0;row<kernel.rows;++row)
            quotient.add(element,quotient.standard[row],kernel(row,column));
        auto power=element;
        for(std::size_t exponent=1;exponent<quotient.standard.size()&&!power.empty();++exponent)
            power=quotient.multiply(power,element);
        if(!power.empty())throw Error(4,"A generic trace-kernel representative is not nilpotent.");
        nilradical.push_back(clearDenominators(block,field,element));
    }
    return nilradical;
}

struct SparseRadical {
    std::vector<FibrePolynomial> generators;
    std::size_t dimension;
};

SparseRadical coordinateRadical(Quotient& quotient,std::size_t dependent) {
    std::vector<FibrePolynomial> coordinates,generators;
    for(std::size_t axis=0;axis<dependent;++axis) {
        Monomial exponent{};
        exponent[axis]=1;
        auto variable=quotient.monomialPower(exponent);
        auto relation=quotient.sparseMinimalPolynomial(variable);
        auto residue=quotient.evaluate(quotient.squareFreePart(relation),variable);
        if(!residue.empty()) {
            if(!quotient.nilpotent(residue))
                throw Error(4,"A square-free coordinate relation did not give a nilpotent element.");
            generators.push_back(std::move(residue));
        }
        coordinates.push_back(std::move(variable));
    }

    // The quotient by these generators is an image of the tensor product of
    // the finite square-free coordinate algebras, hence reduced in characteristic zero.
    // Their ideal is therefore exactly the nilradical. Close their span under
    // coordinate multiplication to compute its dimension without a trace matrix.
    std::map<Monomial,FibrePolynomial> pivots;
    std::vector<Monomial> pending;
    const auto reduce=[&](FibrePolynomial image) {
        while(!image.empty()) {
            const auto pivot=pivots.find(image.rbegin()->first);
            if(pivot==pivots.end())break;
            const auto scale=quotient.field.negate(image.rbegin()->second);
            for(const auto& [term,value]:pivot->second)
                quotient.add(image,term,quotient.field.multiply(value,scale));
        }
        return image;
    };
    const auto insert=[&](FibrePolynomial image) {
        auto remainder=reduce(std::move(image));
        if(remainder.empty())return;
        const auto head=remainder.rbegin()->first;
        if(pivots.size()+1>=quotient.standard.size()||
           std::find(quotient.standard.begin(),quotient.standard.end(),head)==quotient.standard.end())
            throw Error(4,"The generic radical basis exceeded its proper quotient dimension.");
        const auto scale=quotient.field.reciprocal(remainder.rbegin()->second);
        for(auto& term:remainder)term.second=quotient.field.multiply(term.second,scale);
        pivots.emplace(head,std::move(remainder));
        pending.push_back(head);
    };
    for(const auto& generator:generators)insert(generator);
    for(std::size_t index=0;index<pending.size();++index) {
        // std::map insertion leaves the references to existing pivots valid.
        const auto& pivot=pivots.at(pending[index]);
        for(const auto& variable:coordinates)insert(quotient.multiply(pivot,variable));
    }

    for(const auto& generator:generators)
        if(!reduce(generator).empty())throw Error(4,"The sparse radical basis lost a coordinate relation.");
    for(const auto& [head,pivot]:pivots) {
        (void)head;
        for(const auto& variable:coordinates)
            if(!reduce(quotient.multiply(pivot,variable)).empty())
                throw Error(4,"The sparse radical basis failed closure under coordinate multiplication.");
    }
    return {std::move(generators),quotient.standard.size()-pivots.size()};
}

std::size_t contractionDimension(Ring& block,Ring& parameters,const Coordinates& coordinates,
                                 const std::vector<Polynomial>& contraction,std::size_t limit) {
    Quotient component(parameters);
    if(!makeQuotient(block,component,contraction,coordinates,limit))
        throw Error(4,"A generic contracted component did not recover a finite basis.");
    return component.standard.size();
}

Decomposition decomposeExceptional(Ring& ambient,const std::vector<Polynomial>& closed,
                                   std::size_t trials,PositiveSearch& search) {
    try {
        return decompose(ambient,closed,trials,search);
    } catch(const Error& failure) {
        if(failure.status!=7)throw;
        ambient.context.tick();
        auto result=partial("resource_limit","The exceptional closed ideal reached a local exact resource bound.");
        result.details["unresolved_ideal"]=ambient.sources(closed);
        result.details["resource_diagnostic"]=failure.what();
        return result;
    }
}

#include "symbolic_generic_principal_fibre.inc"
#include "symbolic_generic_reduced_fibre.inc"

// A large generic fibre can be split before forming its multiplication
// matrices. The coordinate annihilator lies in the original ideal by
// exact elimination. Factoring it identifies potential zero divisors.
// Every split is verified in the ambient polynomial ring, including
// components over exceptional parameter loci.
std::optional<Decomposition> splitOversizedCoordinateFibre(Ring& ambient,const std::vector<Polynomial>& basis,
    Ring& block,Ring& parameters,const std::vector<Polynomial>& generators,
    const Coordinates& coordinates,std::size_t trials,PositiveSearch& search) {
    const auto dependent=coordinates.dependent.size();
    const auto dimension=genericDimension(block,parameters,generators,dependent);
    if(!dimension||*dimension<=fullFibreEnumerationLimit)return {};
    std::optional<Decomposition> best;
    for(std::size_t axis=0;axis<dependent;++axis) {
        try {
            const auto relation=coordinateAnnihilator(block,generators,coordinates,axis);
            if(!relation)continue;
            if(!inIdeal(block,*relation,generators))
                throw Error(4,"A generic coordinate splitting equation failed exact ideal membership.");
            auto names=coordinates.parameters;
            names.insert(names.begin(),coordinates.dependent[axis]);
            Ring univariate(ambient.context,{{"variables",names}});
            const auto equation=univariate.monic(transport(univariate,block,*relation));
            requireBoundedFactorInput(univariate,equation,wideVariableLimit,wideFactorDegree);
            auto factors=factorWithFlint(univariate,equation,false,wideFactorDegree);
            auto reconstructed=univariate.constant(1);
            for(const auto& factor:factors)
                reconstructed=univariate.multiply(reconstructed,univariate.power(factor.value,factor.multiplicity));
            if(reconstructed!=equation)
                throw Error(4,"A generic coordinate factorization failed exact reconstruction.");
            std::erase_if(factors,[](const auto& factor){return !usesCoordinate(factor.value,0);});
            if(factors.size()<2)continue;
            std::ranges::sort(factors,[](const auto& a,const auto& b){return a.value<b.value;});

            for(const auto& factor:factors) {
                if(!search.take())return best;
                const auto separator=transport(ambient,univariate,factor.value);
                const auto split=partition(ambient,basis,separator);
                if(!split||!split->exponent)continue;
                auto open=decomposeExceptional(ambient,split->open,trials,search);
                auto closed=decomposeExceptional(ambient,split->closed,trials,search);
                auto result=combinePartition(ambient,basis,separator,*split,std::move(open),std::move(closed),
                                             "generic_coordinate_factor_split");
                result.details.update(Json{{"generic_parameter_coordinates",coordinates.parameters},
                    {"generic_dependent_coordinates",coordinates.dependent},{"generic_dimension",*dimension},
                    {"generic_coefficient_field","Q(parameters)"},{"generic_certificate","coordinate_elimination_factor_split"},
                    {"generic_split_coordinate",coordinates.dependent[axis]},
                    {"generic_coordinate_annihilator",block.source(*relation)}});
                if(result.complete)return result;
                if(!best||result.components.size()>best->components.size())best=std::move(result);
            }
        } catch(const Error& failure) {
            if(failure.status!=7)throw;
            ambient.context.tick();
        }
    }
    return best;
}

std::optional<Decomposition> resolve(Ring& ambient,const std::vector<Polynomial>& basis,
        const Coordinates& coordinates,std::size_t trials,PositiveSearch& search) {
    Ring block(ambient.context,{{"variables",coordinates.order()}});
    Ring parameters(ambient.context,{{"variables",coordinates.parameters}});
    const auto generators=compactBasis(block,groebner(block,transport(block,ambient,basis)).generators);
    if(coordinates.dependent.size()==1&&!generators.empty()) {
        unsigned degree=maxDegree+1;
        for(const auto& value:generators)degree=std::min(degree,static_cast<unsigned>(value.rbegin()->first[0]));
        if(degree==0)return {};
        if(degree>search.maxFibreDimension||coordinates.parameters.size()>3)
            return resolvePrincipalFibre(ambient,basis,block,parameters,generators,coordinates,trials,search);
    }
    Quotient quotient(parameters);
    std::optional<ReducedFibre> reduced;
    if(!makeQuotient(block,quotient,generators,coordinates,search.maxFibreDimension)) {
        if(coordinates.dependent.size()<2)return {};
        bool reducedUsable=false;
        try {
            reduced=constructReducedFibre(block,parameters,coordinates,generators);
            if(reduced) {
                quotient.basis.clear();
                quotient.standard.clear();
                reducedUsable=makeQuotient(block,quotient,reduced->generators,coordinates,search.maxFibreDimension);
            }
        } catch(const Error& failure) {
            if(failure.status!=7)throw;
            ambient.context.tick();
        }
        if(!reducedUsable)
            return splitOversizedCoordinateFibre(ambient,basis,block,parameters,generators,coordinates,trials,search);
        if(quotient.standard.size()>reduced->originalDimension)
            throw Error(4,"The reduced generic fibre increased the quotient dimension.");
    }
    const auto& fibreGenerators=reduced?reduced->generators:generators;

    auto& field=quotient.field;
    const bool sparse=quotient.standard.size()>denseTraceLimit;
    bool cyclic=false;
    std::size_t radicalDimension=0;
    std::optional<SparseRadical> sparseRadical;
    Matrix nilpotentKernel(0,0);
    if(!sparse) {
        const auto trace=quotient.traceForm();
        const auto reduction=quadratic_field::exactReduce(field,trace);
        quadratic_field::checkReduction(field,trace,reduction);
        radicalDimension=reduction.pivots.size();
        if(radicalDimension==0)
            throw Error(4,"A nonzero generic algebra has zero trace rank in characteristic zero.");
        nilpotentKernel=quadratic_field::exactRightKernel(field,reduction);
    }

    std::string auxiliary="penta_fibre_primitive";
    while(std::find(ambient.ids.begin(),ambient.ids.end(),auxiliary)!=ambient.ids.end())auxiliary+="_";
    auto variableNames=coordinates.parameters;
    variableNames.insert(variableNames.begin(),auxiliary);
    Ring univariate(ambient.context,{{"variables",variableNames}});

    std::vector<PolynomialFactor> accepted;
    auto linear=block.zero(),cleared=univariate.zero();
    std::size_t trial=0;
    for(;trial<trials;++trial) {
        const auto magnitude=static_cast<long>((trial+1)/2);
        const auto coefficient=trial%2?magnitude:-magnitude;
        FibrePolynomial genericLinear;
        linear=block.zero();
        Rational weight=1;
        for(std::size_t axis=0;axis<coordinates.dependent.size();++axis) {
            Monomial power{};
            power[axis]=1;
            quotient.add(genericLinear,power,Coefficient{weight});
            block.addTerm(linear,power,weight);
            weight*=coefficient;
        }
        const auto relation=sparse?quotient.sparseMinimalPolynomial(genericLinear):
            quotient.minimalPolynomial(genericLinear);
        cyclic=sparse&&relation.rbegin()->first[0]==quotient.standard.size();
        if(sparse&&!cyclic) {
            if(!sparseRadical) {
                sparseRadical=coordinateRadical(quotient,coordinates.dependent.size());
                radicalDimension=sparseRadical->dimension;
            }
            const auto reducedRelation=quotient.squareFreePart(relation);
            if(reducedRelation.rbegin()->first[0]!=radicalDimension)continue;
        }
        cleared=clearDenominators(univariate,field,relation);
        requireBoundedFactorInput(univariate,cleared,wideVariableLimit,wideFactorDegree);
        auto factors=factorWithFlint(univariate,cleared,false,wideFactorDegree);
        std::sort(factors.begin(),factors.end(),[](const auto& a,const auto& b){return a.value<b.value;});
        if(std::adjacent_find(factors.begin(),factors.end(),[](const auto& a,const auto& b) {
            return a.value==b.value;
        })!=factors.end())
            throw Error(4,"The generic factorization repeated a normalized factor.");
        auto reconstructed=univariate.constant(1);
        std::vector<PolynomialFactor> fibreFactors;
        std::size_t squareFreeDegree=0;
        for(const auto& factor:factors) {
            auto power=univariate.power(factor.value,factor.multiplicity);
            reconstructed=univariate.multiply(reconstructed,power);
            if(const auto degreeInT=factor.value.rbegin()->first[0];degreeInT) {
                squareFreeDegree+=degreeInT;
                fibreFactors.push_back(factor);
            }
        }
        if(reconstructed!=cleared)
            throw Error(4,"The generic minimal polynomial factor product failed reconstruction.");
        if(sparse&&!cyclic&&squareFreeDegree!=radicalDimension)
            throw Error(4,"The factored sparse relation failed its checked square-free degree.");
        if(cyclic||squareFreeDegree==radicalDimension) {
            radicalDimension=squareFreeDegree;
            accepted=std::move(fibreFactors);
            break;
        }
    }
    if(accepted.empty())return {};

    // In a cyclic quotient K[T]/(m), a factor f already generates its prime.
    // Otherwise the generators of the nilradical must be included explicitly.
    std::vector<Polynomial> nilradical;
    if(!sparse)
        nilradical=traceNilradical(block,quotient,nilpotentKernel);
    else if(!cyclic)
        for(const auto& generator:sparseRadical->generators)
            nilradical.push_back(clearDenominators(block,field,generator));

    const auto dimension=coordinates.dependent.size();
    const bool checkComponentDimensions=reduced||(sparse&&!cyclic);
    Decomposition open;
    auto degrees=Json::array(),exponents=Json::array();
    auto componentDimensions=Json::array(),componentLengths=Json::array();
    const auto originalDimension=reduced?reduced->originalDimension:quotient.standard.size();
    std::uint64_t totalComponentDimension=0;
    std::vector<Polynomial> separators;
    for(const auto& factor:accepted)
        separators.push_back(evaluateFactor(block,univariate,factor.value,linear));
    if(reduced&&(radicalDimension!=quotient.standard.size()||
        std::ranges::any_of(accepted,[](const auto& factor){return factor.multiplicity!=1;})))
        throw Error(4,"The certified reduced generic fibre produced a repeated factor.");
    std::vector<std::vector<Polynomial>> reducedPrimes;
    if(reduced)for(const auto& separator:separators) {
        auto prime=fibreGenerators;
        prime.push_back(separator);
        reducedPrimes.push_back(contract(block,parameters,prime,dimension));
    }
    auto selectedSeparators=Json::array();
    for(std::size_t i=0;i<accepted.size();++i) {
        const auto& factor=accepted[i];
        const auto& polynomial=separators[i];
        auto primary=generators,prime=fibreGenerators;
        if(reduced) {
            // This separator vanishes on the target residue field but is a
            // unit on every other local algebra. Raise it to the verified
            // uniform nilpotence bound to retain the entire target algebra.
            const auto& small=selectSmallSeparator(block,reducedPrimes,i,polynomial);
            if(separators.size()>1)primary.push_back(block.power(small,reduced->nilpotencePower));
            selectedSeparators.push_back(block.source(small));
        } else {
            primary.push_back(block.power(polynomial,factor.multiplicity));
            prime.insert(prime.end(),nilradical.begin(),nilradical.end());
            prime.push_back(polynomial);
        }
        auto primaryContraction=contract(block,parameters,primary,dimension);
        auto primeContraction=reduced?reducedPrimes[i]:contract(block,parameters,prime,dimension);
        if(unitIdeal(primaryContraction)||unitIdeal(primeContraction)||
           !containsIdeal(block,primeContraction,primaryContraction))
            throw Error(4,"The generic primary contraction or its radical failed verification.");
        const auto residueDegree=factor.value.rbegin()->first[0];
        if(checkComponentDimensions) {
            const auto primeSize=contractionDimension(block,parameters,coordinates,primeContraction,radicalDimension);
            const auto primarySize=reduced?genericDimension(block,parameters,primaryContraction,dimension).value_or(0):
                contractionDimension(block,parameters,coordinates,primaryContraction,quotient.standard.size());
            if(primeSize!=residueDegree||primarySize<primeSize||primarySize%primeSize)
                throw Error(4,"A generic component failed its residue degree or local length check.");
            componentDimensions.push_back(primarySize);
            componentLengths.push_back(primarySize/primeSize);
            totalComponentDimension+=primarySize;
        }
        open.components.push_back({transport(ambient,block,primaryContraction),
                                   transport(ambient,block,primeContraction)});
        degrees.push_back(residueDegree);
        exponents.push_back(factor.multiplicity);
    }
    if(checkComponentDimensions&&totalComponentDimension!=originalDimension)
        throw Error(4,"The generic component dimensions did not recover the input quotient.");
    const auto separator=transport(ambient,block,leadingProduct(block,parameters,generators,dimension));
    const auto split=partition(ambient,basis,separator);
    if(!split)return {};
    if(reduced) {
        // The residue factors are pairwise coprime and the lifted quotients
        // exhaust the original dimension, so the Chinese remainder map is an
        // isomorphism over the fraction field. Taking contractions preserves
        // that intersection. The exceptional split below was checked over Q.
        const auto localizedInput=transport(block,ambient,split->open);
        for(const auto& component:open.components)
            if(!containsIdeal(block,transport(block,ambient,component.primary),localizedInput))
                throw Error(4,"A generic contraction failed to contain the saturated input ideal.");
    } else if(split->exponent)verifyPrimaryIntersection(ambient,split->open,open.components);
    Decomposition closed;
    if(split->exponent)closed=decomposeExceptional(ambient,split->closed,trials,search);
    auto result=combinePartition(ambient,basis,separator,*split,std::move(open),std::move(closed),
                                 "generic_fibre_primary_decomposition",reduced.has_value());
    result.details.update(Json{{"generic_parameter_coordinates",coordinates.parameters},
        {"generic_dependent_coordinates",coordinates.dependent},{"generic_dimension",originalDimension},
        {"generic_radical_dimension",radicalDimension},{"generic_coefficient_field","Q(parameters)"},
        {"generic_certificate",reduced?"square_free_elimination_and_saturation":
            !sparse?"dense_trace_form":cyclic?"cyclic_krylov_basis":"sparse_coordinate_radical"},
        {"generic_residue_degrees",std::move(degrees)},{"generic_factor_exponents",std::move(exponents)},
        {"generic_minimal_polynomial",univariate.source(cleared)},
        {"generic_primitive_variable",auxiliary},{"generic_primitive_element",block.source(linear)}});
    if(checkComponentDimensions) {
        result.details["generic_nilradical_generators"]=block.sources(nilradical);
        result.details["generic_component_dimensions"]=std::move(componentDimensions);
        result.details["generic_component_lengths"]=std::move(componentLengths);
    }
    if(reduced)result.details.update(Json{
        {"generic_coordinate_annihilators",std::move(reduced->coordinateEvidence)},
        {"generic_nilpotence_bound",reduced->nilpotencePower},
        {"generic_local_separators",std::move(selectedSeparators)}});
    if(result.complete)result.text="Primary fibres over rational functions and their exceptional branches were verified by exact intersection.";
    return result;
}

std::optional<Decomposition> choose(Ring& ring,const std::vector<Polynomial>& basis,
                                     std::size_t trials,PositiveSearch& search) {
    std::optional<Decomposition> best;
    std::size_t tried=0;
    auto limits=Json::array();
    for(const auto& candidate:independentCandidates(ring,basis)) {
        if(tried==search.maxProjections||!search.take())break;
        ++tried;
        std::optional<Decomposition> result;
        try {
            result=resolve(ring,basis,candidate,trials,search);
        } catch(const Error& failure) {
            if(failure.status!=7)throw;
            ring.context.tick();
            limits.push_back({{"parameters",candidate.parameters},{"reason",failure.what()}});
            continue;
        }
        if(!result)continue;
        if(result->complete) {
            best=std::move(result);
            break;
        }
        if(!best||result->components.size()>best->components.size())best=std::move(result);
    }
    if(!best&&!limits.empty()) {
        best=partial("positive_dimensional_unresolved","Some generic coordinate choices exceeded local exact resource bounds.");
        best->method="generic_fibre_projection_search";
        best->details["unresolved_ideal"]=ring.sources(basis);
    }
    if(best) {
        best->details["generic_projections_tried"]=tried;
        best->details["generic_resource_limited_projections"]=std::move(limits);
    }
    return best;
}

} // namespace generic_primary

#endif
