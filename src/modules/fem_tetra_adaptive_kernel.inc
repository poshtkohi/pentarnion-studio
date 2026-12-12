// Included after the fixed tetrahedral solve.
namespace tetra_adaptive {

using Wide=std::array<long double,3>;
using Edge=std::array<uint64_t,2>;

Edge edgeOf(uint64_t a,uint64_t b) {return {std::min(a,b),std::max(a,b)};}

Wide difference(const double* a,const double* b) {
    return {static_cast<long double>(a[0])-b[0],static_cast<long double>(a[1])-b[1],
        static_cast<long double>(a[2])-b[2]};
}

long double dot(const Wide& a,const Wide& b) {
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}

long double length(const Wide& a) {return std::hypot(a[0],a[1],a[2]);}

struct Rules {
    mfem::IntegrationRule cell,face;

    Rules():cell(27),face(9) {
        // Three-point Gauss on the unit segment, with positive transformed
        // weights on the simplex. A sampled norm should never cancel itself.
        const auto& segment=mfem::IntRules.Get(mfem::Geometry::SEGMENT,5);
        int triangle=0,tetrahedron=0;
        for(int i=0;i<3;++i)for(int j=0;j<3;++j) {
            const auto& a=segment.IntPoint(i);
            const auto& b=segment.IntPoint(j);
            const auto u=1-a.x;
            face.IntPoint(triangle++).Set2w(a.x,u*b.x,a.weight*b.weight*u);
            for(int k=0;k<3;++k) {
                const auto& c=segment.IntPoint(k);
                cell.IntPoint(tetrahedron++).Set3w(a.x,u*b.x,u*(1-b.x)*c.x,
                    a.weight*b.weight*c.weight*u*u*(1-b.x));
            }
        }
    }
};

long double diameter(mfem::Mesh& mesh,const mfem::Array<int>& ids) {
    long double result=0;
    for(int i=0;i<ids.Size();++i)for(int j=i+1;j<ids.Size();++j)
        result=std::max(result,length(difference(mesh.GetVertex(ids[i]),mesh.GetVertex(ids[j]))));
    return result;
}

std::vector<long double> indicatorSquares(VolumeWork& work,mfem::Mesh& mesh,const mfem::GridFunction& state,
    VolumeField& forcing,VolumeField& dirichlet,const std::vector<int>& essential,const std::vector<double>& flux) {
    const auto& q=work.request;
    const Rules rules;
    std::vector<long double> squares(static_cast<std::size_t>(mesh.GetNE()),0);
    std::vector<Wide> gradients(squares.size());
    mfem::Vector gradient(3);
    mfem::Array<int> ids;
    for(int e=0;e<mesh.GetNE();++e) {
        work.check(12);
        mesh.GetElementVertices(e,ids);
        const auto h=diameter(mesh,ids);
        auto& element=*mesh.GetElementTransformation(e);
        element.SetIntPoint(&rules.cell.IntPoint(0));
        state.GetGradient(element,gradient);
        for(int axis=0;axis<3;++axis)gradients[e][axis]=gradient[axis];
        long double local=0;
        for(int j=0;j<rules.cell.GetNPoints();++j) {
            const auto& point=rules.cell.IntPoint(j);
            element.SetIntPoint(&point);
            const auto weight=point.weight*static_cast<long double>(element.Weight());
            const auto defect=static_cast<long double>(forcing.Eval(element,point))-
                static_cast<long double>(q.reaction)*state.GetValue(element,point);
            local+=weight*defect*defect;
        }
        squares[e]=h*h*local/q.diffusion;
    }
    std::vector<int> boundary(static_cast<std::size_t>(mesh.GetNumFaces()),-1);
    for(int f=0;f<mesh.GetNBE();++f) {
        work.check();
        boundary.at(mesh.GetBdrElementFaceIndex(f))=f;
    }
    for(int f=0;f<mesh.GetNumFaces();++f) {
        work.check(12);
        int left=-1,right=-1;
        mesh.GetFaceElements(f,&left,&right);
        mesh.GetFaceVertices(f,ids);
        if(left<0||ids.Size()!=3)throw Failure(PENTA_NUMERIC_INTERNAL,"Invalid tetrahedral indicator face incidence.");
        const auto* origin=mesh.GetVertex(ids[0]);
        const auto a=difference(mesh.GetVertex(ids[1]),origin);
        const auto b=difference(mesh.GetVertex(ids[2]),origin);
        Wide normal{a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
        const auto area2=length(normal);
        const auto h=diameter(mesh,ids);
        if(!(area2>0&&h>0))throw Failure(PENTA_NUMERIC_DOMAIN,"A tetrahedral indicator face has zero area.");
        for(auto& coordinate:normal)coordinate/=area2;
        const auto scale=h*(area2/2)/q.diffusion;
        const auto leftFlux=q.diffusion*dot(gradients[left],normal);
        if(right>=0) {
            const auto jump=leftFlux-q.diffusion*dot(gradients[right],normal);
            const auto half=scale*jump*jump/2;
            squares[left]+=half;
            squares[right]+=half;
            continue;
        }
        const auto boundaryIndex=boundary[f];
        if(boundaryIndex<0)throw Failure(PENTA_NUMERIC_INTERNAL,"An exterior indicator face lacks its boundary attribute.");
        const auto attribute=static_cast<std::size_t>(mesh.GetBdrAttribute(boundaryIndex)-1);
        if(essential.at(attribute)) {
            auto& face=*mesh.GetBdrElementTransformation(boundaryIndex);
            long double local=0;
            for(int j=0;j<rules.face.GetNPoints();++j) {
                const auto& point=rules.face.IntPoint(j);
                face.SetIntPoint(&point);
                const auto defect=static_cast<long double>(dirichlet.Eval(face,point))-state.GetValue(face,point);
                local+=point.weight*static_cast<long double>(face.Weight())*defect*defect;
            }
            squares[left]+=q.diffusion*local/h;
        } else {
            const auto faceVertices=ids;
            mesh.GetElementVertices(left,ids);
            bool away=false;
            for(const auto id:ids)if(std::find(faceVertices.begin(),faceVertices.end(),id)==faceVertices.end()) {
                away=dot(normal,difference(mesh.GetVertex(id),origin))<0;
                break;
            }
            const auto mismatch=flux.at(attribute)-(away?leftFlux:-leftFlux);
            squares[left]+=scale*mismatch*mismatch;
        }
    }
    return squares;
}

Edge longestEdge(const double* vertices,const uint64_t* corners) {
    long double maximum=-1;
    Edge chosen{};
    for(std::size_t i=0;i<4;++i)for(std::size_t j=i+1;j<4;++j) {
        const auto e=edgeOf(corners[i],corners[j]);
        const auto h=length(difference(vertices+3*(e[0]-1),vertices+3*(e[1]-1)));
        if(h>maximum||(h==maximum&&e<chosen)) {
            maximum=h;
            chosen=e;
        }
    }
    return chosen;
}

// Only selected original edges are indexed. Sequential replacements append
// the new child to any remaining relevant edges. Stale entries are ignored
// when an earlier split removed that edge from the original child.
template<std::size_t CornerCount> class EdgeIncidence {
public:
    EdgeIncidence(const uint64_t* data,std::size_t count,const std::set<Edge>& edges,VolumeWork& work)
        :corners_(data,data+4*count),work_(work) {
        for(const auto& key:edges)rows_.try_emplace(key);
        for(std::size_t row=0;row<count;++row)attach(row);
    }

    std::size_t size() const {return corners_.size()/4;}
    std::vector<uint64_t> takeRows() {return std::move(corners_);}

    std::size_t active(const Edge& key) {
        const auto& candidates=rows_.at(key);
        work_.check(candidates.size());
        return static_cast<std::size_t>(std::count_if(candidates.begin(),candidates.end(),
            [&](std::size_t row){return has(row,key);}));
    }

    void split(const Edge& key,uint64_t midpoint) {
        for(const auto row:rows_.at(key)) {
            work_.check();
            if(!has(row,key))continue;
            std::array<uint64_t,4> child{};
            auto* original=corners_.data()+4*row;
            std::copy_n(original,4,child.data());
            *std::find(original,original+CornerCount,key[1])=midpoint;
            *std::find(child.begin(),child.begin()+CornerCount,key[0])=midpoint;
            const auto newRow=size();
            corners_.insert(corners_.end(),child.begin(),child.end());
            attach(newRow);
        }
    }

private:
    bool has(std::size_t row,const Edge& key) const {
        const auto* first=corners_.data()+4*row;
        const auto* end=first+CornerCount;
        return std::find(first,end,key[0])!=end&&std::find(first,end,key[1])!=end;
    }

    void attach(std::size_t row) {
        work_.check(CornerCount*(CornerCount-1)/2);
        const auto* v=corners_.data()+4*row;
        for(std::size_t i=0;i<CornerCount;++i)for(std::size_t j=i+1;j<CornerCount;++j)
            if(const auto found=rows_.find(edgeOf(v[i],v[j]));found!=rows_.end())
                found->second.push_back(row);
    }

    std::vector<uint64_t> corners_;
    std::map<Edge,std::vector<std::size_t>> rows_;
    VolumeWork& work_;
};

struct MeshInput {
    std::vector<double> vertices;
    std::vector<uint64_t> cells,faces;

    void bind(penta_fem_tetra_request_v1& q) const {
        q.vertex_count=vertices.size()/3;
        q.element_count=cells.size()/4;
        q.boundary_count=faces.size()/4;
        q.vertices=vertices.data();
        q.tetrahedra=cells.data();
        q.boundary_faces=faces.data();
    }
};

struct Marked {
    std::set<Edge> edges;
    uint64_t count=0;
};

Marked mark(VolumeWork& work,const penta_fem_tetra_result_v1& current,const std::vector<long double>& squares,
            long double total,double fraction) {
    std::vector<std::size_t> order(squares.size());
    std::iota(order.begin(),order.end(),0);
    work.check(order.size()*16);
    std::sort(order.begin(),order.end(),[&](auto a,auto b){
        return squares[a]==squares[b]?a<b:squares[a]>squares[b];
    });
    const auto target=total*fraction;
    long double accumulated=0;
    Marked result;
    for(const auto e:order) {
        work.check(6);
        if(squares[e]<=0)break;
        result.edges.insert(longestEdge(current.base.mesh_vertices,current.tetrahedra+4*e));
        ++result.count;
        accumulated+=squares[e];
        if(accumulated>=target)break;
    }
    return result;
}

std::optional<MeshInput> refine(VolumeWork& work,const penta_fem_tetra_result_v1& current,
                                const std::set<Edge>& edges,uint64_t cap) {
    EdgeIncidence<4> cells(current.tetrahedra,current.base.elements,edges,work);
    EdgeIncidence<3> faces(current.boundary_faces,current.boundary_count,edges,work);
    const auto* start=current.base.mesh_vertices;
    std::vector<double> coordinates(start,start+3*current.base.vertices);
    for(const auto& edge:edges) {
        const auto count=cells.active(edge);
        if(count>cap-cells.size())return {};
        if(!count)throw Failure(PENTA_NUMERIC_INTERNAL,"A marked tetrahedral edge lost every incident element.");
        const auto midpoint=coordinates.size()/3+1;
        for(std::size_t axis=0;axis<3;++axis) {
            const auto a=coordinates[3*(edge[0]-1)+axis];
            const auto b=coordinates[3*(edge[1]-1)+axis];
            coordinates.push_back(std::midpoint(a,b));
        }
        if(faces.active(edge)>4*cap-faces.size())return {};
        // Keeping one midpoint for every incident volume cell and exterior
        // triangle makes the subdivisions agree on their common faces.
        cells.split(edge,midpoint);
        faces.split(edge,midpoint);
    }
    return MeshInput{std::move(coordinates),cells.takeRows(),faces.takeRows()};
}

void adapt(VolumeWork& work,const penta_fem_tetra_adaptive_request_v1& q,penta_fem_tetra_adaptive_result_v1& out) {
    penta::fem::detail::VolumeLayout storage;
    if(!penta::fem::detail::tetraAdaptiveLayout(q,storage)||!std::isfinite(q.tolerance)||q.tolerance<=0||
       !std::isfinite(q.mark_fraction)||q.mark_fraction<=0||q.mark_fraction>1)
        throw Failure(PENTA_NUMERIC_ARGUMENT,"Adaptive tetrahedral FEM requires P1, a positive tolerance, and bounded marking and refinement options.");
    validateVolume(work,storage,out.tetra.tetrahedra);
    if(!out.indicators||!out.history||out.indicator_capacity<storage.elements||out.history_capacity<q.max_refinements+1)
        throw Failure(PENTA_NUMERIC_RESOURCE,"Adaptive tetrahedral FEM output buffers are too small.");
    auto mesh=q.tetra;
    MeshInput workingMesh;
    std::vector<long double> squares;
    const VolumeInspector inspector=[&](mfem::Mesh& live,const mfem::GridFunction& state,VolumeField& forcing,
                                       VolumeField& boundary,const std::vector<int>& essential,const std::vector<double>& flux) {
        if(work.report.converged)squares=indicatorSquares(work,live,state,forcing,boundary,essential,flux);
    };

    for(unsigned level=0;;++level) {
        auto& r=work.report;
        r.relative_residual=r.residual_norm=r.l2_error=r.max_cell_width=0;
        r.has_exact=r.converged=0;
        tetra::assemble(work,mesh,out.tetra,inspector);
        r.estimated_bytes=storage.bytes;
        auto& step=out.history[out.history_count++];
        step={r.elements,r.dofs,0,r.converged,r.converged,0,r.l2_error,r.relative_residual};
        if(!r.converged) {
            out.status=PENTA_FEM_ADAPTIVE_LINEAR_FAILURE;
            return;
        }
        long double total=0;
        for(std::size_t i=0;i<squares.size();++i) {
            if(!std::isfinite(squares[i])||squares[i]<0)
                throw Failure(PENTA_NUMERIC_DOMAIN,"A tetrahedral residual indicator is outside its numerical range.");
            total+=squares[i];
            out.indicators[i]=static_cast<double>(std::sqrt(squares[i]));
        }
        step.indicator=static_cast<double>(std::sqrt(total));
        if(!std::isfinite(step.indicator))
            throw Failure(PENTA_NUMERIC_DOMAIN,"The total tetrahedral residual indicator is outside its numerical range.");
        if(step.indicator<=q.tolerance) {
            out.status=PENTA_FEM_ADAPTIVE_TOLERANCE_REACHED;
            return;
        }
        if(level>=q.max_refinements) {
            out.status=PENTA_FEM_ADAPTIVE_REFINEMENT_LIMIT;
            return;
        }
        if(mesh.element_count>=storage.elements) {
            out.status=PENTA_FEM_ADAPTIVE_ELEMENT_LIMIT;
            return;
        }
        const auto marked=mark(work,out.tetra,squares,total,q.mark_fraction);
        step.marked_cells=marked.count;
        auto proposed=refine(work,out.tetra,marked.edges,storage.elements);
        if(!proposed) {
            out.status=PENTA_FEM_ADAPTIVE_ELEMENT_LIMIT;
            return;
        }
        workingMesh=std::move(*proposed);
        workingMesh.bind(mesh);
    }
}

int solve(const penta_fem_host_v1* host,const penta_fem_tetra_adaptive_request_v1* request,
          penta_fem_tetra_adaptive_result_v1* report,char* output,uint64_t capacity) {
    if(!request||request->struct_size<sizeof(*request)||request->tetra.struct_size<sizeof(request->tetra)||
       !report||report->struct_size<sizeof(*report)||report->tetra.struct_size<sizeof(report->tetra)) {
        text(output,capacity,"Incompatible adaptive tetrahedral FEM ABI.");
        return PENTA_NUMERIC_VERSION;
    }
    report->status=0;
    report->history_count=0;
    report->tetra.boundary_count=0;
    return runVolume(host,&request->tetra.base,&report->tetra.base,output,capacity,[&](VolumeWork& work) {
        adapt(work,*request,*report);
    });
}

const penta_fem_tetra_adaptive_api_v1 api{sizeof(penta_fem_tetra_adaptive_api_v1),
                                         PENTA_FEM_TETRA_ADAPTIVE_ABI_V1,&solve};
} // namespace tetra_adaptive
