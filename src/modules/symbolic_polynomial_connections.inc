// Exact invariant graph and Hamiltonian separatrix discovery.
namespace polynomial_connections {
using Matrix=quadratic_field::ExactMatrix;

std::vector<Rational> rationalRoots(Ring& ring,const Polynomial& value) {
    std::vector<Rational> roots;
#ifdef PENTA_HAVE_FLINT
    if(value.empty()||constantPolynomial(value))return roots;
    auto factors=factorWithFlint(ring,value,false,32);
    auto product=ring.constant(1);
    for(const auto& factor:factors) {
        product=ring.multiply(product,ring.power(factor.value,factor.multiplicity));
        if(factor.value.rbegin()->first[0]==1) {
            Rational root=-constantCoefficient(factor.value)/factor.value.rbegin()->second;
            if(atPoint(ring,value,root)!=0)throw Error(4,"A connection endpoint failed exact substitution.");
            roots.push_back(root);
        }
    }
    if(product!=ring.monic(value))throw Error(4,"Connection endpoint factorization failed exact recomposition.");
    std::ranges::sort(roots);
#else
    (void)ring; (void)value;
    throw Error(4,"Exact automatic connection discovery requires the native FLINT polynomial factorizer.");
#endif
    return roots;
}

Polynomial coordinate(Ring& ring) {
    return ring.polynomial(ring.ids.front());
}

Polynomial moveCoordinate(Ring& ring,const Polynomial& polynomial,std::size_t axis) {
    auto result=ring.zero();
    for(const auto& [powers,value]:polynomial) {
        Monomial power{};
        power[0]=powers[axis];
        ring.addTerm(result,power,value);
    }
    return result;
}

std::optional<Rational> openSign(Ring& ring,const Polynomial& value,const Rational& lower,const Rational& upper) {
    if(value.empty())return {};
    auto deflated=value;
    for(const auto& point:{lower,upper}) {
        auto factor=coordinate(ring);
        ring.addTerm(factor,{},-point);
        while(atPoint(ring,deflated,point)==0)deflated=ring.exactQuotient(deflated,factor);
    }
    const auto sequence=sturmSequence(ring,certified_delay_events::radical(ring,deflated));
    if(variations(ring,sequence,lower)!=variations(ring,sequence,upper))return {};
    return atPoint(ring,value,(lower+upper)/2);
}

Json endpoints(Ring& ring,const std::vector<Polynomial>& path,const Rational& earlier,const Rational& later) {
    auto answer=Json::array();
    for(const auto& component:path) {
        answer.push_back(ring.source(ring.constant(atPoint(ring,component,earlier))));
        answer.push_back(ring.source(ring.constant(atPoint(ring,component,later))));
    }
    return answer;
}

std::optional<std::vector<Polynomial>> invariantGraph(Ring& axisRing,const std::vector<Polynomial>& field,
                                                       std::size_t axis,unsigned bound) {
    const auto n=field.size();
    auto uniqueDriver=[axis](const auto& term) {
        for(std::size_t j=0;j<term.first.size();++j)if(j!=axis&&term.first[j])return false;
        return true;
    };
    if(field[axis].empty()||!std::ranges::all_of(field[axis],uniqueDriver))return {};
    const auto driver=moveCoordinate(axisRing,field[axis],axis);
    std::vector<std::size_t> transverse;
    for(std::size_t i=0;i<n;++i)if(i!=axis)transverse.push_back(i);
    const auto m=transverse.size();
    std::vector<std::vector<Polynomial>> coeff(m,std::vector<Polynomial>(m,axisRing.zero()));
    std::vector<Polynomial> forcing(m,axisRing.zero());
    unsigned fieldDegree=0;
    for(std::size_t i=0;i<m;++i)for(const auto& [powers,value]:field[transverse[i]]) {
        const auto transversePower=degree(powers)-powers[axis];
        if(transversePower>1)return {};
        Monomial power{};
        power[0]=powers[axis];
        fieldDegree=std::max<unsigned>(fieldDegree,powers[axis]);
        if(transversePower==0)axisRing.addTerm(forcing[i],power,value);
        else {
            const auto column=std::find_if(transverse.begin(),transverse.end(),
                [&](std::size_t j){return powers[j]==1;});
            if(column==transverse.end())throw Error(4,"A linear graph coefficient lost its state index.");
            axisRing.addTerm(coeff[i][static_cast<std::size_t>(column-transverse.begin())],power,value);
        }
    }
    for(const auto& [power,value]:driver){(void)value;fieldDegree=std::max<unsigned>(fieldDegree,power[0]);}
    const auto stride=static_cast<std::size_t>(bound+1),equations=static_cast<std::size_t>(bound+fieldDegree+1);
    Matrix system(m*equations,m*stride),rhs(m*equations,1);
    for(std::size_t i=0;i<m;++i) {
        for(const auto& [power,value]:forcing[i])rhs(i*equations+power[0],0).scalar=value;
        for(std::size_t j=0;j<m;++j)for(std::size_t k=0;k<stride;++k) {
            axisRing.context.tick();
            for(const auto& [power,value]:coeff[i][j])
                system(i*equations+power[0]+k,j*stride+k).scalar-=value;
            if(i==j&&k>0)for(const auto& [power,value]:driver)
                system(i*equations+power[0]+k-1,j*stride+k).scalar+=value*k;
        }
    }
    quadratic_field::Field arithmetic(axisRing.context);
    const auto reduced=quadratic_field::exactReduce(arithmetic,system);
    const auto solution=quadratic_field::exactSolve(arithmetic,system,reduced,std::optional<Matrix>(std::move(rhs)));
    if(solution.kind=="inconsistent")return {};
    std::vector<Polynomial> graph(n,axisRing.zero());
    graph[axis]=coordinate(axisRing);
    for(std::size_t i=0;i<m;++i)for(std::size_t k=0;k<stride;++k) {
        Monomial power{};
        power[0]=static_cast<std::uint8_t>(k);
        axisRing.addTerm(graph[transverse[i]],power,solution.particular(i*stride+k,0).scalar);
    }
    for(std::size_t i=0;i<n;++i)
        if(axisRing.multiply(axisRing.derivative(graph[i],0),driver)!=global_radial_orbits::compose(axisRing,field[i],graph))
            throw Error(4,"The discovered graph failed exact tangency verification.");
    return graph;
}

bool discoverHeteroclinic(ScalarContext& context,const Ring& source,const std::vector<Polynomial>& field,
                          unsigned graphDegree,std::size_t selected,Json& report) {
    auto findings=Json::array();
    for(std::size_t axis=0;axis<field.size();++axis) {
        if(selected&&selected!=axis+1)continue;
        Ring curve(context,{{"variables",{source.ids[axis]}}});
        const auto graph=invariantGraph(curve,field,axis,graphDegree);
        if(!graph)continue;
        const auto driver=moveCoordinate(curve,field[axis],axis);
        const auto roots=rationalRoots(curve,driver);
        for(std::size_t i=1;i<roots.size();++i) {
            auto sign=openSign(curve,driver,roots[i-1],roots[i]);
            if(!sign)continue;
            if(*sign==0)throw Error(4,"An open sign certificate returned a zero speed.");
            auto ends=endpoints(curve,*graph,*sign>0?roots[i-1]:roots[i],*sign>0?roots[i]:roots[i-1]);
            if(findings.empty()) {
                report["entries"]=ends;
                report["rows"]=graph->size();
                report["columns"]=2;
                report["axis"]=axis+1;
            }
            findings.push_back({{"axis",axis+1},{"parameter_id",curve.ids[0]},{"ends",std::move(ends)},
                {"graph",curve.sources(*graph)},{"speed",curve.source(driver)},
                {"rational_root_interval",{roots[i-1].str(),roots[i].str()}},{"sturm_open_interval_roots",0}});
        }
    }
    if(findings.empty())return false;
    report["connection_type"]="heteroclinic";
    report["connections"]=std::move(findings);
    return true;
}

bool discoverHomoclinic(ScalarContext& context,Ring& source,const std::vector<Polynomial>& field,Json& report) {
    if(field.size()!=2||field[0]!=source.polynomial(source.ids[1]))return false;
    Ring curve(context,{{"variables",{source.ids[0]}}});
    if(!std::ranges::all_of(field[1],[](const auto& term){return term.first[1]==0;}))return false;
    const auto force=moveCoordinate(curve,field[1],0);
    auto primitive=curve.zero();
    for(const auto& [exponents,value]:force) {
        auto power=exponents;
        ++power[0];
        curve.addTerm(primitive,power,2*value/power[0]);
    }
    auto findings=Json::array();
    for(const auto& saddle:rationalRoots(curve,force)) {
        if(atPoint(curve,curve.derivative(force,0),saddle)<=0)continue;
        auto energy=primitive;
        curve.addTerm(energy,{},-atPoint(curve,primitive,saddle));
        const auto roots=isolateReal(curve,energy,20).at("root_intervals");
        const auto lower=[](const Json& root){return Rational(root.at("left").get<std::string>());};
        const auto upper=[](const Json& root){return Rational(root.at("right").get<std::string>());};
        const auto saddleRoot=std::ranges::find_if(roots,[&](const Json& root){
            return lower(root)<saddle&&saddle<upper(root);
        });
        if(saddleRoot==roots.end()||saddleRoot->at("multiplicity")!=2)
            throw Error(4,"The isolated energy roots lost the certified double saddle.");
        const auto known=rationalRoots(curve,energy);
        const auto x=curve.source(curve.constant(saddle));
        for(const int direction:{-1,1}) {
            if((direction<0&&saddleRoot==roots.begin())||(direction>0&&saddleRoot+1==roots.end()))continue;
            const auto turn=saddleRoot+direction;
            if(turn->at("multiplicity")!=1)continue;
            // The two intervals are adjacent in the complete exact Sturm ordering.
            const Rational interior=(saddle+(direction<0?upper(*turn):lower(*turn)))/2;
            if(atPoint(curve,energy,interior)<=0)continue;
            if(findings.empty()) {
                report["entries"]={x,x,"0","0"};
                report["rows"]=2;
                report["columns"]=2;
                report["axis"]=1;
            }
            Json entry={{"saddle",x},{"turning_point_isolation",*turn},
                {"velocity_squared",curve.source(energy)},{"saddle_order",2},{"turning_order",1},
                {"sturm_open_interval_roots",0},{"positive_sample",interior.str()}};
            const auto rational=std::ranges::find_if(known,[&](const Rational& value){
                return lower(*turn)<value&&value<upper(*turn);
            });
            if(rational!=known.end())entry["turning_point"]=curve.source(curve.constant(*rational));
            findings.push_back(std::move(entry));
        }
    }
    if(findings.empty())return false;
    report["connection_type"]="homoclinic";
    report["connections"]=std::move(findings);
    return true;
}

Json compute(Ring& ring,const Json& request) {
    const auto n=ring.ids.size();
    const auto kind=request.value("kind",std::string("auto"));
    const auto axis=request.value("axis",0u),graphDegree=request.value("graph_degree",4u);
    if(n<2||n>5||axis>n||graphDegree>8||(kind!="auto"&&kind!="heteroclinic"&&kind!="homoclinic")||
       ring.context.complex()||ring.context.approximate()||!ring.context.conditions().empty())
        throw Error(1,"Use two to five exact real state coordinates, graph degree 0..8 and a valid connection kind.");
    const auto field=ring.polynomials(request.at("entries"),5);
    if(field.size()!=n)throw Error(1,"Supply one vector field polynomial per declared state.");
    for(const auto& component:field)for(const auto& term:component)
        if(degree(term.first)>8)throw Error(7,"Connecting-orbit discovery supports field degree up to eight.");
    if(!ring.context.conditions().empty())throw Error(1,"Use unconditional polynomial vector fields.");
    auto report=status("unchecked","bounded_polynomial_connection_discovery");
    report["connection_type"]="unproved";
    report["connection_count"]=0;
    report["axis"]=0;
    if(!(kind!="homoclinic"&&discoverHeteroclinic(ring.context,ring,field,graphDegree,axis,report))&&
       !(kind!="heteroclinic"&&(axis==0||axis==1)&&discoverHomoclinic(ring.context,ring,field,report))) {
        report["outcome"]="no_certificate_found";
        report["text"]="The polynomial graph and separatrix searches did not find a verified connection.";
        return report;
    }
    report["connection_count"]=report.at("connections").size();
    report["outcome"]="verified";
    report["verification"]="exact_invariance_endpoints_and_sturm_checks";
    report["evidence"]="exact_whole_real_time_connection";
    report["text"]="Verified at least one discovered connection defined over all real time.";
    return report;
}
} // namespace polynomial_connections
