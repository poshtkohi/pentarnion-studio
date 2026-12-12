// Included by symbolic_flint.cpp after the ACB matrix and endpoint helpers.

struct Magnitude {
    mag_t value;
    Magnitude() { mag_init(value); }
    ~Magnitude() { mag_clear(value); }
    Magnitude(const Magnitude&) = delete;
    Magnitude& operator=(const Magnitude&) = delete;
};

void appendMatrixInterval(ScalarContext& context, Json& entries, const arb_t interval, slong precision) {
    Endpoint lower, upper;
    arb_get_interval_arf(lower.value, upper.value, interval, precision);
    // Rounding outward at this threshold keeps tiny endpoints representable.
    constexpr slong endpointFloor = -4096;
    if (!arf_is_zero(lower.value) && arf_cmpabs_2exp_si(lower.value, endpointFloor) < 0) {
        if (arf_sgn(lower.value) < 0) arf_set_si_2exp_si(lower.value, -1, endpointFloor);
        else arf_zero(lower.value);
    }
    if (!arf_is_zero(upper.value) && arf_cmpabs_2exp_si(upper.value, endpointFloor) < 0) {
        if (arf_sgn(upper.value) > 0) arf_set_si_2exp_si(upper.value, 1, endpointFloor);
        else arf_zero(upper.value);
    }
    entries.push_back(exactEndpoint(context, lower.value));
    entries.push_back(exactEndpoint(context, upper.value));
}

Json matrixFunctionMetadata(std::string_view function, std::size_t rows, std::size_t bits) {
    auto result = base("rigorous_matrix_function_enclosures", "complete_for_declared_scope");
    result["function"] = function;
    result["working_precision_bits"] = bits;
    result["matrix_order"] = rows;
    return result;
}

Json matrixFunctionInconclusive(Json result, std::string_view diagnostic) {
    result["execution"] = "partial";
    result["coverage"] = "unresolved_cases_remain";
    result["evidence"] = "unchecked";
    result["outcome"] = "inconclusive";
    result["diagnostic"] = diagnostic;
    return result;
}

Json matrixFunctionBounds(ScalarContext& context, Json result, const AcbMatrix& output,
                          slong n, slong columnStart, slong precision) {
    Json entries = Json::array();
    for (slong row = 0; row < n; ++row)
        for (slong column = 0; column < n; ++column) {
            const auto entry = acb_mat_entry(output.value, row, columnStart + column);
            if (!acb_is_finite(entry))
                return matrixFunctionInconclusive(std::move(result),
                    "FLINT did not produce finite rectangles at the requested precision.");
            appendMatrixInterval(context, entries, acb_realref(entry), precision + 16);
            appendMatrixInterval(context, entries, acb_imagref(entry), precision + 16);
        }
    result["verification"] = "interval_certified";
    result["evidence"] = "interval_certified";
    result["outcome"] = "enclosed";
    result["rows"] = n * n;
    result["columns"] = 4;
    result["entries"] = std::move(entries);
    result["text"] = "Certified matrix-function rectangles in row-major order. Columns give real lower and upper bounds, then imaginary lower and upper bounds.";
    return result;
}

class RealBallMatrix {
public:
    arb_mat_t value;
    explicit RealBallMatrix(slong n) { arb_mat_init(value, n, n); }
    ~RealBallMatrix() { arb_mat_clear(value); }
    RealBallMatrix(const RealBallMatrix&) = delete;
    RealBallMatrix& operator=(const RealBallMatrix&) = delete;
    RealBallMatrix(RealBallMatrix&& rhs) noexcept : RealBallMatrix(0) {
        arb_mat_swap(value, rhs.value);
    }
};

void exactMatrixInfinityNorm(const Mat& matrix, slong n, fmpq_t result) {
    fmpq_zero(result);
    Rational magnitude;
    for (slong i = 0; i < n; ++i) {
        Rational rowSum;
        for (slong j = 0; j < n; ++j) {
            fmpq_abs(magnitude.value, fmpq_mat_entry(matrix.value, i, j));
            fmpq_add(rowSum.value, rowSum.value, magnitude.value);
        }
        if (fmpq_cmp(rowSum.value, result) > 0) fmpq_set(result, rowSum.value);
    }
}

std::size_t principalMatrixSeriesDegree(const Magnitude& radius, slong bits, Magnitude& tail) {
    std::size_t low = 0;
    std::size_t high = 4096;
    while (low < high) {
        const auto middle = (low + high) / 2;
        mag_geom_series(tail.value, radius.value, static_cast<ulong>(middle + 1));
        if (mag_cmp_2exp_si(tail.value, -bits) <= 0) high = middle;
        else low = middle + 1;
    }
    mag_geom_series(tail.value, radius.value, static_cast<ulong>(low + 1));
    return low;
}

enum class PrincipalMatrixFunction { SquareRoot, InverseSquareRoot, Logarithm };

void evaluatePrincipalScalar(PrincipalMatrixFunction function, arb_t output, const arb_t input,
                             slong precision) {
    switch (function) {
    case PrincipalMatrixFunction::SquareRoot: arb_sqrt(output, input, precision); break;
    case PrincipalMatrixFunction::InverseSquareRoot: arb_rsqrt(output, input, precision); break;
    case PrincipalMatrixFunction::Logarithm: arb_log(output, input, precision); break;
    }
}

RealBallMatrix principalMatrixPolynomial(ScalarContext& context, const RealBallMatrix& reduced,
                                         slong n, slong prec, std::size_t degree,
                                         PrincipalMatrixFunction function) {
    const auto dimension = static_cast<std::size_t>(n);
    std::vector<Ball> coefficients(degree + 1);
    if (function == PrincipalMatrixFunction::SquareRoot) {
        arb_one(coefficients.front().value);
        if (degree) {
            auto first = coefficients[1].value;
            arb_set_si(first, -1);
            arb_mul_2exp_si(first, first, -1);
        }
        for (std::size_t k = 2; k <= degree; ++k) {
            arb_mul_ui(coefficients[k].value, coefficients[k-1].value, 2*k - 3, prec);
            arb_div_ui(coefficients[k].value, coefficients[k].value, 2*k, prec);
        }
    } else if (function == PrincipalMatrixFunction::InverseSquareRoot) {
        // (I-B)^(-1/2) has constant term one and coefficients
        // c_k = c_(k-1) * (2k-1)/(2k), so each coefficient is at most one.
        arb_one(coefficients.front().value);
        for (std::size_t k = 1; k <= degree; ++k) {
            arb_mul_ui(coefficients[k].value, coefficients[k-1].value, 2*k - 1, prec);
            arb_div_ui(coefficients[k].value, coefficients[k].value, 2*k, prec);
        }
    } else {
        Ball minusOne;
        arb_set_si(minusOne.value, -1);
        for (std::size_t k = 1; k <= degree; ++k)
            arb_div_ui(coefficients[k].value, minusOne.value, k, prec);
    }

    // Rectangular splitting uses at most 32 initial powers and 128 block
    // products even at the maximum degree. Arb encloses input and roundoff.
    const auto width = std::min<std::size_t>(32, degree + 1);
    std::vector<RealBallMatrix> powers;
    powers.reserve(width + 1);
    powers.emplace_back(n);
    arb_mat_one(powers.front().value);
    for (std::size_t k = 1; k <= width; ++k) {
        context.tick(dimension * dimension * dimension);
        powers.emplace_back(n);
        arb_mat_mul_classical(powers.back().value, powers[k-1].value, reduced.value, prec);
    }
    RealBallMatrix sum(n), product(n);
    for (auto group = degree / width + 1; group-- > 0;) {
        if (group != degree / width) {
            context.tick(dimension * dimension * dimension);
            arb_mat_mul_classical(product.value, sum.value, powers.back().value, prec);
            arb_mat_swap(sum.value, product.value);
        }
        const auto start = group * width;
        const auto count = std::min(width, degree - start + 1);
        context.tick(dimension * dimension * count);
        for (std::size_t k = 0; k < count; ++k)
            arb_mat_scalar_addmul_arb(sum.value, powers[k].value, coefficients[start + k].value, prec);
    }
    return sum;
}

Json principalRealMatrixFunction(ScalarContext& context, std::string_view function,
                                 std::size_t rows, std::size_t bits,
                                 const Json& real, const Json& imaginary) {
    const auto n = static_cast<slong>(rows);
    const auto prec = static_cast<slong>(bits + 32);
    const auto kind = function == "sqrt" ? PrincipalMatrixFunction::SquareRoot
        : function == "invsqrt" ? PrincipalMatrixFunction::InverseSquareRoot
        : PrincipalMatrixFunction::Logarithm;
    auto result = matrixFunctionMetadata(function, rows, bits);
    Mat input(n);
    bool diagonal = true;
    Rational coefficient;
    context.tick(rows * rows * (bits / 16 + 8));
    for (slong i = 0; i < n; ++i)
        for (slong j = 0; j < n; ++j) {
            const auto index = static_cast<std::size_t>(i * n + j);
            auto entry = fmpq_mat_entry(input.value, i, j);
            readRational(context, real.at(index), entry, 4096);
            diagonal = diagonal && (i == j || fmpq_is_zero(entry));
            if (!imaginary.empty()) {
                readRational(context, imaginary.at(index), coefficient.value, 4096);
                if (!fmpq_is_zero(coefficient.value))
                    throw Error(1, "Principal matrix functions require a real symmetric positive definite input.");
            }
        }
    if (context.approximate() || !context.conditions().empty())
        throw Error(1, "Principal matrix functions require closed exact rational coefficients with resolved domain conditions.");
    result["leading_principal_minors"] = exactSpdLeadingMinors(context, input, rows,
                                                               "The principal matrix function input");
    result["branch"] = "principal_real_spd";
    AcbMatrix enclosed(n);
    if (diagonal) {
        result["method"] = "Exact Sylvester check and FLINT Arb scalar functions on a positive diagonal";
        for (slong i = 0; i < n; ++i) {
            Ball value;
            arb_set_fmpq(value.value, fmpq_mat_entry(input.value, i, i), prec);
            auto output = acb_realref(acb_mat_entry(enclosed.value, i, i));
            evaluatePrincipalScalar(kind, output, value.value, prec);
        }
        return matrixFunctionBounds(context, std::move(result), enclosed, n, 0, prec);
    }

    result["method"] = "Exact SPD spectral bounds and FLINT Arb matrix Taylor enclosure";
    Mat inverse(n), product(n);
    context.tick(3 * rows * rows * rows);
    if (!fmpq_mat_inv(inverse.value, input.value))
        throw Error(4, "Exact inversion failed for a certified positive definite matrix.");
    fmpq_mat_mul(product.value, input.value, inverse.value);
    if (!fmpq_mat_is_one(product.value))
        throw Error(4, "The exact matrix inverse failed independent multiplication verification.");

    // For symmetric A, the infinity row norm bounds the largest eigenvalue.
    // The inverse norm similarly bounds the reciprocal of the smallest.
    Rational upper, lower, center, radius, cap, one;
    exactMatrixInfinityNorm(input, n, upper.value);
    exactMatrixInfinityNorm(inverse, n, lower.value);
    fmpq_inv(lower.value, lower.value);
    fmpq_add(center.value, upper.value, lower.value);
    fmpq_sub(radius.value, upper.value, lower.value);
    fmpq_div(radius.value, radius.value, center.value);
    fmpq_div_2exp(center.value, center.value, 1);
    fmpq_set_ui(cap.value, 15, 16);
    result["spectral_interval"] = Json::array({
        flintText(fmpq_get_str(nullptr, 10, lower.value)), flintText(fmpq_get_str(nullptr, 10, upper.value))});
    result["normalized_radius_upper"] = flintText(fmpq_get_str(nullptr, 10, radius.value));
    if (fmpq_cmp(radius.value, cap.value) > 0)
        return matrixFunctionInconclusive(std::move(result),
            "The certified spectral interval is too wide for the bounded matrix Taylor calculation.");

    // B=I-A/c and ||B||_2 is at most radius. The absolute Taylor
    // coefficients are bounded by one, so the geometric norm tail
    // bounds the error in every matrix entry.
    RealBallMatrix reduced(n);
    fmpq_one(one.value);
    for (slong i = 0; i < n; ++i)
        for (slong j = 0; j < n; ++j) {
            fmpq_div(coefficient.value, fmpq_mat_entry(input.value, i, j), center.value);
            if (i == j) fmpq_sub(coefficient.value, one.value, coefficient.value);
            else fmpq_neg(coefficient.value, coefficient.value);
            arb_set_fmpq(arb_mat_entry(reduced.value, i, j), coefficient.value, prec);
        }

    Ball radiusBall, scale;
    arb_set_fmpq(radiusBall.value, radius.value, prec);
    Magnitude radiusUpper, tail;
    arb_get_mag(radiusUpper.value, radiusBall.value);
    const auto degree = principalMatrixSeriesDegree(radiusUpper, prec, tail);
    auto approximation = principalMatrixPolynomial(context, reduced, n, prec, degree, kind);
    arb_set_fmpq(scale.value, center.value, prec);
    evaluatePrincipalScalar(kind, scale.value, scale.value, prec);
    result["series_terms"] = degree;
    result["tail_target_met"] = mag_cmp_2exp_si(tail.value, -prec) <= 0;
    for (slong i = 0; i < n; ++i)
        for (slong j = 0; j < n; ++j) {
            auto value = arb_mat_entry(approximation.value, i, j);
            // Inflate the normalized approximation before applying the exact-real scale.
            arb_add_error_mag(value, tail.value);
            if (kind != PrincipalMatrixFunction::Logarithm) arb_mul(value, value, scale.value, prec);
            else if (i == j) arb_add(value, value, scale.value, prec);
            arb_set(acb_realref(acb_mat_entry(enclosed.value, i, j)), value);
        }
    return matrixFunctionBounds(context, std::move(result), enclosed, n, 0, prec);
}

Json complexMatrixFunction(ScalarContext& context, const Json& request) {
    const auto function = request.value("function", std::string{});
    const bool phi = function == "phi1";
    const bool exponential = function == "exp";
    const bool circular = function == "sin" || function == "cos";
    const bool hyperbolic = function == "sinh" || function == "cosh";
    const bool principal = function == "sqrt" || function == "invsqrt" || function == "log";
    if (!phi && !exponential && !circular && !hyperbolic && !principal)
        throw Error(1, "Matrix functions support exp, sin, cos, sinh, cosh, phi1 and principal SPD sqrt/invsqrt/log.");

    const auto rows = request.value("rows", std::size_t{});
    const auto bits = request.value("bits", std::size_t{128});
    if (rows < 1 || rows > 8 || request.value("columns", std::size_t{}) != rows ||
        bits < 32 || bits > 2048 || context.approximate() || context.complex())
        throw Error(1, "Supply exact rational square matrices of order 1..8 and 32..2048 working bits.");
    const auto& real = request.at("entries");
    const auto imaginary = request.value("imaginary", Json::array());
    if (!real.is_array() || !imaginary.is_array() || real.size() != rows * rows ||
        (request.contains("imaginary") && imaginary.size() != real.size()))
        throw Error(1, "The real and imaginary parts must have matching square matrix shapes.");
    if (principal) return principalRealMatrixFunction(context, function, rows, bits, real, imaginary);

    const auto n = static_cast<slong>(rows);
    const auto precision = static_cast<slong>(bits);
    const auto order = exponential ? n : 2 * n;
    AcbMatrix input(order), output(order);
    ComplexBall coefficient;
    Rational fraction;
    context.tick(rows * rows * (bits / 16 + 8));
    for (slong i = 0; i < n; ++i)
        for (slong j = 0; j < n; ++j) {
            const auto index = static_cast<std::size_t>(i * n + j);
            readRational(context, real.at(index), fraction.value, 4096);
            arb_set_fmpq(acb_realref(coefficient.value), fraction.value, precision);
            if (!imaginary.empty()) {
                readRational(context, imaginary.at(index), fraction.value, 4096);
                arb_set_fmpq(acb_imagref(coefficient.value), fraction.value, precision);
            }
            if (exponential || phi) acb_set(acb_mat_entry(input.value, i, j), coefficient.value);
            else {
                acb_set(acb_mat_entry(input.value, i, n + j), coefficient.value);
                if (circular) acb_neg(acb_mat_entry(input.value, n + i, j), coefficient.value);
                else acb_set(acb_mat_entry(input.value, n + i, j), coefficient.value);
            }
        }
    if (context.approximate() || !context.conditions().empty())
        throw Error(1, "Matrix functions require closed exact rational coefficients with resolved domain conditions.");
    if (phi)
        for (slong i = 0; i < n; ++i) acb_one(acb_mat_entry(input.value, i, n + i));

    Magnitude norm;
    acb_mat_bound_inf_norm(norm.value, input.value);
    if (mag_cmp_2exp_si(norm.value, 8) > 0)
        throw Error(7, "The matrix exponential block infinity norm bound exceeds 256.");
    const auto workOrder = static_cast<std::size_t>(order);
    context.tick(workOrder * workOrder * workOrder * (12 + bits / 64));
    acb_mat_exp(output.value, input.value, precision);
    context.tick(rows * rows * 16);

    const auto columnStart = phi || function == "sin" || function == "sinh" ? n : 0;
    auto result = matrixFunctionMetadata(function, rows, bits);
    result["method"] = "FLINT ACB matrix exponential with exact outward dyadic endpoints";
    return matrixFunctionBounds(context, std::move(result), output, n, columnStart, precision);
}
