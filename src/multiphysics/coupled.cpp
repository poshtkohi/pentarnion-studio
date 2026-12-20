#include "coupled_core.hpp"

#include <Eigen/SparseLU>

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace penta::mp {
namespace coupled_detail {
constexpr int restart = 32;
constexpr double eps = std::numeric_limits<double>::epsilon();

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

void finite(double value) {
    if (!std::isfinite(value)) throw InvalidTrial("Nonfinite coupled law, field or derivative.");
}

void poll(const Check& check, std::size_t i) {
    if (check && i%128 == 0) check();
}

// A bounded-memory alternative to direct elimination on large systems.
// Two-pass orthogonalization, Givens QR and a true residual at each restart.
Vector gmres(const Sparse& a, const Vector& b, std::size_t limit, const Check& check) {
    const int n = int(b.size());
    Eigen::MatrixXd basis(n,restart+1), h(restart+1,restart);
    Vector x = Vector::Zero(n), r = b;
    Vector c(restart), s(restart), g(restart+1);
    const double target = 1e-10*b.stableNorm();
    std::size_t count = 0;
    while (count<limit) {
        g.setZero();
        g[0] = r.stableNorm();
        if (g[0]<=target) return x;
        basis.col(0) = r/g[0];
        h.setZero();
        int m = 0;
        for (int j=0; j<restart && count<limit; ++j) {
            poll(check);
            ++count;
            Vector v = a*basis.col(j);
            for (int pass=0; pass<2; ++pass) for (int i=0; i<=j; ++i) {
                const double z = v.dot(basis.col(i));
                h(i,j) += z;
                v -= z*basis.col(i);
            }
            const double norm = v.stableNorm();
            h(j+1,j) = norm;
            if (norm>0) basis.col(j+1) = v/norm;
            for (int i=0; i<j; ++i) {
                const double u = h(i,j), w = h(i+1,j);
                h(i,j) = c[i]*u+s[i]*w;
                h(i+1,j) = -s[i]*u+c[i]*w;
            }
            const double divisor = std::hypot(h(j,j),norm);
            require(divisor>0 && std::isfinite(divisor), "Singular coupled Jacobian in GMRES.");
            c[j] = h(j,j)/divisor;
            s[j] = norm/divisor;
            h(j,j) = divisor;
            g[j+1] = -s[j]*g[j];
            g[j] *= c[j];
            m = j+1;
            if (std::abs(g[m])<=target || norm==0) break;
        }
        for (int i=m-1; i>=0; --i) {
            for (int j=i+1; j<m; ++j) g[i] -= h(i,j)*g[j];
            g[i] /= h(i,i);
            x += g[i]*basis.col(i);
        }
        r = b-a*x;
        require(r.allFinite(), "Nonfinite GMRES residual.");
        if (r.stableNorm()<=target) return x;
    }
    throw std::runtime_error("Coupled GMRES iteration limit reached before convergence.");
}

Vector solveLinear(Sparse& a, Vector b, std::size_t bytes, std::size_t limit, const Check& check) {
    poll(check);
    const int n = int(b.size());
    // Equilibrate rows and columns to avoid selecting pivots by physical units.
    Vector row = Vector::Zero(n), column = Vector::Zero(n);
    for (int j=0; j<n; ++j) for (Sparse::InnerIterator it(a,j); it; ++it) {
        finite(it.value());
        row[it.row()] = std::max(row[it.row()],std::abs(it.value()));
    }
    require(row.minCoeff()>0, "Singular coupled Jacobian: zero row.");
    b.array() /= row.array();
    require(b.allFinite() && b.stableNorm()>0, "Unrepresentable coupled linear right hand side.");
    for (int j=0; j<n; ++j) {
        for (Sparse::InnerIterator it(a,j); it; ++it) {
            it.valueRef() /= row[it.row()];
            column[j] = std::max(column[j],std::abs(it.value()));
        }
        require(column[j]>0, "Singular coupled Jacobian: zero column.");
        for (Sparse::InnerIterator it(a,j); it; ++it) it.valueRef() /= column[j];
    }
    Vector x;
    if (n<=4096 && 48ull*n*n + 2048ull*n + 65536 <= bytes) {
        Eigen::SparseLU<Sparse> lu;
        lu.analyzePattern(a);
        poll(check);
        lu.factorize(a);
        require(lu.info()==Eigen::Success,"Singular coupled Jacobian in sparse LU.");
        poll(check);
        x = lu.solve(b);
        require(lu.info()==Eigen::Success,"Coupled sparse LU solve failed.");
    } else {
        if (384ull*n + 32768 > bytes) throw std::length_error("Coupled Krylov memory limit exceeded.");
        x = gmres(a,b,limit,check);
    }
    poll(check);
    require(x.allFinite() && (a*x-b).stableNorm()<=1e-8*b.stableNorm(),
            "Coupled linear residual verification failed.");
    x.array() /= column.array();
    require(x.allFinite(), "Nonfinite coupled Newton step.");
    return x;
}

void Core::reserve(std::size_t count,std::size_t size) {
    require(count<=bytes/size, "Coupled FEM memory limit exceeded.");
    bytes -= count*size;
}

void Core::init(std::size_t additional) {
    require(!mesh.cells.empty() && mesh.cells.size()<=100000 && mesh.vertices.size()<=100000,
            "Coupled mesh requires 1..100000 cells and at most 100000 vertices.");
    require(opt.coupling==Coupling::FullyCoupled || opt.coupling==Coupling::Segregated ||
            opt.coupling==Coupling::OneWay, "Unknown coupling mode.");
    require(opt.tolerance>0 && opt.tolerance<1 && opt.absoluteTolerance>=0 &&
            std::isfinite(opt.absoluteTolerance) && opt.relaxation>0 && opt.relaxation<=1 &&
            opt.maxIterations>0 && opt.maxIterations<=1000 && opt.maxBacktracks<=64,
            "Invalid coupled tolerances, relaxation or iteration limits.");
    require(opt.scales.empty() || opt.scales.size()==fields.size() ||
            opt.scales.size()==fields.size()+additional, "Expected one scale per equation.");
    require(problem.initial.empty() || problem.initial.size()==fields.size(),
            "Expected one nodal initial vector per equation.");
    for (const auto& p : problem.equations) {
        maxDofs = std::min(maxDofs,p.limits.maxDofs);
        bytes = std::min(bytes,p.limits.maxBytes);
        linearLimit = std::min(linearLimit,p.limits.maxIterations);
        require(p.mesh.dimension==d && p.mesh.cells.size()==mesh.cells.size() &&
                p.mesh.vertices==mesh.vertices && p.thickness==problem.equations[0].thickness,
                "Coupled equations require common mesh geometry and thickness.");
        for (std::size_t i=0; i<mesh.cells.size(); ++i) {
            poll(check,i);
            const auto& a = mesh.cells[i].nodes;
            const auto& b = p.mesh.cells[i].nodes;
            require(std::equal(a.begin(),a.begin()+corners,b.begin()),
                    "Coupled equations require identical cell connectivity and order.");
        }
    }
    require(mesh.vertices.size()<=maxDofs/fields.size(), "Combined coupled DOF limit exceeded.");
    // Peak staging for one face map, all persistent trace systems,
    // sparse boundary operators, outputs and quadrature storage.
    reserve(1,32768);
    reserve(mesh.cells.size(),2048+(128+sizeof(double))*width);
    reserve(opt.maxIterations+1,16*width);
    std::size_t physical = 0;
    for (int f=0; f<width; ++f) {
        const auto& p = problem.equations[f];
        auto& b = fields[f];
        reserve(p.mesh.boundary.size(),896);
        reserve(p.mesh.interfaces.size(),1664);
        b.trace = detail::prepareTraces(p,f==0 ? &geometry : nullptr,check);
        const auto& t = b.trace;
        physical += t.equation.size();
        require(physical<=maxDofs, "Combined coupled DOF limit exceeded after splitting traces.");
        reserve(t.equation.size(),192);
        b.start = unknowns;
        b.x = t.fixed;
        b.valueDependent.resize(t.prescribed.size());
        for (int i=0; i<t.fixed.size(); ++i) {
            const bool free = t.prescribed[i]<0;
            b.freeId.push_back(free ? unknowns++ : -1);
            if (free) b.x[i] = p.initial;
        }
        b.count = unknowns-b.start;
        if (!problem.initial.empty() && !problem.initial[f].empty()) {
            const auto& values = problem.initial[f];
            require(values.size()==t.equation.size(), "Initial data must match physical trace points.");
            std::vector<bool> seen(t.prescribed.size());
            for (std::size_t i=0; i<values.size(); ++i) {
                const int id = t.equation[i];
                finite(values[i]);
                if (t.prescribed[id]>=0) continue;
                require(!seen[id] || b.x[id]==values[i], "Inconsistent periodic initial values.");
                seen[id] = true;
                b.x[id] = values[i];
            }
        }
        if (!opt.scales.empty()) {
            b.scale = opt.scales[f];
            require(std::isfinite(b.scale) && b.scale>0, "Invalid coupled residual scale.");
        }
    }
    const std::size_t block = opt.coupling==Coupling::FullyCoupled ? width : 1;
    reserve(mesh.cells.size()*corners*corners,48*block*block);
    for (auto& law : laws) law.jac.resize(width);
}

void Core::sample(std::size_t cell, const std::array<double,4>& phi) {
    const auto& gradient = geometry[cell].gradient;
    Point position{};
    for (int a=0; a<corners; ++a) {
        const auto& vertex = mesh.vertices[mesh.cells[cell].nodes[a]];
        for (int j=0; j<d; ++j) position[j] += phi[a]*vertex[j];
    }
    for (double x : position) finite(x);
    for (int f=0; f<width; ++f) {
        auto& u = samples[f];
        const auto& b = fields[f];
        u = {};
        // Difference form preserves constant fields and zero gradients exactly.
        const double origin = b.x[b.row(cell,0)];
        u.value = origin;
        for (int a=1; a<corners; ++a) {
            const double value = b.x[b.row(cell,a)];
            u.value += phi[a]*(value-origin);
            for (int j=0; j<d; ++j) u.gradient[j] += (value-origin)*gradient(j,a);
        }
        finite(u.value);
        for (double x : u.gradient) finite(x);
        auto& law = laws[f];
        law.source = 0;
        law.jouleDensity = 0;
        law.flux = {};
        law.jac.assign(width,{});
    }
    try { (timedLaw ? timedLaw : problem.law)(cell,position,samples,laws); }
    catch (const std::domain_error& error) { throw InvalidTrial(error.what()); }
    for (const auto& law : laws) {
        require(law.jac.size()==fields.size(), "Incomplete coupled point Jacobian.");
        finite(law.source);
        for (int j=0; j<d; ++j) finite(law.flux[j]);
        for (const auto& p : law.jac) {
            finite(p.sourceValue);
            for (int j=0; j<d; ++j) {
                finite(p.fluxValue[j]);
                finite(p.sourceGradient[j]);
                for (int k=0; k<d; ++k) finite(p.fluxGradient[3*j+k]);
            }
        }
    }
}

// For div F = Q the volume residual is -grad(v).F - v Q.
// The trial perturbation associated with node b is (phi_b, grad phi_b).
void Core::volume(std::size_t cell,int active, bool recover, std::vector<Triplet>* entries,
            std::vector<double>& local) {
    const int first = active==all ? 0 : active;
    const int last = active==all ? width : active+1;
    const int n = (last-first)*corners;
    const int start = fields[first].start;
    const auto& e = geometry[cell];
    const auto& grad = e.gradient;
    const double weight = e.volume/corners;
    if (entries) std::fill(local.begin(),local.end(),0.);
    // Symmetric degree-two rule. Each corner gets the larger
    // barycentric coordinate at one of the d+1 equally weighted points.
    const double spread = 1/std::sqrt(d+2.);
    for (int q=0; q<corners; ++q) {
        std::array<double,4> phi;
        phi.fill((1-spread)/corners);
        phi[q] += spread;
        sample(cell,phi);
        for (int f=first; f<last; ++f) {
            auto& b = fields[f];
            const auto& law = laws[f];
            if (recover) {
                out.sources[f][cell] += law.source/corners;
                b.trace.mesh.jouleBulk += weight*law.jouleDensity;
                finite(b.trace.mesh.jouleBulk);
                for (int j=0; j<d; ++j) b.trace.mesh.flux[cell][j] += law.flux[j]/corners;
            }
            for (int a=0; a<corners; ++a) {
                double value = phi[a]*law.source;
                for (int j=0; j<d; ++j) value += grad(j,a)*law.flux[j];
                b.residual[b.row(cell,a)] -= weight*value;
            }
            for (int h=first; h<last; ++h) {
                auto& trial = fields[h];
                const Partial& p = law.jac[h];
                const int root = trial.trace.unanchored[trial.row(cell,0)];
                if (root>=0) {
                    bool dependent = p.sourceValue!=0;
                    for (int j=0; j<d; ++j) dependent |= p.fluxValue[j]!=0;
                    if (dependent) trial.valueDependent[root] = true;
                }
                if (!entries) continue;
                for (int k=0; k<corners; ++k) {
                    double source = p.sourceValue*phi[k];
                    Point flux{};
                    for (int j=0; j<d; ++j) {
                        source += p.sourceGradient[j]*grad(j,k);
                        flux[j] = p.fluxValue[j]*phi[k];
                        for (int l=0; l<d; ++l) flux[j] += p.fluxGradient[3*j+l]*grad(l,k);
                    }
                    const int col = (h-first)*corners+k;
                    for (int a=0; a<corners; ++a) {
                        double value = phi[a]*source;
                        for (int j=0; j<d; ++j) value += grad(j,a)*flux[j];
                        local[((f-first)*corners+a)*n+col] -= weight*value;
                    }
                }
            }
        }
    }
    if (!entries) return;
    for (int i=0; i<n; ++i) {
        const auto& a = fields[first+i/corners];
        const int row = a.freeId[a.row(cell,i%corners)];
        if (row<0) continue;
        for (int j=0; j<n; ++j) {
            const double value = local[i*n+j];
            if (!value) continue;
            const auto& b = fields[first+j/corners];
            const int col = b.freeId[b.row(cell,j%corners)];
            if (col>=0) entries->emplace_back(row-start,col-start,value);
        }
    }
}

// A block evaluation still samples every field, including solved fields
// with their own contact traces. Only active rows and columns are updated.
void Core::evaluate(int active, Sparse* matrix, bool recover, std::vector<Triplet>* append) {
    const int first = active==all ? 0 : active;
    const int last = active==all ? width : active+1;
    const int start = fields[first].start;
    const int n = (last-first)*corners;
    std::vector<Triplet> scratch;
    auto& entries = append ? *append : scratch;
    std::vector<double> local(n*n);
    if (matrix) {
        std::size_t capacity = mesh.cells.size()*n*n;
        for (int f=first; f<last; ++f) capacity += fields[f].trace.boundary.nonZeros();
        entries.reserve(capacity);
    }
    for (int f=first; f<last; ++f) {
        auto& b = fields[f];
        const auto& t = b.trace;
        std::fill(b.valueDependent.begin(),b.valueDependent.end(),false);
        b.residual = t.boundary*b.x-t.rhs;
        if (matrix || append) for (int i=0; i<t.boundary.outerSize(); ++i) {
            const int row = b.freeId[i];
            if (row<0) continue;
            for (Eigen::SparseMatrix<double,Eigen::RowMajor>::InnerIterator it(t.boundary,i); it; ++it) {
                const int col = b.freeId[it.col()];
                if (col>=0) entries.emplace_back(row-start,col-start,it.value());
            }
        }
    }
    for (std::size_t i=0; i<mesh.cells.size(); ++i) {
        poll(check,i);
        volume(i,active,recover,matrix || append ? &entries : nullptr,local);
    }
    for (int f=first; f<last; ++f) {
        auto& b = fields[f];
        b.norm = 0;
        for (int i=0; i<b.residual.size(); ++i) {
            finite(b.residual[i]);
            if (b.freeId[i]>=0) b.norm = std::hypot(b.norm,b.residual[i]);
            if (active==all && !transient) {
                const int component = b.trace.unanchored[i];
                if (component>=0 && !b.valueDependent[component])
                    throw InvalidTrial("Unanchored coupled field has a singular constant mode.");
            }
        }
        finite(b.norm);
    }
    if (matrix) {
        poll(check);
        matrix->setFromTriplets(entries.begin(),entries.end());
        poll(check);
    }
}

// Use the first appreciable residual seen for each field, so a zero
// initial thermal load can acquire its scale after electrical excitation.
void Core::establishScales() {
    for (auto& b : fields)
        if (b.scale==0 && b.norm>opt.absoluteTolerance) b.scale = b.norm;
}

double Core::scaled(int active) const {
    double norm = 0;
    for (int f=0; f<width; ++f) if (active==all || active==f) {
        const auto& b = fields[f];
        const double target = opt.absoluteTolerance + opt.tolerance*b.scale;
        finite(target);
        if (b.norm>0) {
            require(target>0, "Coupled residual scale underflow.");
            norm = std::max(norm,opt.tolerance*(b.norm/target));
        }
    }
    finite(norm);
    return norm;
}

struct System : Core {
    using Core::Core;

    bool step(int active) {
        const int n = active==all ? unknowns : fields[active].count;
        const int start = active==all ? 0 : fields[active].start;
        Sparse jac(n,n);
        evaluate(active,&jac);
        establishScales();
        const double before = scaled(active);
        if (before<=opt.tolerance) return false;
        require(n>0,"Coupled residual without free degrees of freedom.");
        Vector rhs(n), base(n);
        auto freeRows = [&](auto action) {
            for (int f=0; f<width; ++f) if (active==all || active==f) {
                auto& b = fields[f];
                for (int i=0; i<b.x.size(); ++i)
                    if (b.freeId[i]>=0) action(b,i,b.freeId[i]-start);
            }
        };
        freeRows([&](FieldBlock& b,int i,int j){rhs[j]=-b.residual[i]; base[j]=b.x[i];});
        const Vector direction = solveLinear(jac,std::move(rhs),bytes,linearLimit,check);
        double alpha = opt.relaxation;
        for (std::size_t trial=0; trial<=opt.maxBacktracks; ++trial) {
            poll(check);
            if (trial) { ++out.backtracks; alpha *= 0.5; }
            freeRows([&](FieldBlock& b,int i,int j){ b.x[i]=base[j]+alpha*direction[j]; });
            try {
                evaluate(active);
                // A field can first receive a load at a Newton trial, e.g.
                // Joule heating from a nonzero trial voltage gradient.
                establishScales();
                const double after = scaled(active);
                if (after<=opt.tolerance || (after<before && after<=(1-1e-4*alpha)*before)) return true;
            } catch (const InvalidTrial&) {
                // A trial may leave the material's domain. Other exceptions,
                // in particular a cancellation, must propagate immediately.
            }
        }
        throw std::runtime_error("Coupled Newton line search failed to reduce the residual within its domain.");
    }

    void record() {
        establishScales();
        out.history.push_back(scaled(all));
    }

    void recover() {
        const auto count = mesh.cells.size();
        out.sources.resize(width,std::vector<double>(count));
        out.integrals.resize(width);
        for (auto& b : fields) b.trace.mesh.flux.assign(count,{});
        evaluate(all,nullptr,true);
        const double finalNorm = scaled(all);
        require(finalNorm<=opt.tolerance,
                opt.coupling==Coupling::OneWay ?
                "One-way ordering leaves a nonzero full residual. Check dependencies or solve fully coupled." :
                "Coupled final residual check failed.");
        out.history.back() = finalNorm;
        for (int f=0; f<width; ++f) {
            auto& b = fields[f];
            auto& t = b.trace;
            auto& field = t.mesh;
            field.residual = b.norm;
            field.iterations = out.iterations;
            field.reactions.assign(field.points.size(),0);
            for (int id : t.equation) field.values.push_back(b.x[id]);
            long double integral = 0;
            for (std::size_t i=0; i<count; ++i) {
                poll(check,i);
                for (double v : field.flux[i]) finite(v);
                integral += static_cast<long double>(geometry[i].volume)*out.sources[f][i];
            }
            out.integrals[f] = static_cast<double>(integral);
            finite(out.integrals[f]);
            // A detached field retains the same source diagnostics as a
            // Solution returned by the single-field API.
            field.integratedSource = out.integrals[f];
            field.cellSource = out.sources[f];
            long double balance = integral;
            // Contact terms cancel between sides in the global sum.
            const Vector supply = t.rhs-t.boundary*b.x;
            for (int i=0; i<b.x.size(); ++i) {
                balance += supply[i];
                if (t.prescribed[i]>=0) {
                    field.reactions[t.prescribed[i]] = b.residual[i];
                    balance += b.residual[i];
                }
            }
            field.balance = static_cast<double>(balance);
            finite(field.balance);
            out.fields.push_back(std::move(field));
        }
    }

    SystemSolution run() {
        init();
        evaluate(all);
        record();
        if (opt.coupling==Coupling::OneWay) {
            for (int f=0; f<width; ++f) {
                for (std::size_t k=0; k<opt.maxIterations; ++k) {
                    if (!step(f)) break;
                    ++out.iterations;
                    evaluate(all);
                    record();
                    if (scaled(f)<=opt.tolerance) break;
                }
                require(scaled(f)<=opt.tolerance, "One-way field Newton iteration limit reached.");
            }
        } else {
            while (out.history.back()>opt.tolerance && out.iterations<opt.maxIterations) {
                if (opt.coupling==Coupling::FullyCoupled) step(all);
                else for (int f=0; f<width; ++f) step(f);
                ++out.iterations;
                evaluate(all);
                record();
            }
            require(out.history.back()<=opt.tolerance, "Coupled Newton or segregated iteration limit reached.");
        }
        recover();
        poll(check);
        return std::move(out);
    }
};
} // namespace coupled_detail

SystemSolution solveCoupled(const SystemProblem& p,const Check& check) {
    using namespace coupled_detail;
    poll(check);
    require(!p.equations.empty() && p.equations.size()<=16, "Expected 1..16 coupled scalar equations.");
    require(p.equations.front().mesh.dimension==2 || p.equations.front().mesh.dimension==3,
            "Expected coupled triangles or tetrahedra.");
    require(bool(p.law), "Missing coupled point law.");
    return System(p,check).run();
}
} // namespace penta::mp
