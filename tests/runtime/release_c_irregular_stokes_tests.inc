namespace release_c_irregular_stokes_tests {
void run() {
    const auto evaluate=[](const Json& request) {
        ScalarContext context(false);
        return executeFlint(context,request,"irregular_stokes_connection").value();
    };
    Json request={{"entries",{"1","0","0","1","0","0"}},{"coupling",{"2","-1","0","1"}},
        {"coupling_columns",2},{"split",2},{"direction",{"1","0"}},{"bits",128}};
    const auto positive=evaluate(request);
    check(positive.at("active_entries")==1&&positive.at("jump_real").at("entries").at(2)=="1",
          "Exact Stokes residues on the selected real ray were wrong.");
    const auto& bounds=positive.at("bounds").at(2).at(1);
    check(dyadic(bounds.at(0))>Rational(6283)/1000&&dyadic(bounds.at(1))<Rational(6284)/1000&&
          release_c_acb_tests::width(bounds)<Rational(1)/(Integer(1)<<115),
          "The Stokes phase was outside its independent rational bracket or too wide.");
    request["direction"]={"1","1"};
    request["pole_rank"]=2;
    const auto imaginary=evaluate(request);
    check(imaginary.at("active_entries")==1&&imaginary.at("jump_imaginary").at("entries").at(5)=="1",
          "The pullback Stokes direction selected the wrong exponential difference.");
    request["orientation"]=-1;
    ScalarContext context(false);
    const auto minusOne=context.source(context.rational("-1"));
    check(evaluate(request).at("jump_imaginary").at("entries").at(5)==minusOne,
          "Inverse Stokes orientation did not negate the square-zero block.");
    request["orientation"]=1;
    request["direction"]={"1","0"};
    request["pole_rank"]=1;
    request["coupling"]={"-1","1","0","0"};
    const auto removed=evaluate(request);
    check(removed.at("active_entries")==0&&removed.at("borel_poles").front().at("removable")==true,
          "A removable Borel pole incorrectly generated a jump.");
    request["entries"]={"0","0","0","1","0","0"};
    bool rejected=false;
    try { (void)evaluate(request); }
    catch(const penta::symbolic::core::Error& error) { rejected=error.status==1; }
    check(rejected,"An unhandled equal-mode nonzero coupling was accepted.");
    request["coupling"]={"0","1","0","0"};
    const auto analytic=evaluate(request);
    check(analytic.at("active_entries")==0&&analytic.at("borel_poles").front().at("removable")==true,
          "An analytic equal-mode coupling generated an irregular jump.");
}
} // namespace release_c_irregular_stokes_tests
