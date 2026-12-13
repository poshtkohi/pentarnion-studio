#include "modules/cas_api.h"

#include <nlohmann/json.hpp>
#include <cmath>
#include <future>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

extern "C" const penta_cas_api_v1* penta_symbolic_workflow_query_v1(std::uint32_t);

namespace {
using Json = nlohmann::json;

void check(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

Json execute(Json input, int expected = PENTA_NUMERIC_OK, bool cancelled = false,
             std::uint64_t workLimit = 500'000) {
    const auto source = input.dump();
    std::vector<char> output(256 * 1024);
    char diagnostic[1024]{};
    const penta_cas_host_v1 host{
        sizeof(host), PENTA_CAS_ABI_V1, &cancelled,
        [](void* context) { return *static_cast<bool*>(context) ? 1 : 0; }, nullptr
    };
    const penta_cas_request_v1 request{sizeof(request), source.data(), source.size(), workLimit,
        output.data(), output.size()};
    const auto api = penta_symbolic_workflow_query_v1(PENTA_CAS_ABI_V1);
    check(api && api->abi_version == PENTA_CAS_ABI_V1, "Could not query symbolic workflow ABI");
    const int status = api->execute(&host, &request, diagnostic, sizeof(diagnostic));
    check(status == expected, "Unexpected symbolic status for " + source + ": " + diagnostic);
    if (status != PENTA_NUMERIC_OK) {
        check(diagnostic[0] != '\0', "Symbolic failure must carry a diagnostic");
        return {};
    }
    return Json::parse(output.data());
}

bool close(double a, double b) { return std::abs(a - b) < 1e-12; }

void scalars() {
    const auto literals = execute({{"action","simplify"},{"entries",
        {"1/3","0.1","1e-3","sqrt(8)*sqrt(2)","sin(q)^2+cos(q)^2"}}});
    check(literals.at("entries") == Json::array({"(1/3)","(1/10)","(1/1000)","4","1"}),
        "Exact source literals, radicals or trigonometric identity failed: " + literals.dump());
    check(!literals.at("approximate").get<bool>(), "Exact inputs flagged approximate");
    const auto approximate = execute({{"action","simplify"},{"entries",{"approx(0)/2",0.5}}});
    check(approximate.at("approximate").get<bool>(), "Approximate provenance was lost");
    check(execute({{"action","zero"},{"entries",{"0"}},{"approximate",true}}).at("status") == Json::array({"unknown"}),
        "A cancelled approximation was used as an exact proof");
    const auto squares = execute({{"action","zero"},{"entries",{"1+x^2","x^2","sqrt(1+x^2)"}}});
    check(squares.at("status") == Json::array({"disproved","unknown","disproved"}) && squares.at("conditions").empty(),
        "Positive square sums were not resolved conservatively");
    const auto format = execute({{"action","latex"},{"entries",{"sqrt(2)*coord"}},{"names",{{"coord","p_3"}}}});
    const auto latex = format.at("latex").at(0).get<std::string>();
    check(latex.find("\\sqrt{2}") != std::string::npos && latex.find("p_{3}") != std::string::npos,
        "Mathematical formatting did not use the scalar identity's display name");
    const auto variables=execute({{"action","variables"},{"entries",{"z+y","x/x","z+pi"}}});
    check(variables.at("variables")==Json::array({"x","y","z"}),
        "Free-variable enumeration must include surviving domain guards in sorted identity order");
}

void exactAlgebraicFunctionIdentities() {
    const auto zero = [](const std::string& expression, Json conditions = Json::array()) {
        return execute({{"action","zero"},{"entries",{expression}},{"conditions",std::move(conditions)}});
    };
    const auto verify = [&](const std::string& expression, std::string_view expected) {
        const auto result = zero(expression);
        check(result.at("status") == Json::array({std::string(expected)}),
              "Wrong exact zero status for " + expression + ": " + result.dump());
    };

    verify("1/(2+cos(t))-(2-cos(t))/(3+sin(t)^2)", "proved");
    verify("1/(2+cos(t))-(2-cos(t))/(3+sin(t)^2)+"
           "1/(3+sin(u))-(3-sin(u))/(8+cos(u)^2)", "proved");
    verify("1/(2+cos(t))-(2-cos(t))/(3+sin(u)^2)", "unknown");

    verify("sqrt(2+sqrt(5))*sqrt(3+sqrt(5))-sqrt((2+sqrt(5))*(3+sqrt(5)))", "proved");
    verify("sqrt(9*(2+sqrt(5)))-3*sqrt(2+sqrt(5))", "proved");
    verify("(sqrt(2+sin(t)^2)-sqrt(3-cos(t)^2))/(2+cos(t))", "proved");
    verify("sqrt(x)^2-x", "proved");
    verify("sqrt(x^2)-x", "unknown");
    verify("sqrt(2+sqrt(5))+1", "disproved");
    verify("sin(t)-cos(t)", "unknown");
    verify("1/(2+cos(t))-(2-cos(t))/(3+sin(t)^2)+0*approx(1)", "unknown");

    const std::string guardedExpression = "(1+cos(t))*(1-cos(t))/sin(t)^2-1";
    const auto guarded = zero(guardedExpression);
    check(guarded.at("status") == Json::array({"proved"}) && !guarded.at("conditions").empty(),
          "Rational normalization lost or failed to prove a valid conditional identity");
    execute({{"action","numeric"},{"entries",{guardedExpression}},{"conditions",guarded.at("conditions")},
             {"bindings",{{"t",0}}}}, PENTA_NUMERIC_DOMAIN);
    execute({{"action","zero"},{"entries",{"0/(sin(t)^2+cos(t)^2-1)"}}}, PENTA_NUMERIC_DOMAIN);
    execute({{"action","zero"},{"entries",{"sqrt(-1)"}}}, PENTA_NUMERIC_DOMAIN);
}

void exactGaussianScalars() {
    const auto normalized=execute({{"action","precision_gaussian"},{"domain","complex"},
        {"entries",{"1/(1+I/2)"}}});
    check(normalized.at("conditions").empty(),"A defined Gaussian inverse left a conditional result");
    check(execute({{"action","precision_compare"},{"domain","complex"},{"relation","=="},
        {"entries",{normalized.at("entries").front(),"4/5-2/5*I"}}}).at("truth")==true,
        "A Gaussian rational inverse lost an exact coordinate");
    check(execute({{"action","precision_gaussian"},{"domain","complex"},{"coordinate","imagpart"},
        {"entries",{"(-2-I/3)^2"}}}).at("entries")==Json::array({"(4/3)"}),
        "The exact imaginary projection did not lower a power");
    execute({{"action","precision_gaussian"},{"domain","complex"},{"entries",{"sqrt(2)+I"}}},PENTA_NUMERIC_ARGUMENT);
    execute({{"action","precision_gaussian"},{"domain","complex"},{"entries",{"1/(I*(1-I)-1-I)"}}},PENTA_NUMERIC_DOMAIN);
}

void exactMatrixText() {
    const auto matrix=[](const std::string& text,int expected=PENTA_NUMERIC_OK,bool cancelled=false) {
        return execute({{"action","exact_matrix_source"},{"source",text}},expected,cancelled);
    };
    const auto parsed=matrix(" [9007199254740993,1/3; 0.1,sqrt(8)*sqrt(2)]\n");
    check(parsed.at("rows")==2 && parsed.at("columns")==2 &&
          parsed.at("entries")==Json::array({"9007199254740993","(1/3)","(1/10)","4"}) &&
          !parsed.at("approximate").get<bool>(),
          "Exact matrix text lost shape, exact digits or row order.");
    check(matrix("[atan2(0,1);3]").at("rows")==2,
          "A comma inside a scalar function was interpreted as a column separator.");
    matrix("[]",PENTA_NUMERIC_ARGUMENT);
    matrix("[1,2;3]",PENTA_NUMERIC_ARGUMENT);
    matrix("[1,,2]",PENTA_NUMERIC_ARGUMENT);
    matrix("[2,(3;4]",PENTA_NUMERIC_ARGUMENT);
    matrix("[[1],2]",PENTA_NUMERIC_ARGUMENT);
    matrix("[x]",PENTA_NUMERIC_ARGUMENT);
    const auto complex=execute({{"action","exact_matrix_source"},{"domain","complex"},{"source","[1+I, I^2]"}});
    check(complex.at("entries").at(1)=="(-1)" &&
          complex.at("entries").at(0).get<std::string>().find('I')!=std::string::npos,
          "The declared exact complex matrix domain lost its imaginary coordinate.");
    matrix("[0*approx(1)]",PENTA_NUMERIC_ARGUMENT);
    matrix("[1/0]",PENTA_NUMERIC_DOMAIN);
    std::string tooWide="[1";
    for(int col=1;col<=64;++col)tooWide+=",1";
    tooWide+="]";
    matrix(tooWide,7);
    matrix("[1]",PENTA_NUMERIC_CANCELLED,true);
}

void rationalApproximation() {
    const auto nearest=[](const Json& input, int maximumDenominator, int status=PENTA_NUMERIC_OK) {
        return execute({{"action","approximate_rational"},{"entries",Json::array({input})},
                        {"maximum_denominator",maximumDenominator}},status);
    };
    const auto decimal=nearest("0.1",10);
    check(decimal.at("entries")==Json::array({"(1/10)"}) && decimal.at("exact_for_input")==true,
          "Rational approximation of exact 0.1 must keep 1/10.");
    const auto binary=nearest(0.1,10);
    check(binary.at("entries")==Json::array({"(1/10)"}) && binary.at("exact_for_input")==false &&
          binary.at("input_kind")=="stored_binary64" &&
          binary.at("absolute_error")=="(1/180143985094819840)",
          "Rational approximation lost the actual binary64 residual.");
    check(nearest("-1/2",1).at("entries")==Json::array({"0"}),"Ties at equal denominators must round toward zero.");
    check(nearest("1/4",2).at("entries")==Json::array({"0"}),"Ties must prefer the smaller denominator.");
    check(nearest("3.141592653589793238462643383279",1000).at("entries")==Json::array({"(355/113)"}),
          "The expected best bounded-denominator approximation of pi is 355/113.");
    check(nearest("2^10000",1).at("exact_for_input")==true,
          "A large exact integer must survive reconstruction without overflow.");
    nearest("x/x",10,PENTA_NUMERIC_ARGUMENT);
    nearest("1/3",0,PENTA_NUMERIC_ARGUMENT);
    nearest("sqrt(2)",100,PENTA_NUMERIC_ARGUMENT);

    // Exhaustive "round each denominator" reference for small rational inputs.
    for (int n=-9;n<=9;++n)
        for (int limit=1;limit<=10;++limit) {
            const auto result=nearest(std::to_string(n)+"/17",limit);
            const auto output=execute({{"action","graph_export"},{"entries",result.at("entries")}}).at("graph").at(0);
            const auto p=std::stoi(output.at("numerator").get<std::string>());
            const auto q=std::stoi(output.at("denominator").get<std::string>());
            check(q>=1 && q<=limit,"Fraction exceeded its denominator limit.");
            for (int denominator=1;denominator<=limit;++denominator)
                for (int numerator=-denominator;numerator<=denominator;++numerator)
                    check(std::abs(p*17-n*q)*denominator<=std::abs(numerator*17-n*denominator)*q,
                          "A candidate with smaller exact error was omitted.");
        }
#ifdef PENTA_HAVE_MPFR
    const auto point=execute({{"action","evaluate_point"},{"entries",{"pi"}},{"digits",50},
                             {"bindings",Json::object()}}).at("entries").at(0);
    const auto mp=nearest(point,1000);
    check(mp.at("entries")==Json::array({"(355/113)"}) && mp.at("exact_for_input")==false &&
          mp.at("input_kind")=="stored_mpfr","Stored MPFR input was not reconstructed at its actual value.");
#endif
}

void reusableSymbolicConditions() {
    const auto atom=[](const char* op,const char* source) {
        return Json{{"op",op},{"slot",{{"entry",source},{"guards",Json::array()}}}};
    };
    const auto slot=[](const char* source) {
        return Json{{"entry",source},{"guards",Json::array()}};
    };
    const auto truth=[](const Json& predicate,const Json& bindings=Json::object()) {
        return execute({{"action","symbolic_condition_truth"},{"condition",predicate},{"bindings",bindings}}).at("truth");
    };
    const auto selection=[](const Json& piecewise,const Json& bindings=Json::object()) {
        return execute({{"action","symbolic_piecewise_select"},{"piecewise",piecewise},{"bindings",bindings}});
    };
    const auto shortCircuit=[](const char* op,const Json& a,const Json& b) {
        return Json{{"op",op},{"operands",Json::array({a,b})}};
    };
    const auto unresolved=atom("gt","x");
    check(truth(unresolved)=="unknown","An unbound variable must not make a comparison false.");
    check(truth(atom("ge","x^2"))=="true","Nonnegative real squares must be provable.");
    check(truth(atom("gt","(2^100+1)-x"),{{"x","2^100"}})=="true",
          "Exact conditional comparison lost a large integer difference.");
    check(truth(atom("gt","x-1/10"),{{"x",0.1}})=="true" &&
          truth(atom("eq","x-1/10"),{{"x","1/10"}})=="true",
          "Exact text and a stored floating point binding must preserve distinct values.");
    check(truth(shortCircuit("and",unresolved,atom("gt","-1")))=="false" &&
          truth(shortCircuit("or",unresolved,atom("gt","1")))=="true",
          "Unknown uses strong Kleene Boolean composition.");
    const auto guarded=atom("eq","x/x-1");
    check(truth(guarded,{{"x",0}})=="unknown" && truth(guarded,{{"x",2}})=="true",
          "Original domain exclusions must survive cancellation.");
    check(truth({{"op","not"},{"operand",guarded}},{{"x",0}})=="unknown",
          "Negation must preserve unknown outside an atom domain.");

    const Json branches={{"branches",Json::array({
        {{"condition",atom("lt","x")},{"value",slot("1/x")}},
        {{"condition",atom("ge","x")},{"value",slot("x^2")}}
    })},{"otherwise",slot("7")}};
    const auto atZero=selection(branches,{{"x",0}});
    check(atZero.at("status")=="selected" && atZero.at("branch")==2 && atZero.at("entry")=="0",
          "Inactive singular expression must not prevent the valid ordered branch.");
    check(selection(branches).at("status")=="unresolved",
          "An unknown earlier condition must prevent later selection.");
    const Json badDomain={{"branches",Json::array({
        {{"condition",atom("ge","x")},{"value",slot("1/x")}}
    })},{"otherwise",slot("7")}};
    check(selection(badDomain,{{"x",0}}).at("status")=="undefined" &&
          selection(badDomain,{{"x",-1}}).at("status")=="otherwise",
          "A selected singular expression must not use the otherwise branch.");
    execute({{"action","symbolic_condition_truth"},{"condition",guarded}},PENTA_NUMERIC_CANCELLED,true);
    Json nested=unresolved;
    for(int i=0;i<16;++i)nested={{"op","not"},{"operand",std::move(nested)}};
    execute({{"action","symbolic_condition_validate"},{"condition",std::move(nested)}},7);
}

void precisionDomains() {
    check(execute({{"action","simplify"},{"entries",{"(2^10000+1)-2^10000","3/6","0/(-37)"}}}).at("entries")
        ==Json::array({"1","(1/2)","0"}),"Exact integer or canonical fraction failed.");
    check(execute({{"action","exact_binary64"},{"entries",{"0"}},{"value",0.1}}).at("entries")
        ==Json::array({"(3602879701896397/36028797018963968)"}),"Binary64 conversion lost the actual stored fraction.");
    check(execute({{"action","exact_binary64"},{"entries",{"0"}},{"value",-0.0}}).at("entries")
        ==Json::array({"0"}),"Exact zero must be canonical.");
    auto evaluate=[](std::string input,unsigned digits) {
        return Json{{"action","evaluate_point"},{"entries",{input}},{"digits",digits},{"bindings",Json::object()}};
    };
#ifdef PENTA_HAVE_MPFR
    auto approximation=[&](std::string input,unsigned digits) {
        const auto value=execute(evaluate(std::move(input),digits));
        auto graph=execute({{"action","graph_export"},{"entries",value.at("entries")}}).at("graph");
        const auto restored=execute({{"action","graph_import"},{"graph",graph}});
        check(value.at("entries")==restored.at("entries"),"MPFR binary coefficient failed an exact graph round trip.");
        return graph.at(0).at("value").get<std::string>();
    };
    const std::string sqrt2="1.4142135623730950488016887242096980785696718753769480731766797379907324";
    for(unsigned digits:{50,100,200})
        check(approximation("sqrt(2)",digits).starts_with(sqrt2.substr(0,std::min(digits-1,64u))),
            "sqrt(2) disagrees with its independent high-precision decimal reference.");
    check(approximation("sqrt(1+1e-60)-1",50)=="0",
        "A 50-digit calculation must lose the cancellation-sensitive increment.");
    const auto resolved=std::stod(approximation("sqrt(1+1e-60)-1",100));
    check(std::abs(resolved/5e-61-1)<1e-15,
        "A 100-digit calculation failed to resolve the cancellation-sensitive increment.");
    auto fifty=std::async(std::launch::async,[&]{return approximation("sqrt(2)",50);});
    auto hundred=std::async(std::launch::async,[&]{return approximation("sqrt(2)",100);});
    check(fifty.get()==approximation("sqrt(2)",50)&&hundred.get()==approximation("sqrt(2)",100),
        "Concurrent MPFR evaluations changed one another's working precision.");
    const auto root=execute({{"action","mp_refine_root"},{"entries",{"x^2-2"}},{"variables",{"x"}},
        {"initial",{"1"}},{"tolerance",{"1e-75"}},{"digits",100}});
    check(root.at("evidence")=="numerical_convergence" && root.at("bit_precision").get<unsigned>()>300 &&
        std::abs(std::stod(root.at("residual").at("value").get<std::string>()))<1e-75,
        "The MPFR root solver did not reach its declared residual.");
    const auto stationary=execute({{"action","mp_refine_root"},{"entries",{"x^2-2"}},{"variables",{"x"}},
        {"initial",{"0"}},{"digits",50}});
    check(stationary.at("outcome")=="zero_derivative" && stationary.at("evidence")=="unchecked",
        "The root solver claimed convergence for a nonzero residual at a zero slope.");
    const auto refine=[&](const char* expression,const char* initial,const char* tolerance,unsigned iterations=64) {
        return execute({{"action","mp_refine_root"},{"entries",{expression}},{"variables",{"x"}},
            {"initial",{initial}},{"tolerance",{tolerance}},{"digits",80},{"iterations",iterations}});
    };
    for(const auto& candidate:{refine("x^2","0","1e-35"),refine("(x-1)^4","1","1e-35"),
                              refine("x-2","0","1e-35")}) {
        check(candidate.at("outcome")=="converged"&&candidate.at("evidence")=="numerical_convergence"&&
              candidate.at("residual").at("value")=="0"&&candidate.at("correction").at("value")=="0",
              "A computed zero residual must clear the previous step and report numerical convergence.");
    }
    check(refine("x^2","0","1e-35").at("iterations")==0&&refine("(x-1)^4","1","1e-35").at("iterations")==0,
          "An initial multiple root must not need an iteration.");
    check(refine("1e-120+1e-140*x+x^2","0","1e-100",1).at("outcome")!="converged",
          "A tiny nonzero residual with a large Newton correction was incorrectly accepted.");
    check(approximation("1.23456789012345678901234567890123456789",50)
        .starts_with("1.23456789012345678901234567890123456789"),"Decimal literal narrowed on input.");
    execute(evaluate("log(q)",50),PENTA_NUMERIC_ARGUMENT);
    execute(evaluate("jacobisn(1,1/2)",50),PENTA_NUMERIC_ARGUMENT);
#else
    execute(evaluate("sqrt(2)",50),4);
    execute({{"action","mp_refine_root"},{"entries",{"x^2"}},{"variables",{"x"}},
        {"initial",{"0"}},{"digits",50}},4);
#endif
}

void multiprecisionMatrixExponential() {
#ifdef PENTA_HAVE_MPFR
    const auto calculate=[](std::vector<std::string> source,std::size_t order=2,unsigned digits=90,int expected=0) {
        return execute({{"action","mp_matrix_exp"},{"rows",order},{"columns",order},{"digits",digits},
            {"entries",std::move(source)}},expected);
    };
    const auto verify=[](const Json& matrix,const std::vector<std::string>& reference) {
        check(matrix.at("verification")=="numerical_refinement_checked"&&
              matrix.at("entries").size()==reference.size(),"matrix exponential precision check failed");
        auto differences=Json::array();
        for(std::size_t i=0;i<reference.size();++i)
            differences.push_back("("+matrix.at("entries").at(i).get<std::string>()+")-("+reference[i]+")");
        const auto residual=execute({{"action","evaluate_point"},{"entries",differences},{"digits",140},
            {"bindings",Json::object()}});
        const auto values=execute({{"action","numeric"},{"entries",residual.at("entries")}}).at("values");
        for(const auto& value:values)check(std::abs(value.get<double>())<1e-86,
            "matrix exponential disagrees with an independent closed form");
    };
    verify(calculate({"0","-1","1","0"}),{"cos(1)","-sin(1)","sin(1)","cos(1)"});
    verify(calculate({"1","3","0","1"}),{"exp(1)","3*exp(1)","0","exp(1)"});
    verify(calculate({"0","1","0","0","0","2","0","0","0"},3),{"1","1","1","0","1","2","0","0","1"});
    verify(calculate({"0","0","0","0"}),{"1","0","0","1"});
    verify(calculate({"-3"},1),{"exp(-3)"});
    calculate({"x"},1,90,PENTA_NUMERIC_ARGUMENT);
    calculate({"2"},1,251,PENTA_NUMERIC_ARGUMENT);
    const auto entire=[](std::string name,std::vector<std::string> source,
                         std::size_t order=2,unsigned digits=90,int expected=0) {
        return execute({{"action","mp_matrix_function"},{"rows",order},{"columns",order},
            {"digits",digits},{"function_name",std::move(name)},{"entries",std::move(source)}},expected);
    };
    verify(entire("sin",{"1","3","0","1"}),{"sin(1)","3*cos(1)","0","sin(1)"});
    verify(entire("cos",{"1","3","0","1"}),{"cos(1)","-3*sin(1)","0","cos(1)"});
    verify(entire("sinh",{"1","3","0","1"}),{"sinh(1)","3*cosh(1)","0","sinh(1)"});
    verify(entire("cosh",{"1","3","0","1"}),{"cosh(1)","3*sinh(1)","0","cosh(1)"});
    verify(entire("phi1",{"0","1","0","0","0","2","0","0","0"},3),
        {"1","1/2","1/3","0","1","1","0","0","1"});
    verify(entire("phi1",{"0"},1),{"1"});
    const Json phi2={{"action","mp_matrix_function"},{"rows",2},{"columns",2},{"digits",90},
        {"function_name","phi2"},{"entries",{"0","1","0","0"}}};
    verify(execute(phi2,PENTA_NUMERIC_OK,false,8'000'000),{"1/2","1/6","0","1/2"});
    const Json phi3={{"action","mp_matrix_function"},{"rows",2},{"columns",2},{"digits",90},
        {"function_name","phi3"},{"entries",{"0","1","0","0"}}};
    verify(execute(phi3,PENTA_NUMERIC_OK,false,8'000'000),{"1/6","1/24","0","1/6"});
    verify(entire("sin",{"1e-70","0","0","-1e-70"}),{"sin(1e-70)","0","0","-sin(1e-70)"});
    const Json noncommuting={{"action","mp_matrix_function"},{"rows",2},{"columns",2},{"digits",90},
        {"function_name","frechet_exp"},{"entries",{"0","1","0","0"}},{"direction",{"0","0","1","0"}}};
    verify(execute(noncommuting),{"1/2","1/6","1","1/2"});
    const auto derivative=[&](const std::string& name,const std::vector<std::string>& expected) {
        auto request=noncommuting;
        request["function_name"]="frechet_"+name;
        verify(execute(request,PENTA_NUMERIC_OK,false,8'000'000),expected);
    };
    derivative("sin",{"0","-1/6","1","0"});
    derivative("cos",{"-1/2","0","0","-1/2"});
    derivative("sinh",{"0","1/6","1","0"});
    derivative("cosh",{"1/2","0","0","1/2"});
    derivative("phi1",{"1/6","1/24","1/2","1/6"});
    derivative("phi2",{"1/24","1/120","1/6","1/24"});
    auto zeroDirection=noncommuting;
    zeroDirection["direction"]={"0","0","0","0"};
    verify(execute(zeroDirection),{"0","0","0","0"});
    auto diagonal=noncommuting;
    diagonal["entries"]={"1","0","0","2"};
    diagonal["direction"]={"3","4","5","6"};
    verify(execute(diagonal),{"3*exp(1)","4*(exp(2)-exp(1))","5*(exp(2)-exp(1))","6*exp(2)"});
    auto mixed=noncommuting;
    mixed["function_name"]="second_frechet_exp";
    mixed["direction"]={"0","1","0","0"};
    mixed["second_direction"]={"0","0","1","0"};
    verify(execute(mixed,PENTA_NUMERIC_OK,false,8'000'000),{"1/2","1/3","0","1/2"});
    std::swap(mixed["direction"],mixed["second_direction"]);
    verify(execute(mixed,PENTA_NUMERIC_OK,false,8'000'000),{"1/2","1/3","0","1/2"});
    const Json scalarMixed={{"action","mp_matrix_function"},{"rows",1},{"columns",1},{"digits",90},
        {"function_name","second_frechet_exp"},{"entries",{"1"}},{"direction",{"2"}},{"second_direction",{"3"}}};
    verify(execute(scalarMixed,PENTA_NUMERIC_OK,false,8'000'000),{"6*exp(1)"});
    mixed.erase("second_direction");
    execute(mixed,PENTA_NUMERIC_ARGUMENT);
    entire("frechet_exp",{"0"},1,90,PENTA_NUMERIC_ARGUMENT);
    entire("tan",{"0"},1,90,PENTA_NUMERIC_ARGUMENT);
    entire("sin",{"x"},1,90,PENTA_NUMERIC_ARGUMENT);
    entire("sin",{"0"},1,221,PENTA_NUMERIC_ARGUMENT);
    auto phi6=phi2;
    phi6["function_name"]="phi6";
    verify(execute(phi6,PENTA_NUMERIC_OK,false,20'000'000),{"1/720","1/5040","0","1/720"});
    auto mixedCos=noncommuting;
    mixedCos["function_name"]="second_frechet_cos";
    mixedCos["entries"]={"0","0","0","0"};
    mixedCos["second_direction"]={"0","1","0","0"};
    verify(execute(mixedCos,PENTA_NUMERIC_OK,false,20'000'000),{"-1/2","0","0","-1/2"});
    auto higher=scalarMixed;
    higher["function_name"]="third_frechet_sinh";
    higher["entries"]={"0"};
    higher["third_direction"]={"5"};
    verify(execute(higher,PENTA_NUMERIC_OK,false,20'000'000),{"30"});
    higher.erase("second_direction");
    execute(higher,PENTA_NUMERIC_ARGUMENT);
#ifdef PENTA_HAVE_MPC
    const auto complexVerify=[](const Json& report,const std::vector<std::string>& known) {
        check(report.at("verification")=="numerical_refinement_checked","Complex block refinement failed");
        auto errors=Json::array();
        for(std::size_t i=0;i<known.size();++i)
            errors.push_back("("+report.at("entries").at(i).get<std::string>()+")-("+known[i]+")");
        const auto residual=execute({{"action","evaluate_point"},{"domain","complex"},{"digits",130},
            {"bindings",Json::object()},{"entries",errors}});
        const auto numbers=execute({{"action","numeric"},{"domain","complex"},{"entries",residual.at("entries")}}).at("values");
        for(const auto& number:numbers)
            check(std::hypot(number[0].get<double>(),number[1].get<double>())<1e-86,
                  "Complex block exponential disagrees with the terminating nilpotent series");
    };
    Json complex={{"action","mp_matrix_exp"},{"domain","complex"},{"digits",90},{"rows",2},{"columns",2},
        {"entries",{"0","I","0","0"}}};
    complexVerify(execute(complex,PENTA_NUMERIC_OK,false,8'000'000),{"1","I","0","1"});
    complex["action"]="mp_matrix_function";
    complex["function_name"]="frechet_exp";
    complex["direction"]={"0","0","1","0"};
    complexVerify(execute(complex,PENTA_NUMERIC_OK,false,8'000'000),{"I/2","-1/6","1","I/2"});
    complex.erase("direction");
    complex["function_name"]="sin";
    complexVerify(execute(complex,PENTA_NUMERIC_OK,false,20'000'000),{"0","I","0","0"});
    complex["function_name"]="cosh";
    complexVerify(execute(complex,PENTA_NUMERIC_OK,false,20'000'000),{"1","0","0","1"});
    complex["function_name"]="phi3";
    complexVerify(execute(complex,PENTA_NUMERIC_OK,false,20'000'000),{"1/6","I/24","0","1/6"});

    complex["function_name"]="third_frechet_exp";
    complex["entries"]={"0","0","0","0"};
    complex["direction"]={"0","1","0","0"};
    complex["second_direction"]={"0","0","1","0"};
    complex["third_direction"]={"I","0","0","I"};
    const auto third=execute(complex,PENTA_NUMERIC_OK,false,20'000'000);
    check(third.at("derivative_order")==3,"The matrix workflow returned the wrong derivative order.");
    complexVerify(third,{"I/2","0","0","I/2"});
    std::swap(complex["direction"],complex["third_direction"]);
    complex["function_name"]="third_frechet_sin";
    complexVerify(execute(complex,PENTA_NUMERIC_OK,false,20'000'000),{"-I/2","0","0","-I/2"});

    complex["function_name"]="third_frechet_exp";
    complex["second_direction"]=complex["third_direction"]=complex["direction"];
    complexVerify(execute(complex,PENTA_NUMERIC_OK,false,20'000'000),{"-I","0","0","-I"});

    const std::size_t largerOrder=6;
    std::vector<std::string> sparse(largerOrder*largerOrder,"0"),expected(sparse);
    sparse[largerOrder-1]=expected[largerOrder-1]="2*I/7";
    for(std::size_t i=0;i<largerOrder;++i)expected[i*(largerOrder+1)]="1";
    Json large={{"action","mp_matrix_exp"},{"domain","complex"},{"digits",90},
        {"rows",largerOrder},{"columns",largerOrder},{"entries",sparse}};
    complexVerify(execute(large,PENTA_NUMERIC_OK,false,20'000'000),expected);
#endif
#endif
}

void precisionRounding() {
#ifdef PENTA_HAVE_MPFR
    const auto request=[](std::string mode, std::vector<std::string> expressions,
                          unsigned digits=2, std::string domain="real") {
        return Json{{"action","evaluate_point"},{"entries",std::move(expressions)},
            {"digits",digits},{"bindings",Json::object()},{"domain",std::move(domain)},
            {"rounding",std::move(mode)}};
    };
    const auto numeric=[](const Json& points, const char* domain="real") {
        return execute({{"action","numeric"},{"entries",points.at("entries")},{"domain",domain}}).at("values");
    };
    const std::vector<std::string> signedThirds={"1/3","-1/3"};
    auto lowerJob=std::async(std::launch::async,[&]{return execute(request("down",signedThirds));});
    auto upperJob=std::async(std::launch::async,[&]{return execute(request("up",signedThirds));});
    const auto down=lowerJob.get(),up=upperJob.get();
    const auto towardZero=execute(request("toward_zero",signedThirds));
    const auto nearest=execute(request("nearest_even",signedThirds));
    check(down.at("rounding")=="down"&&up.at("rounding")=="up"&&nearest.at("rounding")=="nearest_even",
          "point rounding policy did not round trip in the native response");
    check(numeric(down)==Json::array({170.0/512,-171.0/512})&&numeric(up)==Json::array({171.0/512,-170.0/512})&&
          numeric(towardZero)==Json::array({170.0/512,-170.0/512})&&numeric(nearest)==Json::array({171.0/512,-171.0/512}),
          "the signed exact thirds were rounded in the wrong directions");
    const auto fromStored=execute(request("up",{down.at("entries").at(0).get<std::string>()}));
    check(fromStored.at("entries")==Json::array({down.at("entries").at(0)}),
          "exact promotion of a stored dyadic changed that point");
    const auto fromBinary64=execute(request("up",{"approx(0.1)"},70));
    const auto fromDecimal=execute(request("up",{"0.1"},70));
    check(fromBinary64.at("input_approximate")==true&&fromDecimal.at("input_approximate")==false&&
          fromBinary64.at("entries")!=fromDecimal.at("entries"),"input precision provenance was lost");
    execute(request("bad_mode",signedThirds),PENTA_NUMERIC_ARGUMENT);

#ifdef PENTA_HAVE_MPC
    const auto complexDown=numeric(execute(request("down",{"(1/3)+(2/3)*I"},2,"complex")),"complex");
    const auto complexUp=numeric(execute(request("up",{"(1/3)+(2/3)*I"},2,"complex")),"complex");
    check(complexDown==Json::array({Json::array({170.0/512,170.0/256})})&&
          complexUp==Json::array({Json::array({171.0/512,171.0/256})}),
          "MPC did not honor the rounding direction on both coordinates");
#endif
#endif
}

void complexPrecision() {
    const auto invoke=[](const std::vector<std::string>& entries,unsigned digits=100) {
        return Json{{"action","evaluate_point"},{"domain","complex"},{"entries",entries},
            {"bindings",Json::object()},{"digits",digits}};
    };
#ifdef PENTA_HAVE_MPC
    const auto tested=execute(invoke({"(1+I)^2","sqrt(-4)","imagpart(log(-1))-pi",
        "realpart(1.23456789012345678901234567890123456789+I)",
        "realpart((1+1e-75*I)*conj(1+1e-75*I))-1"},200));
    check(tested.at("backend")=="mpc","Complex precision selected the wrong backend.");
    auto plain=execute({{"action","plain"},{"domain","complex"},{"entries",tested.at("entries")}}).at("plain");
    check(plain.at(2)=="0","The principal logarithm did not select +pi on the negative axis.");
    check(plain.at(3).get<std::string>().starts_with("1.23456789012345678901234567890123456789"),
        "Complex input lost coefficient digits before it reached MPC.");
    const auto defect=std::stod(plain.at(4).get<std::string>());
    check(std::abs(defect/1e-150-1)<1e-15,"Complex cancellation lost the 150th-order term.");
    auto graph=execute({{"action","graph_export"},{"domain","complex"},{"entries",tested.at("entries")}}).at("graph");
    const auto restored=execute({{"action","graph_import"},{"domain","complex"},{"graph",graph}});
    check(tested.at("entries")==restored.at("entries"),"Complex coefficients did not round-trip byte for byte.");
    const auto converted=execute({{"action","numeric"},{"domain","complex"},{"entries",restored.at("entries")}}).at("values");
    check(converted.at(0)==Json::array({0,2})&&converted.at(1)==Json::array({0,2}),
        "Complex multiplication or the principal square root is wrong.");
    execute(invoke({"1/(I-I)"}),PENTA_NUMERIC_DOMAIN);
    execute(invoke({"erf(I)"}),PENTA_NUMERIC_ARGUMENT);
#else
    execute(invoke({"1+I"}),4);
#endif
}

void elementaryFunctions() {
    const auto exact = execute({{"action","parse"},{"entries",
        {"sin(pi/6)","cos(pi)","sec(pi/3)","erfc(0)","floor(-1/3)","round(-3/2)"}}});
    check(exact.at("entries") == Json::array({"(1/2)","(-1)","2","1","(-1)","(-2)"}),
        "Elementary functions lost exact special values: "+exact.dump());
    const auto real = execute({{"action","numeric"},{"entries",
        {"cbrt(-27)","csc(pi/6)","asech(1/2)","log1p(1/2)","erf(1)","hypot(3,4)"}}}).at("values");
    check(close(real.at(0),-3) && close(real.at(1),2) && close(real.at(2),std::acosh(2.)) &&
        close(real.at(3),std::log1p(0.5)) && close(real.at(4),std::erf(1.)) && close(real.at(5),5),
        "Wrong elementary numerical values");
    execute({{"action","parse"},{"entries",{"tan(pi/2)"}}},PENTA_NUMERIC_DOMAIN);
    execute({{"action","parse"},{"entries",{"asech(-1)"}}},PENTA_NUMERIC_DOMAIN);
    const auto complex = execute({{"action","numeric"},{"domain","complex"},{"entries",
        {"sin(I)","conj(2+3*I)","realpart(I)"}}}).at("values");
    check(close(complex.at(0).at(1),std::sinh(1.)) && complex.at(1)==Json::array({2,-3}) &&
        complex.at(2)==Json::array({0,0}),
        "Wrong complex elementary values");
    const auto derivative = execute({{"action","jacobian"},{"domain","complex"},
        {"entries",{"asinh(z)","erfc(z)","log1p(z)"}},{"variables",{"z"}}});
    const auto values=execute({{"action","numeric"},{"domain","complex"},{"entries",derivative.at("entries")},
        {"conditions",derivative.at("conditions")},{"bindings",{{"z",0}}}}).at("values");
    check(close(values.at(0).at(0),1) && close(values.at(1).at(0),-2/std::sqrt(std::acos(-1.))) &&
        close(values.at(2).at(0),1),"Wrong symbolic derivatives of elementary functions");
    execute({{"action","numeric"},{"domain","complex"},{"entries",derivative.at("entries")},
        {"conditions",derivative.at("conditions")},{"bindings",{{"z",-2}}}},PENTA_NUMERIC_DOMAIN);
}

void naturalTypography() {
    const std::vector<std::string> inputs{
        "2*sqrt(2)*x*y", "-2*x/3", "(x+y)/(3*z^2)", "1-(x+y)",
        "(x-y)^2", "sin(x)+log(y)", "exp(2*x)", "approx(1e-12)", "2*approx(0.1)",
        "coord + ell_name", "x/(y*z)", "asin(x)"
    };
    const auto names=Json{{"coord","theta1"},{"ell_name","ell"}};
    const auto result=execute({{"action","latex"},{"entries",inputs},{"names",names}});
    const auto text=result.at("plain").get<std::vector<std::string>>();
    const auto tex=result.at("latex").get<std::vector<std::string>>();
    check(tex[0]=="2\\,\\sqrt{2}\\,x\\,y" && text[0]=="2\u2009\u221A2\u2009x\u2009y",
        "A scalar product did not typeset its radical and juxtaposed factors: "+tex[0]);
    check(tex[1]=="-\\frac{2\\,x}{3}", "Rational coefficients should use a single signed fraction: "+tex[1]);
    check(tex[2]=="\\frac{x + y}{3\\,z^{2}}" && text[2]=="(x + y) / (3\u2009z\u00B2)",
        "Quotient and power precedence changed: "+tex[2]);
    check(tex[3]=="1 - \\left(x + y\\right)" && text[3]=="1 \u2212 (x + y)",
        "Negation should act on the entire parenthesised sum: "+tex[3]);
    check(tex[4]=="\\left(x - y\\right)^{2}", "A power of a difference lost its group: "+tex[4]);
    check(tex[5].find("\\sin\\left(x\\right)")!=std::string::npos &&
          tex[5].find("\\log\\left(y\\right)")!=std::string::npos,
        "Named calculator functions should use standard operators: "+tex[5]);
    check(tex[6]=="\\mathrm{e}^{2\\,x}", "An exponential should display as a power of e: "+tex[6]);
    check(tex[7]=="\\widetilde{1\\times 10^{-12}}" && text[7]=="[\u2248 1\u00D710\u207B\u00B9\u00B2]",
        "Tiny approximate numbers should display in scientific notation: "+tex[7]);
    check(tex[8]=="2\\cdot \\widetilde{0.1}", "Adjacent numerical factors should be clearly separated: "+tex[8]);
    check(tex[9]=="\\theta_{1} + \\ell" && text[9]=="theta1 + ell",
        "Display-name typography should preserve the underlying identifiers: "+tex[9]);
    check(tex[10]=="\\frac{x}{y\\,z}", "A denominator product should stay below the fraction line: "+tex[10]);
    check(tex[11]=="\\operatorname{arcsin}\\left(x\\right)" && text[11]=="arcsin(x)",
        "Inverse trigonometric functions should use mathematical operator names: "+tex[11]);
    check(result.at("entries")==execute({{"action","parse"},{"entries",inputs}}).at("entries"),
        "Display formatting changed the canonical, executable symbolic expressions");
}

void guardsAndSubstitutions() {
    const auto cancelled = execute({{"action","simplify"},{"entries",{"x/x","sqrt(x*x)"}}});
    check(cancelled.at("entries") == Json::array({"1","abs(x)"}), "Real simplification changed the branch");
    check(cancelled.at("conditions") == Json::array({{{"relation","nonzero"},{"expression","x"}}}),
        "Cancellation lost the original domain exclusion");
    execute({{"action","numeric"},{"entries",cancelled.at("entries")},
        {"conditions",cancelled.at("conditions")},{"bindings",{{"x",0}}}}, PENTA_NUMERIC_DOMAIN);
    const auto valid = execute({{"action","numeric"},{"entries",cancelled.at("entries")},
        {"conditions",cancelled.at("conditions")},{"bindings",{{"x",-2}}}});
    check(valid.at("values") == Json::array({1,2}), "Wrong real square-root branch");
    const auto subs = execute({{"action","subs"},{"entries",{"x-y"}},
        {"substitutions",{{"x","y"},{"y","3"}}}});
    check(execute({{"action","numeric"},{"entries",subs.at("entries")},{"bindings",{{"y",5}}}})
        .at("values") == Json::array({2}), "Substitution cascaded between symbols");
    const auto complex = execute({{"action","numeric"},{"domain","complex"},{"entries",{"sqrt(-4)","I^2"}}});
    check(complex.at("values") == Json::array({Json::array({0,2}),Json::array({-1,0})}),
        "Complex principal square root or imaginary unit failed");
    const auto mixed = execute({{"action","numeric"},{"domain","complex"},{"entries",{"x+I"}},
        {"conditions",Json::array({{{"relation","positive"},{"expression","x"}}})},{"bindings",{{"x",3}}}});
    check(mixed.at("values") == Json::array({Json::array({3,1})}), "A mixed expression lost its real domain guard");
    execute({{"action","numeric"},{"entries",{"sqrt(-4)"}}}, PENTA_NUMERIC_DOMAIN);
    execute({{"action","parse"},{"entries",{"1"}}}, PENTA_NUMERIC_CANCELLED, true);
}

void consistentConjunctions() {
    const auto constraints = [](std::initializer_list<std::pair<std::string, std::string>> specifications) {
        Json result = Json::array();
        for (const auto& [relation, expression] : specifications)
            result.push_back({{"relation", relation}, {"expression", expression}});
        return result;
    };
    const auto simplifyUnder = [&](const Json& guards, std::string domain = "real") {
        return execute({{"action","simplify"},{"domain",std::move(domain)},
                        {"entries",{"sqrt(x^2)"}},{"conditions",guards}});
    };
    const auto positive = simplifyUnder(constraints({{"positive","2*x-1/3"}}));
    check(positive.at("entries") == Json::array({"x"}) && positive.at("conditions").size() == 1,
        "An exact positive bound should choose the positive square-root branch and remain enforceable");
    const auto nonpositive = simplifyUnder(constraints({{"nonpositive","x+1/2"}}));
    check(nonpositive.at("entries") == Json::array({"((-1)*x)"}),
        "An exact upper bound should choose the negated branch");
    check(execute({{"action","numeric"},{"entries",nonpositive.at("entries")},
                   {"conditions",nonpositive.at("conditions")},{"bindings",{{"x",-2}}}}).at("values")
          == Json::array({2}), "The negative principal square-root branch evaluated incorrectly");
    execute({{"action","numeric"},{"entries",nonpositive.at("entries")},
             {"conditions",nonpositive.at("conditions")},{"bindings",{{"x",2}}}}, PENTA_NUMERIC_DOMAIN);

    const auto contradictions = {
        constraints({{"nonnegative","x-1"},{"negative","3*x-3"}}),
        constraints({{"negative","3*x-3"},{"nonnegative","x-1"}}),
        constraints({{"nonnegative","x-1"},{"nonpositive","2*x-2"},{"nonzero","3*x-3"}}),
        constraints({{"nonzero","x"},{"zero","x"}}),
        constraints({{"zero","x"},{"nonzero","x"}}),
        constraints({{"positive","2*x*y"},{"negative","3*x*y"}}),
        constraints({{"negative","x^2"}})
    };
    for (const auto& conditions : contradictions)
        execute({{"action","parse"},{"entries",{"1"}},{"conditions",conditions}}, PENTA_NUMERIC_DOMAIN);

    const auto singleton = execute({{"action","zero"},{"entries",{"x-1","x"}},
        {"conditions",constraints({{"zero","2*x-2"}})}});
    check(singleton.at("status") == Json::array({"proved","disproved"}),
        "A closed affine singleton should prove exact zero and nonzero facts");
    check(singleton.at("conditions").size() == 2,
        "An equality guard should retain both sides for ordinary guard consumers");

    const auto complexNegative = simplifyUnder(constraints({{"negative","x+1"}}), "complex");
    check(complexNegative.at("entries") == nonpositive.at("entries"),
        "An explicit real bound must select the principal branch in a complex expression");
    const auto complexUnrestricted = simplifyUnder(Json::array(), "complex");
    check(complexUnrestricted.at("entries") != Json::array({"x"}) &&
          complexUnrestricted.at("entries") != nonpositive.at("entries"),
        "An unrestricted complex square root of a square was forced onto a real branch");
    const auto cut = constraints({{"branch","x"},{"branch","-x"}});
    check(execute({{"action","numeric"},{"domain","complex"},{"entries",{"1"}},
                   {"conditions",cut},{"bindings",{{"x",Json::array({0,1})}}}}).at("values") ==
          Json::array({Json::array({1,0})}), "A branch cut alone must leave nonreal values admissible");
    auto emptyRealCut = cut;
    emptyRealCut.push_back({{"relation","positive"},{"expression","x+2"}});
    execute({{"action","parse"},{"domain","complex"},{"entries",{"1"}},
             {"conditions",emptyRealCut}}, PENTA_NUMERIC_DOMAIN);
}

void substitutionKeepsReplacementConditions() {
    const auto replaced = execute({{"action","subs"},{"entries",{"x"}},
        {"substitutions",{{"x","x+2"}}},
        {"replacement_conditions",Json::array({{{"relation","positive"},{"expression","x"}}})}});
    check(replaced.at("conditions") ==
          Json::array({{{"relation","positive"},{"expression","x"}}}),
        "A condition originating in the replacement must not be substituted again");
    check(execute({{"action","numeric"},{"entries",replaced.at("entries")},
                  {"conditions",replaced.at("conditions")},{"bindings",{{"x",1}}}}).at("values") ==
          Json::array({3}), "A replacement should evaluate inside its original domain");
    execute({{"action","numeric"},{"entries",replaced.at("entries")},
             {"conditions",replaced.at("conditions")},{"bindings",{{"x",-1}}}}, PENTA_NUMERIC_DOMAIN);
}


void jacobianAndLinearSolve() {
    const auto jacobian = execute({{"action","jacobian"},{"entries",{"sin(x)*y","atan2(y,x)"}},
        {"variables",{"x","y"}}});
    check(jacobian.at("rows")==2 && jacobian.at("columns")==2, "Wrong Jacobian dimensions");
    const auto numbers = execute({{"action","numeric"},{"entries",jacobian.at("entries")},
        {"conditions",jacobian.at("conditions")},{"bindings",{{"x",1},{"y",2}}}}).at("values");
    check(close(numbers.at(0), 2*std::cos(1.0)) && close(numbers.at(1),std::sin(1.0)) &&
        close(numbers.at(2),-0.4) && close(numbers.at(3),0.2), "Wrong Jacobian entries or row ordering");
    execute({{"action","numeric"},{"entries",jacobian.at("entries")},
        {"conditions",jacobian.at("conditions")},{"bindings",{{"x",-1},{"y",0}}}}, PENTA_NUMERIC_DOMAIN);
    const auto linear = execute({{"action","linsolve"},{"rows",2},{"matrix",{"z","1","1","0"}},
        {"rhs",{"5","2"}}});
    check(linear.at("conditions").empty(), "Linear pivot introduced an unnecessary z != 0 exclusion");
    check(execute({{"action","numeric"},{"entries",linear.at("entries")},{"bindings",{{"z",0}}}})
        .at("values")==Json::array({2,5}), "Symbolic linear solve did not pivot");
    const auto status = execute({{"action","zero"},{"entries",{"(x+y)^2-x^2-2*x*y-y^2","x", "2"}}});
    check(status.at("status")==Json::array({"proved","unknown","disproved"}), "Unsound symbolic zero classification");
}
}

int main() {
    try {
        scalars();
        exactAlgebraicFunctionIdentities();
        precisionDomains();
        precisionRounding();
        multiprecisionMatrixExponential();
        reusableSymbolicConditions();
        rationalApproximation();
        exactMatrixText();
        exactGaussianScalars();
        complexPrecision();
        elementaryFunctions();
        naturalTypography();
        guardsAndSubstitutions();
        consistentConjunctions();
        substitutionKeepsReplacementConditions();
        jacobianAndLinearSolve();
        return 0;
    } catch(const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
