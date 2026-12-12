void mpBoundaryTests() {
    using penta::symbolic::core::ScalarContext;
    using Json=nlohmann::json;
    ScalarContext context;
    Json request={{"entries",{"0","x"}},{"states",{"x","q"}},{"time","t"},
                  {"initial",{"7/5","0"}},{"knots",{"0","1/2","1"}},
                  {"boundary",{"lq","lx*rq-target"}},{"left_state",{"lx","lq"}},{"right_state",{"rx","rq"}},
                  {"digits",85},{"atol","1e-55"},{"tolerance","1e-44"},
                  {"continuation_parameter","target"},{"continuation_values",{"2","3"}}};
    const auto continuation=context.integrateMpBoundary(request);
    check(continuation.at("verified")==1&&continuation.at("outcome")=="converged"&&
          continuation.at("continuation_completed")==2,
          "Nonlinear integral multiprecision boundary continuation did not converge.");
    check(highPrecisionDifference(context,continuation.at("continuation_initial")[0],"sqrt(2)")<1e-40&&
          highPrecisionDifference(context,continuation.at("continuation_initial")[2],"sqrt(3)")<1e-40&&
          highPrecisionDifference(context,continuation.at("boundary_residual"),"0")<1e-43,
          "The MPFR nonlinear boundary solve silently lost working-precision digits.");
    request.erase("continuation_parameter");
    request.erase("continuation_values");
    request["entries"]={"1"};
    request["states"]={"x"};
    request["initial"]={"1"};
    request["knots"]={"10^30","10^30+1e-10"};
    request["boundary"]={"rx-1"};
    request["left_state"]={"lx"};
    request["right_state"]={"rx"};
    const auto tiny=context.integrateMpBoundary(request);
    check(tiny.at("verified")==1&&
          highPrecisionDifference(context,tiny.at("node_states")[0],"1-1e-10")<1e-43&&
          highPrecisionDifference(context,tiny.at("times").back(),"10^30+1e-10")<1e-51,
          "MPFR BVP clock spacing or corrected node seed passed through binary64.");
    request["left_state"]={"rx"};
    expectInvalid([&]{(void)context.integrateMpBoundary(request);},1);
}
