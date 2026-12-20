#include "special_algebras.hpp"
#include "special_functions.hpp"

#include <Eigen/Core>
#include <Eigen/Eigenvalues>
#include <Eigen/LU>
#include <algorithm>
#include <cmath>
#include <complex>
#include <limits>
#include <string>
#include <vector>

namespace penta::algebra {
namespace {
using Complex = std::complex<double>;
using Vector = Eigen::VectorXd;
using Matrix = Eigen::MatrixXd;
using CVector = Eigen::VectorXcd;
using CMatrix = Eigen::MatrixXcd;

double finite(long double value) {
    if (!std::isfinite(value) || std::abs(value) > std::numeric_limits<double>::max())
        throw std::overflow_error("Special-function algebra coefficient is not representable.");
    return static_cast<double>(value);
}

double realDerivative(std::string_view name, double argument, std::span<const double> parameters) {
    const Complex result = special_math::derivative(name, Complex(argument, 0), parameters);
    if (result.imag() != 0)
        throw std::domain_error("The special-function derivative has no real value on this branch.");
    return finite(result.real());
}

// For v = scale * direction with direction^2 = square * 1, return
// f(a + v) = constant * 1 + amplitude * direction.
// Its three cases are the complex, split-complex and dual-number calculus.
struct SliceValue { double constant; long double amplitude; };
SliceValue evaluateSlice(std::string_view name, double a, double scale,
                         long double square, std::span<const double> parameters) {
    if (scale == 0)
        return {special_math::evaluateReal(name, a, parameters), 0};
    if (square == 0) {
        const auto value = special_math::evaluateReal(name, a, parameters);
        return {value, static_cast<long double>(scale) * realDerivative(name, a, parameters)};
    }

    const long double root = std::sqrt(std::abs(square));
    const double shift = finite(static_cast<long double>(scale) * root);
    if (square < 0) {
        if (shift == 0) {
            const auto value = special_math::evaluateReal(name, a, parameters);
            return {value, static_cast<long double>(scale) * realDerivative(name, a, parameters)};
        }
        const Complex value = special_math::evaluate(name, Complex(a, shift), parameters);
        return {finite(value.real()), static_cast<long double>(value.imag()) / root};
    }

    const auto plus = finite(static_cast<long double>(a) + shift);
    const auto minus = finite(static_cast<long double>(a) - shift);
    if (plus == minus) {
        const auto value = special_math::evaluateReal(name, a, parameters);
        return {value, static_cast<long double>(scale) * realDerivative(name, a, parameters)};
    }
    const auto fPlus = static_cast<long double>(special_math::evaluateReal(name, plus, parameters));
    const auto fMinus = static_cast<long double>(special_math::evaluateReal(name, minus, parameters));
    // Compute the mean and divided difference without overflowing a binary64 sum.
    return {finite(fPlus / 2 + fMinus / 2), (fPlus / 2 - fMinus / 2) / root};
}

bool proved(const universal::Property& property) {
    return property.value && property.evidence == universal::Evidence::ProvedExact;
}

using universal::Element;
using universal::Definition;

Vector coefficients(const Element& value) {
    return Eigen::Map<const Vector>(value.coefficients().data(),
                                    static_cast<Eigen::Index>(value.coefficients().size()));
}

Element makeElement(const Element& prototype, const Vector& coordinates) {
    std::vector<double> result(static_cast<std::size_t>(coordinates.size()));
    for (Eigen::Index i = 0; i < coordinates.size(); ++i)
        result[static_cast<std::size_t>(i)] = finite(coordinates(i));
    return Element(prototype.definition(), std::move(result));
}

// Return the scalar-square coefficient of a normalized vector in an already
// established quadratic subalgebra. The full residual protects the binary64
// embedding against badly conditioned representations.
long double scalarSquare(const Definition& definition, const Vector& direction,
                         const Vector& unit) {
    const auto n = definition.dimension();
    std::vector<long double> square(n), scale(n);
    for (const auto& term : definition.terms()) {
        const long double contribution = static_cast<long double>(direction(static_cast<Eigen::Index>(term.left)))
            * direction(static_cast<Eigen::Index>(term.right)) * term.coefficient;
        square[term.output] += contribution;
        scale[term.output] += std::abs(contribution);
    }
    Eigen::Index pivot = 0;
    unit.cwiseAbs().maxCoeff(&pivot);
    const auto scalar = square[static_cast<std::size_t>(pivot)] / unit(pivot);
    const auto epsilon = 1024 * std::numeric_limits<double>::epsilon();
    for (std::size_t k = 0; k < n; ++k) {
        const long double expected = scalar * unit(static_cast<Eigen::Index>(k));
        if (std::abs(square[k] - expected) > epsilon * (1 + scale[k] + std::abs(expected)))
            throw std::domain_error("The quadratic functional calculus lost its scalar-square identity.");
    }
    return scalar;
}

Element centeredSlice(std::string_view name, const Element& argument, const Vector& unit,
                      double center, std::span<const double> parameters) {
    const auto input = coefficients(argument);
    Vector pure(input.size());
    for (Eigen::Index i = 0; i < input.size(); ++i)
        pure(i) = finite(static_cast<long double>(input(i)) - static_cast<long double>(center) * unit(i));
    const double magnitude = pure.cwiseAbs().maxCoeff();
    if (magnitude == 0)
        return Element::scalar(argument.definition(), special_math::evaluateReal(name, center, parameters));

    const Vector direction = pure / magnitude;
    const long double square = scalarSquare(*argument.definition(), direction, unit);
    const auto image = evaluateSlice(name, center, magnitude, square, parameters);
    Vector result(unit.size());
    for (Eigen::Index i = 0; i < result.size(); ++i)
        result(i) = finite(static_cast<long double>(image.constant) * unit(i) +
                           image.amplitude * direction(i));
    return makeElement(argument, result);
}

Matrix denseLeftMatrix(const Element& argument) {
    const auto width = static_cast<Eigen::Index>(argument.definition()->dimension());
    const auto values = universal::leftMatrix(argument);
    using RowMatrix = Eigen::Matrix<double, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor>;
    return Eigen::Map<const RowMatrix>(values.data(), width, width);
}

// The cyclic subalgebra generated by x and its unit is associative whenever
// the table has certified power-associativity. Restrict L_x to this space;
// using the full L_x in a nonassociative algebra would be mathematically wrong.
Element spectralFunction(std::string_view name, const Element& argument, const Vector& unit,
                         std::span<const double> parameters) {
    const auto n = unit.size();
    const double unitNorm = unit.stableNorm();
    if (!(unitNorm > 0) || !std::isfinite(unitNorm))
        throw std::domain_error("The validated unit has an unrepresentable coordinate norm.");
    const Vector first = unit / unitNorm;
    const Vector input = coefficients(argument);
    const double center = finite(input.dot(first) / unitNorm);
    Vector centered(input.size());
    for (Eigen::Index i = 0; i < input.size(); ++i)
        centered(i) = finite(static_cast<long double>(input(i)) - static_cast<long double>(center) * unit(i));
    const double inputScale = centered.cwiseAbs().maxCoeff();
    if (inputScale == 0)
        return Element::scalar(argument.definition(), special_math::evaluateReal(name, center, parameters));

    const auto shifted = makeElement(argument, centered / inputScale);
    Matrix generator = denseLeftMatrix(shifted);
    const double operatorScale = generator.cwiseAbs().maxCoeff();
    if (!(operatorScale > 0) || !std::isfinite(operatorScale))
        throw std::domain_error("Unable to construct the cyclic subalgebra matrix.");
    generator /= operatorScale;
    const long double scaling = static_cast<long double>(inputScale) * operatorScale;

    Matrix basis = Matrix::Zero(n, n);
    basis.col(0) = first;
    Eigen::Index dimension = 1;
    const double tolerance = 256 * std::numeric_limits<double>::epsilon() * static_cast<double>(n);
    while (dimension < n) {
        Vector candidate = generator * basis.col(dimension - 1);
        const double originalNorm = candidate.stableNorm();
        for (int pass = 0; pass < 2; ++pass)
            candidate -= basis.leftCols(dimension) *
                         (basis.leftCols(dimension).transpose() * candidate).eval();
        const double residual = candidate.stableNorm();
        if (residual <= tolerance * std::max(originalNorm, std::numeric_limits<double>::min()))
            break;
        basis.col(dimension) = candidate / residual;
        ++dimension;
    }
    const Matrix q = basis.leftCols(dimension);
    const Matrix projected = q.transpose() * generator * q;
    if ((generator * q - q * projected).norm() > tolerance * (1 + generator.norm()))
        throw std::domain_error("A stable cyclic subalgebra could not be isolated.");

    if (dimension == 1)
        throw std::domain_error("The non-scalar argument is too close to a scalar for stable functional calculus.");
    if (dimension == 2) {
        // The two-dimensional cyclic algebra is automatically quadratic.
        const double quadraticCenter = finite(static_cast<long double>(center) +
                                               scaling * projected.trace() / 2);
        return centeredSlice(name, argument, unit, quadraticCenter, parameters);
    }

    Eigen::ComplexEigenSolver<Matrix> decomposition(projected, true);
    if (decomposition.info() != Eigen::Success)
        throw std::domain_error("Special-function eigenvalue decomposition did not converge.");
    const CMatrix eigenvectors = decomposition.eigenvectors();
    const CVector eigenvalues = decomposition.eigenvalues();
    Eigen::FullPivLU<CMatrix> factorization(eigenvectors);
    if (!factorization.isInvertible() || factorization.rcond() < 1e-9)
        throw std::domain_error("The one-element functional calculus requires a well-conditioned diagonalizable cyclic algebra.");
    const CMatrix residual = projected.cast<Complex>() * eigenvectors -
                             eigenvectors * eigenvalues.asDiagonal();
    if (residual.norm() > 1024 * tolerance * (1 + projected.norm()) * eigenvectors.norm())
        throw std::domain_error("The special-function eigensystem failed its residual check.");
    CVector seed = CVector::Zero(dimension);
    seed(0) = unitNorm;
    const CVector weights = factorization.solve(seed);
    CVector transformed(dimension);
    for (Eigen::Index i = 0; i < dimension; ++i) {
        const double lambdaReal = finite(static_cast<long double>(center) + scaling * eigenvalues(i).real());
        const double lambdaImag = finite(scaling * eigenvalues(i).imag());
        const auto eigenvalue = Complex(lambdaReal, lambdaImag);
        // Real eigenvalues must remain on a real-valued branch, as required
        // for a real algebra whose generated algebra has no extra direction.
        const auto image = lambdaImag == 0
            ? Complex(special_math::evaluateReal(name, lambdaReal, parameters), 0)
            : special_math::evaluate(name, eigenvalue, parameters);
        transformed(i) = image * weights(i);
    }
    const CVector result = q.cast<Complex>() * (eigenvectors * transformed);
    if (!result.allFinite() ||
        result.imag().norm() > 1e-8 * (1 + result.real().norm()))
        throw std::domain_error("The evaluated special function has no reliable real-algebra result.");
    return makeElement(argument, result.real());
}
}

Pentarnion specialFunction(std::string_view name, const Pentarnion& argument,
                           std::span<const double> parameters) {
    try {
        const auto& input = argument.coefficients();
        const double radius = std::hypot(std::hypot(input[1], input[2]), std::hypot(input[3], input[4]));
        if (!std::isfinite(radius))
            throw std::overflow_error("The pentarnion pure-part length is unrepresentable.");
        const auto image = evaluateSlice(name, input[0], radius, -1, parameters);
        Coefficients output{};
        output[0] = image.constant;
        if (radius != 0)
            for (std::size_t i = 1; i < output.size(); ++i)
                output[i] = finite(image.amplitude * (static_cast<long double>(input[i]) / radius));
        return Pentarnion(argument.context(), output);
    } catch (const std::domain_error& error) {
        throw AlgebraError("R3011", error.what());
    } catch (const std::overflow_error& error) {
        throw AlgebraError("R3001", error.what());
    }
}

namespace universal {
namespace {
// Polynomial families require only a finite recurrence in the one-element
// algebra and work even when its multiplication operator is defective.
std::optional<Element> algebraPolynomial(std::string_view name, const Element& x,
                                         std::span<const double> parameters) {
    const auto* descriptor=special_math::find(name);
    if (!descriptor) return {};
    using enum special_math::Function;
    const auto family=descriptor->operation;
    if (family!=Legendre && family!=ChebyshevT && family!=ChebyshevU &&
        family!=Hermite && family!=Laguerre) return {};
    if (parameters.size()!=1 || !std::isfinite(parameters[0]) || parameters[0]<0 ||
        parameters[0]>10000 || std::trunc(parameters[0])!=parameters[0])
        throw std::domain_error("Orthogonal polynomial degree must be an integer from 0 to 10000.");
    const auto degree=static_cast<unsigned>(parameters[0]);
    constexpr std::size_t workLimit=10000000;
    if (degree && x.definition()->terms().size()>workLimit/degree)
        throw std::domain_error("The algebra polynomial recurrence exceeds its bounded product workload.");
    auto previous=Element::scalar(x.definition(),1);
    if (degree==0) return previous;
    auto value=x;
    if (family==ChebyshevU || family==Hermite) value=scale(x,2);
    if (family==Laguerre) value=subtract(previous,x);
    for (unsigned i=1;i<degree;++i) {
        const double n=static_cast<double>(i);
        double az=2, a0=0, b=-1, divisor=1;
        if (family==Legendre) { az=2*n+1; b=-n; divisor=n+1; }
        if (family==Hermite) b=-2*n;
        if (family==Laguerre) { az=-1; a0=2*n+1; b=-n; divisor=n+1; }
        auto numerator=add(scale(multiply(x,value),az),scale(previous,b));
        if (a0!=0) numerator=add(numerator,scale(value,a0));
        auto next=divideByReal(numerator,divisor);
        previous=std::move(value);
        value=std::move(next);
    }
    return value;
}
}
Element specialFunction(std::string_view name, const Element& argument,
                        std::span<const double> parameters) {
    try {
        const auto& definition = *argument.definition();
        if (definition.unit().empty() || !proved(definition.properties().unital) ||
            (!proved(definition.properties().associative) && !proved(definition.properties().powerAssociative)))
            throw std::domain_error("Whole-element special functions require a proved unital, power-associative algebra.");
        if (auto polynomial=algebraPolynomial(name,argument,parameters)) return *polynomial;
        const auto& input = argument.coefficients();
        const Vector unit = Eigen::Map<const Vector>(definition.unit().data(),
                                                    static_cast<Eigen::Index>(definition.dimension()));
        const auto& kind = definition.builtinKind();
        if (kind == "complex") {
            const auto value = special_math::evaluate(name, Complex(input[0], input[1]), parameters);
            return Element(argument.definition(), {finite(value.real()), finite(value.imag())});
        }
        if (kind == "real") return Element::scalar(argument.definition(), special_math::evaluateReal(name, input[0], parameters));
        if (kind == "quaternion" || kind == "octonion" || kind == "sedenion") {
            double radius = 0;
            for (std::size_t i = 1; i < input.size(); ++i) radius = std::hypot(radius, input[i]);
            if (!std::isfinite(radius)) throw std::overflow_error("The pure-part length is unrepresentable.");
            const auto image = evaluateSlice(name, input[0], radius, -1, parameters);
            std::vector<double> output(input.size());
            output[0] = image.constant;
            if (radius != 0)
                for (std::size_t i = 1; i < input.size(); ++i)
                    output[i] = finite(image.amplitude * (static_cast<long double>(input[i]) / radius));
            return Element(argument.definition(), std::move(output));
        }
        if (kind == "dual" || kind == "split_complex" || kind == "split_quaternion")
            return centeredSlice(name, argument, unit, input[0], parameters);
        if (kind == "dual_quaternion") {
            // Write X = a + eps*b with central eps and eps^2=0. Its value
            // is f(a) + eps*Df(a)[b], including directions outside a's slice.
            const double radius = std::hypot(std::hypot(input[1], input[2]), input[3]);
            if (!std::isfinite(radius))
                throw std::overflow_error("The quaternion pure-part length is unrepresentable.");
            std::vector<double> output(8);
            if (radius == 0) {
                output[0] = special_math::evaluateReal(name, input[0], parameters);
                const double slope = realDerivative(name, input[0], parameters);
                for (std::size_t i=0;i<4;++i)
                    output[i+4]=finite(static_cast<long double>(slope)*input[i+4]);
            } else {
                const Complex z(input[0], radius);
                const auto value=special_math::evaluate(name,z,parameters);
                const auto slope=special_math::derivative(name,z,parameters);
                long double radialDerivative=0;
                for (std::size_t i=1;i<4;++i)
                    radialDerivative+=static_cast<long double>(input[i])/radius*input[i+4];
                const std::complex<long double> product = std::complex<long double>(slope.real(),slope.imag()) *
                    std::complex<long double>(input[4],radialDerivative);
                output[0]=finite(value.real());
                output[4]=finite(product.real());
                for (std::size_t i=1;i<4;++i) {
                    const long double direction=static_cast<long double>(input[i])/radius;
                    output[i]=finite(direction*value.imag());
                    output[i+4]=finite(direction*product.imag()+
                        (static_cast<long double>(input[i+4])-direction*radialDerivative)*
                        (static_cast<long double>(value.imag())/radius));
                }
            }
            return Element(argument.definition(),std::move(output));
        }
        if (kind == "matrix2" || kind == "jordan_sym2")
            return centeredSlice(name, argument, unit, finite(static_cast<long double>(input.front()) / 2 +
                                                                static_cast<long double>(input.back()) / 2), parameters);

        const auto& trace = definition.quadraticTrace();
        if (!trace.empty()) {
            long double center = 0;
            for (std::size_t i = 0; i < input.size(); ++i)
                center += static_cast<long double>(input[i]) * trace[i];
            return centeredSlice(name, argument, unit, finite(center), parameters);
        }
        return spectralFunction(name, argument, unit, parameters);
    } catch (const std::domain_error& error) {
        throw Error("A4030", error.what());
    } catch (const std::overflow_error& error) {
        throw Error("A4002", error.what());
    }
}
}
}
