// Lateral Borel connections for upper-triangular systems with at most two coupled edges per path.
namespace coupled_stokes {
using irregular_stokes::add;
using irregular_stokes::copy;
using irregular_stokes::exactPoint;
using irregular_stokes::multiply;
using irregular_stokes::onPositiveRay;
using irregular_stokes::power;
using irregular_stokes::zero;
using fuchsian_transport::Matrix;
using fuchsian_transport::Point;

struct BorelEntry {
    std::vector<Point> numerator;
    std::vector<Point> quotient;
    Point pole;
    Point residue;
};

void scale(Point& point,const Rational& factor) {
    fmpq_mul(point.x.value,point.x.value,factor.value);
    fmpq_mul(point.y.value,point.y.value,factor.value);
}

Point negative(const Point& point) {
    Point result;
    fmpq_neg(result.x.value,point.x.value);
    fmpq_neg(result.y.value,point.y.value);
    return result;
}

Point logArgument(const Point& target,const Point& source) {
    Point conjugate;
    fmpq_set(conjugate.x.value,source.x.value);
    fmpq_neg(conjugate.y.value,source.y.value);
    auto quotient=multiply(target,conjugate);
    auto norm=multiply(source,conjugate);
    fmpq_div(quotient.x.value,quotient.x.value,norm.x.value);
    fmpq_div(quotient.y.value,quotient.y.value,norm.x.value);
    auto argument=negative(quotient);
    Rational one;
    fmpq_one(one.value);
    fmpq_add(argument.x.value,argument.x.value,one.value);
    return argument;
}

void lowerLog(acb_t result,const Point& argument,slong bits) {
    // On the selected cut the clockwise Borel ray gives arg(1-xi/c)=+pi.
    // A negative real component can always be reflected into the right half-plane.
    if(fmpq_sgn(argument.x.value)<0) {
        fuchsian_transport::toBall(result,negative(argument),bits);
        acb_log(result,result,bits);
        ComplexBall pi;
        arb_const_pi(acb_imagref(pi.value),bits);
        if(fmpq_sgn(argument.y.value)<0)acb_neg(pi.value,pi.value);
        acb_add(result,result,pi.value,bits);
        return;
    }
    fuchsian_transport::toBall(result,argument,bits);
    acb_log(result,result,bits);
}

void convolutionWeight(Rational& weight,std::size_t i,std::size_t j) {
    // Integral of (1-t)^i t^j between 0 and 1.
    fmpq_set_si(weight.value,1,static_cast<ulong>(i+j+1));
    for(std::size_t k=1;k<=i;++k) {
        fmpq_mul_si(weight.value,weight.value,static_cast<slong>(k));
        Rational divisor;
        fmpq_set_ui(divisor.value,static_cast<ulong>(j+k),1);
        fmpq_div(weight.value,weight.value,divisor.value);
    }
}

Point convolutionAt(ScalarContext& context,std::span<const Point> left,std::span<const Point> right,
                    std::span<const Point> powers) {
    Point value;
    for(std::size_t i=0;i<left.size();++i) {
        if(zero(left[i]))continue;
        for(std::size_t j=0;j<right.size();++j) {
            if(zero(right[j]))continue;
            context.tick();
            Rational weight;
            convolutionWeight(weight,i,j);
            auto term=multiply(multiply(left[i],right[j]),powers[i+j+1]);
            scale(term,weight);
            add(value,term);
        }
    }
    return value;
}

Point integralAt(ScalarContext& context,std::span<const Point> coefficients,std::span<const Point> powers) {
    Point value;
    for(std::size_t k=0;k<coefficients.size();++k) {
        if(zero(coefficients[k]))continue;
        context.tick();
        auto term=multiply(coefficients[k],powers[k+1]);
        Rational weight;
        fmpq_set_si(weight.value,1,static_cast<ulong>(k+1));
        scale(term,weight);
        add(value,term);
    }
    return value;
}

void readEntry(ScalarContext& context,BorelEntry& entry,const Json& real,const Json& imaginary,
               std::size_t row,long terms,const Point& first,const Point& second) {
    fuchsian_transport::difference(entry.pole,first,second);
    std::vector<Point> coefficients(static_cast<std::size_t>(terms));
    Rational factorial;
    fmpq_one(factorial.value);
    for(long d=0;d<terms;++d) {
        context.tick();
        auto& coefficient=coefficients[static_cast<std::size_t>(d)];
        const auto index=row*static_cast<std::size_t>(terms)+static_cast<std::size_t>(d);
        if(d)fmpq_mul_si(factorial.value,factorial.value,d);
        readRational(context,real.at(index),coefficient.x.value,512);
        if(!imaginary.empty())readRational(context,imaginary.at(index),coefficient.y.value,512);
        fmpq_div(coefficient.x.value,coefficient.x.value,factorial.value);
        fmpq_div(coefficient.y.value,coefficient.y.value,factorial.value);
    }
    while(!coefficients.empty()&&zero(coefficients.back()))coefficients.pop_back();
    if(!coefficients.empty()) {
        copy(entry.residue,irregular_stokes::residue(context,coefficients,entry.pole,&entry.quotient));
        entry.numerator=std::move(coefficients);
    }
}

void mergePolynomialConvolution(ScalarContext& context,std::vector<Point>& output,
                                std::span<const Point> left,std::span<const Point> right) {
    if(left.empty()||right.empty())return;
    output.resize(std::max(output.size(),left.size()+right.size()));
    for(std::size_t i=0;i<left.size();++i) {
        if(zero(left[i]))continue;
        for(std::size_t j=0;j<right.size();++j) {
            if(zero(right[j]))continue;
            context.tick();
            Rational weight;
            convolutionWeight(weight,i,j);
            auto term=multiply(left[i],right[j]);
            scale(term,weight);
            add(output[i+j+1],term);
        }
    }
}

void reduceAnalyticPaths(ScalarContext& context,std::span<BorelEntry> entries,long order) {
    auto at=[&](long i,long j)->BorelEntry& {return entries[static_cast<std::size_t>(i*order+j)];};
    for(long j=1;j<order;++j)for(long i=j;i-->0;) {
        auto& direct=at(i,j);
        std::vector<Point> numerator(direct.numerator.size());
        for(std::size_t k=0;k<numerator.size();++k)copy(numerator[k],direct.numerator[k]);
        // Each incoming edge uses the full Borel correction in this column.
        for(long k=i+1;k<j;++k) {
            const auto& edge=at(i,k);
            const auto& correction=at(k,j);
            if(edge.numerator.empty())continue;
            if(!zero(correction.residue))
                throw Error(1,"A deep coupling path with a nonremovable internal pole requires higher iterated Borel integrals.");
            mergePolynomialConvolution(context,numerator,edge.numerator,correction.quotient);
        }
        while(!numerator.empty()&&zero(numerator.back()))numerator.pop_back();
        direct.quotient.clear();
        Point value;
        if(!numerator.empty())copy(value,
            irregular_stokes::residue(context,numerator,direct.pole,&direct.quotient));
        copy(direct.residue,value);
        if(zero(direct.pole)&&!zero(direct.residue))
            throw Error(1,"An equal-mode coupling has a nonremovable pole at the Borel origin.");
    }
}

Json enclose(ScalarContext& context,const Json& request) {
    const auto& modes=request.at("entries");
    const auto& real=request.at("coupling");
    const auto& imaginary=request.value("imaginary_coupling",Json::array());
    const auto& direction=request.at("direction");
    const auto rank=request.value("pole_rank",1L);
    const auto precision=request.value("bits",128L);
    const auto orientation=request.value("orientation",1L);
    const auto terms=request.value("coupling_columns",0L);
    if(!modes.is_array()||modes.size()%2||modes.size()<4||modes.size()>16||rank<1||rank>8||
       precision<32||precision>1024||(orientation!=-1&&orientation!=1)||terms<1||terms>16||
       !direction.is_array()||direction.size()!=2||context.complex()||context.approximate())
        throw Error(1,"Supply 2..8 exact mode rows, a nonzero exact ray, pole rank 1..8 and 32..1024 bits.");
    const auto order=static_cast<long>(modes.size()/2);
    const auto expected=static_cast<std::size_t>(order*(order-1)/2*terms);
    if(!real.is_array()||real.size()!=expected||!imaginary.is_array()||
       (!imaginary.empty()&&imaginary.size()!=expected))
        throw Error(1,"Provide one coefficient row for each strict upper-triangular entry.");
    const auto directionPoint=fuchsian_transport::readPoint(context,direction,0);
    if(zero(directionPoint))throw Error(1,"The Stokes direction must be nonzero.");
    const auto ray=power(directionPoint,static_cast<unsigned>(rank));
    std::vector<Point> rates;
    for(std::size_t i=0;i<modes.size();i+=2) {
        rates.push_back(fuchsian_transport::readPoint(context,modes,i));
    }
    std::vector<BorelEntry> entries(static_cast<std::size_t>(order*order));
    const auto index=[order](long i,long j){return static_cast<std::size_t>(i*order+j);};
    std::vector<unsigned> pathLength(static_cast<std::size_t>(order));
    std::size_t row=0;
    for(long i=0;i<order;++i)for(long j=i+1;j<order;++j) {
        auto& entry=entries[index(i,j)];
        readEntry(context,entry,real,imaginary,row++,terms,rates[static_cast<std::size_t>(i)],
                  rates[static_cast<std::size_t>(j)]);
        if(!entry.numerator.empty()) {
            auto& depth=pathLength[static_cast<std::size_t>(j)];
            depth=std::max(depth,pathLength[static_cast<std::size_t>(i)]+1);

        }
    }
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"Use closed exact rational Stokes data without unresolved conditions.");

    const bool deep=std::ranges::any_of(pathLength,[](unsigned length){return length>2;});
    if(deep)reduceAnalyticPaths(context,entries,order);
    else for(const auto& entry:entries)
        if(zero(entry.pole)&&!zero(entry.residue))
            throw Error(1,"An equal-mode coupling has a nonremovable pole at the Borel origin.");

    const auto bits=precision+32;
    Matrix jump(order);
    auto certificate=Json::array();
    ComplexBall twoPiI;
    arb_const_pi(acb_imagref(twoPiI.value),bits);
    arb_mul_2exp_si(acb_imagref(twoPiI.value),acb_imagref(twoPiI.value),1);
    for(long i=0;i<order;++i)for(long j=i+1;j<order;++j) {
        const auto& direct=entries[index(i,j)];
        if(!onPositiveRay(direct.pole,ray))continue;
        Point rationalPart;
        copy(rationalPart,direct.residue);
        auto logTerms=Json::array();
        ComplexBall logs;
        std::vector<Point> powers(static_cast<std::size_t>(2*terms));
        fmpq_one(powers.front().x.value);
        // A product of kernels of degrees at most terms-1 and terms-2 needs at most 2*terms-2.
        for(std::size_t k=1;k<powers.size();++k)copy(powers[k],multiply(powers[k-1],direct.pole));
        for(long k=i+1;!deep&&k<j;++k) {
            const auto& left=entries[index(i,k)];
            const auto& right=entries[index(k,j)];
            if(left.numerator.empty()||right.numerator.empty())continue;
            add(rationalPart,convolutionAt(context,left.numerator,right.quotient,powers));
            const auto integral=integralAt(context,left.quotient,powers);
            add(rationalPart,negative(multiply(right.residue,integral)));
            const auto coefficient=multiply(left.residue,right.residue);
            if(zero(coefficient))continue;
            const auto argument=logArgument(direct.pole,right.pole);
            logTerms.push_back({{"through",k+1},{"coefficient",exactPoint(context,coefficient)},
                {"argument",exactPoint(context,argument)}});
            ComplexBall logarithm,scalar;
            lowerLog(logarithm.value,argument,bits);
            fuchsian_transport::toBall(scalar.value,coefficient,bits);
            acb_addmul(logs.value,logarithm.value,scalar.value,bits);
        }
        if(zero(rationalPart)&&logTerms.empty())continue;
        certificate.push_back({{"row",i+1},{"column",j+1},{"pole",exactPoint(context,direct.pole)},
            {"rational_part",exactPoint(context,rationalPart)},{"logs",std::move(logTerms)}});
        auto target=acb_mat_entry(jump.value,i,j);
        fuchsian_transport::toBall(target,rationalPart,bits);
        acb_add(target,target,logs.value,bits);
        acb_mul(target,target,twoPiI.value,bits);
        if(!acb_is_finite(target))throw Error(4,"The logarithmic Stokes entry could not be enclosed.");
    }
    if(orientation==-1) {
        Matrix inverse(order);
        for(long i=order;i-->0;)for(long j=i+1;j<order;++j) {
            auto target=acb_mat_entry(inverse.value,i,j);
            acb_neg(target,acb_mat_entry(jump.value,i,j));
            for(long k=i+1;k<j;++k)
                acb_submul(target,acb_mat_entry(jump.value,i,k),acb_mat_entry(inverse.value,k,j),bits);
        }
        acb_mat_swap(jump.value,inverse.value);
    }
    Matrix connection(order);
    acb_mat_one(connection.value);
    acb_mat_add(connection.value,connection.value,jump.value,bits);
    auto result=base("rigorous_enclosure","completed");
    fuchsian_transport::writeMatrixBounds(context,result,connection,bits);
    result.update({{"outcome","enclosed"},{"evidence","exact_borel_kernel_and_interval_certified"},
        {"verification","interval_certified"},
        {"coverage",deep?"upper_triangular_analytic_path_borel_stokes_connection":
            "upper_triangular_two_step_borel_stokes_connection"},
        {"method","Checked Borel kernels with outward-rounded lateral connection"},
        {"matrix_order",order},{"pole_rank",rank},{"orientation",orientation},{"working_precision_bits",bits},
        {"pulled_back_ray",exactPoint(context,ray)},{"borel_certificate",std::move(certificate)}});
    result["text"]="Certified coupled lateral connection for an upper-triangular system.";
    return result;
}
} // namespace coupled_stokes
