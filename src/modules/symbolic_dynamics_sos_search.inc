// Joint affine Gram search for Lyapunov and trapping certificates.
namespace dynamics_sos {
using conic_search::Layout;
using conic_search::Witness;

Rational positiveOption(Ring& ring,const Json& request,const char* name,const Rational& fallback) {
    if(!request.contains(name))return fallback;
    const auto value=ring.polynomial(request.at(name));
    if(!constantPolynomial(value)||constantCoefficient(value)<=0)
        throw Error(1,std::string("Choose a positive exact rational ")+name+".");
    return constantCoefficient(value);
}

struct Block {
    std::vector<Monomial> basis;
    std::size_t rowOffset,coordinateOffset;
};

Block addBlock(Ring& ring,Layout& joint,std::size_t& rows,unsigned degree) {
    Block block{ansatz(ring,degree),rows,joint.size()};
    if(block.basis.size()>12||rows+block.basis.size()>16)
        throw Error(7,"Dynamics SOS Gram blocks exceed 12 basis monomials or 16 combined rows.");
    const auto layout=conic_search::symmetricLayout(block.basis.size());
    for(const auto& [i,j]:layout)joint.emplace_back(rows+i,rows+j);
    rows+=block.basis.size();
    return block;
}

Polynomial gramTerm(Ring& ring,const Block& block,const Layout& layout,std::size_t cell) {
    const auto [i,j]=layout[cell];
    auto value=ring.zero();
    ring.addTerm(value,productMonomial(block.basis[i-block.rowOffset],block.basis[j-block.rowOffset]),i==j?1:2);
    return value;
}

std::pair<Polynomial,Json> reconstructGram(Ring& ring,const Block& block,const Layout& layout,
                                            const Witness& solved) {
    const auto size=block.basis.size();
    auto gram=ring.zero();
    conic_search::ExactVector coefficients(size*size);
    auto basis=Json::array();
    for(const auto& power:block.basis) {
        auto monomial=ring.zero();
        ring.addTerm(monomial,power,1);
        basis.push_back(ring.source(monomial));
    }
    std::size_t cell=block.coordinateOffset;
    for(std::size_t i=0;i<size;++i)for(std::size_t j=i;j<size;++j,++cell) {
        coefficients[i*size+j]=coefficients[j*size+i]=solved.coordinates[cell];
        ring.addScaled(gram,gramTerm(ring,block,layout,cell),{},solved.coordinates[cell]);
    }
    return {std::move(gram),Json{{"rows",size},{"columns",size},{"entries",conic_search::exactVector(coefficients)},
                                {"basis",std::move(basis)}}};
}

Json solve(Ring& ring,const Json& request) {
    const auto n=ring.ids.size();
    const auto field=ring.polynomials(request.at("entries"),3);
    if(n<1||n>3||field.size()!=n||ring.context.approximate()||ring.context.complex()||
       !ring.context.conditions().empty()||std::ranges::any_of(field,[](const auto& component) {
           return constantCoefficient(component)!=0;
       }))
        throw Error(1,"Dynamics SOS requires an unconditional exact rational polynomial field in 1..3 states with equilibrium at zero.");
    const auto maxDegree=request.value("degree",1u);
    if(maxDegree<1||maxDegree>3)throw Error(1,"Choose Lyapunov basis degree in 1..3.");
    unsigned fieldDegree=0;
    for(const auto& component:field)
        for(const auto& term:component)fieldDegree=std::max(fieldDegree,degree(term.first));
    if(fieldDegree>5)throw Error(7,"Dynamics SOS field degree may not exceed five.");
    const auto decayDegree=std::max(1u,(2*maxDegree+fieldDegree)/2);
    const auto margin=positiveOption(ring,request,"margin",Rational(1)/100);
    const bool local=request.contains("radius");
    const auto radius=local?positiveOption(ring,request,"radius",1):Rational(0);
    const Rational level=positiveOption(ring,request,"level",local?Rational(margin*radius*radius/2):Rational(1));
    if(local&&level>=margin*radius*radius)
        throw Error(1,"Choose a local sublevel smaller than margin * radius^2.");
    if(ring.context.approximate()||!ring.context.conditions().empty())
        throw Error(1,"Dynamics SOS options require unconditional exact rationals.");

    auto normSquare=ring.zero();
    for(std::size_t i=0;i<n;++i) {
        Monomial power{};
        power[i]=2;
        ring.addTerm(normSquare,power,1);
    }
    auto quadraticMargin=ring.zero();
    ring.addScaled(quadraticMargin,normSquare,{},margin);
    auto ball=ring.constant(radius*radius);
    ring.addScaled(ball,normSquare,{},-1);
    Layout layout;
    std::size_t size=0;
    const auto positive=addBlock(ring,layout,size,maxDegree);
    const auto decay=addBlock(ring,layout,size,decayDegree);
    const auto multiplier=local?addBlock(ring,layout,size,decayDegree-1):Block{{},size,layout.size()};
    const auto columns=layout.size();
    std::map<Monomial,conic_search::ExactVector> equations;
    const auto put=[&](const Polynomial& polynomial,std::size_t cell,const Rational& scale) {
        for(const auto& [power,coefficient]:polynomial) {
            ring.context.tick();
            equations.try_emplace(power,columns+1).first->second[cell]+=scale*coefficient;
        }
    };
    for(std::size_t cell=0;cell<layout.size();++cell) {
        if(cell<decay.coordinateOffset) {
            put(lieDerivative(ring,gramTerm(ring,positive,layout,cell),field),cell,-1);
        } else if(cell<multiplier.coordinateOffset) {
            put(gramTerm(ring,decay,layout,cell),cell,-1);
        } else {
            put(ring.multiply(ball,gramTerm(ring,multiplier,layout,cell)),cell,-1);
        }
    }
    put(lieDerivative(ring,quadraticMargin,field),columns,-1);
    put(quadraticMargin,columns,-1);
    ExactRows constraints;
    for(auto& equation:equations)constraints.push_back(std::move(equation.second));
    const auto iterations=conic_search::budget(request);
    auto report=status("unchecked",local?"joint_ball_sos_lyapunov_and_trapping_search":"joint_global_sos_lyapunov_and_sublevel_search");
    report["outcome"]="dynamics_sos_unresolved";
    report["iterations_used"]=iterations;
    report["margin"]=margin.str();
    report["level"]=level.str();
    if(local)report["radius"]=radius.str();
    const auto affine=conic_search::solveAffine(ring,std::move(constraints),columns);
    if(!affine) {
        report["outcome"]="no_gram_identity_in_declared_basis";
        report["verification"]="algebraic_certificate_verified";
        return report;
    }
    const auto solved=conic_search::searchCone(ring,layout,size,*affine,iterations);
    if(!solved)return report;
    auto [positivePart,positiveCertificate]=reconstructGram(ring,positive,layout,*solved);
    auto [decayPart,decayCertificate]=reconstructGram(ring,decay,layout,*solved);
    ring.addScaled(positivePart,quadraticMargin,{},1);
    const auto derivative=lieDerivative(ring,positivePart,field);
    auto exactDecay=quadraticMargin;
    ring.addScaled(exactDecay,decayPart,{},1);
    if(!multiplier.basis.empty()) {
        auto [multiplierPart,multiplierCertificate]=reconstructGram(ring,multiplier,layout,*solved);
        ring.addScaled(exactDecay,ring.multiply(ball,multiplierPart),{},1);
        report["ball_multiplier_gram"]=std::move(multiplierCertificate);
    }
    ring.addScaled(exactDecay,derivative,{},1);
    if(!exactDecay.empty())
        throw Error(4,"The candidate dynamics SOS matrices failed the exact Lie derivative identity.");
    auto barrier=positivePart;
    ring.addTerm(barrier,{},-level);
    report["outcome"]=local?"verified_trapping_sublevel":"verified_global_asymptotic_stability";
    report["periodic_exclusion"]=local?"certified_sublevel":"global";
    report["verification"]="algebraic_certificate_verified";
    report["evidence"]="exact_affine_gram_psd_polynomial_lie_derivative_and_sublevel_inclusion";
    report["iterations_used"]=solved->iterations;
    report["certificate_rank"]=solved->psd.rank;
    report["entries"]={ring.source(positivePart)};
    report["rows"]=1;
    report["columns"]=1;
    report["barrier"]=ring.source(barrier);
    report["lie_derivative"]=ring.source(derivative);
    report["lyapunov_gram"]=std::move(positiveCertificate);
    report["decay_gram"]=std::move(decayCertificate);
    return report;
}

} // namespace dynamics_sos
