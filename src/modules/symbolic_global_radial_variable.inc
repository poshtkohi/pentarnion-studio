// Included within global_radial_orbits, after exact root isolation.
bool constant(const Polynomial& value) {
    return value.empty()||degree(value.rbegin()->first)==0;
}

bool noNonnegativeZeros(Ring& radial,const Polynomial& polynomial) {
    if(coefficient(polynomial,powers(0))==0)return false;
    if(constant(polynomial))return true;
    const auto simple=radial.exactQuotient(polynomial,radial.gcd(polynomial,radial.derivative(polynomial,0)));
    const auto sequence=sturmSequence(radial,simple);
    return variations(radial,sequence,0)==root_partition::sturmAtInfinity(radial,sequence,false);
}

using Coupling=std::vector<std::vector<Polynomial>>;

struct LiftModel {
    std::vector<Polynomial> forcing;
    Coupling coupling;
    bool constantCoupling=true;
    bool lowerTriangular=true;
    bool upperTriangular=true;
};

std::optional<Polynomial> readRadialCoefficient(Ring& ring,Ring& radial,const Polynomial& ambient,
                                                const Polynomial& radius) {
    auto polynomial=radial.zero();
    for(const auto& [term,value]:ambient) {
        if(std::any_of(term.begin()+1,term.end(),[](auto exponent){return exponent!=0;}))continue;
        if(term[0]%2!=0||term[0]>2*maximumRadialDegree)return {};
        radial.addTerm(polynomial,powers(term[0]/2),value);
    }
    if(ambientRadial(ring,polynomial,radius)!=ambient)return {};
    return polynomial;
}

std::optional<LiftModel> readLifts(Ring& ring,Ring& radial,const std::vector<Polynomial>& field) {
    const auto m=field.size()-2;
    LiftModel model{std::vector<Polynomial>(m,ring.zero()),Coupling(m,std::vector<Polynomial>(m,radial.zero()))};
    const auto radius=squaredRadius(ring);
    for(std::size_t i=0;i<m;++i) {
        std::vector<Polynomial> ambient(m,ring.zero());
        for(const auto& [term,value]:field[i+2]) {
            auto planar=term;
            unsigned liftDegree=0;
            std::size_t liftAxis=0;
            for(std::size_t j=0;j<m;++j) {
                if(term[j+2]!=0)liftAxis=j;
                liftDegree+=term[j+2];
                planar[j+2]=0;
            }
            if(liftDegree>1)return {};
            if(liftDegree==0&&degree(planar)>maximumForcingDegree)return {};
            ring.addTerm(liftDegree==0?model.forcing[i]:ambient[liftAxis],planar,value);
        }
        for(std::size_t j=0;j<m;++j) {
            auto coefficient=readRadialCoefficient(ring,radial,ambient[j],radius);
            if(!coefficient)return {};
            if(!coefficient->empty()) {
                model.constantCoupling=model.constantCoupling&&constant(*coefficient);
                model.lowerTriangular=model.lowerTriangular&&j<=i;
                model.upperTriangular=model.upperTriangular&&j>=i;
            }
            model.coupling[i][j]=std::move(*coefficient);
        }
    }
    return model;
}

ExactMatrix liftAtAxis(const LiftModel& model) {
    const auto n=model.coupling.size();
    ExactMatrix matrix(n,n);
    for(std::size_t i=0;i<n;++i)
        for(std::size_t j=0;j<n;++j)
            matrix(i,j).scalar=coefficient(model.coupling[i][j],powers(0));
    return matrix;
}

LiftSpectrum verifyRadialHyperbolicity(Ring& radial,const LiftModel& model,const ExactMatrix& axisMatrix) {
    if(model.constantCoupling)return certifyLiftSpectrum(radial.context,axisMatrix);
    const auto n=model.coupling.size();
    if(model.lowerTriangular||model.upperTriangular) {
        Json diagonals=Json::array();
        for(std::size_t i=0;i<n;++i) {
            const auto& diagonal=model.coupling[i][i];
            diagonals.push_back(radial.source(diagonal));
            if(!noNonnegativeZeros(radial,diagonal))
                return {false,{{"method","radial_triangular_diag_sturm"},{"failed_diagonal",i+1},
                               {"diagonal_polynomials",std::move(diagonals)}}};
        }
        return {true,{{"method","radial_triangular_diag_sturm"},{"diagonal_polynomials",std::move(diagonals)}}};
    }

    // A common radial multiplier preserves the hyperbolic spectrum away
    // from its zeros. Recover the multiplier uniquely from A(0).
    std::optional<Polynomial> multiplier;
    for(std::size_t i=0;i<n&&!multiplier;++i) {
        for(std::size_t j=0;j<n;++j) {
            if(axisMatrix(i,j).scalar==0)continue;
            auto normalized=radial.zero();
            radial.addScaled(normalized,model.coupling[i][j],{},1/axisMatrix(i,j).scalar);
            multiplier=std::move(normalized);
            break;
        }
    }
    if(multiplier) {
        bool proportional=true;
        for(std::size_t i=0;i<n&&proportional;++i) {
            for(std::size_t j=0;j<n;++j) {
                auto reconstructed=radial.zero();
                radial.addScaled(reconstructed,*multiplier,{},axisMatrix(i,j).scalar);
                if(reconstructed!=model.coupling[i][j]) {
                    proportional=false;
                    break;
                }
            }
        }
        if(proportional&&noNonnegativeZeros(radial,*multiplier)) {
            auto spectrum=certifyLiftSpectrum(radial.context,axisMatrix);
            spectrum.certificate["method"]="nonvanishing_radial_rescaling";
            spectrum.certificate["multiplier"]=radial.source(*multiplier);
            return spectrum;
        }
    }

    // For s>=0, the sums of absolute monomial coefficients bound the
    // off-diagonal magnitudes. A strict row margin rules out an
    // imaginary-axis eigenvalue by testing the largest eigenvector entry.
    Json margins=Json::array();
    for(std::size_t i=0;i<n;++i) {
        const auto initialSign=axisMatrix(i,i).scalar<0?-1:1;
        auto margin=radial.zero();
        radial.addScaled(margin,model.coupling[i][i],{},initialSign);
        for(std::size_t j=0;j<n;++j) {
            if(i==j)continue;
            for(const auto& [term,value]:model.coupling[i][j])
                radial.addTerm(margin,term,-abs(value));
        }
        margins.push_back(radial.source(margin));
        if(coefficient(margin,powers(0))<=0||!noNonnegativeZeros(radial,margin))
            return {false,{{"method","radial_row_dominance_sturm"},{"failed_row",i+1},
                           {"margin_polynomials",std::move(margins)}}};
    }
    return {true,{{"method","radial_row_dominance_sturm"},{"margin_polynomials",std::move(margins)}}};
}

struct RadiusIntervals {
    Json orbitRoots=Json::array(),stationaryRoots=Json::array(),periodRows=Json::array(),variations;
    bool continuum=false,stationaryContinuum=false;
};

std::pair<Rational,Rational> hornerBounds(const Polynomial& value,const Rational& a,const Rational& b) {
    Rational low=0,high=0;
    for(unsigned exponent=degree(value.rbegin()->first)+1;exponent--!=0;) {
        const std::array<Rational,4> products{low*a,low*b,high*a,high*b};
        const auto [minimum,maximum]=std::minmax_element(products.begin(),products.end());
        const auto term=coefficient(value,powers(exponent));
        low=*minimum+term;
        high=*maximum+term;
        checkCoefficient(low);
        checkCoefficient(high);
    }
    return {low,high};
}

std::array<std::string,2> periodBounds(Ring& radial,const Polynomial& angular,Json& root) {
    Rational a(root.at("left").get<std::string>()),b(root.at("right").get<std::string>());
    const auto factor=radial.polynomial(root.at("polynomial_source"));
    const auto effectiveRate=radial.divide(angular,{factor}).remainder;
    if(effectiveRate.empty())throw Error(4,"An admitted radius has a vanishing angular-rate remainder.");
    const auto sturm=sturmSequence(radial,factor);
    for(unsigned refinement=0;refinement<256;++refinement) {
        radial.context.tick();
        const auto [low,high]=hornerBounds(effectiveRate,a,b);
        if(low>0||high<0) {
            const Rational minimum=low>0?low:-high;
            const Rational maximum=low>0?high:-low;
            root["angular_sign"]=low>0?1:-1;
            root["angular_lower"]=low.str();
            root["angular_upper"]=high.str();
            root["angular_enclosure_radius_left"]=a.str();
            root["angular_enclosure_radius_right"]=b.str();
            const Rational lowerPeriod=2/maximum,upperPeriod=2/minimum;
            return {lowerPeriod.str(),upperPeriod.str()};
        }
        const Rational midpoint=(a+b)/2;
        if(atPoint(radial,factor,midpoint)==0) {
            // This bracket contains only one root, so the exact rational
            // midpoint describes the same root as the original isolator.
            a=b=midpoint;
        } else if(variations(radial,sturm,a)>variations(radial,sturm,midpoint)) b=midpoint;
        else a=midpoint;
    }
    throw Error(7,"Exact period bounds could not separate an angular rate from zero in 256 refinements.");
}

RadiusIntervals classifyRadii(Ring& radial,const RadialLaw& law) {
    RadiusIntervals answer;
    if(law.drift.empty()) {
        answer.continuum=!law.angular.empty();
        answer.stationaryContinuum=law.angular.empty();
        if(!law.angular.empty()) {
            answer.stationaryRoots=positiveRoots(radial,law.angular,answer.variations);
            // At a center these brackets isolate angular stops, so the
            // signs tested by the isolator do not describe radial drift.
            for(auto& root:answer.stationaryRoots) {
                root.erase("radial_inward_left");
                root.erase("radial_inward_right");
            }
        }
        return answer;
    }
    auto allRadii=positiveRoots(radial,law.drift,answer.variations);
    const auto common=radial.gcd(law.drift,law.angular);
    const auto simple=radial.exactQuotient(common,radial.gcd(common,radial.derivative(common,0)));
    const auto commonSturm=sturmSequence(radial,simple);
    for(auto& root:allRadii) {
        const Rational a(root.at("left").get<std::string>()),b(root.at("right").get<std::string>());
        const bool stationary=variations(radial,commonSturm,a)>variations(radial,commonSturm,b);
        auto& destination=stationary?answer.stationaryRoots:answer.orbitRoots;
        root["index"]=destination.size()+1;
        if(!stationary) {
            const auto bounds=periodBounds(radial,law.angular,root);
            answer.periodRows.push_back(bounds[0]);
            answer.periodRows.push_back(bounds[1]);
        }
        destination.push_back(std::move(root));
    }
    return answer;
}

Json radiusTable(const Json& roots) {
    Json rows=Json::array();
    for(const auto& root:roots) {
        rows.push_back(root.at("left"));
        rows.push_back(root.at("right"));
        rows.push_back(root.at("multiplicity").dump());
    }
    return {{"rows",roots.size()},{"columns",3},{"entries",std::move(rows)}};
}

struct LiftDenominator {
    std::vector<Polynomial> numerators;
    Polynomial denominator;
};

// Fraction-free elimination in Q[s]. The pivots are nonzero at s=0
// by selecting rows using the invertible matrix evaluated on the axis.
LiftDenominator solveLiftBlock(Ring& radial,const Coupling& original) {
    const auto n=original.size();
    auto matrix=original;
    auto previous=radial.constant(1);
    for(std::size_t k=0;k<n;++k) {
        std::size_t pivotRow=k;
        while(pivotRow<n&&coefficient(matrix[pivotRow][k],powers(0))==0)++pivotRow;
        if(pivotRow==n)throw Error(4,"The verified transverse lift has a singular axial mode system.");
        if(pivotRow!=k)std::swap(matrix[k],matrix[pivotRow]);
        const auto& pivot=matrix[k][k];
        for(std::size_t i=k+1;i<n;++i) {
            for(std::size_t j=k+1;j<=n;++j) {
                auto entry=radial.multiply(pivot,matrix[i][j]);
                radial.addScaled(entry,radial.multiply(matrix[i][k],matrix[k][j]),{},-1);
                matrix[i][j]=radial.exactQuotient(std::move(entry),previous);
            }
            matrix[i][k]=radial.zero();
        }
        previous=pivot;
    }
    const auto& determinant=matrix[n-1][n-1];
    if(!noNonnegativeZeros(radial,determinant))
        throw Error(4,"The transverse mode denominator has a nonnegative zero despite the verified spectrum.");
    std::vector<Polynomial> solution(n,radial.zero());
    for(std::size_t i=n;i--!=0;) {
        auto numerator=radial.multiply(determinant,matrix[i][n]);
        for(std::size_t j=i+1;j<n;++j)
            radial.addScaled(numerator,radial.multiply(matrix[i][j],solution[j]),{},-1);
        solution[i]=radial.exactQuotient(std::move(numerator),matrix[i][i]);
    }
    for(std::size_t i=0;i<n;++i) {
        auto recovered=radial.zero();
        for(std::size_t j=0;j<n;++j)
            radial.addScaled(recovered,radial.multiply(original[i][j],solution[j]),{},1);
        if(recovered!=radial.multiply(original[i][n],determinant))
            throw Error(4,"The lifted graph failed its exact rational rotation identity.");
    }
    return {std::move(solution),determinant};
}

// Evaluate a polynomial in arbitrary symbolic expressions by balanced addition.
Expr substitute(ScalarContext& context,const Polynomial& polynomial,std::span<const Expr> coordinates) {
    if(polynomial.empty())return context.integer(0);
    std::vector<Expr> terms;
    terms.reserve(polynomial.size());
    for(const auto& [powers,value]:polynomial) {
        auto term=context.rational(value.str());
        for(std::size_t i=0;i<coordinates.size();++i)
            if(powers[i])term=context.mul(term,context.pow(coordinates[i],powers[i]));
        terms.push_back(std::move(term));
    }
    while(terms.size()>1) {
        std::size_t write=0;
        for(std::size_t read=0;read<terms.size();read+=2) {
            auto term=read+1==terms.size()?terms[read]:context.add(terms[read],terms[read+1]);
            terms[write++]=std::move(term);
        }
        terms.resize(write);
    }
    return terms.front();
}

struct RationalLiftGraph {
    Json graph=Json::array(),embedding=Json::array(),denominators=Json::array();
};

RationalLiftGraph solveVariableLifts(Ring& ring,Ring& radial,const LiftModel& model,
                                    const Polynomial& angular,const std::vector<Polynomial>& inverse) {
    auto& c=ring.context;
    const auto n=model.forcing.size();
    const auto x=c.variable(ring.ids[0]),y=c.variable(ring.ids[1]);
    const std::array<Expr,1> argument{c.add(c.pow(x,2),c.pow(y,2))};
    std::vector<Expr> graph(n,c.integer(0));
    RationalLiftGraph output;
    unsigned highestDegree=0;
    for(const auto& component:model.forcing)
        for(const auto& term:component)highestDegree=std::max(highestDegree,degree(term.first));
    for(unsigned d=0;d<=highestDegree;++d) {
        const std::size_t width=d+1,total=n*width;
        Coupling equation(total,std::vector<Polynomial>(total+1,radial.zero()));
        bool nonzero=false;
        for(std::size_t i=0;i<n;++i) {
            for(unsigned j=0;j<=d;++j) {
                const auto col=i*width+j;
                if(j>0)radial.addScaled(equation[col-1][col],angular,{},-Rational(j));
                if(j<d)radial.addScaled(equation[col+1][col],angular,{},Rational(d-j));
                const auto rhs=coefficient(model.forcing[i],powers(j,d-j));
                equation[col][total]=radial.constant(rhs);
                nonzero=nonzero||rhs!=0;
                for(std::size_t k=0;k<n;++k)
                    radial.addScaled(equation[col][k*width+j],model.coupling[i][k],{},-1);
            }
        }
        if(!nonzero)continue;
        const auto mode=solveLiftBlock(radial,equation);
        output.denominators.push_back({{"mode_degree",d},{"nonnegative_roots",0},
                                       {"denominator",radial.source(mode.denominator)}});
        const auto denominator=substitute(c,mode.denominator,argument);
        for(std::size_t i=0;i<n;++i) {
            auto numerator=c.integer(0);
            for(unsigned j=0;j<=d;++j) {
                auto term=substitute(c,mode.numerators[i*width+j],argument);
                term=c.mul(term,c.mul(c.pow(x,j),c.pow(y,d-j)));
                numerator=c.add(numerator,term);
            }
            graph[i]=c.add(graph[i],c.div(numerator,denominator));
        }
    }
    for(const auto& entry:graph)output.graph.push_back(c.source(entry));
    std::vector<Expr> wholeGraph{x,y};
    wholeGraph.insert(wholeGraph.end(),graph.begin(),graph.end());
    if(inverse.empty()) {
        for(const auto& coordinate:wholeGraph)output.embedding.push_back(c.source(coordinate));
    } else {
        for(const auto& coordinate:inverse)output.embedding.push_back(c.source(substitute(c,coordinate,wholeGraph)));
    }
    return output;
}

