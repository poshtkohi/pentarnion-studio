// Included after the two-coordinate CAD and its exact algebraic helpers.
using QuadraticCoefficients = std::array<Polynomial,3>;

struct QuadraticFibre {
    int leadingSign;
    std::vector<Real> roots; // Repetition records a double root.
};

Real coefficientAt(Ring& ring,const Polynomial& polynomial,const Real& x,const Real& y) {
    Real result;
    if(polynomial.empty())return result;
    if(constantPolynomial(polynomial))return fromRational(polynomial.begin()->second);
    if(!qqbar_binop_within_limits(x.value,y.value,maxEvaluationDegree,maxHeightBits))
        throw LocalLimit{};
    FlintRationalPolynomials native(2);
    native.set(ring,0,polynomial);
    Reals point(2);
    qqbar_set(point.data,x.value);
    qqbar_set(point.data+1,y.value);
    ring.context.tick(32*polynomial.size());
    const auto& entry=native.values[0];
    if(!qqbar_evaluate_fmpz_mpoly(result.value,entry.zpoly,point.data,maxEvaluationDegree,
                                maxHeightBits,native.context->zctx))throw LocalLimit{};
    qqbar_mul_fmpq(result.value,result.value,entry.content);
    if(!qqbar_within_limits(result.value,maxEvaluationDegree,maxHeightBits))throw LocalLimit{};
    return result;
}

QuadraticFibre quadraticFibre(Ring& ring,const QuadraticCoefficients& p,const Polynomial& discriminant,
                              const Real& x,const Real& y) {
    const auto a=coefficientAt(ring,p[2],x,y);
    const int sign=qqbar_sgn_re(a.value);
    const auto b=coefficientAt(ring,p[1],x,y);
    if(!sign) {
        const auto c=coefficientAt(ring,p[0],x,y);
        const int linearSign=qqbar_sgn_re(b.value);
        if(!linearSign)return {qqbar_sgn_re(c.value),{}};
        if(!qqbar_binop_within_limits(b.value,c.value,maxEvaluationDegree,maxHeightBits))
            throw LocalLimit{};
        Real root;
        qqbar_div(root.value,c.value,b.value);
        qqbar_neg(root.value,root.value);
        return {linearSign,{std::move(root)}};
    }
    const auto delta=coefficientAt(ring,discriminant,x,y);
    const int discriminantSign=qqbar_sgn_re(delta.value);
    if(discriminantSign<0)return {sign,{}};

    Real denominator;
    qqbar_mul_2exp_si(denominator.value,a.value,1);
    const auto rootAt=[&](const Real& numerator) {
        if(!qqbar_binop_within_limits(numerator.value,denominator.value,maxEvaluationDegree,maxHeightBits))
            throw LocalLimit{};
        Real root;
        qqbar_div(root.value,numerator.value,denominator.value);
        return root;
    };
    Real negativeB;
    qqbar_neg(negativeB.value,b.value);
    ring.context.tick(96);
    if(!discriminantSign) {
        const auto root=rootAt(negativeB);
        return {sign,{root,root}};
    }
    if(qqbar_degree(delta.value)>maxEvaluationDegree/2)throw LocalLimit{};
    Real radical;
    qqbar_sqrt(radical.value,delta.value);
    if(!qqbar_binop_within_limits(radical.value,b.value,maxEvaluationDegree,maxHeightBits))
        throw LocalLimit{};
    Real low,high;
    qqbar_sub(low.value,negativeB.value,radical.value);
    qqbar_add(high.value,negativeB.value,radical.value);
    return {sign,{rootAt(low),rootAt(high)}};
}

int fibreSign(const QuadraticFibre& polynomial,const Real& height) {
    int sign=polynomial.leadingSign;
    for(const auto& root:polynomial.roots) {
        const int position=qqbar_cmp_re(height.value,root.value);
        if(!position)return 0;
        if(position<0)sign=-sign;
    }
    return sign;
}

Json witnessAt(const std::vector<std::string>& names,const AxisCell& x,const AxisCell& y,const AxisCell& z) {
    if(qqbar_is_rational(x.sample.value)&&qqbar_is_rational(y.sample.value)&&
       qqbar_is_rational(z.sample.value))
        return {{"kind","rational_tuple"},{"assignment",{
            {names[0],toRational(x.sample).str()},{names[1],toRational(y.sample).str()},
            {names[2],toRational(z.sample).str()}}}};
    return {{"kind","trivariate_algebraic_tuple"},{"coordinates",{
        {names[0],x.proof},{names[1],y.proof},{names[2],z.proof}}}};
}

Json classifyThree(Ring& ring,const Json& condition,const std::vector<Atom>& atoms,
                   const std::vector<Polynomial>& inputs,std::size_t liftAxis) {
    auto& context=ring.context;
    auto names=ring.ids;
    std::rotate(names.begin()+static_cast<std::ptrdiff_t>(liftAxis),
                names.begin()+static_cast<std::ptrdiff_t>(liftAxis+1),names.end());
    Ring surface(context,{{"variables",{names[0],names[1]}}});
    Ring horizontal(context,{{"variables",{names[0]}}}),vertical(context,{{"variables",{names[1]}}}),
         height(context,{{"variables",{names[2]}}});
    std::vector<QuadraticCoefficients> coefficients;
    std::vector<Polynomial> discriminants,projected;
    const auto project=[&](const Polynomial& polynomial) {
        if(constantPolynomial(polynomial))return;
        auto monic=surface.monic(polynomial);
        if(std::find(projected.begin(),projected.end(),monic)!=projected.end())return;
        if(projected.size()==maxInputs)throw LocalLimit{};
        requireBoundedFactorInput(surface,monic,2,inputDegree);
        projected.push_back(std::move(monic));
    };
    const auto differenceOfProducts=[&](const Polynomial& a,const Polynomial& b,
                                        const Polynomial& c,const Polynomial& d) {
        auto result=surface.multiply(a,b);
        surface.addScaled(result,surface.multiply(c,d),{},-1);
        return result;
    };
    for(const auto& polynomial:inputs) {
        QuadraticCoefficients p{surface.zero(),surface.zero(),surface.zero()};
        for(const auto& [power,value]:polynomial) {
            Monomial base{};
            for(std::size_t i=0,j=0;i<ring.ids.size();++i)
                if(i!=liftAxis)base[j++]=power[i];
            surface.addTerm(p.at(power[liftAxis]),base,value);
        }
        for(const auto& coefficient:p)project(coefficient);
        auto discriminant=surface.multiply(p[1],p[1]);
        surface.addScaled(discriminant,surface.multiply(p[2],p[0]),{},-4);
        if(!p[2].empty())project(discriminant);

        // Truncated resultants continue to detect intersections on base cells
        // where one or both leading coefficients vanish.
        const auto canBeLinear=[](const QuadraticCoefficients& p) {
            return !p[1].empty()&&(p[2].empty()||!constantPolynomial(p[2]));
        };
        const auto projectLinearAgainstQuadratic=[&](const QuadraticCoefficients& linear,
                                                      const QuadraticCoefficients& quadratic) {
            if(!canBeLinear(linear)||quadratic[2].empty())return;
            const auto product=surface.multiply(linear[1],linear[0]);
            auto resultant=differenceOfProducts(quadratic[2],surface.multiply(linear[0],linear[0]),
                                                quadratic[1],product);
            surface.addScaled(resultant,surface.multiply(quadratic[0],surface.multiply(linear[1],linear[1])),{},1);
            project(resultant);
        };
        for(const auto& q:coefficients) {
            const auto w=differenceOfProducts(p[1],q[0],q[1],p[0]);
            if(canBeLinear(p)&&canBeLinear(q))project(w);
            projectLinearAgainstQuadratic(p,q);
            projectLinearAgainstQuadratic(q,p);
            if(p[2].empty()||q[2].empty())continue;
            // The resultant detects a common root. The two leading minors
            // distinguish a single common root from proportional quadratics.
            const auto u=differenceOfProducts(p[2],q[0],q[2],p[0]);
            const auto v=differenceOfProducts(p[2],q[1],q[2],p[1]);
            project(u);
            project(v);
            project(differenceOfProducts(u,u,v,w));
        }
        coefficients.push_back(std::move(p));
        discriminants.push_back(std::move(discriminant));
    }

    std::size_t satisfying=0,undefined=0,unresolved=0;
    Json report={{"execution","completed"},{"coverage","complete_trivariate_real"},
                 {"evidence","exact_quadratic_fibre_projection_and_lifting"},{"diagnostic",""},
                 {"variables",names},{"variable",names[2]},{"polynomial",""},{"lift_axis",names[2]},
                 {"input_polynomials",ring.sources(inputs)},{"witness",Json::object()},
                 {"fibres",Json::array()},{"cells",Json::array()}};
    report["base_partition"]=decomposeBase(surface,horizontal,vertical,projected,
        [&](const AxisCell& x,const AxisCell& y,std::size_t i,std::size_t j,const auto& baseSigns) {
            std::vector<QuadraticFibre> lifted;
            std::vector<Real> roots;
            for(std::size_t p=0;p<coefficients.size();++p) {
                lifted.push_back(quadraticFibre(surface,coefficients[p],discriminants[p],x.sample,y.sample));
                for(const auto& root:lifted.back().roots) {
                    if(!qqbar_within_limits(root.value,maxRootDegree,maxHeightBits))throw LocalLimit{};
                    roots.push_back(root);
                }
            }
            std::sort(roots.begin(),roots.end(),[](const auto& a,const auto& b){return qqbar_cmp_re(a.value,b.value)<0;});
            roots.erase(std::unique(roots.begin(),roots.end(),[](const auto& a,const auto& b){
                return qqbar_equal(a.value,b.value)!=0;
            }),roots.end());
            const auto cells=axisCells(height,roots);
            if(report["cells"].size()+cells.size()>maxCells)throw LocalLimit{};
            auto proof=Json::array();
            for(std::size_t k=0;k<cells.size();++k) {
                const auto& z=cells[k];
                std::vector<int> signs;
                for(const auto& polynomial:lifted) {
                    context.tick();
                    signs.push_back(fibreSign(polynomial,z.sample));
                }
                std::size_t atom=0;
                const auto truth=evaluateTree(context,condition,atoms,signs,atom);
                if(truth==CellTruth::True&&satisfying++==0)report["witness"]=witnessAt(names,x,y,z);
                if(truth==CellTruth::Undefined)++undefined;
                if(truth==CellTruth::Unproved)++unresolved;
                report["cells"].push_back({{"base_cell",i+1},{"surface_cell",j+1},{"lift_cell",k+1},
                                           {"truth",cellTruthLabel(truth)},{"signs",std::move(signs)}});
                proof.push_back(z.proof);
            }
            report["fibres"].push_back({{"base_cell",i+1},{"surface_cell",j+1},
                                        {"projection_signs",baseSigns},{"cells",std::move(proof)}});
        });
    completeReport(report,satisfying,undefined,unresolved,"partial_trivariate_real");
    return report;
}

Json classifyThree(ScalarContext& context,const Json& condition,const std::vector<SourceAtom>& sources,
                   const std::vector<std::string>& names,bool fixedLift=false) {
    Ring ring(context,{{"variables",names}});
    std::vector<Polynomial> polynomials;
    const auto insert=[&](Polynomial polynomial) {
        const auto previous=std::find(polynomials.begin(),polynomials.end(),polynomial);
        if(previous!=polynomials.end())return static_cast<std::size_t>(previous-polynomials.begin());
        if(polynomials.size()==maxInputs)throw LocalLimit{};
        requireBoundedFactorInput(ring,polynomial,3,inputDegree);
        polynomials.push_back(std::move(polynomial));
        return polynomials.size()-1;
    };
    std::vector<Atom> atoms;
    for(const auto& source:sources)
        atoms.push_back(compileAtom(ring,source,[&](Ring::Fraction value) {
            return FractionSign{insert(std::move(value.numerator)),insert(std::move(value.denominator))};
        }));

    // Prefer the last coordinate so ties agree with the ordinary variable order.
    bool hasLiftAxis=false;
    for(std::size_t axis=ring.ids.size();axis-->0;) {
        if(fixedLift&&axis+1!=ring.ids.size())break;
        const bool small=std::ranges::all_of(polynomials,[&](const auto& polynomial) {
            return std::ranges::all_of(polynomial,[&](const auto& term){return term.first[axis]<=2;});
        });
        if(!small)continue;
        hasLiftAxis=true;
        try {
            return classifyThree(ring,condition,atoms,polynomials,axis);
        } catch(const LocalLimit&) {
            continue;
        } catch(const Error& failure) {
            // Degree or coefficient limits can depend on which axis is eliminated.
            // Propagate cancellation and global resource failures to the caller.
            if(failure.status!=PENTA_NUMERIC_ARGUMENT)throw;
        }
    }
    if(!hasLiftAxis&&fixedLift)
        return unknown("The innermost quantified coordinate must have degree at most two in every input polynomial.");
    return unknown(hasLiftAxis?"Trivariate projection or lifting exceeded its exact work, degree or storage limits.":
                   "Trivariate lifting requires a coordinate with degree at most two in every polynomial.");
}
