#include "symbolic_polynomials.hpp"

#include <nlohmann/json.hpp>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using Json = nlohmann::json;
using penta::symbolic::core::Error;
using penta::symbolic::core::ScalarContext;
using penta::symbolic::core::executePolynomials;

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

Json compute(const Json& entries, const std::vector<std::string>& variables = {"x","y"}) {
    ScalarContext context;
    return executePolynomials(context, {{"variables", variables}, {"entries", entries},
        {"rows", variables.size()}, {"columns", variables.size()}}, "metric_geometry").value();
}

bool zero(ScalarContext& context, const Json& expression, std::string_view expected = "0") {
    return context.zero(context.sub(context.parse(expression.get<std::string>()), context.parse(expected))) == "proved";
}

void flatMetrics() {
    ScalarContext context;
    const auto shear = compute({"1","2*y","2*y","1+4*y^2"});
    require(shear.at("flat")==true && shear.at("verification")=="exact_geometry_verified",
            "The pullback by a nonsingular nonlinear shear must be exactly flat.");
    require(zero(context,shear.at("determinant"),"1"), "The shear metric determinant must equal one.");
    const auto& connection = shear.at("matrices").at("connection").at("entries");
    require(zero(context,connection.at(3),"2"), "The shear metric connection omitted Gamma^x_yy.");
    const auto pseudo = compute({"0","1","0","1","0","0","0","0","1"},{"x","y","z"});
    require(zero(context,pseudo.at("determinant"),"-1") && pseudo.at("flat")==true,
            "An invertible constant indefinite non-diagonal metric must be accepted.");

    const auto line = compute({"1+x^2"},{"x"});
    require(line.at("flat")==true && line.at("dimension")==1,
            "The intrinsic curvature of a 1D metric is zero.");
}

void sphereAndDomain() {
    const auto sphere = compute({"4/(1+x^2+y^2)^2","0","0","4/(1+x^2+y^2)^2"});
    ScalarContext context;
    require(sphere.at("flat")==false && zero(context,sphere.at("scalar_curvature"),"2"),
            "The unit sphere must have exact scalar curvature two.");
    const auto difference = context.sub(context.parse(sphere.at("entries").at(0).get<std::string>()),
                                        context.parse("4/(1+x^2+y^2)^2"));
    const auto normalized = executePolynomials(context,
        {{"variables",{"x","y"}},{"entries",{context.source(difference)}},{"rows",1},{"columns",1}},
        "rational_field").value();
    require(normalized.at("entries").at(0)=="0",
            "Ricci curvature on the two-dimensional unit sphere equals the metric.");
    require(!zero(context,sphere.at("matrices").at("riemann").at("entries").at(5)),
            "The unit sphere's Riemann tensor must contain a nonzero component.");

    const auto polar = compute({"1","0","0","x^2"});
    require(polar.at("flat")==true && !polar.at("conditions").empty(),
            "Polar curvature must be flat on a domain that excludes the origin.");
    for (const auto& condition : polar.at("conditions"))
        context.condition(condition.at("relation").get<std::string>(),
                          context.parse(condition.at("expression").get<std::string>()));
    context.checkConditions({{"x",1},{"y",0}});
    bool rejected = false;
    try { context.checkConditions({{"x",0},{"y",0}}); }
    catch (const Error& error) { rejected = error.status == 2; }
    require(rejected, "The polar singularity must be retained even in identically zero components.");
}

void surfaceCharts() {
    const auto immersion=[](const Json& entries) {
        ScalarContext context;
        return executePolynomials(context,{{"variables",{"u","v"}},{"entries",entries}},
            "surface_geometry").value();
    };
    const auto paraboloid=immersion({"u","v","(u^2+v^2)/2"});
    ScalarContext context;
    const auto rationalEqual=[&](const Json& expression,std::string_view expected) {
        const auto difference=context.sub(context.parse(expression.get<std::string>()),context.parse(expected));
        const auto reduced=executePolynomials(context,
            {{"variables",{"u","v"}},{"entries",{context.source(difference)}},{"rows",1},{"columns",1}},
            "rational_field").value();
        return reduced.at("entries").at(0)=="0";
    };
    require(paraboloid["surface_status"]=="verified_on_regular_domain"&&
        rationalEqual(paraboloid["determinant"],"1+u^2+v^2")&&
        rationalEqual(paraboloid["gaussian_curvature"],"1/(1+u^2+v^2)^2"),
        "The paraboloid must have the exact Gram determinant and Gaussian curvature.");
    const auto& normal=paraboloid["matrices"]["normal"]["entries"];
    require(rationalEqual(normal[0],"-u")&&rationalEqual(normal[1],"-v")&&rationalEqual(normal[2],"1"),
        "The chart normal must follow the ordered tangent columns.");

    const auto sphere=immersion({"2*u/(1+u^2+v^2)","2*v/(1+u^2+v^2)","(u^2+v^2-1)/(1+u^2+v^2)"});
    require(rationalEqual(sphere["gaussian_curvature"],"1")&&rationalEqual(sphere["mean_curvature_squared"],"1")&&
        rationalEqual(sphere["matrices"]["mean_curvature_vector"]["entries"][0],"-2*u/(1+u^2+v^2)"),
        "Unit sphere must have Gaussian curvature one and inward mean curvature vector.");
    const auto polarPlane=immersion({"u^2-v^2","2*u*v","0"});
    require(!polarPlane["conditions"].empty()&&rationalEqual(polarPlane["gaussian_curvature"],"0"),
        "Source immersion failure at the origin must survive zero extrinsic curvature.");
    ScalarContext guarded;
    for(const auto& guard:polarPlane["conditions"])
        guarded.condition(guard.at("relation").get<std::string>(),guarded.parse(guard.at("expression").get<std::string>()));
    guarded.checkConditions({{"u",1},{"v",0}});
    bool rejected=false;
    try {guarded.checkConditions({{"u",0},{"v",0}});}
    catch(const Error& failure){rejected=failure.status==2;}
    require(rejected,"The immersion rank condition did not exclude the branch point.");
    const auto collapsed=immersion({"u","u^2","0"});
    require(collapsed["surface_status"]=="everywhere_singular"&&!collapsed.contains("entries"),
        "A map of rank one cannot materialize a regular surface tensor.");
}

void rationalCurves() {
    const auto curve=[](const Json& entries) {
        ScalarContext context;
        return executePolynomials(context,{{"variables",{"t"}},{"entries",entries}},"curve_geometry").value();
    };
    ScalarContext context;
    const auto circle=curve({"(1-t^2)/(1+t^2)","2*t/(1+t^2)","0"});
    require(circle.at("curve_status")=="verified_on_regular_domain"&&zero(context,circle.at("curvature_squared"),"1"),
            "The rational unit-circle chart must have curvature one.");
    const auto cusp=curve({"t^2","t^3","0"});
    ScalarContext guarded;
    for(const auto& guard:cusp.at("conditions"))
        guarded.condition(guard.at("relation").get<std::string>(),guarded.parse(guard.at("expression").get<std::string>()));
    guarded.checkConditions({{"t",1}});
    bool rejected=false;
    try {guarded.checkConditions({{"t",0}});}
    catch(const Error& failure){rejected=failure.status==2;}
    require(rejected,"The exact curve cusp at zero speed was not excluded.");
    const auto line=curve({"1/t","0","0"});
    require(zero(context,line.at("curvature_squared"))&&!line.at("conditions").empty(),
        "The straight line chart lost its source pole.");
    const auto constant=curve({"1","2","0"});
    require(constant.at("curve_status")=="everywhere_singular"&&!constant.contains("entries"),
            "A constant curve returned a regular chart.");
}


void chartAndCurveTransport() {
    ScalarContext context;
    Json entries = Json::array();
    for (std::size_t i = 0; i < 6; ++i)
        for (std::size_t j = 0; j < 6; ++j)
            entries.push_back(i!=j ? "0" : i==1 ? "x^2" : "1");
    Json request{{"variables",{"x","y","z","u","v","w"}},{"entries",entries},{"rows",6},{"columns",6},
        {"path",{"t","0","0","0","0","0"}},{"parameter","t"},
        {"chart",{"x","y+x^2","z","u","v","w"}},{"target",{"a","b","c","d","e","f"}},
        {"inverse",{"a","b-a^2","c","d","e","f"}}};
    const auto report=executePolynomials(context,request,"metric_geometry").value();
    const auto& matrices=report.at("matrices");
    const auto& path=matrices.at("transport_generator");
    require(report.at("dimension")==6 && report.at("flat")==true &&
            report.at("transport_verified")==1 && report.at("chart_inverse_verified")==1,
            "A six-coordinate metric, transport equation, or inverse certificate is missing.");
    require(zero(context,path.at("entries").at(7),"-1/t") &&
            zero(context,matrices.at("chart_metric").at("entries").at(1),"-2*a^3"),
            "Parallel transport or chart metric gave the wrong coefficient.");
    require(!path.at("conditions").empty() &&
            !matrices.at("chart_metric").at("conditions").empty(),
            "Domain exclusions must transfer to the curve and target chart.");
    auto automatic=request;
    automatic.erase("inverse");
    automatic["chart"][0]="1/x";
    automatic["chart"][1]="y+x*x";
    ScalarContext autoContext;
    const auto discovered=executePolynomials(autoContext,automatic,"metric_geometry").value();
    require(zero(autoContext,discovered["matrices"]["chart_inverse"]["entries"][0],"1/a") &&
            zero(autoContext,discovered["matrices"]["chart_inverse"]["entries"][1],"b-1/a^2"),
            "Triangular fractional-linear inversion did not produce its exact inverse.");
    const auto fails=[&](const Json& bad, int code) {
        ScalarContext isolated;
        try { (void)executePolynomials(isolated,bad,"metric_geometry"); }
        catch (const Error& error) { return error.status==code; }
        return false;
    };
    auto bad=request;
    bad["inverse"][1]="b+a^2";
    require(fails(bad,4),"An incompatible proposed inverse was accepted.");
    bad=request;
    bad["path"][0]="0";
    require(fails(bad,2),"A path confined to a singular metric locus was accepted.");
}

void rejectedInputs() {
    const auto rejects = [](const Json& entries,int status) {
        try { (void)compute(entries); }
        catch (const Error& error) { return error.status == status; }
        return false;
    };
    require(rejects({"1","x","y","1"},1), "A nonsymmetric tensor was accepted as a metric.");
    require(rejects({"1","x","x","x^2"},2), "A globally degenerate metric was accepted.");
    require(rejects({"1","0","0","z"},1), "An undeclared coordinate entered the exact rational field.");
    require(rejects({"1","0","0","sin(x)"},1), "A non-rational coefficient entered the rational metric path.");
}
}

int main() {
    try {
        flatMetrics();
        sphereAndDomain();
        surfaceCharts();
        rationalCurves();
        chartAndCurveTransport();
        rejectedInputs();
        std::cout << "Exact metric geometry, scalar curvature and singular chart conditions verified.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
