void mpBoundaryArcTests() {
    using penta::symbolic::core::ScalarContext;
    using Json=nlohmann::json;
    ScalarContext context;
    Json request={{"entries",{"0","x"}},{"states",{"x","q"}},{"time","t"},
        {"initial",{"7/5","0"}},{"knots",{"0","1/2","1"}},
        {"boundary",{"lq","mx*mq-1"}},{"node_symbols",{"lx","lq","mx","mq","rx","rq"}},
        {"digits",85},{"atol","1e-55"},{"tolerance","1e-44"}};
    const auto interior=context.integrateMpBoundary(request);
    check(interior.at("verified")==1&&
          highPrecisionDifference(context,interior.at("node_states")[0],"sqrt(2)")<1e-40&&
          highPrecisionDifference(context,interior.at("node_states")[3],"sqrt(2)/2")<1e-40,
          "The nonlinear condition on a genuine interior integral state was not enforced.");
    request["entries"]={"0","0"};
    request["states"]={"x","p"};
    request["initial"]={"1/8","1/64"};
    request["knots"]={"0","1"};
    request["node_symbols"]={"lx","lp","rx","rp"};
    request["boundary"]={"lx^2-lp"};
    request["arclength_coordinate"]=2;
    request["arclength_steps"]=3;
    request["arclength_step"]="1/5";
    request["arclength_previous"]={"1/4","1/16","1/4","1/16"};
    request["arclength_current"]={"1/8","1/64","1/8","1/64"};
    const auto fold=context.integrateMpBoundary(request);
    const auto data=fold.at("arclength_initial");
    check(fold.at("verified")==1&&fold.at("arclength_completed")==3&&data.size()==10&&
          fold.at("arclength_parameters").size()==5,
          "The pseudo-arclength driver did not complete its verified numerical corrections.");
    const auto xf=context.parse(data.at(8).get<std::string>());
    const auto pf=context.parse(data.at(9).get<std::string>());
    const auto error=context.sub(context.pow(xf,2),pf);
    check(context.numeric(xf).real() < -0.2&&
          std::abs(context.numeric(context.evaluatePoint({error},90).at(0)).real())<1e-43,
          "The parameter-state path failed to cross the fold onto the other branch.");
    auto limited=request;
    limited["max_steps"]=12;
    const auto prefix=context.integrateMpBoundary(limited);
    check(prefix.at("outcome")=="arclength_work_limit"&&prefix.at("verified")==0&&
          prefix.at("arclength_parameters").size()==2,
          "An exhausted correction must retain both verified arclength seeds.");
    request["arclength_current"]=request.at("arclength_previous");
    const auto repeated=context.integrateMpBoundary(request);
    check(repeated.at("outcome")=="arclength_zero_secant"&&repeated.at("arclength_completed")==0,
          "A repeated seed must never be interpreted as an oriented arclength tangent.");
    request["entries"]={"0","1"};
    expectInvalid([&]{(void)context.integrateMpBoundary(request);},1);
}
