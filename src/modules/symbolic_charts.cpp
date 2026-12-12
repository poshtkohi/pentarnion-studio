#include "symbolic_charts.hpp"
#include "symbolic_polynomials.hpp"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <numeric>
#include <set>
#include <utility>

namespace penta::symbolic::core {
namespace {
using Json = nlohmann::json;
using Expressions = std::vector<Expr>;
using Symbols = std::vector<std::string>;
constexpr std::size_t maxDimension = 16;

void require(bool condition, const std::string& message) {
    if (!condition) throw Error(1, message);
}

struct Constraint {
    std::string relation;
    Expr expression;
    std::string reason;
};

struct Chart {
    std::string kind, time, radius, branch, metricEvidence, provenance;
    Symbols coordinates, inverseStates;
    Expressions forward, inverse, timeDerivative, direction;
    Matrix gram, jacobian;
    Expr determinant, radialScale;
    std::vector<Constraint> domain, singular, inverseDomain;
};

struct Model {
    Symbols states;
    std::string time;
    Expressions rhs;
};

void checkSymbols(ScalarContext& c, const Symbols& symbols, std::string_view role) {
    std::set<std::string> seen;
    for (const auto& s : symbols) {
        require(seen.insert(s).second && c.symbols(c.variable(s)).contains(s),
                "Invalid or duplicate " + std::string(role) + " symbol: " + s);
    }
}

Expressions parseExpressions(ScalarContext& c, const Json& values) {
    require(values.is_array() && values.size() <= maxDimension*maxDimension,
            "Symbolic coordinate data must be a bounded list of scalar expressions.");
    Expressions result;
    result.reserve(values.size());
    for (const auto& value : values) {
        if (value.is_number_float()) result.push_back(c.approximate(value.get<double>()));
        else if (value.is_number_integer()) result.push_back(c.rational(value.dump()));
        else result.push_back(c.parse(value.get<std::string>()));
    }
    return result;
}

Json sources(ScalarContext& c, const Expressions& values) {
    Json result = Json::array();
    for (const auto& value : values) result.push_back(c.source(value));
    return result;
}

Json sources(ScalarContext& c, const Matrix& matrix) {
    Json result = Json::array();
    for (const auto& row : matrix)
        for (const auto& value : row) result.push_back(c.source(value));
    return result;
}

Json constraintSources(ScalarContext& c, const std::vector<Constraint>& values) {
    Json result = Json::array();
    for (const auto& v : values)
        result.push_back({{"relation",v.relation},{"expression",c.source(v.expression)},{"reason",v.reason}});
    return result;
}

void addConstraint(ScalarContext& c, std::vector<Constraint>& list, std::string relation,
                   Expr expr, std::string reason, bool registerCondition = true) {
    require(relation == "nonzero" || relation == "positive" || relation == "nonnegative" || relation == "branch",
            "Chart constraints use a nonzero, positive, nonnegative or branch relation.");
    if (registerCondition) c.condition(relation, expr);
    const auto duplicate = [&](const Constraint& other) {
        return other.relation == relation && c.equal(other.expression, expr);
    };
    if (std::none_of(list.begin(), list.end(), duplicate))
        list.push_back({std::move(relation),std::move(expr),std::move(reason)});
}

void readDomain(ScalarContext& c, std::vector<Constraint>& list, const Json& values) {
    require(values.is_array() && values.size() <= 128, "A chart accepts at most 128 domain conditions.");
    for (const auto& value : values)
        addConstraint(c, list, value.at("relation").get<std::string>(),
                      c.parse(value.at("expression").get<std::string>()),
                      value.value("reason",std::string("User-declared chart domain.")));
}

std::vector<Condition> afterConditions(ScalarContext& c, std::size_t start) {
    const auto& all = c.conditions();
    return {all.begin() + static_cast<std::ptrdiff_t>(start), all.end()};
}

void captureConditions(ScalarContext& c, std::vector<Constraint>& list, std::size_t start,
                       const std::string& reason) {
    for (const auto& item : afterConditions(c, start))
        addConstraint(c, list, item.relation, item.expression, reason, false);
}

Expressions variables(ScalarContext& c, const Symbols& ids) {
    Expressions result;
    for (const auto& id : ids) result.push_back(c.variable(id));
    return result;
}

Expressions substituteAll(ScalarContext& c, const Expressions& values, const Substitutions& bindings) {
    Expressions result;
    for (const auto& value : values) result.push_back(c.substitute(value, bindings));
    return result;
}

Substitutions coordinateBindings(const Symbols& names, const Expressions& values) {
    require(names.size() == values.size(), "Symbolic coordinate widths do not agree.");
    Substitutions result;
    for (std::size_t i=0;i<names.size();++i) result.emplace(names[i],values[i]);
    return result;
}

Matrix jacobian(ScalarContext& c, const Expressions& values, const Symbols& vars) {
    Matrix result;
    for (const auto& value : values) {
        Expressions row;
        for (const auto& var : vars) row.push_back(c.simplify(c.diff(value,var)));
        result.push_back(std::move(row));
    }
    return result;
}

Expr dot(ScalarContext& c, const Expressions& left, const Expressions& right) {
    require(left.size() == right.size(), "Symbolic dot product widths do not agree.");
    auto sum = c.integer(0);
    for (std::size_t i=0;i<left.size();++i) sum = c.add(sum,c.mul(left[i],right[i]));
    return sum;
}

Expressions multiply(ScalarContext& c, const Matrix& matrix, const Expressions& vector) {
    Expressions out;
    for (const auto& row : matrix) out.push_back(dot(c,row,vector));
    return out;
}

Matrix identity(ScalarContext& c, std::size_t n) {
    Matrix result(n,Expressions(n,c.integer(0)));
    for (std::size_t i=0;i<n;++i) result[i][i]=c.integer(1);
    return result;
}

Matrix squareMatrix(const Expressions& flat, std::size_t n) {
    require(flat.size()==n*n, "The metric requires a full square Gram matrix in row-major order.");
    Matrix result;
    for (std::size_t i=0;i<n;++i)
        result.emplace_back(flat.begin()+static_cast<std::ptrdiff_t>(i*n),
                            flat.begin()+static_cast<std::ptrdiff_t>((i+1)*n));
    return result;
}

Expr sine(ScalarContext& c, const Expr& a) { return c.function("sin",{a}); }
Expr cosine(ScalarContext& c, const Expr& a) { return c.function("cos",{a}); }
Expr sqrt(ScalarContext& c, const Expr& a) { return c.function("sqrt",{a}); }

std::string proveMetric(ScalarContext& c, const Matrix& gram, const Symbols& coords,
                        const std::string& time, bool declaredSpd, std::vector<Constraint>& conditions) {
    bool allExact=true;
    const auto n=gram.size();
    const std::set<std::string> changing(coords.begin(),coords.end());
    for (std::size_t i=0;i<n;++i) for (std::size_t j=0;j<n;++j) {
        const auto& gij=gram[i][j];
        require(c.equal(gij,gram[j][i]) || c.isZero(c.simplify(c.sub(gij,gram[j][i]))),
                "A chart Gram matrix must be symmetric.");
        for (const auto& name:c.symbols(gij))
            require(!changing.contains(name) && name!=time,
                    "A radial chart Gram matrix must be constant in the chart coordinates and time.");
        allExact = allExact && c.exact(gij);
    }
    // LDL without interchanges applies to a positive definite Gram matrix.
    // Positive pivots are an exact Sylvester criterion, or explicit conditions
    // if they cannot be decided from fixed exact constants.
    ScalarContext proof(false,[&](std::size_t work) { c.tick(work); });
    Matrix lower=identity(c,n);
    Expressions diagonal(n,c.integer(0));
    bool declared=false;
    for (std::size_t j=0;j<n;++j) {
        auto d=gram[j][j];
        for (std::size_t k=0;k<j;++k)
            d=c.sub(d,c.mul(c.pow(lower[j][k],2),diagonal[k]));
        d=c.simplify(d);
        const auto sign=proof.sign(d);
        if (sign) require(*sign>0,"A radial chart requires a positive definite Gram matrix.");
        else if (!allExact && c.symbols(d).empty()) {
            const auto value=c.numeric(d);
            require(value.imag()==0.0 && value.real()>0.0 && std::isfinite(value.real()),
                    "A radial chart requires a positive definite Gram matrix.");
        } else {
            require(declaredSpd, "A symbolic Gram matrix requires an explicit assume_spd condition.");
            declared=true;
            addConstraint(c,conditions,"positive",d,
                          "Positive Gram pivot required by the declared SPD assumption.");
        }
        diagonal[j]=d;
        for (std::size_t i=j+1;i<n;++i) {
            auto x=gram[i][j];
            for (std::size_t k=0;k<j;++k)
                x=c.sub(x,c.mul(c.mul(lower[i][k],lower[j][k]),diagonal[k]));
            lower[i][j]=c.div(c.simplify(x),d);
        }
    }
    if (declared) return "declared-conditional";
    return allExact ? "proved-exact" : "numeric";
}

Symbols defaultNames(std::string_view kind, std::size_t n) {
    if (kind=="splitpolar5") return {"s","r1","phi1","r2","phi2"};
    if (kind=="hyperspherical5" || kind=="hyperspherical") {
        Symbols result{"r"};
        for (std::size_t i=1;i+1<n;++i) result.push_back("theta"+std::to_string(i));
        result.push_back("phi");
        return result;
    }
    Symbols result;
    for (std::size_t i=0;i<n;++i) result.push_back("q"+std::to_string(i));
    return result;
}

void angularBranch(ScalarContext& c, Chart& map, const Expr& angle) {
    addConstraint(c,map.domain,"positive",c.add(angle,c.pi()),"Azimuth above the open -pi branch endpoint.");
    addConstraint(c,map.domain,"positive",c.sub(c.pi(),angle),"Azimuth below the open pi branch endpoint.");
}

void polarRadius(ScalarContext& c, Chart& map, const Expr& radius, std::string reason) {
    addConstraint(c,map.domain,"positive",radius,reason);
    addConstraint(c,map.singular,"nonzero",radius,std::move(reason),false);
}

void hyperspherical(ScalarContext& c, Chart& map, const Expressions& q, bool assumeSpd) {
    const auto n=q.size();
    require(n>=2, "Hyperspherical coordinates require at least two components.");
    require(map.kind!="hyperspherical5" || n==5,"hyperspherical5 requires five ordered component states.");
    require(map.radius=="coefficient" || map.radius=="metric","Hyperspherical radius is coefficient or metric.");
    const auto& r=q.front();
    polarRadius(c,map,r,"Hyperspherical origin is outside the regular chart.");
    map.branch="0 < theta_j < pi, -pi < phi < pi";
    auto preceding=c.integer(1);
    auto determinant=c.pow(r,static_cast<int>(n-1));
    for (std::size_t j=1;j<n;++j) {
        const auto& angle=q[j];
        auto sin=sine(c,angle);
        const auto cos=cosine(c,angle);
        map.direction.push_back(c.mul(preceding,cos));
        preceding=c.mul(preceding,sin);
        if (j+1<n) {
            addConstraint(c,map.domain,"positive",angle,"Polar angle must be above zero.");
            addConstraint(c,map.domain,"positive",c.sub(c.pi(),angle),"Polar angle must be below pi.");
            addConstraint(c,map.singular,"nonzero",sin,"Hyperspherical angular pole.",false);
            determinant=c.mul(determinant,c.pow(sin,static_cast<int>(n-j-1)));
        } else {
            angularBranch(c,map,angle);
            map.direction.push_back(preceding);
        }
    }
    map.radialScale=c.integer(1);
    if (map.radius=="metric") {
        require(!map.gram.empty(),"Metric radius requires an explicit symmetric positive definite Gram matrix.");
        map.metricEvidence=proveMetric(c,map.gram,map.coordinates,map.time,assumeSpd,map.domain);
        const auto quadratic=dot(c,map.direction,multiply(c,map.gram,map.direction));
        addConstraint(c,map.domain,"positive",quadratic,"Gram norm of the radial direction must be positive.");
        map.radialScale=sqrt(c,quadratic);
        determinant=c.div(determinant,c.pow(map.radialScale,static_cast<int>(n)));
    }
    const auto rho=c.div(r,map.radialScale);
    for (const auto& direction : map.direction) map.forward.push_back(c.mul(rho,direction));
    map.determinant=determinant;
}

void splitPolar(ScalarContext& c, Chart& map, const Expressions& q) {
    require(q.size()==5,"splitpolar5 requires five ordered component states.");
    require(map.radius=="coefficient","Split-polar radii are coefficient-plane radii.");
    polarRadius(c,map,q[1],"First split-polar radius must be positive.");
    polarRadius(c,map,q[3],"Second split-polar radius must be positive.");
    angularBranch(c,map,q[2]);
    angularBranch(c,map,q[4]);
    map.branch="-pi < phi1, phi2 < pi";
    map.forward={q[0],c.mul(q[1],cosine(c,q[2])),c.mul(q[1],sine(c,q[2])),
                      c.mul(q[3],cosine(c,q[4])),c.mul(q[3],sine(c,q[4]))};
    map.determinant=c.mul(q[1],q[3]);
}

void deriveInverse(ScalarContext& c, Chart& map, const Json& settings) {
    if (map.inverseStates.empty()) return;
    const auto n=map.coordinates.size();
    require(map.inverseStates.size()==n,"Chart inverse source coordinates must have the same width.");
    checkSymbols(c,map.inverseStates,"inverse state");
    // Inverse-only restrictions belong to the source coordinate space. Keep
    // them out of the conditions applied while integrating in chart variables.
    ScalarContext inverseContext(false,[&](std::size_t work) { c.tick(work); });
    auto x=variables(inverseContext,map.inverseStates);
    auto& i=inverseContext;
    if (map.kind=="cartesian") map.inverse=x;
    else if (map.kind=="splitpolar5") {
        map.inverse.push_back(x[0]);
        for (std::size_t j:{1u,3u}) {
            auto q=i.add(i.pow(x[j],2),i.pow(x[j+1],2));
            addConstraint(i,map.inverseDomain,"positive",q,"Original point is on a split-polar axis.");
            map.inverse.push_back(sqrt(i,q));
            map.inverse.push_back(i.function("atan2",{x[j+1],x[j]}));
        }
    } else if (map.kind=="hyperspherical5" || map.kind=="hyperspherical") {
        Expressions tail(n,i.integer(0));
        tail.back()=i.pow(x.back(),2);
        for (std::size_t j=n-1;j>0;--j) tail[j-1]=i.add(i.pow(x[j-1],2),tail[j]);
        addConstraint(i,map.inverseDomain,"positive",tail[n-2],"Original point is at a hyperspherical angular pole.");
        auto squared=tail.front();
        if (map.radius=="metric") {
            Matrix gram;
            for (const auto& row:map.gram) {
                Expressions parsed;
                for (const auto& value:row) parsed.push_back(i.parse(c.source(value)));
                gram.push_back(std::move(parsed));
            }
            squared=dot(i,x,multiply(i,gram,x));
        }
        map.inverse.push_back(sqrt(i,squared));
        for (std::size_t j=0;j+2<n;++j) map.inverse.push_back(i.function("atan2",{sqrt(i,tail[j+1]),x[j]}));
        map.inverse.push_back(i.function("atan2",{x.back(),x[n-2]}));
    } else if (settings.contains("inverse")) map.inverse=parseExpressions(i,settings.at("inverse"));
    require(map.inverse.empty() || map.inverse.size()==n,"A supplied inverse must cover all chart coordinates.");
    if (settings.contains("inverse_domain")) readDomain(i,map.inverseDomain,settings.at("inverse_domain"));
    captureConditions(i,map.inverseDomain,0,"Condition of the local inverse.");
}

Chart readChart(ScalarContext& c, const Json& settings) {
    require(!c.complex(),"Coordinate ODE transformations require real scalar coordinates.");
    Chart map;
    map.kind=settings.value("kind",std::string("custom"));
    map.time=settings.value("time",std::string());
    map.radius=settings.value("radius",std::string("coefficient"));
    map.provenance=settings.value("provenance",std::string());
    map.coordinates=settings.value("coordinates",Symbols{});
    map.inverseStates=settings.value("states",Symbols{});
    const auto n=settings.value("dimension",map.coordinates.empty()?map.inverseStates.size():map.coordinates.size());
    require(n>=1 && n<=maxDimension,"A symbolic chart requires 1 to 16 ordered coordinates.");
    if (map.coordinates.empty()) map.coordinates=defaultNames(map.kind,n);
    require(map.coordinates.size()==n,"Chart coordinate count disagrees with its declared dimension.");
    checkSymbols(c,map.coordinates,"chart coordinate");
    if (!map.time.empty()) {
        checkSymbols(c,{map.time},"time");
        require(std::find(map.coordinates.begin(),map.coordinates.end(),map.time)==map.coordinates.end(),
                "The chart time symbol must be distinct from every chart coordinate.");
    }
    const auto initialConditions=c.conditions().size();
    if (settings.contains("gram") && !settings.at("gram").empty())
        map.gram=squareMatrix(parseExpressions(c,settings.at("gram")),n);
    if (settings.contains("domain")) readDomain(c,map.domain,settings.at("domain"));
    const auto q=variables(c,map.coordinates);
    if (map.kind=="cartesian") {
        map.forward=q;
        map.determinant=c.integer(1);
    } else if (map.kind=="hyperspherical5" || map.kind=="hyperspherical") {
        hyperspherical(c,map,q,settings.value("assume_spd",false));
    } else if (map.kind=="splitpolar5") {
        splitPolar(c,map,q);
    } else if (map.kind=="custom") {
        map.forward=parseExpressions(c,settings.at("forward"));
        require(map.forward.size()==n,
                "Coordinate rewriting requires a full-dimensional square chart. Rectangular maps require tangency analysis.");
        map.branch=settings.value("branch",std::string());
        // A composed or saved chart may request re-verification of a Gram
        // matrix. Derive the evidence again from the actual entries.
        if (!map.gram.empty() && !settings.value("metric_evidence",std::string{}).empty())
            map.metricEvidence=proveMetric(c,map.gram,map.coordinates,map.time,
                                           settings.value("assume_spd",false),map.domain);
    } else throw Error(1,"Unknown symbolic coordinate chart: "+map.kind);
    map.jacobian=jacobian(c,map.forward,map.coordinates);
    if (!map.determinant) {
        // Computing a determinant is a bounded optional inspection for larger
        // charts. The actual linear solve still checks every pivot.
        if (n<=6) map.determinant=c.determinant(map.jacobian);
        if (map.determinant) {
            map.determinant=c.simplify(map.determinant);
            require(c.zero(map.determinant)!="proved","The coordinate chart Jacobian is identically singular.");
            ScalarContext proof(false,[&](std::size_t work) { c.tick(work); });
            const auto sign=proof.sign(map.determinant);
            if (!sign || *sign==0) {
                addConstraint(c,map.singular,"nonzero",map.determinant,"The Jacobian determinant must not vanish.",false);
                addConstraint(c,map.domain,"nonzero",map.determinant,"Square chart Jacobian must be nonsingular.");
            }
        }
    }
    for (const auto& entry:map.forward)
        map.timeDerivative.push_back(map.time.empty()?c.integer(0):c.simplify(c.diff(entry,map.time)));
    captureConditions(c,map.domain,initialConditions,"Condition obtained while building the chart.");
    deriveInverse(c,map,settings);
    const auto requireScope=[&](const Expr& expression,const Symbols& allowed,const Symbols& excluded,
                                std::string_view direction) {
        const auto free=c.symbols(expression);
        for (const auto& id:excluded)
            require(!free.contains(id) || std::find(allowed.begin(),allowed.end(),id)!=allowed.end(),
                    "A "+std::string(direction)+" chart expression uses a coordinate from the opposite space: "+id);
    };
    for (const auto& expression:map.forward)
        requireScope(expression,map.coordinates,map.inverseStates,"forward");
    for (const auto& row:map.gram) for (const auto& expression:row)
        requireScope(expression,map.coordinates,map.inverseStates,"forward Gram");
    for (const auto& condition:map.domain)
        requireScope(condition.expression,map.coordinates,map.inverseStates,"forward domain");
    for (const auto& expression:map.inverse)
        requireScope(expression,map.inverseStates,map.coordinates,"inverse");
    for (const auto& condition:map.inverseDomain)
        requireScope(condition.expression,map.inverseStates,map.coordinates,"inverse domain");
    return map;
}

Json writeChart(ScalarContext& c, const Chart& map) {
    Json result={{"kind",map.kind},{"coordinates",map.coordinates},{"states",map.inverseStates},
        {"time",map.time},{"radius",map.radius},{"branch",map.branch},
        {"metric_evidence",map.metricEvidence},{"provenance",map.provenance},
        {"dimension",map.coordinates.size()},{"forward",sources(c,map.forward)},
        {"radial_scale",map.radialScale?c.source(map.radialScale):std::string()},
        {"inverse",sources(c,map.inverse)},{"gram",sources(c,map.gram)},
        {"domain",constraintSources(c,map.domain)},{"singular",constraintSources(c,map.singular)},
        {"inverse_domain",constraintSources(c,map.inverseDomain)},
        {"determinant",map.determinant?c.source(map.determinant):std::string()},
        {"jacobian",sources(c,map.jacobian)},{"time_derivative",sources(c,map.timeDerivative)},
        {"assume_spd",map.metricEvidence=="declared-conditional"}};
    return result;
}

Model readModel(ScalarContext& c, const Json& settings) {
    Model model;
    model.states=settings.at("states").get<Symbols>();
    model.time=settings.value("time",std::string());
    require(!model.states.empty() && model.states.size()<=maxDimension,"A symbolic ODE requires 1 to 16 ordered state coordinates.");
    checkSymbols(c,model.states,"ODE state");
    if (!model.time.empty()) {
        checkSymbols(c,{model.time},"ODE time");
        require(std::find(model.states.begin(),model.states.end(),model.time)==model.states.end(),
                "ODE states and time must be distinct.");
    }
    model.rhs=parseExpressions(c,settings.at("rhs"));
    require(model.rhs.size()==model.states.size(),"A symbolic ODE needs one scalar derivative for every state coordinate.");
    return model;
}

std::optional<Expr> radialMultiplier(ScalarContext& c,const Model& model) {
    const auto x=variables(c,model.states);
    const auto scale=c.simplify(c.diff(model.rhs.front(),model.states.front()));
    const auto free=c.symbols(scale);
    for (const auto& state:model.states)
        if (free.contains(state)) return std::nullopt;
    for (std::size_t j=0;j<x.size();++j)
        if (c.zero(c.sub(model.rhs[j],c.mul(scale,x[j])))!="proved") return std::nullopt;
    return scale;
}

Expressions solveSpherical(ScalarContext& c,const Chart& map,const Expressions& w) {
    const auto q=variables(c,map.coordinates);
    const auto n=q.size();
    const auto r=c.div(q[0],map.radialScale);
    // Projection of w onto each of the nested unit direction vectors. This
    // keeps the split into meridional/azimuthal tangent projections explicit.
    Expressions tail(n,c.integer(0)), answer(n,c.integer(0));
    tail[n-1]=w[n-1];
    for (std::size_t j=n-1;j>0;--j)
        tail[j-1]=c.add(c.mul(cosine(c,q[j]),w[j-1]),c.mul(sine(c,q[j]),tail[j]));
    answer[0]=map.radius=="metric"?
        c.div(dot(c,map.direction,multiply(c,map.gram,w)),map.radialScale):tail[0];
    auto scale=r;
    for (std::size_t j=1;j<n;++j) {
        auto sin=sine(c,q[j]),cos=cosine(c,q[j]);
        answer[j]=c.div(c.sub(c.mul(cos,tail[j]),c.mul(sin,w[j-1])),scale);
        if (j+1<n) scale=c.mul(scale,sin);
    }
    return answer;
}

Expressions solveSplitPolar(ScalarContext& c,const Chart& map,const Expressions& w) {
    const auto q=variables(c,map.coordinates);
    Expressions result{w[0]};
    for (std::size_t j:{1u,3u}) {
        auto sin=sine(c,q[j+1]),cos=cosine(c,q[j+1]);
        result.push_back(c.add(c.mul(cos,w[j]),c.mul(sin,w[j+1])));
        result.push_back(c.div(c.sub(c.mul(cos,w[j+1]),c.mul(sin,w[j])),q[j]));
    }
    return result;
}

Expressions simplifyAll(ScalarContext& c,const Expressions& expressions) {
    Expressions result;
    for (const auto& expression:expressions) result.push_back(c.simplify(expression));
    return result;
}

std::string verification(ScalarContext& c,const Expressions& residual,bool conditional) {
    bool unresolved=false;
    for (const auto& entry:residual) {
        const auto status=c.zero(entry);
        if (status=="disproved") return "disproved";
        if (status!="proved" || !c.exact(entry)) unresolved=true;
    }
    if (unresolved) return "unresolved";
    return conditional?"conditional":"proved";
}

Json transform(ScalarContext& c,const Json& request) {
    auto model=readModel(c,request);
    const auto modelConditions=c.conditions();
    c.clearConditions();
    auto map=readChart(c,request.at("chart"));
    const auto n=model.states.size();
    require(map.forward.size()==n,"ODE state width and coordinate chart width must agree.");
    if (!map.inverseStates.empty()) require(map.inverseStates==model.states,
        "The chart was constructed for a different set of ordered source coordinates.");
    if (!map.time.empty()) {
        require(!model.time.empty() && map.time==model.time,
                "A time-dependent chart must use the model's declared time symbol.");
    } else if (!model.time.empty()) {
        for (const auto& component:map.forward)
            require(!c.symbols(component).contains(model.time),
                    "Declare the shared time symbol in the time-dependent coordinate chart.");
    }
    for (const auto& q:map.coordinates)
        require(q!=model.time,"The model time cannot also be a spatial chart coordinate.");
    const auto replacement=coordinateBindings(model.states,map.forward);
    const auto startMappedConditions=c.conditions().size();
    for (const auto& condition:modelConditions)
        addConstraint(c,map.domain,condition.relation,c.substitute(condition.expression,replacement),
                      "Original ODE condition expressed in chart coordinates.");
    const auto mapped=substituteAll(c,model.rhs,replacement);
    captureConditions(c,map.domain,startMappedConditions,"Condition of the original field in chart coordinates.");
    Expressions rhs;
    for (std::size_t j=0;j<n;++j) rhs.push_back(c.sub(mapped[j],map.timeDerivative[j]));
    std::vector<Constraint> pivots;
    const auto previewConditions=c.conditions().size();
    const bool spherical=map.kind=="hyperspherical5" || map.kind=="hyperspherical";
    Expressions derivatives;
    // An isotropic linear scaling keeps the angular coordinates fixed in
    // both radial conventions. Testing the exact source identity first avoids
    // introducing large cancelling expressions for constant Gram matrices.
    auto scaling=spherical?radialMultiplier(c,model):std::nullopt;
    if (scaling) {
        derivatives.assign(n,c.integer(0));
        derivatives[0]=c.mul(*scaling,c.variable(map.coordinates[0]));
    } else if (spherical) derivatives=solveSpherical(c,map,rhs);
    else if (map.kind=="splitpolar5") derivatives=solveSplitPolar(c,map,rhs);
    else if (map.kind=="cartesian") derivatives=rhs;
    else {
        Matrix right;
        for (const auto& value:rhs) right.push_back({value});
        for (const auto& row:c.linearSolve(map.jacobian,std::move(right)))
            derivatives.push_back(row.front());
    }
    derivatives=simplifyAll(c,derivatives);
    captureConditions(c,pivots,previewConditions,
        map.kind=="custom"?"Additional pivot condition for this generic elimination branch.":
                            "Condition retained by the chart's analytic projection formulas.");

    Expr clockRate;
    const auto chartTime=request.value("transformed_time",std::string());
    std::vector<Constraint> clockConditions;
    if (request.contains("clock_rate")) {
        require(n<maxDimension && !model.time.empty() && !chartTime.empty(),
                "Time transformations require room for the physical-clock state and a distinct declared time.");
        checkSymbols(c,{chartTime},"transformed time");
        require(chartTime!=model.time &&
                std::find(map.coordinates.begin(),map.coordinates.end(),chartTime)==map.coordinates.end() &&
                std::find(model.states.begin(),model.states.end(),chartTime)==model.states.end(),
                "The transformed time must be distinct from the state coordinates and physical time.");

        const auto usesNewClock=[&](const Expressions& exprs) {
            return std::any_of(exprs.begin(),exprs.end(),
                               [&](const Expr& expr) { return c.symbols(expr).contains(chartTime); });
        };
        require(!usesNewClock(model.rhs) && !usesNewClock(map.forward) && !usesNewClock(map.inverse),
                "The transformed time must be a fresh symbol for the source model and chart.");
        for (const auto& condition:map.domain)
            require(!c.symbols(condition.expression).contains(chartTime),
                    "The transformed time must be distinct from symbols in the source domain.");
        for (const auto& condition:map.inverseDomain)
            require(!c.symbols(condition.expression).contains(chartTime),
                    "The transformed time must be distinct from symbols in the inverse domain.");
        const auto clockConditionStart=c.conditions().size();
        clockRate=parseExpressions(c,Json::array({request.at("clock_rate")})).front();
        const auto checkClockSymbols=[&](const Expr& expression) {
            const auto free=c.symbols(expression);
            require(!free.contains(chartTime),"The physical clock rate may depend on chart states and physical time.");
            for (const auto& id:model.states)
                require(!free.contains(id) || std::find(map.coordinates.begin(),map.coordinates.end(),id)!=map.coordinates.end(),
                        "The physical clock rate uses an original state coordinate outside the chart.");
        };
        checkClockSymbols(clockRate);
        readDomain(c,clockConditions,request.value("clock_conditions",Json::array()));
        for(const auto& condition:clockConditions)checkClockSymbols(condition.expression);
        const auto rateSign=c.sign(clockRate);
        if (rateSign) require(*rateSign>0,"The physical clock rate must be strictly positive on the regular domain.");
        else addConstraint(c,clockConditions,"positive",clockRate,"The clock must preserve physical time orientation.");
        captureConditions(c,clockConditions,clockConditionStart,"Condition of the physical clock rate.");
        for (std::size_t j=0;j<n;++j) {
            derivatives[j]=c.simplify(c.mul(clockRate,derivatives[j]));
            rhs[j]=c.simplify(c.mul(clockRate,rhs[j]));
        }
    } else require(chartTime.empty(),"A transformed time requires a clock rate.");

    const auto pushed=multiply(c,map.jacobian,derivatives);
    Expressions residual;
    for (std::size_t j=0;j<n;++j)
        residual.push_back(c.simplify(c.sub(pushed[j],rhs[j])));
    const auto status=verification(c,residual,!map.domain.empty() || !pivots.empty() || !clockConditions.empty());
    auto conditions=map.domain;
    for (const auto& pivot:pivots)
        addConstraint(c,conditions,pivot.relation,pivot.expression,pivot.reason,false);
    for (const auto& condition:clockConditions)
        addConstraint(c,conditions,condition.relation,condition.expression,condition.reason,false);
    captureConditions(c,conditions,0,"Condition of the transformed vector field.");
    auto states=map.coordinates;
    if (clockRate) {
        states.push_back(model.time);
        derivatives.push_back(clockRate);
        residual.push_back(c.integer(0));
    }
    Json result={{"states",states},{"time",clockRate?chartTime:model.time},{"rhs",sources(c,derivatives)},
        {"chart",writeChart(c,map)},{"pivot_conditions",constraintSources(c,pivots)},
        {"original_states",model.states},{"original_rhs",sources(c,model.rhs)},
        {"mapped_rhs",sources(c,mapped)},{"residual",sources(c,residual)},
        {"conditions",constraintSources(c,conditions)},{"verification",status}};
    if (clockRate) {
        result["physical_time"]=model.time;
        result["clock_rate"]=c.source(clockRate);
        result["time_orientation"]="positive_on_recorded_domain";
    }
    return result;
}


Json compactify(ScalarContext& c,const Json& request) {
    require(!c.complex() && !c.approximate(),
            "Directional compactification requires an exact real polynomial over Q.");
    const auto symbols=request.at("variables").get<Symbols>();
    require(symbols.size()==4,"Supply four symbols in order: original state, chart state, physical time and chart time.");
    checkSymbols(c,symbols,"compactification");
    const auto& xName=symbols[0];
    const auto& zName=symbols[1];
    const auto& tName=symbols[2];
    const auto& tauName=symbols[3];
    const auto direction=request.value("direction",1);
    require(direction==1 || direction==-1,"Choose direction +1 for positive infinity or -1 for negative infinity.");
    const auto& entries=request.at("entries");
    require(entries.is_array() && entries.size()==1,"Directional compactification expects one polynomial component.");
    const auto input=parseExpressions(c,entries).front();
    const auto modelConditions=c.conditions();

    auto ringRequest=request;
    ringRequest["variables"]={xName};
    const auto ring=executePolynomials(c,ringRequest,"polynomial_info").value();
    const auto& polynomial=ring.at("polynomials").at(0);
    const auto& terms=polynomial.at("terms");
    const auto degree=terms.empty()?0u:polynomial.at("total_degree").get<unsigned>();
    if (degree>16) throw Error(7,"Directional compactification supports autonomous polynomials of degree at most 16.");

    c.clearConditions();
    const auto x=c.variable(xName), z=c.variable(zName);
    const auto sign=c.integer(direction);
    const int clockPower=std::max(0,static_cast<int>(degree)-2);
    const auto rate=c.pow(z,clockPower);
    auto field=c.integer(0);
    for (const auto& term:terms) {
        const auto exponent=term.at("exponents").at(0).get<int>();
        const auto coefficient=c.rational(term.at("coefficient").get_ref<const std::string&>());
        const auto orientation=c.pow(sign,exponent+1);
        const auto power=c.pow(z,clockPower+2-exponent);
        field=c.sub(field,c.mul(c.mul(coefficient,orientation),power));
    }
    field=c.simplify(field);
    const auto boundary=c.substitute(field,{{zName,c.integer(0)}});
    const auto boundaryClock=c.substitute(rate,{{zName,c.integer(0)}});

    // The polynomial equations above are regular at z = 0. The inverse maps,
    // physical identity and model assumptions apply only to the open chart.
    const auto forward=c.div(sign,z);
    const auto inverse=c.div(sign,x);
    std::vector<Constraint> physicalDomain;
    addConstraint(c,physicalDomain,"positive",z,"Physical chart interior and positive clock.");
    for (const auto& assumption:modelConditions)
        addConstraint(c,physicalDomain,assumption.relation,c.substitute(assumption.expression,{{xName,forward}}),
                      "Original field condition pulled back to the open chart.");
    const auto jac=c.diff(forward,zName);
    const auto residual=c.simplify(c.sub(c.mul(jac,field),c.mul(rate,c.substitute(input,{{xName,forward}}))));
    const auto forwardOverlap=c.simplify(c.sub(c.substitute(inverse,{{xName,forward}}),z));
    const auto inverseOverlap=c.simplify(c.sub(c.substitute(forward,{{zName,inverse}}),x));
    const auto proved=verification(c,{residual,forwardOverlap,inverseOverlap},true)=="conditional";
    if (!proved) throw Error(4,"Could not verify the physical chart identity and inverse exactly.");

    const auto stableDomain=Json::array({{{"relation","nonnegative"},{"expression",c.source(z)},
                                          {"reason","Regular directional extension including the compactified boundary."}}});
    auto physicalTime=Json{{"outcome","initial_not_supplied"}};
    if (request.contains("initial")) {
        const auto initial=parseExpressions(c,request.at("initial"));
        require(initial.size()==1 && expressionGraph(c,initial.front()).at("kind")=="rational",
                "Supply one exact rational initial state for physical-clock reconstruction.");
        require(c.sign(initial.front())==direction,"The initial state must lie strictly on the selected directional ray.");
        const auto reciprocal=c.div(sign,initial.front());
        physicalTime={{"outcome","clock_ode_only"},{"initial_state",c.source(initial.front())},
                      {"initial_chart_state",c.source(reciprocal)},{"clock_initial","0"}};
        if (terms.size()==1 && modelConditions.empty()) {
            const auto coefficient=c.rational(terms.front().at("coefficient").get_ref<const std::string&>());
            const auto outward=c.mul(coefficient,c.pow(sign,static_cast<int>(degree)+1));
            if (c.sign(outward)==1) {
                if (degree<=1) {
                    physicalTime["outcome"]="infinite_physical_time";
                    physicalTime["evidence"]="exact_identity_checked";
                } else {
                    const auto derivativeExponent=static_cast<int>(degree)-1;
                    const auto denominator=c.mul(c.integer(derivativeExponent),
                        c.mul(coefficient,c.pow(initial.front(),derivativeExponent)));
                    physicalTime["outcome"]="finite_physical_time";
                    physicalTime["elapsed"]=c.source(c.div(c.integer(1),denominator));
                    physicalTime["evidence"]="exact_identity_checked";
                }
            } else physicalTime["outcome"]="outgoing_escape_not_established";
        }
    }
    auto names=Names{};
    if (request.contains("names")) names=request.at("names").get<Names>();
    const auto derivative=[&](const Expr& state,const Expr& rhs) {
        const auto tau=c.variable(tauName);
        return "\\frac{\\mathrm{d} "+c.latex(state,names)+"}{\\mathrm{d} "+c.latex(tau,names)
                +"}="+c.latex(rhs,names);
    };
    const auto tauLabel=c.plain(c.variable(tauName),names);
    const auto zLabel=c.plain(z,names);
    const auto tLabel=c.plain(c.variable(tName),names);
    auto text="d"+zLabel+"/d"+tauLabel+" = "+c.plain(field,names)+"\nd"+tLabel+"/d"+tauLabel+
        " = "+c.plain(rate,names)+"\nThe physical chart uses "+zLabel+" > 0. The regular extension includes "+zLabel+" = 0.";
    if (physicalTime.at("outcome")=="finite_physical_time") {
        const auto elapsed=c.parse(physicalTime.at("elapsed").get<std::string>());
        text+="\nExact elapsed physical time to infinity from the given initial state = "+c.plain(elapsed,names)+".";
    } else if (physicalTime.at("outcome")=="infinite_physical_time")
        text+="\nThe given trajectory reaches infinity only in infinite physical time.";
    return {{"execution","completed"},{"coverage","complete_for_declared_scope"},
        {"evidence","exact_identity_checked"},{"verification","exact_identity_checked"},
        {"coefficient_domain","Q"},{"representation","directional_polynomial_compactification"},
        {"entries",sources(c,{field,rate})},{"rows",2},{"columns",1},{"conditions",stableDomain},
        {"physical_conditions",constraintSources(c,physicalDomain)},
        {"states",{zName,tName}},{"time",tauName},{"physical_time",tName},
        {"chart",{{"direction",direction},{"forward",c.source(forward)},{"inverse",c.source(inverse)},
                  {"inverse_domain",Json::array({{{"relation","positive"},{"expression",c.source(c.mul(sign,x))}}})},
                  {"original_state",xName},{"chart_state",zName},{"clock_power",clockPower}}},
        {"boundary_rhs",sources(c,{boundary,boundaryClock})},
        {"physical_rhs_residual",c.source(residual)},
        {"inverse_composition_residuals",sources(c,{forwardOverlap,inverseOverlap})},
        {"time_reconstruction",std::move(physicalTime)},{"original_rhs",c.source(input)},
        {"text",text},{"latex","\\begin{aligned}"+derivative(z,field)+"\\\\"
                             +derivative(c.variable(tName),rate)+"\\end{aligned}"}};
}

#include "symbolic_directional_compactification.inc"

Json compose(ScalarContext& c,const Json& request) {
    // Each input chart owns its own coordinate scope. Use those recorded
    // domains to construct the forward and inverse compositions independently.
    c.clearConditions();
    const auto outer=readChart(c,request.at("outer"));
    c.clearConditions();
    const auto inner=readChart(c,request.at("inner"));
    c.clearConditions();
    require(outer.coordinates.size()==inner.forward.size(),"Composed charts need matching dimensions.");
    if (!inner.inverseStates.empty()) require(inner.inverseStates==outer.coordinates,
        "The inner chart's source order must match the outer chart coordinates.");
    require(outer.time.empty()||inner.time.empty()||outer.time==inner.time,
            "Composed time-dependent charts must share a time symbol.");
    const auto time=outer.time.empty()?inner.time:outer.time;
    const auto substitutions=coordinateBindings(outer.coordinates,inner.forward);
    Matrix gram;
    for (const auto& row:outer.gram) gram.push_back(substituteAll(c,row,substitutions));
    const auto forward=substituteAll(c,outer.forward,substitutions);
    auto domain=inner.domain;
    for (const auto& condition:outer.domain)
        addConstraint(c,domain,condition.relation,c.substitute(condition.expression,substitutions),
                      condition.reason);
    captureConditions(c,domain,0,"Condition introduced by the composed forward expression.");
    Json result={{"kind","custom"},{"coordinates",inner.coordinates},{"states",outer.inverseStates},
        {"time",time},{"gram",sources(c,gram)},{"provenance","Composition of "+outer.kind+" and "+inner.kind},
        {"forward",sources(c,forward)},{"domain",constraintSources(c,domain)},
        {"metric_evidence",outer.metricEvidence},{"assume_spd",outer.metricEvidence=="declared-conditional"}};
    if (!outer.inverse.empty()&&!inner.inverse.empty()) {
        ScalarContext inverse(false,[&](std::size_t work) { c.tick(work); });
        const auto replacements=coordinateBindings(inner.inverseStates,outer.inverse);
        result["inverse"]=sources(inverse,substituteAll(inverse,inner.inverse,replacements));
        auto inverseDomain=outer.inverseDomain;
        for (const auto& condition:inner.inverseDomain)
            addConstraint(inverse,inverseDomain,condition.relation,
                          inverse.substitute(condition.expression,replacements),condition.reason);
        captureConditions(inverse,inverseDomain,0,"Condition introduced by the composed inverse expression.");
        result["inverse_domain"]=constraintSources(inverse,inverseDomain);
    }
    c.clearConditions();
    return writeChart(c,readChart(c,result));
}

Json odeResidual(ScalarContext& c,const Json& request) {
    const auto model=readModel(c,request);
    const auto modelConditions=c.conditions();
    c.clearConditions();
    require(!model.time.empty(),"A trajectory residual requires an explicit time symbol.");
    const auto candidate=parseExpressions(c,request.at("candidate"));
    require(candidate.size()==model.states.size(),"Candidate trajectory width must match the ODE state width.");
    std::vector<Constraint> candidateDomain;
    if (request.contains("candidate_conditions")) readDomain(c,candidateDomain,request.at("candidate_conditions"));
    const auto assertCandidateScope=[&](const Expr& expression) {
        const auto names=c.symbols(expression);
        for (const auto& state:model.states)
            require(!names.contains(state),"Candidate trajectories and their conditions may use time and parameters, not state coordinates.");
    };
    for (const auto& component:candidate) assertCandidateScope(component);
    for (const auto& condition:candidateDomain) assertCandidateScope(condition.expression);
    for (const auto& condition:c.conditions()) assertCandidateScope(condition.expression);
    const auto replacement=coordinateBindings(model.states,candidate);
    for (const auto& condition:modelConditions)
        c.condition(condition.relation,c.substitute(condition.expression,replacement));
    const auto fields=substituteAll(c,model.rhs,replacement);
    Expressions residual;
    for (std::size_t j=0;j<candidate.size();++j)
        residual.push_back(c.simplify(c.sub(c.diff(candidate[j],model.time),fields[j])));
    const auto status=verification(c,residual,!c.conditions().empty());
    std::vector<Constraint> domain;
    captureConditions(c,domain,0,"Condition of the proposed trajectory or substituted vector field.");
    return {{"entries",sources(c,residual)},{"residual",sources(c,residual)},
            {"rows",residual.size()},{"columns",1},{"candidate",sources(c,candidate)},
            {"conditions",constraintSources(c,domain)},{"verification",status}};
}

Json chartMetric(ScalarContext& c,const Json& request) {
    c.clearConditions();
    const auto map=readChart(c,request.at("chart"));
    const auto n=map.coordinates.size();
    const Matrix gram=map.gram.empty()?identity(c,n):map.gram;
    Matrix transformed;
    for (std::size_t j=0;j<n;++j) {
        Expressions left;
        for (const auto& row:map.jacobian) left.push_back(row[j]);
        Expressions out;
        for (std::size_t k=0;k<n;++k) {
            Expressions right;
            for (const auto& row:map.jacobian) right.push_back(row[k]);
            out.push_back(c.simplify(dot(c,left,multiply(c,gram,right))));
        }
        transformed.push_back(std::move(out));
    }
    std::vector<Constraint> domain;
    captureConditions(c,domain,0,"Condition of the pulled-back metric.");
    return {{"rows",n},{"columns",n},{"entries",sources(c,transformed)},
            {"conditions",constraintSources(c,domain)},{"metric_evidence",map.metricEvidence}};
}

Bindings readBindings(const Json& map) {
    require(map.is_object() && map.size()<=128,"Numeric chart bindings must be a bounded object.");
    Bindings result;
    for (auto it=map.begin();it!=map.end();++it) {
        auto value=it->get<double>();
        require(std::isfinite(value),"Numeric chart bindings must be finite real scalars.");
        result.emplace(it.key(),value);
    }
    return result;
}

void requireNumericDomain(ScalarContext& c, const std::vector<Constraint>& restrictions,const Bindings& bindings) {
    for (const auto& d:restrictions) {
        const auto value=c.numeric(d.expression,bindings);
        const auto x=value.real();
        require(value.imag()==0 && std::isfinite(x),"Chart conditions must be finite and real.");
        if (d.relation=="positive" || d.relation=="branch" ? x<=0 : d.relation=="nonnegative" ? x<0 : x==0)
            throw Error(2,"Point is outside the regular chart: "+d.reason);
    }
}

std::vector<double> numeric(ScalarContext& c,const Expressions& values,const Bindings& bindings) {
    std::vector<double> result;
    for (const auto& item:values) {
        const auto value=c.numeric(item,bindings);
        require(value.imag()==0 && std::isfinite(value.real()),"A coordinate map must evaluate to finite real coefficients.");
        result.push_back(value.real());
    }
    return result;
}

Json chartEvaluate(ScalarContext& c,const Json& request) {
    c.clearConditions();
    const auto map=readChart(c,request.at("chart"));
    auto bindings=readBindings(request.value("bindings",Json::object()));
    auto values=request.at("point").get<std::vector<double>>();
    const bool inverse=request.value("inverse",false);
    const auto& symbols=inverse?map.inverseStates:map.coordinates;
    const auto& expressions=inverse?map.inverse:map.forward;
    require(!expressions.empty(),"This chart does not provide a local inverse.");
    require(values.size()==symbols.size(),"Numeric coordinate point width does not match its chart.");
    for (std::size_t j=0;j<symbols.size();++j) {
        require(std::isfinite(values[j]),"Chart points must have finite real coordinates.");
        bindings[symbols[j]]=values[j];
    }
    requireNumericDomain(c,inverse?map.inverseDomain:map.domain,bindings);
    auto result=numeric(c,expressions,bindings);
    if (inverse) {
        for (std::size_t j=0;j<map.coordinates.size();++j) bindings[map.coordinates[j]]=result[j];
        requireNumericDomain(c,map.domain,bindings);
    }
    return {{"values",result},{"branch",map.branch},{"direction",inverse?"inverse":"forward"}};
}
}

std::optional<nlohmann::json> executeCharts(ScalarContext& c,const nlohmann::json& request) {
    const auto op=request.value("op",request.value("operation",std::string()));
    if (op=="chart") return writeChart(c,readChart(c,request.contains("chart")?request.at("chart"):request));
    if (op=="transform") return transform(c,request);
    if (op=="compactify") return compactify(c,request);
    if (op=="compactify_directional") return compactifyDirectional(c,request);
    if (op=="compose") return compose(c,request);
    if (op=="ode_residual") return odeResidual(c,request);
    if (op=="chart_metric") return chartMetric(c,request);
    if (op=="chart_evaluate") return chartEvaluate(c,request);
    return std::nullopt;
}
}
