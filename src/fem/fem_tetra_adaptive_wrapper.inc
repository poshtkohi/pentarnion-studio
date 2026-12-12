TetraVolumeResult Module::solveTetraAdaptive(penta_fem_tetra_adaptive_request_v1 request,
    const std::shared_ptr<std::atomic_bool>& cancellation,const std::function<void(std::size_t)>& charge,
    std::span<const double> equilibratedFlux,std::span<const double> equilibratedState,
    std::span<const double> dirichletLift,std::span<const double> affineDiffusion,bool neumannGauge,
    bool physicalFlux,std::span<const double> forcingPolynomial,
    std::span<const double> quadraticDiffusion,std::span<const double> affineReaction,bool rt0Flux,
    std::span<const double> robin) const {
    detail::VolumeLayout layout;
    const auto certified=!equilibratedFlux.empty();
    const auto validLayout=certified?detail::tetraCertifiedLayout(request,layout,!dirichletLift.empty()):
        detail::tetraAdaptiveLayout(request,layout);
    if(!validLayout||equilibratedFlux.size()%6||equilibratedState.size()%4||dirichletLift.size()%4||
       (!affineDiffusion.empty()&&affineDiffusion.size()!=24)||
       (!quadraticDiffusion.empty()&&(quadraticDiffusion.size()!=60||!affineDiffusion.empty()))||
       forcingPolynomial.size()%4||(!affineReaction.empty()&&affineReaction.size()!=4)||
       (rt0Flux&&(!physicalFlux||affineReaction.empty()))||robin.size()%3||(!robin.empty()&&!certified)||
       (!certified&&(!equilibratedState.empty()||!dirichletLift.empty()||!affineDiffusion.empty()||
                     neumannGauge||physicalFlux||!forcingPolynomial.empty()||!quadraticDiffusion.empty()||!affineReaction.empty())))
        throw Error(PENTA_NUMERIC_ARGUMENT,"Invalid adaptive tetrahedral FEM dimensions or limits.");
    if(layout.bytes>request.tetra.base.max_bytes||request.tetra.base.max_bytes>1073741824)
        throw Error(PENTA_FEM_TETRA_RESOURCE,"Adaptive tetrahedral FEM storage exceeds the memory allowance.");

    (void)api();
    const auto loadSymbol=[&](const char* name) {
        std::lock_guard lock(moduleMutex);
        const auto handle=modules.at(path_).handle;
#ifdef _WIN32
        return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(handle),name));
#else
        return dlsym(handle,name);
#endif
    };
    const penta_fem_tetra_adaptive_api_v1* adaptiveApi=nullptr;
    const penta_fem_tetra_certified_api_v1* certifiedApi=nullptr;
    if(certified) {
        const auto query=reinterpret_cast<penta_fem_tetra_certified_query_function_v1>(loadSymbol("penta_fem_tetra_certified_query_v1"));
        auto abi=PENTA_FEM_TETRA_CERTIFIED_ABI_V1;
        if(!robin.empty())abi=PENTA_FEM_TETRA_CERTIFIED_ABI_V1_ROBIN;
        else if(!affineReaction.empty()||request.tetra.base.order==3)abi=PENTA_FEM_TETRA_CERTIFIED_ABI_V1_AFFINE_REACTION;
        else if(!quadraticDiffusion.empty())abi=PENTA_FEM_TETRA_CERTIFIED_ABI_V1_QUADRATIC_DIFFUSION;
        else if(physicalFlux||!forcingPolynomial.empty())abi=PENTA_FEM_TETRA_CERTIFIED_ABI_V1_PHYSICAL_FLUX;
        else if(neumannGauge)abi=PENTA_FEM_TETRA_CERTIFIED_ABI_V1_NEUMANN_GAUGE;
        else if(!affineDiffusion.empty())abi=PENTA_FEM_TETRA_CERTIFIED_ABI_V1_AFFINE_DIFFUSION;
        else if(!request.tetra.all_dirichlet)abi=PENTA_FEM_TETRA_CERTIFIED_ABI_V1_MIXED;
        else if(!dirichletLift.empty())abi=PENTA_FEM_TETRA_CERTIFIED_ABI_V1_LIFT;
        certifiedApi=query?query(abi):nullptr;
        if(!certifiedApi||certifiedApi->struct_size<sizeof(*certifiedApi)||
           certifiedApi->abi_version!=abi||!certifiedApi->solve)
            throw Error(PENTA_NUMERIC_VERSION,"The loaded FEM module lacks the requested certified tetrahedral problem capability.");
    } else {
        const auto query=reinterpret_cast<penta_fem_tetra_adaptive_query_function_v1>(loadSymbol("penta_fem_tetra_adaptive_query_v1"));
        adaptiveApi=query?query(PENTA_FEM_TETRA_ADAPTIVE_ABI_V1):nullptr;
        if(!adaptiveApi||adaptiveApi->struct_size<sizeof(*adaptiveApi)||
           adaptiveApi->abi_version!=PENTA_FEM_TETRA_ADAPTIVE_ABI_V1||!adaptiveApi->solve)
            throw Error(PENTA_NUMERIC_VERSION,"The loaded FEM module lacks the compatible adaptive volume capability.");
    }

    TetraVolumeResult result;
    auto& field=result.field;
    field.coordinates.resize(3*layout.dofs);
    field.values.resize(layout.dofs);
    if(!dirichletLift.empty())result.correctionValues.resize(layout.dofs);
    field.vertices.resize(3*layout.vertices);
    result.tetrahedra.resize(4*layout.elements);
    result.boundaryFaces.resize(16*layout.elements);
    result.indicators.resize(layout.elements);
    if(rt0Flux)result.rt0Coefficients.resize(4*layout.elements);
    result.adaptiveHistory.resize(request.max_refinements+1);
    auto& base=field.report;
    base.struct_size=sizeof(base);
    base.dof_capacity=layout.dofs;
    base.vertex_capacity=layout.vertices;
    base.element_capacity=layout.elements;
    base.dof_coordinates=field.coordinates.data();
    base.dof_values=field.values.data();
    base.mesh_vertices=field.vertices.data();
    request.struct_size=sizeof(request);
    request.tetra.struct_size=sizeof(request.tetra);
    request.tetra.base.struct_size=sizeof(request.tetra.base);
    penta_fem_tetra_adaptive_result_v1 report{};
    report.struct_size=sizeof(report);
    report.tetra={sizeof(report.tetra),0,base,0,4*layout.elements,result.tetrahedra.data(),result.boundaryFaces.data()};
    report.indicator_capacity=layout.elements;
    report.history_capacity=result.adaptiveHistory.size();
    report.indicators=result.indicators.data();
    report.history=result.adaptiveHistory.data();

    Host context{&cancellation,&charge,{},runtime::ParallelSettings{},runtime::ParallelStatistics{},1};
    penta_fem_host_v1 host{sizeof(host),PENTA_FEM_ABI_V1,&context,Host::cancelled,Host::account};
    char error[1024]{};
    int status=0;
    runtime::ThreadBudget::instance().withReservation([&]{
        if(certifiedApi) {
            const penta_fem_tetra_certified_request_v1 input{
                sizeof(input),request,equilibratedFlux.size()/6,equilibratedFlux.data(),
                equilibratedState.size()/4,equilibratedState.data(),
                dirichletLift.size()/4,dirichletLift.data(),result.correctionValues.size(),
                result.correctionValues.data(),affineDiffusion.empty()?nullptr:affineDiffusion.data(),
                static_cast<uint32_t>(neumannGauge),forcingPolynomial.size()/4,forcingPolynomial.data(),
                static_cast<uint32_t>(physicalFlux),quadraticDiffusion.empty()?nullptr:quadraticDiffusion.data(),
                affineReaction.empty()?nullptr:affineReaction.data(),
                static_cast<uint32_t>(rt0Flux),result.rt0Coefficients.size(),result.rt0Coefficients.data(),
                robin.size()/3,robin.data()};
            status=certifiedApi->solve(&host,&input,&report,error,sizeof(error));
        } else status=adaptiveApi->solve(&host,&request,&report,error,sizeof(error));
    });
    if(context.failure)std::rethrow_exception(context.failure);
    if(status)throw Error(status,error[0]?error:"Native adaptive tetrahedral FEM failed.");

    base=report.tetra.base;
    if(!base.dofs||base.dofs>layout.dofs||!base.vertices||base.vertices>layout.vertices||!base.elements||
       base.elements>layout.elements||base.essential_dofs>base.dofs||!report.tetra.boundary_count||
       report.tetra.boundary_count>4*base.elements||!report.history_count||
       report.history_count>result.adaptiveHistory.size()||
       report.status<PENTA_FEM_ADAPTIVE_TOLERANCE_REACHED||report.status>PENTA_FEM_ADAPTIVE_LINEAR_FAILURE)
        throw Error(PENTA_NUMERIC_VERSION,"The adaptive FEM module returned inconsistent results or mesh dimensions.");
    if(rt0Flux)result.rt0Coefficients.resize(report.history[report.history_count-1].has_indicator?4*base.elements:0);
    field.coordinates.resize(3*base.dofs);
    field.values.resize(base.dofs);
    if(!dirichletLift.empty())result.correctionValues.resize(base.dofs);
    field.vertices.resize(3*base.vertices);
    result.tetrahedra.resize(4*base.elements);
    result.boundaryFaces.resize(4*report.tetra.boundary_count);
    result.adaptiveHistory.resize(report.history_count);
    result.indicators.resize(result.adaptiveHistory.back().has_indicator?base.elements:0);
    result.adaptiveStatus=report.status;
    base.dof_coordinates=base.dof_values=base.mesh_vertices=nullptr;
    return result;
}
