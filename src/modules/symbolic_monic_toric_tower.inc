struct MonicTowerRelation {
    std::size_t axis;
    unsigned degree;
    Monomial rhs;
};

struct MonicTowerShape {
    std::vector<MonicTowerRelation> relations;
    std::vector<std::size_t> free;
};

std::optional<MonicTowerShape> readMonicTower(Ring& ring,const std::vector<Polynomial>& compact) {
    if(compact.size()<2||compact.size()>=ring.ids.size())return {};
    MonicTowerShape shape;
    std::array<bool,maxVariables> constrained{};
    for(const auto& polynomial:compact) {
        ring.context.tick();
        if(polynomial.size()!=2||polynomial.rbegin()->second!=1||polynomial.begin()->second!=-1||
           support(polynomial.rbegin()->first)!=1)return {};
        const auto& leading=polynomial.rbegin()->first;
        const auto axis=static_cast<std::size_t>(std::ranges::find_if(leading,[](auto e){return e!=0;})-leading.begin());
        const unsigned power=leading[axis];
        if(power<2||constrained[axis])return {};
        constrained[axis]=true;
        shape.relations.push_back({axis,power,polynomial.begin()->first});
    }
    for(std::size_t axis=0;axis<ring.ids.size();++axis)
        if(!constrained[axis])shape.free.push_back(axis);
    for(const auto& relation:shape.relations)
        for(std::size_t axis=0;axis<ring.ids.size();++axis)
            if(constrained[axis]&&relation.rhs[axis]!=0)return {};
    return shape;
}

#include "symbolic_monic_laurent_tower.inc"

// Use the inexpensive monomial embedding for coprime towers and the
// verified Laurent lattice when the coprimality test does not apply.
std::optional<Decomposition> monicToricTower(Ring& ring,const std::vector<Polynomial>& compact) {
    const auto shape=readMonicTower(ring,compact);
    if(!shape)return {};
    const auto& [relations,free]=*shape;
    std::uint64_t scale=1;
    for(const auto& relation:relations) {
        auto content=relation.degree;
        for(const auto exponent:relation.rhs)content=std::gcd(content,static_cast<unsigned>(exponent));
        if(content!=1||std::gcd(scale,static_cast<std::uint64_t>(relation.degree))!=1)
            return tryMonicLaurentTower(ring,compact,*shape);
        scale*=relation.degree;
    }
    std::vector<std::vector<std::uint64_t>> exponents(ring.ids.size(),std::vector<std::uint64_t>(free.size(),0));
    for(std::size_t j=0;j<free.size();++j)exponents[free[j]][j]=scale;
    auto boundAxes=Json::array(),baseAxes=Json::array(),powers=Json::array();
    for(const auto axis:free)baseAxes.push_back(axis+1);
    for(const auto& relation:relations) {
        boundAxes.push_back(relation.axis+1);
        powers.push_back(relation.degree);
        for(std::size_t j=0;j<free.size();++j) {
            ring.context.tick();
            exponents[relation.axis][j]=scale/relation.degree*relation.rhs[free[j]];
        }
    }

    // Normal monomials have constrained exponents a_i < d_i. Equality of
    // their images, reduced modulo d_i in every parameter coordinate,
    // forces a_i to agree by the two coprimality checks. The free powers
    // then agree as well. This proves injectivity and hence primeness.
    Decomposition result;
    result.components.push_back({compact,compact});
    result.method="monic_toric_tower_prime";
    result.text="The monic binomial tower embeds injectively in a polynomial ring, certifying one prime component.";
    result.details={{"toric_certificate","injective_monomial_parameter_map"},
        {"toric_scale",scale},{"toric_constrained_columns",std::move(boundAxes)},
        {"toric_base_columns",std::move(baseAxes)},{"toric_degrees",std::move(powers)},
        {"toric_exponents",std::move(exponents)}};
    return result;
}
