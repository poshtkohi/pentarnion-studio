// Included after the exact prime-field Gröbner and projection routines.
using ResidueMatrix=modular_matrix::ResidueMatrix;

constexpr std::size_t maxFinitePrimaryDimension=24;
constexpr Residue maxPrimaryPrime=257;

std::optional<std::vector<Monomial>> finitePrimaryMonomials(
    ModularRing& ring,const Basis& basis,std::size_t variables,std::string& reason) {
    std::vector<Monomial> leading;
    std::vector<bool> pure(variables,false);
    for(const auto& polynomial:basis.generators) {
        const auto& exponent=polynomial.rbegin()->first;
        if(degree(exponent)==0)return std::vector<Monomial>{};
        leading.push_back(exponent);
        for(std::size_t k=0;k<variables;++k)
            if(exponent[k]==degree(exponent))pure[k]=true;
    }
    if(std::ranges::find(pure,false)!=pure.end()) {
        reason="positive_dimensional_quotient";
        return {};
    }
    // Standard monomials form a finite order ideal. Walk its multiplication
    // graph instead of materializing the entire bounding exponent box.
    std::vector<Monomial> monomials{Monomial{}};
    std::set<Monomial> visited{Monomial{}};
    for(std::size_t i=0;i<monomials.size();++i) {
        for(std::size_t axis=0;axis<variables;++axis) {
            auto next=monomials[i];
            ++next[axis];
            ring.context.tick(leading.size()+1);
            if(std::ranges::any_of(leading,[&](const auto& lead){return divides(lead,next);})||
               !visited.insert(next).second)continue;
            if(monomials.size()==maxFinitePrimaryDimension) {
                reason="finite_quotient_limit";
                return {};
            }
            monomials.push_back(next);
        }
    }
    return monomials;
}

class FrobeniusQuotient {
public:
    FrobeniusQuotient(ModularRing& ring,const Basis& basis,const std::vector<Monomial>& monomials)
        :ring_(ring),basis_(basis),monomials_(monomials) {
        for(std::size_t i=0;i<monomials.size();++i)indices_.emplace(monomials[i],i);
    }

    ModularPolynomial monomial(const Monomial& exponent,Residue coefficient=1) const {
        auto result=ring_.zero();
        if(coefficient)result.emplace(exponent,coefficient);
        return result;
    }

    ModularPolynomial multiply(const ModularPolynomial& a,const ModularPolynomial& b) const {
        return ring_.divide(ring_.multiply(a,b),basis_.generators).remainder;
    }

    ModularPolynomial power(ModularPolynomial value,Residue exponent) const {
        auto result=ring_.constant(1);
        for(;exponent;exponent>>=1) {
            if(exponent&1)result=multiply(result,value);
            if(exponent>1)value=multiply(value,value);
        }
        return result;
    }

    ResidueMatrix frobenius(Residue prime) const {
        ResidueMatrix result(monomials_.size(),monomials_.size());
        for(std::size_t i=0;i<monomials_.size();++i)
            setColumn(result,i,power(monomial(monomials_[i]),prime));
        return result;
    }

    void setColumn(ResidueMatrix& matrix,std::size_t index,const ModularPolynomial& value) const {
        for(const auto& [exponent,coefficient]:value) {
            const auto entry=indices_.find(exponent);
            if(entry==indices_.end())throw Error(4,"A quotient normal form retained a nonstandard monomial.");
            matrix(entry->second,index)=coefficient;
        }
    }

    ModularPolynomial column(const ResidueMatrix& matrix,std::size_t index) const {
        auto result=ring_.zero();
        for(std::size_t row=0;row<monomials_.size();++row)
            if(matrix(row,index))result.emplace(monomials_[row],matrix(row,index));
        return result;
    }

private:
    ModularRing& ring_;
    const Basis& basis_;
    const std::vector<Monomial>& monomials_;
    std::map<Monomial,std::size_t> indices_;
};

ResidueMatrix verifiedKernel(const PrimeField& field,const ResidueMatrix& map) {
    const auto reduced=quadratic_field::exactReduce(field,map);
    quadratic_field::checkReduction(field,map,reduced);
    const auto kernel=quadratic_field::exactRightKernel(field,reduced);
    if(quadratic_field::exactProduct(field,map,kernel)!=ResidueMatrix(map.rows,kernel.columns))
        throw Error(4,"Frobenius kernel failed exact multiplication.");
    return kernel;
}

Json primaryRows(ModularRing& ring,const std::vector<Basis>& bases) {
    auto entries=Json::array();
    for(std::size_t i=0;i<bases.size();++i)
        for(auto&& value:ring.sources(bases[i].generators)) {
            entries.push_back(std::to_string(i+1));
            entries.push_back(std::move(value));
        }
    const auto rows=entries.size()/2;
    return {{"entries",std::move(entries)},{"rows",rows},{"columns",2}};
}

struct FinitePrimaryData {
    std::vector<Basis> primary,radicals;
};

Json finitePrimary(Ring& source,ModularRing& ring,Residue prime,const Basis& basis,Json answer,
                   FinitePrimaryData* retained=nullptr) {
    answer["representation"]="prime_field_primary_decomposition";
    answer["complete"]=0;
    answer["component_count"]=0;
    std::string obstruction;
    const auto monomials=finitePrimaryMonomials(ring,basis,source.ids.size(),obstruction);
    if(!monomials) {
        answer["execution"]="partial";
        answer["verification"]="unresolved_primary_decomposition";
        answer["coverage"]="unresolved";
        answer["evidence"]="exact_quotient_scope_checked";
        answer["outcome"]=obstruction;
        return answer;
    }
    const auto dimension=monomials->size();
    answer["quotient_dimension"]=dimension;
    answer["radical_dimension"]=0;
    answer["krull_dimension"]=dimension?0:-1;
    answer["decomposition_method"]="frobenius_finite_quotient";
    if(!dimension) {
        answer["complete"]=1;
        answer["outcome"]="unit_ideal";
        storeProjection(answer,ring,basis);
        // Keep the unit basis in the membership certificate, not as a primary component.
        answer.update(primaryRows(ring,{}));
        return answer;
    }

    PrimeField field(source.context,prime);
    FrobeniusQuotient algebra(ring,basis,*monomials);
    const auto frobenius=algebra.frobenius(prime);
    auto fixedMap=frobenius;
    for(std::size_t i=0;i<dimension;++i)fixedMap(i,i)=field.add(fixedMap(i,i),prime-1);
    const auto fixed=verifiedKernel(field,fixedMap);
    if(!fixed.columns)throw Error(4,"The finite quotient lost the Frobenius-fixed unit.");

    auto stable=frobenius;
    auto nilradical=verifiedKernel(field,stable);
    std::size_t steps=1;
    while(steps<=dimension) {
        auto next=quadratic_field::exactProduct(field,frobenius,stable);
        auto nextKernel=verifiedKernel(field,next);
        if(nextKernel.columns==nilradical.columns)break;
        if(nextKernel.columns<nilradical.columns)
            throw Error(4,"Iterated Frobenius kernels failed dimension monotonicity.");
        stable=std::move(next);
        nilradical=std::move(nextKernel);
        ++steps;
    }
    if(steps>dimension)throw Error(4,"The finite Frobenius kernel did not stabilize.");
    const auto reducedDimension=dimension-nilradical.columns;

    const auto one=ring.constant(1);
    std::vector<ModularPolynomial> projectors{one};
    for(std::size_t coordinate=0;coordinate<fixed.columns&&projectors.size()<fixed.columns;++coordinate) {
        const auto value=algebra.column(fixed,coordinate);
        std::vector<ModularPolynomial> refined;
        for(Residue a=0;a<prime;++a) {
            auto translated=value;
            ring.addScaled(translated,ring.constant(a),{},-1);
            auto selector=one;
            ring.addScaled(selector,algebra.power(std::move(translated),prime-1),{},-1);
            if(selector.empty())continue;
            for(const auto& projector:projectors) {
                auto block=algebra.multiply(projector,selector);
                if(!block.empty())refined.push_back(std::move(block));
            }
        }
        projectors=std::move(refined);
    }
    if(projectors.size()!=fixed.columns)
        throw Error(4,"Frobenius fixed coordinates did not separate every local algebra.");
    auto sum=ring.zero();
    for(std::size_t i=0;i<projectors.size();++i) {
        const auto& e=projectors[i];
        if(algebra.multiply(e,e)!=e)throw Error(4,"A finite primary projector failed idempotence.");
        ring.addScaled(sum,e,{},1);
        for(std::size_t j=0;j<i;++j)
            if(!algebra.multiply(e,projectors[j]).empty())
                throw Error(4,"Finite primary projectors failed orthogonality.");
    }
    if(sum!=one)throw Error(4,"Finite primary projectors did not recover the unit.");

    std::vector<ModularPolynomial> nilpotents;
    for(std::size_t i=0;i<nilradical.columns;++i)nilpotents.push_back(algebra.column(nilradical,i));
    std::vector<Basis> primary,radicals;
    std::size_t primaryTotal=0,residueTotal=0;
    auto lengths=Json::array(),degrees=Json::array(),dimensions=Json::array();
    for(const auto& projector:projectors) {
        auto complement=one;
        ring.addScaled(complement,projector,{},-1);
        auto seeds=basis.generators;
        seeds.push_back(std::move(complement));
        primary.push_back(reducedBasis(ring,seeds));
        seeds.insert(seeds.end(),nilpotents.begin(),nilpotents.end());
        radicals.push_back(reducedBasis(ring,seeds));
        const auto full=finitePrimaryMonomials(ring,primary.back(),source.ids.size(),obstruction);
        const auto reduced=finitePrimaryMonomials(ring,radicals.back(),source.ids.size(),obstruction);
        if(!full||!reduced||reduced->empty()||full->size()%reduced->size())
            throw Error(4,"The finite primary quotient or residue dimensions failed verification.");
        primaryTotal+=full->size();
        residueTotal+=reduced->size();
        dimensions.push_back(full->size());
        degrees.push_back(reduced->size());
        lengths.push_back(full->size()/reduced->size());
    }
    if(primaryTotal!=dimension||residueTotal!=reducedDimension)
        throw Error(4,"The finite primary component dimensions did not recover the original quotient.");
    std::vector<ModularPolynomial> standard;
    for(const auto& monomial:*monomials)standard.push_back(algebra.monomial(monomial));
    answer.update(primaryRows(ring,primary));
    answer.update(Json{{"complete",1},{"outcome","primary_decomposition_certified"},
        {"evidence","exact_frobenius_kernel_and_orthogonal_projectors"},
        {"component_count",projectors.size()},{"radical_dimension",reducedDimension},
        {"radical_components",primaryRows(ring,radicals)},{"projectors",ring.sources(projectors)},
        {"nilradical_generators",ring.sources(nilpotents)},{"frobenius_iterations",steps},
        {"component_lengths",std::move(lengths)},{"component_dimensions",std::move(dimensions)},
        {"residue_degrees",std::move(degrees)},{"input_basis",ring.sources(basis.generators)},
        {"quotient_monomials",ring.sources(standard)},
        {"frobenius_matrix",modular_matrix::representation(source.context,frobenius)},
        {"fixed_basis",modular_matrix::representation(source.context,fixed)},
        {"stable_kernel",modular_matrix::representation(source.context,nilradical)}});
    if(retained)*retained={std::move(primary),std::move(radicals)};
    return answer;
}

#include "symbolic_modular_primary_product.inc"
#include "symbolic_modular_primary_coupled.inc"
