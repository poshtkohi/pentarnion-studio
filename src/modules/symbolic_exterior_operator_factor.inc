// A monic right factor is a rational invariant jet plane of the input companion system.
namespace exterior_factor {
using Subset=std::vector<std::size_t>;
using Coordinates=std::vector<Subset>;
using PolynomialColumn=std::vector<Polynomial>;

Coordinates subsets(std::size_t n,std::size_t k) {
    Coordinates result;
    Subset indices(k);
    std::iota(indices.begin(),indices.end(),0);
    for(;;) {
        result.push_back(indices);
        auto pivot=k;
        while(pivot&&indices[pivot-1]==n-k+pivot-1)--pivot;
        if(!pivot) return result;
        ++indices[--pivot];
        for(auto j=pivot+1;j<k;++j) indices[j]=indices[j-1]+1;
    }
}

std::size_t coordinateIndex(const Coordinates& coordinates,const Subset& subset) {
    const auto found=std::ranges::lower_bound(coordinates,subset);
    if(found==coordinates.end()||*found!=subset)throw Error(4,"An exterior coordinate was not found.");
    return static_cast<std::size_t>(found-coordinates.begin());
}

struct Term {
    std::size_t coordinate;
    RF coefficient;
};
using Action=std::vector<std::vector<Term>>;

Action exteriorAction(ParameterField& field,const Column& input,const Coordinates& coordinates) {
    const auto n=input.size()-1;
    const auto leadingInverse=inverse(field,input.back());
    Column companionRow;
    for(std::size_t j=0;j<n;++j)
        companionRow.push_back(field.negate(field.multiply(leadingInverse,input[j])));
    Action action;
    for(const auto& subset:coordinates) {
        auto& equation=action.emplace_back();
        for(std::size_t slot=0;slot<subset.size();++slot) {
            const auto row=subset[slot];
            const auto insert=[&](std::size_t target,RF coefficient) {
                const auto duplicate=std::ranges::find(subset,target);
                if(coefficient==RF{}||(duplicate!=subset.end()&&target!=row))return;
                auto replaced=subset;
                replaced.erase(replaced.begin()+slot);
                const auto insertion=std::ranges::lower_bound(replaced,target);
                const auto newSlot=static_cast<std::size_t>(insertion-replaced.begin());
                replaced.insert(insertion,target);
                if((slot+newSlot)%2)coefficient=field.negate(std::move(coefficient));
                equation.push_back({coordinateIndex(coordinates,replaced),std::move(coefficient)});
            };
            if(row+1<n)insert(row+1,RF{1,{}});
            else for(std::size_t j=0;j<n;++j)insert(j,companionRow[j]);
        }
    }
    return action;
}

std::vector<PolynomialColumn> determiningSpace(ParameterField& field,const Action& action,
                                               const Polynomial& denominator,const RF& rate,unsigned degree) {
    auto& ring=field.ring;
    const auto fixedDenominator=field.fromFraction({denominator,ring.constant(1)});
    const auto gauge=field.add(field.multiply(metric_geometry::derivative(field,fixedDenominator,0),
                                              inverse(field,fixedDenominator)),field.negate(rate));
    const std::size_t stride=degree+1,n=action.size();
    const auto width=n*stride;
    std::map<std::pair<std::size_t,Monomial>,std::vector<Rational>> coefficients;
    for(std::size_t i=0;i<n;++i) {
        auto terms=action[i];
        if(gauge!=RF{})terms.push_back({i,gauge});
        auto common=ring.constant(1);
        for(const auto& term:terms) {
            const auto fraction=field.toFraction(term.coefficient);
            common=ring.multiply(ring.exactQuotient(common,ring.gcd(common,fraction.denominator)),
                                 fraction.denominator);
        }
        const auto put=[&](const Polynomial& value,std::size_t col,unsigned power,const Rational& scale) {
            Monomial shift{};
            shift[0]=static_cast<std::uint8_t>(power);
            for(const auto& [monomial,coefficient]:value) {
                ring.context.tick();
                const auto key=std::pair{i,productMonomial(monomial,shift)};
                auto& target=coefficients.try_emplace(key,width,0).first->second[col];
                target+=scale*coefficient;
                checkCoefficient(target);
                if(coefficients.size()*width>196608)
                    throw Error(7,"Exterior determining equations exceed 196608 exact coefficients.");
            }
        };
        for(unsigned power=1;power<=degree;++power)
            put(common,i*stride+power,power-1,Rational(power));
        for(const auto& term:terms) {
            const auto fraction=field.toFraction(term.coefficient);
            const auto cleared=ring.multiply(fraction.numerator,ring.exactQuotient(common,fraction.denominator));
            for(unsigned power=0;power<=degree;++power)
                put(cleared,term.coordinate*stride+power,power,-1);
        }
    }
    ExactRows rows;
    for(auto& [key,row]:coefficients) {
        (void)key;
        rows.push_back(std::move(row));
    }
    const auto kernel=exactKernel(ring,std::move(rows),width);
    std::vector<PolynomialColumn> result;
    for(const auto& row:kernel.basis) {
        auto& candidate=result.emplace_back(n,ring.zero());
        for(std::size_t i=0;i<n;++i)for(unsigned power=0;power<=degree;++power) {
            Monomial monomial{};
            monomial[0]=static_cast<std::uint8_t>(power);
            ring.addTerm(candidate[i],monomial,row[i*stride+power]);
        }
    }
    return result;
}

RF determinant(ParameterField& field,std::vector<Column> matrix) {
    const auto n=matrix.size();
    RF result{1,{}};
    for(std::size_t i=0;i<n;++i) {
        auto pivot=i;
        while(pivot<n&&matrix[pivot][i]==RF{})++pivot;
        if(pivot==n)return {};
        if(pivot!=i) {
            std::swap(matrix[i],matrix[pivot]);
            result=field.negate(std::move(result));
        }
        const auto leading=matrix[i][i];
        result=field.multiply(result,leading);
        const auto reciprocal=inverse(field,leading);
        for(std::size_t j=i+1;j<n;++j) {
            if(matrix[j][i]==RF{})continue;
            const auto scale=field.negate(field.multiply(matrix[j][i],reciprocal));
            for(std::size_t k=i+1;k<n;++k)
                matrix[j][k]=field.add(matrix[j][k],field.multiply(scale,matrix[i][k]));
        }
    }
    return result;
}

std::optional<Column> jetPlane(ParameterField& field,const Coordinates& coordinates,
                               const Column& exterior,std::size_t n,std::size_t k) {
    if(exterior.front()==RF{})return {};
    const auto anchorInverse=inverse(field,exterior.front());
    std::vector<Column> graph(n,Column(k));
    for(std::size_t j=0;j<k;++j)graph[j][j]=RF{1,{}};
    for(std::size_t row=k;row<n;++row)for(std::size_t col=0;col<k;++col) {
        auto mask=coordinates.front();
        mask.erase(mask.begin()+col);
        mask.push_back(row);
        auto value=field.multiply(exterior[coordinateIndex(coordinates,mask)],anchorInverse);
        graph[row][col]=(k-1-col)%2?field.negate(std::move(value)):std::move(value);
    }
    for(std::size_t i=0;i<coordinates.size();++i) {
        std::vector<Column> minor;
        for(const auto row:coordinates[i])minor.push_back(graph[row]);
        if(determinant(field,std::move(minor))!=field.multiply(exterior[i],anchorInverse))return {};
    }
    auto divisor=std::move(graph[k]);
    for(auto& coefficient:divisor)coefficient=field.negate(std::move(coefficient));
    divisor.push_back(RF{1,{}});
    return divisor;
}

struct Candidate {
    Column divisor,exterior;
};

std::optional<Candidate> verifyCandidate(ParameterField& field,const Coordinates& coordinates,const Action& action,
                                         const PolynomialColumn& numerator,const Polynomial& denominator,
                                         const RF& rate,std::size_t n,std::size_t k) {
    if(numerator.front().empty())return {};
    auto& ring=field.ring;
    Column exterior;
    for(const auto& polynomial:numerator)
        exterior.push_back(field.fromFraction(canonicalRationalFunction(ring,{polynomial,denominator})));
    auto divisor=jetPlane(field,coordinates,exterior,n,k);
    if(!divisor)return {};
    for(std::size_t i=0;i<action.size();++i) {
        auto value=field.multiply(field.negate(rate),exterior[i]);
        for(const auto& term:action[i])
            value=field.add(value,field.multiply(term.coefficient,exterior[term.coordinate]));
        if(value!=metric_geometry::derivative(field,exterior[i],0))
            throw Error(4,"A decomposable exterior candidate failed its exact differential equations.");
    }
    const auto logWronskian=field.add(rate,field.multiply(metric_geometry::derivative(field,exterior.front(),0),
                                                        inverse(field,exterior.front())));
    if(field.add((*divisor)[k-1],logWronskian)!=RF{})
        throw Error(4,"The reconstructed factor disagrees with its Wronskian logarithmic derivative.");
    return Candidate{std::move(*divisor),std::move(exterior)};
}

std::vector<Rational> rationalQuadraticRoots(const std::array<Rational,3>& coefficients) {
    const auto& [c,b,a]=coefficients;
    if(!a)return b?std::vector<Rational>{-c/b}:std::vector<Rational>{};
    const Rational discriminant=b*b-4*a*c;
    if(discriminant<0)return {};
    const Integer num=numerator(discriminant),den=denominator(discriminant);
    const Integer r=sqrt(num),s=sqrt(den);
    if(r*r!=num||s*s!=den)return {};
    const Rational root=Rational(r)/s;
    std::vector<Rational> values{(-b-root)/(2*a)};
    if(root)values.push_back((-b+root)/(2*a));
    return values;
}

// The first nonzero Plücker coefficient gives a necessary exact quadratic on a projective line.
std::optional<std::array<Rational,3>> lineObstruction(Ring& ring,const Coordinates& coordinates,
    const PolynomialColumn& origin,const PolynomialColumn& slope,std::size_t n,std::size_t k) {
    const auto small=subsets(n,k-1),large=subsets(n,k+1);
    for(const auto& a:small)for(const auto& b:large) {
        std::array<Polynomial,3> coefficients{ring.zero(),ring.zero(),ring.zero()};
        for(std::size_t j=0;j<b.size();++j) {
            auto u=a,v=b;
            const auto insertion=std::ranges::lower_bound(u,b[j]);
            if(insertion!=u.end()&&*insertion==b[j])continue;
            const auto position=static_cast<std::size_t>(insertion-u.begin());
            const int sign=(j+a.size()-position)%2?-1:1;
            u.insert(insertion,b[j]);
            v.erase(v.begin()+j);
            const auto left=coordinateIndex(coordinates,u),right=coordinateIndex(coordinates,v);
            ring.addScaled(coefficients[0],ring.multiply(origin[left],origin[right]),{},sign);
            ring.addScaled(coefficients[1],ring.multiply(origin[left],slope[right]),{},sign);
            ring.addScaled(coefficients[1],ring.multiply(slope[left],origin[right]),{},sign);
            ring.addScaled(coefficients[2],ring.multiply(slope[left],slope[right]),{},sign);
        }
        const auto nonzero=std::ranges::find_if(coefficients,[](const auto& p){return !p.empty();});
        if(nonzero==coefficients.end())continue;
        const auto exponent=nonzero->begin()->first;
        std::array<Rational,3> output;
        for(std::size_t j=0;j<coefficients.size();++j) {
            const auto term=coefficients[j].find(exponent);
            output[j]=term!=coefficients[j].end()?term->second:Rational(0);
        }
        return output;
    }
    return {};
}

struct Decomposability {
    std::optional<Candidate> candidate;
    bool complete;
};

Decomposability findDecomposable(ParameterField& field,const Coordinates& coordinates,const Action& action,
                                  const std::vector<PolynomialColumn>& space,const Polynomial& denominator,
                                  const RF& rate,std::size_t n,std::size_t k) {
    auto& ring=field.ring;
    if(std::ranges::all_of(space,[](const auto& row){return row.front().empty();}))return {{},true};
    for(const auto& v:space)
        if(auto candidate=verifyCandidate(field,coordinates,action,v,denominator,rate,n,k))
            return {std::move(candidate),true};
    std::size_t lines=0;
    for(std::size_t i=0;i<space.size()&&lines<24;++i)
        for(std::size_t j=i+1;j<space.size()&&lines<24;++j) {
            if(space[i].front().empty()&&space[j].front().empty())continue;
            ++lines;
            const auto relation=lineObstruction(ring,coordinates,space[i],space[j],n,k);
            const auto scalars=relation?rationalQuadraticRoots(*relation):std::vector<Rational>{1,-1};
            for(const auto& scale:scalars) {
                auto combined=space[i];
                for(std::size_t l=0;l<combined.size();++l)
                    ring.addScaled(combined[l],space[j][l],{},scale);
                if(auto candidate=verifyCandidate(field,coordinates,action,combined,denominator,rate,n,k))
                    return {std::move(candidate),true};
            }
        }
    return {{},space.size()<=2||k==1||k+1==n};
}

Json compute(Ring& ring,const Json& request) {
    requireDomain(ring);
    ParameterField field{ring};
    const auto input=read(field,request.at("entries"));
    const auto n=input.size()-1;
    const auto factorOrder=request.value("factor_order",0u);
    const auto degree=request.value("degree",6u);
    if(n<2||factorOrder>=n||degree>16)
        throw Error(1,"Exterior factorization requires order at least two, a proper factor order, and degree 0..16.");
    const auto denominator=request.contains("denominator")?
        ring.polynomial(request.at("denominator")):ring.constant(1);
    if(denominator.empty()||denominator.rbegin()->first[0]>8)
        throw Error(1,"The exterior numerator denominator must be a nonzero polynomial of degree at most eight.");
    const auto rate=request.contains("logarithmic_rate")?
        field.fromFraction(readRationalFunction(ring,request.at("logarithmic_rate"))):RF{};
    requireDomain(ring);
    const auto coverage="fixed_rational_exterior_power_ansatz";
    bool complete=true;
    auto attempts=Json::array();
    for(std::size_t k=factorOrder?factorOrder:1;k<=(factorOrder?factorOrder:n-1);++k) {
        std::size_t count=1;
        for(std::size_t i=1;i<=k;++i) count=count*(n-k+i)/i;
        if(count>64||count*(degree+1)>384) {
            if(factorOrder)throw Error(7,"The requested exterior power exceeds 64 coordinates or 384 unknown coefficients.");
            complete=false;
            attempts.push_back({{"order",k},{"outcome","size_limit"}});
            continue;
        }
        const auto coordinates=subsets(n,k);
        const auto action=exteriorAction(field,input,coordinates);
        const auto space=determiningSpace(field,action,denominator,rate,degree);
        attempts.push_back({{"order",k},{"exterior_dimension",count},{"kernel_dimension",space.size()}});
        auto search=findDecomposable(field,coordinates,action,space,denominator,rate,n,k);
        const auto& candidate=search.candidate;
        if(!candidate) {
            complete=complete&&search.complete;
            attempts.back()["outcome"]=space.empty()?"zero_kernel":"no_decomposable_candidate";
            continue;
        }
        const auto divided=divideRight(field,input,candidate->divisor);
        if(order(divided.remainder)>=0)throw Error(4,"A certified exterior jet plane failed exact right-factor recomposition.");
        const auto wronskianParts=field.toFraction(candidate->exterior.front());
        ring.context.condition("nonzero",ring.expression(wronskianParts.numerator));
        auto report=status("algebraic_certificate_verified",coverage);
        report.update(column(field,divided.quotient));
        report["outcome"]="exact_factor";
        report["coefficient_domain"]="rational_function_field";
        report["left_order"]=order(input);
        report["right_order"]=k;
        report["result_order"]=order(divided.quotient);
        report["exterior_dimension"]=count;
        report["exterior_kernel_dimension"]=space.size();
        report["wronskian_witness"]=render(field,candidate->exterior.front());
        report["exterior_vector"]=column(field,candidate->exterior);
        report["right_factor"]=column(field,candidate->divisor);
        report["remainder"]=column(field,divided.remainder);
        report["verification_method"]="exterior_equations_Plucker_minors_and_ordered_recomposition";
        attempts.back()["outcome"]="verified_factor";
        report["exterior_attempts"]=std::move(attempts);
        recordGuards(ring,report,{"exterior_vector","right_factor","remainder"});
        return report;
    }
    auto report=status(complete?"no_match":"partial",coverage);
    report["outcome"]=complete?"no_factor_in_declared_family":"exterior_search_unresolved";
    report["left_order"]=order(input);
    report["exterior_attempts"]=std::move(attempts);
    return report;
}
} // namespace exterior_factor
