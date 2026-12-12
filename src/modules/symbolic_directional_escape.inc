// Exact invariant directional boxes and physical-clock comparison.
namespace directional_escape {
namespace rational_box=feasibility::rational_box;
using rational_box::Box;
using rational_box::Interval;

Interval range(Ring& chart,const Polynomial& polynomial,const Box& box) {
    std::vector<rational_box::Powers> powers;
    powers.reserve(box.size());
    for(const auto& axis:box)powers.push_back(rational_box::intervalPowers(chart.context,axis));
    Interval sum{0,0};
    for(const auto& [exponent,coefficient]:polynomial) {
        chart.context.tick(box.size()+1);
        Interval term{coefficient,coefficient};
        for(std::size_t j=0;j<box.size();++j)
            if(exponent[j])term=rational_box::multiply(term,powers[j][exponent[j]]);
        sum.lower+=term.lower;
        sum.upper+=term.upper;
        checkCoefficient(sum.lower);
        checkCoefficient(sum.upper);
    }
    return sum;
}

std::optional<Interval> certifySign(Ring& chart,const Polynomial& polynomial,Box initial,
                                    unsigned depth,bool strict) {
    std::vector<std::pair<Box,unsigned>> pending;
    pending.emplace_back(std::move(initial),depth);
    std::optional<Interval> bounds;
    while(!pending.empty()) {
        auto [box,remaining]=std::move(pending.back());
        pending.pop_back();
        const auto enclosure=range(chart,polynomial,box);
        if(strict?enclosure.lower>0:enclosure.lower>=0) {
            if(!bounds)bounds=enclosure;
            else {
                bounds->lower=std::min(bounds->lower,enclosure.lower);
                bounds->upper=std::max(bounds->upper,enclosure.upper);
            }
            continue;
        }
        if(!remaining||(strict?enclosure.upper<=0:enclosure.upper<0))return {};
        std::size_t axis=0;
        Rational width=0;
        for(std::size_t j=0;j<box.size();++j) {
            const Rational gap=box[j].upper-box[j].lower;
            if(gap>width) {width=gap;axis=j;}
        }
        if(width==0)return {};
        const Rational middle=(box[axis].lower+box[axis].upper)/2;
        auto right=box;
        box[axis].upper=middle;
        right[axis].lower=middle;
        pending.emplace_back(std::move(right),remaining-1);
        pending.emplace_back(std::move(box),remaining-1);
    }
    return bounds;
}

Json certify(Ring& physical,const Json& request) {
    const auto n=physical.ids.size();
    const auto axisOption=request.value("axis",1u),depth=request.value("subdivision_depth",4u);
    const auto direction=request.value("direction",1);
    const auto& rawBox=request.at("box");
    if(n<1||n>5||axisOption<1||axisOption>n||depth>8||(direction!=1&&direction!=-1)||
       !rawBox.is_array()||rawBox.size()!=2*n||physical.context.complex()||
       physical.context.approximate()||!physical.context.conditions().empty())
        throw Error(1,"Use one to five exact real state polynomials, an exact two-column chart box and a signed axis.");
    const auto field=physical.polynomials(request.at("entries"),5);
    if(field.size()!=n)throw Error(1,"Supply one field polynomial per state.");
    std::vector<unsigned> weights(n,1);
    if(const auto rawWeights=request.find("weights");rawWeights!=request.end()) {
        if(!rawWeights->is_array()||rawWeights->size()!=n)
            throw Error(1,"Use one exact positive integer weight per physical state.");
        for(std::size_t j=0;j<n;++j) {
            const auto weight=regional_lyapunov::closedRational(physical,(*rawWeights)[j]);
            if(weight<1||weight>4||denominator(weight)!=1)
                throw Error(1,"Directional weights must be integers from one to four.");
            weights[j]=weight.convert_to<unsigned>();
        }
    }
    const auto weightedDegree=[&](const Monomial& powers){
        return std::inner_product(weights.begin(),weights.end(),powers.begin(),0u);
    };
    unsigned clockPower=0;
    for(std::size_t i=0;i<n;++i)for(const auto& [powers,coefficient]:field[i]) {
        (void)coefficient;
        if(degree(powers)>12)throw Error(7,"Certified directional escape supports total field degree through twelve.");
        const auto d=weightedDegree(powers);
        if(d>weights[i])clockPower=std::max(clockPower,d-weights[i]);
    }
    if(clockPower>16)throw Error(7,"The weighted physical-clock exponent exceeds sixteen.");
    Box box;
    for(std::size_t i=0;i<n;++i) {
        const auto lower=regional_lyapunov::closedRational(physical,rawBox[2*i]);
        const auto upper=regional_lyapunov::closedRational(physical,rawBox[2*i+1]);
        if(lower>=upper||(i==0&&lower!=0))
            throw Error(1,"The first chart interval must start at zero and every interval must have positive width.");
        box.push_back({lower,upper});
    }
    const auto start=request.contains("initial_radius")?regional_lyapunov::closedRational(physical,request.at("initial_radius")):box[0].upper;
    const auto end=regional_lyapunov::closedRational(physical,request.value("target_radius",Json("0")));
    if(start>box[0].upper||start<=0||end<0||end>=start||!physical.context.conditions().empty())
        throw Error(1,"Use unconditional exact radii with 0 <= target < initial <= the upper radial bound.");
    const auto axis=axisOption-1;
    std::vector<std::string> names;
    for(std::size_t i=0;i<n;++i) {
        auto name="penta_directional_escape_"+std::to_string(i+1);
        while(std::ranges::find(physical.ids,name)!=physical.ids.end())name+="_";
        names.push_back(std::move(name));
    }
    Ring chart(physical.context,{{"variables",names}});
    std::vector<Polynomial> scaled(n,chart.zero());
    for(std::size_t i=0;i<n;++i)for(const auto& [source,value]:field[i]) {
        Monomial powers{};
        const auto exponent=clockPower+weights[i]-weightedDegree(source);
        if(exponent>rational_box::maximumPower)
            throw Error(7,"A scaled radial monomial exceeds the certified interval power limit.");
        powers[0]=static_cast<std::uint8_t>(exponent);
        for(std::size_t j=0,k=1;j<n;++j)if(j!=axis)powers[k++]=source[j];
        chart.addTerm(scaled[i],powers,direction==-1&&(source[axis]%2)?-value:value);
    }
    auto contraction=chart.zero();
    chart.addScaled(contraction,scaled[axis],{},Rational(direction)/weights[axis]);
    auto report=status("unchecked","directional_invariant_box_clock_comparison");
    report["invariant_box_verified"]=0;
    report["clock_power"]=clockPower;
    report["chart_symbols"]=names;
    report["directional_weights"]=weights;
    const auto reject=[&](std::string_view reason,const char* explanation){
        report["outcome"]=reason;
        report["text"]=explanation;
        return report;
    };
    const auto radial=certifySign(chart,contraction,box,depth,true);
    if(!radial)return reject("radial_contraction_unresolved","No strictly positive radial contraction was proved throughout the closed box.");
    auto faces=Json::array();
    auto transformed=std::vector<Polynomial>{chart.zero()};
    Monomial radialPower{};
    radialPower[0]=1;
    chart.addScaled(transformed.front(),contraction,radialPower,-1);
    for(std::size_t j=0,k=1;j<n;++j) {
        if(j==axis)continue;
        auto slope=scaled[j];
        Monomial slopePower{};
        slopePower[k]=1;
        chart.addScaled(slope,contraction,slopePower,-Rational(weights[j]));
        transformed.push_back(slope);
        auto side=box;
        side[k].upper=side[k].lower;
        const auto lower=certifySign(chart,slope,side,depth,false);
        auto inverse=chart.zero();
        chart.addScaled(inverse,slope,{},-1);
        side[k]=box[k];
        side[k].lower=side[k].upper;
        const auto upper=certifySign(chart,inverse,side,depth,false);
        if(!lower||!upper) {
            report["failed_face"]=k+1;
            return reject("face_invariance_unresolved","A transverse face could not be proved inward or tangent.");
        }
        faces.push_back({{"chart_coordinate",k+1},{"lower_inward",lower->lower.str()},{"upper_inward",upper->lower.str()}});
        ++k;
    }
    Monomial clock{};
    clock[0]=static_cast<std::uint8_t>(clockPower);
    auto clockField=chart.zero();
    chart.addTerm(clockField,clock,1);
    transformed.push_back(clockField);
    report.update({{"invariant_box_verified",1},{"verification","exact_inward_faces_and_radial_comparison"},
        {"evidence","exact_rational_interval_bounds_and_clock_identity"},{"face_certificates",std::move(faces)},
        {"chart_rhs",chart.sources(transformed)},
        {"radial_bounds",{{"rows",1},{"columns",2},{"entries",{radial->lower.str(),radial->upper.str()}}}},
        {"initial_radius",start.str()},{"target_radius",end.str()}});
    if(clockPower==0) {
        if(end==0) return reject("infinite_physical_time","The certified directional trajectories escape only in infinite physical time.");
        // The exact logarithmic clock interval is represented symbolically.
        const Rational ratio=start/end;
        const auto log="log("+ratio.str()+")";
        report["entries"]={log+"/("+radial->upper.str()+")",log+"/("+radial->lower.str()+")"};
    } else {
        const Rational integral=(scalarPower(chart,start,clockPower)-scalarPower(chart,end,clockPower))/clockPower;
        const Rational lower=integral/radial->upper,upper=integral/radial->lower;
        report["entries"]={lower.str(),upper.str()};
    }
    report["rows"]=1;
    report["columns"]=2;
    report["outcome"]=end==0?"finite_escape_time_enclosed":"travel_time_enclosed";
    report["text"]=end==0?"The directional invariant box certifies finite physical escape time.":
        "The directional invariant box certifies the physical time to the target radius.";
    return report;
}
} // namespace directional_escape
