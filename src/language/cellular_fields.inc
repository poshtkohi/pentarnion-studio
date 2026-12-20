            // The mode may be a variable. Expose each family's possible
            // outputs while retaining actual per-mode schemas in the workspace.
            fields(Type::String,{"mode","cell_kind","field","unit","location"});
            fields(Type::Integer,{"dimension","width","converged"});
            fields(Type::Real,{"time"});
            fields(Type::RealMatrix,{"points","regions","cells","times","samples","values","displacement"});
            auto leaf=std::make_shared<ValueSchema>(*schema);
            auto solutions=std::make_shared<ValueSchema>();
            auto metrics=std::make_shared<ValueSchema>();
            auto traces=std::make_shared<ValueSchema>();
            auto add=[&](std::initializer_list<const char*> names,std::initializer_list<const char*> measures,
                         std::initializer_list<const char*> curves) {
                for(auto key:names) solutions->fields.push_back({key,Type::Record,leaf});
                for(auto key:measures) metrics->fields.push_back({key,Type::Real,{}});
                for(auto key:curves) traces->fields.push_back({key,Type::RealMatrix,{}});
            };
            if(name=="mpions") {
                add({"positive","negative","potential","charge","velocity","current_density","oxidized","reduced"},
                    {"equilibrium","voltage","flux","current","mobility","balance","jump","ambipolar","limiting_current",
                     "debye","iterations","residual","wall_charge","right_charge","mean_velocity","peak_velocity"},
                    {"distance","positive_history","negative_history","wall_history"});
                for(const auto& f:solutions->fields) traces->fields.push_back({f.name+"_profile",Type::RealMatrix,{}});
            } else if(name=="mpmembrane") {
                add({"voltage","ionic_current","clamp_current","m","h","n","open_probability"},
                    {"probe_node","final_voltage","peak_voltage","minimum_voltage","peak_current","peak_clamp",
                     "spikes","balance_error","probability_error","final_open"},
                    {"time_ms","voltage","ionic_current","clamp_current","capacitive_current","leak_current","m","h","n",
                     "sodium_current","potassium_current","channel_current","closed_probability","open_probability","inactive_probability"});
            } else {
                add({"concentration","voltage","gate","displacement","positive","negative","potential","charge"},
                    {"initial_mass","final_mass","mass_error","initial_range","final_range","cytoplasm_mean","nucleus_mean",
                     "envelope_area","gate_min","gate_max","gate_mean","voltage_mean","bath_mean","charge_error",
                     "membrane_area","volume_ratio","radius_ratio","final_pressure","peak_strain","minimum_concentration",
                     "maximum_concentration","debye","equilibrium_error","potential_min","potential_max","substeps",
                     "corrected_edges","poisson_error"},
                    {"mass","cytoplasm","nucleus","bath","membrane_voltage","mean_gate","relative_volume","water_speed",
                     "positive_mass","negative_mass","free_energy","equilibrium_error"});
            }
            schema->fields.push_back({"solutions",Type::Record,solutions});
            schema->fields.push_back({"metrics",Type::Record,metrics});
            schema->fields.push_back({"traces",Type::Record,traces});
            schema->fields.push_back({"mesh",Type::Record,cadMeshSchema()});
