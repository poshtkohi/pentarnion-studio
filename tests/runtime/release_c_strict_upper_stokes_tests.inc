namespace release_c_strict_upper_stokes_tests {
void run() {
    const auto evaluate=[](const Json& request) {
        ScalarContext context(false);
        return executeFlint(context,request,"irregular_polynomial_connection").value();
    };
    const auto inside=[](const Json& result,long index,long axis,long lower,long upper,long denominator) {
        const auto& interval=result.at("bounds").at(index).at(axis);
        return dyadic(interval.at(0))>Rational(lower)/denominator&&
            dyadic(interval.at(1))<Rational(upper)/denominator&&
            release_c_acb_tests::width(interval)<Rational(1)/(Integer(1)<<75);
    };
    // A(u)=e^(-u^2)N with N the four-state nilpotent Jordan shift.
    // The three successive couplings give C_14 = pi^(3/2)/6.
    Json model={{"entries",{"0","3","0","2","0","1","0","0"}},{"rows",4},{"columns",2},
                {"strict_upper",1},{"coupling",{"1","0","0","1","0","1"}},{"coupling_columns",1},
                {"rays",{"1","0","-1","0"}},{"bits",96}};
    const auto gaussian=evaluate(model);
    check(gaussian.at("outcome")=="enclosed"&&gaussian.at("strict_upper")==1&&
        gaussian.at("longest_coupling_chain")==3&&gaussian.at("transport_steps")>1&&
        inside(gaussian,3,0,928,929,1000)&&inside(gaussian,3,1,-1,1,1000),
        "Three successive triangular couplings did not yield the expected Gaussian Dyson coefficient.");
    const auto& diagonal=gaussian.at("bounds").at(5).at(0);
    check(dyadic(diagonal.at(0))==1&&dyadic(diagonal.at(1))==1,
        "The strict triangular connection must preserve the exact diagonal.");
    // The maximum order exposes all seven levels of the nilpotent recurrence.
    auto eighth=model;
    eighth["entries"]=Json::array();
    eighth["coupling"]=Json::array();
    eighth["rows"]=8;
    for(int i=0;i<8;++i) {
        eighth["entries"].push_back("0");
        eighth["entries"].push_back(std::to_string(7-i));
        for(int j=i+1;j<8;++j)eighth["coupling"].push_back(j==i+1?"1":"0");
    }
    const auto fullDepth=evaluate(eighth);
    check(fullDepth.at("outcome")=="enclosed"&&fullDepth.at("longest_coupling_chain")==7&&
        inside(fullDepth,7,0,10904,10905,1000000),
        "Order-eight transport did not certify the full seven-edge nilpotent chain.");
    model["max_steps"]=1;
    const auto exhausted=evaluate(model);
    check(exhausted.at("outcome")=="transport_limit"&&!exhausted.contains("entries"),
        "An unfinished finite contour must never return a certified connection.");

    // A_12=e^(-u^2/2), A_23=u*e^(-u^2/2). The two matrices along the
    // contour fail to commute. The inner primitive is -e^(-u^2/2),
    // hence C_13=-sqrt(pi) even though C_23 vanishes.
    model.erase("max_steps");
    model["entries"]={"0","1","0","1/2","0","0"};
    model["rows"]=3;
    model["coupling"]={"1","0","0","0","0","1"};
    model["coupling_columns"]=2;
    const auto noncommuting=evaluate(model);
    check(noncommuting.at("outcome")=="enclosed"&&noncommuting.at("longest_coupling_chain")==2&&
        inside(noncommuting,2,0,-1773,-1772,1000)&&inside(noncommuting,5,0,-1,1,1000),
        "The ordered connection lost a noncommuting coupling through an intermediate state.");
    model["rays"]={"-1","0","1","0"};
    const auto reverse=evaluate(model);
    check(reverse.at("outcome")=="enclosed"&&inside(reverse,2,0,1772,1773,1000),
        "Reversing the contour must invert the ordered connection.");
}
} // namespace release_c_strict_upper_stokes_tests
