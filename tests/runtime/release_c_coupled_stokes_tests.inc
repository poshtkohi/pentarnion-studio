namespace release_c_coupled_stokes_tests {
void run() {
    const auto evaluate=[](const Json& request) {
        ScalarContext context(false);
        return executeFlint(context,request,"coupled_stokes_connection").value();
    };
    const auto containsBracket=[](const Json& value,long index,long component,long lo,long hi,long denominator) {
        const auto& bounds=value.at("bounds").at(index).at(component);
        return dyadic(bounds.at(0))>Rational(lo)/denominator&&dyadic(bounds.at(1))<Rational(hi)/denominator&&
            release_c_acb_tests::width(bounds)<Rational(1)/(Integer(1)<<115);
    };
    Json request={{"entries",{"2","0","1","0","0","0"}},{"coupling",{"1","0","1"}},
        {"coupling_columns",1},{"direction",{"1","0"}},{"bits",128}};
    const auto forward=evaluate(request);
    check(forward.at("borel_certificate").size()==3&&
          forward.at("borel_certificate").at(1).at("logs").size()==1&&
          containsBracket(forward,1,1,6283,6284,1000)&&
          containsBracket(forward,2,0,-19740,-19739,1000)&&
          containsBracket(forward,5,1,6283,6284,1000),
          "The iterated coupling did not produce the expected clockwise logarithmic Stokes entry.");
    request["orientation"]=-1;
    const auto inverse=evaluate(request);
    check(containsBracket(inverse,1,1,-6284,-6283,1000)&&
          containsBracket(inverse,2,0,-19740,-19739,1000),
          "Coupled reverse orientation did not include the cross term of the unipotent inverse.");
    request["orientation"]=1;
    request["entries"]={"2","0","0","1","0","0"};
    const auto offRay=evaluate(request);
    check(offRay.at("borel_certificate").size()==1&&containsBracket(offRay,2,0,-6957,-6956,1000)&&
          containsBracket(offRay,2,1,5056,5057,1000),
          "An inner pole off the selected ray did not give the continued principal logarithm.");
    request["entries"]={"1","0","2","0","0","0"};
    const auto cutBeyondOuter=evaluate(request);
    check(cutBeyondOuter.at("borel_certificate").size()==2&&
          containsBracket(cutBeyondOuter,2,1,-4356,-4355,1000)&&
          containsBracket(cutBeyondOuter,5,1,6283,6284,1000),
          "The inner cut beyond the outer pole altered the observed logarithm.");
    request["entries"]={"4","0","1","0","0","0"};
    request["coupling"]={"0","1","0","0","0","1"};
    request["coupling_columns"]=2;
    const auto polynomial=evaluate(request);
    check(polynomial.at("borel_certificate").at(1).at("rational_part").at(0)=="4"&&
          containsBracket(polynomial,2,0,-59218,-59217,1000)&&
          containsBracket(polynomial,2,1,45841,45842,1000),
          "Polynomial convolution or the subtracted pole part gave the wrong connection.");
    request["entries"]={"1","0","1","0","0","0"};
    request["coupling"]={"0","1","0","0","1","0"};
    const auto repeated=evaluate(request);
    check(repeated.at("borel_certificate").size()==2&&
          containsBracket(repeated,2,1,-6284,-6283,1000)&&
          containsBracket(repeated,5,1,6283,6284,1000),
          "The removable equal-mode pole did not yield the correct coincident-pole limit.");
    request["entries"]={"3","0","2","0","1","0","0","0"};
    request["coupling"]={"1","0","0","0","0","0","1","-1","0","0","1","-1"};
    const auto deep=evaluate(request);
    check(deep.at("borel_certificate").size()==3&&
          containsBracket(deep,3,1,14137,14138,1000),
          "Removable intermediate poles were not eliminated along the three-edge path.");
    request["coupling"]={"1","0","0","1","0","1"};
    request["coupling_columns"]=1;
    bool rejected=false;
    try { (void)evaluate(request); }
    catch(const penta::symbolic::core::Error& error) { rejected=error.status==1; }
    check(rejected,"A three-edge path with genuine internal singularities must be rejected.");
}
} // namespace release_c_coupled_stokes_tests
