// Exact two-variable projection and lifting after the FLINT polynomial helpers.
namespace feasibility::bivariate {
#ifdef PENTA_HAVE_FLINT
namespace {
constexpr unsigned inputDegree=6;
constexpr std::size_t maxFactors=10,maxInputs=24,maxCells=512;
constexpr slong maxRootDegree=32,maxEvaluationDegree=64,maxHeightBits=4096;

struct LocalLimit {};

struct Real {
    qqbar_t value;
    Real() { qqbar_init(value); }
    explicit Real(qqbar_srcptr source):Real() { qqbar_set(value,source); }
    Real(const Real& source):Real(source.value) {}
    Real(Real&& source) noexcept:Real() { qqbar_swap(value,source.value); }
    Real& operator=(Real source) noexcept { qqbar_swap(value,source.value); return *this; }
    ~Real() { qqbar_clear(value); }
};

struct ExactFraction {
    fmpq_t value;
    ExactFraction() { fmpq_init(value); }
    ~ExactFraction() { fmpq_clear(value); }
    ExactFraction(const ExactFraction&)=delete;
    ExactFraction& operator=(const ExactFraction&)=delete;

    void set(const Rational& rational) {
        if(fmpq_set_str(value,rational.str().c_str(),10)!=0)
            throw Error(4,"Could not transfer an exact CAD coordinate to FLINT.");
    }
    Rational rational() const {
        const std::unique_ptr<char,decltype(&flint_free)> text(fmpq_get_str(nullptr,10,value),&flint_free);
        return Rational(text.get());
    }
};

struct RationalPolynomial {
    fmpq_poly_t value;
    RationalPolynomial() { fmpq_poly_init(value); }
    ~RationalPolynomial() { fmpq_poly_clear(value); }
    RationalPolynomial(const RationalPolynomial&)=delete;
    RationalPolynomial& operator=(const RationalPolynomial&)=delete;
};

struct Reals {
    const slong count;
    qqbar_ptr data;
    explicit Reals(slong n):count(n),data(_qqbar_vec_init(n)) {}
    ~Reals() { _qqbar_vec_clear(data,count); }
    Reals(const Reals&)=delete;
    Reals& operator=(const Reals&)=delete;
};

Real fromRational(const Rational& value) {
    ExactFraction native;
    native.set(value);
    Real result;
    qqbar_set_fmpq(result.value,native.value);
    return result;
}

Rational toRational(const Real& value) {
    ExactFraction native;
    qqbar_get_fmpq(native.value,value.value);
    return native.rational();
}

Polynomial fromIntegerPolynomial(Ring& ring,const fmpz_poly_t native,std::size_t axis) {
    auto result=ring.zero();
    const auto n=fmpz_poly_degree(native);
    if(n>maxRootDegree)throw LocalLimit{};
    for(slong i=0;i<=n;++i) {
        ring.context.tick();
        const auto coefficient=fmpz_poly_get_coeff_ptr(native,i);
        if(fmpz_is_zero(coefficient))continue;
        if(fmpz_bits(coefficient)>maxHeightBits)throw LocalLimit{};
        const std::unique_ptr<char,decltype(&flint_free)> text(fmpz_get_str(nullptr,10,coefficient),&flint_free);
        Monomial powers{};
        powers[axis]=static_cast<std::uint8_t>(i);
        ring.addTerm(result,powers,Rational(text.get()));
    }
    return result;
}

Polynomial resultantIn(Ring& ring,const Polynomial& first,const Polynomial& second,std::size_t axis) {
    FlintRationalPolynomials native(2);
    native.set(ring,0,first);
    native.set(ring,1,second);
    const auto degreeFirst=fmpq_mpoly_degree_si(&native.values[0],static_cast<slong>(axis),native.context);
    const auto degreeSecond=fmpq_mpoly_degree_si(&native.values[1],static_cast<slong>(axis),native.context);
    const auto dimension=static_cast<std::size_t>(degreeFirst+degreeSecond+1);
    ring.context.tick(16*dimension*dimension);
    if(!fmpq_mpoly_resultant(&native.values[2],&native.values[0],&native.values[1],
                             static_cast<slong>(axis),native.context))throw LocalLimit{};
    auto result=native.get(ring,2);
    ring.context.tick();
    if(!std::ranges::all_of(result,[&](const auto& term){return term.first[axis]==0;}))
        throw Error(4,"A CAD resultant retained its eliminated coordinate.");
    return result;
}

std::vector<Real> realRoots(Ring& oneVariable,const Polynomial& polynomial) {
    if(constantPolynomial(polynomial))return {};
    SignTable table(oneVariable);
    table.addPolynomial(polynomial);
    const auto squarefree=oneVariable.polynomial(table.isolatingPolynomial());
    const auto intervals=table.isolate();
    const auto order=degree(squarefree.rbegin()->first);
    if(order>maxRootDegree)throw LocalLimit{};
    RationalPolynomial native;
    for(const auto& [power,value]:squarefree) {
        oneVariable.context.tick();
        ExactFraction coefficient;
        coefficient.set(value);
        fmpq_poly_set_coeff_fmpq(native.value,power[0],coefficient.value);
    }
    Reals roots(order);
    oneVariable.context.tick(16*order*order);
    qqbar_roots_fmpq_poly(roots.data,native.value,0);
    std::vector<Real> result;
    for(slong i=0;i<roots.count;++i) {
        oneVariable.context.tick(16);
        if(qqbar_is_real(roots.data+i))result.emplace_back(roots.data+i);
    }
    std::sort(result.begin(),result.end(),[](const auto& a,const auto& b){return qqbar_cmp_re(a.value,b.value)<0;});
    if(result.size()!=intervals.size())
        throw Error(4,"The exact CAD roots did not match the independent Sturm count.");
    for(std::size_t i=0;i<result.size();++i) {
        oneVariable.context.tick(16);
        const auto lower=fromRational(intervals[i].left),upper=fromRational(intervals[i].right);
        if(qqbar_cmp_re(lower.value,result[i].value)>=0||qqbar_cmp_re(result[i].value,upper.value)>=0)
            throw Error(4,"A CAD root is outside its independent Sturm bracket.");
    }
    return result;
}

int signAt(Ring& ring,const Polynomial& polynomial,const Real& x,const Real& y) {
    if(polynomial.empty())return 0;
    if(constantPolynomial(polynomial))return signOf(polynomial.begin()->second);
    if(qqbar_degree(x.value)*qqbar_degree(y.value)>maxEvaluationDegree)throw LocalLimit{};
    FlintRationalPolynomials native(2);
    native.set(ring,0,polynomial);
    Reals coordinates(2);
    qqbar_set(coordinates.data,x.value);
    qqbar_set(coordinates.data+1,y.value);
    Real answer;
    ring.context.tick(32*polynomial.size());
    const auto& p=native.values[0];
    if(!qqbar_evaluate_fmpz_mpoly(answer.value,p.zpoly,coordinates.data,
                                  maxEvaluationDegree,maxHeightBits,native.context->zctx))throw LocalLimit{};
    ring.context.tick(8);
    return fmpq_sgn(p.content)*qqbar_sgn_re(answer.value);
}

std::vector<Real> fibreRoots(Ring& ring,Ring& vertical,const Real& x,
                            const std::vector<Polynomial>& verticalFactors) {
    std::vector<Real> result;
    const auto modulus=fromIntegerPolynomial(ring,QQBAR_POLY(x.value),0);
    for(const auto& factor:verticalFactors) {
        // The minimal polynomial is irreducible. A zero eliminant therefore
        // means that the whole specialization is zero on this base point.
        const auto eliminant=polynomial_chart::onlyParameter(factor,1)?factor:
            resultantIn(ring,modulus,factor,0);
        if(constantPolynomial(eliminant))continue;
        auto candidates=realRoots(vertical,polynomial_chart::asUnivariate(vertical,eliminant,1));
        for(auto& candidate:candidates)
            if(signAt(ring,factor,x,candidate)==0)result.push_back(std::move(candidate));
    }
    std::sort(result.begin(),result.end(),[](const auto& a,const auto& b){return qqbar_cmp_re(a.value,b.value)<0;});
    result.erase(std::unique(result.begin(),result.end(),[](const auto& a,const auto& b){
        return qqbar_equal(a.value,b.value)!=0;
    }),result.end());
    return result;
}

struct BallEndpoints {
    arb_t ball;
    arf_t low,high;
    BallEndpoints() { arb_init(ball); arf_init(low); arf_init(high); }
    ~BallEndpoints() { arf_clear(high); arf_clear(low); arb_clear(ball); }
    BallEndpoints(const BallEndpoints&)=delete;
    BallEndpoints& operator=(const BallEndpoints&)=delete;
};

struct Bounds {
    Rational low,high;
};

Bounds boundsAt(const Real& root,slong bits) {
    if(qqbar_is_rational(root.value)) {
        const auto exact=toRational(root);
        return {exact,exact};
    }
    BallEndpoints endpoints;
    qqbar_get_arb(endpoints.ball,root.value,bits);
    arb_get_interval_arf(endpoints.low,endpoints.high,endpoints.ball,bits);
    ExactFraction lower,upper;
    arf_get_fmpq(lower.value,endpoints.low);
    arf_get_fmpq(upper.value,endpoints.high);
    return {lower.rational(),upper.rational()};
}

struct AxisCell {
    Real sample;
    Json proof;
};

std::vector<AxisCell> axisCells(Ring& ring,const std::vector<Real>& roots) {
    std::vector<AxisCell> cells;
    const auto sector=[&](const Rational& sample,std::size_t left,std::size_t right) {
        cells.push_back({fromRational(sample),{{"kind","sector"},{"sample",sample.str()},
                                            {"left_root",left},{"right_root",right}}});
    };
    if(roots.empty()) {
        sector(0,0,0);
        return cells;
    }
    std::vector<Bounds> bounds;
    std::vector<Polynomial> minimal;
    std::vector<Sturm> counts;
    for(const auto& root:roots) {
        if(qqbar_is_rational(root.value)) {
            minimal.push_back(ring.zero());
            counts.emplace_back();
        } else {
            minimal.push_back(fromIntegerPolynomial(ring,QQBAR_POLY(root.value),0));
            counts.push_back(sturmSequence(ring,minimal.back()));
        }
    }
    bool separated=false;
    for(slong bits=32;bits<=1024&&!separated;bits*=2) {
        separated=true;
        bounds.clear();
        for(std::size_t i=0;i<roots.size();++i) {
            ring.context.tick(16);
            auto enclosure=boundsAt(roots[i],bits);
            if(i&&bounds.back().high>=enclosure.low)separated=false;
            if(!counts[i].empty()) {
                const auto left=variations(ring,counts[i],enclosure.low);
                const auto right=variations(ring,counts[i],enclosure.high);
                if(left!=right+1||atPoint(ring,minimal[i],enclosure.low)==0||
                   atPoint(ring,minimal[i],enclosure.high)==0)separated=false;
            }
            bounds.push_back(std::move(enclosure));
        }
    }
    if(!separated)throw LocalLimit{};
    sector(bounds.front().low-1,0,1);
    for(std::size_t i=0;i<roots.size();++i) {
        Json proof={{"kind","section"},{"index",i+1},
                    {"lower",bounds[i].low.str()},{"upper",bounds[i].high.str()}};
        if(minimal[i].empty())proof["sample"]=bounds[i].low.str();
        else proof["polynomial"]=ring.source(minimal[i]);
        cells.push_back({roots[i],std::move(proof)});
        const bool last=i+1==roots.size();
        sector(last?Rational(bounds[i].high+1):Rational((bounds[i].high+bounds[i+1].low)/2),
               i+1,last?0:i+2);
    }
    return cells;
}

Json witnessAt(const Ring& ring,const AxisCell& x,const AxisCell& y) {
    if(qqbar_is_rational(x.sample.value)&&qqbar_is_rational(y.sample.value))
        return {{"kind","rational_tuple"},{"assignment",{
            {ring.ids[0],toRational(x.sample).str()},{ring.ids[1],toRational(y.sample).str()}}}};
    return {{"kind","bivariate_algebraic_tuple"},{"coordinates",{
        {ring.ids[0],x.proof},{ring.ids[1],y.proof}}}};
}

template<class Visit>
Json decomposeBase(Ring& ring,Ring& horizontal,Ring& vertical,const std::vector<Polynomial>& polynomials,
                   Visit&& visit) {
    std::vector<Polynomial> factors;
    for(const auto& polynomial:polynomials) {
        if(constantPolynomial(polynomial))continue;
        auto reconstructed=ring.constant(polynomial.rbegin()->second);
        for(const auto& factor:factorWithFlint(ring,polynomial,false,inputDegree)) {
            reconstructed=ring.multiply(reconstructed,ring.power(factor.value,factor.multiplicity));
            if(std::find(factors.begin(),factors.end(),factor.value)==factors.end()) {
                if(factors.size()==maxFactors)throw LocalLimit{};
                factors.push_back(factor.value);
            }
        }
        if(reconstructed!=polynomial)
            throw Error(4,"A CAD factorization did not reconstruct its input polynomial.");
    }

    SignTable projection(horizontal);
    std::vector<Polynomial> verticalFactors;
    auto projected=Json::array();
    const auto addProjection=[&](const Polynomial& polynomial) {
        if(polynomial.empty())throw LocalLimit{};
        auto converted=polynomial_chart::asUnivariate(horizontal,polynomial,0);
        if(!constantPolynomial(converted)) {
            projection.addPolynomial(converted);
            projected.push_back(horizontal.source(converted));
        }
    };
    for(const auto& factor:factors) {
        unsigned verticalDegree=0;
        for(const auto& term:factor)verticalDegree=std::max(verticalDegree,static_cast<unsigned>(term.first[1]));
        if(verticalDegree==0) {
            addProjection(factor);
            continue;
        }
        auto leading=ring.zero();
        for(const auto& [powers,value]:factor) {
            if(powers[1]!=verticalDegree)continue;
            auto term=powers;
            term[1]=0;
            ring.addTerm(leading,term,value);
        }
        addProjection(leading);
        addProjection(resultantIn(ring,factor,ring.derivative(factor,1),1));
        for(const auto& earlier:verticalFactors)addProjection(resultantIn(ring,earlier,factor,1));
        verticalFactors.push_back(factor);
    }
    const auto projectionSource=projection.isolatingPolynomial();
    const auto base=axisCells(horizontal,realRoots(horizontal,horizontal.polynomial(projectionSource)));
    Json report={{"variable",ring.ids[0]},{"variables",ring.ids},{"polynomial",projectionSource},
                 {"projection_polynomials",std::move(projected)},{"input_polynomials",ring.sources(polynomials)},
                 {"factor_basis",ring.sources(factors)},{"stacks",Json::array()}};
    std::size_t cells=0;
    for(std::size_t i=0;i<base.size();++i) {
        const auto& entry=base[i];
        const auto fibre=axisCells(vertical,fibreRoots(ring,vertical,entry.sample,verticalFactors));
        cells+=fibre.size();
        if(cells>maxCells)throw LocalLimit{};
        auto fibreProof=Json::array();
        for(std::size_t j=0;j<fibre.size();++j) {
            const auto& cell=fibre[j];
            std::vector<int> signs;
            for(const auto& polynomial:polynomials)signs.push_back(signAt(ring,polynomial,entry.sample,cell.sample));
            visit(entry,cell,i,j,signs);
            fibreProof.push_back(cell.proof);
        }
        report["stacks"].push_back({{"base",entry.proof},{"fibre",std::move(fibreProof)}});
    }
    return report;
}

Json classify(ScalarContext& context,const Json& condition,const std::vector<SourceAtom>& sources,
              const std::vector<std::string>& names) {
    Ring ring(context,{{"variables",names}});
    Ring horizontal(context,{{"variables",{names[0]}}}),vertical(context,{{"variables",{names[1]}}});
    std::vector<Polynomial> polynomials;
    const auto insert=[&](Polynomial polynomial) {
        const auto previous=std::find(polynomials.begin(),polynomials.end(),polynomial);
        if(previous!=polynomials.end())return static_cast<std::size_t>(previous-polynomials.begin());
        if(polynomials.size()==maxInputs)throw LocalLimit{};
        requireBoundedFactorInput(ring,polynomial,2,inputDegree);
        polynomials.push_back(std::move(polynomial));
        return polynomials.size()-1;
    };
    std::vector<Atom> atoms;
    for(const auto& source:sources)
        atoms.push_back(compileAtom(ring,source,[&](Ring::Fraction fraction){
            return FractionSign{insert(std::move(fraction.numerator)),insert(std::move(fraction.denominator))};
        }));

    std::size_t satisfying=0,undefined=0,unresolved=0;
    auto cells=Json::array();
    auto witness=Json::object();
    auto report=decomposeBase(ring,horizontal,vertical,polynomials,
        [&](const AxisCell& x,const AxisCell& y,std::size_t i,std::size_t j,std::vector<int>& signs) {
            std::size_t index=0;
            const auto truth=evaluateTree(context,condition,atoms,signs,index);
            cells.push_back({{"base_cell",i+1},{"fibre_cell",j+1},
                             {"truth",cellTruthLabel(truth)},{"signs",std::move(signs)}});
            if(truth==CellTruth::True&&satisfying++==0)witness=witnessAt(ring,x,y);
            if(truth==CellTruth::Undefined)++undefined;
            if(truth==CellTruth::Unproved)++unresolved;
        });
    report["execution"]="completed";
    report["coverage"]="complete_bivariate_real";
    report["evidence"]="exact_projection_and_algebraic_lifting";
    report["diagnostic"]="";
    report["cells"]=std::move(cells);
    report["witness"]=std::move(witness);
    completeReport(report,satisfying,undefined,unresolved,"partial_bivariate_real");
    return report;
}

#include "symbolic_trivariate_feasibility.inc"
#include "symbolic_quantifier_projection.inc"
#include "symbolic_quantified_plane.inc"

} // namespace
#endif

std::optional<Json> assess(ScalarContext& budget,const Json& condition,const std::vector<SourceAtom>& sources,
                           const std::set<std::string>& names,const std::vector<RealQuantifier>& prefix,
                           const std::vector<std::string>& parameters) {
#ifdef PENTA_HAVE_FLINT
    if(names.size()!=2&&names.size()!=3)return {};
    const bool trivariate=names.size()==3;
    std::size_t allowance=trivariate?2'400'000:1'200'000;
    bool callerBudgetExceeded=false;
    try {
        ScalarContext context(false,[&](std::size_t units){
            if(units>allowance)throw LocalLimit{};
            allowance-=units;
            try { budget.tick(units); }
            catch(const Error& failure) { callerBudgetExceeded=failure.status==7; throw; }
        });
        if(prefix.empty()) {
            const std::vector<std::string> order(names.begin(),names.end());
            if(trivariate)return classifyThree(context,condition,sources,order);
            return classify(context,condition,sources,order);
        }
        auto order=parameters;
        for(const auto& quantifier:prefix)order.push_back(quantifier.variable);
        auto lifted=trivariate?classifyThree(context,condition,sources,order,true):
                                classify(context,condition,sources,order);
        if(lifted.at("execution")=="unsupported")return lifted;
        if(parameters.size()==2) {
            const auto topologyAllowance=allowance>50'000?std::min<std::size_t>(allowance-50'000,650'000):0;
            return projectParameterPlane(context,std::move(lifted),prefix[0],parameters,topologyAllowance);
        }
        return projectQuantifiers(context,std::move(lifted),prefix,parameters[0]);
    } catch(const LocalLimit&) {
        return unknown(trivariate?"Trivariate projection or lifting exceeded its exact work, degree or storage limits.":
                                  "Bivariate projection or lifting exceeded its exact work, degree or storage limits.");
    } catch(const Error& failure) {
        if(failure.status==7&&!callerBudgetExceeded)return unknown(failure.what());
        if(failure.status==PENTA_NUMERIC_ARGUMENT)return unknown(failure.what());
        throw;
    }
#else
    (void)budget; (void)condition; (void)sources; (void)names; (void)prefix; (void)parameters;
    return {};
#endif
}

} // namespace feasibility::bivariate
