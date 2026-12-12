TetraVolumeResult Module::solveTetraVolume(penta_fem_tetra_request_v1 request,
    const std::shared_ptr<std::atomic_bool>& cancellation,const std::function<void(std::size_t)>& charge,
    bool mixedDarcy) const {
    detail::VolumeLayout layout;
    if(!(mixedDarcy?detail::tetraDarcyLayout(request,layout):detail::tetraLayout(request,layout)))
        throw Error(PENTA_NUMERIC_ARGUMENT,"Volume FEM requires bounded tetrahedra and H1 order 1..3.");
    if(layout.bytes>request.base.max_bytes||request.base.max_bytes>1073741824)
        throw Error(PENTA_FEM_TETRA_RESOURCE,"Tetrahedral FEM estimated assembly and output exceed the memory allowance.");

    (void)api();
    const penta_fem_tetra_api_v1* capability=nullptr;
    const penta_fem_tetra_darcy_api_v1* mixedCapability=nullptr;
    {
        std::lock_guard lock(moduleMutex);
        const auto handle=modules.at(path_).handle;
        const auto lookup=[&](const char* name) {
#ifdef _WIN32
            return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(handle),name));
#else
            return dlsym(handle,name);
#endif
        };
        if(mixedDarcy) {
            const auto query=reinterpret_cast<penta_fem_tetra_darcy_query_function_v1>(
                lookup("penta_fem_tetra_darcy_query_v1"));
            mixedCapability=query?query(PENTA_FEM_TETRA_DARCY_ABI_V1):nullptr;
        } else {
            const auto query=reinterpret_cast<penta_fem_tetra_query_function_v1>(lookup("penta_fem_tetra_query_v1"));
            capability=query?query(PENTA_FEM_TETRA_ABI_V1):nullptr;
        }
    }
    const auto available=mixedDarcy?
        mixedCapability&&mixedCapability->struct_size>=sizeof(*mixedCapability)&&
        mixedCapability->abi_version==PENTA_FEM_TETRA_DARCY_ABI_V1&&mixedCapability->solve:
        capability&&capability->struct_size>=sizeof(*capability)&&
        capability->abi_version==PENTA_FEM_TETRA_ABI_V1&&capability->solve;
    if(!available)
        throw Error(PENTA_NUMERIC_VERSION,"The loaded FEM module lacks the requested tetrahedral capability.");

    TetraVolumeResult result;
    auto& field=result.field;
    field.coordinates.resize(3*layout.dofs);
    field.values.resize(layout.dofs);
    field.vertices.resize(3*layout.vertices);
    result.tetrahedra.resize(4*layout.elements);
    result.boundaryFaces.resize(16*layout.elements);
    auto& base=field.report;
    request.struct_size=sizeof(request);
    request.base.struct_size=sizeof(request.base);
    base.struct_size=sizeof(base);
    base.dof_capacity=layout.dofs;
    base.vertex_capacity=layout.vertices;
    base.element_capacity=layout.elements;
    base.dof_coordinates=field.coordinates.data();
    base.dof_values=field.values.data();
    base.mesh_vertices=field.vertices.data();

    penta_fem_tetra_result_v1 report{sizeof(report),0,base,0,4*layout.elements,
                                     result.tetrahedra.data(),result.boundaryFaces.data()};
    Host context{&cancellation,&charge,{},runtime::ParallelSettings{},runtime::ParallelStatistics{},1};
    penta_fem_host_v1 host{sizeof(host),PENTA_FEM_ABI_V1,&context,Host::cancelled,Host::account};
    char error[1024]{};
    int status=0;
    runtime::ThreadBudget::instance().withReservation([&]{
        if(mixedDarcy) {
            result.faceVertices.resize(12*layout.elements);
            result.faceFlux.resize(4*layout.elements);
            result.rt0Coefficients.resize(4*layout.elements);
            result.cellBalance.resize(layout.elements);
            penta_fem_tetra_darcy_result_v1 mixed{sizeof(mixed),report,0,4*layout.elements,
                result.faceVertices.data(),result.faceFlux.data(),result.rt0Coefficients.data(),result.cellBalance.data()};
            status=mixedCapability->solve(&host,&request,&mixed,error,sizeof(error));
            if(!status) {
                if(mixed.face_count<4||mixed.face_count>4*layout.elements)
                    throw Error(PENTA_NUMERIC_VERSION,"Mixed tetrahedral FEM returned an inconsistent face count.");
                report=mixed.tetra;
                result.faceVertices.resize(3*mixed.face_count);
                result.faceFlux.resize(mixed.face_count);
            }
        } else status=capability->solve(&host,&request,&report,error,sizeof(error));
    });
    if(context.failure)std::rethrow_exception(context.failure);
    if(status)throw Error(status,error[0]?error:"Native tetrahedral FEM failed.");
    base=report.base;
    if(!base.dofs||base.dofs>layout.dofs||base.vertices!=layout.vertices||base.elements!=layout.elements||
       base.essential_dofs>base.dofs||!report.boundary_count||report.boundary_count>4*layout.elements)
        throw Error(PENTA_NUMERIC_VERSION,"Native tetrahedral FEM returned inconsistent field or mesh dimensions.");
    field.coordinates.resize(3*base.dofs);
    field.values.resize(base.dofs);
    result.boundaryFaces.resize(4*report.boundary_count);
    base.dof_coordinates=base.dof_values=base.mesh_vertices=nullptr;
    return result;
}
