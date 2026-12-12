#pragma once

#include "symbolic_core.hpp"
#include "algebra/exact_quadratic.hpp"
#include "symbolic_smith_form.hpp"

#include <boost/multiprecision/cpp_int.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace penta::symbolic::core {
namespace quadratic_field {
using Json = nlohmann::json;
using algebra::exact_quadratic::Integer;
using algebra::exact_quadratic::Rational;
using algebra::exact_quadratic::Number;

constexpr std::size_t coefficientBits = 4096;
constexpr std::size_t polynomialDegree = 128;

inline std::optional<Rational> rationalSquareRoot(const Rational& value) {
    if (value < 0) return {};
    const Integer n = numerator(value), d = denominator(value);
    const Integer rn = sqrt(n), rd = sqrt(d);
    if (rn*rn != n || rd*rd != d) return {};
    return Rational(rn)/rd;
}

inline void checkCoefficient(const Rational& value) {
    const Integer magnitude = abs(numerator(value));
    if ((magnitude != 0 && boost::multiprecision::msb(magnitude) >= coefficientBits) ||
        boost::multiprecision::msb(denominator(value)) >= coefficientBits)
        throw Error(7, "A quadratic field rational component exceeds 4096 bits.");
}

inline Rational rationalFromGraph(const Json& node) {
    if (node.at("kind") != "rational")
        throw Error(1, "The quadratic field radicand and scalar exponents must be exact rationals.");
    const Integer top(node.at("numerator").get<std::string>());
    const Integer bottom(node.at("denominator").get<std::string>());
    const Rational result = Rational(top)/bottom;
    checkCoefficient(result);
    return result;
}

inline Expr parseExact(ScalarContext& context, const Json& input) {
    if (input.is_string()) return context.parse(input.get_ref<const std::string&>());
    if (input.is_number_integer() || input.is_number_unsigned()) return context.rational(input.dump());
    throw Error(1, "Quadratic field operands require exact expressions or integer JSON data.");
}

class Field {
public:
    explicit Field(ScalarContext& context) : context_(context),radicand_(0) {}

    Field(ScalarContext& context, const Json& request, std::string generatorId)
        : context_(context), generator_(std::move(generatorId)),
          radicand_(rationalFromGraph(expressionGraph(context_,parseExact(context_,request.at("radicand"))))),
          embedding_(request.at("embedding").get<std::string>()) {
        if (radicand_ == 0 || rationalSquareRoot(radicand_))
            throw Error(1, "The quadratic field needs a nonzero nonsquare rational radicand.");
        if (radicand_ > 0) {
            if (embedding_ != "positive_real" && embedding_ != "negative_real")
                throw Error(1, "A positive radicand needs a positive_real or negative_real embedding.");
        } else if (embedding_ != "positive_imaginary" && embedding_ != "negative_imaginary")
            throw Error(1, "A negative radicand needs a positive_imaginary or negative_imaginary embedding.");
    }

    void tick(std::size_t units = 1) { context_.tick(units); }

    Number add(const Number& a, const Number& b) {
        tick();
        return checked(algebra::exact_quadratic::add(a,b));
    }

    Number negate(const Number& value) {
        tick();
        return algebra::exact_quadratic::negate(value);
    }

    Number multiply(const Number& a, const Number& b) {
        tick();
        return checked(algebra::exact_quadratic::multiply(a,b,radicand_));
    }

    Number reciprocal(const Number& value) {
        tick();
        const Rational norm = algebra::exact_quadratic::norm(value,radicand_);
        if (norm == 0) throw Error(2, "Division by zero in the declared quadratic field.");
        return checked({value.scalar/norm,-value.radical/norm});
    }

    Number divide(const Number& a, const Number& b) { return multiply(a,reciprocal(b)); }

    Number principalRoot(const Number& argument) {
        if (argument.radical != 0 || argument.scalar < 0)
            throw Error(1, "Use the declared generator for nonreal roots. The supported closed sqrt takes nonnegative rationals.");
        if (auto root = rationalSquareRoot(argument.scalar)) return {*root,0};
        if (radicand_ > 0) {
            if (auto factor = rationalSquareRoot(argument.scalar/radicand_))
                return checked({0,embedding_=="positive_real"?*factor:-*factor});
        }
        throw Error(1, "The radical is outside the declared quadratic field.");
    }

    int integralExponent(const Json& node) {
        const auto number = rationalFromGraph(node);
        if (denominator(number) != 1 || number > polynomialDegree || number < -static_cast<int>(polynomialDegree))
            throw Error(1, "Quadratic field powers require integral exponents from -128 to 128.");
        return number.convert_to<int>();
    }

    int sign(const Number& value) {
        tick();
        if (value.radical == 0) return value.scalar > 0 ? 1 : value.scalar < 0 ? -1 : 0;
        if (radicand_ < 0) throw Error(1, "A nonreal quadratic field value has no real ordering.");
        const int radicalSign = (value.radical > 0 ? 1 : -1) * (embedding_ == "positive_real" ? 1 : -1);
        if (value.scalar == 0) return radicalSign;
        const int scalarSign = value.scalar > 0 ? 1 : -1;
        if (scalarSign == radicalSign) return scalarSign;
        const Rational difference = algebra::exact_quadratic::norm(value,radicand_);
        return difference > 0 ? scalarSign : radicalSign;
    }

    bool canOrder(const Number& value) const { return radicand_ > 0 || value.radical==0; }

    Json basisMetadata() const {
        const auto root = radicand_ > 0 ? "sqrt("+radicand_.str()+")" : "I*sqrt("+Rational(-radicand_).str()+")";
        const auto signText = embedding_=="negative_real" || embedding_=="negative_imaginary" ? "-" : "";
        return {{"coefficient_domain","Q(sqrt(d))"},{"radicand",radicand_.str()},
                {"generator",generator_},{"generator_embedding",embedding_},
                {"embedded_generator",signText+root},{"coefficient_order",{"rational","generator"}}};
    }

    std::string source(const Number& value) const {
        if(value.radical==0)return value.scalar.str();
        return "("+value.scalar.str()+")+("+value.radical.str()+")*"+generator_;
    }

    bool isGenerator(const std::string& symbol) const { return symbol == generator_; }

    static Json pair(const Number& value) { return Json::array({value.scalar.str(),value.radical.str()}); }

private:
    ScalarContext& context_;
    std::string generator_;
    Rational radicand_;
    std::string embedding_;

    static Number checked(Number value) {
        checkCoefficient(value.scalar);
        checkCoefficient(value.radical);
        return value;
    }
};

using Polynomial = std::vector<Number>;

inline void trim(Polynomial& polynomial) {
    while(!polynomial.empty() && polynomial.back()==Number{})polynomial.pop_back();
}

inline Polynomial constant(Number value) {
    if(value==Number{})return {};
    return {std::move(value)};
}

inline Polynomial add(Field& field,Polynomial a,const Polynomial& b) {
    a.resize(std::max(a.size(),b.size()));
    for(std::size_t i=0;i<b.size();++i)a[i]=field.add(a[i],b[i]);
    trim(a);
    return a;
}

inline Polynomial multiply(Field& field,const Polynomial& a,const Polynomial& b) {
    if(a.empty()||b.empty())return {};
    if(a.size()+b.size()>polynomialDegree+2)
        throw Error(7,"Quadratic-field polynomial intermediate degree exceeds 128.");
    Polynomial result(a.size()+b.size()-1);
    for(std::size_t i=0;i<a.size();++i)
        for(std::size_t j=0;j<b.size();++j)
            result[i+j]=field.add(result[i+j],field.multiply(a[i],b[j]));
    trim(result);
    return result;
}

inline Polynomial power(Field& field,Polynomial value,int exponent) {
    if(exponent<0) {
        if(value.size()>1)
            throw Error(1,"A negative power of the polynomial indeterminate is outside K[x].");
        value=constant(field.reciprocal(value.empty()?Number{}:value.front()));
        exponent=-exponent;
    }
    Polynomial out{{1,0}};
    while(exponent>0) {
        if((exponent&1)!=0)out=multiply(field,out,value);
        exponent/=2;
        if(exponent>0)value=multiply(field,value,value);
    }
    return out;
}

inline Number closed(const Polynomial& polynomial) {
    if(polynomial.size()>1)throw Error(1,"An exact quadratic coefficient may use the declared radical generator only.");
    return polynomial.empty()?Number{}:polynomial.front();
}

inline Polynomial read(Field& field,const Json& graph,std::string_view variable) {
    field.tick();
    const auto kind=graph.at("kind").get<std::string>();
    if(kind=="rational")return constant({rationalFromGraph(graph),0});
    if(kind=="symbol") {
        const auto id=graph.at("id").get<std::string>();
        if(field.isGenerator(id))return {{0,1}};
        if(id==variable)return {{},{1,0}};
        throw Error(1,"A quadratic field expression contains an undeclared indeterminate.");
    }
    if(kind!="call")
        throw Error(1,"Quadratic fields accept only exact rational and algebraic input. Use the declared generator for its chosen embedding.");
    const auto name=graph.at("name").get<std::string>();
    const auto& args=graph.at("args");
    if(name=="add"||name=="mul") {
        const bool sum=name=="add";
        Polynomial result;
        if(!sum)result.push_back({1,0});
        for(const auto& item:args) {
            auto operand=read(field,item,variable);
            if(sum)result=add(field,std::move(result),operand);
            else result=multiply(field,result,operand);
        }
        return result;
    }
    if(name=="pow"&&args.size()==2)
        return power(field,read(field,args[0],variable),field.integralExponent(args[1]));
    if(name=="sqrt"&&args.size()==1)
        return constant(field.principalRoot(closed(read(field,args[0],variable))));
    throw Error(1,"Unsupported exact operation in the declared quadratic field: "+name);
}

inline std::vector<Polynomial> readInputs(ScalarContext& context,Field& field,
                                          const Json& values,std::string_view variable,std::size_t maximum) {
    if(!values.is_array()||values.empty()||values.size()>maximum)
        throw Error(1,"Invalid or oversized quadratic field input shape.");
    std::vector<Polynomial> result;
    result.reserve(values.size());
    for(const auto& item:values)
        result.push_back(read(field,expressionGraph(context,parseExact(context,item)),variable));
    return result;
}

inline Json verifyConditions(ScalarContext& context,Field& field) {
    auto verified=Json::array();
    for(const auto& guard:context.conditions()) {
        const auto value=closed(read(field,expressionGraph(context,guard.expression),{}));
        const bool valid=guard.relation=="nonzero"?value!=Number{}:
            guard.relation=="positive"?field.sign(value)>0:
            guard.relation=="nonnegative"?field.sign(value)>=0:
            guard.relation=="branch"&&(!field.canOrder(value)||field.sign(value)>0);
        if(!valid)throw Error(2,"An input domain condition fails in the declared quadratic field embedding.");
        verified.push_back({{"relation",guard.relation},{"expression",context.source(guard.expression)}});
    }
    return verified;
}

inline std::pair<Polynomial,Polynomial> dividePolynomial(Field& field,const Polynomial& input,const Polynomial& divisor) {
    if(divisor.empty())throw Error(2,"Division by the zero quadratic-field polynomial.");
    auto remainder=input;
    Polynomial quotient;
    if(input.size()>=divisor.size())quotient.resize(input.size()-divisor.size()+1);
    const auto inverse=field.reciprocal(divisor.back());
    while(remainder.size()>=divisor.size()) {
        const auto origin=remainder.size()-divisor.size();
        const auto coefficient=field.multiply(remainder.back(),inverse);
        quotient[origin]=coefficient;
        for(std::size_t i=0;i<divisor.size();++i)
            remainder[origin+i]=field.add(remainder[origin+i],field.negate(field.multiply(coefficient,divisor[i])));
        trim(remainder);
    }
    trim(quotient);
    if(add(field,multiply(field,quotient,divisor),remainder)!=input)
        throw Error(4,"Exact quadratic-field polynomial division failed reconstruction.");
    return {std::move(quotient),std::move(remainder)};
}

inline Number entry(const Polynomial& poly,std::size_t row) { return row<poly.size()?poly[row]:Number{}; }

#include "symbolic_exact_matrix.inc"
#include "symbolic_dimensionless_search.inc"
#include "symbolic_dimension_scales.inc"
#include "symbolic_linear_lyapunov.inc"
#include "symbolic_matrix_equations.inc"
#include "symbolic_strict_convex_qp.inc"
#include "symbolic_affine_sdp.inc"
#include "symbolic_state_space.inc"

inline Json linearSolve(Field& field,const std::vector<Polynomial>& entries,const std::vector<Polynomial>& rhs,
                        std::size_t n) {
    using Matrix = std::vector<std::vector<Number>>;
    if(entries.size()!=n*n||rhs.size()!=n)
        throw Error(1,"The quadratic-field solve requires n*n matrix entries and n right-hand-side entries.");
    Matrix original(n,std::vector<Number>(n+1));
    for(std::size_t i=0;i<n;++i) {
        for(std::size_t j=0;j<n;++j) original[i][j]=closed(entries[i*n+j]);
        original[i][n]=closed(rhs[i]);
    }
    auto work=original;
    std::vector<std::size_t> pivots;
    for(std::size_t col=0;col<n;++col) {
        auto row=pivots.size();
        while(row<n&&work[row][col]==Number{})++row;
        if(row==n)continue;
        const auto pivot=pivots.size();
        std::swap(work[pivot],work[row]);
        const auto inverse=field.reciprocal(work[pivot][col]);
        for(std::size_t j=col;j<=n;++j)work[pivot][j]=field.multiply(work[pivot][j],inverse);
        for(std::size_t i=0;i<n;++i) {
            if(i==pivot||work[i][col]==Number{})continue;
            const auto factor=work[i][col];
            for(std::size_t j=col;j<=n;++j)
                work[i][j]=field.add(work[i][j],field.negate(field.multiply(factor,work[pivot][j])));
        }
        pivots.push_back(col);
    }
    const auto verify=[&](const std::vector<Number>& vector,bool particular) {
        for(const auto& row:original) {
            Number sum;
            for(std::size_t j=0;j<n;++j)sum=field.add(sum,field.multiply(row[j],vector[j]));
            if(sum!=(particular?row[n]:Number{}))
                throw Error(4,"Exact quadratic-field matrix certificate failed residual verification.");
        }
    };
    auto kernel=Json::array();
    for(std::size_t free=0;free<n;++free) {
        if(std::find(pivots.begin(),pivots.end(),free)!=pivots.end())continue;
        std::vector<Number> vector(n);
        vector[free]={1,0};
        for(std::size_t row=0;row<pivots.size();++row)vector[pivots[row]]=field.negate(work[row][free]);
        verify(vector,false);
        auto coefficients=Json::array();
        for(const auto& item:vector)coefficients.push_back(Field::pair(item));
        kernel.push_back(std::move(coefficients));
    }
    const auto rank=pivots.size();
    const auto incompatible=std::any_of(work.begin()+static_cast<std::ptrdiff_t>(rank),work.end(),
              [n](const auto& row){return row[n]!=Number{};});
    Json report={{"rank",rank},{"nullity",n-rank},{"kernel",std::move(kernel)},
                 {"solution_kind",incompatible?"inconsistent":rank<n?"affine_family":"unique"}};
    if(!incompatible) {
        std::vector<Number> solution(n);
        for(std::size_t row=0;row<rank;++row)solution[pivots[row]]=work[row][n];
        verify(solution,true);
        auto flattened=Json::array();
        for(const auto& item:solution) {
            flattened.push_back(item.scalar.str());
            flattened.push_back(item.radical.str());
        }
        report["entries"]=std::move(flattened);
        report["rows"]=n;
        report["columns"]=2;
    }
    return report;
}
}

inline quadratic_field::Json executeExactMatrixAnalysis(
        ScalarContext& context,quadratic_field::Field& field,const quadratic_field::Json& request,bool dimensionless=false) {
    using namespace quadratic_field;
    const auto rows=request.at("matrix_rows").get<std::size_t>();
    const auto columns=request.at("matrix_columns").get<std::size_t>();
    if(rows<1||rows>16||columns<1||columns>16)
        throw Error(1,"Exact matrices support 1 to 16 rows and 1 to 16 columns.");
    auto original=exactMatrixInput(readInputs(context,field,request.at("entries"),{},256),rows,columns);
    std::optional<ExactMatrix> rhs;
    if(dimensionless&&request.contains("rhs"))
        throw Error(1,"Dimensionless groups take the dimension matrix only.");
    if(request.contains("rhs"))rhs=exactMatrixInput(readInputs(context,field,request.at("rhs"),{},16),rows,1);
    auto result=dimensionless?dimensionlessGroups(context,field,original,request.value("lattice",false)):
        exactMatrixAnalysis(context,field,original,rhs);
    result["verified_input_conditions"]=verifyConditions(context,field);
    result["conditions"]=Json::array();
    result["execution"]="completed";
    result["coverage"]="complete_for_declared_scope";
    result["evidence"]="exact_identity_checked";
    result["verification"]="exact_identity_checked";
    result["representation"]=dimensionless?"dimensionless_exponent_basis":"exact_matrix_decomposition";
    result[dimensionless?"dimensionless_format_version":"decomposition_format_version"]=1;
    return result;
}

inline std::optional<nlohmann::json> executeQuadraticField(ScalarContext& context,const nlohmann::json& request,
                                                           std::string_view action) {
    if(action=="reduce_dimensionless_search")return quadratic_field::reduceDimensionlessSearch(context,request);
    if(action=="dimension_scales")return quadratic_field::exactDimensionScales(context,request);
    if(action=="linear_lyapunov")return quadratic_field::exactLinearLyapunov(context,request);
    if(action=="sylvester")return quadratic_field::matrix_equations::exactSylvester(context,request);
    if(action=="strict_convex_qp")return quadratic_field::matrix_equations::solveStrictConvexQp(context,request);
    if(action=="verify_affine_sdp")return quadratic_field::matrix_equations::verifyAffineSdp(context,request);
    if(action=="linear_state_space")return quadratic_field::matrix_equations::exactStateSpace(context,request);
    if(action=="verify_continuous_riccati")return quadratic_field::matrix_equations::verifyContinuousRiccati(context,request);
    if(action=="common_linear_lyapunov")return quadratic_field::commonLinearLyapunov(context,request);
    if(action!="quadratic_field"&&action!="quadratic_linsolve"&&action!="quadratic_polydivide"&&
       action!="exact_matrix"&&action!="quadratic_matrix"&&action!="dimensionless_groups")return {};
    using namespace quadratic_field;
    if(action=="exact_matrix"||action=="dimensionless_groups") {
        if(context.approximate()||context.complex())
            throw Error(1,"A rational matrix requires real exact coefficients.");
        Field rational(context);
        auto result=executeExactMatrixAnalysis(context,rational,request,action=="dimensionless_groups");
        result["coefficient_domain"]="Q";
        return result;
    }
    const auto variables=request.at("variables").get<std::vector<std::string>>();
    const bool polynomial=action=="quadratic_polydivide";
    if(variables.size()!=(polynomial?2u:1u)||(polynomial&&variables[0]==variables[1]))
        throw Error(1,"Declare the quadratic generator first, followed by the polynomial indeterminate for division.");
    if(context.approximate()||context.complex())
        throw Error(1,"A quadratic field operation requires exact expressions in its declared generator.");
    Field field(context,request,variables.front());
    if(action=="quadratic_matrix") {
        auto result=executeExactMatrixAnalysis(context,field,request);
        result.update(field.basisMetadata());
        return result;
    }
    const std::string variable=polynomial?variables[1]:"";
    const auto operands=readInputs(context,field,request.at("entries"),variable,256);
    Json result=field.basisMetadata();
    if(action=="quadratic_linsolve") {
        const auto dimension=request.at("dimension").get<std::size_t>();
        if(dimension<1||dimension>16)
            throw Error(1,"Quadratic field matrix dimensions must be from 1 to 16.");
        result.update(linearSolve(field,operands,readInputs(context,field,request.at("rhs"),{},16),dimension));
    } else {
        auto coefficients=Json::array();
        if(polynomial) {
            const auto divisors=readInputs(context,field,request.at("rhs"),variable,1);
            if(operands.size()!=1)
                throw Error(1,"Supply one dividend and one divisor polynomial in the declared quadratic field.");
            const auto [quotient,remainder]=dividePolynomial(field,operands.front(),divisors.front());
            const auto rows=std::max({std::size_t{1},quotient.size(),remainder.size()});
            for(std::size_t i=0;i<rows;++i) {
                const auto q=entry(quotient,i), r=entry(remainder,i);
                for(const auto& value:{q.scalar,q.radical,r.scalar,r.radical})coefficients.push_back(value.str());
            }
            result["rows"]=rows;
            result["columns"]=4;
            result["polynomial_indeterminate"]=variable;
            result["coefficient_rows"]="ascending_degrees_quotient_then_remainder_pairs";
            result["quotient_degree"]=quotient.empty()?-1:static_cast<int>(quotient.size()-1);
            result["remainder_degree"]=remainder.empty()?-1:static_cast<int>(remainder.size()-1);
        } else {
            for(const auto& operand:operands) {
                const auto value=closed(operand);
                coefficients.push_back(value.scalar.str());
                coefficients.push_back(value.radical.str());
            }
            result["rows"]=operands.size();
            result["columns"]=2;
        }
        result["entries"]=std::move(coefficients);
    }
    result["verified_input_conditions"]=verifyConditions(context,field);
    result["conditions"]=Json::array();
    result["execution"]="completed";
    result["coverage"]="complete_for_declared_scope";
    result["evidence"]="exact_identity_checked";
    result["verification"]="exact_identity_checked";
    result["representation"]="quadratic_field_rational_pairs";
    result["field_format_version"]=1;
    return result;
}
}
