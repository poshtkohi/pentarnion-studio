// Included by symbolic_flint.cpp after ComplexBall and Magnitude.
namespace fuchsian_transport {

struct Point {
    Rational x,y;
};

struct Matrix {
    acb_mat_t value;
    explicit Matrix(slong order) { acb_mat_init(value,order,order); }
    ~Matrix() { acb_mat_clear(value); }
    Matrix(const Matrix&)=delete;
    Matrix& operator=(const Matrix&)=delete;
    Matrix(Matrix&& other) noexcept : Matrix(0) { acb_mat_swap(value,other.value); }
};

struct LocalPole {
    Matrix residueTimesRatio;
    Matrix quotient;
    ComplexBall ratio;
    explicit LocalPole(slong order) : residueTimesRatio(order),quotient(order) {}
};

Point readPoint(ScalarContext& context,const Json& coordinates,std::size_t offset) {
    Point point;
    readRational(context,coordinates.at(offset),point.x.value,512);
    readRational(context,coordinates.at(offset+1),point.y.value,512);
    return point;
}

void difference(Point& result,const Point& a,const Point& b) {
    fmpq_sub(result.x.value,a.x.value,b.x.value);
    fmpq_sub(result.y.value,a.y.value,b.y.value);
}

bool equal(const Point& a,const Point& b) {
    return fmpq_equal(a.x.value,b.x.value)&&fmpq_equal(a.y.value,b.y.value);
}

bool between(const fmpq_t a,const fmpq_t b,const fmpq_t c) {
    const auto left=fmpq_cmp(a,b);
    const auto right=fmpq_cmp(a,c);
    return left==0||right==0||(left>0)!=(right>0);
}

bool meetsPole(const Point& start,const Point& end,const Point& pole) {
    if(!between(pole.x.value,start.x.value,end.x.value)||
       !between(pole.y.value,start.y.value,end.y.value)) return false;
    Point edge,offset;
    difference(edge,end,start);
    difference(offset,pole,start);
    Rational left,right;
    fmpq_mul(left.value,edge.x.value,offset.y.value);
    fmpq_mul(right.value,edge.y.value,offset.x.value);
    return fmpq_equal(left.value,right.value);
}

void toBall(acb_t result,const Point& point,slong bits) {
    arb_set_fmpq(acb_realref(result),point.x.value,bits);
    arb_set_fmpq(acb_imagref(result),point.y.value,bits);
}

bool shortStep(Point& step,const Point& start,const Point& end,const std::vector<Point>& poles) {
    difference(step,end,start);
    Rational distance,dx,dy,length;
    bool first=true;
    for(const auto& pole:poles) {
        fmpq_sub(dx.value,start.x.value,pole.x.value);
        fmpq_sub(dy.value,start.y.value,pole.y.value);
        fmpq_abs(dx.value,dx.value);
        fmpq_abs(dy.value,dy.value);
        const auto maxCoordinate=fmpq_cmp(dx.value,dy.value)>=0?dx.value:dy.value;
        if(first||fmpq_cmp(maxCoordinate,distance.value)<0) fmpq_set(distance.value,maxCoordinate);
        first=false;
    }
    fmpq_div_2exp(distance.value,distance.value,3);
    fmpq_abs(dx.value,step.x.value);
    fmpq_abs(dy.value,step.y.value);
    fmpq_add(length.value,dx.value,dy.value);
    return fmpq_cmp(length.value,distance.value)<=0;
}

bool localTransport(ScalarContext& context,Matrix& output,const Point& centre,const Point& step,
                    const std::vector<Point>& poles,const std::vector<Matrix>& residues,
                    slong terms,const mag_t tail,slong bits) {
    const auto order=acb_mat_nrows(output.value);
    ComplexBall displacement,denominator;
    toBall(displacement.value,step,bits);
    std::vector<std::unique_ptr<LocalPole>> local;
    local.reserve(poles.size());
    for(std::size_t j=0;j<poles.size();++j) {
        Point separation;
        difference(separation,centre,poles[j]);
        toBall(denominator.value,separation,bits);
        if(acb_contains_zero(denominator.value)) return false;
        auto entry=std::make_unique<LocalPole>(order);
        acb_div(entry->ratio.value,displacement.value,denominator.value,bits);
        acb_mat_scalar_mul_acb(entry->residueTimesRatio.value,residues[j].value,entry->ratio.value,bits);
        acb_neg(entry->ratio.value,entry->ratio.value);
        local.push_back(std::move(entry));
    }

    // In t=(z-centre)/step, H_j=F/(1-rho_j*t), rho_j=-step/(centre-pole_j).
    // Thus H_{j,k}=F_k+rho_j*H_{j,k-1}.  The coefficient in F' is the
    // ordered sum of (A_j*step/(centre-pole_j))*H_{j,k}.
    Matrix coefficient(order),product(order),sum(order);
    acb_mat_one(coefficient.value);
    acb_mat_one(output.value);
    for(slong k=1;k<=terms;++k) {
        context.tick(static_cast<std::size_t>(1+order*order)+local.size()*static_cast<std::size_t>(order*order*order));
        acb_mat_zero(sum.value);
        for(auto& pole:local) {
            acb_mat_scalar_mul_acb(pole->quotient.value,pole->quotient.value,pole->ratio.value,bits);
            acb_mat_add(pole->quotient.value,pole->quotient.value,coefficient.value,bits);
            acb_mat_mul(product.value,pole->residueTimesRatio.value,pole->quotient.value,bits);
            acb_mat_add(sum.value,sum.value,product.value,bits);
        }
        acb_mat_scalar_div_si(coefficient.value,sum.value,k,bits);
        acb_mat_add(output.value,output.value,coefficient.value,bits);
    }
    acb_mat_add_error_mag(output.value,tail);
    return acb_mat_is_finite(output.value)!=0;
}

void writeMatrixBounds(ScalarContext& context,Json& result,const Matrix& transport,slong workingBits) {
    const auto order=acb_mat_nrows(transport.value);
    auto bounds=Json::array();
    auto resultEntries=Json::array();
    Endpoint lower,upper;
    for(slong row=0;row<order;++row) for(slong column=0;column<order;++column) {
        auto entryBounds=Json::array();
        const auto z=acb_mat_entry(transport.value,row,column);
        for(const auto axis:{acb_realref(z),acb_imagref(z)}) {
            arb_get_interval_arf(lower.value,upper.value,axis,workingBits);
            entryBounds.push_back(Json::array({dyadic(lower),dyadic(upper)}));
            resultEntries.push_back(exactEndpoint(context,lower.value));
            resultEntries.push_back(exactEndpoint(context,upper.value));
        }
        bounds.push_back(std::move(entryBounds));
    }
    result["entries"]=std::move(resultEntries);
    result["bounds"]=std::move(bounds);
    result["rows"]=order*order;
    result["columns"]=4;
}

Json enclose(ScalarContext& context,const Json& request,Matrix* transportOutput=nullptr) {
    const auto bits=request.value("bits",128L);
    const auto pathCount=request.value("vertex_count",std::size_t{});
    const auto order=request.value("matrix_order",0L);
    const auto stepsLimit=request.value("max_steps",1024L);
    const auto& pathEntries=request.at("entries");
    const auto& poleEntries=request.at("poles");
    const auto& realEntries=request.at("residues");
    const auto imaginaryEntries=request.value("imaginary_residues",Json::array());
    const auto poleCount=poleEntries.size()/2;
    if(bits<32||bits>512||stepsLimit<1||stepsLimit>4096||pathCount<2||pathCount>257||
       order<1||order>8||!pathEntries.is_array()||pathEntries.size()!=2*pathCount||
       !poleEntries.is_array()||poleEntries.size()!=2*poleCount||poleCount==0||poleCount>16||
       !realEntries.is_array()||realEntries.size()!=poleCount*static_cast<std::size_t>(order*order)||
       !imaginaryEntries.is_array()||(!imaginaryEntries.empty()&&imaginaryEntries.size()!=realEntries.size())||
       context.approximate()||context.complex())
        throw Error(1,"Use 2 to 257 exact path vertices, 1 to 16 poles, order 1 to 8 residues, 32 to 512 bits and 1 to 4096 steps.");

    std::vector<Point> path,poles;
    path.reserve(pathCount);
    poles.reserve(poleCount);
    for(std::size_t i=0;i<pathCount;++i) path.push_back(readPoint(context,pathEntries,2*i));
    for(std::size_t i=0;i<poleCount;++i) {
        auto pole=readPoint(context,poleEntries,2*i);
        if(std::any_of(poles.begin(),poles.end(),[&](const Point& prior){return equal(pole,prior);}))
            throw Error(1,"Pole locations must be distinct. Combine residues for identical locations.");
        poles.push_back(std::move(pole));
    }
    const auto workingBits=bits+32;
    std::vector<Matrix> residues;
    residues.reserve(poleCount);
    Magnitude normSum,norm;
    Rational entry;
    for(std::size_t j=0;j<poleCount;++j) {
        auto& residue=residues.emplace_back(order);
        for(slong row=0;row<order;++row) for(slong column=0;column<order;++column) {
            const auto i=j*static_cast<std::size_t>(order*order)+static_cast<std::size_t>(row*order+column);
            auto destination=acb_mat_entry(residue.value,row,column);
            readRational(context,realEntries.at(i),entry.value,512);
            arb_set_fmpq(acb_realref(destination),entry.value,workingBits);
            if(!imaginaryEntries.empty()) {
                readRational(context,imaginaryEntries.at(i),entry.value,512);
                arb_set_fmpq(acb_imagref(destination),entry.value,workingBits);
            }
        }
        acb_mat_bound_inf_norm(norm.value,residue.value);
        mag_add(normSum.value,normSum.value,norm.value);
    }
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"Use closed rational coordinates and residues with no unresolved conditions.");

    auto result=base("rigorous_enclosure","partial");
    result["coefficient_domain"]="complex_rectangular_enclosure";
    result["method"]="Path-ordered ACB Taylor transport with a Cauchy tail bound";
    result["path_kind"]=equal(path.front(),path.back())?"monodromy":"connection";
    result["matrix_order"]=order;
    result["pole_count"]=poleCount;
    result["edge_count"]=pathCount-1;
    result["working_precision_bits"]=workingBits;
    result["requested_tail_bits"]=bits;
    result["step_count"]=0;
    result["bad_edge"]=0;
    result["bad_pole"]=0;
    result["input"]=request;
    const auto unresolved=[&](std::string_view outcome,std::string_view diagnostic) {
        result["execution"]="partial";
        result["evidence"]="unchecked";
        result["outcome"]=outcome;
        result["diagnostic"]=diagnostic;
        return result;
    };
    for(std::size_t i=1;i<pathCount;++i) for(std::size_t j=0;j<poleCount;++j) {
        context.tick();
        if(meetsPole(path[i-1],path[i],poles[j])) {
            result["bad_edge"]=i;
            result["bad_pole"]=j+1;
            return unresolved("path_meets_pole","The indicated polygonal segment contains a declared pole.");
        }
    }

    // At every centre, exact rational geometry forces |step/(centre-pole)| <= 1/8.
    // On |t| <= 4 the scaled differential matrix is bounded by sum(||A_j||)/4.
    // Integrating radially gives ||F(t)|| <= exp(sum(||A_j||)). Cauchy's bound
    // then gives a tail at t=1 of at most 2 exp(sum(||A_j||)) 4^(-terms-1).
    if(mag_cmp_2exp_si(normSum.value,8)>0)
        return unresolved("residue_norm_limit","The enclosure supports a summed residue norm at most 256.");
    Magnitude tail;
    mag_exp(tail.value,normSum.value);
    mag_mul_2exp_si(tail.value,tail.value,-1);
    slong terms=0;
    while(mag_cmp_2exp_si(tail.value,-bits-24)>0) {
        ++terms;
        mag_mul_2exp_si(tail.value,tail.value,-2);
    }
    result["taylor_order"]=terms;

    Matrix transport(order),stepTransport(order),newTransport(order);
    acb_mat_one(transport.value);
    slong steps=0;
    for(std::size_t segment=1;segment<pathCount;++segment) {
        Point centre=path[segment-1];
        if(equal(centre,path[segment])) continue;
        std::vector<Point> pending{path[segment]};
        while(!pending.empty()) {
            if(steps==stepsLimit) {
                result["bad_edge"]=segment;
                return unresolved("step_limit","The exact segment subdivision exceeded the requested step allowance.");
            }
            context.tick(1+poles.size());
            const auto& end=pending.back();
            Point step;
            if(!shortStep(step,centre,end,poles)) {
                Point midpoint;
                fmpq_add(midpoint.x.value,centre.x.value,end.x.value);
                fmpq_add(midpoint.y.value,centre.y.value,end.y.value);
                fmpq_div_2exp(midpoint.x.value,midpoint.x.value,1);
                fmpq_div_2exp(midpoint.y.value,midpoint.y.value,1);
                pending.push_back(std::move(midpoint));
                continue;
            }
            if(!localTransport(context,stepTransport,centre,step,poles,residues,terms,tail.value,workingBits))
                return unresolved("inconclusive","A local Taylor transport did not produce a finite enclosure.");
            acb_mat_mul(newTransport.value,stepTransport.value,transport.value,workingBits);
            if(!acb_mat_is_finite(newTransport.value))
                return unresolved("inconclusive","Interval matrix composition did not produce a finite enclosure.");
            acb_mat_swap(newTransport.value,transport.value);
            fmpq_set(centre.x.value,end.x.value);
            fmpq_set(centre.y.value,end.y.value);
            pending.pop_back();
            result["step_count"]=++steps;
        }
    }

    if(transportOutput)acb_mat_swap(transportOutput->value,transport.value);
    else writeMatrixBounds(context,result,transport,workingBits);
    result["coverage"]="complete_for_declared_scope";
    result["verification"]="interval_certified";
    result["evidence"]="interval_certified";
    result["outcome"]="enclosed";
    result["conditions"]=Json::array();
    result["text"]="Certified "+result.at("path_kind").get<std::string>()+" transport for an order "+
        std::to_string(order)+" rational Fuchsian system along "+std::to_string(steps)+" Taylor steps.";
    return result;
}

} // namespace fuchsian_transport
