// Borel residue certificates for a block-triangular, unramified irregular system.
namespace irregular_stokes {
using fuchsian_transport::Matrix;
using fuchsian_transport::Point;

bool zero(const Point& value) {
    return fmpq_is_zero(value.x.value)&&fmpq_is_zero(value.y.value);
}

void copy(Point& a,const Point& b) {
    fmpq_set(a.x.value,b.x.value);
    fmpq_set(a.y.value,b.y.value);
}

void add(Point& a,const Point& b) {
    fmpq_add(a.x.value,a.x.value,b.x.value);
    fmpq_add(a.y.value,a.y.value,b.y.value);
}

Point multiply(const Point& a,const Point& b) {
    Point product;
    Rational term;
    fmpq_mul(product.x.value,a.x.value,b.x.value);
    fmpq_mul(term.value,a.y.value,b.y.value);
    fmpq_sub(product.x.value,product.x.value,term.value);
    fmpq_mul(product.y.value,a.x.value,b.y.value);
    fmpq_mul(term.value,a.y.value,b.x.value);
    fmpq_add(product.y.value,product.y.value,term.value);
    return product;
}

Point power(const Point& base,unsigned exponent) {
    Point result;
    fmpq_one(result.x.value);
    for(unsigned i=0;i<exponent;++i)copy(result,multiply(result,base));
    return result;
}

std::string source(ScalarContext& context,const Rational& value) {
    return context.source(context.rational(flintText(fmpq_get_str(nullptr,10,value.value))));
}

Json exactPoint(ScalarContext& context,const Point& value) {
    return {source(context,value.x),source(context,value.y)};
}

bool onPositiveRay(const Point& pole,const Point& ray) {
    Rational x,y;
    fmpq_mul(x.value,pole.x.value,ray.y.value);
    fmpq_mul(y.value,pole.y.value,ray.x.value);
    if(!fmpq_equal(x.value,y.value))return false;
    fmpq_mul(x.value,pole.x.value,ray.x.value);
    fmpq_mul(y.value,pole.y.value,ray.y.value);
    fmpq_add(x.value,x.value,y.value);
    return fmpq_sgn(x.value)>0;
}

Point residue(ScalarContext& context,std::span<const Point> coefficients,const Point& pole,
              std::vector<Point>* quotient=nullptr) {
    Point value;
    std::vector<Point> polynomialPart(coefficients.size()-1);
    for(std::size_t index=coefficients.size();index>0;--index) {
        context.tick();
        copy(value,multiply(value,pole));
        add(value,coefficients[index-1]);
        if(index>1) {
            fmpq_set(polynomialPart[index-2].x.value,value.x.value);
            fmpq_set(polynomialPart[index-2].y.value,value.y.value);
        }
    }
    // Recover every numerator coefficient from the polynomial part and the residue.
    for(std::size_t i=0;i<coefficients.size();++i) {
        Point expected;
        if(i<polynomialPart.size()) {
            copy(expected,multiply(pole,polynomialPart[i]));
            fmpq_neg(expected.x.value,expected.x.value);
            fmpq_neg(expected.y.value,expected.y.value);
        }
        if(i==0)add(expected,value);
        else add(expected,polynomialPart[i-1]);
        if(!fuchsian_transport::equal(expected,coefficients[i]))
            throw Error(4,"The exact Borel numerator failed synthetic recomposition.");
    }
    if(quotient)*quotient=std::move(polynomialPart);
    return value;
}

Json enclose(ScalarContext& context,const Json& request) {
    const auto& modes=request.at("entries");
    const auto& real=request.at("coupling");
    const auto& imaginary=request.value("imaginary_coupling",Json::array());
    const auto& direction=request.at("direction");
    const auto split=request.value("split",0L);
    const auto ranks=request.value("pole_rank",1L);
    const auto precision=request.value("bits",128L);
    const auto orientation=request.value("orientation",1L);
    const auto terms=request.value("coupling_columns",0L);
    if(!modes.is_array()||modes.size()%2||modes.size()<4||modes.size()>16||split<1||
       split>=static_cast<long>(modes.size()/2)||ranks<1||ranks>8||precision<32||precision>1024||
       (orientation!=-1&&orientation!=1)||terms<1||terms>16||!direction.is_array()||direction.size()!=2)
        throw Error(1,"Supply 2..8 mode rows, a nontrivial upper block, a nonzero Gaussian-rational ray, pole rank 1..8 and 32..1024 bits.");
    const auto order=static_cast<long>(modes.size()/2),right=order-split;
    const auto expected=static_cast<std::size_t>(split*right*terms);
    if(!real.is_array()||real.size()!=expected||!imaginary.is_array()||
       (!imaginary.empty()&&imaginary.size()!=expected)||context.complex()||context.approximate())
        throw Error(1,"Provide one exact coupling row per upper-block entry, with 1..16 coefficients in ascending positive powers.");
    const auto ray=fuchsian_transport::readPoint(context,direction,0);
    if(zero(ray))throw Error(1,"The Stokes direction must be nonzero.");
    const auto pullback=power(ray,static_cast<unsigned>(ranks));
    std::vector<Point> rates,selected(static_cast<std::size_t>(order*order));
    for(std::size_t i=0;i<modes.size();i+=2)rates.push_back(fuchsian_transport::readPoint(context,modes,i));
    auto poles=Json::array();
    unsigned active=0;
    for(long i=0;i<split;++i)for(long j=0;j<right;++j) {
        std::vector<Point> coefficients(static_cast<std::size_t>(terms));
        Rational factorial;
        fmpq_one(factorial.value);
        const auto start=static_cast<std::size_t>((i*right+j)*terms);
        for(long d=0;d<terms;++d) {
            context.tick();
            if(d)fmpq_mul_si(factorial.value,factorial.value,d);
            auto& coefficient=coefficients[static_cast<std::size_t>(d)];
            readRational(context,real.at(start+static_cast<std::size_t>(d)),coefficient.x.value,512);
            if(!imaginary.empty())
                readRational(context,imaginary.at(start+static_cast<std::size_t>(d)),coefficient.y.value,512);
            fmpq_div(coefficient.x.value,coefficient.x.value,factorial.value);
            fmpq_div(coefficient.y.value,coefficient.y.value,factorial.value);
        }
        if(std::ranges::all_of(coefficients,[](const Point& value){return zero(value);}))continue;
        Point difference;
        fuchsian_transport::difference(difference,rates[static_cast<std::size_t>(i)],
                                           rates[static_cast<std::size_t>(split+j)]);
        if(zero(difference)&&!zero(coefficients.front()))
            throw Error(1,"An equal-mode linear coupling has logarithmic monodromy and requires a different normalization.");
        auto jump=residue(context,coefficients,difference);
        const bool included=!zero(jump)&&onPositiveRay(difference,pullback);
        poles.push_back({{"row",i+1},{"column",split+j+1},{"pole",exactPoint(context,difference)},
            {"residue",exactPoint(context,jump)},{"removable",zero(jump)},{"selected",included}});
        if(!included)continue;
        if(orientation==-1) {
            fmpq_neg(jump.x.value,jump.x.value);
            fmpq_neg(jump.y.value,jump.y.value);
        }
        copy(selected[static_cast<std::size_t>(i*order+split+j)],jump);
        ++active;
    }
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"Use closed exact rational Stokes data without unresolved conditions.");

    const auto workingBits=precision+32;
    Matrix connection(order);
    acb_mat_one(connection.value);
    ComplexBall twoPiI,entry;
    arb_const_pi(acb_imagref(twoPiI.value),workingBits);
    arb_mul_2exp_si(acb_imagref(twoPiI.value),acb_imagref(twoPiI.value),1);
    auto realCoefficients=Json::array(),imaginaryCoefficients=Json::array();
    for(long i=0;i<order;++i)for(long j=0;j<order;++j) {
        const auto& coefficient=selected[static_cast<std::size_t>(i*order+j)];
        realCoefficients.push_back(source(context,coefficient.x));
        imaginaryCoefficients.push_back(source(context,coefficient.y));
        if(zero(coefficient))continue;
        fuchsian_transport::toBall(entry.value,coefficient,workingBits);
        acb_mul(acb_mat_entry(connection.value,i,j),entry.value,twoPiI.value,workingBits);
    }
    auto result=base("rigorous_enclosure","completed");
    fuchsian_transport::writeMatrixBounds(context,result,connection,workingBits);
    result.update({{"outcome","enclosed"},{"evidence","exact_borel_residue_and_interval_certified"},
        {"coverage","block_triangular_monomial_irregular_stokes_connection"},{"verification","interval_certified"},
        {"method","Exact Borel residues and outward-rounded Stokes matrix"},
        {"matrix_order",order},{"pole_rank",ranks},{"orientation",orientation},{"active_entries",active},
        {"working_precision_bits",workingBits},{"pulled_back_ray",exactPoint(context,pullback)},
        {"borel_poles",std::move(poles)},
        {"jump_real",{{"rows",order},{"columns",order},{"entries",std::move(realCoefficients)}}},
        {"jump_imaginary",{{"rows",order},{"columns",order},{"entries",std::move(imaginaryCoefficients)}}}});
    result["text"]="Certified lateral connection with "+std::to_string(active)+
        (active==1?" nonzero Stokes entry.":" nonzero Stokes entries.");
    return result;
}
} // namespace irregular_stokes
