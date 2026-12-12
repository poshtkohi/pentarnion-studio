// Exact all-space classification for polynomial conjugates of radial oscillators.
namespace global_radial_orbits {

constexpr unsigned maximumRadialDegree=32;
constexpr unsigned maximumForcingDegree=8;
using quadratic_field::ExactMatrix;
using quadratic_field::Field;

Monomial powers(unsigned x,unsigned y=0) {
    Monomial term{};
    term[0]=static_cast<std::uint8_t>(x);
    term[1]=static_cast<std::uint8_t>(y);
    return term;
}

Rational coefficient(const Polynomial& polynomial,const Monomial& term) {
    const auto found=polynomial.find(term);
    return found==polynomial.end()?Rational(0):found->second;
}

Json unsupported(std::string diagnostic,bool chartVerified=false) {
    auto answer=status("unchecked","unresolved_cases_remain");
    answer["outcome"]="outside_radial_class";
    answer["coverage_complete"]=0;
    answer["orbit_count"]=-2;
    answer["chart_verified"]=chartVerified?1:0;
    answer["diagnostic"]=std::move(diagnostic);
    return answer;
}

Polynomial compose(Ring& ring,const Polynomial& polynomial,const std::vector<Polynomial>& images) {
    std::vector<std::map<unsigned,Polynomial>> powersByCoordinate(images.size());
    auto result=ring.zero();
    for(const auto& [powers,value]:polynomial) {
        auto term=ring.constant(value);
        for(std::size_t i=0;i<images.size();++i) {
            if(powers[i]==0)continue;
            auto& coordinatePowers=powersByCoordinate[i];
            auto found=coordinatePowers.find(powers[i]);
            if(found==coordinatePowers.end())
                found=coordinatePowers.emplace(powers[i],ring.power(images[i],powers[i])).first;
            term=ring.multiply(term,found->second);
        }
        ring.addScaled(result,term,{},1);
    }
    return result;
}

struct ChartedField {
    std::vector<Polynomial> field;
    std::vector<Polynomial> inverse;
};

std::optional<ChartedField> transform(Ring& ring,const std::vector<Polynomial>& field,const Json& request) {
    const auto n=field.size();
    const auto& forwardInput=request.at("chart");
    const auto& inverseInput=request.at("inverse");
    if(!forwardInput.is_array()||forwardInput.size()!=n||!inverseInput.is_array()||inverseInput.size()!=n)
        throw Error(1,"Use matching polynomial chart and inverse columns, one entry per state.");
    const auto forward=ring.polynomials(forwardInput);
    auto inverse=ring.polynomials(inverseInput);
    if(ring.context.approximate()||!ring.context.conditions().empty())
        throw Error(1,"The chart and inverse must be unconditional exact rational polynomials.");
    for(std::size_t i=0;i<n;++i) {
        Monomial coordinate{};
        coordinate[i]=1;
        auto identity=ring.zero();
        ring.addTerm(identity,coordinate,1);
        if(compose(ring,forward[i],inverse)!=identity||compose(ring,inverse[i],forward)!=identity)
            return {};
    }

    ChartedField out;
    out.field.reserve(n);
    for(const auto& coordinate:forward) {
        auto component=ring.zero();
        for(std::size_t j=0;j<n;++j)
            ring.addScaled(component,ring.multiply(ring.derivative(coordinate,j),field[j]),{},1);
        out.field.push_back(compose(ring,component,inverse));
    }
    out.inverse=std::move(inverse);
    return out;
}

Polynomial squaredRadius(Ring& ring) {
    auto radius=ring.zero();
    ring.addTerm(radius,powers(2),1);
    ring.addTerm(radius,powers(0,2),1);
    return radius;
}

Polynomial ambientRadial(Ring& ring,const Polynomial& law,const Polynomial& radius) {
    auto result=ring.zero();
    for(const auto& [term,value]:law)
        ring.addScaled(result,ring.power(radius,term[0]),{},value);
    return result;
}

struct RadialLaw {
    Polynomial drift,angular;
};

std::optional<RadialLaw> verifyRadialField(Ring& ring,Ring& radial,const std::vector<Polynomial>& field) {
    RadialLaw law{radial.zero(),radial.zero()};
    for(std::size_t axis=0;axis<2;++axis) {
        for(const auto& [term,value]:field[axis]) {
            if(std::any_of(term.begin()+1,term.end(),[](auto exponent){return exponent!=0;}))continue;
            if(term[0]%2==0||term[0]>2*maximumRadialDegree+1)return {};
            radial.addTerm(axis==0?law.drift:law.angular,powers((term[0]-1)/2),value);
        }
    }
    const auto radius=squaredRadius(ring);
    const auto drift=ambientRadial(ring,law.drift,radius);
    const auto angular=ambientRadial(ring,law.angular,radius);
    auto xField=ring.zero(),yField=ring.zero();
    ring.addScaled(xField,drift,powers(1),1);
    ring.addScaled(xField,angular,powers(0,1),-1);
    ring.addScaled(yField,drift,powers(0,1),1);
    ring.addScaled(yField,angular,powers(1),1);
    if(xField!=field[0]||yField!=field[1])return {};
    return law;
}

struct LiftSpectrum {
    bool hyperbolic{};
    Json certificate;
};

Polynomial characteristicPolynomial(Ring& spectral,const ExactMatrix& matrix) {
    Field field(spectral.context);
    const auto n=matrix.rows;
    auto power=quadratic_field::exactIdentity(n);
    auto characteristic=spectral.zero();
    for(std::size_t k=0;k<=n;++k) {
        Rational coefficient=1;
        if(k!=0) {
            // The Faddeev--LeVerrier recurrence computes det(lambda I - A).
            power=quadratic_field::exactProduct(field,matrix,power);
            Rational trace=0;
            for(std::size_t i=0;i<n;++i)trace+=power(i,i).scalar;
            checkCoefficient(trace);
            coefficient=-trace/k;
            for(std::size_t i=0;i<n;++i) {
                power(i,i).scalar+=coefficient;
                checkCoefficient(power(i,i).scalar);
            }
        }
        spectral.addTerm(characteristic,powers(static_cast<unsigned>(n-k)),coefficient);
    }
    if(power!=ExactMatrix(n,n))
        throw Error(4,"The characteristic polynomial failed its Cayley-Hamilton check.");
    return characteristic;
}

LiftSpectrum certifyLiftSpectrum(ScalarContext& context,const ExactMatrix& matrix) {
    Ring spectral(context,{{"variables",{"penta_orbit_transverse_spectral"}}});
    const auto characteristic=characteristicPolynomial(spectral,matrix);
    auto even=spectral.zero(),odd=spectral.zero();
    for(const auto& [term,coefficient]:characteristic)
        spectral.addTerm(term[0]%2==0?even:odd,powers(term[0]/2),coefficient);

    auto certificate=Json{{"characteristic_polynomial",spectral.source(characteristic)},
        {"even_polynomial",spectral.source(even)},{"odd_polynomial",spectral.source(odd)}};
    const bool zeroEigenvalue=coefficient(even,powers(0))==0;
    certificate["has_zero_eigenvalue"]=zeroEigenvalue;
    if(zeroEigenvalue)return {false,std::move(certificate)};

    // For nonzero imaginary lambda, both E(lambda^2) and O(lambda^2)
    // must vanish at a strictly negative real number.
    const auto common=spectral.gcd(even,odd);
    const auto squarefree=spectral.exactQuotient(common,spectral.gcd(common,spectral.derivative(common,0)));
    const auto sturm=sturmSequence(spectral,squarefree);
    const auto atNegativeInfinity=root_partition::sturmAtInfinity(spectral,sturm,true);
    const auto atZero=variations(spectral,sturm,0);
    if(atNegativeInfinity<atZero)
        throw Error(4,"The imaginary-spectrum Sturm count failed variation monotonicity.");
    certificate["common_polynomial"]=spectral.source(common);
    certificate["variations_negative_infinity"]=atNegativeInfinity;
    certificate["variations_zero"]=atZero;
    certificate["negative_common_roots"]=atNegativeInfinity-atZero;
    return {atNegativeInfinity==atZero,std::move(certificate)};
}

std::vector<Polynomial> solveLifts(Ring& ring,const std::vector<Polynomial>& forcing,
                                   const ExactMatrix& matrix,const Rational& omega) {
    Field arithmetic(ring.context);
    const auto n=forcing.size();
    std::vector<Polynomial> graph(n,ring.zero());
    unsigned highestDegree=0;
    for(const auto& component:forcing)
        for(const auto& term:component)highestDegree=std::max(highestDegree,degree(term.first));
    for(unsigned d=0;d<=highestDegree;++d) {
        // Both rotation and constant matrix coupling preserve homogeneous degree.
        const auto width=static_cast<std::size_t>(d)+1,total=n*width;
        ExactMatrix equation(total,total+1);
        bool nonzero=false;
        for(std::size_t i=0;i<n;++i) {
            for(unsigned j=0;j<=d;++j) {
                const auto col=i*width+j;
                if(j>0)equation(col-1,col).scalar=-omega*j;
                if(j<d)equation(col+1,col).scalar=omega*(d-j);
                const auto rhs=coefficient(forcing[i],powers(j,d-j));
                equation(col,total).scalar=rhs;
                nonzero=nonzero||rhs!=0;
                for(std::size_t k=0;k<n;++k)
                    equation(i*width+j,k*width+j).scalar=-matrix(i,k).scalar;
            }
        }
        if(!nonzero)continue;
        const auto reduction=quadratic_field::exactReduce(arithmetic,equation);
        quadratic_field::checkReduction(arithmetic,equation,reduction);
        if(reduction.pivots.size()!=total||reduction.pivots.back()!=total-1)
            throw Error(4,"A hyperbolic transverse matrix gave a singular rotational equation.");
        for(std::size_t i=0;i<n;++i)
            for(unsigned j=0;j<=d;++j)
                ring.addTerm(graph[i],powers(j,d-j),reduction.rref(i*width+j,total).scalar);
    }

    for(std::size_t i=0;i<n;++i) {
        auto residual=ring.zero();
        ring.addScaled(residual,ring.derivative(graph[i],0),powers(0,1),-omega);
        ring.addScaled(residual,ring.derivative(graph[i],1),powers(1),omega);
        for(std::size_t j=0;j<n;++j)
            ring.addScaled(residual,graph[j],{},-matrix(i,j).scalar);
        if(residual!=forcing[i])
            throw Error(4,"The proposed lifted graph failed its exact rotation identity.");
    }
    return graph;
}

Json orbitEmbedding(Ring& ring,const std::vector<Polynomial>& graph,const std::vector<Polynomial>& inverse) {
    auto x=ring.zero(),y=ring.zero();
    ring.addTerm(x,powers(1),1);
    ring.addTerm(y,powers(0,1),1);
    std::vector<Polynomial> coordinates{std::move(x),std::move(y)};
    coordinates.insert(coordinates.end(),graph.begin(),graph.end());
    if(!inverse.empty()) {
        auto embedded=Json::array();
        for(const auto& component:inverse)embedded.push_back(ring.source(compose(ring,component,coordinates)));
        return {{"rows",inverse.size()},{"columns",1},{"entries",std::move(embedded)}};
    }
    auto embedded=Json::array();
    for(const auto& component:coordinates)embedded.push_back(ring.source(component));
    return {{"rows",coordinates.size()},{"columns",1},{"entries",std::move(embedded)}};
}

Json positiveRoots(Ring& radial,const Polynomial& law,Json& counts) {
    // Deflate s=0, which is the rotation axis and never a periodic orbit.
    auto nonzeroLaw=radial.zero();
    const auto atAxis=law.begin()->first[0];
    for(const auto& [term,value]:law)radial.addTerm(nonzeroLaw,powers(term[0]-atAxis),value);
    const auto squarefree=radial.exactQuotient(nonzeroLaw,radial.gcd(nonzeroLaw,radial.derivative(nonzeroLaw,0)));
    const auto sturm=sturmSequence(radial,squarefree);
    const auto atZero=variations(radial,sturm,0);
    const auto atInfinity=root_partition::sturmAtInfinity(radial,sturm,false);
    if(atInfinity>atZero||atZero-atInfinity>maximumRadialDegree)
        throw Error(4,"Positive radial root count exceeded its verified bounds.");
    counts={{"at_zero",atZero},{"at_positive_infinity",atInfinity},{"axis_multiplicity",atAxis}};
    Json roots=Json::array();
    if(atInfinity==atZero)return roots;
    const auto everyReal=isolateReal(radial,nonzeroLaw,20);
    for(const auto& isolated:everyReal.at("root_intervals")) {
        Rational left(isolated.at("left").get<std::string>()),right(isolated.at("right").get<std::string>());
        if(right<=0)continue;
        if(left<0)left=0;
        const auto before=variations(radial,sturm,left),after=variations(radial,sturm,right);
        if(before==after)continue;
        if(before!=after+1)throw Error(4,"An isolated positive radial root was not unique.");
        Json interval=isolated;
        interval["index"]=roots.size()+1;
        interval["left"]=left.str();
        const auto leftSign=atPoint(radial,nonzeroLaw,left);
        const auto rightSign=atPoint(radial,nonzeroLaw,right);
        if(leftSign==0||rightSign==0)throw Error(4,"A radial root bracket contains an endpoint root.");
        interval["radial_inward_left"]=leftSign>0;
        interval["radial_inward_right"]=rightSign<0;
        roots.push_back(std::move(interval));
    }
    if(roots.size()!=atZero-atInfinity)
        throw Error(4,"Isolated positive radii did not cover the exact positive root count.");
    return roots;
}

#include "symbolic_global_radial_variable.inc"

Json classify(ScalarContext& context,const Json& request) {
    Ring ring(context,request);
    const auto n=ring.ids.size();
    const auto& entries=request.at("entries");
    if(n<3||!entries.is_array()||entries.size()!=n||context.complex()||context.approximate()||
       !request.value("conditions",Json::array()).empty())
        throw Error(1,"Supply an unconditional exact rational polynomial field in three to eight distinct real states.");
    auto field=ring.polynomials(entries);
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"Global radial classification requires a rational polynomial field defined on the whole real space.");

    const auto charted=request.contains("chart");
    if(charted!=request.contains("inverse"))
        throw Error(1,"Supply the polynomial chart and inverse together.");
    std::vector<Polynomial> inverse;
    if(charted) {
        auto transformed=transform(ring,field,request);
        if(!transformed)return unsupported("The supplied chart and inverse failed a global composition identity.");
        inverse=std::move(transformed->inverse);
        field=std::move(transformed->field);
    }

    Ring radial(context,{{"variables",{"penta_orbit_radius_squared"}}});
    const auto law=verifyRadialField(ring,radial,field);
    if(!law)return unsupported("The first two transformed equations do not have polynomial radial drift and angular velocity.",charted);

    const auto lifts=readLifts(ring,radial,field);
    if(!lifts)
        return unsupported("The additional states must form a radial matrix lift with planar polynomial forcing of degree at most eight.",charted);
    const auto coupling=liftAtAxis(*lifts);
    auto spectrum=verifyRadialHyperbolicity(radial,*lifts,coupling);
    if(!spectrum.hyperbolic) {
        auto answer=unsupported(lifts->constantCoupling?
            "The transverse matrix has an imaginary-axis eigenvalue, so this method cannot exhaust its periodic orbits.":
            "The transverse matrix was not proved hyperbolic at every nonnegative squared radius.",charted);
        answer["transverse_spectrum"]=std::move(spectrum.certificate);
        return answer;
    }

    auto radii=classifyRadii(radial,*law);
    const bool exists=radii.continuum||!radii.orbitRoots.empty();
    const bool simpleGraph=constant(law->angular)&&lifts->constantCoupling;
    const bool singleAngularRate=constant(law->angular);
    const auto omega=coefficient(law->angular,powers(0));
    auto answer=status("algebraic_certificate_verified","all_real_states_and_periods");
    answer["variables"]=ring.ids;
    answer["evidence"]=simpleGraph?
        charted?"exact_global_chart_radial_sturm_count_and_hyperbolic_lift":
            lifts->lowerTriangular?"exact_radial_identity_sturm_count_and_unique_triangular_lift":
                                   "exact_radial_identity_sturm_count_and_unique_hyperbolic_lift":
        "exact_radial_angular_partition_and_hyperbolic_lift";
    answer["coverage_complete"]=1;
    answer["orbit_excluded"]=exists?0:1;
    answer["chart_verified"]=charted?1:0;
    answer["transverse_hyperbolicity_verified"]=1;
    answer["orbit_count"]=radii.continuum?-1:static_cast<int>(radii.orbitRoots.size());
    answer["continuum"]=radii.continuum?1:0;
    answer["stationary_continuum"]=radii.stationaryContinuum?1:0;
    answer["least_period_verified"]=exists?1:0;
    answer["angular_rate"]=singleAngularRate?omega.str():std::string{};
    answer["angular_polynomial"]=radial.source(law->angular);
    answer["period_over_pi"]=exists&&singleAngularRate?Rational(2/abs(omega)).str():std::string{};
    answer["least_period_over_pi_formula"]=exists?(singleAngularRate?Rational(2/abs(omega)).str():
        "2/abs("+answer.at("angular_polynomial").get<std::string>()+")"):std::string{};
    answer["outcome"]=radii.continuum?"continuous_family":exists?"isolated_orbits":"no_nonconstant_orbits";
    answer["state_count"]=n;
    answer["radial_polynomial"]=radial.source(law->drift);
    answer["radius_squared_variable"]=radial.ids.front();
    answer["radius_squared_intervals"]=radiusTable(radii.orbitRoots);
    answer["stationary_radius_squared_intervals"]=radiusTable(radii.stationaryRoots);
    answer["period_over_pi_intervals"]={{"rows",radii.orbitRoots.size()},{"columns",2},
                                      {"entries",std::move(radii.periodRows)}};
    answer["radius_roots"]=std::move(radii.orbitRoots);
    answer["stationary_radius_roots"]=std::move(radii.stationaryRoots);
    answer["sturm_variations"]=std::move(radii.variations);
    answer["transverse_spectrum"]=std::move(spectrum.certificate);
    if(simpleGraph&&lifts->lowerTriangular) {
        auto rates=Json::array();
        for(std::size_t i=0;i<lifts->forcing.size();++i)rates.push_back(coupling(i,i).scalar.str());
        answer["transverse_rates"]=std::move(rates);
    }
    answer["text"]=radii.continuum?
        (answer.at("stationary_radius_roots").empty()?"Every strictly positive squared radius gives one periodic orbit.":
            "Every strictly positive squared radius except the isolated zero-angular-velocity radii gives one periodic orbit."):
        exists?std::to_string(answer.at("orbit_count").get<int>())+" periodic orbits exhaust all real states and periods.":
               "There are no nonconstant periodic orbits.";

    // Existence and uniqueness of the periodic lift follow from the
    // verified spectrum, even if expressing the graph exceeds the budget.
    answer["orbit_embedding_materialized"]=0;
    try {
        if(simpleGraph) {
            const auto graph=solveLifts(ring,lifts->forcing,coupling,omega);
            const auto entries=ring.sources(graph);
            const auto embedding=orbitEmbedding(ring,graph,inverse);
            answer["entries"]=entries;
            answer["orbit_embedding"]=embedding;
        } else {
            auto graph=solveVariableLifts(ring,radial,*lifts,law->angular,inverse);
            answer["orbit_embedding"]={{"rows",n},{"columns",1},{"entries",std::move(graph.embedding)}};
            answer["entries"]=std::move(graph.graph);
            answer["lift_mode_denominators"]=std::move(graph.denominators);
        }
        answer["rows"]=lifts->forcing.size();
        answer["columns"]=1;
        answer["orbit_embedding_materialized"]=1;
    } catch(const Error& error) {
        if(error.status!=7)throw;
        answer["orbit_embedding_diagnostic"]=error.what();
    }
    return answer;
}

}
