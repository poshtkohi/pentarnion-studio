namespace poisson_synthesis {
using Pair=std::pair<std::size_t,std::size_t>;

Polynomial boundedPolynomial(Ring& ring,const Json& source) {
    auto value=ring.polynomial(source);
    if(value.size()>128||std::any_of(value.begin(),value.end(),[](const auto& term) {
        return degree(term.first)>16;
    }))throw Error(7,"A Poisson synthesis operand exceeds degree 16 or 128 terms.");
    return value;
}

struct Synthesis {
    std::vector<Polynomial> coefficients,directions;
    std::optional<Polynomial> multiplier,potential;
    std::vector<Polynomial> potentialDirections;
    bool matched=false,unique=false,freeMultiplier=false;
};

Synthesis constant(Ring& ring,const std::vector<Pair>& pairs,
                   const std::vector<Polynomial>& gradient,
                   const std::vector<Polynomial>& target) {
    const auto width=pairs.size()+1;
    std::map<std::pair<std::size_t,Monomial>,std::vector<Rational>> equations;
    const auto insert=[&](std::size_t row,std::size_t column,const Polynomial& value,int sign) {
        for(const auto& [powers,coefficient]:value) {
            ring.context.tick();
            auto& equation=equations.try_emplace({row,powers},width,0).first->second;
            equation[column]+=sign*coefficient;
            checkCoefficient(equation[column]);
            if(equations.size()>2048)throw Error(7,"Poisson synthesis exceeds 2048 exact coefficient equations.");
        }
    };
    for(std::size_t k=0;k<pairs.size();++k) {
        const auto [i,j]=pairs[k];
        insert(i,k,gradient[j],1);
        insert(j,k,gradient[i],-1);
    }
    for(std::size_t i=0;i<target.size();++i)insert(i,width-1,target[i],-1);
    ExactRows rows;
    for(auto& [key,row]:equations) {
        (void)key;
        rows.push_back(std::move(row));
    }
    const auto kernel=exactKernel(ring,rows,width);
    for(const auto& v:kernel.basis)for(const auto& row:rows) {
        Rational residual=0;
        for(std::size_t i=0;i<width;++i) {
            ring.context.tick();
            residual+=row[i]*v[i];
            checkCoefficient(residual);
        }
        if(residual!=0)throw Error(4,"The exact Poisson determining-system kernel failed verification.");
    }
    const auto particular=std::find_if(kernel.basis.begin(),kernel.basis.end(),
                                      [](const auto& row){return row.back()!=0;});
    if(particular==kernel.basis.end())return {};
    Synthesis answer;
    answer.matched=true;
    answer.unique=kernel.basis.size()==1;
    for(std::size_t k=0;k<pairs.size();++k)
        answer.coefficients.push_back(ring.constant(particular->at(k)/particular->back()));
    for(const auto& v:kernel.basis) {
        if(&v==&*particular)continue;
        for(std::size_t k=0;k<pairs.size();++k)
            answer.directions.push_back(ring.constant(v[k]-v.back()*particular->at(k)/particular->back()));
    }
    return answer;
}

std::vector<Polynomial> potentialTensor(Ring& ring,const Polynomial& potential) {
    auto negativeY=ring.zero();
    ring.addScaled(negativeY,ring.derivative(potential,1),{},-1);
    return {ring.derivative(potential,2),std::move(negativeY),ring.derivative(potential,0)};
}

std::vector<Polynomial> tensorAction(Ring& ring,const std::vector<Polynomial>& coefficients,
                                     const std::vector<Polynomial>& gradient) {
    std::vector<Polynomial> field(gradient.size(),ring.zero());
    std::size_t k=0;
    for(std::size_t i=0;i<gradient.size();++i)
        for(std::size_t j=i+1;j<gradient.size();++j,++k) {
            ring.addScaled(field[i],ring.multiply(coefficients[k],gradient[j]),{},1);
            ring.addScaled(field[j],ring.multiply(coefficients[k],gradient[i]),{},-1);
        }
    return field;
}

Synthesis discoverPotential(Ring& ring,unsigned limit,const std::vector<Polynomial>& gradient,
                            const std::vector<Polynomial>& target) {
    const auto monomials=ansatz(ring,limit);
    const auto width=monomials.size()+1;
    std::map<std::pair<std::size_t,Monomial>,std::vector<Rational>> equations;
    const auto insert=[&](std::size_t column,const std::vector<Polynomial>& field,int sign) {
        for(std::size_t i=0;i<field.size();++i)for(const auto& [powers,coefficient]:field[i]) {
            ring.context.tick();
            auto& row=equations.try_emplace({i,powers},width,0).first->second;
            row[column]=sign*coefficient;
            if(equations.size()>2048)
                throw Error(7,"Poisson potential synthesis exceeds 2048 exact coefficient equations.");
        }
    };
    for(std::size_t i=0;i<monomials.size();++i) {
        auto candidate=ring.zero();
        ring.addTerm(candidate,monomials[i],1);
        insert(i,tensorAction(ring,potentialTensor(ring,candidate),gradient),1);
    }
    insert(width-1,target,-1);
    ExactRows rows;
    for(auto& [key,row]:equations) {
        (void)key;
        rows.push_back(std::move(row));
    }
    const auto kernel=exactKernel(ring,std::move(rows),width);
    const auto particular=std::ranges::find_if(kernel.basis,[](const auto& vector){return vector.back()!=0;});
    if(particular==kernel.basis.end())return {};
    Synthesis answer;
    answer.matched=true;
    answer.unique=kernel.basis.size()==1;
    auto potential=ring.zero();
    for(std::size_t i=0;i<monomials.size();++i)
        ring.addTerm(potential,monomials[i],particular->at(i)/particular->back());
    answer.coefficients=potentialTensor(ring,potential);
    answer.potential=std::move(potential);
    for(const auto& vector:kernel.basis) {
        if(&vector==&*particular)continue;
        auto direction=ring.zero();
        for(std::size_t i=0;i<monomials.size();++i)
            ring.addTerm(direction,monomials[i],vector[i]-vector.back()*particular->at(i)/particular->back());
        const auto image=tensorAction(ring,potentialTensor(ring,direction),gradient);
        if(direction.empty()||std::ranges::any_of(image,[](const auto& entry){return !entry.empty();}))
            throw Error(4,"A Poisson potential family direction failed the exact homogeneous identity.");
        answer.potentialDirections.push_back(std::move(direction));
    }
    return answer;
}

Synthesis tensorMultiplier(Ring& ring,const std::vector<Polynomial>& coefficients,
    const std::vector<Polynomial>& gradient,const std::vector<Polynomial>& target) {
    const auto image=tensorAction(ring,coefficients,gradient);
    const auto first=std::find_if(image.begin(),image.end(),[](const auto& value){return !value.empty();});
    Synthesis answer;
    auto multiplier=ring.zero();
    if(first==image.end()) {
        if(std::any_of(target.begin(),target.end(),[](const auto& value){return !value.empty();}))return {};
        answer.freeMultiplier=true;
        answer.unique=std::all_of(coefficients.begin(),coefficients.end(),
                                  [](const auto& value){return value.empty();});
    } else {
        auto quotient=ring.divide(target[static_cast<std::size_t>(first-image.begin())],{*first});
        if(!quotient.remainder.empty())return {};
        multiplier=std::move(quotient.quotients.front());
        for(std::size_t i=0;i<image.size();++i)
            if(ring.multiply(multiplier,image[i])!=target[i])return {};
        answer.unique=true;
    }
    for(const auto& value:coefficients)answer.coefficients.push_back(ring.multiply(multiplier,value));
    answer.multiplier=std::move(multiplier);
    answer.matched=true;
    return answer;
}

Synthesis discoverPotentialAndMultiplier(Ring& ring,unsigned potentialDegree,unsigned multiplierDegree,
    const std::vector<Polynomial>& gradient,const std::vector<Polynomial>& target) {
    const auto first=std::ranges::find_if(target,[](const auto& entry){return !entry.empty();});
    if(first==target.end()) {
        Synthesis answer;
        answer.matched=true;
        answer.coefficients.resize(3,ring.zero());
        answer.multiplier=ring.zero();
        auto coordinate=Monomial{};
        coordinate[0]=1;
        answer.potential=ring.zero();
        ring.addTerm(*answer.potential,coordinate,1);
        return answer;
    }
    // Any nonzero polynomial multiplier divides every nonzero component of the target.
    // Normalize it to monic, transferring its scalar factor into the potential.
    const auto base=ring.monic(*first);
    std::vector<PolynomialFactor> factors;
    if(multiplierDegree>0&&!constantPolynomial(base)) {
        requireBoundedFactorInput(ring,base,3,16);
        factors=factorWithFlint(ring,base,false,16);
        auto product=ring.constant(1);
        for(const auto& factor:factors)
            product=ring.multiply(product,ring.power(factor.value,factor.multiplicity));
        if(product!=base)throw Error(4,"The candidate Poisson multiplier factorization did not recompose.");
    }
    std::vector<Polynomial> divisors{ring.constant(1)};
    for(const auto& factor:factors) {
        const auto count=divisors.size();
        for(std::size_t i=0;i<count;++i) {
            auto candidate=divisors[i];
            for(unsigned exponent=1;exponent<=factor.multiplicity;++exponent) {
                candidate=ring.multiply(candidate,factor.value);
                if(std::ranges::any_of(candidate,[&](const auto& term){return degree(term.first)>multiplierDegree;}))break;
                if(divisors.size()>=256)throw Error(7,"Poisson multiplier search exceeds 256 normalized divisors.");
                divisors.push_back(candidate);
            }
        }
    }
    for(const auto& multiplier:divisors) {
        std::vector<Polynomial> quotient;
        for(const auto& component:target) {
            auto divided=ring.divide(component,{multiplier});
            if(!divided.remainder.empty())break;
            quotient.push_back(std::move(divided.quotients.front()));
        }
        if(quotient.size()!=target.size())continue;
        auto answer=discoverPotential(ring,potentialDegree,gradient,quotient);
        if(!answer.matched)continue;
        for(auto& entry:answer.coefficients)entry=ring.multiply(multiplier,entry);
        answer.multiplier=multiplier;
        // The returned directions apply to this multiplier. Other divisors may yield other families.
        answer.unique=false;
        return answer;
    }
    return {};
}

bool involutive(Ring& ring,const std::vector<Polynomial>& flow,const std::vector<Polynomial>& frame,
                const std::vector<Polynomial>& tensor) {
    const auto n=flow.size();
    std::vector<Polynomial> bracket;
    for(std::size_t i=0;i<n;++i) {
        auto value=lieDerivative(ring,frame[i],flow);
        ring.addScaled(value,lieDerivative(ring,flow[i],frame),{},-1);
        bracket.push_back(std::move(value));
    }
    for(std::size_t i=0;i<n;++i)for(std::size_t j=i+1;j<n;++j)for(std::size_t k=j+1;k<n;++k) {
        auto component=ring.multiply(tensor[i*n+j],bracket[k]);
        ring.addScaled(component,ring.multiply(tensor[j*n+k],bracket[i]),{},1);
        ring.addScaled(component,ring.multiply(tensor[i*n+k],bracket[j]),{},-1);
        if(!component.empty())return false;
    }
    return true;
}

Json rankTwo(Ring& ring,const Json& request) {
    const auto n=ring.ids.size();
    const auto degree=request.value("hamiltonian_degree",2u);
    const auto frameDegree=request.value("frame_degree",1u);
    if(n<2||n>6||request.at("entries").size()!=n||degree<1||degree>4||frameDegree>2||
       ring.context.complex()||ring.context.approximate()||!ring.context.conditions().empty()||
       request.value("rank_two",0L)!=1||request.contains("casimir")||request.contains("casimir_degree")||
       request.contains("multiplier_degree")||request.contains("planar_polynomial"))
        throw Error(1,"Rank-two synthesis uses a polynomial field on 2..6 coordinates, Hamiltonian degree 1..4 and frame degree 0..2.");
    std::vector<Polynomial> flow;
    for(const auto& item:request.at("entries"))flow.push_back(boundedPolynomial(ring,item));
    std::vector<Polynomial> hamiltonians;
    if(request.contains("hamiltonian"))hamiltonians.push_back(boundedPolynomial(ring,request.at("hamiltonian")));
    else hamiltonians=ring.polynomials(firstIntegrals(ring,flow,degree).at("entries"),512);
    std::erase_if(hamiltonians,[&](const auto& h){return !lieDerivative(ring,h,flow).empty();});
    std::vector<std::vector<Polynomial>> frames;
    const bool supplied=request.contains("frame");
    if(supplied) {
        if(request.at("frame").size()!=n)throw Error(1,"Supply one rank-two frame component per coordinate.");
        auto& entries=frames.emplace_back();
        for(const auto& item:request.at("frame"))entries.push_back(boundedPolynomial(ring,item));
    } else if(n==2&&!hamiltonians.empty()) {
        // A two-dimensional bivector is Poisson. Constant coordinate frames suffice
        // for a nonconstant polynomial Hamiltonian whose directional derivative is nonzero.
        frames={{ring.constant(1),ring.zero()},{ring.zero(),ring.constant(1)}};
    } else if(!hamiltonians.empty()) {
        const auto search=commutingFields(ring,flow,frameDegree);
        const auto count=search.at("columns").get<std::size_t>();
        frames.resize(count);
        for(std::size_t column=0;column<count;++column)
            for(std::size_t row=0;row<n;++row)
                frames[column].push_back(ring.polynomial(search.at("entries").at(row*count+column)));
    }
    if(!ring.context.conditions().empty())
        throw Error(1,"Rank-two synthesis requires unconditional polynomial source.");
    for(const auto& frame:frames) {
        std::vector<Polynomial> tensor(n*n,ring.zero());
        for(std::size_t i=0;i<n;++i)for(std::size_t j=i+1;j<n;++j) {
            auto& component=tensor[i*n+j];
            component=ring.multiply(flow[i],frame[j]);
            ring.addScaled(component,ring.multiply(flow[j],frame[i]),{},-1);
            ring.addScaled(tensor[j*n+i],component,{},-1);
        }
        if(std::ranges::all_of(tensor,[](const auto& entry){return entry.empty();})||
           (supplied&&!involutive(ring,flow,frame,tensor)))continue;
        for(const auto& hamiltonian:hamiltonians) {
            const auto scale=lieDerivative(ring,hamiltonian,frame);
            if(scale.empty())continue;
            auto entries=Json::array();
            for(const auto& component:tensor) {
                const auto divided=ring.divide(component,{scale});
                if(divided.remainder.empty())entries.push_back(ring.source(divided.quotients.front()));
                else entries.push_back("("+ring.source(component)+")/("+ring.source(scale)+")");
            }
            auto report=poisson_structure::compute(ring,{{"rows",n},{"columns",n},{"entries",std::move(entries)},
                {"dynamics",ring.sources(flow)},{"hamiltonian",ring.source(hamiltonian)}});
            if(report.at("poisson_status")!="verified"||report.at("hamiltonian_status")!="matched")
                throw Error(4,"The constructed rank-two bivector failed the independent Jacobi or Hamiltonian test.");
            report["coverage"]="polynomial_involutive_rank_two_frame_with_hamiltonian";
            report["synthesis_status"]="verified";
            report["normalization_guard"]=ring.source(scale);
            report["matrices"]["rank_two_frame"]={{"entries",ring.sources(frame)},{"rows",n},{"columns",1}};
            report["searched_frames"]=frames.size();
            report["searched_hamiltonians"]=hamiltonians.size();
            return report;
        }
    }
    auto report=status("no_match","polynomial_involutive_rank_two_frame_with_hamiltonian");
    report["synthesis_status"]="no_match_in_declared_family";
    report["searched_frames"]=frames.size();
    report["searched_hamiltonians"]=hamiltonians.size();
    return report;
}

Json directSum(Ring& ring,const Json& request) {
    const auto n=ring.ids.size();
    const auto labels=request.at("blocks").get<std::vector<int>>();
    if(n<4||n>6||labels.size()!=n||request.at("entries").size()!=n||request.contains("rank_two")||
       request.contains("casimir")||request.contains("casimir_degree")||request.contains("multiplier_degree")||
       request.contains("planar_polynomial")||request.contains("frame")||ring.context.complex()||
       ring.context.approximate()||!ring.context.conditions().empty())
        throw Error(1,"Use a disjoint Poisson block layout on 4..6 coordinates with exact polynomial data.");
    std::map<int,std::vector<std::size_t>> blocks;
    for(std::size_t i=0;i<n;++i) {
        if(labels[i]<1||labels[i]>3)throw Error(1,"Use block labels 1..3.");
        blocks[labels[i]].push_back(i);
    }
    if(blocks.size()<2||std::ranges::any_of(blocks,[](const auto& item){return item.second.size()<2;}))
        throw Error(1,"Every direct-sum block needs at least two coordinates.");
    const auto& entries=request.at("entries");
    std::vector<Polynomial> flow;
    for(const auto& value:entries)flow.push_back(boundedPolynomial(ring,value));
    const bool supplied=request.contains("hamiltonian");
    auto hamiltonian=supplied?boundedPolynomial(ring,request.at("hamiltonian")):ring.zero();

    const auto contained=[&](const Monomial& powers,int label) {
        for(std::size_t j=0;j<n;++j)if(powers[j]&&labels[j]!=label)return false;
        return true;
    };
    if(supplied)
        for(const auto& [powers,coefficient]:hamiltonian) {
            (void)coefficient;
            if(std::ranges::none_of(blocks,[&](const auto& block){return contained(powers,block.first);}))
                throw Error(1,"The supplied Hamiltonian must be a sum of polynomials in separate blocks.");
        }
    if(!ring.context.conditions().empty())
        throw Error(1,"Direct-sum Poisson synthesis needs unconditional polynomial source.");

    std::vector<std::string> tensor(n*n,"0");
    auto normalization=ring.constant(1);
    for(const auto& [label,axes]:blocks) {
        std::vector<std::string> coordinates,rates;
        for(const auto axis:axes) {
            if(std::ranges::any_of(flow[axis],[&](const auto& term){return !contained(term.first,label);}))
                throw Error(1,"A direct-sum field component depends on another block.");
            coordinates.push_back(ring.ids[axis]);
            rates.push_back(ring.source(flow[axis]));
        }
        ScalarContext localContext(false,[&](std::size_t work){ring.context.tick(work);});
        Ring local(localContext,{{"variables",coordinates},{"order","lex"}});
        Json sub={{"entries",rates},{"rank_two",1},{"hamiltonian_degree",request.value("hamiltonian_degree",2u)},
            {"frame_degree",request.value("frame_degree",1u)}};
        if(supplied) {
            auto part=ring.zero();
            for(const auto& [powers,coefficient]:hamiltonian)
                if(degree(powers)>0&&contained(powers,label))ring.addTerm(part,powers,coefficient);
            sub["hamiltonian"]=ring.source(part);
        }
        const auto solved=rankTwo(local,sub);
        if(solved.at("synthesis_status")!="verified") {
            auto report=status("no_match","disjoint_involutive_rank_two_poisson_blocks");
            report["synthesis_status"]="no_match_in_declared_family";
            report["failed_block"]=label;
            return report;
        }
        for(std::size_t i=0;i<axes.size();++i)for(std::size_t j=0;j<axes.size();++j)
            tensor[axes[i]*n+axes[j]]=solved.at("entries").at(i*axes.size()+j).get<std::string>();
        if(!supplied)ring.addScaled(hamiltonian,ring.polynomial(solved.at("hamiltonian")),{},1);
        normalization=ring.multiply(normalization,ring.polynomial(solved.at("normalization_guard")));
    }
    auto report=poisson_structure::compute(ring,{{"rows",n},{"columns",n},{"entries",tensor},
        {"dynamics",entries},{"hamiltonian",ring.source(hamiltonian)}});
    if(report.at("poisson_status")!="verified"||report.at("hamiltonian_status")!="matched")
        throw Error(4,"The combined Poisson blocks failed independent Jacobi or Hamiltonian verification.");
    report["coverage"]="disjoint_involutive_rank_two_poisson_blocks";
    report["synthesis_status"]="verified";
    report["normalization_guard"]=ring.source(normalization);
    report["block_count"]=blocks.size();
    report["generic_rank"]=2*blocks.size();
    return report;
}

Json compute(Ring& ring,const Json& request) {
    if(request.contains("blocks"))return directSum(ring,request);
    if(request.contains("rank_two"))return rankTwo(ring,request);
    if(request.contains("frame")||request.contains("frame_degree")||request.contains("hamiltonian_degree"))
        throw Error(1,"The frame and Hamiltonian search settings require rank_two=1.");
    const auto n=ring.ids.size();
    const auto withCasimir=request.contains("casimir");
    const auto searchPotential=request.contains("casimir_degree");
    const auto planar=request.value("planar_polynomial",0L);
    const auto potentialDegree=request.value("casimir_degree",0L);
    const bool searchMultiplier=request.contains("multiplier_degree");
    const auto multiplierDegree=request.value("multiplier_degree",0L);
    const auto selected=static_cast<unsigned>(withCasimir)+static_cast<unsigned>(searchPotential)+static_cast<unsigned>(planar==1);
    const auto& entries=request.at("entries");
    if(ring.context.complex()||ring.context.approximate()||n<2||n>5||selected>1||
       ((withCasimir||searchPotential)&&n!=3)||(planar==1&&n!=2)||(planar!=0&&planar!=1)||
       (searchPotential&&(potentialDegree<1||potentialDegree>5))||
       (searchMultiplier&&(!searchPotential||multiplierDegree<0||multiplierDegree>16))||!entries.is_array()||
       entries.size()!=n||!request.contains("hamiltonian"))
        throw Error(1,"Use exact field and Hamiltonian data. Select one supported family: fixed Casimir or degree 1..5 potential in dimension three, or polynomial tensor in dimension two.");
    const auto h=boundedPolynomial(ring,request.at("hamiltonian"));
    std::vector<Polynomial> derivatives,targets;
    std::vector<Pair> pairs;
    for(std::size_t i=0;i<n;++i) {
        derivatives.push_back(ring.derivative(h,i));
        targets.push_back(boundedPolynomial(ring,entries.at(i)));
        for(std::size_t j=i+1;j<n;++j)pairs.emplace_back(i,j);
    }
    const auto casimir=withCasimir?boundedPolynomial(ring,request.at("casimir")):ring.zero();
    if(!ring.context.conditions().empty())
        throw Error(1,"Poisson synthesis only supports unconditional exact polynomials.");
    Synthesis result;
    const char* scope="constant_skew_poisson_family";
    if(withCasimir) {
        result=tensorMultiplier(ring,potentialTensor(ring,casimir),derivatives,targets);
        scope="polynomial_multiple_of_fixed_casimir_gradient";
    } else if(searchMultiplier) {
        result=discoverPotentialAndMultiplier(ring,static_cast<unsigned>(potentialDegree),
            static_cast<unsigned>(multiplierDegree),derivatives,targets);
        scope="bounded_polynomial_casimir_and_multiplier";
    } else if(searchPotential) {
        result=discoverPotential(ring,static_cast<unsigned>(potentialDegree),derivatives,targets);
        scope="bounded_polynomial_casimir_potential";
    } else if(planar) {
        result=tensorMultiplier(ring,{ring.constant(1)},derivatives,targets);
        scope="all_planar_polynomial_poisson_tensors";
    } else result=constant(ring,pairs,derivatives,targets);
    if(!result.matched) {
        auto report=status("exact_family_match_excluded",scope);
        report["synthesis_status"]="no_match_in_declared_family";
        report["dimension"]=n;
        return report;
    }
    auto tensor=std::vector<Polynomial>(n*n,ring.zero());
    for(std::size_t k=0;k<pairs.size();++k) {
        const auto [i,j]=pairs[k];
        tensor[i*n+j]=result.coefficients[k];
        ring.addScaled(tensor[j*n+i],tensor[i*n+j],{},-1);
    }
    auto tensorSource=Json::array();
    for(const auto& entry:tensor)tensorSource.push_back(ring.source(entry));
    auto proof=request;
    proof.update(Json{{"rows",n},{"columns",n},{"entries",std::move(tensorSource)},
                      {"dynamics",entries}});
    if(withCasimir)proof["casimirs"]=Json::array({request.at("casimir")});
    if(result.potential)proof["casimirs"]=Json::array({ring.source(*result.potential)});
    auto report=poisson_structure::compute(ring,proof);
    if(report.at("poisson_status")!="verified"||report.at("hamiltonian_status")!="matched"||
       ((withCasimir||searchPotential)&&report.at("casimir_status")!="verified"))
        throw Error(4,"The synthesized Poisson tensor failed exact independent verification.");
    report["coverage"]=scope;
    report["synthesis_status"]="verified";
    report["unique_in_family"]=result.unique?1:0;
    report["free_multiplier"]=result.freeMultiplier?1:0;
    report["constant_family_dimension"]=result.directions.size()/pairs.size();
    if(!result.directions.empty()) {
        Json sources=Json::array();
        for(const auto& entry:result.directions)sources.push_back(ring.source(entry));
        report["matrices"]["constant_directions"]={{"rows",result.directions.size()/pairs.size()},
            {"columns",pairs.size()},{"entries",std::move(sources)}};
    }
    if(result.multiplier)report["multiplier"]=ring.source(*result.multiplier);
    if(result.potential) {
        report["casimir_potential"]=ring.source(*result.potential);
        report["potential_family_dimension"]=result.potentialDirections.size();
        if(!result.potentialDirections.empty())
            report["matrices"]["potential_directions"]={{"rows",result.potentialDirections.size()},
                {"columns",1},{"entries",ring.sources(result.potentialDirections)}};
    }
    return report;
}
} // namespace poisson_synthesis