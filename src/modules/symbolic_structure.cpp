#include "symbolic_structure.hpp"
#include "symbolic_quadratic_field.hpp"
#include "symbolic_polynomials.hpp"

#include <array>

#include <nlohmann/json.hpp>

#include <bit>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <iterator>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace penta::symbolic::core {
namespace {
using Json = nlohmann::json;
using Vector = std::vector<Expr>;
using Row = std::map<std::size_t, Expr>;

struct Coefficient {
    std::size_t output;
    Expr value;
};

Expr readRational(ScalarContext& context, const Json& value) {
    if (value.is_string()) {
        std::string_view source = value.get_ref<const std::string&>();
        if (source.size() > 2 && source.front() == '(' && source.back() == ')')
            source = source.substr(1, source.size() - 2);
        return context.rational(source);
    }
    if (value.is_number_integer()) return context.rational(value.dump());
    throw Error(1, "Structure operations require exact rational coefficients and coordinates.");
}

std::size_t coordinate(const Json& entry, std::size_t dimension) {
    if (!entry.is_number_integer()) throw Error(1, "Algebra table indices must be integers.");
    const auto index = entry.get<std::size_t>();
    if (index >= dimension) throw Error(1, "Algebra table index lies outside its dimension.");
    return index;
}

class Table {
public:
    Table(ScalarContext& context, const Json& request)
        : context_(context), dimension_(request.at("dimension").get<std::size_t>()) {
        if (dimension_ == 0 || dimension_ > 64) throw Error(1, "Algebra dimension must lie in 1..64.");
        if (request.value("coefficient_domain", std::string("rational")) != "rational" || context_.approximate())
            throw Error(1, "Structure operations currently support immutable rational tables only.");
        products_.resize(dimension_ * dimension_);
        const auto& terms = request.at("terms");
        if (!terms.is_array() || terms.size() > 65536)
            throw Error(7, "Algebra structure input exceeds its multiplication-table work bound.");
        std::set<std::tuple<std::size_t, std::size_t, std::size_t>> seen;
        for (const auto& term : terms) {
            context_.tick();
            if (!term.is_array() || term.size() != 4)
                throw Error(1, "Each algebra term needs two input indices, an output index and an exact coefficient.");
            const auto left = coordinate(term[0], dimension_);
            const auto right = coordinate(term[1], dimension_);
            const auto output = coordinate(term[2], dimension_);
            if (!seen.emplace(left, right, output).second)
                throw Error(1, "Duplicate structure coefficient for the same ordered basis product.");
            auto value = readRational(context_, term[3]);
            if (!context_.isZero(value))
                products_[left * dimension_ + right].push_back({output, std::move(value)});
        }
    }

    std::size_t dimension() const { return dimension_; }
    const std::vector<Coefficient>& product(std::size_t left, std::size_t right) const {
        return products_[left * dimension_ + right];
    }

    Vector multiply(const Vector& left, const Vector& right) const {
        Vector result(dimension_, context_.integer(0));
        for (std::size_t a = 0; a < dimension_; ++a) {
            context_.tick();
            if (context_.isZero(left[a])) continue;
            for (std::size_t b = 0; b < dimension_; ++b) {
                if (context_.isZero(right[b]) || product(a, b).empty()) continue;
                const auto scale = context_.mul(left[a], right[b]);
                for (const auto& coefficient : product(a, b))
                    result[coefficient.output] = context_.add(result[coefficient.output],
                        context_.mul(scale, coefficient.value));
            }
        }
        return result;
    }

private:
    ScalarContext& context_;
    std::size_t dimension_;
    std::vector<std::vector<Coefficient>> products_;
};

void coefficient(ScalarContext& context, Row& row, std::size_t column, const Expr& value, bool subtract) {
    if (context.isZero(value)) return;
    const auto found = row.find(column);
    if (found == row.end()) {
        row.emplace(column, subtract ? context.neg(value) : value);
        return;
    }
    auto combined = subtract ? context.sub(found->second, value) : context.add(found->second, value);
    if (context.isZero(combined)) row.erase(found);
    else found->second = std::move(combined);
}

class Kernel {
public:
    Kernel(ScalarContext& context, std::size_t width) : context_(context), width_(width) {}

    // Eliminate each streamed row against the stored pivots. Increasing pivot
    // columns give a triangular system for back substitution over Q.
    bool insert(Row row) {
        row = reduce(std::move(row));
        if (row.empty()) return false;
        const auto column = row.begin()->first;
        const auto leading = row.begin()->second;
        row.begin()->second = context_.integer(1);
        for (auto current = std::next(row.begin()); current != row.end(); ++current)
            current->second = context_.div(current->second, leading);
        pivots_.emplace(column, std::move(row));
        return true;
    }

    bool contains(Row row) const { return reduce(std::move(row)).empty(); }

    std::size_t rank() const { return pivots_.size(); }
    bool fullRank() const { return rank() == width_; }

    std::vector<std::size_t> freeColumns() const {
        std::vector<std::size_t> columns;
        columns.reserve(width_ - rank());
        for (std::size_t column = 0; column < width_; ++column)
            if (!pivots_.contains(column)) columns.push_back(column);
        return columns;
    }

    std::vector<Vector> basis() {
        const std::size_t nullity = width_ - rank();
        if (width_ * nullity > 4096) throw Error(7, "Exact structure basis exceeds 4096 coordinates.");
        std::vector<Vector> result;
        const auto zero = context_.integer(0);
        const auto one = context_.integer(1);
        for (const auto column : freeColumns()) {
            Vector direction(width_, zero);
            direction[column] = one;
            for (auto pivot = pivots_.rbegin(); pivot != pivots_.rend(); ++pivot) {
                auto value = zero;
                for (auto term = std::next(pivot->second.begin()); term != pivot->second.end(); ++term) {
                    if (!context_.isZero(direction[term->first]))
                        value = context_.sub(value, context_.mul(term->second, direction[term->first]));
                }
                direction[pivot->first] = std::move(value);
            }
            result.push_back(std::move(direction));
        }
        return result;
    }

private:
    ScalarContext& context_;
    std::size_t width_;

    Row reduce(Row row) const {
        while (!row.empty()) {
            context_.tick();
            const auto pivot = pivots_.find(row.begin()->first);
            if (pivot == pivots_.end()) break;
            const auto leading = row.begin()->second;
            row.erase(row.begin());
            for (auto term = std::next(pivot->second.begin()); term != pivot->second.end(); ++term)
                coefficient(context_, row, term->first, context_.mul(leading, term->second), true);
        }
        return row;
    }

    std::map<std::size_t, Row> pivots_;
};

enum class Operation {
    Derivations, Centre, Commutant, LeftNucleus, MiddleNucleus, RightNucleus,
    LeftAnnihilator, RightAnnihilator, Centralizer, LeftKernel, RightKernel
};
struct OperationInfo {
    std::string_view name;
    Operation operation;
    const char* definition;
};

constexpr OperationInfo operations[]{
    {"derivations", Operation::Derivations, "D(a*b) = D(a)*b + a*D(b); entries D(output,input) in row-major order"},
    {"centre", Operation::Centre, "commutant intersected with left, middle and right nuclei"},
    {"commutant", Operation::Commutant, "x*a = a*x for every a in the algebra"},
    {"left_nucleus", Operation::LeftNucleus, "(x*a)*b = x*(a*b) for every a,b in the algebra"},
    {"middle_nucleus", Operation::MiddleNucleus, "(a*x)*b = a*(x*b) for every a,b in the algebra"},
    {"right_nucleus", Operation::RightNucleus, "(a*b)*x = a*(b*x) for every a,b in the algebra"},
    {"left_annihilator", Operation::LeftAnnihilator, "x*a = 0 for every a in the algebra"},
    {"right_annihilator", Operation::RightAnnihilator, "a*x = 0 for every a in the algebra"},
    {"centralizer", Operation::Centralizer, "x*p = p*x for the specified p"},
    {"left_kernel", Operation::LeftKernel, "p*x = 0 for the specified p"},
    {"right_kernel", Operation::RightKernel, "x*p = 0 for the specified p"}
};

void insertRows(Kernel& kernel, std::vector<Row> rows) {
    for (auto& row : rows) kernel.insert(std::move(row));
}

void derivationRows(ScalarContext& context, const Table& table, Kernel& kernel) {
    const auto n = table.dimension();
    for (std::size_t a = 0; a < n; ++a) {
        for (std::size_t b = 0; b < n; ++b) {
            context.tick();
            if (kernel.fullRank()) return;
            std::vector<Row> rows(n);
            for (const auto& term : table.product(a, b))
                for (std::size_t k = 0; k < n; ++k)
                    coefficient(context, rows[k], k * n + term.output, term.value, false);
            for (std::size_t i = 0; i < n; ++i) {
                for (const auto& term : table.product(i, b))
                    coefficient(context, rows[term.output], i * n + a, term.value, true);
                for (const auto& term : table.product(a, i))
                    coefficient(context, rows[term.output], i * n + b, term.value, true);
            }
            insertRows(kernel, std::move(rows));
        }
    }
}

void addAssociator(ScalarContext& context, const Table& table, std::vector<Row>& rows,
                   std::size_t column, std::size_t a, std::size_t b, std::size_t c) {
    for (const auto& ab : table.product(a, b))
        for (const auto& final : table.product(ab.output, c))
            coefficient(context, rows[final.output], column, context.mul(ab.value, final.value), false);
    for (const auto& bc : table.product(b, c))
        for (const auto& final : table.product(a, bc.output))
            coefficient(context, rows[final.output], column, context.mul(bc.value, final.value), true);
}

void nucleusRows(ScalarContext& context, const Table& table, Operation operation, Kernel& kernel) {
    const auto n = table.dimension();
    for (std::size_t a = 0; a < n; ++a) {
        for (std::size_t b = 0; b < n; ++b) {
            if (kernel.fullRank()) return;
            std::vector<Row> rows(n);
            for (std::size_t x = 0; x < n; ++x) {
                context.tick();
                if (operation == Operation::LeftNucleus) addAssociator(context, table, rows, x, x, a, b);
                else if (operation == Operation::MiddleNucleus) addAssociator(context, table, rows, x, a, x, b);
                else addAssociator(context, table, rows, x, a, b, x);
            }
            insertRows(kernel, std::move(rows));
        }
    }
}

void multiplicationRows(ScalarContext& context, const Table& table, Operation operation,
                        Kernel& kernel, const Vector& point) {
    const auto n = table.dimension();
    const bool commutation = operation == Operation::Commutant || operation == Operation::Centralizer;
    const bool testVariableOnLeft = commutation || operation == Operation::LeftAnnihilator ||
        operation == Operation::RightKernel;
    const bool testVariableOnRight = commutation || operation == Operation::RightAnnihilator ||
        operation == Operation::LeftKernel;
    std::vector<Row> rows(n);
    for (std::size_t a = 0; a < n; ++a) {
        context.tick();
        if (kernel.fullRank()) return;
        if (!point.empty() && context.isZero(point[a])) continue;
        for (std::size_t x = 0; x < n; ++x) {
            const auto add = [&](std::size_t left, std::size_t right, bool minus) {
                for (const auto& term : table.product(left, right))
                    coefficient(context, rows[term.output], x,
                        point.empty() ? term.value : context.mul(term.value, point[a]), minus);
            };
            if (testVariableOnLeft) add(x, a, false);
            if (testVariableOnRight) add(a, x, commutation);
        }
        if (point.empty()) {
            insertRows(kernel, std::move(rows));
            rows = std::vector<Row>(n);
        }
    }
    if (!point.empty()) insertRows(kernel, std::move(rows));
}

void verifyEquation(ScalarContext& context, const Vector& left, const Vector& right) {
    for (std::size_t i = 0; i < left.size(); ++i)
        if (!context.equal(left[i], right[i]))
            throw Error(4, "Exact algebra structure residual verification failed.");
}

Vector applyLinear(ScalarContext& context, const Vector& matrix, const Vector& vector) {
    const auto n = vector.size();
    Vector result(n, context.integer(0));
    for (std::size_t row = 0; row < n; ++row)
        for (std::size_t column = 0; column < n; ++column)
            if (!context.isZero(vector[column]) && !context.isZero(matrix[row * n + column]))
                result[row] = context.add(result[row], context.mul(matrix[row * n + column], vector[column]));
    return result;
}

void verifyBasis(ScalarContext& context, const Table& table, Operation operation,
                 const std::vector<Vector>& directions, const Vector& point) {
    const auto n = table.dimension();
    const Vector zero(n, context.integer(0));
    std::vector<Vector> basis(n, zero);
    for (std::size_t a = 0; a < n; ++a) basis[a][a] = context.integer(1);
    const auto multiply = [&](const Vector& a, const Vector& b) { return table.multiply(a, b); };
    const auto checkAssociator = [&](const Vector& a, const Vector& b, const Vector& c) {
        verifyEquation(context, multiply(multiply(a, b), c), multiply(a, multiply(b, c)));
    };
    for (const auto& x : directions) {
        context.tick();
        if (!point.empty()) {
            if (operation == Operation::Centralizer) verifyEquation(context, multiply(x, point), multiply(point, x));
            else if (operation == Operation::LeftKernel) verifyEquation(context, multiply(point, x), zero);
            else verifyEquation(context, multiply(x, point), zero);
            continue;
        }
        for (const auto& a : basis) {
            if (operation == Operation::Commutant || operation == Operation::Centre)
                verifyEquation(context, multiply(x, a), multiply(a, x));
            if (operation == Operation::LeftAnnihilator) verifyEquation(context, multiply(x, a), zero);
            if (operation == Operation::RightAnnihilator) verifyEquation(context, multiply(a, x), zero);
            if (operation == Operation::Commutant || operation == Operation::LeftAnnihilator ||
                operation == Operation::RightAnnihilator)
                continue;
            for (const auto& b : basis) {
                if (operation == Operation::Derivations) {
                    auto left = multiply(applyLinear(context, x, a), b);
                    const auto right = multiply(a, applyLinear(context, x, b));
                    for (std::size_t i = 0; i < n; ++i) left[i] = context.add(left[i], right[i]);
                    verifyEquation(context, applyLinear(context, x, multiply(a, b)), left);
                }
                if (operation == Operation::LeftNucleus || operation == Operation::Centre) checkAssociator(x, a, b);
                if (operation == Operation::MiddleNucleus || operation == Operation::Centre) checkAssociator(a, x, b);
                if (operation == Operation::RightNucleus || operation == Operation::Centre) checkAssociator(a, b, x);
            }
        }
    }
}

Json expressionEntries(ScalarContext& context, const std::vector<Expr>& expressions) {
    Json entries = Json::array();
    std::size_t bytes = 0;
    for (const auto& expression : expressions) {
        auto text = context.source(context.simplify(expression));
        bytes += text.size();
        if (bytes > 2 * 1024 * 1024) throw Error(7, "Exact structure output exceeds 2 MiB.");
        entries.push_back(std::move(text));
    }
    return entries;
}

bool algebraEquationsOperation(std::string_view name) {
    return name == "idempotent_equations" || name == "square_zero_equations" ||
        name == "singular_left_equation" || name == "singular_right_equation" ||
        name == "automorphism_equations" || name == "verify_automorphism";
}

Vector basisVector(ScalarContext& context, std::size_t dimension, std::size_t index) {
    Vector result(dimension, context.integer(0));
    result[index] = context.integer(1);
    return result;
}


Json basisChange(ScalarContext& context, const Table& table, const Json& request) {
    const auto n = table.dimension();
    if (n > 8) throw Error(7, "Exact basis changes currently support dimensions 1 through 8.");
    const auto& entries = request.at("point");
    if (!entries.is_array() || entries.size() != n * n || context.complex())
        throw Error(1, "An exact basis change requires a real n-by-n rational matrix.");

    // T maps the new coordinate column to the original coordinates.
    Matrix basis(n), identity;
    Vector flatBasis;
    identity.reserve(n);
    flatBasis.reserve(n * n);
    for (std::size_t row = 0; row < n; ++row) {
        identity.push_back(basisVector(context, n, row));
        basis[row].reserve(n);
        for (std::size_t column = 0; column < n; ++column) {
            auto value = readRational(context, entries[row * n + column]);
            basis[row].push_back(value);
            flatBasis.push_back(std::move(value));
        }
    }

    Json result{
        {"execution", "completed"}, {"representation", "exact_expression"},
        {"coverage", "one_candidate"}, {"coefficient_domain", "rational"},
        {"certificate_kind", "change_of_basis"}, {"algebra_id", request.at("algebra_id")},
        {"definition", "Columns of T are new basis vectors in old coordinates. "
                       "Product row i*n+j stores the new coordinates of the ordered pair (i,j) using zero-based indices."}
    };
    Matrix inverse;
    try {
        inverse = context.linearSolve(std::move(basis), identity);
    } catch (const Error& failure) {
        // The matrix has already been parsed as rational, so a missing pivot is an exact singularity.
        if (failure.status != 2) throw;
        result["verification"] = "failed_verification";
        result["diagnostic"] = "The exact change-of-basis matrix is singular.";
        result["invertible"] = false;
        result["products_verified"] = 0;
        return result;
    }
    Vector flatInverse;
    flatInverse.reserve(n * n);
    for (const auto& row : inverse)
        flatInverse.insert(flatInverse.end(), row.begin(), row.end());

    std::vector<Vector> newBasis;
    newBasis.reserve(n);
    for (const auto& e : identity) {
        auto column = applyLinear(context, flatBasis, e);
        verifyEquation(context, applyLinear(context, flatInverse, column), e);
        verifyEquation(context, applyLinear(context, flatBasis, applyLinear(context, flatInverse, e)), e);
        newBasis.push_back(std::move(column));
    }

    Vector products;
    products.reserve(n * n * n);
    for (const auto& left : newBasis) {
        for (const auto& right : newBasis) {
            context.tick();
            const auto originalProduct = table.multiply(left, right);
            const auto transformed = applyLinear(context, flatInverse, originalProduct);
            verifyEquation(context, applyLinear(context, flatBasis, transformed), originalProduct);
            products.insert(products.end(), transformed.begin(), transformed.end());
        }
    }

    const auto readMetadata = [&](const Json& raw, bool matrix) {
        if (!raw.is_array() || raw.size() != n)
            throw Error(1, "Source algebra metadata has the wrong dimension.");
        Vector values;
        values.reserve(matrix ? n * n : n);
        for (const auto& row : raw) {
            if (!matrix) {
                values.push_back(readRational(context, row));
                continue;
            }
            if (!row.is_array() || row.size() != n)
                throw Error(1, "Source algebra metadata must be an n-by-n matrix.");
            for (const auto& value : row) values.push_back(readRational(context, value));
        }
        return values;
    };

    const auto metadata = request.value("basis_metadata", Json::object());
    if (metadata.contains("unit") && !metadata.at("unit").is_null()) {
        const auto oldUnit = readMetadata(metadata.at("unit"), false);
        const auto unit = applyLinear(context, flatInverse, oldUnit);
        verifyEquation(context, applyLinear(context, flatBasis, unit), oldUnit);
        for (const auto& e : newBasis) {
            verifyEquation(context, table.multiply(oldUnit, e), e);
            verifyEquation(context, table.multiply(e, oldUnit), e);
        }
        result["unit"] = expressionEntries(context, unit);
    }
    if (metadata.contains("conjugation") && !metadata.at("conjugation").is_null()) {
        const auto oldConjugation = readMetadata(metadata.at("conjugation"), true);
        Matrix conjugation(n);
        for (const auto& e : newBasis) {
            const auto oldImage = applyLinear(context, oldConjugation, e);
            const auto image = applyLinear(context, flatInverse, oldImage);
            verifyEquation(context, applyLinear(context, flatBasis, image), oldImage);
            for (std::size_t row = 0; row < n; ++row) conjugation[row].push_back(image[row]);
        }
        auto rows = Json::array();
        for (const auto& row : conjugation) rows.push_back(expressionEntries(context, row));
        result["conjugation"] = std::move(rows);
    }
    if (metadata.contains("metric") && !metadata.at("metric").is_null()) {
        const auto oldMetric = readMetadata(metadata.at("metric"), true);
        Matrix metric(n);
        for (const auto& e : newBasis) {
            const auto metricVector = applyLinear(context, oldMetric, e);
            for (std::size_t row = 0; row < n; ++row) {
                auto pairing = context.integer(0);
                for (std::size_t k = 0; k < n; ++k)
                    pairing = context.add(pairing, context.mul(newBasis[row][k], metricVector[k]));
                metric[row].push_back(std::move(pairing));
            }
        }
        auto rows = Json::array();
        for (const auto& row : metric) rows.push_back(expressionEntries(context, row));
        result["metric"] = std::move(rows);
    }
    result["entries"] = expressionEntries(context, products);
    result["rows"] = n * n;
    result["columns"] = n;
    result["basis_matrix"] = expressionEntries(context, flatBasis);
    result["inverse_basis"] = expressionEntries(context, flatInverse);
    result["products_verified"] = n * n;
    result["invertible"] = true;
    result["verification"] = "exact_residual_verified";
    return result;
}


#include "symbolic_quadratic_basis.inc"

#include "symbolic_isomorphism.inc"
#include "symbolic_signed_isomorphism.inc"
#include "symbolic_rational_unital_isomorphism.inc"
#include "symbolic_split_monogenic_isomorphism.inc"
#include "symbolic_quadratic_etale_isomorphism.inc"

bool generatedClosureOperation(std::string_view operation) {
    return operation == "generated_subalgebra" || operation == "generated_left_ideal" ||
           operation == "generated_right_ideal" || operation == "generated_two_sided_ideal";
}

Json generatedClosure(ScalarContext& context, const Table& table, const Json& request,
                      const std::string& operation) {
    const auto n = table.dimension();
    if (n > 8) throw Error(7, "Exact generated algebra spaces currently support dimensions 1 through 8.");
    const auto columns = request.at("point_columns").get<std::size_t>();
    const auto& entries = request.at("point");
    if (!entries.is_array() || columns == 0 || columns > 16 || entries.size() != n * columns || context.complex())
        throw Error(1, "Use an exact real rational seed matrix with n rows and 1 through 16 columns.");

    const auto zero = context.integer(0);
    std::vector<Vector> seeds(columns, Vector(n, zero));
    for (std::size_t row = 0; row < n; ++row)
        for (std::size_t col = 0; col < columns; ++col)
            seeds[col][row] = readRational(context, entries[row * columns + col]);
    std::vector<Vector> ambient;
    ambient.reserve(n);
    for (std::size_t i = 0; i < n; ++i)
        ambient.push_back(basisVector(context, n, i));

    enum class Origin { Seed, Internal, AmbientLeft, AmbientRight };
    struct Witness {
        Origin origin;
        std::size_t first;
        std::size_t second;
    };
    Kernel span(context, n);
    std::vector<Vector> basis;
    std::vector<Witness> witnesses;
    basis.reserve(n);
    witnesses.reserve(n);
    const auto sparse = [&](const Vector& vector) {
        Row row;
        for (std::size_t i = 0; i < n; ++i)
            if (!context.isZero(vector[i])) row.emplace(i, vector[i]);
        return row;
    };
    const auto reconstruct = [&](const Witness& step) -> Vector {
        switch (step.origin) {
        case Origin::Seed: return seeds[step.first];
        case Origin::Internal: return table.multiply(basis[step.first], basis[step.second]);
        case Origin::AmbientLeft: return table.multiply(ambient[step.first], basis[step.second]);
        case Origin::AmbientRight: return table.multiply(basis[step.first], ambient[step.second]);
        }
        throw Error(4, "Invalid exact algebra generation witness.");
    };
    const auto consider = [&](const Witness& step) {
        context.tick();
        if (span.fullRank()) return;
        auto candidate = reconstruct(step);
        if (span.insert(sparse(candidate))) {
            basis.push_back(std::move(candidate));
            witnesses.push_back(step);
        }
    };
    for (std::size_t i = 0; i < columns; ++i)
        consider({Origin::Seed, i, 0});

    const bool subalgebra = operation == "generated_subalgebra";
    const bool leftIdeal = operation == "generated_left_ideal" || operation == "generated_two_sided_ideal";
    const bool rightIdeal = operation == "generated_right_ideal" || operation == "generated_two_sided_ideal";
    for (std::size_t i = 0; i < basis.size() && !span.fullRank(); ++i) {
        if (subalgebra) {
            // The later member of each pair takes responsibility for both orders.
            for (std::size_t j = 0; j <= i; ++j) {
                consider({Origin::Internal, j, i});
                if (j != i) consider({Origin::Internal, i, j});
            }
        } else {
            for (std::size_t j = 0; j < n; ++j) {
                if (leftIdeal) consider({Origin::AmbientLeft, j, i});
                if (rightIdeal) consider({Origin::AmbientRight, i, j});
            }
        }
    }

    for (const auto& seed : seeds)
        if (!span.contains(sparse(seed))) throw Error(4, "Generated closure lost an input seed.");
    const auto verifyMember = [&](const Vector& a, const Vector& b) {
        if (!span.contains(sparse(table.multiply(a, b))))
            throw Error(4, "Generated algebra space failed an exact closure check.");
    };
    std::size_t checkedProducts = 0;
    for (const auto& v : basis) {
        if (subalgebra) {
            for (const auto& w : basis) {
                verifyMember(v, w);
                ++checkedProducts;
            }
        } else {
            for (const auto& e : ambient) {
                if (leftIdeal) { verifyMember(e, v); ++checkedProducts; }
                if (rightIdeal) { verifyMember(v, e); ++checkedProducts; }
            }
        }
    }

    auto generation = Json::array();
    for (std::size_t i = 0; i < witnesses.size(); ++i) {
        const auto& step = witnesses[i];
        const bool refersForward =
            ((step.origin == Origin::Internal || step.origin == Origin::AmbientRight) && step.first >= i) ||
            ((step.origin == Origin::Internal || step.origin == Origin::AmbientLeft) && step.second >= i);
        if (refersForward) throw Error(4, "Generated algebra space witness is not inductive.");
        verifyEquation(context, basis[i], reconstruct(step));
        if (step.origin == Origin::Seed)
            generation.push_back({{"kind", "seed"}, {"column", step.first}});
        else {
            const auto kind = step.origin == Origin::Internal ? "internal_product" :
                step.origin == Origin::AmbientLeft ? "ambient_left_multiplication" : "ambient_right_multiplication";
            generation.push_back({{"kind", kind}, {"left", step.first}, {"right", step.second}});
        }
    }

    Vector values;
    values.reserve(n * basis.size());
    for (std::size_t row = 0; row < n; ++row)
        for (const auto& v : basis) values.push_back(v[row]);
    const auto definition = subalgebra ? "Smallest linear space containing the seeds and closed under its ordered products." :
        leftIdeal && rightIdeal ? "Smallest linear space containing the seeds and closed under both ambient actions." :
        leftIdeal ? "Smallest linear space containing the seeds and closed under left multiplication by the ambient algebra." :
                    "Smallest linear space containing the seeds and closed under right multiplication by the ambient algebra.";
    return {{"entries", expressionEntries(context, values)}, {"rows", n}, {"columns", basis.size()},
        {"dimension", basis.size()}, {"ambient_dimension", n}, {"execution", "completed"},
        {"representation", "exact_expression"}, {"verification", "algebraic_certificate_verified"},
        {"coverage", "complete_within_stated_domain_or_search_class"}, {"coefficient_domain", "rational"},
        {"operation_name", operation}, {"algebra_id", request.at("algebra_id")},
        {"checked_products", checkedProducts}, {"generation", std::move(generation)}, {"definition", definition}};
}

Json algebraEquations(ScalarContext& context, const Table& table, const Json& request,
                      const std::string& operation) {
    const auto n = table.dimension();
    const bool automorphism = operation == "automorphism_equations" || operation == "verify_automorphism";
    const bool checking = operation == "verify_automorphism";
    const bool singular = operation == "singular_left_equation" || operation == "singular_right_equation";
    if ((automorphism || singular) && n > 6)
        throw Error(7, "Exact structure determinants currently support order up to 6.");
    const auto width = automorphism ? n * n : n;
    const auto& coordinates = request.at("point");
    if (!coordinates.is_array() || coordinates.size() != width)
        throw Error(1, automorphism
            ? "An automorphism matrix needs all n*n entries in row-major order."
            : "An algebra locus needs all coordinates of a single element.");
    Vector point;
    point.reserve(width);
    for (const auto& entry : coordinates) {
        auto value = !checking && entry.is_string()
            ? context.parse(entry.get_ref<const std::string&>()) : readRational(context, entry);
        if (!context.exact(value)) throw Error(1, "Algebra locus equations require exact coordinates.");
        point.push_back(std::move(value));
    }

    Json result{{"execution", "completed"}, {"representation", "exact_expression"},
                {"verification", "unchecked"}, {"coverage", "unresolved_cases_remain"},
                {"coefficient_domain", "rational"}, {"operation_name", operation},
                {"algebra_id", request.at("algebra_id")}};
    Vector equations;
    std::size_t rows = n, columns = 1;
    if (automorphism) {
        Matrix matrix;
        matrix.reserve(n);
        for (std::size_t row = 0; row < n; ++row)
            matrix.emplace_back(point.begin() + row * n, point.begin() + (row + 1) * n);
        const auto determinant = context.determinant(std::move(matrix));
        const bool nonzero = context.zero(determinant) == "disproved";
        if (!checking) context.condition("nonzero", determinant);
        result["determinant"] = context.source(determinant);
        result["definition"] = "T(a*b) - (T*a)*(T*b) = 0 for every ordered basis pair; det(T) != 0";
        rows = n * n;
        columns = n;
        bool multiplicative = true;
        for (std::size_t a = 0; a < n; ++a) {
            const auto ea = basisVector(context, n, a);
            const auto imageA = applyLinear(context, point, ea);
            for (std::size_t b = 0; b < n; ++b) {
                const auto eb = basisVector(context, n, b);
                const auto left = applyLinear(context, point, table.multiply(ea, eb));
                const auto right = table.multiply(imageA, applyLinear(context, point, eb));
                for (std::size_t k = 0; k < n; ++k) {
                    auto residual = context.sub(left[k], right[k]);
                    multiplicative = multiplicative && context.isZero(residual);
                    equations.push_back(std::move(residual));
                }
            }
        }
        if (checking) {
            result["invertible"] = nonzero;
            result["multiplicative"] = multiplicative;
            result["verification"] = nonzero && multiplicative ? "exact_residual_verified" : "failed_verification";
            result["coverage"] = "one_candidate";
        }
    } else if (singular) {
        Matrix multiplication(n, Vector(n));
        for (std::size_t col = 0; col < n; ++col) {
            const auto vector = basisVector(context, n, col);
            const auto image = operation == "singular_left_equation" ? table.multiply(point, vector)
                                                                    : table.multiply(vector, point);
            for (std::size_t row = 0; row < n; ++row) multiplication[row][col] = image[row];
        }
        rows = 1;
        equations.push_back(context.determinant(std::move(multiplication)));
        result["definition"] = operation == "singular_left_equation" ? "det(x -> p*x) = 0" : "det(x -> x*p) = 0";
    } else {
        equations = table.multiply(point, point);
        if (operation == "idempotent_equations") {
            for (std::size_t i = 0; i < n; ++i) equations[i] = context.sub(equations[i], point[i]);
            result["definition"] = "p*p - p = 0 in every basis component";
        } else result["definition"] = "p*p = 0 in every basis component";
    }

    result["entries"] = expressionEntries(context, equations);
    result["rows"] = rows;
    result["columns"] = columns;
    return result;
}
#include "symbolic_algebra_tensor.inc"
#include "symbolic_coordinate_spaces.inc"
#include "symbolic_subspace_closure.inc"
#include "symbolic_ordered_multiplication_solve.inc"
#include "symbolic_basis_dimensions.inc"
#include "symbolic_associative_deformation.inc"
#include "symbolic_polynomial_multiplication_family.inc"
#include "symbolic_multilinear_words.inc"

} // namespace

Json executeMultilinearWords(ScalarContext& context, const Json& request) {
    return multilinearWords(context, request);
}

Json executeAlgebraStructure(ScalarContext& context, const Json& request) {
    const auto operationName = request.at("operation_name").get<std::string>();
    if (operationName == "quadratic_basis_change")
        return quadratic_basis::transform(context,request);
    if (operationName == "search_isomorphism") {
        if(request.at("search_scope")==rational_unital_isomorphism::scope)
            return rational_unital_isomorphism::classify(context,request);
        if(request.at("search_scope")==split_monogenic_isomorphism::scope)
            return split_monogenic_isomorphism::classify(context,request);
        if(request.at("search_scope")==quadratic_etale_isomorphism::scope)
            return quadratic_etale_isomorphism::classify(context,request);
        return searchSignedIsomorphism(context,request);
    }
    if (operationName == "verify_isomorphism") return verifyIsomorphism(context,request);
    if (operationName == "coordinate_spaces") return coordinateSpaces(context,request);
    if (operationName == "subspace_closure") return subspaceClosure(context,request);
    if(operationName=="solve_left"||operationName=="solve_right")
        return orderedMultiplicationSolve(context,Table(context,request),request,operationName=="solve_left");
    if (operationName == "basis_dimensions") return algebraBasisDimensions(context,Table(context,request),request);
    if (operationName == "associative_deformation") return certifyAssociativeDeformation(context,request);
    if (operationName == "polynomial_multiplication_family") return polynomial_multiplication_family::analyze(context,request);
    if (const auto tensor = algebraTensorOperation(operationName))
        return algebraTensor(context, Table(context, request), request, *tensor);
    if (operationName == "basis_change")
        return basisChange(context, Table(context, request), request);
    if (generatedClosureOperation(operationName))
        return generatedClosure(context, Table(context, request), request, operationName);
    if (algebraEquationsOperation(operationName))
        return algebraEquations(context, Table(context, request), request, operationName);
    const OperationInfo* selected = nullptr;
    for (const auto& item : operations)
        if (item.name == operationName) {
            selected = &item;
            break;
        }
    if (!selected) throw Error(1, "Unsupported algebra structure operation: " + operationName);
    const auto operation = selected->operation;
    const auto isDerivation = operation == Operation::Derivations;
    const Table table(context, request);
    const auto n = table.dimension();
    const bool atPoint = operation == Operation::Centralizer || operation == Operation::LeftKernel ||
        operation == Operation::RightKernel;
    Vector point;
    if (atPoint) {
        const auto& coordinates = request.at("point");
        if (!coordinates.is_array() || coordinates.size() != n)
            throw Error(1, "Structure query needs one exact coordinate for every basis vector.");
        point.reserve(n);
        for (const auto& coordinate : coordinates) point.push_back(readRational(context, coordinate));
    }
    if (isDerivation && n > 16) throw Error(7, "Exact derivation spaces currently support dimension up to 16.");
    const auto width = isDerivation ? n * n : n;
    Kernel kernel(context, width);
    if (isDerivation) derivationRows(context, table, kernel);
    else if (operation == Operation::Centre) {
        multiplicationRows(context, table, Operation::Commutant, kernel, {});
        nucleusRows(context, table, Operation::LeftNucleus, kernel);
        nucleusRows(context, table, Operation::MiddleNucleus, kernel);
        nucleusRows(context, table, Operation::RightNucleus, kernel);
    } else if (operation == Operation::LeftNucleus || operation == Operation::MiddleNucleus ||
               operation == Operation::RightNucleus)
        nucleusRows(context, table, operation, kernel);
    else multiplicationRows(context, table, operation, kernel, point);

    const auto basis = kernel.basis();
    verifyBasis(context, table, operation, basis, point);
    Json entries = Json::array();
    std::size_t bytes = 0;
    for (std::size_t row = 0; row < width; ++row) {
        for (const auto& direction : basis) {
            auto source = context.source(direction[row]);
            bytes += source.size();
            if (bytes > 2 * 1024 * 1024) throw Error(7, "Exact structure output exceeds 2 MiB.");
            entries.push_back(std::move(source));
        }
    }
    return {{"entries", std::move(entries)}, {"rows", width}, {"columns", basis.size()}, {"rank", kernel.rank()},
            {"nullity", basis.size()}, {"execution", "completed"}, {"representation", "exact_expression"},
            {"verification", "algebraic_certificate_verified"},
            {"coverage", "complete_within_stated_domain_or_search_class"}, {"coefficient_domain", "rational"},
            {"conditions", Json::array()}, {"operation_name", operationName},
            {"algebra_id", request.at("algebra_id")}, {"definition", selected->definition}};
}


Json executeDirectional(ScalarContext& context, const Json& request) {
    const auto symbols = request.at("variables").get<std::vector<std::string>>();
    const auto& expressions = request.at("entries");
    if (symbols.empty() || symbols.size() > 64 || !expressions.is_array() ||
        expressions.empty() || expressions.size() > 64)
        throw Error(7, "Directional derivatives support 1..64 coordinates and output entries.");
    std::set<std::string> distinct;
    for (const auto& id : symbols) {
        context.variable(id);
        if (!distinct.insert(id).second)
            throw Error(1, "Directional derivative coordinates must be distinct symbolic identities.");
    }

    constexpr int maximumOrder=256,maximumPositional=16;
    const bool grouped=request.contains("directions");
    const bool tensor=request.contains("tensor_order");
    const bool explicitIndices=request.contains("tensor_indices");
    const bool symmetric=request.value("symmetric_tensor",false);
    const bool selected=explicitIndices||symmetric;
    if(symmetric&&explicitIndices)throw Error(1,"Supply either symmetric storage or explicit multi-indices.");
    if(request.contains("direction_repeats")&&!grouped)
        throw Error(1,"Direction repetitions require a direction matrix.");
    std::vector<int> repeats;
    const auto directionKey=[](int index) {
        return index==0?std::string("direction"):"direction"+std::to_string(index+1);
    };
    int order=0;
    for(int i=0;i<maximumPositional;++i) {
        if(request.contains(directionKey(i))) {
            if(tensor||grouped||i!=order)
                throw Error(1,"Supply a differential order or contiguous fixed directions.");
            ++order;
        }
    }
    for(auto field=request.begin();field!=request.end();++field) {
        if(!field.key().starts_with("direction")||field.key()=="directions"||field.key()=="direction_repeats")continue;
        bool supported=false;
        for(int i=0;i<maximumPositional&&!supported;++i)supported=field.key()==directionKey(i);
        if(!supported)throw Error(1,"Use direction followed by direction2 through direction16.");
    }
    if(grouped) {
        const auto& directions=request.at("directions");
        if(tensor||!directions.is_array()||directions.empty()||directions.size()>maximumOrder)
            throw Error(1,"Supply 1 to 256 rows of fixed directions without a separate tensor order.");
        if(request.contains("direction_repeats")) {
            const auto& counts=request.at("direction_repeats");
            if(!counts.is_array()||counts.size()!=directions.size())
                throw Error(1,"Give one repetition count per direction.");
            for(const auto& count:counts) {
                if(!count.is_number_integer()||count<1||count>maximumOrder-order)
                    throw Error(1,"Fixed direction repetitions must be positive and total at most 256.");
                const auto value=count.get<int>();
                repeats.push_back(value);
                order+=value;
            }
        } else {
            order=static_cast<int>(directions.size());
            repeats.assign(directions.size(),1);
        }
    }
    if(tensor) {
        const auto& requested=request.at("tensor_order");
        if(!requested.is_number_integer()||requested<1||requested>maximumOrder)
            throw Error(1,"The differential tensor order must be an integer from 1 to 256.");
        order=requested.get<int>();
    }
    if(order==0)throw Error(1,"A Fréchet contraction requires at least one fixed direction.");
    if(selected&&!tensor)throw Error(1,"Multi-indices require a differential tensor order.");

    std::size_t columns=1;
    std::vector<std::vector<unsigned>> indices;
    if(symmetric) {
        std::vector<unsigned> counts(symbols.size());
        const auto appendIndex=[&](auto&& recurse,std::size_t axis,unsigned remaining) -> void {
            context.tick();
            if(axis+1==symbols.size()) {
                if(indices.size()>=4096/expressions.size())
                    throw Error(7,"The symmetric differential exceeds 4096 distinct coefficients. Select multi-indices instead.");
                counts[axis]=remaining;
                indices.push_back(counts);
                return;
            }
            for(unsigned candidate=remaining+1;candidate>0;--candidate) {
                counts[axis]=candidate-1;
                recurse(recurse,axis+1,remaining-counts[axis]);
            }
        };
        appendIndex(appendIndex,0,static_cast<unsigned>(order));
        columns=indices.size();
    } else if(explicitIndices) {
        const auto& rows=request.at("tensor_indices");
        if(!rows.is_array()||rows.empty())throw Error(1,"Supply a nonempty multi-index matrix.");
        if(rows.size()>4096/expressions.size())throw Error(7,"Selected differential entries exceed 4096.");
        columns=rows.size();
        for(const auto& row:rows) {
            if(!row.is_array()||row.size()!=symbols.size())
                throw Error(1,"A multi-index row needs one derivative count per coordinate.");
            std::vector<unsigned> counts;
            int total=0;
            for(const auto& count:row) {
                if(!count.is_number_integer()||count<0||count>order)
                    throw Error(1,"Multi-index entries must be nonnegative integers within the derivative order.");
                counts.push_back(count.get<unsigned>());
                total+=static_cast<int>(counts.back());
            }
            if(total!=order)throw Error(1,"Every multi-index row must sum to the derivative order.");
            indices.push_back(std::move(counts));
        }
    } else if(tensor) {
        for(int derivative=0;derivative<order;++derivative) {
            if(columns>4096/symbols.size()/expressions.size())
                throw Error(7,"The dense differential exceeds 4096 entries. Select multi-indices instead.");
            columns*=symbols.size();
        }
    }

    const auto parseValue=[&](const Json& entry) {
        return entry.is_string()?context.parse(entry.get_ref<const std::string&>()):
            entry.is_number_float()?context.approximate(entry.get<double>()):readRational(context,entry);
    };
    std::vector<Vector> directions;
    if(!tensor&&!grouped)repeats.assign(static_cast<std::size_t>(order),1);
    if(!tensor)for(int i=0;i<static_cast<int>(repeats.size());++i) {
        const auto& entries=grouped?request.at("directions").at(static_cast<std::size_t>(i)):
            request.at(directionKey(i));
        if(!entries.is_array()||entries.size()!=symbols.size())
            throw Error(1,"A direction needs exactly one scalar entry per differentiated coordinate.");
        auto& direction=directions.emplace_back();
        for(const auto& entry:entries)direction.push_back(parseValue(entry));
    }
    Vector values;
    for(const auto& entry:expressions)values.push_back(parseValue(entry));
    if((tensor||order>=3)&&context.approximate())
        throw Error(1,"Exact differential tensors and higher contractions require exact coefficients and directions.");

    // Freeze coordinate-dependent direction coefficients until the last
    // differentiation. This avoids materializing every ordered partial.
    Substitutions held;
    if(!tensor&&order>1) {
        auto occupied=distinct;
        const auto remember=[&](const Expr& entry) {
            const auto names=context.symbols(entry);
            occupied.insert(names.begin(),names.end());
        };
        for(const auto& entry:values)remember(entry);
        for(const auto& direction:directions)
            for(const auto& entry:direction)remember(entry);
        for(const auto& guard:context.conditions())remember(guard.expression);
        std::size_t next=0;
        for(auto& direction:directions)
            for(auto& entry:direction) {
                const auto names=context.symbols(entry);
                if(std::none_of(names.begin(),names.end(),[&](const auto& name){return distinct.contains(name);}))
                    continue;
                std::string id;
                do { id="penta_held_direction_"+std::to_string(++next); }
                while(!occupied.insert(id).second);
                held.emplace(id,entry);
                entry=context.variable(id);
            }
    }

    Json result=Json::array();
    std::size_t bytes=0;
    const auto append=[&](const Expr& coefficient) {
        auto source=context.source(context.simplify(coefficient));
        bytes+=source.size();
        if(bytes>2*1024*1024)throw Error(7,"Directional derivative output exceeds 2 MiB.");
        result.push_back(std::move(source));
    };
    const auto appendPartials=[&](auto&& recurse,const Expr& partial,int depth) -> void {
        if(depth==order) {
            append(partial);
            return;
        }
        for(const auto& symbol:symbols) {
            context.tick();
            recurse(recurse,context.diff(partial,symbol),depth+1);
        }
    };
    for(const auto& value:values) {
        if(selected) {
            for(const auto& counts:indices) {
                auto partial=value;
                for(std::size_t coordinate=0;coordinate<symbols.size();++coordinate)
                    for(unsigned j=0;j<counts[coordinate]&&!context.isZero(partial);++j) {
                        context.tick();
                        partial=context.diff(partial,symbols[coordinate]);
                    }
                append(partial);
            }
        } else if(tensor) {
            appendPartials(appendPartials,value,0);
        } else {
            auto partial=value;
            for(std::size_t row=0;row<directions.size();++row) {
                const auto& direction=directions[row];
                for(int repeat=0;repeat<repeats[row]&&!context.isZero(partial);++repeat) {
                    auto contracted=context.integer(0);
                    for(std::size_t axis=0;axis<symbols.size();++axis) {
                        context.tick();
                        if(context.isZero(direction[axis]))continue;
                        contracted=context.add(contracted,context.mul(context.diff(partial,symbols[axis]),direction[axis]));
                    }
                    partial=std::move(contracted);
                }
            }
            append(held.empty()?partial:context.substitute(partial,held));
        }
    }
    if(tensor) {
        Json output={{"entries",std::move(result)},{"rows",values.size()},
                     {"columns",columns},{"differential_order",order}};
        if(symmetric)output["symmetric_indices"]=std::move(indices);
        return output;
    }
    return {{"entries",std::move(result)},{"differential_order",order}};
}

Json executeEulerLagrange(ScalarContext& context, const Json& request) {
    const auto& lagrangian = request.at("entries");
    if (!lagrangian.is_array() || lagrangian.size() != 1)
        throw Error(1, "Euler-Lagrange equations require one scalar Lagrangian.");
    const auto& entry = lagrangian.at(0);
    const auto L = entry.is_string() ? context.parse(entry.get_ref<const std::string&>()) : readRational(context, entry);
    const auto coordinates = request.at("coordinates").get<std::vector<std::string>>();
    const auto velocities = request.at("velocities").get<std::vector<std::string>>();
    const auto accelerations = request.at("accelerations").get<std::vector<std::string>>();
    const auto n = coordinates.size();
    if (n == 0 || n > 16 || velocities.size() != n || accelerations.size() != n)
        throw Error(1, "Euler-Lagrange equations need 1..16 equally sized coordinate, velocity and acceleration lists.");
    std::set<std::string> identities;
    const auto variables = [&](const std::vector<std::string>& ids) {
        Vector result;
        result.reserve(ids.size());
        for (const auto& id : ids) {
            if (!identities.insert(id).second)
                throw Error(1, "Lagrangian coordinates, velocities, accelerations and time must be distinct.");
            result.push_back(context.variable(id));
        }
        return result;
    };
    variables(coordinates);
    const auto speeds = variables(velocities);
    const auto rates = variables(accelerations);
    const bool timeDependent = request.contains("time");
    const auto time = timeDependent ? request.at("time").get<std::string>() : std::string{};
    if (timeDependent) variables({time});
    const auto freeSymbols = context.symbols(L);
    for (const auto& id : accelerations)
        if (freeSymbols.contains(id))
            throw Error(1, "The bounded Euler-Lagrange operator accepts first-order scalar Lagrangians L(q,v,t).");
    Vector equations;
    equations.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        const auto momentum = context.diff(L, velocities[i]);
        auto total = timeDependent ? context.diff(momentum, time) : context.integer(0);
        for (std::size_t j = 0; j < n; ++j) {
            const auto spatial = context.mul(context.diff(momentum, coordinates[j]), speeds[j]);
            const auto inertial = context.mul(context.diff(momentum, velocities[j]), rates[j]);
            total = context.add(total, context.add(spatial, inertial));
        }
        equations.push_back(context.sub(total, context.diff(L, coordinates[i])));
    }
    return {{"entries", expressionEntries(context, equations)}, {"rows", n}, {"columns", 1}};
}
} // namespace penta::symbolic::core
