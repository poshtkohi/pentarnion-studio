#define PENTA_NUMERIC_MODULE_BUILD
#include "cas_api.h"
#include "symbolic_charts.hpp"
#include "symbolic_core.hpp"
#include "symbolic_polynomials.hpp"
#include "symbolic_structure.hpp"
#include "symbolic_forms.hpp"
#include "symbolic_flint.hpp"
#include "symbolic_quadratic_field.hpp"
#include "symbolic_algebraic_field.hpp"
#include "symbolic_rational_approximation.hpp"
#include "symbolic_modular_matrix.hpp"
#include "symbolic_predicates.hpp"
#include "symbolic_hermite_form.hpp"
#include "symbolic_smith_form.hpp"
#include "symbolic_rational_canonical.hpp"
#include "symbolic_exact_matrix_source.hpp"
#include "symbolic_gauss_series.hpp"
#include "symbolic_mp_matrix_functions.hpp"
#include "symbolic_hypergeometric_series.hpp"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>

namespace penta::symbolic::core {
namespace {
using Json = nlohmann::json;

void report(char* output, std::uint64_t capacity, std::string_view message) noexcept {
    if (!output || !capacity) return;
    const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(message.size(), capacity-1));
    std::memcpy(output, message.data(), count);
    output[count] = 0;
}

class Budget {
public:
    Budget(const penta_cas_host_v1& host, std::uint64_t remaining)
        : host_(host), remaining_(remaining) {}
    void charge(std::size_t nodes) {
        if (nodes > remaining_) throw Error(7, "Symbolic workflow exceeded its work allowance.");
        remaining_ -= nodes;
        pending_ += nodes;
        if (pending_ >= 256) flush();
    }
    void flush() {
        if (host_.cancelled && host_.cancelled(host_.context))
            throw Error(PENTA_NUMERIC_CANCELLED, "Symbolic workflow cancelled.");
        if (pending_ && host_.charge) {
            char error[1024]{};
            if (host_.charge(host_.context, pending_, error, sizeof(error)))
                throw Error(7, error[0] ? error : "Symbolic workflow exceeded the host work allowance.");
        }
        pending_ = 0;
    }
private:
    const penta_cas_host_v1& host_;
    std::uint64_t remaining_, pending_ = 0;
};

Expr expression(ScalarContext& c, const Json& value) {
    if (value.is_number_float()) return c.approximate(value.get<double>());
    if (value.is_number_integer() || value.is_number_unsigned()) return c.rational(value.dump());
    if (!value.is_string()) throw Error(1, "Symbolic scalar operands must be source strings or numeric literals.");
    return c.parse(value.get_ref<const std::string&>());
}

std::vector<Expr> expressions(ScalarContext& c, const Json& values) {
    if (!values.is_array() || values.empty() || values.size()>4096)
        throw Error(1, "Symbolic operations need 1..4096 scalar entries.");
    std::vector<Expr> result;
    result.reserve(values.size());
    for (const auto& item : values) result.push_back(expression(c,item));
    return result;
}

void readConditions(ScalarContext& c, const Json& values) {
    if (!values.is_array() || values.size()>1024) throw Error(1, "Invalid symbolic condition collection.");
    for (const auto& item : values)
        c.condition(item.at("relation").get<std::string>(),expression(c,item.at("expression")));
}

Json conditions(ScalarContext& c) {
    Json result=Json::array();
    for (const auto& item : c.conditions())
        result.push_back({{"relation",item.relation},{"expression",c.source(item.expression)}});
    return result;
}

Json sources(ScalarContext& c, const std::vector<Expr>& values) {
    Json result=Json::array();
    std::size_t bytes=0;
    for (const auto& item : values) {
        auto text=c.source(item);
        bytes+=text.size();
        if (bytes>4*1024*1024) throw Error(7, "Symbolic output exceeds 4 MiB.");
        result.push_back(std::move(text));
    }
    return result;
}

Matrix matrix(ScalarContext& c, const Json& values, std::size_t rows, std::size_t columns) {
    if (rows==0 || columns==0 || rows>16 || columns>16 || !values.is_array() || values.size()!=rows*columns)
        throw Error(1, "Invalid symbolic matrix dimensions or number of entries.");
    Matrix result(rows);
    for (std::size_t row=0; row<rows; ++row) {
        result[row].reserve(columns);
        for (std::size_t column=0; column<columns; ++column)
            result[row].push_back(expression(c,values.at(row*columns+column)));
    }
    return result;
}

Bindings readBindings(ScalarContext& c, const Json& data) {
    if (!data.is_object() || data.size()>4096) throw Error(1, "Invalid numerical symbolic binding collection.");
    Bindings result;
    for (const auto& [name, raw] : data.items()) {
        c.variable(name);
        const auto value = raw.is_number() ? std::complex<double>{raw.get<double>(),0} :
            raw.is_array() && raw.size()==2 ? std::complex<double>{raw[0].get<double>(),raw[1].get<double>()} :
            throw Error(1, "A numerical symbolic binding needs a real or a real/imaginary pair.");
        if (!std::isfinite(value.real()) || !std::isfinite(value.imag()) || (!c.complex() && value.imag()!=0))
            throw Error(2, "A numerical binding leaves the declared symbolic domain: "+name);
        result.emplace(name,value);
    }
    return result;
}

Json execute(ScalarContext& c, const Json& request, std::string action) {
    const bool runtimePoint=action=="evaluate_point"&&request.value("runtime_operators",false);
    if(runtimePoint)c.allowRuntimePointOperators();
    if (auto result=executePredicates(c,request,action)) return std::move(*result);
    if (request.contains("conditions")) readConditions(c,request.at("conditions"));
    if (action=="chart" || action=="transform" || action=="compose" || action=="ode_residual" ||
        action=="chart_metric" || action=="chart_evaluate" || action=="compactify" || action=="compactify_directional") {
        if (request.value("op",std::string{})==action || request.value("operation",std::string{})==action) {
            if (auto chart=executeCharts(c,request)) return std::move(*chart);
        } else {
            auto adapted=request;
            adapted["op"]=action;
            if (auto chart=executeCharts(c,adapted)) return std::move(*chart);
        }
        throw Error(4, "Symbolic chart operation dropped by the dispatcher.");
    }
    if (action=="multilinear_words") return executeMultilinearWords(c,request);
    if (action=="algebra_structure") return executeAlgebraStructure(c,request);
    if (action=="directional") return executeDirectional(c,request);
    if (action=="euler_lagrange") return executeEulerLagrange(c,request);
    if(action=="exterior"||action=="wedge"||action=="interior"||action=="lie")
        return executeExteriorForm(c,request);
    if (auto flint=executeFlint(c,request,action)) return std::move(*flint);
    if (action=="hermite_form") return hermite::execute(c,request);
    if (action=="smith_form") return smith::execute(c,request);
    if (action=="rational_canonical") return rational_canonical::execute(c,request);
    if (action=="modular_matrix") return modular_matrix::execute(c,request);
    if (auto algebraic=executeAlgebraicField(c,request,action)) return std::move(*algebraic);
    if (action=="gauss_series") return gauss_series::execute(c,request);
    if (action=="hypergeometric_series") return hypergeometric_series::execute(c,request);
    if (auto quadratic=executeQuadraticField(c,request,action)) return std::move(*quadratic);
    if (auto polynomial=executePolynomials(c,request,action)) return std::move(*polynomial);
    if (action=="graph_import") {
        for(const auto& guard:request.value("graph_conditions",Json::array())) {
            auto relation=guard.at("relation").get<std::string>();
            const auto& expression=guard.at("expression");
            if(relation!="true") {
                if(relation!="nonnegative"&&relation!="nonzero"&&relation!="positive"&&relation!="branch")
                    throw Error(1,"The native engine cannot enforce this provider condition.");
                c.condition(relation,fromExpressionGraph(c,expression));
                continue;
            }
            if(expression.value("kind",std::string{})=="constant"&&expression.value("name",std::string{})=="true")
                continue;
            if(expression.value("kind",std::string{})!="call"||expression.at("args").size()!=2)
                throw Error(1,"The native engine cannot enforce this provider condition.");
            const auto name=expression.at("name").get<std::string>();
            auto a=fromExpressionGraph(c,expression.at("args").at(0));
            auto b=fromExpressionGraph(c,expression.at("args").at(1));
            if(name=="lt"||name=="le")std::swap(a,b);
            if(name=="gt"||name=="lt")relation="positive";
            else if(name=="ge"||name=="le")relation="nonnegative";
            else if(name=="ne")relation="nonzero";
            else throw Error(1,"The native engine cannot enforce this provider condition.");
            c.condition(relation,c.sub(a,b));
        }
        std::vector<Expr> values;
        const auto& list=request.at("graph");
        if(!list.is_array()||list.size()>4096)throw Error(1,"Invalid provider graph array.");
        for(const auto& node:list)values.push_back(fromExpressionGraph(c,node));
        return {{"entries",sources(c,values)}};
    }
    if (action=="mp_svd") {
        const auto rows=request.at("rows").get<std::size_t>();
        const auto columns=request.at("columns").get<std::size_t>();
        return c.factorMpSvd(matrix(c,request.at("entries"),rows,columns),request.at("digits").get<unsigned>());
    }
    if(action=="mp_least_squares") {
        const auto rows=request.at("rows").get<std::size_t>();
        const auto columns=request.at("columns").get<std::size_t>();
        const auto width=request.at("rhs_columns").get<std::size_t>();
        return c.solveMpLeastSquares(matrix(c,request.at("entries"),rows,columns),
            matrix(c,request.at("rhs"),rows,width),request.at("digits").get<unsigned>());
    }
    if (action=="mp_qr") {
        const auto rows=request.at("rows").get<std::size_t>();
        const auto columns=request.at("columns").get<std::size_t>();
        return c.factorMpQr(matrix(c,request.at("entries"),rows,columns),request.at("digits").get<unsigned>());
    }
    if(action=="mp_matrix_function") {
        const auto rows=request.at("rows").get<std::size_t>();
        const auto columns=request.at("columns").get<std::size_t>();
        const auto input=matrix(c,request.at("entries"),rows,columns);
        std::vector<Matrix> directions;
        std::size_t index=0;
        for(const auto* key:{"direction","second_direction","third_direction"}) {
            if(request.contains(key)) {
                if(directions.size()!=index)throw Error(1,"Fréchet directions must be supplied in order.");
                directions.push_back(matrix(c,request.at(key),rows,columns));
            }
            ++index;
        }
        const auto digits=request.at("digits").get<unsigned>();
        const auto name=request.at("function_name").get<std::string>();
        return entireMpMatrix(c,input,digits,name,directions);
    }
    if (action=="mp_matrix_exp") {
        const auto rows=request.at("rows").get<std::size_t>();
        const auto columns=request.at("columns").get<std::size_t>();
        const auto input=matrix(c,request.at("entries"),rows,columns);
        const auto digits=request.at("digits").get<unsigned>();
        return c.complex()?c.expMpComplexMatrix(input,digits):c.expMpMatrix(input,digits);
    }
    if (action=="mp_eigen_symmetric") {
        const auto rows=request.at("rows").get<std::size_t>();
        const auto columns=request.at("columns").get<std::size_t>();
        return c.solveMpSymmetricEigen(matrix(c,request.at("entries"),rows,columns),request.at("digits").get<unsigned>());
    }
    if(action=="precision_tensor_symmetry") {
        const auto values=c.precisionTensorSymmetry(expressions(c,request.at("entries")),
            request.at("shape").get<std::vector<std::size_t>>(),
            request.at("first_axis").get<std::size_t>(),request.at("second_axis").get<std::size_t>(),
            request.value("alternating",false),request.value("digits",0u),
            request.value("rounding",std::string("nearest_even")));
        return {{"entries",sources(c,values)}};
    }
    if(action=="precision_tensor_covariance") {
        const auto values=c.precisionTensorCovariance(expressions(c,request.at("entries")),
            request.at("observations").get<std::size_t>(),request.at("variables").get<std::size_t>(),
            request.value("digits",0u),request.value("rounding",std::string("nearest_even")),
            request.value("sample",true));
        return {{"entries",sources(c,values)}};
    }
    if(action=="precision_tensor_order") {
        const auto input=expressions(c,request.at("entries"));
        const auto probability=c.parse(request.value("probability",std::string("1/2")));
        const auto values=c.precisionTensorOrderStatistic(input,request.at("rows").get<std::size_t>(),
            request.at("inner").get<std::size_t>(),request.value("digits",0u),
            request.value("rounding",std::string("nearest_even")),request.at("statistic").get<std::string>(),probability);
        return {{"entries",sources(c,values)}};
    }
    if(action=="precision_tensor_variance"||action=="precision_tensor_moment") {
        const auto cells=c.precisionTensorMoment(expressions(c,request.at("entries")),
            request.at("rows").get<std::size_t>(),request.at("inner").get<std::size_t>(),
            request.value("digits",0u),request.value("rounding",std::string("nearest_even")),
            request.value("sample",false),action=="precision_tensor_moment"?request.at("order").get<unsigned>():2u,
            request.contains("weights")?
                expressions(c,request.at("weights")):std::vector<Expr>{});
        return {{"entries",sources(c,cells)}};
    }
    if (action=="precision_tensor_matmul") {
        const auto left=expressions(c,request.at("entries"));
        const auto right=request.contains("weights")?
            c.normalizedTensorWeights(expressions(c,request.at("weights")),request.at("inner").get<std::size_t>()):
            expressions(c,request.at("right"));
        const auto cells=c.precisionTensorMatmul(left,right,request.at("rows").get<std::size_t>(),
            request.at("inner").get<std::size_t>(),request.at("columns").get<std::size_t>(),
            request.value("digits",0u),request.value("rounding",std::string("nearest_even")),
            request.value("integral",false),request.value("divide_by_inner",false),request.contains("weights"));
        return {{"entries",sources(c,cells)}};
    }
    if (action=="mp_sparse_cg") {
        const auto rows=request.at("row_indices").get<std::vector<std::size_t>>();
        const auto columns=request.at("column_indices").get<std::vector<std::size_t>>();
        const auto values=expressions(c,request.at("entries"));
        const auto rhs=expressions(c,request.at("rhs"));
        const auto digits=request.at("digits").get<unsigned>();
        if(digits<2||digits>1000)throw Error(1,"Sparse CG supports 2 to 1000 working digits.");
        const auto iterations=request.value("max_iterations",std::min<std::size_t>(4*rhs.size(),10000));
        const auto defaultTolerance="1e-"+std::to_string(digits>6?digits-6:1);
        const auto absolute=c.parse(request.value("atol",std::string("0")));
        const auto relative=c.parse(request.value("rtol",defaultTolerance));
        const auto preconditioner=request.value("preconditioner",std::string("jacobi"));
        if(preconditioner!="jacobi"&&preconditioner!="none")
            throw Error(1,"Sparse CG preconditioner must be jacobi or none.");
        return c.solveMpSparseCg(rows,columns,values,rhs,absolute,relative,digits,iterations,
                                 preconditioner=="jacobi");
    }
    if(action=="mp_gmres") {
        const auto rhs=expressions(c,request.at("rhs"));
        const auto digits=request.at("digits").get<unsigned>();
        if(digits<2||digits>1000)throw Error(1,"GMRES supports 2 to 1000 working digits.");
        const auto iterations=request.value("max_iterations",std::min<std::size_t>(10*rhs.size(),10000));
        const auto restart=request.value("restart",std::size_t{24});
        const auto defaultTolerance="1e-"+std::to_string(digits>6?digits-6:1);
        const auto absolute=c.parse(request.value("atol",std::string("0")));
        const auto relative=c.parse(request.value("rtol",defaultTolerance));
        const auto preconditioner=request.value("preconditioner",std::string("none"));
        if(preconditioner!="jacobi"&&preconditioner!="none")
            throw Error(1,"GMRES preconditioner must be jacobi or none.");
        const auto rows=request.value("row_indices",std::vector<std::size_t>{});
        const auto columns=request.value("column_indices",std::vector<std::size_t>{});
        const auto coordinates=request.value("coordinates",std::vector<std::string>{});
        const auto values=expressions(c,request.at("entries"));
        return c.solveMpGmres(rows,columns,values,coordinates,rhs,absolute,relative,digits,
                              iterations,restart,preconditioner=="jacobi",request.value("stabilized",false));
    }
    if(action=="mp_lu") {
        const auto dimension=request.at("rows").get<std::size_t>();
        const auto coefficients=matrix(c,request.at("entries"),dimension,dimension);
        return c.factorMpLu(coefficients,request.at("digits").get<unsigned>());
    }
    if (action=="mp_linsolve") {
        const auto rows=request.at("rows").get<std::size_t>();
        const auto width=request.at("rhs_columns").get<std::size_t>();
        const auto coefficients=matrix(c,request.at("entries"),rows,rows);
        const auto rhs=matrix(c,request.at("rhs"),rows,width);
        const auto digits=request.at("digits").get<unsigned>();
        return c.complex()?c.solveMpComplexLinear(coefficients,rhs,digits):c.solveMpLinear(coefficients,rhs,digits);
    }
    if (action=="linsolve" || action=="determinant") {
        const auto n=request.at("rows").get<std::size_t>();
        auto left=matrix(c,request.contains("matrix")?request.at("matrix"):request.at("entries"),n,n);
        if (action=="determinant") return {{"entries",sources(c,{c.determinant(std::move(left))})},{"rows",1},{"columns",1}};
        const auto width=request.value("rhs_columns",std::size_t{1});
        auto solved=c.linearSolve(std::move(left),matrix(c,request.at("rhs"),n,width));
        std::vector<Expr> flatten;
        for (const auto& row:solved) flatten.insert(flatten.end(),row.begin(),row.end());
        return {{"entries",sources(c,flatten)},{"rows",n},{"columns",width}};
    }
    if (action=="approximate_rational") {
        const auto values=expressions(c,request.at("entries"));
        if (values.size()!=1) throw Error(1,"Expected a single scalar operand.");
        return rationalApproximation(c,values.front(),request.at("maximum_denominator").get<std::int64_t>());
    }
    if (action=="exact_matrix_source")
        return exactMatrixSource(c,request.at("source").get_ref<const std::string&>());
    if (action=="exact_binary64") {
        const auto number=request.at("value").get<double>();
        return {{"entries",sources(c,{c.storedBinary64(number)})}};
    }
    auto values=expressions(c,request.at("entries"));
    Json result=Json::object();
    if(action=="precision_gaussian") {
        if(values.size()!=1)throw Error(1,"Supply one exact Gaussian rational.");
        const auto normalized=c.exactGaussian(values.front(),request.value("coordinate",std::string{}));
        c.clearConditions();
        return {{"entries",sources(c,{normalized})},{"conditions",Json::array()}};
    }
    if(action=="precision_exact") {
        if(values.size()!=1||c.complex()||c.approximate()||!c.conditions().empty())
            throw Error(1,"A dedicated exact scalar needs a closed exact real rational value.");
        const auto graph=expressionGraph(c,values.front());
        if(graph.value("kind",std::string{})!="rational"||
           (request.value("integer",false)&&graph.at("denominator")!="1"))
            throw Error(1,request.value("integer",false)?
                "bigint requires an exact integer.":"rational requires a closed exact rational number.");
        return {{"entries",sources(c,values)},{"conditions",Json::array()}};
    }
    if(action=="precision_point_archive") {
        if(values.size()!=1||!c.conditions().empty()||!c.symbols(values.front()).empty())
            throw Error(1,"A saved precision point must be closed and defined.");
        const auto rounded=c.evaluatePoint(values,request.at("digits").get<unsigned>(),{},
            request.at("rounding").get<std::string>());
        if(!c.equal(values.front(),rounded.front()))
            throw Error(1,"Saved precision point data do not match the recorded precision.");
        return {{"entries",sources(c,rounded)},{"conditions",Json::array()}};
    }
    if(action=="precision_compare") {
        if(values.size()!=2||((!c.complex()||c.approximate())&&!c.conditions().empty()))
            throw Error(1,"A precision comparison needs two defined scalar operands.");
        const auto relation=request.at("relation").get<std::string>();
        if(c.complex()&&relation!="=="&&relation!="!="&&relation!="~=")
            throw Error(1,"Complex precision points have equality comparisons only.");
        const auto comparison=c.approximate()?c.comparePrecisionScalars(values[0],values[1]):
            c.complex()?(c.equalGaussian(values[0],values[1])?0:1):c.compareExactRationals(values[0],values[1]);
        if(relation=="==")return {{"truth",comparison==0}};
        if(relation=="!="||relation=="~=")return {{"truth",comparison!=0}};
        if(relation=="<")return {{"truth",comparison<0}};
        if(relation=="<=")return {{"truth",comparison<=0}};
        if(relation==">")return {{"truth",comparison>0}};
        if(relation==">=")return {{"truth",comparison>=0}};
        throw Error(1,"Unsupported precision scalar comparison.");
    }
    if (action=="caputo_parameters") {
        if(values.size()!=2||c.complex()||!c.conditions().empty())
            throw Error(1,"Caputo model metadata requires a fixed real order and lower terminal.");
        const auto time=c.variable("__caputo_validation_time");
        (void)c.function("caputo",{time,time,values[0],values[1]});
        return {{"entries",sources(c,values)}};
    }
    if (action=="graph_export") {
        Json nodes=Json::array(), guards=Json::array();
        for(const auto& value:values)nodes.push_back(expressionGraph(c,value));
        for(const auto& guard:c.conditions())
            guards.push_back({{"relation",guard.relation},{"expression",expressionGraph(c,guard.expression)}});
        return {{"graph",std::move(nodes)},{"guards",std::move(guards)}};
    }
    if (action=="native_source") {
        Json source=Json::array(), guards=Json::array();
        for(const auto& value:values)source.push_back(c.nativeSource(value));
        if(const auto conditions=request.find("conditions");conditions!=request.end())
            for(const auto& condition:*conditions)
                guards.push_back(c.nativeSource(expression(c,condition.at("expression"))));
        return {{"source",std::move(source)},{"guards",std::move(guards)}};
    }
    if (action=="variables") {
        std::set<std::string> identifiers;
        const auto include=[&](const Expr& expression) {
            const auto symbols=c.symbols(expression);
            identifiers.insert(symbols.begin(),symbols.end());
        };
        for (const auto& value:values) include(value);
        for (const auto& guard:c.conditions()) include(guard.expression);
        return {{"variables", std::move(identifiers)}};
    }
    if (action=="check_domain") {
        const auto ids=request.at("coordinates").get<std::vector<std::string>>();
        const auto& rows=request.at("points");
        if(ids.empty()||ids.size()>65||!rows.is_array()||rows.size()>256)
            throw Error(1,"Invalid symbolic domain check batch.");
        auto bindings=readBindings(c,request.value("bindings",Json::object()));
        for(const auto& point:rows) {
            if(!point.is_array()||point.size()!=ids.size())
                throw Error(1,"The domain check point has the wrong width.");
            for(std::size_t i=0;i<ids.size();++i) {
                const double coordinate=point.at(i).get<double>();
                if(!std::isfinite(coordinate))throw Error(1,"The domain check point must be finite.");
                bindings[ids[i]]=coordinate;
            }
            try {c.checkConditions(bindings);}
            catch(const Error& failure) {
                if(failure.status==2)return {{"failed",true},{"message",failure.what()}};
                throw;
            }
        }
        return {{"failed",false}};
    }
    if (action=="mp_fractional_ivp") return c.integrateMpFractional(request);
    if (action=="mp_boundary") return c.integrateMpBoundary(request);
    if (action=="mp_ode") {
        if(request.value("ode_abi",std::string{})!="penta_mp_ode_v1")
            throw Error(1,"Unsupported multiprecision ODE request ABI.");
        const auto& raw=request.at("parameters");
        if(!raw.is_object()||raw.size()>64)throw Error(1,"Use at most 64 exact multiprecision ODE parameter bindings.");
        Substitutions parameters;
        for(const auto& [id,entry]:raw.items()) {
            c.variable(id);
            auto bound=expression(c,entry);
            if(!c.symbols(bound).empty())throw Error(1,"Each multiprecision ODE parameter must be a closed scalar.");
            parameters.emplace(id,std::move(bound));
        }
        const bool complex=request.value("complex_coordinates",false);
        auto states=request.at("states").get<std::vector<std::string>>();
        const auto physical=states.size();
        auto mass=request.contains("mass")?matrix(c,request.at("mass"),physical,physical):Matrix{};
        auto initial=expressions(c,request.at("initial"));
        const auto time=request.at("time").get<std::string>();
        const auto selected=request.value("sensitivity_parameters",std::vector<std::string>{});
        const bool tangent=request.value("tangent",false);
        const std::size_t scale=complex?2:1;
        if(!selected.empty()&&(physical<1||physical+selected.size()>16/scale||
            values.size()!=physical||initial.size()!=physical))
            throw Error(1,"Parameter sensitivities require matched state data and at most sixteen combined real coordinates.");
        for(const auto& name:selected) {
            if(name==time||std::ranges::find(states,name)!=states.end()||!parameters.contains(name))
                throw Error(1,"Sensitivity parameters must be distinct bound parameters, outside the state and clock.");
            initial.push_back(parameters.at(name));
            states.push_back(name);
            values.push_back(c.integer(0));
            parameters.erase(name);
        }
        const auto digits=request.at("digit_count").get<unsigned>();
        if(!selected.empty()&&!mass.empty()) {
            // A unit padding would distort the pivot threshold for uniformly
            // small or large physical masses. The zero-rate rows use the
            // maximum modulus of a physical entry at working precision.
            const auto varies=std::ranges::any_of(mass,[&](const auto& row) {
                return std::ranges::any_of(row,[&](const auto& entry){return !c.symbols(entry).empty();});
            });
            Expr padding;
            if(varies) {
                auto squaredNorm=c.integer(0);
                for(const auto& row:mass)
                    for(const auto& entry:row)
                        squaredNorm=c.add(squaredNorm,complex?
                            c.mul(entry,c.function("conj",{entry})):c.pow(entry,2));
                padding=c.function("sqrt",{squaredNorm});
            } else {
                ScalarContext scaling(complex,[&](std::size_t work){c.tick(work);},c.approximate());
                std::vector<Expr> magnitudes;
                for(const auto& row:mass)
                    for(const auto& entry:row)
                        magnitudes.push_back(scaling.function("abs",{scaling.parse(c.source(entry))}));
                auto points=scaling.evaluatePoint(magnitudes,digits);
                const auto largest=std::max_element(points.begin(),points.end(),[&](const auto& a,const auto& b){
                    return scaling.comparePrecisionScalars(a,b)<0;
                });
                padding=c.parse(scaling.source(*largest));
            }
            const auto zero=c.integer(0);
            for(auto& row:mass)row.resize(states.size(),zero);
            mass.resize(states.size(),std::vector<Expr>(states.size(),zero));
            for(std::size_t i=physical;i<states.size();++i)mass[i][i]=padding;
        }
        const auto times=expressions(c,request.at("sample_times"));
        const auto atol=expression(c,request.at("absolute_tolerance"));
        const auto rtol=expression(c,request.at("relative_tolerance"));
        const auto steps=request.at("maximum_steps").get<std::size_t>();
        const auto method=request.value("method",std::string("midpoint"));
        const bool derivative=tangent||!selected.empty();
        auto result=complex?
            c.integrateMpComplexOde(values,states,time,initial,times,atol,rtol,parameters,digits,steps,derivative,
                                    method,mass,selected.size()):
            c.integrateMpOde(values,states,time,initial,times,atol,rtol,parameters,digits,steps,derivative,method,mass);
        if(!selected.empty()) {
            const auto rows=result.at("rows").get<std::size_t>();
            const auto dimension=states.size()*scale, stateDimension=physical*scale;
            const auto& augmentedStates=result.at("entries");
            const auto& augmentedTangent=result.at("tangent_entries");
            if(augmentedStates.size()!=rows*states.size()||augmentedTangent.size()!=rows*dimension*dimension)
                throw Error(4,"The augmented precision ODE returned inconsistent sample arrays.");
            auto physicalValues=Json::array(), physicalTangent=Json::array(), sensitivities=Json::array();
            for(std::size_t sample=0;sample<rows;++sample) {
                // Compact the already-budgeted arrays without losing a partial prefix.
                for(std::size_t i=0;i<physical;++i)
                    physicalValues.push_back(augmentedStates[sample*states.size()+i]);
                for(std::size_t i=0;i<stateDimension;++i) {
                    const auto row=(sample*dimension+i)*dimension;
                    if(tangent)
                        for(std::size_t j=0;j<stateDimension;++j)
                            physicalTangent.push_back(augmentedTangent[row+j]);
                    // A parameter direction increments its real part with all other inputs fixed.
                    for(std::size_t j=0;j<selected.size();++j)
                        sensitivities.push_back(augmentedTangent[row+stateDimension+scale*j]);
                }
            }
            result["entries"]=std::move(physicalValues);
            result["tangent_entries"]=std::move(physicalTangent);
            result["sensitivity_entries"]=std::move(sensitivities);
            result["sensitivity_count"]=selected.size();
            result["columns"]=physical;
            result["mass_real_coordinate_rank"]=stateDimension;
            if(!mass.empty())result["mass_condition_scope"]="scaled_augmented_matrix";
            if(complex)result["tangent_dimension"]=stateDimension;
            auto& growth=result.at("growth_entries");
            if(!tangent)growth=Json::array();
            else if(!growth.empty()) {
                if(growth.size()!=dimension)throw Error(4,"The augmented ODE returned an invalid QR growth array.");
                growth.erase(growth.begin()+stateDimension,growth.end());
            }
        }
        return result;
    }
    if (action=="mp_refine_root") {
        if(values.size()!=1||c.complex())throw Error(1,"MPFR root refinement expects one real scalar equation.");
        const auto variables=request.at("variables").get<std::vector<std::string>>();
        if(variables.size()!=1)throw Error(1,"MPFR root refinement expects one declared coordinate.");
        const auto digits=request.value("digits",80u);
        if(digits<2||digits>1000)throw Error(1,"Working precision must be 2 to 1000 decimal digits.");
        const auto initial=expressions(c,request.at("initial"));
        const auto tolerance=expressions(c,request.value("tolerance",Json::array({"1e-"+std::to_string(digits/2)})));
        if(initial.size()!=1||tolerance.size()!=1)throw Error(1,"MPFR root refinement needs one initial value and tolerance.");
        return c.refinePointRoot(values.front(),variables.front(),initial.front(),tolerance.front(),digits,
            request.value("iterations",64u));
    }
    if (action=="evaluate_point") {
        const auto& raw=request.at("bindings");
        if(!raw.is_object()||raw.size()>1024)throw Error(1,"Invalid MPFR binding collection.");
        Substitutions replacements;
        for(const auto& [id,entry]:raw.items()) {
            c.variable(id);
            auto value=expression(c,entry);
            if(!c.symbols(value).empty())throw Error(1,"An MPFR binding must be a closed scalar expression.");
            replacements.emplace(id,std::move(value));
        }
        if(runtimePoint) {
            const auto unbound=[&](const Expr& entry) {
                const auto identifiers=c.symbols(entry);
                return std::any_of(identifiers.begin(),identifiers.end(),
                    [&](const auto& id){return !replacements.contains(id);});
            };
            if(std::any_of(values.begin(),values.end(),unbound)||
               std::any_of(c.conditions().begin(),c.conditions().end(),[&](const auto& guard){return unbound(guard.expression);}))
                return {{"unbound",true}};
        }
        const auto digits=request.at("digits").get<unsigned>();
        const auto guards=conditions(c);
        const auto rounding=request.value("rounding",std::string("nearest_even"));
        const bool inputApproximate=c.approximate();
        auto approximations=c.evaluatePoint(values,digits,replacements,rounding);
        return {{"entries",sources(c,approximations)},{"provenance_conditions",guards},
            {"conditions",Json::array()},{"precision_digits",digits},{"backend",c.complex()?"mpc":"mpfr"},
            {"rounding",rounding},{"input_approximate",inputApproximate}};
    }
    if (action=="numeric") {
        const auto bindings=readBindings(c,request.value("bindings",Json::object()));
        if(request.value("allow_unbound",false)) {
            const auto unbound=[&](const Expr& entry) {
                const auto symbols=c.symbols(entry);
                return std::any_of(symbols.begin(),symbols.end(),[&](const auto& id){return !bindings.contains(id);});
            };
            if(std::any_of(values.begin(),values.end(),unbound)||
               std::any_of(c.conditions().begin(),c.conditions().end(),[&](const auto& guard){return unbound(guard.expression);}))
                return {{"unbound",true}};
        }
        c.checkConditions(bindings);
        Json numbers=Json::array();
        for (const auto& value:values) {
            const auto n=c.numeric(value,bindings);
            if (c.complex()) numbers.push_back(Json::array({n.real(),n.imag()}));
            else numbers.push_back(n.real());
        }
        return {{"values",std::move(numbers)}};
    }
    if (action=="jacobian") {
        const auto variables=request.at("variables").get<std::vector<std::string>>();
        if (variables.empty() || values.size()*variables.size()>256)
            throw Error(1,"A symbolic Jacobian requires 1..256 output entries.");
        std::vector<Expr> jacobian;
        for (const auto& entry:values) for (const auto& variable:variables) jacobian.push_back(c.simplify(c.diff(entry,variable)));
        return {{"entries",sources(c,jacobian)},{"rows",values.size()},{"columns",variables.size()}};
    }
    if (action=="parse" || action=="latex" || action=="plain") {
        const auto names=request.value("names",Json::object()).get<Names>();
        Json plain=Json::array(), latex=Json::array(), sets=Json::array();
        std::size_t renderedBytes=0;
        const auto appendRendered=[&](Json& output,std::string line) {
            renderedBytes+=line.size();
            if(renderedBytes>4*1024*1024) throw Error(7,"Symbolic result rendering exceeds 4 MiB.");
            output.push_back(std::move(line));
        };
        for (const auto& [id,name]:names) {
            c.variable(id);
            if (name.size()>128) throw Error(7,"Symbolic display name exceeds 128 bytes.");
        }
        for (const auto& value:values) {
            sets.push_back(c.symbols(value));
            if (action!="parse") appendRendered(plain,c.plain(value,names));
            if (action=="latex") appendRendered(latex,c.latex(value,names));
        }
        result["symbols"]=std::move(sets);
        if (action!="parse") result["plain"]=std::move(plain);
        if (action=="latex") {
            result["latex"]=std::move(latex);
            if(const auto labels=request.find("labels");labels!=request.end()) {
                auto output=Json::array();
                for(const auto& label:expressions(c,*labels)) appendRendered(output,c.latex(label,names));
                result["label_latex"]=std::move(output);
            }
            if(const auto conditions=request.find("conditions");conditions!=request.end()) {
                auto conditionPlain=Json::array(),conditionLatex=Json::array();
                for(const auto& condition:*conditions) {
                    const auto expr=expression(c,condition.at("expression"));
                    appendRendered(conditionPlain,c.plain(expr,names));
                    appendRendered(conditionLatex,c.latex(expr,names));
                }
                result["condition_plain"]=std::move(conditionPlain);
                result["condition_latex"]=std::move(conditionLatex);
            }
        }
    } else if(action=="simplify") {
        for (auto& value:values) value=c.simplify(value);
    } else if(action=="expand") {
        for (auto& value:values) value=c.expand(value);
    } else if(action=="factor") {
        Json statuses=Json::array();
        for(auto& value:values) {
            bool changed=false;
            value=c.factor(value,&changed);
            statuses.push_back(changed?"factored-common-content":"no-supported-factor-found");
        }
        result["status"]=std::move(statuses);
    } else if(action=="collect") {
        const auto variables=request.at("variables").get<std::vector<std::string>>();
        for (auto& value:values) value=c.collect(value,variables);
    } else if(action=="diff") {
        const auto id=request.at("variable").get<std::string>();
        for (auto& value:values) value=c.simplify(c.diff(value,id));
    } else if(action=="subs" || action=="substitute") {
        const auto& list=request.at("substitutions");
        if (!list.is_object() || list.size()>1024) throw Error(1,"Invalid simultaneous symbolic substitutions.");
        Substitutions replacements;
        // Keep constraints from the original expression separate from conditions
        // on the replacement expressions, even when identities have equal names.
        auto former=c.conditions();
        c.clearConditions();
        if (request.contains("replacement_conditions")) readConditions(c,request.at("replacement_conditions"));
        for (const auto& [name,v]:list.items()) {
            c.variable(name);
            replacements.emplace(name,expression(c,v));
        }
        for (const auto& item:former) c.condition(item.relation,c.substitute(item.expression,replacements));
        for (auto& value:values) value=c.substitute(value,replacements);
    } else if(action=="zero") {
        Json states=Json::array();
        std::optional<quadratic_field::Field> quadratic;
        for (const auto& value:values) {
            auto verdict=c.zero(value);
            const bool analytic = verdict=="unknown" && proveAnalyticRationalZero(c,value);
            if (analytic) verdict="proved";
            // Structural simplification cannot always decide a closed difference
            // between nearby rationals and radicals. Reuse exact field reduction.
            if(verdict=="unknown"&&!c.complex()&&!c.approximate()&&c.symbols(value).empty()) {
                try {
                    if(!quadratic)
                        quadratic.emplace(c,Json{{"radicand",2},{"embedding","positive_real"}},"");
                    const auto coefficients=quadratic_field::closed(quadratic_field::read(
                        *quadratic,expressionGraph(c,value),{}));
                    verdict=coefficients==quadratic_field::Number{}?"proved":"disproved";
                } catch(const Error& error) {
                    if(error.status!=1)throw;
                    // Expressions outside Q(sqrt(2)) retain the original verdict.
                }
            }
            // An identically false source guard must not disappear when the
            // arithmetic simplifies to zero before the analytic reduction.
            if(verdict=="proved"&&!analytic&&!c.conditions().empty())
                (void)proveAnalyticRationalZero(c,c.integer(0));
            states.push_back(std::move(verdict));
        }
        result["status"]=std::move(states);
    } else throw Error(1,"Unknown symbolic workflow action: "+action);
    result["entries"]=sources(c,values);
    return result;
}

int run(const penta_cas_host_v1* host, const penta_cas_request_v1* request,
        char* error, std::uint64_t capacity) noexcept {
    try {
        if (!host || host->struct_size<sizeof(*host) || host->abi_version!=PENTA_CAS_ABI_V1 ||
            !request || request->struct_size<sizeof(*request) || !request->input || !request->input_bytes ||
            request->input_bytes>8*1024*1024 || !request->max_work || !request->output || !request->output_capacity)
            throw Error(PENTA_NUMERIC_VERSION,"Invalid symbolic workflow ABI request.");
        Budget work(*host,request->max_work);
        work.flush();
        std::size_t nodes=0;
        const auto input=Json::parse(request->input,request->input+request->input_bytes,
            [&](int depth, Json::parse_event_t, Json&){
                work.charge(1);
                if (depth>64||++nodes>131072) throw Error(7,"Symbolic transport depth or node allowance exceeded.");
                return true;
            });
        const auto domain=input.value("domain",std::string("real"));
        if (domain!="real" && domain!="complex") throw Error(1,"Symbolic domain must be real or complex.");
        ScalarContext c(domain=="complex",[&](std::size_t amount){work.charge(amount);},input.value("approximate",false));
        const auto action=input.value("action",input.value("op",input.value("operation",std::string{})));
        auto result=execute(c,input,action);
        if (!result.contains("conditions")) result["conditions"]=conditions(c);
        result["approximate"]=c.approximate();
        result["format"]="StudioSymbolicScalars-v1";
        const auto bytes=result.dump();
        if (bytes.size()>4*1024*1024 || bytes.size()>=request->output_capacity)
            throw Error(7,"Symbolic workflow output exceeds its capacity.");
        work.flush();
        std::memcpy(request->output,bytes.c_str(),bytes.size()+1);
        return PENTA_NUMERIC_OK;
    } catch (const Error& failure) {
        report(error,capacity,failure.what());
        return failure.status;
    } catch (const std::exception& failure) {
        report(error,capacity,failure.what());
        return PENTA_NUMERIC_ARGUMENT;
    } catch (...) {
        report(error,capacity,"Unknown symbolic workflow failure.");
        return PENTA_NUMERIC_INTERNAL;
    }
}

const penta_cas_api_v1 api{sizeof(penta_cas_api_v1),PENTA_CAS_ABI_V1,run};
}
}

extern "C" PENTA_NUMERIC_EXPORT const penta_cas_api_v1* penta_symbolic_workflow_query_v1(std::uint32_t version) {
    return version==PENTA_CAS_ABI_V1 ? &penta::symbolic::core::api : nullptr;
}
