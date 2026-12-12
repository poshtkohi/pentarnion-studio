#include "symbolic_charts.hpp"
#include <nlohmann/json.hpp>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace penta::symbolic::core;
using Json=nlohmann::json;

void check(bool condition,const std::string& failure) {
    if (!condition) throw std::runtime_error(failure);
}

Json call(const Json& request) {
    ScalarContext c;
    return executeCharts(c,request).value();
}

void exact(const Json& observed,const std::vector<std::string>& expected) {
    const auto values=observed.get<std::vector<std::string>>();
    check(values.size()==expected.size(),"Wrong chart output width.");
    ScalarContext c;
    for(std::size_t j=0;j<values.size();++j) {
        const auto residual=c.sub(c.parse(values[j]),c.parse(expected[j]));
        check(c.zero(residual)=="proved","Component "+std::to_string(j)+": "+values[j]+" versus "+expected[j]);
    }
}

void close(double a,double b) {
    check(std::abs(a-b)<1e-11,"Independent numerical identity differs.");
}

Json chart(std::string kind, std::vector<std::string> q, std::vector<std::string> x,
           std::vector<std::string> forward={}) {
    return {{"kind",std::move(kind)},{"coordinates",std::move(q)},{"states",std::move(x)},{"forward",std::move(forward)}};
}

Json run(const Json& map,const std::vector<std::string>& x,const std::vector<std::string>& rhs) {
    return call({{"op","transform"},{"states",x},{"rhs",rhs},{"time","t"},{"chart",map}});
}

int main() {
    try {
        const std::vector<std::string> xy{"x","y"};
        auto cart=chart("cartesian",{"u","v"},xy);
        auto identityResult=run(cart,xy,{"x+y","x"});
        exact(identityResult["rhs"],{"u+v","u"});
        exact(identityResult["residual"],{"0","0"});
        check(identityResult["verification"]=="proved","Cartesian residual is an unconditional identity.");

        auto moving=chart("custom",{"u","v"},xy,{"u+2*t","v-3*t"});
        moving["time"]="t";
        auto movingResult=run(moving,xy,{"0","0"});
        exact(movingResult["rhs"],{"-2","3"});
        exact(movingResult["residual"],{"0","0"});
        check(movingResult["verification"]=="proved","A constant nonsingular Jacobian needs no branch condition.");
        bool missingTimeRejected=false;
        auto undeclaredMoving=moving;
        undeclaredMoving.erase("time");
        try { run(undeclaredMoving,xy,{"0","0"}); } catch (const Error&) { missingTimeRejected=true; }
        check(missingTimeRejected,"A moving chart must declare its time coordinate.");


        auto reparameterization=Json{{"op","transform"},{"states",xy},{"rhs",{"0","0"}},{"time","t"},
            {"chart",moving},{"clock_rate","u+t"},{"transformed_time","tau"}};
        const auto withPhysicalClock=call(reparameterization);
        exact(withPhysicalClock["rhs"],{"-2*(u+t)","3*(u+t)","u+t"});
        exact(withPhysicalClock["residual"],{"0","0","0"});
        check(withPhysicalClock["verification"]=="conditional" && withPhysicalClock["time"]=="tau" &&
              withPhysicalClock["states"]==Json::array({"u","v","t"}) && withPhysicalClock["physical_time"]=="t",
              "A moving chart must treat physical time as a state under the new clock.");
        bool clockCondition=false;
        for (const auto& condition:withPhysicalClock["conditions"])
            if (condition["relation"]=="positive" && condition["expression"]==withPhysicalClock["clock_rate"])
                clockCondition=true;
        check(clockCondition,"A state-dependent clock must retain its orientation condition.");
        for (const auto badRate:{"0","-1","x","tau"}) {
            auto invalid=reparameterization;
            invalid["clock_rate"]=badRate;
            bool rejected=false;
            try { (void)call(invalid); } catch (const Error&) { rejected=true; }
            check(rejected,"A physically invalid or ambiguous clock rate was accepted.");
        }

        auto scalarCompactification=Json{{"op","compactify"},{"entries",{"x^2"}},{"variables",{"x","z","t","tau"}},
                                         {"initial",{"2"}}};
        const auto finite=call(scalarCompactification);
        exact(finite["entries"],{"-1","1"});
        exact(finite["boundary_rhs"],{"-1","1"});
        exact(finite["inverse_composition_residuals"],{"0","0"});
        exact(Json::array({finite["physical_rhs_residual"],finite["time_reconstruction"]["elapsed"]}),{"0","1/2"});
        check(finite["time_reconstruction"]["outcome"]=="finite_physical_time" &&
              finite["physical_conditions"].at(0).at("relation")=="positive" &&
              finite["conditions"].at(0).at("relation")=="nonnegative",
              "Quadratic blowup must distinguish physical interior and regular boundary.");
        scalarCompactification["entries"]={"x"};
        const auto infinite=call(scalarCompactification);
        exact(infinite["entries"],{"-z","1"});
        exact(infinite["boundary_rhs"],{"0","1"});
        check(infinite["time_reconstruction"]["outcome"]=="infinite_physical_time",
              "Linear exponential escape reaches infinity only in infinite physical time.");

        scalarCompactification["entries"]={"x^3"};
        scalarCompactification["direction"]=-1;
        scalarCompactification["initial"]={"-2"};
        const auto negativeRay=call(scalarCompactification);
        exact(negativeRay["entries"],{"-1","z"});
        exact(negativeRay["boundary_rhs"],{"-1","0"});
        exact(Json::array({negativeRay["time_reconstruction"]["elapsed"]}),{"1/8"});

        scalarCompactification["entries"]={"x^4+x-1"};
        const auto regular=call(scalarCompactification);
        exact(regular["entries"],{"1-z^3-z^4","z^2"});
        exact(regular["boundary_rhs"],{"1","0"});
        check(regular["time_reconstruction"]["outcome"]=="clock_ode_only",
              "Regularization alone must not be described as a guaranteed escape.");

        for (const auto invalidEntry:{"x*t","1/x","approx(2)*x"}) {
            auto invalid=scalarCompactification;
            invalid["entries"]={invalidEntry};
            bool rejected=false;
            try { (void)call(invalid); } catch (const Error&) { rejected=true; }
            check(rejected,"Time-dependent, rational or approximate input was accepted as exact autonomous polynomial.");
        }

        auto logarithmicResult=run(cart,xy,{"log(x)","1/x"});
        bool retainsDomain=false;
        for (const auto& condition:logarithmicResult["chart"]["domain"]) {
            check(condition["expression"]!="x","Model conditions must use transformed coordinates.");
            if (condition["relation"]=="positive" && condition["expression"]=="u") retainsDomain=true;
        }
        check(retainsDomain,"The original field's logarithm domain must survive the change of coordinates.");

        auto affine=chart("custom",{"u","v"},xy,{"2*v+1","3*u+4*v"});
        auto affineResult=run(affine,xy,{"x+t","1-y"});
        exact(affineResult["rhs"],{"(-3*u-8*v-1-2*t)/3","v+(1+t)/2"});
        exact(affineResult["residual"],{"0","0"});
        exact(Json::array({affineResult["chart"]["determinant"]}),{"-6"});

        auto inner=chart("custom",{"a","b"},{"u","v"},{"a+t","b+4*t"});
        inner["time"]="t";
        auto composed=call({{"op","compose"},{"outer",affine},{"inner",inner}});
        auto sequential=run(inner,{"u","v"},affineResult["rhs"].get<std::vector<std::string>>());
        auto direct=run(composed,xy,{"x+t","1-y"});
        exact(direct["rhs"],sequential["rhs"].get<std::vector<std::string>>());
        exact(direct["residual"],{"0","0"});

        auto trajectory=call({{"op","ode_residual"},{"states",xy},{"time","t"},
            {"rhs",{"y","2"}},{"candidate",{"t^2","2*t"}}});
        exact(trajectory["residual"],{"0","0"});
        check(trajectory["verification"]=="proved","Expected an exact trajectory residual.");

        const auto scopedResidual=call({{"op","ode_residual"},{"states",{"x"}},{"time","t"},
            {"rhs",{"x/x"}},{"candidate",{"t"}}});
        exact(scopedResidual["entries"],{"0"});
        check(scopedResidual["verification"]=="conditional","A candidate with a substituted hole is only conditionally verified.");
        check(scopedResidual["conditions"].size()==1&&scopedResidual["conditions"][0]["relation"]=="nonzero"&&
              scopedResidual["conditions"][0]["expression"]=="t",
              "The model exclusion x!=0 must be substituted along x(t)=t.");
        ScalarContext guarded;
        for(const auto& restriction:scopedResidual["conditions"])
            guarded.condition(restriction["relation"].get<std::string>(),guarded.parse(restriction["expression"].get<std::string>()));
        bool outsideResidual=false;
        try { guarded.checkConditions({{"t",0},{"x",1}}); }
        catch (const Error& error) { outsideResidual=error.status==2; }
        check(outsideResidual,"An irrelevant state binding cannot hide a violation on the candidate trajectory.");

        const auto sqrtResidual=call({{"op","ode_residual"},{"states",{"x"}},{"time","t"},
            {"rhs",{"1/(2*x)"}},{"candidate",{"sqrt(t)"}}});
        exact(sqrtResidual["entries"],{"0"});
        check(sqrtResidual["verification"]=="conditional"&&sqrtResidual["conditions"].size()>=2,
              "Real square-root and differentiability restrictions survive a zero residual.");

        const auto approximateResidual=call({{"op","ode_residual"},{"states",{"x"}},{"time","t"},
            {"rhs",{"approx(1)"}},{"candidate",{"t"}}});
        check(approximateResidual["verification"]=="unresolved","An approximate residual cannot become an exact proof.");
        const auto wrongResidual=call({{"op","ode_residual"},{"states",{"x"}},{"time","t"},
            {"rhs",{"2"}},{"candidate",{"t"}}});
        check(wrongResidual["verification"]=="disproved","A known nonzero residual disproves a candidate.");
        const auto undecidedResidual=call({{"op","ode_residual"},{"states",{"x"}},{"time","t"},
            {"rhs",{"a"}},{"candidate",{"t"}}});
        check(undecidedResidual["verification"]=="unresolved","An unresolved parameter identity remains unresolved.");

        auto restricted=chart("custom",{"u"},{"x"},{"u"});
        restricted["domain"]=Json::array({{{"relation","nonzero"},{"expression","u-1"}}});
        const auto keptHole=call({{"op","chart"},{"chart",restricted}});
        const auto rejectsPoint=[&](const Json& map,double number,bool useInverse=false) {
            try { call({{"op","chart_evaluate"},{"chart",map},{"point",{number}},{"inverse",useInverse}}); }
            catch(const Error& error) { return error.status==2; }
            return false;
        };
        check(rejectsPoint(keptHole,1),"A pre-simplified custom forward map retains its canceled denominator exclusion.");

        auto positiveOuter=chart("custom",{"u"},{"x"},{"u"});
        positiveOuter["domain"]=Json::array({{{"relation","positive"},{"expression","u"}}});
        positiveOuter["inverse"]={"x"};
        positiveOuter["inverse_domain"]=Json::array({{{"relation","positive"},{"expression","x-2"}}});
        auto exponentialInner=chart("custom",{"v"},{"u"},{"exp(v)"});
        exponentialInner["inverse"]={"log(u)"};
        const auto composedExponential=call({{"op","compose"},{"outer",positiveOuter},{"inner",exponentialInner}});
        for(const auto& restriction:composedExponential["domain"]) {
            ScalarContext scope;
            const auto ids=scope.symbols(scope.parse(restriction["expression"].get<std::string>()));
            check(!ids.contains("u")&&!ids.contains("x"),"No intermediate or source coordinate survives in the forward composition.");
        }
        const auto transformedExponential=run(composedExponential,{"x"},{"x"});
        exact(transformedExponential["rhs"],{"1"});
        exact(transformedExponential["residual"],{"0"});
        for(const auto& restriction:transformedExponential["conditions"]) {
            ScalarContext scope;
            const auto ids=scope.symbols(scope.parse(restriction["expression"].get<std::string>()));
            check(!ids.contains("u")&&!ids.contains("x"),"No obsolete coordinate survives in an ODE transformation guard.");
        }
        check(!rejectsPoint(composedExponential,0)&&rejectsPoint(composedExponential,1,true),
              "Forward evaluation ignores inverse-only conditions, while inverse evaluation enforces them.");

        auto gramOuter=chart("custom",{"u"},{"x"},{"u"});
        gramOuter["gram"]={"1+(u-1)/(u-1)"};
        const auto gramChart=call({{"op","chart"},{"chart",gramOuter}});
        check(rejectsPoint(gramChart,1),"A canceled denominator in a supplied Gram entry remains a forward restriction.");
        const auto gramComposed=call({{"op","compose"},{"outer",gramChart},{"inner",exponentialInner}});
        check(rejectsPoint(gramComposed,0),"Composition pulls back the Gram exclusion as well.");

        auto nonlinear=chart("custom",{"u","v"},xy,{"exp(u)","v+u^2"});
        nonlinear["inverse"]={"log(x)","y-log(x)^2"};
        auto nonlinearResult=run(nonlinear,xy,{"x","2*y"});
        exact(nonlinearResult["rhs"],{"1","2*(v+u^2)-2*u"});
        exact(nonlinearResult["residual"],{"0","0"});
        const auto nonlinearPoint=call({{"op","chart_evaluate"},{"chart",nonlinear},{"point",{0.25,3.0}}});
        const auto nonlinearInverse=call({{"op","chart_evaluate"},{"chart",nonlinear},{"point",nonlinearPoint["values"]},{"inverse",true}});
        close(nonlinearInverse["values"][0].get<double>(),0.25);
        close(nonlinearInverse["values"][1].get<double>(),3.0);

        auto branch=chart("custom",{"u","v"},xy,{"a*u+v","u"});
        auto pivot=run(branch,xy,{"2","3"});
        exact(pivot["rhs"],{"3","2-3*a"});
        check(pivot["pivot_conditions"].empty(),"An available constant pivot must avoid unnecessary a != 0.");

        const std::vector<std::string> x{"s","x","y","z","w"};
        const std::vector<std::string> square{"s^2-x^2-y^2-z^2-w^2","2*s*x","2*s*y","2*s*z","2*s*w"};
        auto split=chart("splitpolar5",{"q0","r1","phi1","r2","phi2"},x);
        auto splitResult=run(split,x,square);
        exact(splitResult["rhs"],{"q0^2-r1^2-r2^2","2*q0*r1","0","2*q0*r2","0"});
        exact(splitResult["residual"],{"0","0","0","0","0"});
        check(splitResult["verification"]=="conditional","Split-polar identity must retain the chart domain.");

        auto spherical=chart("hyperspherical5",{"r","theta1","theta2","theta3","phi"},x);
        auto sphericalResult=run(spherical,x,square);
        exact(sphericalResult["rhs"],{"r^2*cos(theta1)","r*sin(theta1)","0","0","0"});
        exact(sphericalResult["residual"],{"0","0","0","0","0"});
        exact(Json::array({sphericalResult["chart"]["determinant"]}),
              {"r^4*sin(theta1)^3*sin(theta2)^2*sin(theta3)"});
        const auto expectDomainFailure=[&](const Json& map,std::vector<double> point) {
            bool failed=false;
            try { call({{"op","chart_evaluate"},{"chart",map},{"point",point}}); }
            catch (const Error& e) { failed=e.status==2; }
            check(failed,"An excluded chart point must report a domain error.");
        };
        expectDomainFailure(spherical,{0,1,1,1,1});
        expectDomainFailure(spherical,{1,0,1,1,1});
        expectDomainFailure(split,{1,0,1,1,1});
        expectDomainFailure(split,{1,1,1,0,1});

        auto coefficientScaling=run(spherical,x,{"a*s","a*x","a*y","a*z","a*w"});
        exact(coefficientScaling["rhs"],{"a*r","0","0","0","0"});
        exact(coefficientScaling["residual"],{"0","0","0","0","0"});

        auto metric=spherical;
        metric["radius"]="metric";
        metric["gram"]={2,1,0,0,0, 1,2,0,0,0, 0,0,1,0,0, 0,0,0,3,1, 0,0,0,1,2};
        auto metricResult=run(metric,x,{"a*s","a*x","a*y","a*z","a*w"});
        exact(metricResult["rhs"],{"a*r","0","0","0","0"});
        exact(metricResult["residual"],{"0","0","0","0","0"});
        check(metricResult["chart"]["metric_evidence"]=="proved-exact","Exact SPD Gram matrix should be proved.");
        // Independently construct the quadratic form and prove the identity
        // after multiplication by the positive Gram norm D of the direction.
        ScalarContext proof;
        std::vector<Expr> unit,phi;
        for (const auto& value:coefficientScaling["chart"]["forward"])
            unit.push_back(proof.substitute(proof.parse(value.get<std::string>()),{{"r",proof.integer(1)}}));
        for (const auto& value:metricResult["chart"]["forward"])
            phi.push_back(proof.parse(value.get<std::string>()));
        const auto quadratic=[&](const std::vector<Expr>& values) {
            auto sum=proof.integer(0);
            for (std::size_t i=0;i<values.size();++i)
                for (std::size_t j=0;j<values.size();++j)
                    sum=proof.add(sum,proof.mul(proof.integer(metric["gram"][i*values.size()+j].get<int>()),
                                                proof.mul(values[i],values[j])));
            return sum;
        };
        const auto squaredDirectionNorm=quadratic(unit);
        const auto normScale=proof.parse(metricResult["chart"]["radial_scale"].get<std::string>());
        check(proof.zero(proof.sub(proof.pow(normScale,2),squaredDirectionNorm))=="proved",
              "The squared scale must match the independently assembled Gram quadratic form.");
        const auto r=proof.variable("r");
        std::vector<Expr> scaledPhi;
        for (const auto& value:phi) scaledPhi.push_back(proof.mul(value,normScale));
        check(proof.zero(proof.sub(quadratic(scaledPhi),proof.mul(proof.pow(r,2),squaredDirectionNorm)))=="proved",
              "The metric radial map must prove its stated Gram norm on the positive branch.");

        const std::vector<double> point{2,.7,1.1,.9,-1.2};
        const auto forward=call({{"op","chart_evaluate"},{"chart",metric},{"point",point}});
        const auto coeff=forward["values"].get<std::vector<double>>();
        const double norm=2*coeff[0]*coeff[0]+2*coeff[0]*coeff[1]+2*coeff[1]*coeff[1]+
                          coeff[2]*coeff[2]+3*coeff[3]*coeff[3]+2*coeff[3]*coeff[4]+2*coeff[4]*coeff[4];
        close(norm,point[0]*point[0]);
        const auto inverse=call({{"op","chart_evaluate"},{"chart",metric},{"point",coeff},{"inverse",true}});
        const auto recovered=inverse["values"].get<std::vector<double>>();
        for (std::size_t j=0;j<point.size();++j) close(recovered[j],point[j]);

        auto coefficientGram=chart("hyperspherical",{"r","phi"},xy);
        coefficientGram["gram"]={2,1,1,3};
        const auto pullback=call({{"op","chart_metric"},{"chart",coefficientGram}});
        const Bindings radialPoint{{"r",2.0},{"phi",0.0}};
        const std::vector<double> expectedPullback{2.0,2.0,2.0,12.0};
        for (std::size_t k=0;k<expectedPullback.size();++k)
            close(proof.numeric(proof.parse(pullback["entries"][k].get<std::string>()),radialPoint).real(),expectedPullback[k]);

        auto approximateMetric=chart("hyperspherical",{"r","phi"},xy);
        approximateMetric["radius"]="metric";
        approximateMetric["gram"]={2.0,0.25,0.25,1.0};
        auto approximateChart=call({{"op","chart"},{"chart",approximateMetric}});
        check(approximateChart["metric_evidence"]=="numeric","Floating-point SPD checks must stay numeric.");
        auto assumedMetric=approximateMetric;
        assumedMetric["gram"]={"a","0","0","1"};
        assumedMetric["domain"]=Json::array({{{"relation","positive"},{"expression","a"}}});
        assumedMetric["assume_spd"]=true;
        auto assumedChart=call({{"op","chart"},{"chart",assumedMetric}});
        check(assumedChart["metric_evidence"]=="declared-conditional",
              "User-declared SPD conditions must be retained and distinguished from proofs.");

        auto indefinite=metric;
        indefinite["gram"][0]=-2;
        bool rejected=false;
        try { call({{"op","chart"},{"chart",indefinite}}); } catch (const Error&) { rejected=true; }
        check(rejected,"An indefinite metric must not enter this radial chart.");
        std::cout<<"Symbolic chart analytic, domain, metric and composition tests passed.\n";
    } catch(const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
