namespace release_c_polynomial_stokes_tests {
void run() {
    const auto evaluate=[](const Json& request) {
        ScalarContext context(false);
        return executeFlint(context,request,"irregular_polynomial_connection").value();
    };
    const auto inside=[](const Json& result,long axis,long lower,long upper,long denominator) {
        const auto& interval=result.at("bounds").at(1).at(axis);
        return dyadic(interval.at(0))>Rational(lower)/denominator&&
            dyadic(interval.at(1))<Rational(upper)/denominator&&
            release_c_acb_tests::width(interval)<Rational(1)/(Integer(1)<<115);
    };
    const auto overlap=[](const Json& a,const Json& b,long axis) {
        const auto& x=a.at("bounds").at(1).at(axis);
        const auto& y=b.at("bounds").at(1).at(axis);
        return dyadic(x.at(0))<=dyadic(y.at(1))&&dyadic(y.at(0))<=dyadic(x.at(1));
    };
    const auto rejected=[&](const Json& request,std::string_view message) {
        try { (void)evaluate(request); }
        catch(const penta::symbolic::core::Error& error) {
            return error.status==1&&std::string_view(error.what()).find(message)!=std::string_view::npos;
        }
        return false;
    };
    // Integral_{-infinity}^{infinity} exp(-u^2-2u) du = exp(1)*sqrt(pi).
    Json request={{"entries",{"2","1","0","0"}},{"rows",2},{"columns",2},{"split",1},
                  {"coupling",{"1"}},{"coupling_columns",1},{"rays",{"1","0","-1","0"}},{"bits",128}};
    const auto gaussian=evaluate(request);
    check(gaussian.at("outcome")=="enclosed"&&gaussian.at("common_pullback_degree")==1&&
        gaussian.at("bounds").size()==4&&gaussian.at("tail_certificates").size()==1&&
        inside(gaussian,0,4817,4819,1000)&&inside(gaussian,1,-1,1,1000),
        "Non-monomial polynomial exponential sectors did not enclose the Gaussian connection.");
    const auto& diagonal=gaussian.at("bounds").at(0).at(0);
    check(dyadic(diagonal.at(0))==1&&dyadic(diagonal.at(1))==1,
        "Unipotent connection diagonal was not exact.");
    request["entries"]={"0","2","0","1","0","0","0","0"};
    request["columns"]=4;
    request["coupling"]={"2"};
    request["min_power"]=1;
    request["rays"]={"1","0","0","1"};
    request["bridge"]={"0","0"};
    const auto ramified=evaluate(request);
    check(ramified.at("outcome")=="enclosed"&&ramified.at("common_pullback_degree")==2&&
        ramified.at("tail_certificates").at(0).at("difference_degree")==4&&
        overlap(gaussian,ramified,0)&&overlap(gaussian,ramified,1),
        "The exact quadratic pullback failed to give the same certified sector integral.");

    request["entries"]={"2","1","0","0"};
    request["columns"]=2;
    request["coupling"]={"1"};
    request["min_power"]=-1;
    check(rejected(request,"strict leading exponential decay"),"A growing ray passed the exact decay test.");
    request["rays"]={"1","0","-1","0"};
    check(rejected(request,"Laurent pole"),"A Laurent bridge through the pole must be rejected.");
    request["bridge"]={"0","1"};
    const auto upper=evaluate(request);
    request["bridge"]={"0","-1"};
    const auto lower=evaluate(request);
    check(upper.at("outcome")=="enclosed"&&lower.at("outcome")=="enclosed"&&
        inside(upper,1,-3142,-3141,1000)&&inside(lower,1,3141,3142,1000)&&overlap(upper,lower,0),
        "The two bridge classes must carry opposite imaginary contributions given by the simple residue.");

    request.erase("bridge");
    request["min_power"]=0;
    request["entries"]={"0","0","0","0"};
    request["imaginary_modes"]={"1","0","0","0"};
    request["coupling"]={"0"};
    request["imaginary_coupling"]={"1"};
    request["rays"]={"0","-1","0","-2"};
    const auto sameRay=evaluate(request);
    check(sameRay.at("outcome")=="enclosed"&&inside(sameRay,0,-1,1,1000)&&
        inside(sameRay,1,-1,1,1000),
        "Identical oriented rays with different lengths must give the same normalization.");
}
} // namespace release_c_polynomial_stokes_tests
