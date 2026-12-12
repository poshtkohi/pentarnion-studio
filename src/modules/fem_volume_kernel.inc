// Included inside the private MFEM module implementation.
struct VolumeWork {
    const penta_fem_host_v1& host;
    const penta_fem_volume_request_v1& request;
    penta_fem_volume_result_v1& report;
    std::chrono::steady_clock::time_point started=std::chrono::steady_clock::now();
    std::map<uint64_t,std::array<double,2>> robinGroups{};
    std::vector<double> robinByAttribute{};

    void check(uint64_t units=1) {
        if(host.cancelled&&host.cancelled(host.context))
            throw Failure(PENTA_NUMERIC_CANCELLED,"Volume FEM operation cancelled.");
        if(std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count()>request.max_seconds)
            throw Failure(PENTA_NUMERIC_RESOURCE,"Volume FEM exceeded its wall-time allowance.");
        if(units>request.max_work-report.work_units)
            throw Failure(PENTA_NUMERIC_RESOURCE,"Volume FEM exceeded its explicit work allowance.");
        char error[512]{};
        if(units&&host.charge&&host.charge(host.context,units,error,sizeof(error)))
            throw Failure(PENTA_NUMERIC_RESOURCE,error[0]?error:"Volume FEM exceeded the shared work allowance.");
        report.work_units+=units;
    }
};

class VolumeField final:public mfem::Coefficient {
public:
    VolumeField(VolumeWork& work,penta_fem_volume_field_v1 function,void* context,double constant=0)
        :work_(work),function_(function),context_(context),constant_(constant) {}

    mfem::real_t Eval(mfem::ElementTransformation& transformation,const mfem::IntegrationPoint& point)override {
        work_.check();
        if(!function_)return constant_;
        mfem::Vector position(3);
        transformation.Transform(point,position);
        char error[1024]{};
        double value=0;
        ++work_.report.field_evaluations;
        if(function_(context_,position[0],position[1],position[2],&value,error,sizeof(error)))
            throw Failure(PENTA_NUMERIC_DOMAIN,error[0]?error:"A volume FEM callback failed.");
        if(!std::isfinite(value))
            throw Failure(PENTA_NUMERIC_DOMAIN,"Volume FEM callbacks must return finite real values.");
        return value;
    }
private:
    VolumeWork& work_;
    penta_fem_volume_field_v1 function_;
    void* context_;
    double constant_;
};

std::array<int,6> volumeBoundaryFaces(mfem::Mesh& mesh,VolumeWork& work) {
    if(mesh.bdr_attributes.Size()!=6||mesh.bdr_attributes.Max()!=6)
        throw Failure(PENTA_NUMERIC_INTERNAL,"Expected six distinct boundary attributes on the Cartesian volume mesh.");
    std::array<int,6> faceByAttribute;
    faceByAttribute.fill(-1);
    mfem::Array<int> indices;
    work.check(static_cast<uint64_t>(mesh.GetNBE()));
    for(int element=0;element<mesh.GetNBE();++element) {
        mesh.GetBdrElementVertices(element,indices);
        if(indices.Size()!=4)throw Failure(PENTA_NUMERIC_INTERNAL,"A volume boundary element must have four vertices.");
        const auto* origin=mesh.GetVertex(indices[0]);
        int face=-1;
        for(int axis=0;axis<3;++axis) {
            bool constant=true;
            for(int i=1;i<indices.Size();++i)
                constant=constant&&mesh.GetVertex(indices[i])[axis]==origin[axis];
            if(constant) {
                if(face>=0)throw Failure(PENTA_NUMERIC_INTERNAL,"A Cartesian boundary face is degenerate.");
                face=2*axis+(origin[axis]>0);
            }
        }
        const int attribute=mesh.GetBdrAttribute(element)-1;
        if(face<0||attribute<0||attribute>=6||(faceByAttribute[attribute]>=0&&faceByAttribute[attribute]!=face))
            throw Failure(PENTA_NUMERIC_INTERNAL,"MFEM volume boundary attributes disagree with the physical faces.");
        faceByAttribute[attribute]=face;
    }
    auto sorted=faceByAttribute;
    std::sort(sorted.begin(),sorted.end());
    if(sorted!=std::array<int,6>{0,1,2,3,4,5})
        throw Failure(PENTA_NUMERIC_INTERNAL,"MFEM did not identify all six physical volume faces.");
    return faceByAttribute;
}

class VolumeFlux final:public mfem::Coefficient {
public:
    VolumeFlux(VolumeWork& work,const std::vector<double>& values):work_(work),values_(values) {}

    mfem::real_t Eval(mfem::ElementTransformation& transformation,const mfem::IntegrationPoint&)override {
        work_.check();
        return values_.at(static_cast<std::size_t>(transformation.Attribute-1));
    }
private:
    VolumeWork& work_;
    const std::vector<double>& values_;
};

class VolumeMonitor final:public mfem::IterativeSolverController {
public:
    VolumeMonitor(VolumeWork& work,uint64_t cost):work_(work),cost_(cost) {}
    void MonitorResidual(int,mfem::real_t,const mfem::Vector&,bool)override { work_.check(cost_); }
private:
    VolumeWork& work_;
    uint64_t cost_;
};

void validateVolume(VolumeWork& work,const penta::fem::detail::VolumeLayout& layout,const uint64_t* connectivity) {
    const auto& q=work.request;
    auto& r=work.report;
    if(!q.forcing||!std::isfinite(q.diffusion)||q.diffusion<=0||!std::isfinite(q.reaction)||q.reaction<0||
       !std::isfinite(q.dirichlet_constant)||!std::isfinite(q.relative_tolerance)||
       q.relative_tolerance<=0||q.relative_tolerance>=1||!std::isfinite(q.absolute_tolerance)||q.absolute_tolerance<0||
       !std::isfinite(q.max_seconds)||q.max_seconds<=0||q.max_seconds>3600||
       !q.max_iterations||q.max_iterations>100'000||!q.max_work||q.max_work>1'000'000'000||
       q.max_bytes<65536||q.max_bytes>1073741824)
        throw Failure(PENTA_NUMERIC_ARGUMENT,"Invalid 3D FEM coefficient, tolerance or resource options.");
    if(layout.bytes>q.max_bytes||r.dof_capacity<layout.dofs||r.vertex_capacity<layout.vertices||
       r.element_capacity<layout.elements)
        throw Failure(PENTA_NUMERIC_RESOURCE,"Volume FEM assembly or retained output exceeds its explicit memory allowance.");
    if(!r.dof_coordinates||!r.dof_values||!r.mesh_vertices||!connectivity)
        throw Failure(PENTA_NUMERIC_ARGUMENT,"Volume FEM output buffers are missing.");
    r.estimated_bytes=layout.bytes;
}

using VolumeInspector=std::function<void(mfem::Mesh&,const mfem::GridFunction&,VolumeField&,VolumeField&,
                                         const std::vector<int>&,const std::vector<double>&)>;

void solveVolumeMesh(VolumeWork& work,mfem::Mesh& mesh,const penta::fem::detail::VolumeLayout& layout,
                     const std::vector<int>& essentialAttributes,const std::vector<double>& fluxValues,
                     mfem::Geometry::Type cellGeometry,mfem::Geometry::Type boundaryGeometry,
                     int cornerCount,uint64_t* connectivity,const VolumeInspector& inspect={},
                     mfem::MatrixCoefficient* diffusionTensor=nullptr,
                     std::span<const int> gaugeVertices={},
                     mfem::Coefficient* reactionCoefficient=nullptr,
                     int basis=mfem::BasisType::GaussLobatto) {
    const auto& q=work.request;
    auto& r=work.report;
    if(mesh.Dimension()!=3||mesh.SpaceDimension()!=3||static_cast<uint64_t>(mesh.GetNE())!=layout.elements||
       static_cast<uint64_t>(mesh.GetNV())!=layout.vertices)
        throw Failure(PENTA_NUMERIC_INTERNAL,"MFEM returned unexpected volume mesh dimensions.");
    for(int i=0;i<mesh.GetNV();++i) {
        const auto* position=mesh.GetVertex(i);
        std::copy_n(position,3,r.mesh_vertices+3*static_cast<std::size_t>(i));
    }
    r.elements=layout.elements;
    r.vertices=layout.vertices;
    mfem::H1_FECollection collection(static_cast<int>(q.order),3,basis);
    mfem::FiniteElementSpace space(&mesh,&collection);
    r.dofs=static_cast<uint64_t>(space.GetVSize());
    if(!r.dofs||r.dofs>layout.dofs||(cellGeometry==mfem::Geometry::CUBE&&r.dofs!=layout.dofs))
        throw Failure(PENTA_NUMERIC_RESOURCE,"The native volume H1 space exceeds the supported degrees of freedom.");
    const auto attributes=static_cast<int>(essentialAttributes.size());
    mfem::Array<int> boundary(attributes),fluxBoundary(attributes),robinBoundary(attributes);
    const bool hasRobin=!work.robinGroups.empty();
    bool hasFlux=false;
    for(int attribute=0;attribute<attributes;++attribute) {
        boundary[attribute]=essentialAttributes[attribute];
        fluxBoundary[attribute]=!boundary[attribute]&&fluxValues[attribute]!=0;
        robinBoundary[attribute]=hasRobin&&work.robinByAttribute.at(attribute)>0;
        hasFlux=hasFlux||fluxBoundary[attribute];
    }
    mfem::Array<int> essential;
    space.GetEssentialTrueDofs(boundary,essential);
    r.essential_dofs=static_cast<uint64_t>(essential.Size());
    if(!gaugeVertices.empty()) {
        if(essential.Size()||space.GetTrueVSize()!=space.GetVSize())
            throw Failure(PENTA_NUMERIC_INTERNAL,"The Neumann gauge requires an unconstrained conforming H1 space.");
        mfem::Array<int> vertexDofs;
        for(const auto vertex:gaugeVertices) {
            work.check();
            space.GetVertexDofs(vertex,vertexDofs);
            if(vertexDofs.Size()!=1||vertexDofs[0]<0||vertexDofs[0]>=space.GetTrueVSize())
                throw Failure(PENTA_NUMERIC_INTERNAL,"A Neumann gauge point needs one scalar H1 vertex DOF.");
            essential.Append(vertexDofs[0]);
        }
        essential.Sort();
        essential.Unique();
        if(static_cast<std::size_t>(essential.Size())!=gaugeVertices.size())
            throw Failure(PENTA_NUMERIC_INTERNAL,"Neumann components must have distinct gauge points.");
    }

    VolumeField forcing(work,q.forcing,q.forcing_context);
    VolumeField boundaryValue(work,q.dirichlet,q.dirichlet_context,q.dirichlet_constant);
    mfem::ConstantCoefficient diffusion(q.diffusion),reaction(q.reaction);
    const auto& rule=mfem::IntRules.Get(cellGeometry,static_cast<int>(2*q.order+4));
    work.check(layout.elements*layout.local*static_cast<uint64_t>(rule.GetNPoints()));
    VolumeFlux flux(work,fluxValues),robinCoefficient(work,work.robinByAttribute);
    mfem::LinearForm rhs(&space);
    auto* load=new mfem::DomainLFIntegrator(forcing);
    load->SetIntRule(&rule);
    rhs.AddDomainIntegrator(load);
    if(hasFlux) {
        auto* surfaceLoad=new mfem::BoundaryLFIntegrator(flux);
        surfaceLoad->SetIntRule(&mfem::IntRules.Get(boundaryGeometry,static_cast<int>(2*q.order+4)));
        rhs.AddBoundaryIntegrator(surfaceLoad,fluxBoundary);
    }
    rhs.Assemble();
    mfem::BilinearForm form(&space);
    auto* stiffness=diffusionTensor?new mfem::DiffusionIntegrator(*diffusionTensor):new mfem::DiffusionIntegrator(diffusion);
    stiffness->SetIntRule(&rule);
    form.AddDomainIntegrator(stiffness);
    if(q.reaction>0||reactionCoefficient) {
        auto* mass=new mfem::MassIntegrator(reactionCoefficient?*reactionCoefficient:reaction);
        mass->SetIntRule(&rule);
        form.AddDomainIntegrator(mass);
    }
    if(hasRobin) {
        auto* boundaryMass=new mfem::MassIntegrator(robinCoefficient);
        boundaryMass->SetIntRule(&mfem::IntRules.Get(boundaryGeometry,static_cast<int>(2*q.order+4)));
        form.AddBoundaryIntegrator(boundaryMass,robinBoundary);
    }
    form.Assemble();
    work.check();

    mfem::GridFunction solution(&space);
    solution=0.0;
    if(r.essential_dofs)solution.ProjectBdrCoefficient(boundaryValue,boundary);
    mfem::OperatorPtr system;
    mfem::Vector X,B;
    form.FormLinearSystem(essential,solution,rhs,system,X,B);
    auto* matrix=system.As<mfem::SparseMatrix>();
    if(!matrix)throw Failure(PENTA_NUMERIC_INTERNAL,"Volume FEM expected an assembled sparse matrix.");
    mfem::GSSmoother preconditioner(*matrix);
    mfem::CGSolver solver;
    solver.SetOperator(*matrix);
    solver.SetPreconditioner(preconditioner);
    solver.SetRelTol(q.relative_tolerance/4);
    solver.SetAbsTol(q.absolute_tolerance/4);
    solver.SetMaxIter(static_cast<int>(q.max_iterations));
    solver.SetPrintLevel(-1);
    VolumeMonitor monitor(work,static_cast<uint64_t>(std::max(1,matrix->NumNonZeroElems())));
    solver.SetController(monitor);
    solver.Mult(B,X);

    work.check(static_cast<uint64_t>(matrix->NumNonZeroElems()));
    mfem::Vector residual(B.Size());
    matrix->Mult(X,residual);
    residual-=B;
    double loadNorm=0;
    for(int i=0;i<B.Size();++i) {
        r.residual_norm=std::hypot(r.residual_norm,residual[i]);
        loadNorm=std::hypot(loadNorm,B[i]);
    }
    r.relative_residual=loadNorm?r.residual_norm/loadNorm:r.residual_norm;
    if(!std::isfinite(r.relative_residual)||!std::isfinite(r.residual_norm)||!std::isfinite(loadNorm))
        throw Failure(PENTA_NUMERIC_INTERNAL,"Volume FEM produced a nonfinite residual.");
    r.iterations=static_cast<uint64_t>(solver.GetNumIterations());
    r.converged=solver.GetConverged()&&r.residual_norm<=std::max(q.absolute_tolerance,q.relative_tolerance*loadNorm)*1.05;
    form.RecoverFEMSolution(X,rhs,solution);
    if(!gaugeVertices.empty())for(const auto dof:essential)
        if(solution[dof]!=0)
            throw Failure(PENTA_NUMERIC_INTERNAL,"The discrete Neumann gauge DOF is not exactly zero.");
    if(inspect)inspect(mesh,solution,forcing,boundaryValue,essentialAttributes,fluxValues);

    mfem::Array<int> vertices,indices;
    mfem::Vector position(3);
    std::vector<bool> assigned(static_cast<std::size_t>(r.dofs),false);
    for(int element=0;element<mesh.GetNE();++element) {
        work.check(layout.local);
        mesh.GetElementVertices(element,vertices);
        if(vertices.Size()!=cornerCount)throw Failure(PENTA_NUMERIC_INTERNAL,"Invalid native volume cell topology.");
        for(int j=0;j<cornerCount;++j)connectivity[cornerCount*static_cast<std::size_t>(element)+j]=static_cast<uint64_t>(vertices[j]+1);
        space.GetElementDofs(element,indices);
        auto* transform=mesh.GetElementTransformation(element);
        const auto& nodes=space.GetFE(element)->GetNodes();
        if(nodes.GetNPoints()!=indices.Size())
            throw Failure(PENTA_NUMERIC_INTERNAL,"Invalid native volume nodal basis.");
        for(int j=0;j<indices.Size();++j) {
            const auto dof=indices[j];
            if(dof<0||static_cast<uint64_t>(dof)>=r.dofs)
                throw Failure(PENTA_NUMERIC_INTERNAL,"Invalid scalar H1 volume node.");
            transform->Transform(nodes.IntPoint(j),position);
            for(std::size_t axis=0;axis<3;++axis)r.dof_coordinates[3*static_cast<std::size_t>(dof)+axis]=position[static_cast<int>(axis)];
            assigned[static_cast<std::size_t>(dof)]=true;
        }
    }
    for(int i=0;i<solution.Size();++i) {
        if(!assigned[static_cast<std::size_t>(i)]||!std::isfinite(solution[i]))
            throw Failure(PENTA_NUMERIC_INTERNAL,"Volume FEM returned an incomplete or nonfinite field.");
        r.dof_values[i]=solution[i];
    }
    if(q.exact) {
        VolumeField exact(work,q.exact,q.exact_context);
        const mfem::IntegrationRule* rules[mfem::Geometry::NumGeom]{};
        rules[cellGeometry]=&rule;
        r.l2_error=solution.ComputeL2Error(exact,rules);
        if(!std::isfinite(r.l2_error))throw Failure(PENTA_NUMERIC_DOMAIN,"Volume FEM L2 error is nonfinite.");
        r.has_exact=1;
    }
    work.check();
}

void assembleVolume(VolumeWork& work) {
    const auto& q=work.request;
    auto& r=work.report;
    penta::fem::detail::VolumeLayout layout;
    if(!penta::fem::detail::volumeLayout(q,layout))
        throw Failure(PENTA_NUMERIC_ARGUMENT,"Invalid Cartesian volume FEM discretization.");
    validateVolume(work,layout,r.hexahedra);
    if(q.dirichlet_face_mask>63||(!q.dirichlet_face_mask&&q.reaction<=0))
        throw Failure(PENTA_NUMERIC_ARGUMENT,"An all-Neumann volume solve requires a strictly positive reaction coefficient.");
    for(int face=0;face<6;++face) {
        if(!std::isfinite(q.neumann_flux[face])||
           (q.neumann_flux[face]!=0&&(q.dirichlet_face_mask&(1u<<face))))
            throw Failure(PENTA_NUMERIC_ARGUMENT,"Specify finite outward fluxes and zero flux entries on Dirichlet faces.");
    }
    std::array<double,3> lengths{};
    long double cellMeasure=1;
    for(std::size_t d=0;d<3;++d) {
        const auto lo=q.lower[d],hi=q.upper[d];
        lengths[d]=hi-lo;
        const auto width=lengths[d]/q.subdivisions[d];
        if(!std::isfinite(lo)||!std::isfinite(hi)||!std::isfinite(lengths[d])||
           !(width>0)||!(lo+width>lo)||!(hi-width<hi))
            throw Failure(PENTA_NUMERIC_ARGUMENT,"The box must have positive, representable cell widths in all three directions.");
        cellMeasure*=width;
        r.max_cell_width=std::max(r.max_cell_width,width);
    }
    if(cellMeasure<=std::numeric_limits<double>::min()||cellMeasure>std::numeric_limits<double>::max())
        throw Failure(PENTA_NUMERIC_ARGUMENT,"The 3D cell volume is outside the supported floating-point range.");

    work.check(layout.elements*layout.local*layout.local+layout.vertices);
    auto mesh=mfem::Mesh::MakeCartesian3D(static_cast<int>(q.subdivisions[0]),static_cast<int>(q.subdivisions[1]),
        static_cast<int>(q.subdivisions[2]),mfem::Element::HEXAHEDRON,lengths[0],lengths[1],lengths[2]);
    if(mesh.Dimension()!=3||mesh.SpaceDimension()!=3||static_cast<uint64_t>(mesh.GetNE())!=layout.elements||
       static_cast<uint64_t>(mesh.GetNV())!=layout.vertices)
        throw Failure(PENTA_NUMERIC_INTERNAL,"MFEM returned unexpected volume mesh dimensions.");
    const auto faceByAttribute=volumeBoundaryFaces(mesh,work);
    for(int i=0;i<mesh.GetNV();++i) {
        auto* coordinates=mesh.GetVertex(i);
        for(std::size_t j=0;j<3;++j) {
            coordinates[j]+=q.lower[j];
        }
    }
    std::vector<int> essential(6);
    std::vector<double> flux(6);
    for(std::size_t attribute=0;attribute<essential.size();++attribute) {
        const int face=faceByAttribute[attribute];
        essential[attribute]=(q.dirichlet_face_mask&(1u<<face))!=0;
        flux[attribute]=q.neumann_flux[face];
    }
    solveVolumeMesh(work,mesh,layout,essential,flux,mfem::Geometry::CUBE,mfem::Geometry::SQUARE,8,r.hexahedra);
}

template<class Assemble> int runVolume(const penta_fem_host_v1* host,const penta_fem_volume_request_v1* request,
                                       penta_fem_volume_result_v1* report,char* output,uint64_t capacity,
                                       Assemble assemble) {
    try {
        if(!host||host->struct_size<sizeof(*host)||host->abi_version!=PENTA_FEM_ABI_V1||
           !request||request->struct_size<sizeof(*request)||!report||report->struct_size<sizeof(*report))
            throw Failure(PENTA_NUMERIC_VERSION,"Incompatible native volume FEM request or host ABI.");
        report->converged=report->has_exact=0;
        report->dofs=report->vertices=report->elements=report->essential_dofs=0;
        report->iterations=report->field_evaluations=report->work_units=report->estimated_bytes=0;
        report->residual_norm=report->relative_residual=report->l2_error=report->max_cell_width=0;
        VolumeWork work{*host,*request,*report};
        SolveScope active;
        std::unique_lock lock(mfemMutex,std::defer_lock);
        work.check(0);
        while(!lock.try_lock()) {
            work.check(0);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        assemble(work);
        return PENTA_NUMERIC_OK;
    } catch(const Failure& failure) {
        text(output,capacity,failure.what());
        return failure.code;
    } catch(const std::exception& failure) {
        text(output,capacity,failure.what());
        return PENTA_NUMERIC_INTERNAL;
    } catch(...) {
        text(output,capacity,"Unknown native volume FEM failure.");
        return PENTA_NUMERIC_INTERNAL;
    }
}

int solveVolume(const penta_fem_host_v1* host,const penta_fem_volume_request_v1* request,
                penta_fem_volume_result_v1* report,char* output,uint64_t capacity) {
    return runVolume(host,request,report,output,capacity,&assembleVolume);
}

const penta_fem_volume_api_v1 volumeApi{sizeof(penta_fem_volume_api_v1),PENTA_FEM_VOLUME_ABI_V1,&solveVolume};
