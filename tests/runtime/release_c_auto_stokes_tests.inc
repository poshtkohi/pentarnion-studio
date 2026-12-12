namespace release_c_auto_stokes_tests {
void run() {
    const auto evaluate=[](const Json& request) {
        ScalarContext context(false);
        return executeFlint(context,request,"irregular_auto_connection").value();
    };
    const auto inside=[](const Json& result,long index,long axis,long lower,long upper,long denom) {
        const auto& interval=result.at("bounds").at(index).at(axis);
        return dyadic(interval.at(0))>Rational(lower)/denom&&dyadic(interval.at(1))<Rational(upper)/denom&&
            release_c_acb_tests::width(interval)<Rational(1)/(Integer(1)<<70);
    };
    // Reversed coordinates conceal an upper Gaussian shift with two-edge connection pi/2.
    Json request={{"entries",{"0","0","0","1","0","0","0","1","0",
                             "0","0","0","0","2","0","0","0","4"}},
                  {"matrix_order",3},{"block_count",2},{"rays",{"1","0","-1","0"}},{"bits",96}};
    const auto reverse=evaluate(request);
    check(reverse.at("normal_form_outcome")=="verified_constant_flag"&&reverse.at("outcome")=="enclosed"&&
        reverse.at("gauge_real").at("entries")==Json({"0","0","1","0","1","0","1","0","0"})&&
        inside(reverse,2,0,1570,1571,1000),
        "Exact invariant flags did not recover the reversed Gaussian system or its second coupling integral.");
    // S = [1,0;i,1], S^-1 A0 S = E12. The canonical eigenline (-i,1)
    // rescales the discovered entry to i, and A1 also has nonreal eigenvalues.
    request["entries"]={"0","1","1","0","2","0","0","0"};
    request["imaginary_blocks"]={"-1","0","0","1","2","0","2","2"};
    request["matrix_order"]=2;
    const auto gaussian=evaluate(request);
    check(gaussian.at("outcome")=="enclosed"&&gaussian.at("normal_form_outcome")=="verified_constant_flag"&&
        gaussian.at("normal_form_imaginary").at("entries").at(1)=="1"&&
        inside(gaussian,1,1,1772,1773,1000)&&inside(gaussian,1,0,-1,1,1000),
        "Gaussian-rational spectra and basis reconstruction lost a genuinely complex sector coefficient.");
    auto noRays=request;
    noRays.erase("rays");
    const auto normalization=evaluate(noRays);
    check(normalization.at("outcome")=="normal_form_only"&&normalization.contains("gauge_real")&&
        !normalization.contains("bounds"),
        "A standalone exact normalization must work without selecting sector rays.");
    request["min_power"]=-2;
    const auto nonPolynomial=evaluate(request);
    check(nonPolynomial.at("outcome")=="normal_form_only"&&nonPolynomial.contains("gauge_real")&&
        !nonPolynomial.contains("bounds"),
        "A verified basis must survive when the diagonal Laurent primitive is outside the sector class.");
    request.erase("imaginary_blocks");
    request.erase("min_power");
    request["entries"]={"0","1","0","0","0","0","1","0"};
    const auto incompatible=evaluate(request);
    check(incompatible.at("outcome")=="constant_flag_unavailable"&&
        incompatible.at("normal_form_outcome")=="no_common_flag_over_Qi"&&!incompatible.contains("bounds"),
        "Individually split matrices without a common eigenline must not acquire a spurious flag.");
    request["entries"]={"0","2","1","0"};
    request["block_count"]=1;
    const auto nonsplit=evaluate(request);
    check(nonsplit.at("outcome")=="constant_flag_unavailable",
        "A real quadratic outside Q(i) must not acquire a Gaussian-rational flag.");
}
} // namespace release_c_auto_stokes_tests
