// Numerical subspace/cone projection proposes rational witnesses; all decisions use exact arithmetic.
namespace conic_search {

using ExactVector=std::vector<Rational>;
using Vector=std::vector<long double>;
using Layout=std::vector<std::pair<std::size_t,std::size_t>>;

Layout symmetricLayout(std::size_t size) {
    Layout result;
    for(std::size_t i=0;i<size;++i)
        for(std::size_t j=i;j<size;++j)result.emplace_back(i,j);
    return result;
}

struct AffineSpace {
    ExactVector origin;
    ExactRows directions;
};

std::optional<AffineSpace> solveAffine(Ring& ring,ExactRows equations,std::size_t dimension) {
    auto kernel=exactKernel(ring,std::move(equations),dimension+1);
    auto chosen=std::ranges::find_if(kernel.basis,[](const auto& row){return row.back()!=0;});
    if(chosen==kernel.basis.end())return {};
    AffineSpace space;
    for(std::size_t i=0;i<dimension;++i)space.origin.push_back((*chosen)[i]/chosen->back());
    for(const auto& row:kernel.basis) {
        if(&row==&*chosen)continue;
        auto& direction=space.directions.emplace_back();
        for(std::size_t i=0;i<dimension;++i)direction.push_back(row[i]-row.back()*space.origin[i]);
    }
    return space;
}

struct Psd {
    bool valid=false;
    unsigned rank=0;
    Json pivots=Json::array();
};

Psd verifyPsd(Ring& ring,const Layout& layout,std::size_t size,const ExactVector& entries) {
    ExactRows matrix(size,ExactVector(size));
    for(std::size_t cell=0;cell<layout.size();++cell) {
        const auto [i,j]=layout[cell];
        matrix[i][j]=matrix[j][i]=entries[cell];
    }
    Psd result;
    for(std::size_t first=0;first<size;++first) {
        auto pivot=size;
        for(std::size_t i=first;i<size;++i) {
            if(matrix[i][i]<0)return result;
            if(matrix[i][i]>0&&pivot==size)pivot=i;
        }
        if(pivot==size) {
            for(std::size_t i=first;i<size;++i)
                for(std::size_t j=i+1;j<size;++j)
                    if(matrix[i][j]!=0)return result;
            break;
        }
        if(pivot!=first) {
            std::swap(matrix[pivot],matrix[first]);
            for(auto& row:matrix)std::swap(row[pivot],row[first]);
        }
        const auto diagonal=matrix[first][first];
        result.pivots.push_back(diagonal.str());
        ++result.rank;
        for(std::size_t i=first+1;i<size;++i)for(std::size_t j=i;j<size;++j) {
            ring.context.tick();
            matrix[i][j]-=matrix[i][first]*matrix[j][first]/diagonal;
            checkCoefficient(matrix[i][j]);
            matrix[j][i]=matrix[i][j];
        }
    }
    result.valid=true;
    return result;
}

Vector numerical(const ExactVector& input) {
    Vector output;
    for(const auto& value:input) {
        const auto approximation=value.convert_to<long double>();
        if(!std::isfinite(approximation)||std::abs(approximation)>1e60L)
            throw Error(7,"The numerical conic search exceeds its magnitude budget.");
        output.push_back(approximation);
    }
    return output;
}

long double dot(const Layout& layout,const Vector& left,const Vector& right) {
    long double result=0;
    for(std::size_t i=0;i<left.size();++i)
        result+=(layout[i].first==layout[i].second?1:2)*left[i]*right[i];
    return result;
}

void addScaled(Vector& target,const Vector& source,long double scale) {
    for(std::size_t i=0;i<target.size();++i)target[i]+=scale*source[i];
}

struct Axis {
    Vector values,parameters;
};

std::vector<Axis> orthonormal(const Layout& layout,const ExactRows& directions) {
    std::vector<Axis> axes;
    for(std::size_t index=0;index<directions.size();++index) {
        auto value=numerical(directions[index]);
        Vector coefficients(directions.size());
        coefficients[index]=1;
        const auto originalNorm=std::sqrt(dot(layout,value,value));
        for(unsigned pass=0;pass<2;++pass)
            for(const auto& axis:axes) {
                const auto scale=dot(layout,axis.values,value);
                addScaled(value,axis.values,-scale);
                addScaled(coefficients,axis.parameters,-scale);
            }
        const auto norm=std::sqrt(dot(layout,value,value));
        if(norm<=1e-16L*originalNorm||norm==0)continue;
        for(auto& entry:value)entry/=norm;
        for(auto& entry:coefficients)entry/=norm;
        axes.push_back({std::move(value),std::move(coefficients)});
    }
    return axes;
}

Vector projectPsd(Ring& ring,const Layout& layout,std::size_t size,const Vector& input,long double floor) {
    using Matrix=std::vector<Vector>;
    Matrix matrix(size,Vector(size)),vectors(size,Vector(size));
    for(std::size_t i=0;i<size;++i)vectors[i][i]=1;
    for(std::size_t cell=0;cell<layout.size();++cell) {
        const auto [i,j]=layout[cell];
        matrix[i][j]=matrix[j][i]=input[cell];
    }
    for(unsigned sweep=0;sweep<12;++sweep) {
        long double scale=1e-40L,offDiagonal=0;
        for(const auto& row:matrix)
            for(const auto value:row)scale=std::max(scale,std::abs(value));
        for(std::size_t p=0;p<size;++p)
            for(std::size_t q=p+1;q<size;++q) {
                ring.context.tick();
                const auto element=matrix[p][q];
                offDiagonal=std::max(offDiagonal,std::abs(element));
                if(std::abs(element)<=scale*1e-16L)continue;
                const auto angle=std::atan2(2*element,matrix[q][q]-matrix[p][p])/2;
                const auto c=std::cos(angle),s=std::sin(angle);
                const auto pp=matrix[p][p],qq=matrix[q][q];
                matrix[p][p]=c*c*pp-2*c*s*element+s*s*qq;
                matrix[q][q]=s*s*pp+2*c*s*element+c*c*qq;
                matrix[p][q]=matrix[q][p]=0;
                for(std::size_t k=0;k<size;++k) {
                    if(k!=p&&k!=q) {
                        const auto kp=matrix[k][p],kq=matrix[k][q];
                        matrix[k][p]=matrix[p][k]=c*kp-s*kq;
                        matrix[k][q]=matrix[q][k]=s*kp+c*kq;
                    }
                    const auto vp=vectors[k][p],vq=vectors[k][q];
                    vectors[k][p]=c*vp-s*vq;
                    vectors[k][q]=s*vp+c*vq;
                }
            }
        if(offDiagonal<=scale*1e-16L)break;
    }
    Vector projected;
    for(const auto& [i,j]:layout) {
        long double value=0;
        for(std::size_t k=0;k<size;++k)value+=std::max(matrix[k][k],floor)*vectors[i][k]*vectors[j][k];
        projected.push_back(value);
    }
    return projected;
}

Rational approximateRational(long double value) {
    const auto sign=value<0?-1:1;
    const auto magnitude=std::abs(value);
    auto partial=magnitude;
    std::int64_t prevNumerator=0,numeratorValue=1,prevDenominator=1,denominatorValue=0;
    for(unsigned i=0;i<24;++i) {
        if(partial>1000000000)break;
        const auto a=static_cast<std::int64_t>(std::floor(partial));
        if(denominatorValue&&a>(4096-prevDenominator)/denominatorValue)break;
        const auto nextNumerator=a*numeratorValue+prevNumerator;
        const auto nextDenominator=a*denominatorValue+prevDenominator;
        prevNumerator=numeratorValue;
        numeratorValue=nextNumerator;
        prevDenominator=denominatorValue;
        denominatorValue=nextDenominator;
        if(std::abs(static_cast<long double>(numeratorValue)/denominatorValue-magnitude)<=
            1e-9L*std::max(1.0L,magnitude))break;
        const auto rest=partial-a;
        if(rest<=1e-24L)break;
        partial=1/rest;
    }
    return denominatorValue?Rational(sign)*numeratorValue/denominatorValue:Rational(sign)*Integer(std::round(magnitude));
}

struct Witness {
    ExactVector coordinates,parameters;
    Psd psd;
    unsigned iterations;
};

std::optional<Witness> searchCone(Ring& ring,const Layout& layout,std::size_t size,
                                  const AffineSpace& space,unsigned iterations) {
    const auto reconstruct=[&](ExactVector parameters,unsigned iteration)->std::optional<Witness> {
        auto value=space.origin;
        for(std::size_t i=0;i<parameters.size();++i)if(parameters[i]!=0)
            for(std::size_t cell=0;cell<value.size();++cell) {
                ring.context.tick();
                value[cell]+=parameters[i]*space.directions[i][cell];
                checkCoefficient(value[cell]);
            }
        auto positive=verifyPsd(ring,layout,size,value);
        if(!positive.valid)return {};
        return Witness{std::move(value),std::move(parameters),std::move(positive),iteration};
    };
    if(auto witness=reconstruct(ExactVector(space.directions.size()),0))return witness;
    if(space.directions.empty())return {};
    const auto origin=numerical(space.origin);
    const auto axes=orthonormal(layout,space.directions);
    auto point=origin;
    long double scale=1;
    for(const auto coefficient:origin)scale=std::max(scale,std::abs(coefficient));
    Vector parameters(space.directions.size());
    for(unsigned iteration=1;iteration<=iterations;++iteration) {
        const auto floor=iteration<=iterations/2?scale*1e-6L:0.0L;
        auto projected=projectPsd(ring,layout,size,point,floor);
        addScaled(projected,origin,-1);
        point=origin;
        std::ranges::fill(parameters,0);
        for(const auto& axis:axes) {
            const auto weight=dot(layout,projected,axis.values);
            addScaled(point,axis.values,weight);
            addScaled(parameters,axis.parameters,weight);
        }
        if(!std::ranges::all_of(parameters,[](auto value){return std::isfinite(value)&&std::abs(value)<=1e40L;}))
            return {};
        if(iteration!=1&&iteration!=iterations&&iteration%8)continue;
        ExactVector rational;
        for(const auto parameter:parameters)rational.push_back(approximateRational(parameter));
        if(auto witness=reconstruct(std::move(rational),iteration))return witness;
        for(const unsigned bits:{4U,12U,24U,40U}) {
            ExactVector dyadic;
            const Integer denominator=Integer(1)<<bits;
            for(const auto parameter:parameters)
                dyadic.emplace_back(Integer(std::round(std::ldexp(parameter,bits))),denominator);
            if(auto witness=reconstruct(std::move(dyadic),iteration))return witness;
        }
    }
    return {};
}

Json exactVector(const ExactVector& entries) {
    auto result=Json::array();
    for(const auto& value:entries)result.push_back(value.str());
    return result;
}

void addMatrix(Json& report,const Layout& layout,std::size_t size,const Witness& solution) {
    ExactVector entries(size*size);
    for(std::size_t cell=0;cell<layout.size();++cell) {
        const auto [i,j]=layout[cell];
        entries[i*size+j]=entries[j*size+i]=solution.coordinates[cell];
    }
    report["entries"]=exactVector(entries);
    report["rows"]=size;
    report["columns"]=size;
    report["certificate_rank"]=solution.psd.rank;
    report["certificate_pivots"]=solution.psd.pivots.dump();
    report["iterations_used"]=solution.iterations;
    report["verification"]="algebraic_certificate_verified";
}

unsigned budget(const Json& request) {
    const auto iterations=request.value("iterations",192u);
    if(iterations<1||iterations>1024)throw Error(1,"The conic search iteration budget must be in 1..1024.");
    return iterations;
}

Json solveSdp(Ring& ring,const Json& request) {
    const std::size_t size=request.value("rows",0u),n=ring.ids.size();
    const auto& entries=request.at("entries");
    if(size<1||size>10||request.value("columns",0u)!=size||n<1||n>8||
       entries.size()!=size*size||ring.context.approximate()||ring.context.complex())
        throw Error(1,"Supply a symmetric rational affine pencil of order 1..10 in 1..8 real variables.");
    const auto layout=symmetricLayout(size);
    AffineSpace space{ExactVector(layout.size()),ExactRows(n,ExactVector(layout.size()))};
    for(std::size_t cell=0;cell<layout.size();++cell) {
        const auto [i,j]=layout[cell];
        const auto entry=ring.polynomial(entries.at(i*size+j));
        if(i!=j&&entry!=ring.polynomial(entries.at(j*size+i)))
            throw Error(1,"The affine SDP coefficient pencil must be symmetric.");
        for(const auto& [powers,coefficient]:entry) {
            const auto order=degree(powers);
            if(order==0)space.origin[cell]=coefficient;
            else if(order==1) {
                const auto variable=static_cast<std::size_t>(std::ranges::find(powers,1)-powers.begin());
                space.directions[variable][cell]=coefficient;
            } else throw Error(1,"An affine SDP pencil entry cannot have degree above one.");
        }
    }
    if(ring.context.approximate()||!ring.context.conditions().empty())
        throw Error(1,"Affine SDP search requires unconditional rational pencil coefficients.");
    const auto iterations=budget(request);
    auto report=status("unchecked","bounded_affine_primal_or_dual_psd_candidate_search");
    report["outcome"]="conic_search_unresolved";
    report["iterations_used"]=iterations;
    if(const auto solution=searchCone(ring,layout,size,space,iterations)) {
        report["outcome"]="verified_feasible";
        report["primal_point"]=exactVector(solution->parameters).dump();
        addMatrix(report,layout,size,*solution);
        return report;
    }
    auto equations=space.directions;
    equations.push_back(space.origin);
    for(auto& row:equations) {
        for(std::size_t i=0;i<layout.size();++i)if(layout[i].first!=layout[i].second)row[i]*=2;
        row.push_back(0);
    }
    // <F0,Z> = -1, <Fi,Z> = 0 preclude every positive semidefinite F(x).
    equations.back().back()=1;
    if(const auto dualSpace=solveAffine(ring,equations,layout.size())) {
        if(const auto solution=searchCone(ring,layout,size,*dualSpace,iterations)) {
            for(const auto& equation:equations) {
                Rational residual=equation.back();
                for(std::size_t i=0;i<layout.size();++i)residual+=equation[i]*solution->coordinates[i];
                if(residual!=0)throw Error(4,"A conic separating certificate failed exact trace equalities.");
            }
            report["outcome"]="verified_infeasible";
            addMatrix(report,layout,size,*solution);
        }
    }
    return report;
}

Json solveSos(Ring& ring,const Json& request) {
    const auto& entries=request.at("entries");
    if(entries.size()!=1||ring.ids.size()>4||ring.context.approximate()||ring.context.complex())
        throw Error(1,"SOS search requires one exact real polynomial in at most four variables.");
    const auto input=ring.polynomial(entries.front());
    if(ring.context.approximate()||!ring.context.conditions().empty())
        throw Error(1,"SOS search requires an unconditional exact rational polynomial.");
    const auto maximum=std::accumulate(input.begin(),input.end(),0u,[](auto earlier,const auto& term) {
        return std::max(earlier,degree(term.first));
    });
    const auto chosen=request.value("basis_degree",(maximum+1)/2);
    if(chosen>6||2*chosen<maximum)throw Error(1,"Use a Gram basis degree in 0..6 at least half the polynomial degree.");
    auto basis=ansatz(ring,chosen);
    basis.insert(basis.begin(),Monomial{});
    if(basis.size()>12)throw Error(7,"The SOS Gram basis may contain at most 12 monomials.");
    const auto layout=symmetricLayout(basis.size());
    const auto dimension=layout.size();
    std::map<Monomial,ExactVector> coefficients;
    for(std::size_t cell=0;cell<layout.size();++cell) {
        const auto [i,j]=layout[cell];
        const auto powers=productMonomial(basis[i],basis[j]);
        coefficients.try_emplace(powers,dimension+1).first->second[cell]=i==j?1:2;
    }
    for(const auto& [power,value]:input)coefficients.try_emplace(power,dimension+1).first->second.back()=-value;
    ExactRows equations;
    for(auto& row:coefficients)equations.push_back(std::move(row.second));
    const auto iterations=budget(request);
    auto report=status("unchecked","bounded_multivariate_rational_gram_search");
    report["outcome"]="conic_search_unresolved";
    report["iterations_used"]=iterations;
    auto terms=Json::array();
    for(const auto& powers:basis) {
        auto monomial=ring.zero();
        ring.addTerm(monomial,powers,1);
        terms.push_back(ring.source(monomial));
    }
    report["gram_basis"]=terms.dump();
    const auto affine=solveAffine(ring,std::move(equations),dimension);
    if(!affine) {
        report["outcome"]="no_gram_identity";
        report["verification"]="algebraic_certificate_verified";
        return report;
    }
    if(const auto solution=searchCone(ring,layout,basis.size(),*affine,iterations)) {
        auto reconstructed=ring.zero();
        for(std::size_t cell=0;cell<dimension;++cell) {
            const auto [i,j]=layout[cell];
            ring.addTerm(reconstructed,productMonomial(basis[i],basis[j]),
                         Rational(i==j?1:2)*solution->coordinates[cell]);
        }
        if(reconstructed!=input)throw Error(4,"The numerical SOS candidate failed exact polynomial reconstruction.");
        report["outcome"]="verified_sos";
        addMatrix(report,layout,basis.size(),*solution);
    }
    return report;
}

} // namespace conic_search
