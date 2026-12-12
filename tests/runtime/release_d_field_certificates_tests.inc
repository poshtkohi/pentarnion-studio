void testStageDFieldCertificates() {
    ScalarContext context(false);
#ifdef PENTA_HAVE_FLINT
    const auto graph=run(context,"discover_polynomial_connections",
        {"x*(1-x)","2*x*x*(1-x)-3*(y-x*x)"},{"x","y"});
    check(graph.at("outcome")=="verified"&&graph.at("connection_type")=="heteroclinic"&&
          graph.at("connection_count")==1&&equal(context,graph.at("entries")[3],"1")&&
          equal(context,graph.at("connections")[0].at("graph")[1],"x^2"),
          "The exact graph search failed to discover a curved heteroclinic orbit.");
    const auto loop=run(context,"discover_polynomial_connections",{"y","x-3*x*x/2"},{"x","y"},{{"kind","homoclinic"}});
    check(loop.at("outcome")=="verified"&&loop.at("connection_type")=="homoclinic"&&
          loop.at("connection_count")==1&&equal(context,loop.at("connections")[0].at("turning_point"),"1"),
          "The natural Hamiltonian search did not discover its double-to-simple-root separatrix.");
    const auto duffing=run(context,"discover_polynomial_connections",{"y","x-x*x*x"},{"x","y"},{{"kind","homoclinic"}});
    check(duffing.at("connection_count")==2&&duffing.at("connections").at(0).contains("turning_point_isolation")&&
          !duffing.at("connections").at(0).contains("turning_point"),
          "The complete Sturm ordering did not discover both algebraic Duffing turns.");
    const auto interior=run(context,"discover_polynomial_connections",
        {"x*(1-x)*(1-2*x*x)","-y"},{"x","y"},{{"kind","heteroclinic"}});
    check(interior.at("outcome")=="no_certificate_found",
          "A nonrational equilibrium between the two rational endpoints did not block the graph connection.");
#endif
    const json stateField={"(2*mu+nu-1+(mu-2*nu+2)*(x*x+y*y)-(x*x+y*y)^2)*x-2*y+z",
                           "(2*mu+nu-1+(mu-2*nu+2)*(x*x+y*y)-(x*x+y*y)^2)*y+2*x",
                           "-2*z+z*z"};
    const json axes={"x","y","z","mu","nu"};
    const auto fold=run(context,"certify_generalized_hopf",stateField,axes,{{"state_count",3},{"switch_radius2","1/4"}});
    check(fold.at("hopf_certified")==1&&fold.at("stable_branch")=="outer"&&fold.at("transverse_dimension")==1&&
          equal(context,fold.at("entries")[1],"2/5")&&equal(context,fold.at("entries")[4],"-4/5")&&
          equal(context,fold.at("cycle_radii_squared").at("entries")[0],"1/8")&&
          equal(context,fold.at("cycle_radii_squared").at("entries")[1],"3/8"),
          "The exact translated codimension-two unfolding or its radial branch switch was wrong.");
    auto unstable=stateField;
    unstable[2]="z";
    check(run(context,"certify_generalized_hopf",unstable,axes,{{"state_count",3}}).at("outcome")=="transverse_not_hurwitz",
          "An unstable transverse block was classified as stable.");
    auto nonradial=stateField;
    nonradial[0]=stringAt(nonradial[0])+"+x*y";
    check(run(context,"certify_generalized_hopf",nonradial,axes,{{"state_count",3}}).at("outcome")=="outside_radial_normal_form",
          "The certificate silently dropped a nonradial in-plane term.");

    json escapeBox={{"box",{"0","1/2","0","1"}}};
    const auto escaped=run(context,"certify_directional_escape",{"x*x+x*y","x*x"},{"x","y"},escapeBox);
    check(escaped.at("outcome")=="finite_escape_time_enclosed"&&escaped.at("invariant_box_verified")==1&&
          equal(context,escaped.at("entries")[0],"1/4")&&equal(context,escaped.at("entries")[1],"1/2"),
          "The forward-invariant directional box did not enclose the non-ray finite escape time.");
    escapeBox["target_radius"]="1/4";
    const auto travel=run(context,"certify_directional_escape",{"x*x+x*y","x*x"},{"x","y"},escapeBox);
    check(travel.at("outcome")=="travel_time_enclosed"&&equal(context,travel.at("entries")[0],"1/8")&&
          equal(context,travel.at("entries")[1],"1/4"),"Finite-radius clock reconstruction was wrong.");
    const auto weighted=run(context,"certify_directional_escape",{"x*x","x*y+x*x*x"},{"x","y"},
        {{"box",{"0","1/2","0","2"}},{"weights",{"1","2"}}});
    check(weighted.at("outcome")=="finite_escape_time_enclosed"&&weighted.at("clock_power")==1&&
          equal(context,weighted.at("entries")[0],"1/2")&&equal(context,weighted.at("entries")[1],"1/2"),
          "The quasi-homogeneous chart did not certify exact weighted escape time.");
    const auto badBox=run(context,"certify_directional_escape",{"x*x+x*y","x*x"},{"x","y"},
        {{"box",{"0","1/2","0","1/8"}}});
    check(badBox.at("outcome")=="face_invariance_unresolved","The outward face of a chart box was accepted.");
    const auto left=run(context,"certify_directional_escape",{"x^3"},{"x"},
        {{"box",{"0","1/2"}},{"direction",-1}});
    check(left.at("clock_power")==2&&equal(context,left.at("entries")[0],"1/8")&&
          equal(context,left.at("entries")[1],"1/8"),"The negative directional chart returned a wrong exact scalar escape time.");
    const auto infinite=run(context,"certify_directional_escape",{"2*x"},{"x"},{{"box",{"0","1"}}});
    check(infinite.at("outcome")=="infinite_physical_time","A linear outward flow acquired a spurious finite escape time.");
}
