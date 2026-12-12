#pragma once

#include <nlohmann/json_fwd.hpp>

#include <complex>
#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace penta::symbolic::core {
struct Node;
using Expr = std::shared_ptr<const Node>;
using Substitutions = std::map<std::string, Expr>;
using Bindings = std::map<std::string, std::complex<double>>;
using Names = std::map<std::string, std::string>;
using Matrix = std::vector<std::vector<Expr>>;
class ScalarContext;
nlohmann::json expressionGraph(ScalarContext&, const Expr&);
Expr fromExpressionGraph(ScalarContext&, const nlohmann::json&);

struct Error : std::runtime_error {
    int status;
    Error(int number, std::string message);
};

struct Condition {
    std::string relation;
    Expr expression;
};

// An execution owns its resource accounting and accumulated domain conditions.
// The immutable expressions can share subtrees safely within that execution.
class ScalarContext {
public:
    explicit ScalarContext(bool complex = false, std::function<void(std::size_t)> work = {},
                           bool approximateProvenance = false);
    ~ScalarContext();
    ScalarContext(const ScalarContext&) = delete;
    ScalarContext& operator=(const ScalarContext&) = delete;

    void tick(std::size_t units = 1);
    bool complex() const;
    bool approximate() const;
    Expr parse(std::string_view);
    Expr variable(std::string_view);
    Expr rational(std::string_view);
    Expr integer(int);
    Expr approximate(double);
    Expr storedBinary64(double);
    Expr point(std::string_view significand, int exponent, unsigned bits);
    void allowRuntimePointOperators();
    Expr decimalPoint(std::string_view decimal, unsigned digits);
    int comparePrecisionScalars(const Expr&, const Expr&);
    int compareExactRationals(const Expr&, const Expr&) const;
    Expr exactGaussian(const Expr&,std::string_view operation={});
    bool equalGaussian(const Expr&,const Expr&);
    std::vector<Expr> evaluatePoint(const std::vector<Expr>&, unsigned digits,
                                    const Substitutions& = {}, std::string_view rounding = "nearest_even");
    nlohmann::json refinePointRoot(const Expr&,std::string_view variable,const Expr& initial,
                                   const Expr& tolerance,unsigned digits,unsigned iterations);
    nlohmann::json integrateMpOde(const std::vector<Expr>& rhs,const std::vector<std::string>& states,
        std::string_view time,const std::vector<Expr>& initial,const std::vector<Expr>& sampleTimes,
        const Expr& absoluteTolerance,const Expr& relativeTolerance,const Substitutions& parameters,
        unsigned digits,std::size_t maximumSteps,bool tangent,std::string_view method="midpoint",const Matrix& mass={});
    nlohmann::json integrateMpFractional(const nlohmann::json& request);
    nlohmann::json integrateMpBoundary(const nlohmann::json& request);
    nlohmann::json integrateMpComplexOde(const std::vector<Expr>& rhs,const std::vector<std::string>& states,
        std::string_view time,const std::vector<Expr>& initial,const std::vector<Expr>& sampleTimes,
        const Expr& absoluteTolerance,const Expr& relativeTolerance,const Substitutions& parameters,
        unsigned digits,std::size_t maximumSteps,bool tangent,std::string_view method="midpoint",const Matrix& mass={},
        std::size_t fixedImaginaryTail=0);
    nlohmann::json solveMpSymmetricEigen(const Matrix& matrix,unsigned digits);
    nlohmann::json expMpMatrix(const Matrix& matrix,unsigned digits,bool entireFunctionBlock=false);
    nlohmann::json expMpComplexMatrix(const Matrix&,unsigned digits,const Matrix& direction={});
    nlohmann::json solveMpSparseCg(const std::vector<std::size_t>& rows,
        const std::vector<std::size_t>& columns,const std::vector<Expr>& values,const std::vector<Expr>& rhs,
        const Expr& absoluteTolerance,const Expr& relativeTolerance,unsigned digits,
        std::size_t maximumIterations,bool jacobi);
    nlohmann::json solveMpGmres(const std::vector<std::size_t>& rows,
        const std::vector<std::size_t>& columns,const std::vector<Expr>& coefficients,
        const std::vector<std::string>& coordinates,const std::vector<Expr>& rhs,
        const Expr& absoluteTolerance,const Expr& relativeTolerance,unsigned digits,
        std::size_t maximumIterations,std::size_t restart,bool jacobi,bool stabilized=false);
    nlohmann::json factorMpLu(const Matrix& coefficients,unsigned digits);
    nlohmann::json solveMpLinear(const Matrix& coefficients,const Matrix& rhs,unsigned digits);
    nlohmann::json solveMpComplexLinear(const Matrix& coefficients,const Matrix& rhs,unsigned digits);
    std::vector<Expr> precisionTensorMatmul(const std::vector<Expr>& left,const std::vector<Expr>& right,
        std::size_t rows,std::size_t inner,std::size_t columns,unsigned digits,std::string_view rounding,
        bool integral,bool divideByInner=false,bool normalizedWeights=false);
    std::vector<Expr> normalizedTensorWeights(const std::vector<Expr>& weights,std::size_t count);
    std::vector<Expr> precisionTensorMoment(const std::vector<Expr>& input,std::size_t rows,std::size_t inner,
        unsigned digits,std::string_view rounding,bool sample,unsigned order=2,
        const std::vector<Expr>& weights={});
    std::vector<Expr> precisionTensorOrderStatistic(const std::vector<Expr>& input,std::size_t rows,std::size_t inner,
        unsigned digits,std::string_view rounding,std::string_view operation,const Expr& probability);
    std::vector<Expr> precisionTensorSymmetry(const std::vector<Expr>& input,
        const std::vector<std::size_t>& shape,std::size_t a,std::size_t b,bool alternating,
        unsigned digits,std::string_view rounding);
    std::vector<Expr> precisionTensorCovariance(const std::vector<Expr>& input,std::size_t observations,
        std::size_t variables,unsigned digits,std::string_view rounding,bool sample);
    nlohmann::json factorMpQr(const Matrix& matrix,unsigned digits);
    nlohmann::json solveMpLeastSquares(const Matrix& coefficients,const Matrix& rhs,unsigned digits);
    nlohmann::json factorMpSvd(const Matrix& matrix,unsigned digits);
    Expr pi();
    Expr add(const Expr&, const Expr&);
    Expr sub(const Expr&, const Expr&);
    Expr neg(const Expr&);
    Expr mul(const Expr&, const Expr&);
    Expr div(const Expr&, const Expr&);
    Expr pow(const Expr&, int);
    Expr function(std::string_view, const std::vector<Expr>&);
    Expr diff(const Expr&, std::string_view);
    Expr substitute(const Expr&, const Substitutions&);
    Expr simplify(const Expr&);
    Expr expand(const Expr&);
    Expr collect(const Expr&, const std::vector<std::string>&);
    Expr factor(const Expr&, bool* changed = nullptr);
    Matrix linearSolve(Matrix, Matrix);
    Expr determinant(Matrix);

    const std::vector<Condition>& conditions() const;
    void condition(std::string_view, const Expr&);
    void clearConditions();
    void checkConditions(const Bindings&);
    bool isZero(const Expr&) const;
    bool equal(const Expr&, const Expr&) const;
    bool exact(const Expr&) const;
    std::optional<int> sign(const Expr&) const;
    std::optional<bool> compareRealToZero(const Expr&, std::string_view relation) const;
    std::set<std::string> symbols(const Expr&) const;
    std::string zero(const Expr&);
    std::string source(const Expr&) const;
    std::string nativeSource(const Expr&) const;
    std::string plain(const Expr&, const Names& = {}) const;
    std::string latex(const Expr&, const Names& = {}) const;
    std::complex<double> numeric(const Expr&, const Bindings& = {});

private:
    nlohmann::json solveMpGmresCoordinates(const std::vector<std::size_t>& rows,
        const std::vector<std::size_t>& columns,const std::vector<Expr>& coefficients,
        const std::vector<std::string>& coordinates,const std::vector<Expr>& rhs,
        const Expr& absoluteTolerance,const Expr& relativeTolerance,unsigned digits,
        std::size_t maximumIterations,std::size_t restart,bool jacobi,bool paired,bool stabilized);
    struct Impl;
    std::unique_ptr<Impl> state_;
    Expr powerUnchecked(const Expr&, int);
    Expr expandImpl(const Expr&, std::size_t depth, bool trigonometric);
};
}
