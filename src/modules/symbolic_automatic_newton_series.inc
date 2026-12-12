// Automatic real Newton branches with exact shifts inside an embedded number field.
namespace automatic {

struct Grid {
    int exponent=0;
    int ramification=1;
    int residualWeight=0;
    std::vector<std::pair<int,Polynomial>> prefix;

    Grid refined(Scaling scaling,int minimum) const {
        Grid next=*this;
        next.exponent=next.exponent*scaling.ramification+scaling.valuation;
        next.ramification*=scaling.ramification;
        next.residualWeight=next.residualWeight*scaling.ramification+minimum;
        for(auto& [exponent,coefficient]:next.prefix) {
            (void)coefficient;
            exponent*=scaling.ramification;
        }
        return next;
    }
};

struct Branch {
    Grid grid;
    Polynomial modulus;
    std::optional<std::pair<Rational,Rational>> isolator;
    std::vector<Polynomial> coefficients;
    bool exact=false;

    int valuation() const { return grid.prefix.empty()?grid.exponent:grid.prefix.front().first; }
};

#include "symbolic_newton_existing_field.inc"

class Search {
public:
    Search(Ring& curve,Ring& coefficients,int terms,int depth)
        : curve_(curve),coefficients_(coefficients),terms_(terms),depth_(depth) {}

    std::vector<Branch> branches;
    std::size_t unresolved=0;

    void visit(const Polynomial& equation,const Grid& grid,bool infinity,int depth,
               const std::optional<Rational>& filter,const std::optional<Scaling>& requested) {
        if(++nodes_>128) {
            ++unresolved;
            return;
        }
        if((depth!=0||(!filter&&!requested))&&
           std::ranges::none_of(equation,[](const auto& term){return term.first[1]==0;})) {
            if(branches.size()==32) ++unresolved;
            else branches.push_back({grid,coefficients_.zero(),{},{},true});
        }
        auto candidates=requested?std::vector<Scaling>{*requested}:candidateScalings(curve_,equation,infinity,false);
        std::ranges::sort(candidates,[](const Scaling& a,const Scaling& b) {
            return a.valuation*b.ramification<b.valuation*a.ramification;
        });
        for(const auto scaling:candidates) {
            if(depth!=0&&scaling.valuation<=0) continue;
            const auto minimum=initialWeight(equation,scaling,infinity);
            auto edge=coefficients_.zero();
            for(const auto& [powers,coefficient]:equation) if(weight(powers,scaling,infinity)==minimum) {
                Monomial exponent{};
                exponent[0]=powers[1];
                coefficients_.addTerm(edge,exponent,coefficient);
            }
            if(constantPolynomial(edge)) continue;
            if(filter&&atPoint(coefficients_,edge,*filter)!=0) continue;
            const auto next=grid.refined(scaling,minimum);
            if(filter) {
                const bool simple=atPoint(coefficients_,coefficients_.derivative(edge,0),*filter)!=0;
                rational(equation,next,scaling,infinity,minimum,*filter,simple,depth);
                continue;
            }
            // For a monomial only zero can be a root; it has its own exact branch above.
            if(edge.size()==1) continue;
            auto factors=factorWithFlint(coefficients_,edge,false,24);
            std::ranges::sort(factors,[](const auto& a,const auto& b) {return a.value<b.value;});
            auto product=coefficients_.constant(1);
            for(const auto& factor:factors)
                product=coefficients_.multiply(product,coefficients_.power(factor.value,factor.multiplicity));
            if(product!=coefficients_.monic(edge))
                throw Error(4,"The automatic Newton edge factors failed exact reconstruction.");
            for(const auto& factor:factors) {
                const auto d=degree(factor.value.rbegin()->first);
                const bool simple=factor.multiplicity==1;
                if(d==1) {
                    const auto constant=factor.value.find(Monomial{});
                    const auto root=constant==factor.value.end()?Rational(0):-constant->second/factor.value.rbegin()->second;
                    if(root!=0) rational(equation,next,scaling,infinity,minimum,root,simple,depth);
                } else {
                    const auto isolated=isolateReal(coefficients_,factor.value,16).at("root_intervals");
                    for(const auto& root:isolated) {
                        if(d>8||next.ramification>16||branches.size()==32||(!simple&&depth>=depth_)) {
                            ++unresolved;
                            continue;
                        }
                        const auto lower=Rational(root.at("left").get<std::string>());
                        const auto upper=Rational(root.at("right").get<std::string>());
                        Monomial first{};
                        first[0]=1;
                        auto generator=coefficients_.zero();
                        coefficients_.addTerm(generator,first,1);
                        const auto interval=std::pair{lower,upper};
                        if(simple)solve(equation,next,scaling,infinity,minimum,generator,factor.value,interval);
                        else {
                            auto prefix=next;
                            prefix.prefix.emplace_back(prefix.exponent,generator);
                            const NewtonField field{coefficients_,factor.value};
                            const auto shifted=fieldShift(field,liftEquation(equation),scaling,infinity,minimum,generator);
                            visitField(shifted,prefix,field,interval,depth+1);
                        }
                    }
                }
            }
        }
    }

private:
    Ring& curve_;
    Ring& coefficients_;
    const int terms_,depth_;
    std::size_t nodes_=0;

    void rational(const Polynomial& equation,Grid grid,Scaling scaling,bool infinity,int minimum,
                  const Rational& root,bool simple,int depth) {
        if(grid.ramification>16||branches.size()==32) {
            ++unresolved;
            return;
        }
        if(simple) {
            solve(equation,grid,scaling,infinity,minimum,coefficients_.constant(root),coefficients_.zero(),{});
            return;
        }
        if(depth>=depth_) {
            ++unresolved;
            return;
        }
        grid.prefix.emplace_back(grid.exponent,coefficients_.constant(root));
        const auto shifted=shiftLeadingRoot(curve_,equation,scaling,infinity,root,minimum);
        visit(shifted,grid,false,depth+1,{},{});
    }

    FieldEquation liftEquation(const Polynomial& equation) const {
        FieldEquation result;
        for(const auto& [powers,coefficient]:equation)
            result.emplace(powers,coefficients_.constant(coefficient));
        return result;
    }

    void visitField(const FieldEquation& equation,const Grid& grid,const NewtonField& field,
                    const std::pair<Rational,Rational>& isolator,int depth) {
        if(++nodes_>128||branches.size()==32) {
            ++unresolved;
            return;
        }
        if(std::ranges::none_of(equation,[](const auto& term){return term.first[1]==0;}))
            branches.push_back({grid,field.modulus,isolator,{},true});
        auto support=curve_.zero();
        for(const auto& [powers,coefficient]:equation) {
            (void)coefficient;
            curve_.addTerm(support,powers,1);
        }
        auto candidates=candidateScalings(curve_,support,false,false);
        std::ranges::sort(candidates,[](const Scaling& a,const Scaling& b) {
            return a.valuation*b.ramification<b.valuation*a.ramification;
        });
        for(const auto scaling:candidates) {
            if(scaling.valuation<=0)continue;
            const auto minimum=initialWeight(support,scaling,false);
            const auto edge=fieldEdge(field,equation,scaling,false,minimum);
            if(edge.size()<2)continue;
            const auto candidates=rootsInField(curve_,field,edge,isolator);
            unresolved+=candidates.unresolved;
            const auto derivative=edgeDerivative(field,edge);
            for(const auto& root:candidates.roots) {
                auto next=grid.refined(scaling,minimum);
                if(next.ramification>16||branches.size()==32) { ++unresolved; continue; }
                if(!field.evaluate(derivative,root).empty()) {
                    solveField(equation,next,scaling,false,minimum,root,field,isolator);
                    continue;
                }
                if(depth>=depth_) { ++unresolved; continue; }
                next.prefix.emplace_back(next.exponent,root);
                visitField(fieldShift(field,equation,scaling,false,minimum,root),next,field,isolator,depth+1);
            }
        }
    }

    void solve(const Polynomial& equation,const Grid& grid,Scaling scaling,bool infinity,int minimum,
               const Polynomial& root,const Polynomial& modulus,
               const std::optional<std::pair<Rational,Rational>>& isolator) {
        solveField(liftEquation(equation),grid,scaling,infinity,minimum,root,
                   NewtonField{coefficients_,modulus},isolator);
    }

    void solveField(const FieldEquation& equation,const Grid& grid,Scaling scaling,bool infinity,int minimum,
                    const Polynomial& root,const NewtonField& field,
                    const std::optional<std::pair<Rational,Rational>>& isolator) {
        const auto count=static_cast<std::size_t>(terms_);
        const int valuation=grid.prefix.empty()?grid.exponent:grid.prefix.front().first;
        if(grid.exponent-valuation+terms_>96) {
            ++unresolved;
            return;
        }
        const auto leading=fieldEdge(field,equation,scaling,infinity,minimum);
        const auto pivot=field.evaluate(edgeDerivative(field,leading),root);
        if(!field.evaluate(leading,root).empty()||pivot.empty())
            throw Error(4,"The chosen Newton edge did not have the claimed simple root.");
        const auto inverse=field.reciprocal(pivot);
        std::vector<FieldSeries> byPower(highestPower(equation)+1,FieldSeries(count,coefficients_.zero()));
        for(const auto& [powers,coefficient]:equation) {
            const auto index=weight(powers,scaling,infinity)-minimum;
            if(index<terms_)byPower[powers[1]][static_cast<std::size_t>(index)]=coefficient;
        }
        FieldSeries series(count,coefficients_.zero());
        series.front()=root;
        const auto residual=[&](std::size_t length) {
            FieldSeries out(length,coefficients_.zero());
            for(auto coefficient=byPower.rbegin();coefficient!=byPower.rend();++coefficient) {
                FieldSeries next(coefficient->begin(),coefficient->begin()+static_cast<std::ptrdiff_t>(length));
                for(std::size_t i=0;i<length;++i) {
                    if(out[i].empty())continue;
                    for(std::size_t j=0;j<length-i;++j)
                        if(!series[j].empty())coefficients_.addScaled(next[i+j],field.multiply(out[i],series[j]),{},1);
                }
                out=std::move(next);
            }
            return out;
        };
        for(std::size_t i=1;i<count;++i)
            coefficients_.addScaled(series[i],field.multiply(residual(i+1).back(),inverse),{},-1);
        if(std::ranges::any_of(residual(count),[](const auto& value){return !value.empty();}))
            throw Error(4,"The algebraic ramified series failed its exact residual check.");
        branches.push_back({grid,field.modulus,isolator,std::move(series),false});
    }
};

Json compute(Ring& ring,const Json& request) {
#ifndef PENTA_HAVE_FLINT
    (void)ring;
    (void)request;
    throw Error(4,"Automatic Newton branch discovery requires the optional native FLINT backend.");
#else
    if(ring.ids.size()!=2||request.at("entries").size()!=1||request.contains("refinements"))
        throw Error(1,"Automatic Newton discovery needs one equation, two variables and no manual refinements.");
    differential_operator::requireExact(ring);
    const auto equation=ring.polynomial(request.at("entries").front());
    requireBoundedFactorInput(ring,equation,2,24);
    const auto terms=request.value("terms",12);
    const auto depth=request.value("max_depth",5);
    const auto index=request.value("branch",1);
    const auto at=request.value("at",std::string("zero"));
    const auto generator=request.value("generator",std::string{});
    if(equation.empty()||terms<1||terms>32||depth<0||depth>8||index<1||index>32||
       (at!="zero"&&at!="infinity")||generator.empty()||
       std::ranges::find(ring.ids,generator)!=ring.ids.end())
        throw Error(1,"Use a nonzero equation, fresh generator, 1..32 terms and branch, 0..8 max_depth, and zero or infinity.");
    std::optional<Rational> filter;
    if(request.contains("leading")) {
        const auto value=ring.polynomial(request.at("leading"));
        if(!constantPolynomial(value)||value.empty())
            throw Error(1,"The optional leading filter must be a nonzero rational number.");
        filter=constantCoefficient(value);
    }
    std::optional<Scaling> requested;
    if(request.contains("valuation")||request.contains("ramification")) {
        const auto p=request.value("valuation",0);
        const auto q=request.value("ramification",1);
        if(p < -64 || p > 64 || q<1 || q>16)
            throw Error(1,"Use valuation numerator in -64..64 and ramification from 1 to 16.");
        const auto divisor=std::gcd(p,q);
        requested=Scaling{p/divisor,q/divisor};
    }
    Ring coefficients(ring.context,{{"variables",{generator}},{"order","lex"}});
    Search search(ring,coefficients,terms,depth);
    search.visit(equation,{},at=="infinity",0,filter,requested);
    const bool selected=static_cast<std::size_t>(index)<=search.branches.size();
    auto report=status(selected?"algebraic_certificate_verified":"unresolved",
        "bounded_real_newton_branches_over_current_embedded_field");
    report["outcome"]=selected?"verified":search.unresolved?"branch_unresolved":"branch_not_found";
    report["matching_branches"]=search.branches.size();
    report["branch_count"]=search.branches.size();
    report["unresolved_count"]=search.unresolved;
    report["at"]=at;
    report["generator"]=generator;
    auto summaries=Json::array();
    for(const auto& branch:search.branches) {
        auto summary=Json{{"valuation",branch.valuation()},{"ramification",branch.grid.ramification},{"exact",branch.exact}};
        if(branch.isolator) {
            summary["field_polynomial"]=coefficients.source(branch.modulus);
            summary["isolator"]={branch.isolator->first.str(),branch.isolator->second.str()};
        }
        summaries.push_back(std::move(summary));
    }
    report["branches"]=std::move(summaries);
    if(!selected) return report;
    const auto& branch=search.branches[static_cast<std::size_t>(index-1)];
    const auto offset=static_cast<std::size_t>(branch.grid.exponent-branch.valuation());
    std::vector<Polynomial> entries(offset,coefficients.zero());
    if(branch.exact) {
        const auto known=branch.grid.prefix.empty()?0:branch.grid.prefix.back().first-branch.valuation();
        entries.resize(static_cast<std::size_t>(known)+1,coefficients.zero());
    }
    for(const auto& [exponent,coefficient]:branch.grid.prefix)
        entries[static_cast<std::size_t>(exponent-branch.valuation())]=coefficient;
    entries.insert(entries.end(),branch.coefficients.begin(),branch.coefficients.end());
    report["entries"]=coefficients.sources(entries);
    report["rows"]=entries.size();
    report["columns"]=1;
    report["selected_branch"]=index;
    report["exact_branch"]=branch.exact?1:0;
    report["valuation"]=branch.valuation();
    report["ramification"]=branch.grid.ramification;
    report["residual_order"]=branch.exact?0:branch.grid.residualWeight+terms;
    report["field_degree"]=branch.modulus.empty()?1:degree(branch.modulus.rbegin()->first);
    if(branch.isolator) {
        report["coefficient_domain"]="real_algebraic_power_basis";
        report["field_polynomial"]=coefficients.source(branch.modulus);
        report["field_isolator"]={{"entries",coefficients.sources(
            {coefficients.constant(branch.isolator->first),coefficients.constant(branch.isolator->second)})},
            {"rows",2},{"columns",1}};
    }
    return report;
#endif
}
} // namespace automatic
