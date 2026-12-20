#include "trace_system.hpp"

#include <Eigen/Cholesky>
#include <Eigen/LU>
#include <Eigen/SparseCore>

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <numeric>
#include <set>
#include <stdexcept>

namespace penta::mp {
namespace {
using Vec = Eigen::Vector3d;
using Mat = Eigen::Matrix3d;
using Vector = Eigen::VectorXd;
using Sparse = Eigen::SparseMatrix<double, Eigen::RowMajor>;
using Face = std::array<int,3>; // sorted vertex IDs, padded with -1 in 2D
constexpr double eps = std::numeric_limits<double>::epsilon();

void require(bool ok, const char* text) {
    if (!ok) throw std::runtime_error(text);
}

void poll(const Check& check, std::size_t i = 0) {
    if (check && i % 512 == 0) check();
}

struct Sets {
    std::vector<int> parent;
    explicit Sets(int n) : parent(n, -1) {}
    int root(int a) {
        if (parent[a] < 0) return a;
        return parent[a] = root(parent[a]);
    }
    void join(int a, int b) {
        a = root(a);
        b = root(b);
        if (a == b) return;
        if (parent[a] > parent[b]) std::swap(a,b);
        parent[a] += parent[b];
        parent[b] = a;
    }
};

struct Element {
    Eigen::Matrix<double,3,4> gradient;
    Mat tensor;
    double volume;
};

struct Side {
    int cell = -1;
    int opposite = -1;
};

struct Owners {
    Side left, right;
    bool labelled = false;
    double conductance = -1; // exact continuity unless explicitly split
};

void preflight(const Problem& p, bool volume = true) {
    const Mesh& m = p.mesh;
    const auto& l = p.limits;
    const auto n = m.cells.size();
    require(m.dimension == 2 || m.dimension == 3, "Expected a 2D or 3D mesh.");
    require(n && n <= l.maxCells && n <= std::numeric_limits<int>::max()/128,
            "Empty mesh or cell limit exceeded.");
    require(!m.vertices.empty() && m.vertices.size() <= l.maxDofs && m.vertices.size() <= 4*n,
            "Invalid vertex count or DOF limit exceeded.");
    require(m.boundary.size() <= 4*n && m.interfaces.size() <= 2*n &&
            p.boundaries.size() <= m.boundary.size() && p.contacts.size() <= m.interfaces.size(),
            "Too many facet assignments.");
    require(!volume || (p.source.size() == n && p.conductivity.size() == n),
            "Expected one conductivity tensor and source per element.");
    require(p.thickness > 0 && std::isfinite(p.thickness) && (m.dimension == 2 || p.thickness == 1),
            "Thickness must be finite and positive and applies only in 2D.");
    require(std::isfinite(p.initial), "Nonfinite field starting value.");
    require(l.maxIterations && l.tolerance > 0 && l.tolerance < 1, "Invalid solver limits or tolerance.");
    // Conservative peak for geometry, ordered face maps, triplets, both sparse
    // assembly buffers, constraints, Krylov vectors and output. Bound indices
    // independently of user-specified budgets. Each facet is assigned at most once.
    const std::uint64_t bytes = 4096ull + 2048ull*n + 896ull*m.boundary.size() +
                                1664ull*m.interfaces.size() + 256ull*std::min(l.maxDofs,4*n);
    require(bytes <= l.maxBytes, "Stationary FEM memory limit exceeded.");
}

Vec position(const Mesh& mesh, int i) {
    return Eigen::Map<const Vec>(mesh.vertices[i].data());
}

Element element(const Problem& p, int i, bool volume) {
    const auto& mesh = p.mesh;
    const int d = mesh.dimension;
    const auto& v = mesh.cells[i].nodes;
    Mat jac = Mat::Identity();
    for (int j=0; j<d; ++j) jac.col(j) = position(mesh,v[j+1]) - position(mesh,v[0]);
    const double h = jac.leftCols(d).cwiseAbs().maxCoeff();
    require(std::isfinite(h) && h > 0, "Degenerate mesh element.");
    jac.leftCols(d) /= h;
    const double det = std::abs(jac.determinant());
    require(det > 64*eps, "Degenerate or ill-conditioned mesh element.");
    Element e;
    e.volume = d == 2 ? det*h*h*p.thickness/2 : det*h*h*h/6;
    e.gradient.setZero();
    e.gradient.middleCols(1,d) = jac.inverse().transpose().leftCols(d)/h;
    e.gradient.col(0) = -e.gradient.middleCols(1,d).rowwise().sum();
    require(e.volume > 0 && std::isfinite(e.volume) && e.gradient.allFinite(),
            "Unrepresentable element volume or gradients.");
    e.tensor.setIdentity();
    if (!volume) return e;
    require(std::isfinite(p.source[i]), "Nonfinite volumetric source.");
    for (int j=0; j<d; ++j)
        for (int k=0; k<d; ++k)
            e.tensor(j,k) = p.conductivity[i][3*j+k];
    require(e.tensor.allFinite() && e.tensor == e.tensor.transpose(), "Expected a finite symmetric conductivity.");
    require(e.tensor.llt().info() == Eigen::Success, "Conductivity must be positive definite.");
    return e;
}

struct Assembly {
    const Problem& problem;
    const Mesh& mesh;
    const Check& check;
    int d;
    Solution out;
    std::vector<Element> elements;
    std::map<Face,Owners> faces;
    std::vector<Face> boundary;
    std::vector<int> equation; // one for each retained physical point
    std::vector<Eigen::Triplet<double>> entries;
    Vector rhs, fixed;
    std::vector<int> prescribed;

    Assembly(const Problem& p, const Check& c) : problem(p), mesh(p.mesh), check(c), d(mesh.dimension) {}

    int corner(Side s, int vertex) const {
        for (int j=0; j<=d; ++j)
            if (mesh.cells[s.cell].nodes[j] == std::size_t(vertex)) return j;
        throw std::runtime_error("Inconsistent facet ownership.");
    }
    int point(Side s, int vertex) const {
        return static_cast<int>(out.cells[s.cell].nodes[corner(s,vertex)]);
    }
    int row(Side s, int vertex) const { return equation[point(s,vertex)]; }
    Vec normal(Side s) const {
        const Vec g = elements[s.cell].gradient.col(s.opposite);
        return -g/g.stableNorm();
    }
    double area(Side s) const {
        const auto& e = elements[s.cell];
        const double a = d*e.volume*e.gradient.col(s.opposite).stableNorm();
        require(std::isfinite(a) && a > 0, "Invalid facet measure.");
        return a;
    }

    Face label(const Facet& f, bool interior) {
        Face key{-1,-1,-1};
        for (int j=0; j<d; ++j) {
            require(f.nodes[j] < mesh.vertices.size(), "Invalid facet vertex index.");
            key[j] = static_cast<int>(f.nodes[j]);
        }
        std::sort(key.begin(),key.end());
        auto it = faces.find(key);
        require(it != faces.end() && (it->second.right.cell >= 0) == interior,
                "Facet does not match the requested boundary or interface.");
        require(!it->second.labelled, "Duplicate labelled facet.");
        it->second.labelled = true;
        return key;
    }

    void geometry(bool volume = true) {
        std::set<Point> positions;
        for (std::size_t i=0; i<mesh.vertices.size(); ++i) {
            poll(check,i);
            require(position(mesh,i).allFinite() && (d == 3 || mesh.vertices[i][2] == 0),
                    "Invalid mesh vertex. Planar geometry must have z = 0.");
            require(positions.insert(mesh.vertices[i]).second, "Coincident mesh vertices.");
        }
        elements.reserve(mesh.cells.size());
        for (int i=0; i<int(mesh.cells.size()); ++i) {
            poll(check,i);
            const auto& nodes = mesh.cells[i].nodes;
            for (int j=0; j<=d; ++j) require(nodes[j]<mesh.vertices.size(), "Invalid element vertex index.");
            const auto& e = elements.emplace_back(element(problem,i,volume));
            out.measure += e.volume;
            for (int j=0; j<=d; ++j) {
                Face key{-1,-1,-1};
                int count = 0;
                for (int k=0; k<=d; ++k) if (j!=k) key[count++] = static_cast<int>(nodes[k]);
                std::sort(key.begin(),key.end());
                auto& owners = faces[key];
                if (owners.left.cell < 0) owners.left = {i,j};
                else {
                    require(owners.right.cell < 0, "Nonmanifold facet has more than two owners.");
                    owners.right = {i,j};
                    require(normal(owners.left).dot(normal(owners.right)) < 0,
                            "Duplicate cells or overlapping elements on a shared facet.");
                }
            }
        }
        require(std::isfinite(out.measure), "Mesh measure overflow.");
        for (const auto& f : mesh.boundary) {
            poll(check,boundary.size());
            boundary.push_back(label(f,false));
        }
        std::vector<Face> interfaces;
        for (const auto& f : mesh.interfaces) {
            poll(check,interfaces.size());
            interfaces.push_back(label(f,true));
        }
        for (const auto& c : problem.contacts) {
            require(!c.facets.empty() && std::isfinite(c.conductance) && c.conductance >= 0,
                    "Contact requires facets and a finite nonnegative conductance.");
            for (auto i : c.facets) {
                require(i < interfaces.size(), "Invalid contact facet index.");
                auto& face = faces.at(interfaces[i]);
                require(face.conductance < 0, "Duplicate contact assignment.");
                face.conductance = c.conductance;
            }
        }
    }

    // A corner belongs to the same trace as its neighbour only across a
    // perfectly conducting face. This also resolves multi-material junctions.
    void traces() {
        const int n = int(mesh.cells.size())*(d+1);
        Sets corners(n);
        std::size_t count = 0;
        for (const auto& [key,o] : faces) {
            poll(check,count++);
            if (o.right.cell < 0 || o.conductance >= 0) continue;
            for (int v : key) if (v>=0)
                corners.join(o.left.cell*(d+1)+corner(o.left,v),o.right.cell*(d+1)+corner(o.right,v));
        }
        out.points = mesh.vertices;
        out.cells = mesh.cells;
        std::vector<bool> used(mesh.vertices.size());
        std::vector<int> index(n,-1);
        for (int i=0; i<n; ++i) {
            poll(check,i);
            auto& node = out.cells[i/(d+1)].nodes[i%(d+1)];
            int& id = index[corners.root(i)];
            if (id < 0) {
                if (used[node]) {
                    require(out.points.size() < problem.limits.maxDofs, "Split trace DOF limit exceeded.");
                    id = static_cast<int>(out.points.size());
                    out.points.push_back(mesh.vertices[node]);
                } else {
                    used[node] = true;
                    id = static_cast<int>(node);
                }
            }
            node = id;
        }
        require(std::all_of(used.begin(),used.end(),[](bool x){return x;}), "Unused mesh vertex.");
    }

    void periodic(const Boundary& b, Sets& equivalent) const {
        require(b.facets.size() == b.paired.size(), "Periodic boundaries need matching facet counts.");
        // Translate the two lower bounding corners to the origin. Spatial bins
        // avoid a quadratic search on large paired surfaces. Matching only
        // the vertices is insufficient in 3D: check the triangulations too.
        std::set<int> left, right;
        std::set<Face> targets;
        Vec lo[2], hi[2];
        for (int side=0; side<2; ++side) {
            lo[side] = Vec::Constant(std::numeric_limits<double>::max());
            hi[side] = -lo[side];
            const auto& list = side ? b.paired : b.facets;
            for (std::size_t j=0; j<list.size(); ++j) {
                poll(check,j);
                const auto& key = boundary[list[j]];
                if (side) targets.insert(key);
                for (int v : key) if (v>=0) {
                    (side ? right : left).insert(v);
                    lo[side] = lo[side].cwiseMin(position(mesh,v));
                    hi[side] = hi[side].cwiseMax(position(mesh,v));
                }
            }
        }
        const double extent = (hi[0]-lo[0]).maxCoeff();
        const double scale = std::max({lo[0].cwiseAbs().maxCoeff(),lo[1].cwiseAbs().maxCoeff(),
                                       hi[0].cwiseAbs().maxCoeff(),hi[1].cwiseAbs().maxCoeff()});
        const double tol = 1e-10*extent + 32*eps*scale;
        require(left.size() == right.size() && std::isfinite(tol) && tol > 0 &&
                ((hi[1]-lo[1])-(hi[0]-lo[0])).cwiseAbs().maxCoeff() <= tol,
                "Incompatible periodic boundary geometry.");
        using Bin = std::array<long long,3>;
        auto bin = [&](int v,int side) {
            const Vec key = (position(mesh,v)-lo[side])/tol;
            return Bin{(long long)key[0],(long long)key[1],(long long)key[2]};
        };
        std::map<Bin,int> grid;
        for (int v : right) require(grid.emplace(bin(v,1),v).second, "Ambiguous periodic vertices.");
        std::map<int,int> pair;
        std::set<int> matched;
        for (int v : left) {
            poll(check,pair.size());
            const auto [x,y,z] = bin(v,0);
            int w = -1;
            for (int a=-1; a<=1; ++a) for (int c=-1; c<=1; ++c) for (int f=-1; f<=1; ++f) {
                auto it = grid.find(Bin{x+a,y+c,z+f});
                if (it == grid.end()) continue;
                const Vec diff = (position(mesh,v)-lo[0])-(position(mesh,it->second)-lo[1]);
                if (diff.cwiseAbs().maxCoeff() > tol) continue;
                require(w < 0, "Ambiguous periodic match.");
                w = it->second;
            }
            require(w >= 0 && matched.insert(w).second, "Periodic boundary vertices do not match.");
            pair[v] = w;
        }
        for (auto i : b.facets) {
            const auto& from = boundary[i];
            Face to = from;
            for (int& v : to) if (v>=0) v = pair.at(v);
            std::sort(to.begin(),to.end());
            require(targets.contains(to), "Periodic triangulations do not match.");
            Side a = faces.at(from).left, c = faces.at(to).left;
            require(normal(a).dot(normal(c)) < -1 + 1e-8, "Periodic facets must have opposite normals.");
            for (int v : from) if (v>=0) equivalent.join(point(a,v),point(c,pair.at(v)));
        }
    }

    void constraints() {
        Sets equivalent(int(out.points.size()));
        std::vector<bool> assigned(boundary.size());
        for (const auto& b : problem.boundaries) {
            require(!b.facets.empty() && std::isfinite(b.value) && std::isfinite(b.coefficient),
                    "Expected nonempty boundary and finite data.");
            for (auto list : {&b.facets,&b.paired}) for (auto i : *list) {
                require(i<boundary.size() && !assigned[i], "Invalid or duplicate boundary assignment.");
                assigned[i] = true;
            }
            require(b.type == BoundaryType::Periodic || b.paired.empty(), "Only periodic boundaries accept pairs.");
            require(b.type == BoundaryType::Robin ? b.coefficient >= 0 : b.coefficient == 0,
                    "Only Robin boundaries take a nonnegative coefficient.");
            if (b.type == BoundaryType::Periodic) periodic(b,equivalent);
        }
        const int n = int(out.points.size());
        std::vector<int> number(n,-1);
        int ndof = 0;
        for (int i=0; i<n; ++i) {
            int& id = number[equivalent.root(i)];
            if (id<0) id = ndof++;
            equation.push_back(id);
        }
        rhs = Vector::Zero(ndof);
        fixed = Vector::Zero(ndof);
        prescribed.assign(ndof,-1);
    }

    // The P1 trace mass matrix is area*(1+delta_ij)/(d*(d+1)).
    // It integrates both Robin exchange and contact jumps exactly.
    void assemble(std::vector<int>* unanchored = nullptr) {
        Sets connected(int(rhs.size()));
        std::vector<bool> anchored(rhs.size());
        for (int i=0; i<int(elements.size()); ++i) {
            poll(check,i);
            const auto& e = elements[i];
            const auto& nodes = out.cells[i].nodes;
            for (int j=1; j<=d; ++j) connected.join(equation[nodes[j]],equation[nodes[0]]);
            if (unanchored) continue;
            const Eigen::Matrix4d local = e.volume*e.gradient.transpose()*e.tensor*e.gradient;
            require(local.allFinite() && local.diagonal().head(d+1).minCoeff() > 0,
                    "Unrepresentable element stiffness.");
            for (int j=0; j<=d; ++j) {
                const int a = equation[nodes[j]];
                rhs[a] += problem.source[i]*e.volume/(d+1);
                for (int k=0; k<=d; ++k)
                    entries.emplace_back(a,equation[nodes[k]],local(std::min(j,k),std::max(j,k)));
            }
        }
        std::size_t count = 0;
        for (const auto& [key,o] : faces) {
            poll(check,count++);
            if (o.conductance <= 0) continue;
            const double weight = o.conductance*area(o.left)/(d*(d+1));
            require(std::isfinite(weight) && weight>0, "Unrepresentable interface conductance.");
            for (int v : key) if (v>=0) {
                const int a = row(o.left,v), b = row(o.right,v);
                connected.join(a,b);
                for (int w : key) if (w>=0) {
                    const int c = row(o.left,w), f = row(o.right,w);
                    const double g = weight*(1+(v==w));
                    entries.emplace_back(a,c, g);
                    entries.emplace_back(b,f, g);
                    entries.emplace_back(a,f,-g);
                    entries.emplace_back(b,c,-g);
                }
            }
        }
        for (const auto& b : problem.boundaries) for (auto i : b.facets) {
            poll(check,count++);
            const auto& key = boundary[i];
            Side s = faces.at(key).left;
            const double a = area(s);
            for (int v : key) if (v>=0) {
                const int id = row(s,v);
                switch (b.type) {
                case BoundaryType::Fixed:
                    require(prescribed[id] < 0 || fixed[id] == b.value,
                            "Conflicting prescribed values at a shared or periodic DOF.");
                    prescribed[id] = point(s,v);
                    fixed[id] = b.value;
                    anchored[id] = true;
                    break;
                case BoundaryType::Flux:
                    rhs[id] += b.value*a/d;
                    break;
                case BoundaryType::Robin: {
                    const double weight = b.coefficient*a/d;
                    require(std::isfinite(weight) && (weight>0 || b.coefficient==0),
                            "Unrepresentable Robin conductance.");
                    anchored[id] = anchored[id] || weight > 0;
                    rhs[id] += b.value*weight;
                    for (int w : key) if (w>=0)
                        entries.emplace_back(id,row(s,w),weight*(1+(v==w))/(d+1));
                    break;
                }
                case BoundaryType::Insulated:
                case BoundaryType::Periodic:
                    require(b.value==0, "Insulated and periodic boundaries do not accept loads.");
                    break;
                default: throw std::runtime_error("Unsupported stationary boundary type.");
                }
            }
        }
        for (int i=0; i<rhs.size(); ++i) if (anchored[i]) anchored[connected.root(i)] = true;
        for (int i=0; i<rhs.size(); ++i) {
            const int component = connected.root(i);
            if (unanchored) unanchored->push_back(anchored[component] ? -1 : component);
            else require(anchored[component], "Unanchored component: singular stationary diffusion system.");
        }
        require(rhs.allFinite(), "Nonfinite assembled right hand side.");
    }

    // Solve on free rows only. Keep the original matrix for the independent
    // residual check and for recovering reactions at prescribed points.
    Vector solve(const Sparse& matrix) {
        Vector x = fixed;
        auto project = [&](Vector& v) {
            for (int i=0; i<v.size(); ++i) if (prescribed[i]>=0) v[i] = 0;
        };
        Vector scale = matrix.diagonal();
        for (int i=0; i<scale.size(); ++i) {
            if (prescribed[i]>=0) { scale[i]=0; continue; }
            require(scale[i]>0 && std::isfinite(scale[i]), "Nonpositive or invalid assembled diagonal.");
            scale[i] = 1/std::sqrt(scale[i]);
        }
        Vector r = rhs - matrix*x;
        project(r);
        out.residual = r.stableNorm();
        require(std::isfinite(out.residual), "Invalid initial residual.");
        if (out.residual==0) return x;
        // Reference the same free RHS for every guess. A near-exact initial
        // temperature should not tighten the requested residual to roundoff squared.
        const double target = problem.limits.tolerance*out.residual;
        if (problem.initial!=0) {
            for (int i=0; i<x.size(); ++i) if (prescribed[i]<0) x[i]=problem.initial;
            r = rhs - matrix*x;
            project(r);
            out.residual = r.stableNorm();
            require(std::isfinite(out.residual), "Nonfinite residual from initial field.");
            if (out.residual<=target) return x;
        }
        Vector z = scale.cwiseProduct(r);
        double rho = z.squaredNorm();
        Vector direction = scale.cwiseProduct(z);
        for (std::size_t k=0; k<problem.limits.maxIterations; ++k) {
            poll(check);
            Vector product = matrix*direction;
            project(product);
            const double curvature = direction.dot(product);
            require(curvature>0 && std::isfinite(curvature) && rho>0 && std::isfinite(rho),
                    "PCG breakdown: singular, indefinite or ill-conditioned system.");
            const double step = rho/curvature;
            x += step*direction;
            r -= step*product;
            out.iterations = k+1;
            const double estimate = r.stableNorm();
            require(std::isfinite(estimate) && x.allFinite(), "Nonfinite PCG iterate.");
            const bool verify = estimate<=target || out.iterations==problem.limits.maxIterations;
            if (verify) {
                r = rhs-matrix*x;
                project(r);
                out.residual = r.stableNorm();
                if (out.residual<=target) return x;
            }
            z = scale.cwiseProduct(r);
            const double next = z.squaredNorm();
            // Restart if the recursive residual was too optimistic.
            if (verify) direction = scale.cwiseProduct(z);
            else direction = scale.cwiseProduct(z) + (next/rho)*direction;
            rho = next;
        }
        throw std::runtime_error("PCG iteration limit reached before residual convergence.");
    }

    void recover(const Sparse& matrix, const Vector& x) {
        const Vector reaction = matrix*x-rhs;
        require(reaction.allFinite(), "Nonfinite reactions.");
        out.reactions.assign(out.points.size(),0);
        out.cellSource = problem.source;
        long double source = 0;
        long double balance = 0;
        for (int i=0; i<x.size(); ++i) {
            balance += rhs[i];
            if (prescribed[i]>=0) {
                out.reactions[prescribed[i]] = reaction[i];
                balance += reaction[i];
            }
        }
        for (int id : equation) out.values.push_back(x[id]);
        for (const auto& b : problem.boundaries) if (b.type==BoundaryType::Robin) {
            for (auto i : b.facets) {
                const auto& key = boundary[i];
                const Side s = faces.at(key).left;
                const double weight = b.coefficient*area(s)/d;
                for (int v : key) if (v>=0) balance -= weight*x[row(s,v)];
            }
        }
        out.balance = static_cast<double>(balance);
        require(std::isfinite(out.balance), "Nonfinite supply balance.");
        for (std::size_t i=0; i<elements.size(); ++i) {
            poll(check,i);
            const auto& nodes = out.cells[i].nodes;
            const auto& e = elements[i];
            source += static_cast<long double>(e.volume)*out.cellSource[i];
            Vec gradient = Vec::Zero();
            for (int j=1; j<=d; ++j)
                gradient += (out.values[nodes[j]]-out.values[nodes[0]])*e.gradient.col(j);
            const Vec flux = -e.tensor*gradient;
            require(flux.allFinite(), "Nonfinite flux.");
            out.flux.push_back({flux[0],flux[1],flux[2]});
        }
        out.integratedSource = static_cast<double>(source);
        require(std::isfinite(out.integratedSource), "Nonfinite integrated source.");
    }

    Sparse prepare(std::vector<int>* unanchored = nullptr) {
        geometry(!unanchored);
        traces();
        constraints();
        assemble(unanchored);
        poll(check);
        Sparse matrix(rhs.size(),rhs.size());
        matrix.setFromTriplets(entries.begin(),entries.end());
        poll(check);
        for (int i=0; i<matrix.nonZeros(); ++i)
            require(std::isfinite(matrix.valuePtr()[i]), "Nonfinite system matrix.");
        return matrix;
    }

    Solution run() {
        const Sparse matrix = prepare();
        const Vector x = solve(matrix);
        recover(matrix,x);
        poll(check);
        return std::move(out);
    }
};
} // namespace

detail::TraceSystem detail::prepareTraces(const Problem& p, std::vector<Simplex>* geometry,
                                          const Check& check) {
    poll(check);
    preflight(p,false);
    Assembly a(p,check);
    TraceSystem t;
    t.boundary = a.prepare(&t.unanchored);
    t.rhs = std::move(a.rhs);
    t.fixed = std::move(a.fixed);
    t.prescribed = std::move(a.prescribed);
    t.equation = std::move(a.equation);
    t.mesh = std::move(a.out);
    if (geometry) {
        geometry->reserve(a.elements.size());
        for (const auto& e : a.elements) geometry->push_back({e.gradient,e.volume});
    }
    return t;
}

Solution solveStationary(const Problem& p, const Check& check) {
    poll(check);
    preflight(p);
    return Assembly(p,check).run();
}

} // namespace penta::mp
