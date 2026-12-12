// Included with the other native exact polynomial ODE operations.
namespace ode_taylor {
using Series=std::vector<Rational>;

Series multiply(Ring& ring,const Series& a,const Series& b,std::size_t order) {
    Series result(order+1);
    for(std::size_t i=0;i<=order;++i) {
        if(a[i]==0)continue;
        for(std::size_t j=0;j+i<=order;++j) {
            ring.context.tick();
            if(b[j]==0)continue;
            result[i+j]+=a[i]*b[j];
            checkCoefficient(result[i+j]);
        }
    }
    return result;
}

Series substitute(Ring& ring,const Polynomial& function,const std::vector<Series>& coordinates,std::size_t order) {
    Series result(order+1);
    for(const auto& [exponents,coefficient]:function) {
        Series term(order+1);
        term.front()=coefficient;
        for(std::size_t i=0;i<coordinates.size();++i) {
            for(unsigned power=exponents[i];power>0;--power)
                term=multiply(ring,term,coordinates[i],order);
        }
        for(std::size_t j=0;j<=order;++j) {
            ring.context.tick();
            result[j]+=term[j];
            checkCoefficient(result[j]);
        }
    }
    return result;
}

Rational constantInput(Ring& ring,const Json& raw) {
    const auto polynomial=ring.polynomial(raw);
    if(polynomial.empty())return 0;
    if(polynomial.size()!=1||degree(polynomial.begin()->first)!=0)
        throw Error(1,"Taylor initial states and initial time must be exact rational constants.");
    return polynomial.begin()->second;
}

Json compute(Ring& ring,const Json& request) {
    const auto flag=request.value("non_autonomous",0);
    const auto order=request.value("degree",std::size_t{8});
    const auto& input=request.at("initial");
    if(ring.context.approximate()||ring.context.complex()||(flag!=0&&flag!=1)||
       ring.ids.size()<=static_cast<std::size_t>(flag)||ring.ids.size()>4u+flag||order<1||order>16||
       !input.is_array()||input.size()!=ring.ids.size()-static_cast<std::size_t>(flag))
        throw Error(1,"Taylor coefficients require 1..4 real states, exact rational initial values and degree 1..16.");
    const auto& raw=request.at("entries");
    const auto states=input.size();
    if(!raw.is_array()||raw.size()!=states)
        throw Error(1,"Supply one polynomial derivative per state.");
    const auto checkPolynomial=[](const Polynomial& polynomial) {
        if(polynomial.size()>128||std::any_of(polynomial.begin(),polynomial.end(),
            [](const auto& term){return degree(term.first)>8;}))
            throw Error(7,"Taylor ODE fields and constraints are limited to degree 8 and 128 terms per component.");
    };
    const auto field=ring.polynomials(raw,4);
    for(const auto& function:field)checkPolynomial(function);
    std::vector<Polynomial> constraints;
    if(request.contains("constraints")) {
        const auto& supplied=request.at("constraints");
        if(!supplied.is_array()||supplied.empty()||supplied.size()>4)
            throw Error(1,"Supply one to four polynomial IVP constraints.");
        constraints=ring.polynomials(supplied,4);
        for(const auto& polynomial:constraints)checkPolynomial(polynomial);
    }
    std::vector<Series> coordinates(ring.ids.size(),Series(order+1));
    for(std::size_t i=0;i<states;++i)coordinates[i][0]=constantInput(ring,input.at(i));
    if(flag) {
        auto& time=coordinates.back();
        time[0]=constantInput(ring,request.value("t0",Json("0")));
        time[1]=1;
    } else if(request.contains("t0"))throw Error(1,"Specify an initial time only when including the time coordinate.");
    if(ring.context.approximate()||!ring.context.conditions().empty())
        throw Error(1,"The exact polynomial IVP cannot contain unresolved or excluded source values.");

    for(std::size_t k=0;k<order;++k) {
        for(std::size_t i=0;i<states;++i) {
            coordinates[i][k+1]=substitute(ring,field[i],coordinates,k).back()/Rational(k+1);
            checkCoefficient(coordinates[i][k+1]);
        }
    }
    for(std::size_t i=0;i<states;++i) {
        const auto rhs=substitute(ring,field[i],coordinates,order-1);
        for(std::size_t k=0;k<order;++k)
            if(rhs[k]!=Rational(k+1)*coordinates[i][k+1])
                throw Error(4,"The exact truncated ODE residual did not vanish.");
    }
    auto entries=Json::array();
    for(std::size_t i=0;i<states;++i)
        for(const auto& value:coordinates[i])entries.push_back(value.str());
    Json report={{"execution","completed"},{"coverage","complete_for_declared_scope"},{"evidence","exact_residual_checked"},
        {"verification","exact_residual_checked"},{"representation","rational_ode_taylor_coefficients"},
        {"outcome","verified_coefficients"},{"coefficient_order","ascending_in_time_offset"},
        {"degree",order},{"verified_orders",order},{"rows",states},{"columns",order+1},{"entries",std::move(entries)},
        {"conditions",Json::array()},{"text","Exact Taylor coefficients verified through the specified degree."}};
    auto residuals=Json::array();
    std::size_t firstFailure=order+1,failedConstraint=0;
    for(std::size_t i=0;i<constraints.size();++i) {
        const auto residual=substitute(ring,constraints[i],coordinates,order);
        for(std::size_t k=0;k<=order;++k) {
            residuals.push_back(residual[k].str());
            if(k<firstFailure&&residual[k]!=0){firstFailure=k;failedConstraint=i+1;}
        }
    }
    report["compatibility"]=constraints.empty()?"not_requested":
        (failedConstraint?"incompatible":"compatible_through_degree");
    report["first_failure_order"]=failedConstraint?static_cast<int>(firstFailure):-1;
    report["first_failed_constraint"]=failedConstraint;
    if(!constraints.empty())report["constraint_residuals"]={
        {"rows",constraints.size()},{"columns",order+1},{"entries",std::move(residuals)}};
    return report;
}
} // namespace ode_taylor
