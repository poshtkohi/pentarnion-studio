// Included after the shared 3D H1 volume assembly.
namespace tetra {

using Face=std::array<int,3>;
using Edge=std::array<int,2>;
using Cell=std::array<int,4>;

struct IncidentFace {
    Face outward{};
    int owner=-1;
    bool interior=false;
    uint64_t group=1;
};

class Components {
public:
    explicit Components(std::size_t count):parent_(count),size_(count,1) {
        for(std::size_t i=0;i<count;++i)parent_[i]=static_cast<int>(i);
    }
    int root(int i) {
        while(parent_[i]!=i) {
            parent_[i]=parent_[parent_[i]];
            i=parent_[i];
        }
        return i;
    }
    void join(int a,int b) {
        a=root(a);
        b=root(b);
        if(a==b)return;
        if(size_[a]<size_[b])std::swap(a,b);
        parent_[b]=a;
        size_[a]+=size_[b];
    }
private:
    std::vector<int> parent_,size_;
};

template<std::size_t N> std::array<int,N> sorted(std::array<int,N> key) {
    std::sort(key.begin(),key.end());
    return key;
}

bool oddOrientation(const Face& face) {
    return ((face[0]>face[1])+(face[0]>face[2])+(face[1]>face[2]))%2!=0;
}

[[noreturn]] void invalid(const char* message) { throw Failure(PENTA_NUMERIC_ARGUMENT,message); }
bool validGroup(uint64_t group) { return group>0&&group<=2147483647; }

int vertexId(uint64_t index,uint64_t count) {
    if(!index||index>count)invalid("An unstructured FEM vertex index is outside its one-based mesh.");
    return static_cast<int>(index-1);
}

void orient(Cell& cell,const double* vertices,VolumeWork& work) {
    std::array<std::array<long double,3>,3> a{};
    long double longest=0;
    for(std::size_t i=0;i<4;++i) {
        const auto* first=vertices+3*cell[i];
        for(std::size_t j=i+1;j<4;++j) {
            const auto* second=vertices+3*cell[j];
            std::array<long double,3> edge{};
            for(std::size_t axis=0;axis<3;++axis)edge[axis]=static_cast<long double>(second[axis])-first[axis];
            longest=std::max(longest,std::hypot(edge[0],edge[1],edge[2]));
            if(i==0)a[j-1]=edge;
        }
    }
    if(!std::isfinite(longest)||longest<=0||longest>std::numeric_limits<double>::max())
        invalid("A tetrahedron has degenerate or unrepresentable edge lengths.");
    for(auto& edge:a)for(auto& coordinate:edge)coordinate/=longest;
    const auto det=a[0][0]*(a[1][1]*a[2][2]-a[1][2]*a[2][1])-
        a[0][1]*(a[1][0]*a[2][2]-a[1][2]*a[2][0])+
        a[0][2]*(a[1][0]*a[2][1]-a[1][1]*a[2][0]);
    const auto jacobian=std::abs(det)*longest*longest*longest;
    if(std::abs(det)<=64*std::numeric_limits<double>::epsilon()||
       jacobian<=std::numeric_limits<double>::min()||jacobian>std::numeric_limits<double>::max())
        invalid("A tetrahedron is degenerate, too poorly conditioned, or outside the supported volume range.");
    if(det<0)std::swap(cell[1],cell[2]);
    work.report.max_cell_width=std::max(work.report.max_cell_width,static_cast<double>(longest));
}

void checkExterior(const std::vector<const IncidentFace*>& faces,std::size_t vertices,VolumeWork& work) {
    std::map<Edge,std::vector<std::size_t>> sides;
    std::vector<std::vector<std::size_t>> fans(vertices);
    for(std::size_t i=0;i<faces.size();++i) {
        work.check(6);
        const auto& triangle=faces[i]->outward;
        for(std::size_t j=0;j<3;++j) {
            fans[triangle[j]].push_back(i);
            auto& side=sides[sorted(Edge{triangle[j],triangle[(j+1)%3]})];
            side.push_back(i);
            if(side.size()>2)invalid("An exterior tetrahedral boundary edge is nonmanifold.");
        }
    }
    for(const auto& [edge,around]:sides)
        if(around.size()!=2)invalid("The tetrahedral exterior has an open boundary edge.");
    for(std::size_t vertex=0;vertex<vertices;++vertex) {
        work.check();
        if(fans[vertex].empty())continue;
        std::set<std::size_t> remaining(fans[vertex].begin(),fans[vertex].end());
        std::vector<std::size_t> queue{*remaining.begin()};
        remaining.erase(queue.front());
        for(std::size_t cursor=0;cursor<queue.size();++cursor) {
            for(const int corner:faces[queue[cursor]]->outward) {
                if(corner==static_cast<int>(vertex))continue;
                const auto& pair=sides.at(sorted(Edge{static_cast<int>(vertex),corner}));
                const auto next=pair[0]==queue[cursor]?pair[1]:pair[0];
                if(remaining.erase(next))queue.push_back(next);
            }
        }
        if(!remaining.empty())invalid("Separate exterior face fans meet at one tetrahedral boundary vertex.");
    }
}

using MeshDiscretizer=std::function<void(mfem::Mesh&,const std::vector<int>&,const std::vector<double>&)>;

void assemble(VolumeWork& work,const penta_fem_tetra_request_v1& q,penta_fem_tetra_result_v1& out,
              const VolumeInspector& inspect={},mfem::MatrixCoefficient* diffusionTensor=nullptr,
              bool neumannGauge=false,mfem::Coefficient* reactionCoefficient=nullptr,
              int basis=mfem::BasisType::GaussLobatto,const MeshDiscretizer& discretize={}) {
    penta::fem::detail::VolumeLayout layout;
    const auto layoutValid=discretize?penta::fem::detail::tetraDarcyLayout(q,layout):
        penta::fem::detail::tetraLayout(q,layout);
    if(!layoutValid)invalid("Unsupported tetrahedral mesh size or finite-element order.");
    validateVolume(work,layout,out.tetrahedra);
    if(out.boundary_capacity<4*layout.elements)
        throw Failure(PENTA_NUMERIC_RESOURCE,"Tetrahedral boundary capacity is smaller than the declared bound.");
    if(q.all_dirichlet>1||(q.all_dirichlet&&q.dirichlet_count)||!q.vertices||!q.tetrahedra||!out.boundary_faces||
       (q.boundary_count&&!q.boundary_faces)||(q.dirichlet_count&&!q.dirichlet_groups)||
       (q.neumann_count&&(!q.neumann_groups||!q.neumann_flux)))
        invalid("Tetrahedral mesh, exterior boundary or group buffers are missing or inconsistent.");
    if(!neumannGauge&&!reactionCoefficient&&work.request.reaction==0&&!q.all_dirichlet&&!q.dirichlet_count)
        invalid("Pure Neumann tetrahedral components require a strictly positive reaction coefficient.");

    std::set<std::array<double,3>> positions;
    for(std::size_t i=0;i<layout.vertices;++i) {
        work.check();
        const auto* p=q.vertices+3*i;
        if(!std::isfinite(p[0])||!std::isfinite(p[1])||!std::isfinite(p[2]))
            invalid("Tetrahedral vertex coordinates must be finite.");
        if(!positions.insert({p[0],p[1],p[2]}).second)
            invalid("The tetrahedral mesh has duplicate vertex coordinates.");
    }
    std::map<Face,IncidentFace> incidence;
    std::vector<Cell> cells;
    cells.reserve(layout.elements);
    Components components(layout.elements);
    std::vector<int> vertexOwner(layout.vertices,-1);
    for(std::size_t i=0;i<layout.elements;++i) {
        work.check(24);
        Cell cell{};
        for(std::size_t j=0;j<4;++j)cell[j]=vertexId(q.tetrahedra[4*i+j],layout.vertices);
        const auto key=sorted(cell);
        if(std::adjacent_find(key.begin(),key.end())!=key.end())
            invalid("Each tetrahedron needs four distinct vertex indices.");
        orient(cell,q.vertices,work);
        const auto [a,b,c,d]=cell;
        for(const Face face:std::array<Face,4>{Face{b,c,d},Face{a,d,c},Face{a,b,d},Face{a,c,b}}) {
            auto [it,inserted]=incidence.try_emplace(sorted(face),IncidentFace{face,static_cast<int>(i)});
            if(inserted)continue;
            auto& earlier=it->second;
            if(earlier.interior)invalid("An interior tetrahedral face has more than two incident cells.");
            if(oddOrientation(earlier.outward)==oddOrientation(face))
                invalid("Duplicate or overlapping tetrahedra share a face with inconsistent incidence.");
            earlier.interior=true;
            components.join(earlier.owner,static_cast<int>(i));
        }
        cells.push_back(cell);
    }
    for(std::size_t i=0;i<cells.size();++i) {
        work.check();
        const auto component=components.root(static_cast<int>(i));
        for(const auto index:cells[i]) {
            auto& owner=vertexOwner[index];
            if(owner>=0&&owner!=component)invalid("Disconnected tetrahedral components touch at a vertex or edge.");
            owner=component;
        }
    }
    if(std::find(vertexOwner.begin(),vertexOwner.end(),-1)!=vertexOwner.end())
        invalid("The tetrahedral mesh has unused vertices.");

    std::set<Face> tagged;
    for(std::size_t i=0;i<q.boundary_count;++i) {
        work.check();
        const auto* row=q.boundary_faces+4*i;
        const auto key=sorted(Face{vertexId(row[0],layout.vertices),vertexId(row[1],layout.vertices),
                                   vertexId(row[2],layout.vertices)});
        const auto it=incidence.find(key);
        if(it==incidence.end()||it->second.interior||!tagged.insert(key).second||!validGroup(row[3]))
            invalid("Boundary tags need distinct exterior triangles and positive integer group IDs.");
        it->second.group=row[3];
    }
    std::vector<const IncidentFace*> faces;
    std::map<uint64_t,int> attributes;
    for(const auto& [face,incident]:incidence) {
        work.check();
        if(incident.interior)continue;
        faces.push_back(&incident);
        attributes.try_emplace(incident.group,0);
    }
    if(faces.empty())invalid("The unstructured tetrahedral mesh has no exterior boundary.");
    checkExterior(faces,layout.vertices,work);

    int attribute=0;
    for(auto& [group,id]:attributes)id=++attribute;
    std::vector<int> essential(attributes.size(),static_cast<int>(q.all_dirichlet));
    std::vector<double> flux(attributes.size(),0);
    for(std::size_t i=0;i<q.dirichlet_count;++i) {
        work.check();
        const auto it=attributes.find(q.dirichlet_groups[i]);
        if(it==attributes.end()||essential[it->second-1])
            invalid("Dirichlet groups must be present and unique on the tetrahedral boundary.");
        essential[it->second-1]=1;
    }
    std::set<uint64_t> fluxGroups;
    for(std::size_t i=0;i<q.neumann_count;++i) {
        work.check();
        const auto group=q.neumann_groups[i];
        const auto it=attributes.find(group);
        const auto value=q.neumann_flux[i];
        if(it==attributes.end()||!fluxGroups.insert(group).second||!std::isfinite(value)||
           (essential[it->second-1]&&value!=0))
            invalid("Neumann rows require distinct boundary groups, finite flux and zero flux on Dirichlet groups.");
        flux[it->second-1]=value;
    }
    if(!work.robinGroups.empty()) {
        work.robinByAttribute.assign(attributes.size(),0);
        for(const auto& [group,data]:work.robinGroups) {
            work.check();
            const auto it=attributes.find(group);
            if(it==attributes.end()||essential[it->second-1]||fluxGroups.contains(group))
                invalid("Robin groups must exist and be distinct from Dirichlet and Neumann groups.");
            work.robinByAttribute[it->second-1]=data[0];
            flux[it->second-1]=data[1];
        }
    }
    std::vector<int> gaugeVertices;
    if(neumannGauge) {
        if(work.request.reaction!=0||q.all_dirichlet||q.dirichlet_count)
            invalid("A vertex gauge applies to pure Neumann Poisson only.");
        std::set<int> componentsSeen;
        for(std::size_t vertex=0;vertex<vertexOwner.size();++vertex) {
            work.check();
            if(componentsSeen.insert(vertexOwner[vertex]).second)
                gaugeVertices.push_back(static_cast<int>(vertex));
        }
    } else if(work.request.reaction==0&&!reactionCoefficient) {
        std::set<int> fixed;
        for(const auto* face:faces)if(essential[attributes.at(face->group)-1])
            fixed.insert(components.root(face->owner));
        for(const auto owner:vertexOwner)if(!fixed.contains(owner))
            invalid("Each tetrahedral component needs a Dirichlet group or a strictly positive reaction coefficient.");
    }

    work.check(layout.elements*layout.local*layout.local+layout.vertices);
    mfem::Mesh mesh(3,static_cast<int>(layout.vertices),static_cast<int>(layout.elements),static_cast<int>(faces.size()),3);
    for(std::size_t i=0;i<layout.vertices;++i)mesh.AddVertex(q.vertices+3*i);
    for(const auto& cell:cells)mesh.AddTet(cell.data());
    for(const auto* face:faces)mesh.AddBdrTriangle(face->outward.data(),attributes.at(face->group));
    mesh.FinalizeTetMesh(1,0,false);
    if(static_cast<std::size_t>(mesh.GetNBE())!=faces.size()||mesh.bdr_attributes.Max()!=attribute)
        throw Failure(PENTA_NUMERIC_INTERNAL,"MFEM returned unexpected tetrahedral boundary topology.");
    for(std::size_t i=0;i<faces.size();++i) {
        const auto& face=*faces[i];
        for(std::size_t j=0;j<3;++j)out.boundary_faces[4*i+j]=static_cast<uint64_t>(face.outward[j]+1);
        out.boundary_faces[4*i+3]=face.group;
    }
    out.boundary_count=faces.size();
    if(discretize) {
        discretize(mesh,essential,flux);
        work.report.estimated_bytes=layout.bytes;
        return;
    }
    solveVolumeMesh(work,mesh,layout,essential,flux,mfem::Geometry::TETRAHEDRON,mfem::Geometry::TRIANGLE,4,
                    out.tetrahedra,inspect,diffusionTensor,gaugeVertices,reactionCoefficient,basis);
}

int solve(const penta_fem_host_v1* host,const penta_fem_tetra_request_v1* request,
          penta_fem_tetra_result_v1* report,char* output,uint64_t capacity) {
    if(!request||request->struct_size<sizeof(*request)||!report||report->struct_size<sizeof(*report)) {
        text(output,capacity,"Incompatible tetrahedral FEM ABI.");
        return PENTA_NUMERIC_VERSION;
    }
    report->boundary_count=0;
    return runVolume(host,&request->base,&report->base,output,capacity,[&](VolumeWork& work) {
        assemble(work,*request,*report);
    });
}

const penta_fem_tetra_api_v1 api{sizeof(penta_fem_tetra_api_v1),PENTA_FEM_TETRA_ABI_V1,&solve};
} // namespace tetra
