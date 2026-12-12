// Exact certificates in a finite family of diagonal quadratics.
namespace regional_lyapunov {

Json squareRow(Ring& ring,const Rational& weight,std::size_t generator,const Polynomial& root) {
    return Json::array({weight.str(),std::to_string(generator),ring.source(root)});
}

Polynomial monomialRoot(Ring& ring,const Monomial& powers,const std::vector<Polynomial>& shifts) {
    auto root=ring.constant(1);
    for(std::size_t axis=0;axis<shifts.size();++axis) {
        const unsigned exponent=powers[axis]/2;
        if(exponent)root=ring.multiply(root,ring.power(shifts[axis],exponent));
    }
    return root;
}

bool useSymmetricGenerator(Ring& ring,Polynomial& coefficients,const Monomial& powers,const Rational& weight,
                           const std::vector<Rational>& halfWidths,const std::vector<Polynomial>& shifts,Json& rows) {
    for(std::size_t axis=0;axis<shifts.size();++axis) {
        if(halfWidths[axis]==0||powers[axis]<2)continue;
        auto base=powers;
        base[axis]-=2;
        const auto available=coefficients.find(base);
        if(available==coefficients.end())continue;
        const Rational cost=weight*halfWidths[axis]*halfWidths[axis];
        checkCoefficient(cost);
        if(available->second<cost)continue;
        ring.addTerm(coefficients,powers,weight);
        ring.addTerm(coefficients,base,-cost);
        rows.push_back(squareRow(ring,weight,axis+1,monomialRoot(ring,base,shifts)));
        return true;
    }
    return false;
}

std::string decreaseWitness(Ring& ring,Polynomial coefficients,const std::vector<Polynomial>& shifts,
                            const std::vector<Rational>& halfWidths,Json& rows) {
    std::vector<std::pair<Monomial,Rational>> deficits;
    for(const auto& [powers,coefficient]:coefficients) {
        ring.context.tick();
        if(std::any_of(powers.begin(),powers.end(),[](auto exponent){return exponent%2!=0;}))
            return "odd_residual_monomial";
        if(coefficient<0)deficits.emplace_back(powers,-coefficient);
    }
    if(deficits.size()>24)return "witness_row_limit";
    for(const auto& [powers,weight]:deficits) {
        if(!useSymmetricGenerator(ring,coefficients,powers,weight,halfWidths,shifts,rows))
            return "unmatched_negative_even_monomial";
    }
    if(rows.size()+coefficients.size()>24)return "witness_row_limit";
    for(const auto& [powers,coefficient]:coefficients)
        rows.push_back(squareRow(ring,coefficient,0,monomialRoot(ring,powers,shifts)));
    return {};
}

Json search(Ring& ring,const Json& request) {
    if(ring.context.complex()||ring.context.approximate()||ring.ids.size()>5)
        throw Error(1,"The diagonal search accepts up to five states with exact rational polynomial coefficients.");
    for(const auto* key:{"weights","level","positive_margin","decrease_margin"})
        if(!request.contains(key))throw Error(1,std::string("Missing diagonal Lyapunov search option ")+key+".");
    const auto field=ring.polynomials(request.at("entries"),5);
    if(field.size()!=ring.ids.size())throw Error(1,"Supply one field polynomial per declared state.");
    const auto equilibrium=closedColumn(ring,request,"equilibrium");
    const auto lower=closedColumn(ring,request,"lower");
    const auto upper=closedColumn(ring,request,"upper");
    const auto alpha=closedRational(ring,request.at("positive_margin"));
    const auto beta=closedRational(ring,request.at("decrease_margin"));
    const auto level=closedRational(ring,request.at("level"));
    if(alpha<=0||beta<=0||level<=0)
        throw Error(1,"The level and both Lyapunov margins must be strictly positive.");
    const auto& inputWeights=request.at("weights");
    if(!inputWeights.is_array()||inputWeights.empty()||inputWeights.size()>32)
        throw Error(1,"Supply 1 to 32 positive rational weight rows.");
    std::vector<std::vector<Rational>> candidates;
    for(const auto& row:inputWeights) {
        if(!row.is_array()||row.size()!=ring.ids.size())
            throw Error(1,"A weight row needs one entry per declared state.");
        std::vector<Rational> weights;
        for(const auto& entry:row) {
            auto weight=closedRational(ring,entry);
            if(weight<=0)throw Error(1,"Diagonal Lyapunov weights must be strictly positive.");
            weights.push_back(std::move(weight));
        }
        candidates.push_back(std::move(weights));
    }
    if(!ring.context.conditions().empty())
        throw Error(1,"The field and search settings must be polynomial on the entire closed box.");

    Substitutions point, translate;
    std::vector<Polynomial> shifts, squares;
    std::vector<Rational> halfWidths;
    auto squaredDistance=ring.zero();
    Rational boundaryDistance=upper.front()-lower.front();
    for(std::size_t axis=0;axis<ring.ids.size();++axis) {
        const Rational left=equilibrium[axis]-lower[axis],right=upper[axis]-equilibrium[axis];
        if(left<=0||right<=0)
            throw Error(1,"The proposed equilibrium must be strictly inside every box coordinate.");
        boundaryDistance=std::min({boundaryDistance,left,right});
        halfWidths.push_back(left==right?left:Rational(0));
        point.emplace(ring.ids[axis],ring.expression(ring.constant(equilibrium[axis])));
        Monomial x{};
        x[axis]=1;
        auto shift=ring.constant(-equilibrium[axis]);
        ring.addTerm(shift,x,1);
        squares.push_back(ring.power(shift,2));
        shifts.push_back(std::move(shift));
        ring.addScaled(squaredDistance,squares.back(),{},1);
        if(equilibrium[axis]!=0) {
            auto translateAxis=ring.constant(equilibrium[axis]);
            ring.addTerm(translateAxis,x,1);
            translate.emplace(ring.ids[axis],ring.expression(translateAxis));
        }
    }
    const Rational boundaryBound=alpha*boundaryDistance*boundaryDistance;
    checkCoefficient(boundaryBound);
    const bool inside=level<boundaryBound;
    const bool stationary=std::all_of(field.begin(),field.end(),
        [&](const Polynomial& entry){return vanishesAt(ring,entry,point);});
    auto log=Json::array();
    const auto finish=[&](Json report,std::size_t selected) {
        report["selected_candidate"]=selected;
        report["candidates_tested"]=log.size();
        report["candidates_total"]=candidates.size();
        report["search_log"]=std::move(log);
        return report;
    };
    const auto noCertificate=[&](const char* outcome,const char* diagnostic) {
        auto report=result(ring,{},"unchecked","unresolved_cases_remain");
        report["outcome"]=outcome;
        report["diagnostic"]=diagnostic;
        report["evidence"]="no_regional_certificate";
        report["equilibrium_verified"]=stationary;
        report["level_inside_box"]=inside;
        report["boundary_lower_bound"]=ring.source(ring.constant(boundaryBound));
        return finish(std::move(report),0);
    };
    if(!stationary)
        return noCertificate("not_equilibrium","The vector field is nonzero at the supplied point.");
    if(!inside)
        return noCertificate("level_not_strictly_inside","The level fails the strict boundary test for the supplied positivity margin.");

    for(std::size_t index=0;index<candidates.size();++index) {
        const auto& weights=candidates[index];
        if(std::any_of(weights.begin(),weights.end(),[&](const auto& weight){return weight<alpha;})) {
            log.push_back({{"candidate",index+1},{"status","insufficient_positive_margin"}});
            continue;
        }
        auto candidate=ring.zero();
        auto positive=Json::array();
        for(std::size_t axis=0;axis<weights.size();++axis) {
            ring.addScaled(candidate,squares[axis],{},weights[axis]);
            if(weights[axis]>alpha)positive.push_back(squareRow(ring,weights[axis]-alpha,0,shifts[axis]));
        }
        auto decrease=ring.zero();
        ring.addScaled(decrease,lieDerivative(ring,candidate,field),{},-1);
        ring.addScaled(decrease,squaredDistance,{},-beta);
        if(!translate.empty()) {
            const auto centered=ring.context.substitute(ring.expression(decrease),translate);
            decrease=ring.fromGraph(expressionGraph(ring.context,centered));
        }
        auto decreaseRows=Json::array();
        const auto failure=decreaseWitness(ring,std::move(decrease),shifts,halfWidths,decreaseRows);
        if(!failure.empty()) {
            log.push_back({{"candidate",index+1},{"status",failure}});
            continue;
        }
        auto witness=request;
        witness["candidate"]=ring.source(candidate);
        witness["positive_squares"]=std::move(positive);
        witness["decrease_squares"]=std::move(decreaseRows);
        auto report=verify(ring,witness);
        if(report.at("verification")!="algebraic_certificate_verified")
            throw Error(4,"The diagonal search constructed a witness that failed exact regional verification.");
        log.push_back({{"candidate",index+1},{"status","verified"}});
        for(const auto* key:{"candidate","equilibrium","lower","upper","level","positive_margin","decrease_margin",
                            "positive_squares","decrease_squares"})
            report["certificate_options"][key]=witness.at(key);
        return finish(std::move(report),index+1);
    }
    return noCertificate("search_exhausted",
        "The supplied diagonal weights yielded no certificate in the implemented square and symmetric-box template.");
}

}
