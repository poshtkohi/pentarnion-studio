// Dyson tail and finite Taylor transport for the strict upper-triangular sector connection.
namespace strict_upper {
struct Poly {
    acb_poly_t value;
    Poly() { acb_poly_init(value); }
    ~Poly() { acb_poly_clear(value); }
    Poly(const Poly&)=delete;
    Poly& operator=(const Poly&)=delete;
};

struct Edge {
    slong row,column,power;
    Poly phase,amplitude;
    Edge(slong i,slong j,slong p):row(i),column(j),power(p) {}
};

void readPolynomial(Poly& out,std::span<const Point> coefficients,slong bits) {
    ComplexBall coefficient;
    for(std::size_t i=0;i<coefficients.size();++i) {
        toBall(coefficient.value,coefficients[i],bits);
        acb_poly_set_coeff_acb(out.value,static_cast<slong>(i),coefficient.value);
    }
}

void addTailError(Matrix& frame,const mag_t integralNorm,const std::vector<slong>& distance) {
    const auto order=acb_mat_nrows(frame.value);
    std::vector<Magnitude> terms(static_cast<std::size_t>(order));
    mag_one(terms[0].value);
    for(slong k=1;k<order;++k) {
        mag_mul(terms[k].value,terms[k-1].value,integralNorm);
        mag_div_ui(terms[k].value,terms[k].value,static_cast<ulong>(k));
    }
    for(slong i=0;i<order;++i)for(slong j=i+1;j<order;++j) {
        const auto first=distance[i*order+j];
        if(first>=order)continue;
        Magnitude bound;
        for(slong k=first;k<order;++k)mag_add(bound.value,bound.value,terms[k].value);
        acb_add_error_mag(acb_mat_entry(frame.value,i,j),bound.value);
    }
}

bool analyticDisk(const std::deque<Edge>& edges,const acb_t centre,const acb_t step,slong bits) {
    ComplexBall box,phase,amplitude,power;
    Magnitude stepNorm,boxRadius,sum,term;
    acb_get_mag(stepNorm.value,step);
    mag_mul_2exp_si(boxRadius.value,stepNorm.value,1);
    acb_set(box.value,centre);
    acb_add_error_mag(box.value,boxRadius.value);
    for(const auto& edge:edges) {
        if(edge.power<0&&acb_contains_zero(box.value))return false;
        acb_poly_evaluate(phase.value,edge.phase.value,box.value,bits);
        acb_poly_evaluate(amplitude.value,edge.amplitude.value,box.value,bits);
        if(edge.power) {
            acb_pow_si(power.value,box.value,edge.power,bits);
            acb_mul(amplitude.value,amplitude.value,power.value,bits);
        }
        acb_exp(phase.value,phase.value,bits);
        acb_mul(amplitude.value,amplitude.value,phase.value,bits);
        if(!acb_is_finite(amplitude.value))return false;
        acb_get_mag(term.value,amplitude.value);
        mag_add(sum.value,sum.value,term.value);
    }
    mag_mul(sum.value,sum.value,stepNorm.value);
    return mag_cmp_2exp_si(sum.value,3)<=0;
}

void localTransport(ScalarContext& context,Matrix& output,const std::deque<Edge>& edges,
                    const std::vector<slong>& distance,const acb_t centre,const acb_t step,slong digits) {
    const auto order=acb_mat_nrows(output.value),bits=digits+64,terms=digits+32;
    const auto size=static_cast<std::size_t>(order*order);
    std::vector<Poly> coefficients(size),solutions(size);
    Poly variable,phase,amplitude,exponential,power,inverse,product,derivative;
    acb_poly_set_coeff_acb(variable.value,0,centre);
    acb_poly_set_coeff_acb(variable.value,1,step);
    for(const auto& edge:edges) {
        context.tick(static_cast<std::size_t>(terms)*(5+edge.phase.value->length+edge.amplitude.value->length));
        acb_poly_compose(phase.value,edge.phase.value,variable.value,bits);
        acb_poly_compose(amplitude.value,edge.amplitude.value,variable.value,bits);
        if(edge.power) {
            const auto exponent=static_cast<ulong>(edge.power<0?-edge.power:edge.power);
            acb_poly_pow_ui_trunc_binexp(power.value,variable.value,exponent,terms,bits);
            if(edge.power<0) {
                acb_poly_inv_series(inverse.value,power.value,terms,bits);
                acb_poly_mullow(amplitude.value,amplitude.value,inverse.value,terms,bits);
            } else acb_poly_mullow(amplitude.value,amplitude.value,power.value,terms,bits);
        }
        acb_poly_exp_series(exponential.value,phase.value,terms,bits);
        auto& coefficient=coefficients[edge.row*order+edge.column];
        acb_poly_mullow(coefficient.value,amplitude.value,exponential.value,terms,bits);
        acb_poly_scalar_mul(coefficient.value,coefficient.value,step,bits);
    }
    ComplexBall one;
    acb_one(one.value);
    Magnitude remainder;
    // ||A(t)|| <= 8 on |t| <= 2. The exact nilpotent Dyson sum through order seven is < 2^17.
    // Cauchy's bound at t=1 gives ||tail|| < 2^17 / 2^terms.
    mag_set_ui_2exp_si(remainder.value,1,17-terms);
    acb_mat_one(output.value);
    for(slong i=order-1;i>=0;--i)for(slong j=i+1;j<order;++j) {
        if(distance[i*order+j]>=order)continue;
        const auto index=i*order+j;
        acb_poly_set(derivative.value,coefficients[index].value);
        for(slong k=i+1;k<j;++k) {
            const auto& left=coefficients[i*order+k];
            if(acb_poly_is_zero(left.value)||distance[k*order+j]>=order)continue;
            context.tick(4*static_cast<std::size_t>(terms));
            acb_poly_mullow(product.value,left.value,solutions[k*order+j].value,terms,bits);
            acb_poly_add(derivative.value,derivative.value,product.value,bits);
        }
        acb_poly_integral(solutions[index].value,derivative.value,bits);
        auto atOne=acb_mat_entry(output.value,i,j);
        acb_poly_evaluate(atOne,solutions[index].value,one.value,bits);
        acb_add_error_mag(atOne,remainder.value);
    }
}

Point midpoint(const Point& start,const Point& end) {
    Point mid;
    fmpq_add(mid.x.value,start.x.value,end.x.value);
    fmpq_add(mid.y.value,start.y.value,end.y.value);
    fmpq_div_2exp(mid.x.value,mid.x.value,1);
    fmpq_div_2exp(mid.y.value,mid.y.value,1);
    return mid;
}

bool finiteTransport(ScalarContext& context,Matrix& result,const std::deque<Edge>& edges,
                     const std::vector<slong>& distance,const std::vector<Point>& vertices,
                     slong bits,slong stepsLimit,slong& steps) {
    struct Segment { Point start,end; slong depth; };
    const auto order=acb_mat_nrows(result.value),workBits=bits+64;
    const auto hasPole=std::any_of(edges.begin(),edges.end(),[](const auto& edge){return edge.power<0;});
    Matrix local(order);
    ComplexBall centre,step;
    acb_mat_one(result.value);
    const Point origin;
    for(std::size_t i=1;i<vertices.size();++i) {
        if(hasPole&&fuchsian_transport::meetsPole(vertices[i-1],vertices[i],origin))
            throw Error(1,"A bridge segment touches the Laurent pole at u=0. Supply bridge vertices avoiding it.");
        std::vector<Segment> pending{{vertices[i-1],vertices[i],0}};
        while(!pending.empty()) {
            const auto part=pending.back();
            pending.pop_back();
            if(fuchsian_transport::equal(part.start,part.end))continue;
            if(steps>=stepsLimit||part.depth>48)return false;
            context.tick(1+8*edges.size());
            Point displacement;
            fuchsian_transport::difference(displacement,part.end,part.start);
            toBall(centre.value,part.start,workBits);
            toBall(step.value,displacement,workBits);
            if(!analyticDisk(edges,centre.value,step.value,workBits)) {
                const auto mid=midpoint(part.start,part.end);
                pending.push_back({mid,part.end,part.depth+1});
                pending.push_back({part.start,mid,part.depth+1});
                continue;
            }
            localTransport(context,local,edges,distance,centre.value,step.value,bits);
            if(!acb_mat_is_finite(local.value))return false;
            acb_mat_mul(result.value,local.value,result.value,workBits);
            if(!acb_mat_is_finite(result.value))return false;
            ++steps;
        }
    }
    return true;
}

Json enclose(ScalarContext& context,slong order,slong degree,slong terms,slong minPower,slong bits,
             slong stepsLimit,slong covering,const std::vector<Point>& modes,const std::vector<Point>& coupling,
             const Point& rayA,const Point& rayB,const std::vector<Point>& waypoints) {
    const auto workBits=bits+64;
    auto result=base("rigorous_enclosure","polynomial_exponential_strict_triangular_sector_connection");
    result["coefficient_domain"]="complex_rectangular_enclosure";
    const auto unresolved=[&](std::string_view status,std::string_view message) {
        result.update({{"execution","partial"},{"outcome",status},{"diagnostic",message},{"evidence","unchecked"}});
        return result;
    };
    std::deque<Edge> edges;
    std::vector<slong> distance(static_cast<std::size_t>(order*order),order);
    std::vector<slong> longest(static_cast<std::size_t>(order));
    slong radiusA=1,radiusB=1,chain=0;
    Magnitude tailA,tailB;
    auto tails=Json::array();
    std::size_t offset=0;
    for(slong i=0;i<order;++i)for(slong j=i+1;j<order;++j,offset+=static_cast<std::size_t>(terms)) {
        const auto fullAmplitude=std::span<const Point>(coupling).subspan(offset,static_cast<std::size_t>(terms));
        const auto first=std::find_if_not(fullAmplitude.begin(),fullAmplitude.end(),zero);
        if(first==fullAmplitude.end())continue;
        for(slong k=0;k<terms;++k)
            if(!zero(fullAmplitude[static_cast<std::size_t>(k)]))
                covering=std::gcd(covering,minPower+k+1);
        const auto last=std::find_if_not(fullAmplitude.rbegin(),fullAmplitude.rend(),zero).base();
        const std::span<const Point> amplitude(first,last);
        const auto activePower=minPower+static_cast<slong>(first-fullAmplitude.begin());
        std::vector<Point> phase(static_cast<std::size_t>(degree+1));
        for(slong k=1;k<=degree;++k)
            fuchsian_transport::difference(phase[static_cast<std::size_t>(k)],
                modes[static_cast<std::size_t>(j*degree+k-1)],modes[static_cast<std::size_t>(i*degree+k-1)]);
        while(phase.size()>1&&zero(phase.back()))phase.pop_back();
        if(phase.size()==1)throw Error(1,"A nonzero coupling needs distinct exponential polynomials.");
        Tail a,b;
        if(!chooseTail(context,a,phase,amplitude,activePower,rayA,bits+16)||
           !chooseTail(context,b,phase,amplitude,activePower,rayB,bits+16))
            return unresolved("tail_bound_limit","Could not certify both exponential tails within the permitted cutoff.");
        radiusA=std::max(radiusA,a.radius);
        radiusB=std::max(radiusB,b.radius);
        mag_add(tailA.value,tailA.value,a.bound.value);
        mag_add(tailB.value,tailB.value,b.bound.value);
        tails.push_back({{"row",i+1},{"column",j+1},{"radius_a",a.radius},{"radius_b",b.radius},
                         {"difference_degree",phase.size()-1},{"each_tail_error_exp2",-bits-24}});
        distance[i*order+j]=1;
        longest[j]=std::max(longest[j],longest[i]+1);
        chain=std::max(chain,longest[j]);
        edges.emplace_back(i,j,activePower);
        readPolynomial(edges.back().phase,phase,workBits);
        readPolynomial(edges.back().amplitude,amplitude,workBits);
    }
    for(slong k=0;k<order;++k)for(slong i=0;i<k;++i)for(slong j=k+1;j<order;++j)
        distance[i*order+j]=std::min(distance[i*order+j],distance[i*order+k]+distance[k*order+j]);

    // Every entry starts at zero along both rays. In the common finite frame,
    // C = U(A, infinity_A) * U(B, A) * U(infinity_B, B), in time order.
    Matrix connection(order),incoming(order),outgoing(order);
    acb_mat_one(connection.value);
    acb_mat_one(incoming.value);
    acb_mat_one(outgoing.value);
    slong steps=0;
    if(!edges.empty()) {
        std::vector<Point> vertices;
        vertices.reserve(waypoints.size()+2);
        vertices.push_back(scale(rayB,radiusB));
        for(const auto& waypoint:waypoints)vertices.push_back(waypoint);
        vertices.push_back(scale(rayA,radiusA));
        if(!finiteTransport(context,connection,edges,distance,vertices,bits,stepsLimit,steps))
            return unresolved("transport_limit","The certified finite transport exhausted its subdivision budget.");
        addTailError(incoming,tailB.value,distance);
        addTailError(outgoing,tailA.value,distance);
        acb_mat_mul(connection.value,connection.value,incoming.value,workBits);
        acb_mat_mul(connection.value,outgoing.value,connection.value,workBits);
        if(!acb_mat_is_finite(connection.value))
            return unresolved("transport_limit","The finite and infinite transport factors did not give finite enclosures.");
    }
    fuchsian_transport::writeMatrixBounds(context,result,connection,workBits);
    result.update({{"outcome","enclosed"},{"verification","interval_certified"},
        {"evidence","exact_decay_and_interval_certified"},{"matrix_order",order},
        {"working_precision_bits",workBits},{"common_pullback_degree",std::max<slong>(1,covering)},
        {"strict_upper",1},{"transport_steps",steps},{"longest_coupling_chain",chain},
        {"tail_certificates",std::move(tails)},
        {"method","Exact decay sectors, nilpotent Dyson tails and ordered Taylor transport"}});
    result["text"]="Certified connection between interacting strict-upper-triangular sector frames.";
    return result;
}
} // namespace strict_upper
