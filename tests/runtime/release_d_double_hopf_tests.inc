void testExactDoubleHopf() {
    ScalarContext context;
    const json field={"(mu-2*(x*x+y*y)-(u*u+2*v*v))*x-y","(mu-2*(x*x+y*y)-(u*u+2*v*v))*y+x",
        "(nu-(x*x+y*y)-3*(u*u+2*v*v))*u-2*v","(nu-(x*x+y*y)-3*(u*u+2*v*v))*v+u"};
    const json coordinates={"x","y","u","v","mu","nu"};
    const json options={{"state_count",4},{"radii_squared",{"1/4","1/2"}}};
    const auto report=run(context,"certify_double_hopf",field,coordinates,options);
    check(report.at("hopf_certified")==1&&report.at("torus_stability")=="attracting"&&
          equal(context,report.at("entries")[1],"1")&&equal(context,report.at("entries")[3],"7/4")&&
          equal(context,report.at("torus_radial_jacobian").at("entries")[3],"-3"),
          "An exact nonresonant double-Hopf family failed the mixed-mode torus certificate.");
    auto resonant=field;
    resonant[2]="(nu-(x*x+y*y)-3*(u*u+v*v))*u-v";
    check(run(context,"certify_double_hopf",resonant,coordinates,options).at("outcome")=="frequency_ratio_rational",
          "The independent-frequency certificate accepted a rational frequency ratio.");
}
