    struct VolumeFemCallback {
        std::shared_ptr<ExtraPreparedCallback> prepared;
        static int value(void* raw,double x,double y,double z,double* output,char* error,uint64_t capacity) noexcept {
            auto& self=*static_cast<VolumeFemCallback*>(raw);
            try {
                const double point[]{x,y,z};
                self.prepared->values(point,3,output,1);
                return 0;
            } catch(const std::exception& failure) {
                self.prepared->remember();
                ExtraPreparedCallback::errorText(error,capacity,failure.what());
                return 1;
            } catch(...) {
                self.prepared->remember();
                return 1;
            }
        }
    };

#include "fem_tetra_input.inc"

    std::optional<Value> femVolumeCall(const Expr& expression,const std::vector<Value>& arguments) {
        const bool certified=expression.text=="femsolve3_certified";
        const bool mixed=expression.text=="femsolve3_darcy";
        if(!certified&&!mixed&&expression.text!="femsolve3")return {};
        const auto span=expression.span;
        requireOutsideIterationObserver(span);
        const bool tetrahedral=expression.children[1]->type==Type::RealMatrix;
        const std::size_t forcingIndex=tetrahedral?2:1;
        const auto* fields=mixed?
            extraOptions(arguments,3,{"boundary","dirichlet_groups","diffusion","dirichlet","parameters",
                "neumann_flux","rtol","atol","max_work","max_bytes","max_seconds"},span):
            certified?
            extraOptions(arguments,2,{"order","boundary","dirichlet_groups","neumann_flux",
                "diffusion","diffusion_affine","diffusion_quadratic","reaction","reaction_affine","dirichlet","tolerance","equilibrated_flux",
                "physical_flux","equilibrated_state","forcing_polynomial","rt0_flux","robin",
                "dirichlet_lift","neumann_gauge","rtol","atol",
                "max_iterations","max_work","max_bytes","max_seconds","max_refinements","mark_fraction","max_elements"},span):
            tetrahedral?
            extraOptions(arguments,3,{"order","boundary","dirichlet_groups","diffusion","reaction","dirichlet","exact",
                "parameters","neumann_flux","rtol","atol","max_iterations","max_work","max_bytes","max_seconds",
                "adaptive_tolerance","max_refinements","mark_fraction","max_elements"},span):
            extraOptions(arguments,2,{"order","lower","upper","diffusion","reaction","dirichlet","exact",
                "parameters","dirichlet_faces","neumann_flux","rtol","atol","max_iterations","max_work","max_bytes","max_seconds"},span);
        penta_fem_volume_request_v1 request{};
        TetraVolumeInput unstructured;
        if(tetrahedral)unstructured=tetraVolumeInput(arguments,fields,span);
        else {
            const auto subdivisions=numericVector(arguments[0],span,true);
            if(subdivisions.size()!=1&&subdivisions.size()!=3)
                fail("R2215","Use one integer subdivision count or three counts for the 3D mesh.",span);
            for(std::size_t d=0;d<3;++d) {
                const auto number=subdivisions[subdivisions.size()==1?0:d];
                if(number<1||number>64||number!=std::floor(number))
                    fail("R2215","Each 3D subdivision count must be an integer from 1 to 64.",span);
                request.subdivisions[d]=static_cast<uint32_t>(number);
                request.upper[d]=1;
            }
            const auto bound=[&](const char* key,double* output) {
                if(const auto* argument=extraOption(fields,key)) {
                    const auto coordinates=numericVector(*argument,span,false);
                    if(coordinates.size()!=3)fail("R2215","Volume FEM box corners need three real coordinates.",span);
                    std::copy(coordinates.begin(),coordinates.end(),output);
                }
            };
            bound("lower",request.lower);
            bound("upper",request.upper);
            request.dirichlet_face_mask=63;
            if(const auto* faces=extraOption(fields,"dirichlet_faces")) {
                const auto flags=numericVector(*faces,span,false);
                if(flags.size()!=6)fail("R2215","Volume FEM dirichlet_faces needs six 0 or 1 entries.",span);
                request.dirichlet_face_mask=0;
                for(std::size_t face=0;face<6;++face) {
                    if(flags[face]!=0&&flags[face]!=1)
                        fail("R2215","Volume FEM dirichlet_faces needs six 0 or 1 entries.",span);
                    if(flags[face])request.dirichlet_face_mask|=1u<<face;
                }
            }
            if(const auto* flux=extraOption(fields,"neumann_flux")) {
                const auto values=numericVector(*flux,span,false);
                if(values.size()!=6)fail("R2215","Volume FEM neumann_flux needs six outward flux entries.",span);
                std::copy(values.begin(),values.end(),request.neumann_flux);
            }
        }

        if(!options_.maxNativeOperations)fail("R1005","The native operation allowance is zero.",span);
        const auto limit=std::min<std::size_t>(options_.maxNativeOperations,100'000'000);
        request.max_work=static_cast<uint64_t>(extraInt(fields,"max_work",static_cast<I>(limit),1,1'000'000'000,span));
        if(request.max_work>options_.maxNativeOperations)
            fail("R1005","Volume FEM max_work exceeds the execution allowance.",span);
        request.max_bytes=static_cast<uint64_t>(extraInt(fields,"max_bytes",256*1024*1024,65536,1073741824,span));
        request.max_iterations=static_cast<uint64_t>(extraInt(fields,"max_iterations",2000,1,100'000,span));
        request.order=static_cast<uint32_t>(extraInt(fields,"order",certified?2:1,1,3,span));
        request.relative_tolerance=extraReal(fields,"rtol",1e-9,span);
        request.absolute_tolerance=extraReal(fields,"atol",1e-13,span);
        request.max_seconds=extraReal(fields,"max_seconds",30,span);
        request.diffusion=extraReal(fields,"diffusion",1,span);
        request.reaction=extraReal(fields,"reaction",0,span);
        penta_fem_tetra_adaptive_request_v1 adaptive{};
        const bool adapt=certified||(tetrahedral&&extraOption(fields,"adaptive_tolerance"));
        std::vector<double> certifiedFlux,certifiedState,certifiedLift,certifiedDiffusion,certifiedForcing,certifiedReaction,certifiedRobin;
        const auto* reactionAffine=certified?extraOption(fields,"reaction_affine"):nullptr;
        const auto* physicalWitness=certified?extraOption(fields,"physical_flux"):nullptr;
        const bool rt0Flux=certified&&extraInt(fields,"rt0_flux",0,0,1,span)!=0;
        if(rt0Flux&&(!reactionAffine||!physicalWitness))
            fail("R2215","rt0_flux=1 requires reaction_affine and physical_flux.",span);
        if(const auto* input=certified?extraOption(fields,"robin"):nullptr) {
            if(!reactionAffine||!physicalWitness||rt0Flux||unstructured.request.all_dirichlet)
                fail("R2215","Use separate Robin boundary groups with reaction_affine and global physical_flux.",span);
            auto table=numericArray(*input,span);
            if(table.components!=1||table.logical||table.rows<1||table.rows>64||table.columns!=3)
                fail("R2215","Certified Robin data must give 1..64 real rows [group, positive coefficient, constant load].",span);
            certifiedRobin=std::move(table.values);
        }
        const auto* quadraticTensor=certified?extraOption(fields,"diffusion_quadratic"):nullptr;
        const bool neumannGauge=certified&&extraInt(fields,"neumann_gauge",0,0,1,span)!=0;
        if(certified) {
            if(neumannGauge&&(unstructured.request.all_dirichlet||!unstructured.essential.empty()||
                             request.reaction!=0||reactionAffine||extraOption(fields,"dirichlet")||extraOption(fields,"dirichlet_lift")))
                fail("R2215","neumann_gauge=1 requires dirichlet_groups=0, zero reaction and no Dirichlet value.",span);
            const auto* affineTensor=extraOption(fields,"diffusion_affine");
            if((affineTensor&&quadraticTensor)||((affineTensor||quadraticTensor)&&extraOption(fields,"diffusion")))
                fail("R2215","Supply one of diffusion, diffusion_affine or diffusion_quadratic.",span);
            if(const auto* tensor=quadraticTensor?quadraticTensor:affineTensor) {
                const std::size_t count=quadraticTensor?10:4;
                auto array=numericArray(*tensor,span);
                if(array.components!=1||array.logical)
                    fail("R2215","Polynomial diffusion requires real numeric coefficients.",span);
                if(array.rows==count&&array.columns==6)certifiedDiffusion=std::move(array.values);
                else if((array.rows==count&&array.columns==1)||(array.rows==1&&array.columns==count)) {
                    certifiedDiffusion.resize(6*count);
                    for(std::size_t i=0;i<count;++i)for(std::size_t j=0;j<3;++j)
                        certifiedDiffusion[6*i+j]=array.values[i];
                } else fail("R2215",quadraticTensor?
                    "Use ten quadratic scalar coefficients or a 10-by-6 symmetric tensor table.":
                    "Use four affine scalar coefficients or a 4-by-6 symmetric tensor table.",span);
            }
            if(const auto* lift=extraOption(fields,"dirichlet_lift")) {
                if(extraOption(fields,"dirichlet"))
                    fail("R2215","Supply dirichlet or dirichlet_lift for the full boundary.",span);
                if(!unstructured.request.all_dirichlet)
                    fail("R2215","Use a constant Dirichlet value with certified mixed boundary data.",span);
                auto array=numericArray(*lift,span);
                if(array.components!=1||array.logical||array.columns!=4||array.rows<1||array.rows>10)
                    fail("R2215","Use 1..10 rows [degree_x,degree_y,degree_z,g] for dirichlet_lift.",span);
                certifiedLift=std::move(array.values);
            }
            const auto* state=extraOption(fields,"equilibrated_state");
            if(reactionAffine) {
                if(state||extraOption(fields,"reaction")||!extraOption(fields,"forcing_polynomial"))
                    fail("R2215","Affine reaction requires forcing_polynomial without reaction or equilibrated_state.",span);
                certifiedReaction=numericVector(*reactionAffine,span,false);
                if(certifiedReaction.size()!=4)
                    fail("R2215","Use four real affine reaction coefficients [c0,cx,cy,cz].",span);
            }
            if(request.reaction<0||(request.reaction==0&&state)||(request.reaction>0&&!state))
                fail("R2215","Use nonnegative reaction and supply equilibrated_state exactly when reaction is positive.",span);
            if(state) {
                auto array=numericArray(*state,span);
                if(array.components!=1||array.logical||array.columns!=4||array.rows<1||array.rows>35)
                    fail("R2215","Use 1..35 rows [degree_x,degree_y,degree_z,q] for equilibrated_state.",span);
                certifiedState=std::move(array.values);
            }
            const auto* gradient=extraOption(fields,"equilibrated_flux");
            if(bool(physicalWitness)==bool(gradient))
                fail("R2215","Supply one polynomial gradient witness (equilibrated_flux) or one physical_flux.",span);
            auto array=numericArray(*(physicalWitness?physicalWitness:gradient),span);
            if(array.components!=1||array.logical||array.columns!=6||array.rows<1||array.rows>(physicalWitness?56u:20u))
                fail("R2215","Use six real columns [degree_x,degree_y,degree_z,flux_x,flux_y,flux_z] with up to 20 gradient or 56 physical-flux rows.",span);
            certifiedFlux=std::move(array.values);
            if(const auto* forcing=extraOption(fields,"forcing_polynomial")) {
                auto load=numericArray(*forcing,span);
                if(load.components!=1||load.logical||load.columns!=4||load.rows<1||load.rows>35)
                    fail("R2215","Use 1..35 rows [degree_x,degree_y,degree_z,f] for forcing_polynomial.",span);
                certifiedForcing=std::move(load.values);
            }
        }
        if(tetrahedral&&!adapt&&(extraOption(fields,"max_refinements")||extraOption(fields,"mark_fraction")||
                                 extraOption(fields,"max_elements")))
            fail("R2215","Specify adaptive_tolerance when setting tetrahedral refinement options.",span);
        fem::detail::VolumeLayout layout;
        bool validLayout=false;
        if(adapt) {
            if(certified?request.order<2:request.order!=1)
                fail("R2215",certified?"Certified tetrahedral refinement requires H1 order 2 or 3.":
                     "Adaptive tetrahedral refinement requires H1 order 1.",span);
            adaptive.tetra=unstructured.bind(request);
            const uint64_t elementCap=certified?4096:16384;
            const uint64_t matrixFactor=certified?(request.order==3?60u:24u):16u;
            if(adaptive.tetra.element_count>elementCap)
                fail("R2215","The input mesh exceeds the adaptive tetrahedral element limit.",span);
            const auto defaultElements=std::max<uint64_t>(adaptive.tetra.element_count,
                std::min<uint64_t>({elementCap,16*adaptive.tetra.element_count,
                    options_.maxMatrixCoordinates/matrixFactor,options_.maxMatrixElements/matrixFactor}));
            adaptive.max_elements=static_cast<uint64_t>(
                extraInt(fields,"max_elements",static_cast<I>(defaultElements),static_cast<I>(adaptive.tetra.element_count),
                         static_cast<I>(elementCap),span));
            adaptive.max_refinements=static_cast<uint32_t>(extraInt(fields,"max_refinements",4,0,8,span));
            adaptive.tolerance=extraReal(fields,certified?"tolerance":"adaptive_tolerance",0,span);
            adaptive.mark_fraction=extraReal(fields,"mark_fraction",.5,span);
            if(adaptive.tolerance<=0||adaptive.mark_fraction<=0||adaptive.mark_fraction>1)
                fail("R2215",certified?"Use positive tolerance and mark_fraction in (0,1].":
                     "Use positive adaptive_tolerance and mark_fraction in (0,1].",span);
            validLayout=certified?fem::detail::tetraCertifiedLayout(adaptive,layout,!certifiedLift.empty()):
                fem::detail::tetraAdaptiveLayout(adaptive,layout);
        } else if(mixed) {
            validLayout=fem::detail::tetraDarcyLayout(unstructured.bind(request),layout);
            if(!validLayout)fail("R2215","Mixed Darcy FEM requires one to 64 straight-sided tetrahedra.",span);
        } else validLayout=tetrahedral?fem::detail::tetraLayout(unstructured.bind(request),layout):
            fem::detail::volumeLayout(request,layout);
        const auto largestMatrix=std::max({3*layout.dofs,3*layout.vertices,(tetrahedral?16:8)*layout.elements});
        if(!validLayout||largestMatrix>options_.maxMatrixCoordinates||largestMatrix>options_.maxMatrixElements)
            fail("R1005","The requested 3D mesh and fields exceed Studio's output limits.",span);

        auto budget=std::make_shared<ExtraGeometryBudget>(request.max_work);
        std::array<VolumeFemCallback,3> callbacks;
        const auto* parameters=extraOption(fields,"parameters");
        const auto* fixed=parameters?recordFields(*parameters):nullptr;
        if(parameters&&!fixed)fail("R2215","Volume FEM parameters need a typed options record.",span);
        std::set<std::string> used;
        const auto prepare=[&](const Value& value,std::size_t slot) {
            const auto* function=std::get_if<FunctionValue>(&value);
            if(!function||!function->definition)
                fail("R2215","Volume FEM coefficients require declared native-compatible callbacks.",span);
            ExtraGeometryFields filtered;
            for(std::size_t p=3;fixed&&p<function->definition->parameters.size();++p) {
                const auto& name=function->definition->parameters[p].name;
                if(const auto it=fixed->find(name);it!=fixed->end()) {
                    used.insert(name);
                    filtered.emplace(*it);
                }
            }
            const auto bindings=makeRecord(std::move(filtered),span);
            auto& prepared=callbacks[slot].prepared;
            prepared=extraPrepare(value,{Type::Real,Type::Real,Type::Real},&bindings,budget,span);
            const auto& callback=*prepared->callback;
            if(callback.outputCount()!=1||callback.outputTypes().size()!=1||callback.outputTypes().front()!=Type::Real)
                fail("R2215","Volume FEM callbacks return one real value from x, y, z and fixed parameters.",span);
        };
        if(!certified) {
            prepare(arguments[forcingIndex],0);
            request.forcing=VolumeFemCallback::value;
            request.forcing_context=&callbacks[0];
        }
        if(const auto* dirichlet=extraOption(fields,"dirichlet")) {
            if(std::holds_alternative<FunctionValue>(*dirichlet)) {
                if(mixed)fail("R2215","Mixed Darcy FEM requires constant prescribed pressure.",span);
                if(certified)fail("R2215","Certified tetrahedral FEM accepts constant dirichlet or a polynomial dirichlet_lift.",span);
                prepare(*dirichlet,1);
                request.dirichlet=VolumeFemCallback::value;
                request.dirichlet_context=&callbacks[1];
            } else request.dirichlet_constant=finite(real(*dirichlet,span),span);
        }
        if(const auto* exact=extraOption(fields,"exact")) {
            prepare(*exact,2);
            request.exact=VolumeFemCallback::value;
            request.exact_context=&callbacks[2];
        }
        if(fixed&&used.size()!=fixed->size())
            fail("R2215","An unused parameter was supplied to the volume FEM callbacks.",span);

        fem::VolumeResult result;
        fem::TetraVolumeResult tetraResult;
        try {
            const fem::Module module(options_.numericModuleDirectory);
            if(tetrahedral) {
                if(adapt) {
                    adaptive.tetra=unstructured.bind(request);
                    tetraResult=module.solveTetraAdaptive(adaptive,options_.cancellation,extraCharge(budget,span),
                        certifiedFlux,certifiedState,certifiedLift,
                        quadraticTensor?std::span<const double>{}:std::span<const double>{certifiedDiffusion},neumannGauge,
                        physicalWitness!=nullptr,certifiedForcing,
                        quadraticTensor?std::span<const double>{certifiedDiffusion}:std::span<const double>{},certifiedReaction,rt0Flux,certifiedRobin);
                } else tetraResult=module.solveTetraVolume(unstructured.bind(request),
                    options_.cancellation,extraCharge(budget,span),mixed);
                result=std::move(tetraResult.field);
            } else result=module.solveVolume(request,options_.cancellation,extraCharge(budget,span));
        } catch(...) {
            for(const auto& callback:callbacks)if(callback.prepared)callback.prepared->rethrow();
            try{throw;}catch(const fem::Error& error) {
                fail(error.code==PENTA_NUMERIC_CANCELLED?"R1006":error.code==7?"R1005":"R2215",error.what(),span);
            }
        }
        const auto& report=result.report;
        ExtraGeometryFields output{
            {"format",std::string(certified?"PentarnionCertifiedTetraFEM-v1":
                mixed?"PentarnionTetraDarcy-v1":tetrahedral?"PentarnionTetraVolumeFEM-v1":"PentarnionVolumeFEM-v1")},
            {"backend",std::string(mixed?"RT0_P0_tetrahedral_direct_LU":
                tetrahedral?"MFEM_H1_tetrahedral_serial_CG":"MFEM_H1_hexahedral_serial_CG")},
            {"dof_coordinates",numericResult(result.coordinates,report.dofs,3,1,span)},
            {"dof_values",numericResult(result.values,report.dofs,1,1,span)},
            {"mesh_vertices",numericResult(result.vertices,report.vertices,3,1,span)},
            {"spatial_dimension",I(3)},{"order",mixed?I(0):I(request.order)},{"dofs",I(report.dofs)},
            {"elements",I(report.elements)},{"essential_dofs",I(report.essential_dofs)},
            {"converged",I(report.converged)},{"has_exact",I(report.has_exact)},
            {"iterations",I(report.iterations)},{"field_evaluations",I(report.field_evaluations)},
            {"native_work",I(budget->used.load())},{"estimated_bytes",I(report.estimated_bytes)},
            {"residual_norm",report.residual_norm},{"relative_residual",report.relative_residual},
            {"l2_error",report.l2_error},{"max_cell_width",report.max_cell_width},
            {"forcing_cache_key",certified?std::string(reactionAffine?"independent_polynomial_load":"polynomial_equilibrated_flux"):callbacks[0].prepared->callback->key()}
        };
        if(certified) {
            output.emplace("field_representation",std::string(neumannGauge?(request.order==3?"p3_modulo_component_constants":"p2_modulo_component_constants"):
                request.order==3?(certifiedLift.empty()?"nodal_p3_equispaced":"exact_lift_plus_p3_correction"):
                (certifiedLift.empty()?"nodal_p2":"exact_lift_plus_p2_correction")));
            output.emplace("reaction_model",std::string(reactionAffine?"positive_affine":"constant_scalar"));
            output.emplace("flux_space",std::string(rt0Flux?"rt0_hdiv":"global_polynomial"));
            if(rt0Flux)output.emplace("rt0_coefficients",numericResult(tetraResult.rt0Coefficients,
                tetraResult.rt0Coefficients.size()/4,4,1,span));
            if(reactionAffine)output.emplace("reaction_affine",numericResult(certifiedReaction,4,1,1,span));
            if(!certifiedRobin.empty())output.emplace("robin",numericResult(certifiedRobin,certifiedRobin.size()/3,3,1,span));
            if(neumannGauge)output.emplace("neumann_gauge",std::string("one_vertex_per_component"));
            output.emplace("diffusion_model",std::string(quadraticTensor?"quadratic_tensor":
                certifiedDiffusion.empty()?"constant_scalar":"affine_tensor"));
            output.emplace("flux_representation",std::string(physicalWitness?"physical_polynomial":"gradient_witness"));
            output.emplace("forcing_polynomial_verified",I(!certifiedForcing.empty()&&!reactionAffine));
            if(!certifiedDiffusion.empty())
                output.emplace(quadraticTensor?"diffusion_quadratic":"diffusion_affine",
                    numericResult(certifiedDiffusion,quadraticTensor?10:4,6,1,span));
            if(!certifiedLift.empty()) {
                output.emplace("dirichlet_lift",numericResult(certifiedLift,certifiedLift.size()/4,4,1,span));
                output.emplace("correction_dof_values",numericResult(tetraResult.correctionValues,report.dofs,1,1,span));
            }
        }
        if(mixed) {
            const auto count=tetraResult.faceFlux.size();
            const std::vector<double> indices(tetraResult.faceVertices.begin(),tetraResult.faceVertices.end());
            output.emplace("pressure",output.at("dof_values"));
            output.emplace("flux_coefficients",numericResult(tetraResult.rt0Coefficients,report.elements,4,1,span));
            output.emplace("cell_balance",numericResult(tetraResult.cellBalance,report.elements,1,1,span));
            output.emplace("face_vertices",numericResult(indices,count,3,1,span));
            output.emplace("face_flux",numericResult(tetraResult.faceFlux,count,1,1,span));
            output.emplace("discretization",std::string("Raviart_Thomas_RT0_P0"));
        }
        if(tetrahedral) {
            const std::vector<double> cells(tetraResult.tetrahedra.begin(),tetraResult.tetrahedra.end());
            const std::vector<double> faces(tetraResult.boundaryFaces.begin(),tetraResult.boundaryFaces.end());
            const auto boundaryCount=faces.size()/4;
            output.emplace("tetrahedra",numericResult(cells,report.elements,4,1,span));
            output.emplace("boundary_faces",numericResult(faces,boundaryCount,4,1,span));
            output.emplace("boundary_elements",I(boundaryCount));
            if(adapt) {
                const auto& rows=tetraResult.adaptiveHistory;
                const std::array<const char*,4> outcomes{"tolerance_reached","refinement_limit","element_limit","linear_failure"};
                output.emplace("adaptive_status",std::string(outcomes.at(tetraResult.adaptiveStatus-1)));
                output.emplace("refinement_cycles",I(rows.size()-1));
                output.emplace(certified?"has_certified_bound":"has_adaptive_indicator",I(rows.back().has_indicator));
                output.emplace(certified?"certified_energy_bound":"adaptive_indicator",rows.back().indicator);
                if(rows.back().has_indicator)
                    output.emplace(certified?"cell_energy_bounds":"cell_indicators",
                                   numericResult(tetraResult.indicators,report.elements,1,1,span));
                std::vector<double> history;
                history.reserve(8*rows.size());
                for(const auto& row:rows)for(const double entry:std::array<double,8>{
                    static_cast<double>(row.elements),static_cast<double>(row.dofs),static_cast<double>(row.marked_cells),
                    static_cast<double>(row.has_indicator),row.indicator,static_cast<double>(row.linear_converged),
                    row.reference_l2,row.relative_residual})history.push_back(entry);
                output.emplace("adaptive_history",numericResult(history,rows.size(),8,1,span));
            }
        } else {
            const std::vector<double> connectivity(result.hexahedra.begin(),result.hexahedra.end());
            output.emplace("hexahedra",numericResult(connectivity,report.elements,8,1,span));
        }
        return makeRecord(std::move(output),span);
    }
