#include "symbolic_flint.hpp"

#include <boost/multiprecision/cpp_int.hpp>
#include <nlohmann/json.hpp>

#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
using Json = nlohmann::json;
using Rational = boost::multiprecision::cpp_rational;
using Integer = boost::multiprecision::cpp_int;
using penta::symbolic::core::Error;
using penta::symbolic::core::ScalarContext;
using penta::symbolic::core::executeFlint;

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

Json request(std::string_view function, std::size_t order, const Json& real) {
    return {{"function", function}, {"rows", order}, {"columns", order},
            {"bits", 160}, {"entries", real}};
}

Json calculate(const Json& input) {
    ScalarContext context;
    return executeFlint(context, input, "complex_matrix_function").value();
}

Rational bound(const Json& report, std::size_t entry, std::size_t column) {
    ScalarContext context;
    const auto value = context.parse(report.at("entries").at(4 * entry + column).get<std::string>());
    const auto graph = expressionGraph(context, value);
    require(graph.at("kind") == "rational", "A certified matrix function endpoint must be exact.");
    return Rational(Integer(graph.at("numerator").get<std::string>()))
        / Integer(graph.at("denominator").get<std::string>());
}

void contains(const Json& report, std::size_t entry, const Rational& re, const Rational& im) {
    require(bound(report,entry,0) <= re && re <= bound(report,entry,1) &&
            bound(report,entry,2) <= im && im <= bound(report,entry,3),
            "A certified matrix function rectangle missed its exact value.");
}

void nilpotentMatrices() {
    const Json real = {"0","1/3","0", "0","0","7/11", "0","0","0"};
    const Json imaginary = {"0","2/5","0", "0","0","-1/2", "0","0","0"};
    const Rational squareReal = Rational("1/3")*Rational("7/11") - Rational("2/5")*Rational("-1/2");
    const Rational squareImag = Rational("1/3")*Rational("-1/2") + Rational("2/5")*Rational("7/11");
    for (const std::string_view function : {"exp","sin","cos","sinh","cosh","phi1"}) {
        auto input = request(function,3,real);
        input["imaginary"] = imaginary;
        const auto report = calculate(input);
        require(report.at("outcome")=="enclosed" && report.at("verification")=="interval_certified" &&
                report.at("rows")==9 && report.at("columns")==4,
                "The expected nine ordered entry rectangles were not certified.");
        const bool odd = function == "sin" || function == "sinh";
        const bool even = function == "cos" || function == "cosh";
        const Rational linear = even ? Rational(0) : function == "phi1" ? Rational("1/2") : Rational(1);
        const Rational quadratic = odd ? Rational(0) : function == "phi1" ? Rational("1/6")
            : function == "cos" ? Rational("-1/2") : Rational("1/2");
        contains(report,0,odd ? 0 : 1,0);
        contains(report,1,linear*Rational("1/3"),linear*Rational("2/5"));
        contains(report,2,quadratic*squareReal,quadratic*squareImag);
        contains(report,4,odd ? 0 : 1,0);
        contains(report,5,linear*Rational("7/11"),linear*Rational("-1/2"));
        contains(report,6,0,0);
        contains(report,8,odd ? 0 : 1,0);
        const Rational width = bound(report,2,1) - bound(report,2,0);
        require(width < Rational(1)/(Integer(1)<<130), "The complex nilpotent enclosure was unexpectedly wide.");
    }
}

void certifiedLinearFlow() {
    const auto certify=[](const Json& input) {
        ScalarContext context;
        return executeFlint(context,input,"certify_linear_flow").value();
    };
    Json input={{"rows",2},{"columns",2},{"bits",192},{"entries",{"0","1","0","0"}},
                {"initial_columns",2},{"initial",{"0","1","2","3"}},{"forcing",{"1","0"}},{"time",{"1","2"}}};
    const auto enclosed=certify(input);
    const auto endpoint=[&](const Json& report,std::size_t index) {
        ScalarContext context;
        const auto node=context.parse(report.at("entries").at(index).get<std::string>());
        const auto exact=expressionGraph(context,node);
        return Rational(exact.at("numerator").get<std::string>()+"/"+exact.at("denominator").get<std::string>());
    };
    require(enclosed.at("evidence")=="interval_certified"&&enclosed.at("rows")==2&&enclosed.at("columns")==2&&
            endpoint(enclosed,0)<=3&&endpoint(enclosed,1)>=9&&endpoint(enclosed,2)<=2&&endpoint(enclosed,3)>=3,
            "Certified affine flow missed an extremal trajectory.");
    input["time"]={"1/3"};
    input["initial_columns"]=1;
    input["initial"]={"1/2","2"};
    const auto exact=certify(input);
    require(endpoint(exact,0)<=Rational(3)/2&&endpoint(exact,1)>=Rational(3)/2&&
            endpoint(exact,1)-endpoint(exact,0)<Rational(1)/(Integer(1)<<160),
            "Linear flow did not tightly enclose the exact point trajectory.");
    input["time"]={"2","1"};
    bool rejected=false;
    try{(void)certify(input);}catch(const Error& error){rejected=error.status==1;}
    require(rejected,"Linear flow accepted reversed time bounds.");
}

void rotationMatrix() {
    // J^2=-I. Separate odd and even powers to check the block sign and slicing.
    struct Check { const char* function; std::size_t index; const char* lo; const char* hi; };
    const Check values[]{{"exp",0,"54/100","55/100"},{"sin",2,"117/100","118/100"},
                         {"cos",0,"154/100","155/100"},{"sinh",2,"84/100","85/100"},
                         {"cosh",0,"54/100","55/100"},{"phi1",2,"45/100","46/100"}};
    for (const auto& item : values) {
        const auto report = calculate(request(item.function,2,{"0","-1","1","0"}));
        require(bound(report,item.index,0)>Rational(item.lo) && bound(report,item.index,1)<Rational(item.hi),
                "The rotation matrix function does not agree with its real scalar identity.");
        require(bound(report,item.index,2)==0 && bound(report,item.index,3)==0,
                "A real matrix acquired a nonzero imaginary enclosure.");
    }

    const Integer denominator = Integer(1)<<4095;
    const std::string verySmall = "1/" + denominator.str();
    const auto tiny = calculate(request("exp",3,{"0",verySmall,"0","0","0",verySmall,"0","0","0"}));
    const Rational expected = Rational(verySmall)*Rational(verySmall)/2;
    contains(tiny,2,expected,0);
}

void principalPositiveDefiniteFunctions() {
    // Eigenvalues 1 and 9. The exact SPD square root squares back to A.
    const Json matrix = {"5","4","4","5"};
    const auto root = calculate(request("sqrt",2,matrix));
    require(root.at("verification") == "interval_certified" &&
            root.at("branch") == "principal_real_spd" &&
            root.at("leading_principal_minors") == Json({"5","9"}) &&
            root.at("spectral_interval") == Json({"1","9"}),
            "The exact input spectrum and positive-definiteness proof were not retained.");
    contains(root,0,2,0);
    contains(root,1,1,0);
    contains(root,2,1,0);
    contains(root,3,2,0);
    require(bound(root,0,1)-bound(root,0,0)<Rational(1)/(Integer(1)<<135),
            "The principal square root enclosure is unexpectedly wide.");

    const auto log = calculate(request("log",2,matrix));
    const Rational log3Lower("1098612288668109691/1000000000000000000");
    const Rational log3Upper("1098612288668109692/1000000000000000000");
    for (std::size_t i = 0; i < 4; ++i) {
        require(bound(log,i,0)>log3Lower && bound(log,i,1)<log3Upper,
                "The rotated SPD matrix logarithm failed the independent log(3) enclosure.");
        require(bound(log,i,2)==0 && bound(log,i,3)==0, "A real principal matrix function acquired imaginary error.");
    }

    // (I+J)^2=I+5J when J is the 3x3 all-ones matrix.
    const auto repeated = calculate(request("sqrt",3,{"6","5","5","5","6","5","5","5","6"}));
    for (std::size_t i = 0; i < 9; ++i) contains(repeated,i,i/3 == i%3 ? 2 : 1,0);

    const auto diagonal = calculate(request("sqrt",2,{"1/49","0","0","1000000"}));
    contains(diagonal,0,Rational("1/7"),0);
    contains(diagonal,3,1000,0);
    require(bound(diagonal,1,0)==0 && bound(diagonal,1,1)==0,
            "Diagonal principal functions must preserve the exact zero off-diagonal entries.");

    const auto unresolved = calculate(request("log",2,{"100","99","99","100"}));
    require(unresolved.at("outcome")=="inconclusive" && !unresolved.contains("entries") &&
            unresolved.at("verification")=="unchecked",
            "An SPD input outside the convergence scope acquired an uncertified value.");
}

void principalInverseSquareRoot() {
    // Eigenvalues 1 and 9, with eigenvectors proportional to (1,-1) and (1,1).
    const auto report = calculate(request("invsqrt",2,{"5","4","4","5"}));
    require(report.at("function")=="invsqrt" && report.at("verification")=="interval_certified" &&
            report.at("branch")=="principal_real_spd" && report.at("tail_target_met")==true &&
            report.at("leading_principal_minors")==Json({"5","9"}) &&
            report.at("spectral_interval")==Json({"1","9"}),
            "The inverse square root did not retain its branch and exact spectral evidence.");
    for (std::size_t i = 0; i < 4; ++i) {
        contains(report,i,(i == 0 || i == 3) ? Rational("2/3") : Rational("-1/3"),0);
        require(bound(report,i,1)-bound(report,i,0)<Rational(1)/(Integer(1)<<135),
                "The principal inverse square root enclosure is unexpectedly wide.");
        require(bound(report,i,2)==0 && bound(report,i,3)==0,
                "A real principal inverse square root acquired imaginary error.");
    }

    // Dividing the input by 9 makes the scalar normalization amplify the tail.
    const auto scaled = calculate(request("invsqrt",2,{"5/9","4/9","4/9","5/9"}));
    for (std::size_t i = 0; i < 4; ++i) contains(scaled,i,i == 0 || i == 3 ? 2 : -1,0);

    // (I+J)^(-1)=I-J/4, where J is the 3x3 all-ones matrix.
    const auto repeated = calculate(request("invsqrt",3,{"6","5","5","5","6","5","5","5","6"}));
    for (std::size_t i = 0; i < 9; ++i)
        contains(repeated,i,i/3 == i%3 ? Rational("3/4") : Rational("-1/4"),0);

    const auto diagonal = calculate(request("invsqrt",2,{"1/49","0","0","1000000"}));
    contains(diagonal,0,7,0);
    contains(diagonal,3,Rational("1/1000"),0);
    require(bound(diagonal,1,0)==0 && bound(diagonal,1,1)==0,
            "The inverse square root of a positive diagonal acquired an off-diagonal entry.");

    const auto unresolved = calculate(request("invsqrt",2,{"100","99","99","100"}));
    require(unresolved.at("outcome")=="inconclusive" && !unresolved.contains("entries") &&
            unresolved.at("verification")=="unchecked",
            "The inverse square root returned uncertified bounds for a wide spectral interval.");
}

void invalidInputs() {
    auto reject = [](const Json& input, int status) {
        try { (void)calculate(input); }
        catch (const Error& error) { return error.status == status; }
        return false;
    };
    require(reject(request("gamma",1,{"1"}),1), "An unsupported matrix function was accepted.");
    require(reject(request("sqrt",2,{"1","2","2","1"}),1), "An indefinite matrix entered the SPD route.");
    require(reject(request("log",2,{"2","1","0","2"}),1), "A nonsymmetric matrix entered the SPD route.");
    require(reject(request("sqrt",1,{"0"}),1), "A zero eigenvalue entered the strict SPD route.");
    require(reject(request("invsqrt",1,{"0"}),1), "A singular matrix entered the inverse square root route.");
    require(reject(request("invsqrt",2,{"1","2","2","1"}),1),
            "An indefinite matrix entered the inverse square root route.");
    auto nonreal = request("invsqrt",1,{"1"});
    nonreal["imaginary"] = {"1"};
    require(reject(nonreal,1), "A nonreal matrix entered the SPD route.");
    require(reject(request("exp",1,{"257"}),7), "Excessive exponential magnitude was not bounded.");
    require(reject(request("exp",1,{"1+x"}),1), "A non-rational entry was accepted.");
    require(reject(request("exp",1,{"approx(1/3)"}),1), "An approximate source was accepted.");
    auto shape = request("exp",1,{"1"});
    shape["imaginary"] = {"1","1"};
    require(reject(shape,1), "A mismatched imaginary matrix was accepted.");

    ScalarContext stopped(false,[](std::size_t){throw Error(6,"cancelled");});
    bool cancelled = false;
    try { (void)executeFlint(stopped, request("exp",1,{"1"}), "complex_matrix_function"); }
    catch (const Error& error) { cancelled = error.status == 6; }
    require(cancelled, "The matrix function failed to propagate host cancellation.");
}
}

int main() {
    try {
        nilpotentMatrices();
        rotationMatrix();
        certifiedLinearFlow();
        principalPositiveDefiniteFunctions();
        principalInverseSquareRoot();
        invalidInputs();
        std::cout << "Certified complex matrix function rectangles verified.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
