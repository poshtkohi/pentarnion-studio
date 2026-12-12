void testExactPlanarFocusBifurcation() {
    ScalarContext context;
    const std::string factor="(mu+nu*(x*x+(y-x*x)^2)-(x*x+(y-x*x)^2)^2)";
    const auto f=factor+"*x-(y-x*x)";
    const auto g=factor+"*(y-x*x)+x+2*x*("+f+")";
    const json settings={{"state_count",2},{"mode","focus"},{"parameter_point",{"0","0"}}};
    const auto verify=[&](const json& field,const json& options) {
        return run(context,"certify_generalized_hopf",field,{"x","y","mu","nu"},options);
    };
    const auto result=verify({f,g},settings);
    check(result.at("hopf_certified")==1&&result.at("focus_identity").size()==4&&
          equal(context,result.at("entries")[1],"0")&&equal(context,result.at("entries")[2],"-2")&&
          equal(context,result.at("entries")[3],"2"),
          "The exact quintic focus or transverse parameter derivative failed on a nonradial conjugacy.");
    auto off=settings;
    off["parameter_point"]={"1","0"};
    check(verify({f,g},off).at("outcome")=="noncritical_candidate","A candidate with nonzero trace was accepted.");
    check(verify({"mu*x-y+x*(x*x+y*y)","x+mu*y+y*(x*x+y*y)"},settings).at("outcome")==
          "non_bautin_focus_values","A nonzero first focus value was accepted for generalized Hopf.");
}
