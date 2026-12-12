// Included after the validated affine tetrahedral geometry and certificates.
namespace tetra_darcy {
using Face=tetra::Face;
using tetra_certified::Triple;
using tetra_certified::Rational;
using tetra_certified::dyadic;
using tetra_certified::dot;
using tetra_certified::cross;

struct BoundaryFace { int attribute=-1, outward=0; };
struct FaceMoment {
    int unknown=-1;
    BoundaryFace boundary;
    double area=0,fixed=0;
};
struct Cell {
    std::array<Face,4> faces;
    std::array<int,4> signs;
    std::array<Triple,4> points;
    Rational determinant;
    double load=0;
};

double toDouble(const Rational& value) {
    const auto result=value.convert_to<double>();
    if(!std::isfinite(result))throw Failure(PENTA_NUMERIC_DOMAIN,"Darcy tetrahedral arithmetic exceeded binary64.");
    return result;
}

void discretize(VolumeWork& work,mfem::Mesh& mesh,const std::vector<int>& essential,
                const std::vector<double>& prescribed,penta_fem_tetra_darcy_result_v1& result) {
    auto& report=result.tetra.base;
    const auto& request=work.request;
    VolumeField forcing(work,request.forcing,request.forcing_context);
    std::map<Face,FaceMoment> faces;
    std::vector<Cell> cells;
    cells.reserve(static_cast<std::size_t>(mesh.GetNE()));
    mfem::Array<int> nodes;
    const auto& rule=mfem::IntRules.Get(mfem::Geometry::TETRAHEDRON,6);
    for(int index=0;index<mesh.GetNE();++index) {
        work.check(64);
        mesh.GetElementVertices(index,nodes);
        Cell cell;
        cell.determinant=tetra_certified::affineMap(mesh,nodes).determinant;
        for(unsigned i=0;i<4;++i) {
            result.tetra.tetrahedra[4*static_cast<std::size_t>(index)+i]=static_cast<uint64_t>(nodes[i]+1);
            for(unsigned axis=0;axis<3;++axis)cell.points[i][axis]=dyadic(mesh.GetVertex(nodes[i])[axis]);
        }
        for(unsigned omitted=0;omitted<4;++omitted) {
            std::array<unsigned,3> indices{(omitted+1)%4,(omitted+2)%4,(omitted+3)%4};
            std::sort(indices.begin(),indices.end(),[&](unsigned i,unsigned j){return nodes[i]<nodes[j];});
            const auto i=indices[0],j=indices[1],k=indices[2];
            const Face face{nodes[i],nodes[j],nodes[k]};
            Triple a,b,inward;
            for(unsigned axis=0;axis<3;++axis) {
                a[axis]=cell.points[j][axis]-cell.points[i][axis];
                b[axis]=cell.points[k][axis]-cell.points[i][axis];
                inward[axis]=cell.points[omitted][axis]-cell.points[i][axis];
            }
            const auto normal=cross(a,b);
            const auto orientation=dot(normal,inward);
            if(abs(orientation)!=cell.determinant)
                throw Failure(PENTA_NUMERIC_INTERNAL,"RT0 face orientation was inconsistent with the exact cell volume.");
            cell.faces[omitted]=face;
            cell.signs[omitted]=orientation<0?1:-1;
            const auto [position,inserted]=faces.try_emplace(face);
            if(inserted) {
                position->second.boundary.outward=cell.signs[omitted];
                const auto norm=std::hypot(toDouble(normal[0]),toDouble(normal[1]),toDouble(normal[2]));
                position->second.area=norm/2;
            }
        }
        auto& transform=*mesh.GetElementTransformation(index);
        const auto determinant=toDouble(cell.determinant);
        for(int i=0;i<rule.GetNPoints();++i) {
            const auto& point=rule.IntPoint(i);
            cell.load=std::fma(point.weight*determinant,forcing.Eval(transform,point),cell.load);
        }
        if(!std::isfinite(cell.load))throw Failure(PENTA_NUMERIC_DOMAIN,"Darcy source integral overflowed.");
        cells.push_back(std::move(cell));
    }

    for(int index=0;index<mesh.GetNBE();++index) {
        work.check();
        mesh.GetBdrElementVertices(index,nodes);
        faces.at(tetra::sorted(Face{nodes[0],nodes[1],nodes[2]})).boundary.attribute=mesh.GetBdrAttribute(index)-1;
    }
    int freeCount=0;
    for(auto& [id,face]:faces) {
        (void)id;
        const auto attr=face.boundary.attribute;
        if(attr>=0&&!essential.at(attr))
            face.fixed=face.boundary.outward*face.area*prescribed.at(attr);
        else face.unknown=freeCount++;
    }
    const auto size=freeCount+mesh.GetNE();
    const auto n=static_cast<uint64_t>(size);
    work.check(n*n+n*n*n/3);
    mfem::DenseMatrix matrix(size);
    matrix=0.;
    mfem::Vector rhs(size);
    rhs=0.;
    for(std::size_t element=0;element<cells.size();++element) {
        work.check(64);
        const auto& cell=cells[element];
        const auto pressure=freeCount+static_cast<int>(element);
        rhs[pressure]=-cell.load;
        std::array<Triple,4> shifted{};
        Triple sum{};
        Rational square=0;
        for(unsigned i=0;i<4;++i) {
            for(unsigned axis=0;axis<3;++axis) {
                shifted[i][axis]=cell.points[i][axis]-cell.points[0][axis];
                sum[axis]+=shifted[i][axis];
            }
            square+=dot(shifted[i],shifted[i]);
        }
        square=(square+dot(sum,sum))/20;
        Triple centre{};
        for(unsigned axis=0;axis<3;++axis)centre[axis]=sum[axis]/4;
        const Rational factor=Rational(2)/(3*cell.determinant*dyadic(request.diffusion));
        for(unsigned i=0;i<4;++i) {
            const auto& face=faces.at(cell.faces[i]);
            const auto index=face.unknown;
            if(index<0) {
                rhs[pressure]+=cell.signs[i]*face.fixed;
                continue;
            }
            matrix(index,pressure)=-cell.signs[i];
            matrix(pressure,index)=-cell.signs[i];
            if(face.boundary.attribute>=0)
                rhs[index]=-cell.signs[i]*request.dirichlet_constant;
            for(unsigned j=0;j<4;++j) {
                Triple offset{};
                for(unsigned axis=0;axis<3;++axis)offset[axis]=shifted[i][axis]+shifted[j][axis];
                const Rational exactMass=factor*(square-dot(centre,offset)+dot(shifted[i],shifted[j]));
                const auto mass=cell.signs[i]*cell.signs[j]*toDouble(exactMass);
                const auto& other=faces.at(cell.faces[j]);
                if(other.unknown<0)rhs[index]-=mass*other.fixed;
                else matrix(index,other.unknown)+=mass;
            }
        }
    }

    mfem::DenseMatrix factored(matrix);
    std::vector<int> pivots(static_cast<std::size_t>(size));
    mfem::LUFactors factorization(factored.Data(),pivots.data());
    if(!factorization.Factor(size))throw Failure(PENTA_NUMERIC_DOMAIN,"The mixed Darcy system is numerically singular.");
    mfem::Vector values(rhs);
    factorization.Solve(size,1,values.GetData());
    work.check(n*n);
    mfem::Vector residual(size);
    matrix.Mult(values,residual);
    residual-=rhs;
    const auto residualNorm=residual.Norml2(), loadNorm=rhs.Norml2();
    if(!std::isfinite(residualNorm)||!std::isfinite(loadNorm))
        throw Failure(PENTA_NUMERIC_DOMAIN,"The mixed Darcy solve produced a nonfinite residual.");
    report.residual_norm=residualNorm;
    report.relative_residual=loadNorm>0?residualNorm/loadNorm:residualNorm;
    report.converged=residualNorm<=std::max(request.absolute_tolerance,request.relative_tolerance*loadNorm);
    report.dofs=report.elements=cells.size();
    report.vertices=static_cast<uint64_t>(mesh.GetNV());
    for(int i=0;i<mesh.GetNV();++i)std::copy_n(mesh.GetVertex(i),3,report.mesh_vertices+3*i);
    const auto value=[&](const FaceMoment& face){return face.unknown<0?face.fixed:values[face.unknown];};
    result.face_count=0;
    for(const auto& [id,face]:faces) {
        work.check();
        const auto index=result.face_count++;
        for(unsigned corner=0;corner<3;++corner)
            result.face_vertices[3*index+corner]=static_cast<uint64_t>(id[corner]+1);
        result.face_flux[index]=value(face);
    }
    for(std::size_t element=0;element<cells.size();++element) {
        work.check(25);
        const auto& cell=cells[element];
        report.dof_values[element]=values[freeCount+static_cast<int>(element)];
        Rational outward=0;
        Triple centre{},affine{};
        for(unsigned i=0;i<4;++i) {
            const auto flux=cell.signs[i]*value(faces.at(cell.faces[i]));
            outward+=dyadic(flux);
            const Rational alpha=dyadic(flux)*2/cell.determinant;
            for(unsigned axis=0;axis<3;++axis) {
                centre[axis]+=cell.points[i][axis]/4;
                affine[axis]-=alpha*cell.points[i][axis];
            }
            for(unsigned j=0;j<i;++j) {
                Triple edge{};
                for(unsigned axis=0;axis<3;++axis)edge[axis]=cell.points[i][axis]-cell.points[j][axis];
                report.max_cell_width=std::max(report.max_cell_width,std::sqrt(toDouble(dot(edge,edge))));
            }
        }
        for(unsigned axis=0;axis<3;++axis) {
            report.dof_coordinates[3*element+axis]=toDouble(centre[axis]);
            result.flux_coefficients[4*element+axis]=toDouble(affine[axis]);
        }
        result.flux_coefficients[4*element+3]=toDouble(2*outward/cell.determinant);
        result.cell_balance[element]=toDouble(outward-dyadic(cell.load));
    }
}

int solve(const penta_fem_host_v1* host,const penta_fem_tetra_request_v1* input,
          penta_fem_tetra_darcy_result_v1* result,char* output,uint64_t capacity) {
    if(!input||input->struct_size<sizeof(*input)||!result||result->struct_size<sizeof(*result)||
       result->tetra.struct_size<sizeof(result->tetra)) {
        text(output,capacity,"Incompatible tetrahedral mixed Darcy ABI.");
        return PENTA_NUMERIC_VERSION;
    }
    if(input->base.reaction!=0||input->base.exact||input->base.dirichlet||input->element_count>64||
       input->element_count<1||!result->flux_coefficients||!result->cell_balance||
       !result->face_vertices||!result->face_flux||result->face_capacity<4*input->element_count) {
        text(output,capacity,"Darcy RT0/P0 requires bounded tetrahedra and constant pressure and flux boundary data.");
        return PENTA_NUMERIC_ARGUMENT;
    }
    return runVolume(host,&input->base,&result->tetra.base,output,capacity,[&](VolumeWork& work) {
        const tetra::MeshDiscretizer discretizer=[&](mfem::Mesh& mesh,const auto& essential,const auto& flux) {
            discretize(work,mesh,essential,flux,*result);
        };
        tetra::assemble(work,*input,result->tetra,{},nullptr,false,nullptr,mfem::BasisType::GaussLobatto,discretizer);
    });
}

const penta_fem_tetra_darcy_api_v1 api{sizeof(api),PENTA_FEM_TETRA_DARCY_ABI_V1,&solve};
} // namespace tetra_darcy
