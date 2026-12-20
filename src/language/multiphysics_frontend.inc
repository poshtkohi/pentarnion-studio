std::optional<Type> checkMultiphysicsCall(const ExprPtr& value) {
        const auto& name=value->text;
        const auto* cmd=multiphysicsCommand(name);
        if (!cmd) return {};
        auto reject=[&](std::string why) {
            add("E2297",name+": "+why,value->span);
            return Type::Invalid;
        };
        if (m_options.languageVersion!="0.2" || hasNamedArguments(value))
            return reject("use language 0.2 and positional arguments.");
        const auto n=value->children.size();
        if (n>cmd->signature.size() || n+cmd->signature.ends_with('o')<cmd->signature.size())
            return reject("incorrect argument count. See Multiphysics Modelling in Help.");
        for (std::size_t i=0;i<n;++i) {
            const auto& arg=value->children[i];
            const auto type=arg->type;
            const auto spec=cmd->signature[i];
            const auto pos=" at argument "+std::to_string(i+1)+".";
            if (spec=='a') {
                if (type!=Type::Algebra) return reject("expected an algebra definition"+pos);
            } else if (spec=='t') {
                if (type!=Type::String) return reject("expected text"+pos);
            } else if (name=="mpprobe" && i==1) {
                if (type!=Type::RealMatrix) return reject("expected a real point vector"+pos);
            } else if (spec=='v') {
                if (type!=Type::RealMatrix) return reject(name=="mpsweep"?"expected a parameter matrix"+pos:
                                                           "expected a real matrix"+pos);
            } else if (spec=='l') {
                if (type!=Type::String && type!=Type::Function) return reject("expected a rate formula"+pos);
            } else if (spec=='r' || spec=='n') {
                if (!scalarType(type) && !(spec=='n' && (type==Type::RealMatrix || type==Type::String || type==Type::Function)))
                    return reject("expected real numeric data"+pos);
            } else {
                if (type!=Type::Record) return reject("expected a record"+pos);
                if (spec=='o' || !arg->schema || arg->schema->fields.empty()) continue;
                const auto& fields=arg->schema->fields;
                const char* key=spec=='g'?"cells":spec=='s'?"model":spec=='m'?"steps":"flux";
                // In a later Command Window submission the record schema comes
                // from the actual result. Solids report stress instead of flux.
                if (std::none_of(fields.begin(),fields.end(),[&](const auto& f){
                        return f.name==key || (spec=='f' && (f.name=="stress" || f.name=="flow_kind" || f.name=="motion_kind" || f.name=="weak_kind" || f.name=="cell_kind"));
                    }))
                    return reject("wrong record kind"+pos);
            }
        }
        if (name=="mpplot" || name=="mpslice" || name=="mpsave") return Type::Void;
        if (name=="mpindices" || name=="mpforce" || name=="mptrace" || name=="mpjump" || name=="mpprobe") return Type::RealMatrix;
        if (name=="mpintegrate" || name=="mpaverage" || name=="mpflux" || name=="mpbalance") return Type::Real;
        if (name=="mporder" || name=="mpconvert" || name=="mpflowrate") return Type::Real;
        auto schema=std::make_shared<ValueSchema>();
        auto fields=[&](Type type,std::initializer_list<const char*> keys) {
            for (auto key:keys) schema->fields.push_back({key,type,{}});
        };
        fields(Type::String,{"format","name","component"});
        if (name=="mpions" || name=="mpmembrane" || name=="mpcell") {
#include "cellular_fields.inc"
        } else if (name=="mpverify") {
            fields(Type::Real,{"l2_error","max_error","reference_norm","measure"});
            fields(Type::String,{"report"});
            fields(Type::RealMatrix,{"nodal_error"});
        } else if (name=="mpstreamline" || name=="mppathline") {
            fields(Type::RealMatrix,{"points","speed","times","offsets"});
        } else if (name=="mpweaksolve" || name=="mpmotion" || name=="mpmovingtransport" || name=="mpdynamics" || name=="mpale" ||
                   name=="mpfsi" || name=="mpfsibenchmark" || name=="mpsolve" || name=="mpframe" || name=="mpconvergence" || name=="mpresult" || name=="mpsweep" || name=="mpresume" || name=="mpload") {
            fields(Type::String,{"field","unit","algebra","flux_unit","source_unit","coupling","fields","location","method","spatial_status","spatial_field","spatial_quantity"});
            fields(Type::Integer,{"converged","iterations","dimension","width","backtracks","steps","rejected_steps","events",
                "error_failures","convergence_failures","attempts","bisections","spatial_levels","spatial_converged","order","geometry_order","dofs"});
            fields(Type::String,{"motion_kind","weak_kind"});
            fields(Type::RealMatrix,{"sensitivity","link_defects","link_rates","residuals","weights"});
            fields(Type::Real,{"tangent_error"});
            fields(Type::Real,{"min_jacobian","min_quality","gcl_error","swept_volume","kinetic_energy","work","transferred_work",
                               "velocity_mismatch","force_error","work_error","drag","lift"});
            fields(Type::Integer,{"remeshes"});
            fields(Type::RealMatrix,{"mesh_velocity","quality","jacobian","quality_history","acceleration","amplitude","frequency",
                    "imaginary","energy_history","force_history","work_history","residual_history","transferred_force",
                    "bulk_inventory","surface_inventory","surface_values","surface_points","surface_cells","solid_points","solid_cells",
                    "solid_velocity","solid_acceleration","tip","tip_history","relaxations","relaxed","mesh_displacement"});
            fields(Type::String,{"mode","solver","formulation","flow_kind"});
            fields(Type::Real,{"divergence_l2","divergence_max","max_speed","inflow","outflow","inventory",
                               "uptake","source","storage","decay","coupled_residual"});
            fields(Type::Integer,{"coupled_iterations"});
            fields(Type::RealMatrix,{"velocity","speed","viscosity","vorticity","wall_shear","force","flow_rate",
                                    "divergence","pressure_points","fluid_stress","boundary_flux"});
            fields(Type::Integer,{"pressure_dofs","pressure_gauges","linear_iterations"});
            fields(Type::Real,{"strain_energy","balance","measure","residual","integral","time","joule_bulk","joule_contact","joule_power"});
            fields(Type::RealMatrix,{"points","cells","values","flux","reactions","balances","regions","history","sources","integrals",
                    "times","samples","stored","exchange","balance_history","step_iterations","step_backtracks",
                    "step_times","timesteps","errors","orders","iterations_per_step","event_times","event_indices",
                    "table","parameters","spatial_history","indicators","residual_indicators","jump_indicators","recovery_indicators",
                    "marking_scores","field_rms","field_changes","rate_valid","field_orders","element_orders","face_flux",
                    "adapt_history","hp_history","goal_indicators","stress","strain","displacement","pressure","reaction_force",
                    "load_history","reaction_moment","applied_force","principal_stress","principal_strain","principal_directions","max_shear",
                    "von_mises","hydrostatic_pressure","volumetric_strain","strain_energy_density","volume_ratio"});
            schema->fields.push_back({"mesh",Type::Record,cadMeshSchema()});
        } else if (name=="mpstudy") {
            fields(Type::String,{"field"});
            fields(Type::Record,{"model","settings"});
        } else {
            fields(Type::Integer,{"count"});
            fields(Type::Record,{"steps"});
        }
        value->schema=std::move(schema);
        return Type::Record;
    }
