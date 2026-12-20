    // Keep the script boundary value-based. Replaying the declarations also
    // works for models copied between worksheets, without process-local IDs.
    std::vector<const MpFields*> mpComponentSteps(const MpFields* model,const std::string& component) {
        auto* steps=recordFields(mpGet(model,"steps"));
        if (!steps || steps->size()>128) throw std::invalid_argument("Invalid model declarations.");
        std::vector<const MpFields*> result;
        bool active=false;
        for (std::size_t i=1;i<=steps->size();++i) {
            auto* s=recordFields(mpGet(steps,"step"+std::to_string(i)));
            if (mpText(mpGet(s,"command"))=="mpcomponent") active=mpText(mpGet(s,"arg1"))==component;
            if (active) result.push_back(s);
        }
        return result;
    }
    std::string mpSolidName(const MpFields* model,const std::string& component,const std::string& fields) {
        std::string found;
        const auto names=mpFieldList(fields);
        for (auto* step:mpComponentSteps(model,component)) {
            if (mpText(mpGet(step,"command"))!="mpphysics" || mpText(mpGet(step,"arg1"))!="solid_mechanics") continue;
            auto name=mpText(mpGet(step,"arg2"));
            if (std::find(names.begin(),names.end(),name)==names.end()) continue;
            if (!found.empty()) throw std::invalid_argument("Select one solid displacement field per study.");
            found=name;
        }
        return found;
    }

    mp::SolidStudy mpSolidSettings(const MpFields* o,SourceSpan span) {
        mpKeys(o,{"component","solver","load_steps","order","max_iterations","tolerance","quadrature",
                  "max_elements","max_bytes","max_dofs","max_linear_iterations","type","coupling"});
        if (mpOption(o,"type","stationary")!="stationary")
            throw std::invalid_argument("Use a stationary solid study. Load increments are not physical time.");
        mp::SolidStudy s;
        s.order=int(mpInteger(o,"order",2,2,span));
        s.solver=mpOption(o,"solver","auto");
        s.loadSteps=mpInteger(o,"load_steps",1,1000,span);
        s.maxNewton=mpInteger(o,"max_iterations",30,1000,span);
        s.tolerance=extraReal(o,"tolerance",1e-8,span);
        if (extraOption(o,"quadrature")) s.quadrature=int(mpInteger(o,"quadrature",5,12,span));
        s.limits.maxCells=mpInteger(o,"max_elements",100000,100000,span);
        s.limits.maxDofs=mpInteger(o,"max_dofs",100000,100000,span);
        s.limits.maxBytes=mpInteger(o,"max_bytes",536870912,536870912,span);
        s.limits.maxIterations=mpInteger(o,"max_linear_iterations",5000,100000,span);
        return s;
    }
    mp::Point mpVector(const Value& v,int dim,SourceSpan span) {
        auto data=mpNumbers(v,span,3);
        if (data.size()!=std::size_t(dim)) throw std::invalid_argument("Supply one vector component per spatial dimension.");
        mp::Point p{};
        std::copy(data.begin(),data.end(),p.begin());
        return p;
    }
    mp::SolidBoundary mpSolidBoundary(const MpFields* s,int d,SourceSpan span) {
        const auto* o=recordFields(mpGet(s,"options"));
        mp::SolidBoundary bc{mpText(mpGet(s,"arg2")),mpText(mpGet(s,"arg3"))};
        if (bc.type=="fixed") { mpKeys(o,{}); return bc; }
        if (bc.type=="roller") mpKeys(o,{"axis"});
        else if (bc.type=="displacement") mpKeys(o,{"value","unit","axis"});
        else if (bc.type=="traction" || bc.type=="pressure") mpKeys(o,{"value","unit"});
        else throw std::invalid_argument("Use fixed, roller, displacement, traction or pressure on a solid.");
        if (auto* axis=extraOption(o,"axis")) {
            auto key=mpText(*axis);
            if (key.size()!=1 || key[0]<'x' || key[0]>='x'+d) throw std::invalid_argument("Invalid displacement axis.");
            bc.axis=key[0]-'x';
        }
        if (bc.type=="roller") return bc;
        const auto& data=mpGet(o,"value");
        const auto scale=mp::scaleToSI(mpText(mpGet(o,"unit")),bc.type=="displacement"?"m":"Pa");
        if (bc.type=="pressure") bc.value[0]=real(data,span);
        else if (bc.axis>=0) bc.value[bc.axis]=real(data,span);
        else bc.value=mpVector(data,d,span);
        for (double& x:bc.value) x*=scale;
        if (bc.type=="displacement") bc.type="prescribed";
        return bc;
    }

    // Reconcile legacy input-order P1 output and the domain-local P1/P2 layout.
    // Equal row counts alone cannot establish that two fields share a mesh.
    mp::Space mpVolumeSpace(const MpFields* r,const mp::Component& c,SourceSpan span) {
        const auto check=[&]{tick(span);};
        if (mpOption(r,"location","region")!="region" || mpText(mpGet(r,"component"))!=c.name)
            throw std::invalid_argument("Use a volume solution on this component.");
        auto d=mp::domainSupport(c,mp::Entity::Region,"",check);
        if (extraOption(r,"original_order")) {
            if (d.local.size()!=d.points.size()) throw std::invalid_argument("Unsupported split or unused vertices.");
            const auto original=d.vertices;
            for (std::size_t i=0;i<original.size();++i) {
                d.vertices[i]=d.local[i]=i;
            }
            const double scale=mp::scaleToSI(c.lengthUnit,"m");
            for (std::size_t i=0;i<d.points.size();++i) for(int j=0;j<3;++j) d.points[i][j]=c.mesh.vertices.at(i)[j]*scale;
            for (auto& e:d.elements) for(int j=0;j<d.corners;++j) e.cell.nodes[j]=original.at(e.cell.nodes[j]);
        }
        std::vector<int> orders;
        if (const auto* local=extraOption(r,"element_orders")) {
            const auto degrees=cadTable(*local,span);
            if (degrees.cols!=1 || degrees.rows!=d.elements.size())
                throw std::invalid_argument("Expansion and section views require a full volume field.");
            for (auto degree:degrees.values) {
                if (degree!=1 && degree!=2) throw std::invalid_argument("Unsupported field order.");
                orders.push_back(int(degree));
            }
        } else orders.push_back(int(mpInteger(r,"order",1,2,span)));
        auto fe=mp::buildSpace(c,d,orders,check);
        const auto xyz=cadTable(mpGet(r,"points"),span),cells=cadTable(mpGet(r,"cells"),span);
        if (fe.domain.elements.size()!=d.elements.size() || xyz.rows!=fe.points.size() || xyz.cols!=std::size_t(d.dimension) ||
            cells.rows!=fe.elements.size() || cells.cols!=std::size_t(d.corners))
            throw std::invalid_argument("Expected a solution on the entire matching volume.");
        for (std::size_t i=0;i<xyz.rows;++i) for(std::size_t j=0;j<xyz.cols;++j)
            if (xyz.values[i*xyz.cols+j]!=fe.points[i][j]) throw std::invalid_argument("Mismatched solution mesh coordinates.");
        for (std::size_t i=0;i<cells.rows;++i) for(std::size_t j=0;j<cells.cols;++j)
            if (cells.values[i*cells.cols+j]!=double(fe.domain.elements[i].cell.nodes[j]+1))
                throw std::invalid_argument("Mismatched solution mesh connectivity.");
        return fe;
    }
    mp::ExpansionField mpExpansion(const mp::Component& c,const mp::SolidStudy& s,const MpFields* step,
                                    const Value& upstream,SourceSpan span) {
        const bool heat=mpText(mpGet(step,"arg1"))=="thermal_expansion";
        const auto source=mpText(mpGet(step,"arg2"));
        const auto* o=recordFields(mpGet(step,"options"));
        const auto* prior=extraOption(o,"solution");
        const auto v=mpResult(prior?*prior:upstream,source,span);
        const auto* r=mpRecord(v,"MPSolution-1");
        mp::ExpansionField e;
        e.space=mpVolumeSpace(r,c,span);
        const auto snapshot=mpRestore(mpRecord(mpGet(r,"support_model"),"MPModel-1"),c.name,span);
        const auto sourcePart=std::find_if(snapshot.components.begin(),snapshot.components.end(),[&](const auto& x){return x.name==c.name;});
        if (sourcePart==snapshot.components.end() || c.mesh.midpoints!=sourcePart->mesh.midpoints || c.lengthUnit!=sourcePart->lengthUnit)
            throw std::invalid_argument("Expansion requires matching reference geometry.");
        auto a=cadTable(mpGet(r,"values"),span);
        if (a.cols!=1 || a.rows!=e.space.points.size()) throw std::invalid_argument("Expected a scalar temperature or concentration.");
        const double scale=mp::scaleToSI(mpText(mpGet(r,"unit")),heat?"K":"mol/m^3");
        for(auto& x:a.values) x*=scale;
        e.values=std::move(a.values);
        e.reference=real(mpGet(o,heat?"reference_temperature":"reference_concentration"),span);
        auto coefficients=mpNumbers(mpGet(o,heat?"alpha":"beta"),span,128);
        if (coefficients.size()!=1 && coefficients.size()!=s.regions.size())
            throw std::invalid_argument("Use one expansion coefficient or one per material, in declaration order.");
        e.coefficient.resize(c.mesh.cells.size());
        for(std::size_t j=0;j<s.regions.size();++j) {
            auto part=mp::domainSupport(c,mp::Entity::Region,s.regions[j].selection,[&]{tick(span);});
            for (auto& cell:part.elements) e.coefficient.at(cell.parent)=coefficients.size()==1?coefficients.front():coefficients[j];
        }
        return e;
    }

    std::vector<const MpFields*> mpSolidInput(mp::SolidStudy& study,const mp::Component& c,const MpFields* root,
                                   const std::string& component,const std::string& name,SourceSpan span) {
        const int d=c.mesh.dimension;
        auto steps=mpComponentSteps(root,component);
        std::string law="linear_elastic",energy;
        std::vector<const MpFields*> couplings;
        std::set<std::string> materials;
        for (auto* step:steps) {
            auto cmd=mpText(mpGet(step,"command")),key=mpText(mpGet(step,"arg1"));
            auto* opts=recordFields(mpGet(step,"options"));
            if (cmd=="mpphysics" && key=="solid_mechanics" && mpText(mpGet(step,"arg2"))==name) {
                study.mode=mpOption(opts,"mode",d==2?"plane_strain":"3d");
                auto formulation=mpOption(opts,"formulation","displacement");
                if (formulation!="mixed" && formulation!="displacement") throw std::invalid_argument("Choose displacement or mixed.");
                study.mixed=formulation=="mixed";
                law=mpOption(opts,"material_model",law);
                if (auto* b=extraOption(opts,"body_force")) study.bodyForce=mpVector(*b,d,span);
                if (auto* g=extraOption(opts,"gravity")) study.gravity=mpVector(*g,d,span);
            } else if (cmd=="mpboundary" && key==name) {
                study.boundaries.push_back(mpSolidBoundary(step,d,span));
            } else if (cmd=="mpenergy" && key==name) {
                if (!energy.empty()) throw std::invalid_argument("Duplicate energy.");
                energy=mpFormula(mpGet(step,"arg2"));
            } else if (cmd=="mpcoupling" && mpText(mpGet(step,"arg3"))==name) {
                if (key=="fluid_load") mpApplyFluidLoad(study,c,step,span);
                else couplings.push_back(step);
            }
        }
        for (auto* step:steps) if (mpText(mpGet(step,"command"))=="mpmaterial") {
            const auto* opts=recordFields(mpGet(step,"options"));
            if (!materials.insert(mpText(mpGet(step,"arg1"))).second) throw std::invalid_argument("Duplicate material.");
            auto& region=study.regions.emplace_back();
            region.selection=mpText(mpGet(step,"arg2"));
            region.freeStrain=extraReal(opts,"free_strain",0,span);
            region.density=extraReal(opts,"density",0,span);
            auto& mat=region.material;
            mat.model=mpOption(opts,"material_model",energy.empty()?law:"custom");
            if (mat.model=="custom") mat.energy=energy;
            mat.young=extraReal(opts,"young_modulus",0,span);
            mat.poisson=extraReal(opts,"poisson_ratio",0,span);
            mat.shear=extraReal(opts,"shear_modulus",0,span);
            mat.bulk=extraReal(opts,"bulk_modulus",0,span);
            if (auto* a=extraOption(opts,"constants")) mat.constants=mpNumbers(*a,span);
        }
        return couplings;
    }
    Value mpSolidSolve(const MpFields* st,const std::string& name,SourceSpan span) {
        const auto* o=recordFields(mpGet(st,"settings"));
        auto study=mpSolidSettings(o,span);
        auto component=mpText(mpGet(st,"component"));
        auto fieldNames=mpText(mpGet(st,"field"));
        const auto& modelValue=mpGet(st,"model");
        const auto* root=mpRecord(modelValue,"MPModel-1");
        const auto model=mpRestore(root,component,span);
        auto it=std::find_if(model.components.begin(),model.components.end(),[&](const auto& c){return c.name==component;});
        if (it==model.components.end()) throw std::invalid_argument("Unknown component.");
        const auto& c=*it;
        if (std::any_of(c.fields.begin(),c.fields.end(),[&](const auto& f){return f.name==name;}))
            throw std::invalid_argument("The solid displacement field must have a unique name.");
        const auto d=c.mesh.dimension;
        auto couplings=mpSolidInput(study,c,root,component,name,span);
        // The driver equations do not depend on u. Block forward substitution
        // preserves the electrical/thermal Newton block and its cross terms.
        std::string drivers;
        for (const auto& key:mpFieldList(fieldNames)) if (key!=name) {
            if (!drivers.empty()) drivers+=",";
            drivers+=key;
        }
        MpFields bundle;
        Value upstream=I(0);
        if (!drivers.empty()) {
            if (couplings.empty()) throw std::invalid_argument("Connect the driving field with mpcoupling.");
            auto settings=*o;
            for (auto key:{"load_steps","solver","max_linear_iterations"}) settings.erase(key);
            settings.try_emplace("order",I(study.order));
            MpFields other=*st;
            other["settings"]=makeRecord(std::move(settings),span);
            other["field"]=drivers;
            upstream=mpSolution(&other,span);
            const auto* fields=recordFields(mpGet(recordFields(upstream),"solutions"));
            if (!fields) throw std::invalid_argument("Missing driver solution.");
            bundle=*fields;
        } else if (extraOption(o,"coupling")) throw std::invalid_argument("Use coupling only with a driver study.");
        std::vector<mp::ExpansionField> inputs;
        std::set<std::pair<std::string,std::string>> connected;
        for (auto* step:couplings) {
            if (!connected.emplace(mpText(mpGet(step,"arg1")),mpText(mpGet(step,"arg2"))).second)
                throw std::invalid_argument("Duplicate expansion coupling.");
            if (extraOption(recordFields(mpGet(step,"options")),"solution")) {
                if (bundle.contains(mpText(mpGet(step,"arg2"))))
                    throw std::invalid_argument("Supply either a driver solution or the driver field in mpstudy.");
            } else if (drivers.empty()) throw std::invalid_argument("Include the driving field in mpstudy or pass solution to mpcoupling.");
            inputs.push_back(mpExpansion(c,study,step,upstream,span));
        }
        if (!inputs.empty()) study.freeStrain=[&](std::size_t row,const mp::Bary& b,const mp::Point&) {
            double extension=0;
            for (const auto& e:inputs) extension+=e.extension(row,b);
            return extension;
        };
        auto check=[&]{tick(span);};
        const auto result=mp::solveSolid(c,study,check);
        auto derived=mp::deriveFields(result.stress,result.strain,check);
        const auto& space=result.space;
        const auto n=space.points.size(),ne=space.elements.size();
        MpFields r{{"format",std::string("MPSolution-1")},{"name",model.name},{"component",component},
            {"field",name},{"fields",fieldNames},{"unit",std::string("m")},{"algebra",std::string{}},{"width",I(d)},
            {"dimension",I(d)},{"location",std::string("region")},{"mode",study.mode},{"method",std::string("stationary")},
            {"coupling",std::string(inputs.empty() && study.nodalLoads.empty()?"none":"one_way")},{"solver",study.solver},{"formulation",std::string(study.mixed?"mixed":"displacement")},
            {"order",I(study.order)},{"geometry_order",I(c.mesh.midpoints.empty()?1:2)},{"converged",I(1)},
            {"pressure_gauges",I(result.pressureGauges)},{"pressure_dofs",I(result.pressure.size())},
            {"measure",space.measure},{"strain_energy",result.energy},{"residual",result.residual},
            {"dofs",I(n*d+result.pressure.size())},{"iterations",I(result.iterations)},
            {"linear_iterations",I(result.linearIterations)},{"steps",I(study.loadSteps)}};
        auto table=[&](const char* key,const std::vector<double>& data,std::size_t cols=1) {
            if (!data.empty()) r.emplace(key,numericResult(data,data.size()/cols,cols,1,span));
        };
        auto vectorTable=[&](const char* key,const std::vector<mp::Point>& vectors) {
            std::vector<double> data;
            data.reserve(vectors.size()*d);
            for (const auto& p:vectors) data.insert(data.end(),p.begin(),p.begin()+d);
            table(key,data,d);
        };
        vectorTable("points",space.points);
        vectorTable("values",result.displacement);
        vectorTable("reactions",result.reactions);
        std::vector<double> magnitude,cells,tags;
        for (const auto& p:result.displacement) magnitude.push_back(std::hypot(p[0],p[1],p[2]));
        cells.reserve(ne*(d+1));
        for (const auto& e:space.domain.elements) {
            tags.push_back(double(e.cell.tag));
            for (int j=0;j<=d;++j) cells.push_back(double(e.cell.nodes[j]+1));
        }
        table("cells",cells,d+1); table("regions",tags); table("displacement",magnitude);
        table("stress",derived.stress,6); table("strain",derived.strain,6);
        table("principal_stress",derived.principalStress,3); table("principal_strain",derived.principalStrain,3);
        table("principal_directions",derived.directions,9);
        table("von_mises",derived.mises); table("max_shear",derived.shear);
        table("hydrostatic_pressure",derived.hydrostatic); table("volumetric_strain",derived.dilatation);
        table("volume_ratio",result.volumeRatio); table("strain_energy_density",result.energyDensity);
        table("pressure",result.pressure); table("history",result.history); table("load_history",result.loadHistory);
        vectorTable("reaction_force",{result.reaction}); vectorTable("applied_force",{result.applied});
        table("reaction_moment",std::vector<double>(result.moment.begin(),result.moment.end()),3);
        bundle.emplace(name,makeRecord(r,span));
        r.emplace("solutions",makeRecord(std::move(bundle),span));
        r.emplace("support_model",modelValue);
        r.emplace("study_settings",mpGet(st,"settings"));
        r.emplace("mesh",mpGet(mpComponentSteps(root,component).front(),"arg2"));
        return makeRecord(std::move(r),span);
    }

    std::vector<mp::Point> mpPointRows(const cad::Table& t,std::size_t d,std::size_t n) {
        if (d>3 || t.cols!=d || t.rows!=n) throw std::invalid_argument("Unexpected vector field shape.");
        std::vector<mp::Point> data(n);
        for (std::size_t i=0;i<n;++i) std::copy_n(t.values.begin()+i*d,d,data[i].begin());
        return data;
    }
    Value mpFieldView(const std::string& command,const MpFields* r,const MpFields* opts,const Value& arg,SourceSpan span) {
        const bool solid=r->contains("stress");
        const auto comp=mpText(mpGet(r,"component"));
        const auto model=mpRestore(mpRecord(mpGet(r,"support_model"),"MPModel-1"),comp,span);
        auto it=std::find_if(model.components.begin(),model.components.end(),[&](const auto& c){return c.name==comp;});
        if (it==model.components.end()) throw std::invalid_argument("Missing volume component.");
        auto space=mpVolumeSpace(r,*it,span);
        const auto check=[&]{tick(span);};
        const auto d=std::size_t(space.domain.dimension),n=space.points.size(),ne=space.elements.size();
        if (command=="mpforce") {
            if (!solid) throw std::invalid_argument("mpforce requires a solid result.");
            const auto side=mp::domainSupport(*it,mp::Entity::Boundary,mpText(arg),check);
            auto f=mp::supportForce(space,side,mpPointRows(cadTable(mpGet(r,"reactions"),span),d,n));
            return numericResult(std::vector<double>(f.begin(),f.begin()+d),1,d,1,span);
        }
        auto data=cadTable(mpGet(r,"values"),span);
        if (command=="mpprobe") {
            const auto p=cadTable(arg,span);
            if (p.cols!=d || data.cols!=d || data.rows!=n || p.rows>50000000/std::max(n,ne))
                throw std::invalid_argument("Supply a bounded matrix with one position per row.");
            std::vector<double> out;
            for (std::size_t i=0;i<p.rows;++i) {
                mp::Point x{};
                std::copy_n(p.values.begin()+i*d,d,x.begin());
                auto u=mp::probeSeries(space,data.values,d,x,check);
                out.insert(out.end(),u.begin(),u.end());
            }
            return numericResult(out,p.rows,d,1,span);
        }
        mpKeys(opts,{"quantity","field","coordinate","deformation_scale","show_original","vectors","max_arrows",
                     "plane","position","clip","show_mesh"});
        mp::ViewOptions view;
        view.scale=extraReal(opts,"deformation_scale",0,span);
        view.original=mpFlag(opts,"show_original",false,span);
        view.maxArrows=mpInteger(opts,"max_arrows",80,1000,span);
        view.maxPoints=1000000;
        const auto clip=mpOption(opts,"clip");
        if (command=="mpslice" || !clip.empty()) {
            if (command=="mpslice" && !clip.empty()) throw std::invalid_argument("Use mpplot to clip or mpslice to cut.");
            auto plane=mpOption(opts,"plane","xy");
            view.axis=plane=="xy"?2:plane=="xz"?1:plane=="yz"?0:-1;
            if (d!=3 || view.axis<0) throw std::invalid_argument("Choose xy, xz or yz in a 3D volume.");
            view.position=real(mpGet(opts,"position"),span);
            if (clip.empty()) view.section=mp::Section::Cut;
            else if (clip=="below") view.section=mp::Section::Below;
            else if (clip=="above") view.section=mp::Section::Above;
            else throw std::invalid_argument("Use clip=below or above.");
        } else if (extraOption(opts,"position") || extraOption(opts,"plane"))
            throw std::invalid_argument("Specify clip or use mpslice.");
        auto quantity=mpOption(opts,"quantity",solid?"displacement":"values");
        const auto vectors=mpOption(opts,"vectors");
        std::vector<mp::Point> arrows,u;
        if (solid) u=mpPointRows(data,d,n);
        if (!vectors.empty()) {
            view.cellArrows=vectors!="displacement";
            if (vectors=="displacement" && solid) arrows=u;
            else if (vectors=="flux" && !solid) arrows=mpPointRows(cadTable(mpGet(r,"flux"),span),d,ne);
            else if (solid && (vectors=="principal_stress_1" || vectors=="principal_stress_2" || vectors=="principal_stress_3")) {
                const auto a=cadTable(mpGet(r,"principal_directions"),span);
                const auto axis=std::size_t(vectors.back()-'1');
                arrows.resize(ne);
                for(std::size_t i=0;i<ne;++i) for(std::size_t k=0;k<d;++k) arrows[i][k]=a.values.at(9*i+3*axis+k);
            } else throw std::invalid_argument("Use displacement, a principal stress direction or scalar field flux.");
        }
        std::size_t column=0;
        std::string unit=mpText(mpGet(r,"unit"));
        if (!solid || quantity=="values") {
            if (quantity!="values") throw std::invalid_argument("Select values for a volume field.");
            column=mpInteger(opts,"coordinate",1,64,span)-1;
        } else if (quantity=="displacement") data=cadTable(mpGet(r,"displacement"),span);
        else if (quantity=="displacement_x" || quantity=="displacement_y" || quantity=="displacement_z")
            column=std::size_t(quantity.back()-'x');
        else if (quantity=="pressure") {
            data=cadTable(mpGet(r,"pressure"),span);
            if (data.rows!=space.domain.points.size()) throw std::invalid_argument("Pressure requires a mixed study.");
            data.values.resize(n);
            data.rows=n;
            for (auto [edge,j]:space.edges)
                data.values.at(j)=.5*(data.values.at(space.domain.local.at(edge[0]))+data.values.at(space.domain.local.at(edge[1])));
            unit="Pa";
        } else {
            view.cellValues=true;
            unit="Pa";
            std::string key=quantity;
            if (key.starts_with("principal_stress_") || key.starts_with("principal_strain_")) {
                column=std::size_t(key.back()-'1');
                key.resize(key.size()-2);
                if (key!="principal_stress" && key!="principal_strain") throw std::invalid_argument("Unknown principal component.");
            } else if ((key.starts_with("stress_") || key.starts_with("strain_")) && key!="strain_energy_density") {
                const std::array<std::string,6> labels{"xx","yy","zz","xy","yz","xz"};
                column=std::size_t(std::find(labels.begin(),labels.end(),key.substr(7))-labels.begin());
                key.resize(6);
            } else if (key!="von_mises" && key!="max_shear" && key!="hydrostatic_pressure" && key!="volumetric_strain" &&
                       key!="volume_ratio" && key!="strain_energy_density" && key!="regions")
                throw std::invalid_argument("Unknown mechanical plot quantity.");
            if (key.ends_with("strain") || key=="volume_ratio" || key=="regions") unit="1";
            if (key=="strain_energy_density") unit="J/m^3";
            data=cadTable(mpGet(r,key),span);
        }
        if (data.rows!=(view.cellValues?ne:n) || column>=data.cols)
            throw std::invalid_argument("Invalid field component or shape.");
        std::vector<double> scalar(data.rows);
        for (std::size_t i=0;i<data.rows;++i) scalar[i]=data.values[i*data.cols+column];
        auto grid=mp::sampleField(space,scalar,view,u,arrows,check);
        return mpDrawField(std::move(grid),int(d),quantity=="values"?mpText(mpGet(r,"field")):quantity,unit,opts,span);
    }
    Value mpDrawField(mp::FieldView grid,int d,const std::string& label,const std::string& unit,
                      const MpFields* opts,SourceSpan span) {
        reservePlotPoints(grid.points.size()+2*grid.lines.size(),span);
        PlotMesh plot;
        plot.points=std::move(grid.points);
        plot.triangles=std::move(grid.triangles);
        plot.scalars=std::move(grid.scalars);
        plot.label=label+" ("+unit+")";
        plot.elementEdges=mpFlag(opts,"show_mesh",false,span);
        const auto ink=*std::min_element(plot.scalars.begin(),plot.scalars.end());
        for (auto& line:grid.lines) {
            auto i=std::uint32_t(plot.points.size());
            plot.segments.push_back({i,i+1});
            plot.points.insert(plot.points.end(),line.begin(),line.end());
            plot.scalars.insert(plot.scalars.end(),2,ink);
        }
        auto action=figureAction(FigureActionKind::Plot,span);
        action.dimensions=int(d); action.axes={-1,-1,-1}; action.mesh=std::move(plot);
        result_.figureActions.push_back(std::move(action));
        return I(0);
    }
