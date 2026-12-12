VolumeResult Module::solveVolume(penta_fem_volume_request_v1 request,
    const std::shared_ptr<std::atomic_bool>& cancellation,const std::function<void(std::size_t)>& charge) const {
    detail::VolumeLayout layout;
    if(!detail::volumeLayout(request,layout))
        throw Error(PENTA_NUMERIC_ARGUMENT,"Volume FEM requires bounded hexahedra and H1 order 1..3.");
    if(layout.bytes>request.max_bytes||request.max_bytes>1073741824)
        throw Error(7,"Volume FEM estimated assembly and output exceed the memory allowance.");

    (void)api();
    const penta_fem_volume_api_v1* capability=nullptr;
    {
        std::lock_guard lock(moduleMutex);
        const auto handle=modules.at(path_).handle;
#ifdef _WIN32
        const auto query=reinterpret_cast<penta_fem_volume_query_function_v1>(
            reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(handle),"penta_fem_volume_query_v1")));
#else
        const auto query=reinterpret_cast<penta_fem_volume_query_function_v1>(dlsym(handle,"penta_fem_volume_query_v1"));
#endif
        capability=query?query(PENTA_FEM_VOLUME_ABI_V1):nullptr;
    }
    if(!capability||capability->struct_size<sizeof(*capability)||capability->abi_version!=PENTA_FEM_VOLUME_ABI_V1||
       !capability->solve)
        throw Error(PENTA_NUMERIC_VERSION,"The loaded FEM module lacks the compatible 3D volume capability.");

    VolumeResult result;
    result.coordinates.resize(3*layout.dofs);
    result.values.resize(layout.dofs);
    result.vertices.resize(3*layout.vertices);
    result.hexahedra.resize(8*layout.elements);
    auto& out=result.report;
    request.struct_size=sizeof(request);
    out.struct_size=sizeof(out);
    out.dof_capacity=layout.dofs;
    out.vertex_capacity=layout.vertices;
    out.element_capacity=layout.elements;
    out.dof_coordinates=result.coordinates.data();
    out.dof_values=result.values.data();
    out.mesh_vertices=result.vertices.data();
    out.hexahedra=result.hexahedra.data();

    Host context{&cancellation,&charge,{},runtime::ParallelSettings{},runtime::ParallelStatistics{},1};
    penta_fem_host_v1 host{sizeof(host),PENTA_FEM_ABI_V1,&context,Host::cancelled,Host::account};
    char error[1024]{};
    int status=0;
    runtime::ThreadBudget::instance().withReservation([&]{
        status=capability->solve(&host,&request,&out,error,sizeof(error));
    });
    if(context.failure)std::rethrow_exception(context.failure);
    if(status)throw Error(status,error[0]?error:"Native volume FEM failed.");
    if(out.dofs!=layout.dofs||out.vertices!=layout.vertices||out.elements!=layout.elements||
       out.essential_dofs>out.dofs)
        throw Error(PENTA_NUMERIC_VERSION,"Native volume FEM returned inconsistent field or mesh dimensions.");
    out.dof_coordinates=out.dof_values=out.mesh_vertices=nullptr;
    out.hexahedra=nullptr;
    return result;
}
