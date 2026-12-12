// Included after polynomial matrix minors and exact real-root isolation.
namespace affine_sdp_line {

struct Minor {
    Polynomial polynomial;
    Sturm distinctRootSequence;
};

struct RootBox {
    Rational lower,upper;
};

Json solve(Ring& ring,const Json& request) {
    const auto n=request.at("rows").get<std::size_t>();
    const auto bits=request.value("bits",32L);
    if(ring.ids.size()!=1||ring.context.complex()||ring.context.approximate()||
       n<1||n>4||request.at("columns").get<std::size_t>()!=n||bits<8||bits>80)
        throw Error(1,"Affine SDP line search requires one real variable, matrix order 1..4 and 8..80 isolation bits.");
    const auto entries=ring.polynomials(request.at("entries"),16);
    if(entries.size()!=n*n)throw Error(1,"The affine SDP matrix has the wrong number of entries.");
    const auto objective=ring.polynomial(request.value("objective",Json("1")));
    if(!constantPolynomial(objective)||!ring.context.conditions().empty())
        throw Error(1,"Affine SDP line search requires unconditional rational data and a constant objective coefficient.");
    const auto slope=objective.empty()?Rational(0):objective.begin()->second;
    ParameterTable matrix(n,std::vector<Polynomial>(n,ring.zero()));
    for(std::size_t i=0;i<n;++i)
        for(std::size_t j=0;j<n;++j) {
            const auto& entry=entries[i*n+j];
            if(entry!=entries[j*n+i]||(!entry.empty()&&degree(entry.rbegin()->first)>1))
                throw Error(1,"Use a symmetric polynomial matrix affine in the selected variable.");
            matrix[i][j]=entry;
        }

    auto eventPolynomial=ring.constant(1);
    std::vector<Minor> minors;
    auto minorEvidence=Json::array();
    for(std::size_t order=1;order<=n;++order)
        for(auto indices:matrixSubsets(n,order)) {
            auto determinant=parameterMinor(ring,matrix,indices,indices);
            for(auto& index:indices)++index;
            minorEvidence.push_back({{"indices",std::move(indices)},{"polynomial",ring.source(determinant)}});
            Sturm sequence;
            if(!constantPolynomial(determinant)) {
                const auto monic=ring.monic(determinant);
                const auto simple=ring.exactQuotient(monic,ring.gcd(monic,ring.derivative(monic,0)));
                const auto newFactors=ring.exactQuotient(simple,ring.gcd(simple,eventPolynomial));
                eventPolynomial=ring.multiply(eventPolynomial,newFactors);
                sequence=sturmSequence(ring,simple);
            }
            minors.push_back({std::move(determinant),std::move(sequence)});
        }

    auto rootEvidence=isolateReal(ring,eventPolynomial,static_cast<unsigned>(bits),80).at("root_intervals");
    std::vector<RootBox> roots;
    for(const auto& evidence:rootEvidence)
        roots.push_back({Rational(evidence.at("left").get<std::string>()),
                         Rational(evidence.at("right").get<std::string>())});
    const auto cellCount=2*roots.size()+1;
    auto cells=Json::array();
    std::optional<std::size_t> first,last;
    for(std::size_t i=0;i<cellCount;++i) {
        ring.context.tick();
        const auto index=i/2;
        const bool point=i%2!=0;
        Rational sample=0;
        if(point)sample=roots[index].lower;
        else if(!roots.empty()) {
            if(index==0)sample=roots.front().lower-1;
            else if(index==roots.size())sample=roots.back().upper+1;
            else sample=(roots[index-1].upper+roots[index].lower)/2;
        }
        auto signs=Json::array();
        bool feasible=true;
        for(const auto& minor:minors) {
            const bool vanishesAtRoot=point&&!minor.distinctRootSequence.empty()&&
                variations(ring,minor.distinctRootSequence,roots[index].lower)>
                variations(ring,minor.distinctRootSequence,roots[index].upper);
            const auto value=vanishesAtRoot?Rational(0):atPoint(ring,minor.polynomial,sample);
            signs.push_back(value<0?-1:value>0?1:0);
            feasible=feasible&&value>=0;
        }
        Json cell={{"kind",point?"algebraic_point":"open_interval"},
                   {"principal_minor_signs",std::move(signs)},{"feasible",feasible}};
        if(point)cell["root"]=index+1;
        else {
            cell["sample"]=sample.str();
            if(index)cell["lower_root"]=index;
            if(index<roots.size())cell["upper_root"]=index+1;
        }
        cells.push_back(std::move(cell));
        if(feasible) {
            if(last&&i!=*last+1)throw Error(4,"The feasible cells violate convexity of the affine PSD constraint.");
            if(!first)first=i;
            last=i;
        }
    }

    auto report=status("algebraic_certificate_verified","entire_real_affine_line");
    report["feasible"]=first?1:0;
    report["coverage_complete"]=1;
    report["has_lower"]=0;
    report["has_upper"]=0;
    report["has_optimal_interval"]=0;
    report["feasible_kind"]="empty";
    report["solution_status"]="infeasible";
    report["principal_minors"]=std::move(minorEvidence);
    report["sign_cells"]=std::move(cells);
    report["roots"]=std::move(rootEvidence);
    report["defining_polynomial"]=ring.source(eventPolynomial);
    report["objective_coefficient"]=slope.str();
    if(!first)return report;
    const bool hasLower=*first!=0,hasUpper=*last+1!=cellCount;
    if((hasLower&&*first%2==0)||(hasUpper&&*last%2==0))
        throw Error(4,"The feasible cells violate closedness of the affine PSD constraint.");
    report["has_lower"]=hasLower?1:0;
    report["has_upper"]=hasUpper?1:0;
    report["feasible_kind"]=hasLower?(hasUpper?(*first==*last?"singleton":"closed_interval"):"lower_bounded"):
                                   (hasUpper?"upper_bounded":"whole_line");
    if(hasLower)report["lower_endpoint"]=report.at("roots").at(*first/2);
    if(hasUpper)report["upper_endpoint"]=report.at("roots").at(*last/2);
    if((slope>0&&!hasLower)||(slope<0&&!hasUpper)) {
        report["solution_status"]="unbounded_below";
        return report;
    }
    Rational minimumLower=0,minimumUpper=0;
    if(slope!=0) {
        const auto index=(slope>0?*first:*last)/2;
        const auto& optimum=roots[index];
        minimumLower=slope>0?slope*optimum.lower:slope*optimum.upper;
        minimumUpper=slope>0?slope*optimum.upper:slope*optimum.lower;
        checkCoefficient(minimumLower);
        checkCoefficient(minimumUpper);
        report["minimizer"]=report.at("roots").at(index);
    }
    report["solution_status"]=slope==0?"constant_objective":"optimal";
    report["has_optimal_interval"]=1;
    report["entries"]={minimumLower.str(),minimumUpper.str()};
    report["rows"]=1;
    report["columns"]=2;
    return report;
}
} // namespace affine_sdp_line
