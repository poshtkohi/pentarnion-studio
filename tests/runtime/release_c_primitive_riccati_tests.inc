namespace release_c_primitive_riccati_tests {
void run() {
    const auto evaluate=[](const Json& input) {
        ScalarContext context(false);
        return executeFlint(context,input,"irregular_riccati_connection").value();
    };
    const auto inside=[](const Json& report,long axis,long lo,long hi,long denominator) {
        const auto& bounds=report.at("bounds").at(1).at(axis);
        return dyadic(bounds.at(0))>Rational(lo)/denominator&&
            dyadic(bounds.at(1))<Rational(hi)/denominator&&
            release_c_acb_tests::width(bounds)<Rational(1)/(Integer(1)<<75);
    };
    // T=[u,u-1;u+1,u] has det(T)=1.  Its first column is the only
    // invariant polynomial line for the Gaussian triangular system.
    Json request={{"entries",{"-1","-1","-1","2","1","0","3","-2","-2","-2","1","2","1","3","1","-2"}},
                  {"rows",4},{"columns",4},{"rays",{"1","0","-1","0"}},{"bits",96}};
    const auto ordinary=evaluate(request);
    check(ordinary.at("outcome")=="no_polynomial_invariant_graph",
        "The regression must require a rational chart rather than an ordinary polynomial graph.");
    request["rational_graph"]=1;
    const auto result=evaluate(request);
    check(result.at("outcome")=="enclosed"&&result.at("normalization_verified")==1&&result.at("vector_degree")==1&&
        result.at("gauge_basis").at("rows")==4&&result.at("gauge_basis").at("columns")==2&&
        result.at("gauge_basis").at("entries").at(0)=="0"&&result.at("gauge_basis").at("entries").at(1)=="1"&&
        result.at("gauge_basis").at("entries").at(4)=="1"&&result.at("gauge_basis").at("entries").at(5)=="1"&&
        inside(result,0,1772,1773,1000)&&inside(result,1,-1,1,1000),
        "Primitive polynomial gauge verification did not recover the normalized Gaussian connection.");
    request["rays"]={"-1","0","1","0"};
    const auto reversed=evaluate(request);
    check(reversed.at("outcome")=="enclosed"&&inside(reversed,0,-1773,-1772,1000),
        "A reversed certified connection of the primitive gauge must invert the Gaussian entry.");

    // The monic Hermite vector contains a nontrivial lower coefficient
    // and has both components polynomial and coprime.
    request["entries"]={"0","0","1","0","-6","0","0","2"};
    request["columns"]=2;
    request["rays"]={"0","1","0","-1"};
    const auto hermite=evaluate(request);
    check(hermite.at("outcome")=="enclosed"&&hermite.at("vector_degree")==3,
        "The triangular recurrence did not recover the higher-degree primitive Hermite vector.");
    request["entries"]={"0","0","1","0","-258","0","0","2"};
    const auto capped=evaluate(request);
    check(capped.at("outcome")=="vector_degree_limit"&&!capped.contains("bounds"),
        "A high-degree invariant vector must hit an explicit unverified limit.");
}
} // namespace release_c_primitive_riccati_tests
