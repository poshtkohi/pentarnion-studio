namespace release_c_riccati_connection_tests {
void run() {
    const auto evaluate=[](const Json& request) {
        ScalarContext context(false);
        return executeFlint(context,request,"irregular_riccati_connection").value();
    };
    const auto tightReal=[](const Json& report,long lo,long hi,long denominator) {
        const auto& bounds=report.at("bounds").at(1).at(0);
        return dyadic(bounds.at(0))>Rational(lo)/denominator&&dyadic(bounds.at(1))<Rational(hi)/denominator&&
            release_c_acb_tests::width(bounds)<Rational(1)/(Integer(1)<<55);
    };
    Json request={{"rows",4},{"columns",3},{"entries",{"0","1","0","1","0","0","1","0","1","0","1","0"}},
        {"rays",{"1","0","-1","0"}},{"bits",80}};
    const auto gaussian=evaluate(request);
    check(gaussian.at("outcome")=="enclosed"&&gaussian.at("normalization_verified")==1&&
          gaussian.at("graph_degree")==1&&gaussian.at("gauge_coordinates").at("entries")==Json{"0","1"}&&
          tightReal(gaussian,1772453,1772454,1000000),
          "A system with no common constant flag failed to recover its polynomial Gaussian gauge.");
    request["rays"]={"-1","0","1","0"};
    check(tightReal(evaluate(request),-1772454,-1772453,1000000),
          "Reversing the polynomial gauge connection did not reverse the jump.");
    request["rays"]={"0","1","0","-1"};
    check(evaluate(request).at("outcome")=="no_common_decay_in_graph_charts",
          "The derived gauge silently allowed two growing rays.");
    request["rays"]={"1","0","-1","0"};
    request["columns"]=7;
    request["entries"]={"-1","2","-2","0","-1","0","0","1","0","1","0","0","0","0",
                         "-1","4","-3","2","-3","0","-1","1","0","2","0","1","0","0"};
    const auto higher=evaluate(request);
    check(higher.at("outcome")=="enclosed"&&higher.at("graph_degree")==2&&
          higher.at("gauge_coordinates").at("entries")==Json{"1","0","1"}&&
          tightReal(higher,2658680,2658681,1000000),
          "A nonconstant quadratic off-diagonal failed the exact square-head recursion.");
    request["columns"]=2;
    request["entries"]={"0","0","1","0","0","1","0","0"};
    const auto airy=evaluate(request);
    check(airy.at("outcome")=="no_polynomial_invariant_graph"&&!airy.contains("bounds"),
          "The polynomial-graph absence certificate accepted an Airy system.");
    request["columns"]=1;
    request["entries"]={"0","0","1","0"};
    const auto linear=evaluate(request);
    check(linear.at("outcome")=="enclosed"&&linear.at("graph_degree")==1&&
          dyadic(linear.at("bounds").at(1).at(0).at(0))==0,
          "The exact linear Riccati case did not remove the triangular polynomial coupling.");
}
} // namespace release_c_riccati_connection_tests
