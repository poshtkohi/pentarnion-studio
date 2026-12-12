// Exact positive-dimensional prime-field splitting and localization.
using Generators=std::vector<ModularPolynomial>;

struct CoupledLeaf {
    Basis primary,radical;
    std::size_t dimension;
};

struct CoupledPrimary {
    std::vector<CoupledLeaf> leaves;
    Json proof;
};

struct CoupledSearch {
    std::size_t candidates=0;

    bool take() {
        if(candidates>=32)return false;
        ++candidates;
        return true;
    }
};

bool modularContains(ModularRing& ring,const Generators& basis,const Generators& values) {
    return std::ranges::all_of(values,[&](const auto& value){return ring.divide(value,basis).remainder.empty();});
}

bool modularUnit(const Generators& basis) {
    return !basis.empty()&&basis.front().size()==1&&basis.front().begin()->first==Monomial{};
}

bool modularSameIdeal(ModularRing& ring,const Basis& left,const Basis& right) {
    return modularContains(ring,left.generators,right.generators)&&
           modularContains(ring,right.generators,left.generators);
}

Basis eliminateAuxiliary(ModularRing& ring,ModularRing& extended,const Generators& equations) {
    Generators retained;
    for(const auto& polynomial:reducedBasis(extended,equations).generators)
        if(avoidsVariables(polynomial,1))
            retained.push_back(clearAuxiliary(ring,polynomial,{ring.constant(1)}));
    return {std::move(retained),{}};
}

Basis modularSaturation(Ring& source,ModularRing& ring,Residue prime,const Basis& basis,
                        const ModularPolynomial& factor) {
    if(factor.empty())return {{ring.constant(1)},{}};
    if(factor.rbegin()->first==Monomial{})return basis;
    auto auxiliarySource=ideal_decomposition::withAuxiliary(source);
    ModularRing auxiliary(auxiliarySource,prime);
    Generators equations;
    for(const auto& value:basis.generators)equations.push_back(withLeadingAuxiliary(auxiliary,value));
    Monomial exponent{};
    exponent[0]=1;
    auto inverse=auxiliary.constant(prime-1);
    auxiliary.addScaled(inverse,withLeadingAuxiliary(auxiliary,factor),exponent,1);
    equations.push_back(std::move(inverse));
    auto saturated=eliminateAuxiliary(ring,auxiliary,equations);
    if(!modularContains(ring,saturated.generators,basis.generators))
        throw Error(4,"A prime-field saturation did not contain the input ideal.");
    return saturated;
}

Basis modularIntersection(Ring& source,ModularRing& ring,Residue prime,const Basis& left,const Basis& right) {
    if(modularUnit(left.generators))return right;
    if(modularUnit(right.generators))return left;
    if(left.generators.empty()||right.generators.empty())return {};
    auto auxiliarySource=ideal_decomposition::withAuxiliary(source);
    ModularRing auxiliary(auxiliarySource,prime);
    Generators equations;
    Monomial exponent{};
    exponent[0]=1;
    for(const auto& value:left.generators) {
        auto relation=auxiliary.zero();
        auxiliary.addScaled(relation,withLeadingAuxiliary(auxiliary,value),exponent,1);
        equations.push_back(std::move(relation));
    }
    for(const auto& value:right.generators) {
        const auto lifted=withLeadingAuxiliary(auxiliary,value);
        auto relation=lifted;
        auxiliary.addScaled(relation,lifted,exponent,-1);
        equations.push_back(std::move(relation));
    }
    auto intersection=eliminateAuxiliary(ring,auxiliary,equations);
    if(!modularContains(ring,left.generators,intersection.generators)||
       !modularContains(ring,right.generators,intersection.generators))
        throw Error(4,"The prime-field intersection did not lie in both operand ideals.");
    return intersection;
}

struct ModularSplit {
    Basis open,closed;
    unsigned power=0;
};

std::optional<ModularSplit> splitModularIdeal(Ring& source,ModularRing& ring,Residue prime,
                                              const Basis& basis,const ModularPolynomial& factor) {
    if(ring.divide(factor,basis.generators).remainder.empty())return {};
    ModularSplit split{modularSaturation(source,ring,prime,basis,factor),{},0};
    if(modularUnit(split.open.generators))return {};
    if(modularSameIdeal(ring,basis,split.open))return split;
    auto power=ring.constant(1);
    for(unsigned k=1;k<=16;++k) {
        power=ring.multiply(power,factor);
        if(!std::ranges::all_of(split.open.generators,[&](const auto& value) {
            return ring.divide(ring.multiply(power,value),basis.generators).remainder.empty();
        }))continue;
        auto closed=basis.generators;
        closed.push_back(power);
        split.closed=reducedBasis(ring,closed);
        split.power=k;
        if(modularUnit(split.closed.generators)||
           !modularSameIdeal(ring,basis,modularIntersection(source,ring,prime,split.open,split.closed)))
            throw Error(4,"The two prime-field saturation branches did not reconstruct the input.");
        return split;
    }
    return {};
}

void verifyCoupledIntersection(Ring& source,ModularRing& ring,Residue prime,const Basis& original,
                               const std::vector<CoupledLeaf>& leaves) {
    Basis intersection{{ring.constant(1)},{}};
    for(const auto& leaf:leaves) {
        if(modularUnit(leaf.primary.generators)||modularUnit(leaf.radical.generators)||
           !modularContains(ring,leaf.radical.generators,leaf.primary.generators)||
           !modularContains(ring,leaf.primary.generators,original.generators))
            throw Error(4,"A coupled prime-field primary leaf failed its ideal inclusions.");
        intersection=modularIntersection(source,ring,prime,intersection,leaf.primary);
    }
    if(!modularSameIdeal(ring,original,intersection))
        throw Error(4,"The certified coupled prime-field leaves did not recover the original ideal.");
}

struct ModularFactor {
    ModularPolynomial value;
    unsigned power;
};

std::optional<std::vector<ModularFactor>> modularFactors(ModularRing& ring,const ModularPolynomial& polynomial,
                                                        std::size_t dimension,Residue prime) {
#ifdef PENTA_HAVE_FLINT
    if(polynomial.empty()||polynomial.size()>64||std::ranges::any_of(polynomial,[](const auto& term) {
        return degree(term.first)>12;
    }))return {};
    struct Buffers {
        nmod_mpoly_ctx_t context;
        nmod_mpoly_t source,base;
        nmod_mpoly_factor_t factors;

        Buffers(std::size_t dimension,Residue prime) {
            nmod_mpoly_ctx_init(context,static_cast<slong>(dimension),ORD_LEX,static_cast<ulong>(prime));
            nmod_mpoly_init(source,context);
            nmod_mpoly_init(base,context);
            nmod_mpoly_factor_init(factors,context);
        }
        ~Buffers() {
            nmod_mpoly_factor_clear(factors,context);
            nmod_mpoly_clear(base,context);
            nmod_mpoly_clear(source,context);
            nmod_mpoly_ctx_clear(context);
        }
    } work(dimension,prime);
    std::array<ulong,maxVariables> powers{};
    for(const auto& [exponent,value]:polynomial) {
        ring.context.tick();
        std::copy(exponent.begin(),exponent.end(),powers.begin());
        nmod_mpoly_set_coeff_ui_ui(work.source,static_cast<ulong>(value),powers.data(),work.context);
    }
    ring.context.tick();
    if(!nmod_mpoly_factor(work.factors,work.source,work.context))return {};
    ring.context.tick();
    std::vector<ModularFactor> factors;
    auto recomposed=ring.constant(static_cast<Residue>(nmod_mpoly_factor_get_constant_ui(work.factors,work.context)));
    const auto count=nmod_mpoly_factor_length(work.factors,work.context);
    if(count<1||count>12)throw Error(4,"FLINT returned an invalid prime-field factor count.");
    for(slong i=0;i<count;++i) {
        nmod_mpoly_factor_get_base(work.base,work.factors,i,work.context);
        const auto multiplicity=nmod_mpoly_factor_get_exp_si(work.factors,i,work.context);
        auto value=ring.zero();
        for(slong j=0;j<nmod_mpoly_length(work.base,work.context);++j) {
            nmod_mpoly_get_term_exp_ui(powers.data(),work.base,j,work.context);
            Monomial exponent{};
            for(std::size_t axis=0;axis<dimension;++axis) {
                if(powers[axis]>12)throw Error(4,"FLINT returned a prime-field factor outside its degree bound.");
                exponent[axis]=static_cast<std::uint8_t>(powers[axis]);
            }
            ring.addScaled(value,ring.constant(static_cast<Residue>(
                nmod_mpoly_get_term_coeff_ui(work.base,j,work.context))),exponent,1);
        }
        if(value.empty()||value.rbegin()->first==Monomial{}||multiplicity<1||multiplicity>12)
            throw Error(4,"FLINT returned an invalid prime-field factor or multiplicity.");
        for(slong k=0;k<multiplicity;++k)recomposed=ring.multiply(recomposed,value);
        factors.push_back({ring.monic(value),static_cast<unsigned>(multiplicity)});
    }
    if(recomposed!=polynomial)throw Error(4,"Prime-field factors failed exact product reconstruction.");
    return factors;
#else
    (void)ring;(void)polynomial;(void)dimension;(void)prime;
    return std::nullopt;
#endif
}

Generators transferModularBasis(ModularRing& target,const Generators& basis,
                                std::span<const std::size_t> read,std::span<const std::size_t> write) {
    Generators result;
    result.reserve(basis.size());
    for(const auto& polynomial:basis)
        result.push_back(transferAxes(target,polynomial,read,write));
    return result;
}

std::optional<CoupledPrimary> decomposeCoupled(Ring&,ModularRing&,Residue,const Basis&,
                                                CoupledSearch&,unsigned);

std::optional<CoupledPrimary> modularGraphChart(Ring& source,ModularRing& ring,Residue prime,const Basis& basis,
    const ModularPolynomial& relation,const ModularPolynomial& initial,std::size_t axis,CoupledSearch& search,
    unsigned depth) {
    const auto split=splitModularIdeal(source,ring,prime,basis,initial);
    if(!split)return {};
    auto remaining=source.ids;
    remaining.erase(remaining.begin()+static_cast<std::ptrdiff_t>(axis));
    auto eliminationNames=remaining;
    eliminationNames.insert(eliminationNames.begin(),source.ids[axis]);
    Ring elimination(source.context,{{"variables",eliminationNames}});
    Ring contracted(source.context,{{"variables",remaining}});
    ModularRing eliminatedRing(elimination,prime),contractedRing(contracted,prime);
    std::vector<std::size_t> all(source.ids.size()),permutation,outerAxes,innerAxes,eliminatedAxes;
    std::iota(all.begin(),all.end(),std::size_t{0});
    for(const auto index:all) {
        permutation.push_back(index==axis?0:(index<axis?index+1:index));
        if(index==axis)continue;
        outerAxes.push_back(index);
        innerAxes.push_back(innerAxes.size());
        eliminatedAxes.push_back(eliminatedAxes.size()+1);
    }
    const auto eliminated=reducedBasis(eliminatedRing,
        transferModularBasis(eliminatedRing,split->open.generators,all,permutation));
    Basis subideal;
    for(const auto& polynomial:eliminated.generators)
        if(avoidsVariables(polynomial,1))
            subideal.generators.push_back(transferAxes(contractedRing,polynomial,eliminatedAxes,innerAxes));
    auto open=decomposeCoupled(contracted,contractedRing,prime,subideal,search,depth+1);
    if(!open)return {};
    CoupledPrimary result{{},{{"method","localized_linear_graph"},{"coordinate",source.ids[axis]},
        {"relation",ring.sources({relation}).front()},{"initial",ring.sources({initial}).front()},
        {"contracted_basis",contractedRing.sources(subideal.generators)},{"open",std::move(open->proof)},
        {"closed_power",split->power}}};
    for(const auto& leaf:open->leaves) {
        const auto lift=[&](const Basis& smaller) {
            auto lifted=transferModularBasis(ring,smaller.generators,innerAxes,outerAxes);
            lifted.push_back(relation);
            return modularSaturation(source,ring,prime,reducedBasis(ring,lifted),initial);
        };
        auto primary=lift(leaf.primary);
        if(modularUnit(primary.generators))continue;
        auto radical=lift(leaf.radical);
        result.leaves.push_back({std::move(primary),std::move(radical),leaf.dimension});
    }
    verifyCoupledIntersection(source,ring,prime,split->open,result.leaves);
    if(split->power) {
        auto closed=decomposeCoupled(source,ring,prime,split->closed,search,depth+1);
        if(!closed||result.leaves.size()+closed->leaves.size()>ideal_decomposition::componentLimit)return {};
        result.proof["closed"]=std::move(closed->proof);
        for(auto& leaf:closed->leaves)result.leaves.push_back(std::move(leaf));
    }
    verifyCoupledIntersection(source,ring,prime,basis,result.leaves);
    return result;
}

std::optional<CoupledPrimary> decomposeCoupled(Ring& source,ModularRing& ring,Residue prime,const Basis& basis,
                                                CoupledSearch& search,unsigned depth) {
    if(modularUnit(basis.generators))return CoupledPrimary{{},{{"method","unit_ideal"}}};
    FinitePrimaryData data;
    std::string obstruction;
    if(prime<=maxPrimaryPrime) {
        const auto finite=finitePrimary(source,ring,prime,basis,Json::object(),&data);
        if(finite.at("complete")==1) {
            CoupledPrimary result{{},{{"method","frobenius_finite_quotient"},{"certificate",finite}}};
            for(std::size_t i=0;i<data.primary.size();++i)
                result.leaves.push_back({std::move(data.primary[i]),std::move(data.radicals[i]),0});
            return result;
        }
        obstruction=finite.at("outcome").get<std::string>();
    } else {
        // Check dimension without enumerating a prime-field residue space.
        // Large-prime leaves must have an independent exact certificate.
        (void)finitePrimaryMonomials(ring,basis,source.ids.size(),obstruction);
    }
    std::vector<std::size_t> dimensions;
    if(auto product=finiteMonomialProduct(source,ring,prime,basis,Json{{"order","lex"}},&data,&dimensions)) {
        CoupledPrimary result{{},{{"method",product->at("decomposition_method")},{"certificate",std::move(*product)}}};
        for(std::size_t i=0;i<data.primary.size();++i)
            result.leaves.push_back({reducedBasis(ring,data.primary[i].generators),
                reducedBasis(ring,data.radicals[i].generators),dimensions[i]});
        return result;
    }
    if(depth>=6)return {};
    if(basis.generators.size()==1) {
        if(!search.take())return {};
        if(auto factors=modularFactors(ring,basis.generators.front(),source.ids.size(),prime)) {
            CoupledPrimary result{{},{{"method","irreducible_factor_powers"},{"factors",Json::array()}}};
            for(const auto& factor:*factors) {
                const auto radical=Basis{{factor.value},{}};
                auto power=ring.constant(1);
                for(unsigned k=0;k<factor.power;++k)power=ring.multiply(power,factor.value);
                result.leaves.push_back({{{std::move(power)},{}},radical,source.ids.size()-1});
                result.proof["factors"].push_back({{"value",ring.sources(radical.generators).front()},
                                                 {"multiplicity",factor.power}});
            }
            verifyCoupledIntersection(source,ring,prime,basis,result.leaves);
            return result;
        }
    }
    if(obstruction!="positive_dimensional_quotient")return {};
    if(source.ids.size()>1)
        for(const auto& relation:basis.generators)
            for(std::size_t axis=0;axis<source.ids.size();++axis) {
                if(std::ranges::any_of(relation,[&](const auto& term){return term.first[axis]>1;}))continue;
                auto initial=ring.zero();
                for(const auto& [powers,coefficient]:relation) {
                    if(!powers[axis])continue;
                    auto exponent=powers;
                    exponent[axis]=0;
                    ring.addScaled(initial,ring.constant(coefficient),exponent,1);
                }
                if(initial.empty())continue;
                if(!search.take())return {};
                if(auto chart=modularGraphChart(source,ring,prime,basis,relation,initial,axis,search,depth))
                    return chart;
            }
    Generators separators;
    const auto addSeparator=[&](ModularPolynomial value) {
        if(std::ranges::find(separators,value)==separators.end())separators.push_back(std::move(value));
    };
    for(std::size_t axis=0;axis<source.ids.size();++axis) {
        Monomial exponent{};
        exponent[axis]=1;
        auto coordinate=ring.zero();
        ring.addScaled(coordinate,ring.constant(1),exponent,1);
        addSeparator(std::move(coordinate));
    }
    for(const auto& value:basis.generators) {
        if(separators.size()>=16)break;
        if(auto factors=modularFactors(ring,value,source.ids.size(),prime);
           factors&&(factors->size()>1||factors->front().power>1))
            for(auto& factor:*factors)addSeparator(std::move(factor.value));
    }
    for(const auto& separator:separators) {
        if(!search.take())return {};
        auto split=splitModularIdeal(source,ring,prime,basis,separator);
        if(!split||!split->power)continue;
        auto open=decomposeCoupled(source,ring,prime,split->open,search,depth+1);
        if(!open)continue;
        auto closed=decomposeCoupled(source,ring,prime,split->closed,search,depth+1);
        if(!closed||open->leaves.size()+closed->leaves.size()>ideal_decomposition::componentLimit)continue;
        for(auto& leaf:closed->leaves)open->leaves.push_back(std::move(leaf));
        open->proof={{"method","saturation_power_split"},{"separator",ring.sources({separator}).front()},
            {"closed_power",split->power},{"open",std::move(open->proof)},{"closed",std::move(closed->proof)}};
        verifyCoupledIntersection(source,ring,prime,basis,open->leaves);
        return open;
    }
    return {};
}

std::optional<Json> coupledPrimary(Ring& source,ModularRing& ring,Residue prime,const Basis& basis,Json answer) {
    Ring lex(source.context,{{"variables",source.ids}});
    ModularRing lexRing(lex,prime);
    std::vector<std::size_t> axes(source.ids.size());
    std::iota(axes.begin(),axes.end(),std::size_t{0});
    const auto lexBasis=reducedBasis(lexRing,transferModularBasis(lexRing,basis.generators,axes,axes));
    CoupledSearch search;
    auto result=decomposeCoupled(lex,lexRing,prime,lexBasis,search,0);
    if(!result||result->leaves.empty())return {};
    std::vector<CoupledLeaf> irredundant;
    for(std::size_t i=0;i<result->leaves.size();++i) {
        const auto& ideal=result->leaves[i].primary.generators;
        bool redundant=false;
        for(std::size_t j=0;j<result->leaves.size();++j) {
            if(i==j)continue;
            const auto& other=result->leaves[j].primary.generators;
            if(modularContains(lexRing,ideal,other)&&
               (j<i||!modularContains(lexRing,other,ideal))) {
                redundant=true;
                break;
            }
        }
        if(!redundant)irredundant.push_back(result->leaves[i]);
    }
    result->proof["redundant_leaves_removed"]=result->leaves.size()-irredundant.size();
    result->leaves=std::move(irredundant);
    verifyCoupledIntersection(lex,lexRing,prime,lexBasis,result->leaves);
    std::vector<Basis> primary,radicals;
    auto dimensions=Json::array();
    std::size_t krullDimension=0;
    for(const auto& leaf:result->leaves) {
        primary.push_back(reducedBasis(ring,transferModularBasis(ring,leaf.primary.generators,axes,axes)));
        radicals.push_back(reducedBasis(ring,transferModularBasis(ring,leaf.radical.generators,axes,axes)));
        if(primary.back().generators.empty())primary.back().generators.push_back(ring.zero());
        if(radicals.back().generators.empty())radicals.back().generators.push_back(ring.zero());
        dimensions.push_back(leaf.dimension);
        krullDimension=std::max(krullDimension,leaf.dimension);
    }
    answer.update(primaryRows(ring,primary));
    answer.update(Json{{"representation","prime_field_primary_decomposition"},{"complete",1},
        {"outcome","primary_decomposition_certified"},{"evidence","exact_prime_field_primary_intersection"},
        {"decomposition_method","coupled_saturation_and_graph_charts"},
        {"component_count",primary.size()},{"radical_components",primaryRows(ring,radicals)},
        {"quotient_dimension",-1},{"radical_dimension",-1},{"krull_dimension",krullDimension},
        {"component_krull_dimensions",std::move(dimensions)},{"coupled_evidence",std::move(result->proof)},
        {"candidates_examined",search.candidates},{"input_basis",ring.sources(basis.generators)}});
    return answer;
}
