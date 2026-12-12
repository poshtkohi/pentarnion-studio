// Exact graph gauges for two-dimensional polynomial systems in u=1/z.
namespace irregular_riccati {
using fuchsian_transport::Point;

struct Poly {
    fmpq_poly_t value;
    Poly() { fmpq_poly_init(value); }
    ~Poly() { fmpq_poly_clear(value); }
    Poly(const Poly&)=delete;
    Poly(Poly&& other) noexcept : Poly() { fmpq_poly_swap(value,other.value); }
    Poly& operator=(const Poly&)=delete;
    slong degree() const { return fmpq_poly_degree(value); }
    bool zero() const { return fmpq_poly_is_zero(value); }
};

Poly residual(const Poly& b,const Poly& c,const Poly& h,const Poly& graph) {
    Poly result,term;
    fmpq_poly_mul(term.value,graph.value,graph.value);
    fmpq_poly_mul(result.value,b.value,term.value);
    fmpq_poly_mul(term.value,h.value,graph.value);
    fmpq_poly_sub(result.value,result.value,term.value);
    fmpq_poly_derivative(term.value,graph.value);
    fmpq_poly_add(result.value,result.value,term.value);
    fmpq_poly_sub(result.value,result.value,c.value);
    return result;
}

std::vector<Poly> linearGraphs(ScalarContext& context,const Poly& c,const Poly& h) {
    std::vector<Poly> graphs;
    Poly graph;
    if(h.zero()) {
        // The arbitrary integration constant is immaterial when both a=d and b=0.
        fmpq_poly_integral(graph.value,c.value);
    } else if(!c.zero()) {
        Rational leading,next;
        Poly zero;
        fmpq_poly_get_coeff_fmpq(leading.value,h.value,h.degree());
        for(slong j=c.degree()-h.degree();j>=0;--j) {
            context.tick();
            auto error=residual(zero,c,h,graph);
            fmpq_poly_get_coeff_fmpq(next.value,error.value,h.degree()+j);
            fmpq_div(next.value,next.value,leading.value);
            fmpq_poly_set_coeff_fmpq(graph.value,j,next.value);
        }
        if(!residual(zero,c,h,graph).zero())return graphs;
    }
    graphs.push_back(std::move(graph));
    return graphs;
}

// If s=bf-h/2, its Riccati equation is
// s^2+s'-(b'/b)s=bc+h^2/4+(b'/b)h/2-h'/2.
// At infinity the last two s-dependent terms have degree below degree(s).
Poly riccatiNumerator(const Poly& b,const Poly& c,const Poly& h) {
    Poly halfH,derivative,aux,numerator,part;
    fmpq_poly_scalar_div_si(halfH.value,h.value,2);
    fmpq_poly_mul(aux.value,b.value,c.value);
    fmpq_poly_mul(part.value,halfH.value,halfH.value);
    fmpq_poly_add(aux.value,aux.value,part.value);
    fmpq_poly_derivative(derivative.value,halfH.value);
    fmpq_poly_sub(aux.value,aux.value,derivative.value);
    fmpq_poly_mul(numerator.value,b.value,aux.value);
    fmpq_poly_derivative(derivative.value,b.value);
    fmpq_poly_mul(part.value,derivative.value,halfH.value);
    fmpq_poly_add(numerator.value,numerator.value,part.value);
    return numerator;
}

// The polynomial square head of Qnum/b fixes both possible polynomial parts of s.
std::vector<Poly> squareHeads(ScalarContext& context,const Poly& b,const Poly& numerator) {
    Poly head,remainder,part,s;
    fmpq_poly_divrem(head.value,remainder.value,numerator.value,b.value);
    std::vector<Poly> results;
    if(head.zero()) {
        results.push_back(std::move(s));
        return results;
    }
    if(head.degree()%2)return results;
    const slong degree=head.degree()/2;
    Rational leading,root,twiceRoot,next,known;
    fmpq_poly_get_coeff_fmpq(leading.value,head.value,head.degree());
    if(fmpq_sgn(leading.value)<0||!fmpz_is_square(fmpq_numref(leading.value))||
       !fmpz_is_square(fmpq_denref(leading.value)))return results;
    fmpz_sqrt(fmpq_numref(root.value),fmpq_numref(leading.value));
    fmpz_sqrt(fmpq_denref(root.value),fmpq_denref(leading.value));
    fmpq_mul_2exp(twiceRoot.value,root.value,1);
    fmpq_poly_set_coeff_fmpq(s.value,degree,root.value);
    for(slong k=degree-1;k>=0;--k) {
        context.tick();
        fmpq_poly_mul(part.value,s.value,s.value);
        fmpq_poly_get_coeff_fmpq(next.value,head.value,degree+k);
        fmpq_poly_get_coeff_fmpq(known.value,part.value,degree+k);
        fmpq_sub(next.value,next.value,known.value);
        fmpq_div(next.value,next.value,twiceRoot.value);
        fmpq_poly_set_coeff_fmpq(s.value,k,next.value);
    }
    Poly opposite;
    fmpq_poly_neg(opposite.value,s.value);
    results.push_back(std::move(s));
    results.push_back(std::move(opposite));
    return results;
}

std::vector<Poly> graphs(ScalarContext& context,const Poly& b,const Poly& c,const Poly& h) {
    if(b.zero())return linearGraphs(context,c,h);
    Poly halfH;
    fmpq_poly_scalar_div_si(halfH.value,h.value,2);
    std::vector<Poly> results;
    const auto numerator=riccatiNumerator(b,c,h);
    for(const auto& s:squareHeads(context,b,numerator)) {
        Poly dividend,graph,remainder;
        fmpq_poly_add(dividend.value,s.value,halfH.value);
        fmpq_poly_divrem(graph.value,remainder.value,dividend.value,b.value);
        if(remainder.zero()&&residual(b,c,h,graph).zero())results.push_back(std::move(graph));
    }
    return results;
}

bool hasDecay(const Poly& phase,const Point& ray) {
    if(phase.degree()<1)return false;
    Point power;
    fmpq_one(power.x.value);
    for(slong k=0;k<phase.degree();++k) {
        const auto product=irregular_polynomial::product(power,ray);
        fmpq_set(power.x.value,product.x.value);
        fmpq_set(power.y.value,product.y.value);
    }
    Rational coefficient;
    fmpq_poly_get_coeff_fmpq(coefficient.value,phase.value,phase.degree());
    return fmpq_sgn(power.x.value)*fmpq_sgn(coefficient.value)<0;
}

Json graphCoefficients(ScalarContext& context,const Poly& graph) {
    auto data=Json::array();
    const auto columns=std::max<slong>(1,graph.degree()+1);
    for(slong k=0;k<columns;++k) {
        Rational coefficient;
        fmpq_poly_get_coeff_fmpq(coefficient.value,graph.value,k);
        data.push_back(irregular_stokes::source(context,coefficient));
    }
    return {{"rows",1},{"columns",columns},{"entries",std::move(data)}};
}

#include "symbolic_irregular_primitive.inc"

Json enclose(ScalarContext& context,const Json& request) {
    const auto columns=request.value("columns",0L);
    const auto rationalGraph=request.value("rational_graph",0L);
    const auto bits=request.value("bits",128L),maxSteps=request.value("max_steps",1024L);
    const auto& entries=request.at("entries");
    const auto& rays=request.at("rays");
    const auto& bridge=request.value("bridge",Json::array());
    if(request.value("rows",0L)!=4||columns<1||columns>8||bits<32||bits>512||maxSteps<1||maxSteps>4096||
       rationalGraph<0||rationalGraph>1||
       !entries.is_array()||entries.size()!=static_cast<std::size_t>(4*columns)||
       !rays.is_array()||rays.size()!=4||!bridge.is_array()||bridge.size()%2||bridge.size()>24||
       context.complex()||context.approximate()||!context.conditions().empty())
        throw Error(1,"Use four exact rational coefficient rows, degree 0..7, two complex rays and 32..512 bits.");
    Poly input[4];
    Rational coefficient;
    for(slong i=0;i<4;++i)for(slong j=0;j<columns;++j) {
        context.tick();
        readRational(context,entries.at(static_cast<std::size_t>(i*columns+j)),coefficient.value,512);
        fmpq_poly_set_coeff_fmpq(input[i].value,j,coefficient.value);
    }
    const auto rayA=fuchsian_transport::readPoint(context,rays,0);
    const auto rayB=fuchsian_transport::readPoint(context,rays,2);
    if(irregular_polynomial::zero(rayA)||irregular_polynomial::zero(rayB))
        throw Error(1,"The sector rays must be nonzero.");
    std::vector<Point> waypoints;
    for(std::size_t i=0;i<bridge.size();i+=2)
        waypoints.push_back(fuchsian_transport::readPoint(context,bridge,i));
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"Use closed exact rational data without unresolved conditions.");

    constexpr auto method="Exact polynomial Riccati graph gauge and verified sector transport";
    slong graphCount=0;
    std::optional<Json> limited;
    for(const bool swapped:{false,true}) {
        const auto& a=input[swapped?3:0];
        const auto& b=input[swapped?2:1];
        const auto& c=input[swapped?1:2];
        const auto& d=input[swapped?0:3];
        Poly h;
        fmpq_poly_sub(h.value,d.value,a.value);
        for(const auto& graph:graphs(context,b,c,h)) {
            context.tick();
            ++graphCount;
            Poly product,diagA,diagB,phase,differential,check;
            fmpq_poly_mul(product.value,b.value,graph.value);
            fmpq_poly_add(diagA.value,a.value,product.value);
            fmpq_poly_sub(diagB.value,d.value,product.value);

            // Check the lower-left entry of A*T-T' - T*B independently.
            fmpq_poly_mul(check.value,d.value,graph.value);
            fmpq_poly_add(check.value,check.value,c.value);
            fmpq_poly_derivative(differential.value,graph.value);
            fmpq_poly_sub(check.value,check.value,differential.value);
            fmpq_poly_mul(product.value,graph.value,diagA.value);
            fmpq_poly_sub(check.value,check.value,product.value);
            if(!check.zero())throw Error(4,"The Riccati gauge identity failed exact recomposition.");

            fmpq_poly_integral(diagA.value,diagA.value);
            fmpq_poly_integral(diagB.value,diagB.value);
            fmpq_poly_sub(phase.value,diagB.value,diagA.value);
            if(!b.zero()&&(!hasDecay(phase,rayA)||!hasDecay(phase,rayB)))continue;
            const auto degree=std::max<slong>({1,diagA.degree(),diagB.degree()});
            if(degree>8)throw Error(4,"A polynomial graph produced an unexpected exponential mode degree.");
            const auto terms=std::max<slong>(1,b.degree()+1);
            std::vector<Point> modes(static_cast<std::size_t>(2*degree)),coupling(static_cast<std::size_t>(terms));
            slong covering=0;
            for(slong i=0;i<2;++i)for(slong k=1;k<=degree;++k) {
                auto& value=modes[static_cast<std::size_t>(i*degree+k-1)];
                fmpq_poly_get_coeff_fmpq(value.x.value,i==0?diagA.value:diagB.value,k);
                if(!irregular_polynomial::zero(value))covering=std::gcd(covering,k);
            }
            for(slong k=0;k<terms;++k)
                fmpq_poly_get_coeff_fmpq(coupling[static_cast<std::size_t>(k)].x.value,b.value,k);
            auto result=irregular_polynomial::strict_upper::enclose(context,2,degree,terms,0,bits,
                maxSteps,covering,modes,coupling,rayA,rayB,waypoints);
            result.update({{"normalization_method",method},{"normalization_verified",1},
                {"basis_swapped",swapped?1:0},{"graph_degree",std::max<slong>(0,graph.degree())},
                {"gauge_coordinates",graphCoefficients(context,graph)}});
            if(result.at("outcome")=="enclosed")return result;
            if(!limited)limited=std::move(result);
        }
    }
    if(rationalGraph) {
        auto primitive=primitiveConnection(context,input,rayA,rayB,waypoints,bits,maxSteps);
        if(primitive.at("normalization_verified")==1||(!limited&&(!graphCount||
           primitive.at("outcome")!="no_primitive_polynomial_vector"))) {
            primitive["graph_count"]=graphCount;
            return primitive;
        }
    }
    if(limited)return *limited;
    auto result=base("rigorous_enclosure","two_dimensional_polynomial_riccati_graphs");
    result.update({{"outcome",graphCount?"no_common_decay_in_graph_charts":"no_polynomial_invariant_graph"},
        {"verification","proved"},{"evidence","exact_polynomial_graph_search"},
        {"execution",graphCount?"partial":"completed"},{"matrix_order",2},{"normalization_method",method},
        {"normalization_verified",0},{"graph_count",graphCount}});
    result["text"]=graphCount?"The polynomial graph charts failed the exact decay tests for these rays.":
        "Both polynomial invariant graph charts were excluded by exact calculation.";
    return result;
}
} // namespace irregular_riccati
