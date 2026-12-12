namespace release_c_singular_connection_tests {

Json triangular() {
    return {{"entries",{"1/16","0","15/16","0"}},{"vertex_count",2},
            {"poles",{"0","0","1","0"}},{"matrix_order",2},{"bits",128},
            {"residues",{"1/2","0","0","0","1/2","-1/2","0","0"}},
            {"left_basis",{"1","0","0","1"}},{"right_basis",{"1","1","0","1"}},
            {"left_exponents",{"1/2","0"}},{"right_exponents",{"1/2","0"}}};
}

Json connect(const Json& request) {
    ScalarContext context(false);
    return executeFlint(context,request,"fuchsian_singular_connection").value();
}

void checkConnection(const Json& report,const char* message) {
    check(report.at("outcome")=="enclosed"&&report.at("evidence")=="interval_certified",message);
}

void checkEntry(const Json& bounds,std::size_t index,const Rational& re,const Rational& im) {
    const auto& entry=bounds.at(index);
    check(release_c_acb_tests::includes(entry.at(0),re)&&release_c_acb_tests::includes(entry.at(1),im),
          "connection entry did not enclose its independently known value");
}

void mustReject(const Json& request,std::string_view reason) {
    try {
        (void)connect(request);
    } catch(const penta::symbolic::core::Error& error) {
        check(std::string_view(error.what()).find(reason)!=std::string_view::npos,
              "connection rejected the input for an unexpected reason");
        return;
    }
    check(false,"connection accepted invalid endpoint data");
}

void jordanConnections() {
    auto request=triangular();
    request["residues"]={"0","1","0","0","0","0","0","1"};
    request["left_exponents"]={"0","0"};
    request["right_exponents"]={"0","1"};
    request["right_basis"]=request["left_basis"];
    request["left_jordan"]={"0","1","0","0"};
    const auto jordan=connect(request);
    checkConnection(jordan,"a noncommuting Jordan endpoint was not certified");
    check(jordan.at("left_jordan_index")==2&&jordan.at("right_jordan_index")==1&&
          jordan.at("left_logarithmic_normal_form")==1,"Jordan chain certificate metadata is absent");
    checkEntry(jordan.at("bounds"),0,1,0);
    checkEntry(jordan.at("bounds"),1,-1,0);
    checkEntry(jordan.at("bounds"),2,0,0);
    checkEntry(jordan.at("bounds"),3,-1,0);
    auto invalid=request;
    invalid["left_jordan"]={"0","2","0","0"};
    mustReject(invalid,"generalized residue identity");
    invalid["left_jordan"]={"0","0","1","0"};
    mustReject(invalid,"strictly upper triangular");
    invalid=request;
    invalid["left_exponents"]={"0","1"};
    mustReject(invalid,"equal exponent group");

    const auto phase=evaluate("log",{"-1","-1","0","0"});
    const auto piLower=dyadic(phase.at("bounds").at(1).at(0));
    const auto piUpper=dyadic(phase.at("bounds").at(1).at(1));
    const auto overlaps=[&](const Json& bounds,std::size_t entry,std::size_t axis,
                            const Rational& lower,const Rational& upper) {
        return dyadic(bounds.at(entry).at(axis).at(0))<=upper&&dyadic(bounds.at(entry).at(axis).at(1))>=lower;
    };

    auto mixed=request;
    mixed["matrix_order"]=3;
    mixed["residues"]={"0","1","0","0","0","0","0","0","1","0","0","0","0","0","0","0","1","0"};
    mixed["left_basis"]={"1","0","0","0","1","0","0","0","1"};
    mixed["right_basis"]={"1","0","0","0","0","1","0","1","0"};
    mixed["left_exponents"]={"0","0","1"};
    mixed["right_exponents"]={"0","0","0"};
    mixed["left_jordan"]={"0","1","0","0","0","0","0","0","0"};
    mixed["right_jordan"]={"0","0","0","0","0","1","0","0","0"};
    const auto coupled=connect(mixed);
    checkConnection(coupled,"positive resonances coupled to a Jordan residue were not certified");
    checkEntry(coupled.at("bounds"),0,1,0);
    checkEntry(coupled.at("bounds"),5,1,0);
    checkEntry(coupled.at("bounds"),7,1,0);
    check(overlaps(coupled.at("bounds"),4,1,-piUpper,-piLower),
          "the resonant Jordan connection did not enclose its independent imaginary coefficient");

    auto chain=mixed;
    chain["residues"]={"0","1","0","0","0","1","0","0","0","0","1","0","0","0","1","0","0","0"};
    chain["right_basis"]=chain["left_basis"];
    chain["left_exponents"]=chain["right_exponents"];
    chain["left_jordan"]={"0","1","0","0","0","1","0","0","0"};
    chain["right_jordan"]=chain["left_jordan"];
    const auto squared=connect(chain);
    checkConnection(squared,"a length-three Jordan chain did not certify");
    check(squared.at("left_jordan_index")==3&&squared.at("right_jordan_index")==3,
          "the pole certificates lost the Jordan chain length");
    check(overlaps(squared.at("bounds"),2,0,-piUpper*piUpper/2,-piLower*piLower/2),
          "the length-three Jordan connection did not enclose the squared logarithmic coefficient");
}

void run() {
    jordanConnections();
    auto request=triangular();
    auto result=connect(request);
    checkConnection(result,"noncommuting singular connection was not certified");
    check(result.at("path_kind")=="singular_connection"&&result.at("rows")==4&&result.at("columns")==4&&
          result.at("left_series_order")>0&&result.at("right_series_order")>0,"connection shape or metadata changed");
    const auto& bounds=result.at("bounds");
    checkEntry(bounds,0,0,-1);
    checkEntry(bounds,1,0,0);
    checkEntry(bounds,2,0,0);
    checkEntry(bounds,3,1,0);
    check(release_c_acb_tests::width(bounds.at(0).at(1))<Rational(1)/(Integer(1)<<110),
          "connection phase did not retain requested numerical accuracy");

    // Permute the columns of the right basis. Change eigenbases and pole
    // ordering without changing the differential equation or the physical path.
    auto samePath=request;
    samePath["poles"]={"1","0","0","0"};
    samePath["residues"]={"1/2","-1/2","0","0","1/2","0","0","0"};
    samePath["left_index"]=2;
    samePath["right_index"]=1;
    samePath["right_basis"]={"1","1","1","0"};
    samePath["right_exponents"]={"0","1/2"};
    auto reordered=connect(samePath);
    checkConnection(reordered,"permuted endpoint eigenbasis did not certify");
    checkEntry(reordered.at("bounds"),0,0,0);
    checkEntry(reordered.at("bounds"),1,1,0);
    checkEntry(reordered.at("bounds"),2,0,-1);
    checkEntry(reordered.at("bounds"),3,0,0);

    request["right_cut_side"]=-1;
    auto lower=connect(request);
    checkConnection(lower,"lower branch Frobenius connection did not certify");
    checkEntry(lower.at("bounds"),0,0,1);

    auto scalar=triangular();
    scalar["matrix_order"]=1;
    scalar["residues"]={"0","0"};
    scalar["imaginary_residues"]={"1/2","-1/2"};
    scalar["left_basis"]={"1"};
    scalar["right_basis"]={"0"};
    scalar["right_basis_imaginary"]={"1"};
    scalar["left_exponents"]={"0","1/2"};
    scalar["right_exponents"]={"0","-1/2"};
    scalar["left_exponents_columns"]=2;
    scalar["right_exponents_columns"]=2;
    auto complex=connect(scalar);
    checkConnection(complex,"scalar Gaussian-rational exponents did not certify");
    const auto phase=evaluate("log",{"-1","-1","0","0"});
    const auto& pi=phase.at("entries");
    const auto expected=evaluate("exp",{"-("+pi.at(3).get<std::string>()+")/2",
        "-("+pi.at(2).get<std::string>()+")/2","0","0"});
    auto negativeExpected=Json::array({expected.at("bounds").at(0).at(1),expected.at("bounds").at(0).at(0)});
    for(auto& bound:negativeExpected)bound["mantissa"]=(-Integer(bound.at("mantissa").get<std::string>())).str();
    check(release_c_acb_tests::includes(complex.at("bounds").at(0).at(0),0)&&
          release_c_acb_tests::overlaps(complex.at("bounds").at(0).at(1),negativeExpected),
          "complex scalar endpoint normalization has the wrong phase");

    auto eigenvectorFailure=triangular();
    eigenvectorFailure["right_basis"]={"1","0","0","1"};
    mustReject(eigenvectorFailure,"eigenvector identity");
    auto resonance=triangular();
    resonance["residues"]={"1","0","0","0","1","1","0","0"};
    resonance["left_exponents"]={"1","0"};
    resonance["right_exponents"]={"1","0"};
    resonance["right_basis"]={"1","-1","0","1"};
    const auto resonant=connect(resonance);
    checkConnection(resonant,"a noncommuting logarithmic endpoint connection was not certified");
    check(resonant.at("left_logarithmic_normal_form")==1&&resonant.at("right_logarithmic_normal_form")==1,
          "the connection omitted its noncommuting logarithmic normal forms");
    checkEntry(resonant.at("bounds"),0,-1,0);
    checkEntry(resonant.at("bounds"),3,1,0);
    const auto piLower=dyadic(phase.at("bounds").at(1).at(0));
    const auto piUpper=dyadic(phase.at("bounds").at(1).at(1));
    const auto checkPhase=[&](const Json& report,const Rational& re,const Rational& lowerPi,const Rational& upperPi) {
        const auto& entry=report.at("bounds").at(1);
        return release_c_acb_tests::includes(entry.at(0),re)&&
            dyadic(entry.at(1).at(0))<=upperPi&&dyadic(entry.at(1).at(1))>=lowerPi;
    };
    check(checkPhase(resonant,-2,piLower,piUpper),
          "the logarithmic coefficient does not agree with the closed-form connection");
    resonance["right_cut_side"]=-1;
    const auto resonantLower=connect(resonance);
    checkConnection(resonantLower,"the lower logarithmic trace did not certify");
    check(checkPhase(resonantLower,-2,-piUpper,-piLower),
          "the branch trace did not change the logarithmic connection coefficient");
    resonance["right_cut_side"]=1;
    resonance["residues"][0]="2";
    resonance["left_exponents"][0]="2";
    const auto higherResonance=connect(resonance);
    checkConnection(higherResonance,"the second-order resonant term did not certify");
    check(checkPhase(higherResonance,-5,2*piLower,2*piUpper),
          "the grade-two logarithmic coefficient does not agree with the closed form");
    auto commuting=triangular();
    commuting["residues"]={"1","0","0","0","1","0","0","0"};
    commuting["left_exponents"]={"1","0"};
    commuting["right_exponents"]={"1","0"};
    commuting["right_basis"]=commuting["left_basis"];
    const auto continuedResonance=connect(commuting);
    checkConnection(continuedResonance,"a commuting integer exponent gap was rejected");
    check(continuedResonance.at("left_commuting_resonance")==1&&continuedResonance.at("right_commuting_resonance")==1,
          "a compatible resonant series omitted its exact commutator certificate");
    checkEntry(continuedResonance.at("bounds"),0,-1,0);
    checkEntry(continuedResonance.at("bounds"),3,1,0);
    auto invalidAnchor=triangular();
    invalidAnchor["entries"]={"1/2","0","15/16","0"};
    check(connect(invalidAnchor).at("outcome")=="anchor_outside_frobenius_disk","out-of-disk anchor was accepted");
    auto crossesPole=triangular();
    crossesPole["entries"]={"1/16","0","0","0","15/16","0"};
    crossesPole["vertex_count"]=3;
    const auto crossing=connect(crossesPole);
    check(crossing.at("outcome")=="path_meets_pole"&&!crossing.contains("entries"),
          "a path touching an endpoint pole was certified");
}

} // namespace release_c_singular_connection_tests
