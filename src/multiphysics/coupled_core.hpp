#pragma once

#include "penta/coupled.hpp"
#include "trace_system.hpp"

#include <limits>
#include <stdexcept>

// Shared implementation of the stationary and transient volume problems.
// Time integration adds capacity and surface terms to these residuals.
namespace penta::mp::coupled_detail {
using Vector = Eigen::VectorXd;
using Sparse = Eigen::SparseMatrix<double>;
using Triplet = Eigen::Triplet<double>;
constexpr int all = -1;
struct InvalidTrial : std::domain_error { using std::domain_error::domain_error; };
void require(bool ok,const char* message);
void finite(double value);
void poll(const Check&,std::size_t i=0);
Vector solveLinear(Sparse&,Vector,std::size_t bytes,std::size_t limit,const Check&);

struct FieldBlock {
    detail::TraceSystem trace;
    int start = 0, count = 0;
    std::vector<int> freeId; // global free row, or -1 on a prescribed point
    Vector x, residual;
    double norm = 0, scale = 0;
    std::vector<bool> valueDependent;
    int row(std::size_t cell,int corner) const {
        return trace.equation[trace.mesh.cells[cell].nodes[corner]];
    }
};

struct Core {
    const SystemProblem& problem;
    const NonlinearOptions& opt;
    const Check& check;
    const Mesh& mesh;
    const int d, corners, width;
    std::vector<FieldBlock> fields;
    std::vector<detail::Simplex> geometry;
    std::vector<Sample> samples;
    std::vector<Response> laws;
    SystemSolution out;
    int unknowns = 0;
    std::size_t linearLimit = 100000, bytes = std::numeric_limits<std::size_t>::max();
    std::size_t maxDofs = 100000;

    Core(const SystemProblem& p, const Check& c) :
        problem(p), opt(p.options), check(c), mesh(p.equations.front().mesh),
        d(mesh.dimension), corners(d+1), width(int(p.equations.size())),
        fields(width), samples(width), laws(width) {}

    bool transient = false;
    PointLaw timedLaw;
    void reserve(std::size_t count,std::size_t size);
    void init(std::size_t additional=0);
    void sample(std::size_t cell,const std::array<double,4>& phi);
    void volume(std::size_t cell,int active,bool recover,std::vector<Triplet>* entries,
                std::vector<double>& local);
    void evaluate(int active,Sparse* matrix=nullptr,bool recover=false,
                  std::vector<Triplet>* append=nullptr);
    void establishScales();
    double scaled(int active) const;
};
} // namespace penta::mp::coupled_detail
