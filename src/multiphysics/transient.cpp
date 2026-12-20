#include "penta/transient.hpp"
#include "coupled_core.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <utility>

namespace penta::mp {
namespace {
using namespace coupled_detail;
using coupled_detail::finite;

struct Storage {
    Vector mass, previous, older;
    long double exchange = 0, rate = 0;
};

struct Surface {
    SurfaceMesh grid;
    FieldBlock field;
};

struct Evolution : Core {
    const TransientProblem& input;
    const TimeOptions& time;
    const int count;
    std::vector<Surface> surfaces;
    std::vector<Storage> storage;
    TransientSolution result;
    double now, dt = 0;
    std::size_t triplets = 0, step = 0;

    Evolution(const TransientProblem& p,const Check& c) :
        Core(p.volume,c), input(p), time(p.time), count(width+int(p.surfaces.size())),
        surfaces(p.surfaces.size()), storage(count), now(time.start) {
        transient = true;
        if (p.law) timedLaw = [this](std::size_t cell,const Point& point,
                                   std::span<const Sample> u,std::span<Response> r) {
            input.law(now,cell,point,u,r);
        };
    }

    FieldBlock& block(int f) { return f<width ? fields[f] : surfaces[f-width].field; }
    int elements(int f) const {
        return f<width ? int(geometry.size()) : int(surfaces[f-width].grid.elements.size());
    }

    void timeline() {
        require(time.method==TimeMethod::BackwardEuler || time.method==TimeMethod::BDF2,
                "Unrecognized transient method.");
        const double duration = time.end-time.start;
        require(duration>0 && std::isfinite(duration) && time.step>0 && std::isfinite(time.step)
                && time.maxSteps && time.maxSteps<=100000 && time.saveEvery>0,
                "Invalid transient interval, step size or step limits.");
        double ratio = duration/time.step;
        const double nearest = std::round(ratio);
        if (nearest>=1 && std::abs(ratio-nearest)<=32*std::numeric_limits<double>::epsilon()*nearest)
            ratio = nearest;
        require(ratio<=double(time.maxSteps), "Transient step limit exceeded.");
        result.steps = std::max<std::size_t>(1,std::size_t(std::ceil(ratio)));
        dt = duration/double(result.steps);
        require(dt>0 && std::isfinite(1.5/dt) && time.start+dt>time.start,
                "Unrepresentable transient time step.");
    }

    void surfaceMesh(std::size_t i,std::size_t& points) {
        const auto& p = input.surfaces[i];
        auto& s = surfaces[i];
        auto& b = s.field;
        require(p.volumeField<fields.size(),"Invalid surface exchange field.");
        require(p.capacity>0 && std::isfinite(p.capacity) && p.diffusion>=0 && std::isfinite(p.diffusion),
                "Expected positive surface capacity and nonnegative tangential diffusion.");
        require(!p.facets.empty() && p.facets.size()<=mesh.boundary.size(),
                "Empty or excessive transient surface selection.");
        // Local tangential stiffness plus derivatives of two surface
        // load rows with respect to all traces and the surface state.
        const std::size_t local = 2*d*(d-1)+2*d*(width+1);
        reserve(p.facets.size(),512+48*local);
        triplets += p.facets.size()*local;
        s.grid = buildSurface(mesh,p.facets,problem.equations[0].thickness,check);
        const auto n = s.grid.points.size();
        points += n;
        require(n && points<=maxDofs,"Combined volume and surface DOF limit exceeded.");
        reserve(n,192);
        require(p.initial.size()==1 || p.initial.size()==n,
                "Initial surface values must be uniform or match its points.");
        b.start = unknowns;
        b.count = int(n);
        b.x.resize(n);
        b.freeId.reserve(n);
        auto& mass = storage[width+i].mass;
        mass.resize(n);
        for (std::size_t j=0; j<n; ++j) {
            poll(check,j);
            b.x[j] = p.initial[p.initial.size()==1 ? 0 : j];
            finite(b.x[j]);
            b.freeId.push_back(unknowns++);
            mass[j] = p.capacity*s.grid.weights[j];
            require(mass[j]>0 && std::isfinite(mass[j]),"Unrepresentable surface nodal capacity.");
        }
    }

    void setup() {
        timeline();
        require(opt.coupling==Coupling::FullyCoupled,"Transient studies require fully coupled Newton.");
        require(input.capacity.size()==fields.size(),"Expected one capacity array per volume equation.");
        init(surfaces.size());
        bool dynamic = !surfaces.empty();
        std::size_t points = 0;
        triplets = geometry.size()*corners*corners*width*width;
        for (int f=0; f<width; ++f) {
            const auto& b = fields[f];
            const auto& capacity = input.capacity[f];
            require(capacity.size()==1 || capacity.size()==geometry.size(),
                    "Volume capacity must be uniform or supplied per cell.");
            auto& mass = storage[f].mass;
            mass = Vector::Zero(b.x.size());
            for (std::size_t i=0; i<geometry.size(); ++i) {
                poll(check,i);
                const double c = capacity[capacity.size()==1 ? 0 : i];
                require(c>=0 && std::isfinite(c),"Negative or nonfinite volume capacity.");
                const double w = c*geometry[i].volume/corners;
                require(c==0 || (w>0 && std::isfinite(w)),"Unrepresentable volume nodal capacity.");
                dynamic |= w>0;
                for (int j=0; j<corners; ++j) mass[b.row(i,j)] += w;
            }
            require(mass.allFinite(),"Volume nodal capacity overflow.");
            points += b.trace.equation.size();
            triplets += b.trace.boundary.nonZeros();
        }
        require(dynamic,"Transient study needs positive capacity on at least one field.");
        for (std::size_t i=0; i<surfaces.size(); ++i) surfaceMesh(i,points);
        triplets += unknowns;
        reserve(points,128);
        const std::size_t frames = 2+(result.steps-1)/time.saveEvery;
        require(frames<=10000,"Transient saved frame limit exceeded.");
        reserve(frames,256+96*count+sizeof(double)*points);
        result.frames.reserve(frames);
        for (int f=0; f<count; ++f) {
            auto& st = storage[f];
            st.previous = st.older = block(f).x;
        }
        out.sources.resize(count);
        out.integrals.resize(count);
    }

    void resetScales() {
        for (int f=0; f<count; ++f) {
            auto& b = block(f);
            b.scale = std::size_t(f)<opt.scales.size() ? opt.scales[f] : 0;
            if (std::size_t(f)<opt.scales.size())
                require(b.scale>0 && std::isfinite(b.scale),"Invalid transient residual scale.");
        }
    }

    // First step uses BE. Difference form of BDF2 leaves constants exactly
    // unchanged and avoids subtracting three large absolute temperatures.
    void addCapacity(int f,std::vector<Triplet>* entries) {
        auto& b = block(f);
        auto& st = storage[f];
        const bool second = step>1 && time.method==TimeMethod::BDF2;
        const double a = (second ? 1.5 : 1.)/dt;
        st.rate = 0;
        for (int i=0; i<b.x.size(); ++i) {
            if (!st.mass[i]) continue;
            const double velocity = a*(b.x[i]-st.previous[i]) -
                (second ? 0.5/dt*(st.previous[i]-st.older[i]) : 0.);
            const double rate = st.mass[i]*velocity;
            st.rate += rate;
            b.residual[i] += rate;
            const int row = b.freeId[i];
            if (entries && row>=0) entries->emplace_back(row,row,st.mass[i]*a);
            if (f<width) {
                const int component = b.trace.unanchored[i];
                if (component>=0) b.valueDependent[component] = true;
            }
        }
    }

    void addSurface(int f,std::vector<Triplet>* entries,bool recover) {
        const auto& spec = input.surfaces[f-width];
        const auto& grid = surfaces[f-width].grid;
        auto& s = block(f);
        auto& v = fields[spec.volumeField];
        s.residual = Vector::Zero(s.x.size());
        std::vector<double> trace(width);
        std::vector<int> id(width);
        SurfaceResponse law;
        for (std::size_t i=0; i<grid.elements.size(); ++i) {
            poll(check,i);
            const auto& face = grid.elements[i];
            const auto& nodes = face.facet.nodes;
            const double w = face.measure/d;
            for (int j=0; j<d; ++j) {
                const auto node = nodes[j];
                const int row = s.freeId[node];
                // The off-diagonal form of the P1 tangential stiffness
                // preserves constants, including on tilted triangles.
                for (int k=0; k<d; ++k) if (k!=j && spec.diffusion>0) {
                    const double coeff = spec.diffusion*face.stiffness[3*j+k];
                    s.residual[node] += coeff*(s.x[nodes[k]]-s.x[node]);
                    if (entries && coeff!=0) {
                        entries->emplace_back(row,s.freeId[nodes[k]],coeff);
                        entries->emplace_back(row,row,-coeff);
                    }
                }
                if (recover) for (int k=0; k<d; ++k)
                    s.trace.mesh.flux[i][k] -= spec.diffusion*(s.x[node]-s.x[nodes[0]])*face.gradients[j][k];
                if (!spec.law) continue;
                // A shared surface point may abut distinct contact traces.
                // Evaluate each incident facet through its own parent cell.
                for (int h=0; h<width; ++h) {
                    id[h] = fields[h].row(face.owner,int(face.corners[j]));
                    trace[h] = fields[h].x[id[h]];
                }
                law.source = law.exchange = law.sourceSurface = law.exchangeSurface = 0;
                law.sourceVolume.assign(width,0);
                law.exchangeVolume.assign(width,0);
                try { spec.law(now,grid.points[node],s.x[node],trace,law); }
                catch (const std::domain_error& e) { throw InvalidTrial(e.what()); }
                require(law.sourceVolume.size()==fields.size() && law.exchangeVolume.size()==fields.size(),
                        "Incomplete surface Jacobian.");
                finite(law.source);
                finite(law.exchange);
                finite(law.sourceSurface);
                finite(law.exchangeSurface);
                const int target = id[spec.volumeField], other = v.freeId[target];
                const double transfer = w*law.exchange;
                s.residual[node] -= transfer+w*law.source;
                v.residual[target] += transfer;
                storage[f].exchange += transfer;
                storage[spec.volumeField].exchange -= transfer;
                if (recover) out.sources[f][i] += law.source/d;
                auto partial = [&](int col,double source,double exchange) {
                    finite(source);
                    finite(exchange);
                    if (!entries || col<0) return;
                    if (source+exchange!=0) entries->emplace_back(row,col,-w*(source+exchange));
                    if (other>=0 && exchange!=0) entries->emplace_back(other,col,w*exchange);
                };
                partial(row,law.sourceSurface,law.exchangeSurface);
                for (int h=0; h<width; ++h) {
                    auto& b = fields[h];
                    partial(b.freeId[id[h]],law.sourceVolume[h],law.exchangeVolume[h]);
                    const int component = b.trace.unanchored[id[h]];
                    if (component>=0 && (law.sourceVolume[h]!=0 || law.exchangeVolume[h]!=0))
                        b.valueDependent[component] = true;
                }
            }
        }
    }

    // Assemble a single Jacobian over all free volume and surface DOFs.
    // Prescribed volume rows are retained in the residual for reactions.
    double assemble(Sparse* matrix=nullptr,bool recover=false) {
        if (recover) for (int f=0; f<count; ++f) {
            out.sources[f].assign(elements(f),0);
            block(f).trace.mesh.flux.assign(elements(f),{});
            block(f).trace.mesh.jouleBulk=0;
        }
        std::vector<Triplet> entries;
        if (matrix) entries.reserve(triplets);
        auto* add = matrix ? &entries : nullptr;
        evaluate(all,nullptr,recover,add);
        for (auto& st : storage) st.exchange = 0;
        for (int f=width; f<count; ++f) addSurface(f,add,recover);
        double norm = 0;
        for (int f=0; f<count; ++f) {
            auto& b = block(f);
            addCapacity(f,add);
            b.norm = 0;
            for (int i=0; i<b.x.size(); ++i) {
                finite(b.residual[i]);
                if (b.freeId[i]>=0) b.norm = std::hypot(b.norm,b.residual[i]);
                if (f<width) {
                    const int component = b.trace.unanchored[i];
                    if (component>=0 && !b.valueDependent[component])
                        throw InvalidTrial("Unanchored zero-capacity volume component.");
                }
            }
            finite(b.norm);
            if (!b.scale && b.norm>opt.absoluteTolerance) b.scale = b.norm;
            if (b.norm>0) {
                const double target = opt.absoluteTolerance+opt.tolerance*b.scale;
                require(target>0 && std::isfinite(target),"Invalid transient tolerance scale.");
                norm = std::max(norm,opt.tolerance*(b.norm/target));
            }
        }
        finite(norm);
        if (matrix) {
            poll(check);
            matrix->setFromTriplets(entries.begin(),entries.end());
            poll(check);
        }
        return norm;
    }

    template<class Fn> void freeRows(Fn fn) {
        for (int f=0; f<count; ++f) {
            auto& b = block(f);
            for (int i=0; i<b.x.size(); ++i) if (b.freeId[i]>=0) fn(b,i,b.freeId[i]);
        }
    }

    void newton() {
        out.history.clear();
        out.iterations = out.backtracks = 0;
        resetScales();
        for (;;) {
            Sparse jac(unknowns,unknowns);
            const double before = assemble(&jac);
            out.history.push_back(before);
            if (before<=opt.tolerance) return;
            require(out.iterations<opt.maxIterations,"Transient Newton iteration limit reached.");
            Vector rhs(unknowns), base(unknowns);
            freeRows([&](FieldBlock& b,int i,int j) { rhs[j]=-b.residual[i]; base[j]=b.x[i]; });
            const Vector direction = solveLinear(jac,std::move(rhs),bytes,linearLimit,check);
            double alpha = opt.relaxation;
            bool accepted = false;
            for (std::size_t trial=0; trial<=opt.maxBacktracks; ++trial) {
                poll(check);
                if (trial) { ++out.backtracks; alpha *= 0.5; }
                freeRows([&](FieldBlock& b,int i,int j) { b.x[i]=base[j]+alpha*direction[j]; });
                try {
                    const double after = assemble();
                    if (after<=opt.tolerance || (after<before && after<=(1-1e-4*alpha)*before)) {
                        accepted = true;
                        break;
                    }
                } catch (const InvalidTrial&) {
                    // Invalid material states are retried at a shorter step.
                    // Exceptions from the host cancellation hook propagate.
                }
            }
            require(accepted,"Transient Newton line search failed.");
            ++out.iterations;
        }
    }

    // Supply includes reactions at fixed nodes. Internal exchange is
    // signed inward for each receiver, so it cancels across the two fields.
    void diagnostics(int f,TimeFrame& frame,bool final) {
        auto& b = block(f);
        auto& field = b.trace.mesh;
        long double generation = 0;
        for (int i=0; i<elements(f); ++i) {
            poll(check,i);
            const double measure = f<width ? geometry[i].volume : surfaces[f-width].grid.elements[i].measure;
            generation += static_cast<long double>(measure)*out.sources[f][i];
            for (double flux : field.flux[i]) finite(flux);
        }
        out.integrals[f] = static_cast<double>(generation);
        finite(out.integrals[f]);
        long double balance = generation+storage[f].exchange-storage[f].rate;
        if (final) field.reactions.assign(frame.values[f].size(),0);
        if (f<width) {
            const auto& t = b.trace;
            const Vector supply = t.rhs-t.boundary*b.x;
            for (int i=0; i<b.x.size(); ++i) {
                balance += supply[i];
                if (t.prescribed[i]>=0) {
                    balance += b.residual[i];
                    if (final) field.reactions[t.prescribed[i]] = b.residual[i];
                }
            }
        }
        frame.balance[f] = static_cast<double>(balance);
        finite(frame.balance[f]);
        if (!final) return;
        if (f>=width) {
            auto& grid = surfaces[f-width].grid;
            field.points = std::move(grid.points);
            field.measure = grid.measure;
            field.cells.reserve(grid.elements.size());
            for (const auto& e : grid.elements) {
                Cell cell;
                std::copy_n(e.facet.nodes.begin(),d,cell.nodes.begin());
                cell.tag = e.facet.tag;
                field.cells.push_back(cell);
            }
        }
        field.values = frame.values[f];
        field.balance = frame.balance[f];
        field.cellSource = out.sources[f];
        field.integratedSource = out.integrals[f];
        field.residual = b.norm;
        field.iterations = out.iterations;
        out.fields.push_back(std::move(field));
    }

    void save() {
        const bool final = step==result.steps;
        if (step) {
            const double verified = assemble(nullptr,true);
            require(verified<=opt.tolerance,"Transient full residual verification failed.");
            out.history.back() = verified;
        } else {
            // The initial state is supplied by the caller. It has exchange
            // rates and stored quantities, but no discrete time derivative.
            for (auto& b : fields) b.residual = Vector::Zero(b.x.size());
            for (int f=width; f<count; ++f) addSurface(f,nullptr,false);
        }
        auto& frame = result.frames.emplace_back();
        frame.time = now;
        frame.iterations = out.iterations;
        frame.backtracks = out.backtracks;
        frame.values.resize(count);
        frame.exchange.resize(count);
        frame.stored.resize(count);
        frame.balance.resize(count);
        for (int f=0; f<count; ++f) {
            auto& b = block(f);
            auto& values = frame.values[f];
            if (f<width) {
                values.reserve(b.trace.equation.size());
                for (int row : b.trace.equation) values.push_back(b.x[row]);
            } else values.assign(b.x.data(),b.x.data()+b.x.size());
            long double stored = 0;
            for (int i=0; i<b.x.size(); ++i) stored += static_cast<long double>(storage[f].mass[i])*b.x[i];
            frame.stored[f] = static_cast<double>(stored);
            frame.exchange[f] = static_cast<double>(storage[f].exchange);
            finite(frame.stored[f]);
            finite(frame.exchange[f]);
            if (step) diagnostics(f,frame,final);
        }
    }

    TransientSolution run() {
        setup();
        save();
        for (step=1; step<=result.steps; ++step) {
            poll(check);
            const double next = step==result.steps ? time.end : std::fma(double(step),dt,time.start);
            require(next>now,"Transient time grid cannot advance at this precision.");
            now = next;
            newton();
            result.iterations += out.iterations;
            result.backtracks += out.backtracks;
            if (step%time.saveEvery==0 || step==result.steps) save();
            for (int f=0; f<count; ++f) {
                auto& st = storage[f];
                st.older.swap(st.previous);
                st.previous = block(f).x;
            }
        }
        result.final = std::move(out);
        poll(check);
        return std::move(result);
    }
};
} // namespace

TransientSolution solveTransient(const TransientProblem& p,const Check& check) {
    poll(check);
    const auto& equations = p.volume.equations;
    require(!equations.empty() && equations.size()<=16 && p.surfaces.size()<=16-equations.size(),
            "Expected a volume field and at most 16 total transient scalar fields.");
    require(equations.front().mesh.dimension==2 || equations.front().mesh.dimension==3,
            "Expected transient triangles or tetrahedra.");
    require(p.law || p.volume.law,"Missing transient volume law.");
    return Evolution(p,check).run();
}

} // namespace penta::mp
