namespace release_c_acb_tests {

bool includes(const Json& interval,const Rational& value) {
    return dyadic(interval.at(0))<=value&&value<=dyadic(interval.at(1));
}

bool overlaps(const Json& a,const Json& b) {
    return dyadic(a.at(0))<=dyadic(b.at(1))&&dyadic(b.at(0))<=dyadic(a.at(1));
}

Rational width(const Json& interval) {
    return dyadic(interval.at(1))-dyadic(interval.at(0));
}

Json special(std::string_view function,Json entries,Json parameters=Json::array(),long order=0,
             long parameter=0,int regularized=0,long bits=192) {
    ScalarContext context(false);
    const Json request={{"function",function},{"entries",std::move(entries)},{"parameters",std::move(parameters)},
        {"rows",2},{"columns",2},{"bits",bits},{"order",order},{"parameter",parameter},{"regularized",regularized}};
    return executeFlint(context,request,"special_function_enclosure").value();
}

void specialFunctions() {
    const Json zero={"0","0","0","0"};
    const Json half={"1/2","1/2","0","0"};
    const Json one={"1","1","0","0"};
    const Json two={"2","2","0","0"};
    const Json gauss={"0","0","0","0","1","1","0","0","1","1","0","0"};
    const auto derivative=special("hypergeometric_2f1",half,gauss,1,1);
    checkEvidence(derivative,"Gauss upper-parameter derivative did not certify");
    const auto logarithm=evaluate("log",two);
    check(overlaps(derivative.at("bounds").at(0),logarithm.at("bounds").at(0))&&
          includes(derivative.at("bounds").at(1),0)&&
          width(derivative.at("bounds").at(0))<Rational(1)/(Integer(1)<<155),
          "Gauss partial derivative must enclose log(2) to high precision");
    const auto fourth=special("hypergeometric_2f1",half,gauss,4,1);
    const auto& logBound=logarithm.at("bounds").at(0);
    const auto logLower=dyadic(logBound.at(0));
    const auto logUpper=dyadic(logBound.at(1));
    const auto powerFour=[](const Rational& x)->Rational{return x*x*x*x;};
    checkEvidence(fourth,"fourth formal derivative did not certify");
    check(dyadic(fourth.at("bounds").at(0).at(0))<=powerFour(logUpper)&&
          dyadic(fourth.at("bounds").at(0).at(1))>=powerFour(logLower),
          "Gauss fourth derivative must match log(2)^4 with the factorial restored");

    const auto gaussZ=special("hypergeometric_2f1",{"-2","-2","0","0"},
        {"1","1","0","0","1","1","0","0","1","1","0","0"},2);
    checkEvidence(gaussZ,"Gauss argument derivative should continue off the convergence disk");
    check(encloses(gaussZ,0,Rational(2)/27),"D^2 (1-z)^(-1) at -2 must enclose 2/27");
    const auto crossing=special("hypergeometric_2f1",{"2","3","-1","1"},gauss);
    check(crossing.at("outcome")=="inconclusive"&&!crossing.contains("entries"),"a Gauss cut crossing certified");
    const auto beyond=special("hypergeometric_2f1",{"-1","-1","0","0"},gauss,1,1);
    check(beyond.at("outcome")=="inconclusive","a Gauss parameter jet outside the supported disc certified");

    const auto kummer=special("hypergeometric_1f1",half,
        {"1","1","0","0","1","1","0","0"},1);
    const auto exponential=evaluate("exp",half);
    checkEvidence(kummer,"Kummer argument derivative did not certify");
    check(overlaps(kummer.at("bounds").at(0),exponential.at("bounds").at(0)),
          "Kummer M(1,1,z) derivative must enclose exp(z)");
    const auto kummerParameter=special("hypergeometric_1f1",half,
        {"0","0","0","0","-1","-1","0","0"},1,1,1);
    checkEvidence(kummerParameter,"regularized Kummer upper derivative at a lower-parameter pole did not certify");
    const auto ordinary=special("hypergeometric_1f1",half,{"0","0","0","0","-1","-1","0","0"});
    check(ordinary.at("outcome")=="inconclusive","an ordinary lower-parameter pole was certified");
    const auto regularized=special("hypergeometric_1f1",zero,{"2","2","0","0","0","0","0","0"},0,0,1);
    checkEvidence(regularized,"regularized Kummer at a lower-parameter pole did not certify");
    check(encloses(regularized,0,0)&&encloses(regularized,1,0),"regularized Kummer M(a,0,0) must be zero");

    const auto airy=special("airy_ai",zero,Json::array(),2);
    checkEvidence(airy,"Airy argument jet did not certify");
    check(encloses(airy,0,0)&&encloses(airy,1,0),"Airy equation requires Ai''(0)=0");
    const auto zeta=special("zeta",{"-2","-2","0","0"});
    checkEvidence(zeta,"Riemann zeta trivial zero did not certify");
    check(encloses(zeta,0,0),"zeta(-2) must enclose zero");
    const auto hurwitz=special("hurwitz_zeta",zero,two,1,1);
    checkEvidence(hurwitz,"Hurwitz parameter derivative did not remove the shifted zeta pole");
    check(encloses(hurwitz,0,-1)&&encloses(hurwitz,1,0),"Hurwitz zeta(0,a)=1/2-a");
    const auto zetaPole=special("zeta",one);
    check(zetaPole.at("outcome")=="inconclusive","Riemann zeta pole received a finite certificate");

    const auto j=special("bessel_j",zero,zero,2);
    const auto i=special("bessel_i",zero,zero,2);
    checkEvidence(j,"Bessel J argument derivative failed at the integer-order origin");
    checkEvidence(i,"modified Bessel I argument derivative failed at the integer-order origin");
    check(encloses(j,0,-Rational(1)/2)&&encloses(i,0,Rational(1)/2),
          "Bessel argument derivatives do not match their series at zero");
    const auto nu=special("bessel_j",one,zero,1,1);
    const auto y=special("bessel_y",one,zero);
    checkEvidence(nu,"Bessel J order derivative failed at order zero");
    checkEvidence(y,"Bessel Y order-zero value failed");
    const auto pi=evaluate("log",{"-1","-1","0","0"}).at("bounds").at(1);
    const auto& yBounds=y.at("bounds").at(0);
    const auto& jBounds=nu.at("bounds").at(0);
    check(dyadic(yBounds.at(0))>0&&
          dyadic(jBounds.at(0))<=dyadic(pi.at(1))*dyadic(yBounds.at(1))/2&&
          dyadic(jBounds.at(1))>=dyadic(pi.at(0))*dyadic(yBounds.at(0))/2,
          "dJ_nu(1)/dnu at nu=0 must enclose pi*Y_0(1)/2");
    const auto u=special("tricomi_u",one,{"1","1","0","0","2","2","0","0"},2);
    checkEvidence(u,"Tricomi U did not certify an argument jet at integral b");
    check(encloses(u,0,2)&&encloses(u,1,0),"U(1,2,z)=1/z requires U''(1)=2");
}

void mixedSpecialFunctions() {
    const Json zero={"0","0","0","0"};
    const Json one={"1","1","0","0"};
    const auto mixed=[](std::string_view name,const Json& point,const Json& parameters,const Json& orders) {
        ScalarContext context(false);
        return executeFlint(context,{{"function",name},{"entries",point},{"parameters",parameters},
            {"rows",2},{"columns",2},{"bits",192},{"derivatives",orders}},"special_function_enclosure").value();
    };
    const auto kummer=mixed("hypergeometric_1f1",zero,{"1","1","0","0","2","2","0","0"},{"1","1","1"});
    checkEvidence(kummer,"Kummer mixed argument and parameter derivatives did not certify");
    check(kummer.at("derivative_parameter")==-1&&kummer.at("derivative_order")==3&&
          encloses(kummer,0,-Rational(1)/4)&&encloses(kummer,1,0),
          "Kummer mixed derivative at z=0 should enclose -1/4.");
    const auto gauss=mixed("hypergeometric_2f1",zero,{"1","1","0","0","1","1","0","0","2","2","0","0"},
                             {"1","1","1","0"});
    checkEvidence(gauss,"Gauss mixed derivative failed");
    check(encloses(gauss,0,Rational(1)/2),"Gauss mixed derivative did not enclose 1/2.");

    const auto hurwitz=mixed("hurwitz_zeta",zero,one,{"1","1"});
    checkEvidence(hurwitz,"Mixed Hurwitz derivative at a removable shifted pole failed");
    const auto& h=hurwitz.at("bounds").at(0);
    check(dyadic(h.at(0))>-Rational(578)/1000&&dyadic(h.at(1))<-Rational(577)/1000,
          "Mixed Hurwitz derivative at zero should be minus Euler's constant.");

    const auto besselk=mixed("bessel_k",one,zero,{"1","1"});
    checkEvidence(besselk,"Mixed Bessel K derivative could not remove the integer-order pole");
    check(encloses(besselk,0,0)&&encloses(besselk,1,0),"K is even in its order.");
    const auto bessely=special("bessel_y",one,zero,1,1);
    const auto besselj=special("bessel_j",one,zero);
    const auto pi=evaluate("log",{"-1","-1","0","0"}).at("bounds").at(1);
    const auto& j=besselj.at("bounds").at(0);
    const auto& y=bessely.at("bounds").at(0);
    checkEvidence(bessely,"Bessel Y integer-order derivative did not certify");
    check(dyadic(y.at(0))<=-dyadic(pi.at(0))*dyadic(j.at(0))/2&&
          dyadic(y.at(1))>=-dyadic(pi.at(1))*dyadic(j.at(1))/2,"Bessel Y order-zero derivative should be -pi*J0(1)/2.");

    const auto dilog=special("dilog",zero,Json::array(),3);
    checkEvidence(dilog,"Dilog derivative failed at the origin");
    check(encloses(dilog,0,Rational(2)/3),"Dilog derivative at zero should be 2/3.");
    const auto asymptotic=special("erfcx_asymptotic",{"16","16","0","0"});
    const auto direct=evaluate("erfc",{"16","16","0","0"});
    const auto exponential=evaluate("exp",{"256","256","0","0"});
    checkEvidence(asymptotic,"Scaled erfc remainder enclosure failed");
    const auto& x=asymptotic.at("bounds").at(0);
    const auto& ab=direct.at("bounds").at(0);
    const auto& bb=exponential.at("bounds").at(0);
    check(dyadic(ab.at(0))>0&&dyadic(x.at(0))<=dyadic(ab.at(1))*dyadic(bb.at(1))&&
          dyadic(x.at(1))>=dyadic(ab.at(0))*dyadic(bb.at(0))&&width(x)<Rational(1)/(Integer(1)<<60),
          "Signed asymptotic interval must overlap a direct independent scaled erfc enclosure.");
    const auto rejected=special("erfcx_asymptotic",{"-1","1","0","0"});
    check(rejected.at("outcome")=="inconclusive","Scaled erfc accepted an interval crossing zero.");
}

Json transportAlong(Json vertices,Json poles,Json real,long order,long bits=128,long steps=1024,
                    Json imaginary=Json::array()) {
    const auto count=vertices.size()/2;
    ScalarContext context(false);
    const Json request={{"entries",std::move(vertices)},{"poles",std::move(poles)},
        {"residues",std::move(real)},{"imaginary_residues",std::move(imaginary)},
        {"vertex_count",count},{"matrix_order",order},{"max_steps",steps},{"bits",bits}};
    return executeFlint(context,request,"fuchsian_matrix_transport").value();
}

void transport() {
    const Json poles={"0","0","1","0"};
    const Json residues={"0","1","0","0","0","0","0","0","0",
                         "0","0","0","0","0","1","0","0","0"};
    const auto open=transportAlong({"2","0","3","0"},poles,residues,3);
    check(open.at("path_kind")=="connection"&&open.at("evidence")=="interval_certified"&&
          open.at("rows")==9&&open.at("columns")==4,"open noncommuting connection transport failed");
    const auto logThreeHalves=evaluate("log",{"3/2","3/2","0","0"});
    const auto logTwo=evaluate("log",{"2","2","0","0"});
    const auto& entries=open.at("bounds");
    check(overlaps(entries.at(1).at(0),logThreeHalves.at("bounds").at(0))&&
          overlaps(entries.at(5).at(0),logTwo.at("bounds").at(0))&&
          width(entries.at(2).at(0))<Rational(1)/(Integer(1)<<110),
          "ordered upper-triangular transport disagrees with the exact first integrals");
    for(const auto diagonal:{0,4,8})
        check(includes(entries.at(diagonal).at(0),1)&&includes(entries.at(diagonal).at(1),0),
              "the nilpotent system must preserve the diagonal");

    const Json leftFirst={"1/2","1/2","-1/2","1/2","-1/2","-1/2","1/2","-1/2","1/2","1/2",
        "1/2","-1/2","3/2","-1/2","3/2","1/2","1/2","1/2"};
    const Json rightFirst={"1/2","1/2","1/2","-1/2","3/2","-1/2","3/2","1/2","1/2","1/2",
        "-1/2","1/2","-1/2","-1/2","1/2","-1/2","1/2","1/2"};
    const auto first=transportAlong(leftFirst,poles,residues,3,80);
    const auto second=transportAlong(rightFirst,poles,residues,3,80);
    check(first.at("path_kind")=="monodromy"&&first.at("outcome")=="enclosed"&&second.at("outcome")=="enclosed",
          "noncommuting monodromy around two poles failed");
    const auto& a=first.at("bounds").at(2).at(0);
    const auto& b=second.at("bounds").at(2).at(0);
    const auto diffLower=dyadic(b.at(0))-dyadic(a.at(1));
    const auto diffUpper=dyadic(b.at(1))-dyadic(a.at(0));
    check(diffLower>-40&&diffUpper<-39&&width(a)<Rational(1)/(Integer(1)<<68)&&
          width(b)<Rational(1)/(Integer(1)<<68),"path order must change the E13 entry by -4 pi squared");

    const auto crossing=transportAlong({"-1","-1","2","2"},poles,residues,3);
    check(crossing.at("outcome")=="path_meets_pole"&&crossing.at("bad_edge")==1&&
          crossing.at("bad_pole")==1&&!crossing.contains("entries"),"a diagonal segment through a pole certified");
    const auto capped=transportAlong({"2","0","3","0"},poles,residues,3,32,1);
    check(capped.at("outcome")=="step_limit"&&!capped.contains("entries"),"an incomplete path returned a certificate");

    const auto complex=transportAlong({"1","0","2","0"},{"0","0"},{"0"},1,128,128,{"1"});
    check(complex.at("outcome")=="enclosed","complex residue transport failed");
    const auto& logBounds=logTwo.at("entries");
    const auto expIlog=evaluate("exp",{"0","0",logBounds.at(0),logBounds.at(1)});
    check(overlaps(complex.at("bounds").at(0).at(0),expIlog.at("bounds").at(0))&&
          overlaps(complex.at("bounds").at(0).at(1),expIlog.at("bounds").at(1)),
          "complex residue transport for iz^(-1) must enclose exp(i*log(2))");
}

} // namespace release_c_acb_tests
