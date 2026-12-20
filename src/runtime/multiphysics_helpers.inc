    // Model records share their original mesh values. A study captures a snapshot.
    // Translate to owning C++ data only when querying a selection or running a study.
    using MpFields=std::map<std::string,Value>;

    const Value& mpGet(const MpFields* fields,const std::string& key) {
        if (fields) if (auto it=fields->find(key);it!=fields->end()) return it->second;
        throw std::invalid_argument("Missing field '"+key+"'.");
    }
    std::string mpText(const Value& value) {
        const auto* s=std::get_if<std::string>(&value);
        if (!s || s->empty() || s->size()>256)
            throw std::invalid_argument("Expected a nonempty name or unit of at most 256 bytes.");
        return *s;
    }
    const MpFields* mpRecord(const Value& input,const char* format) {
        const auto* fields=recordFields(input);
        if (!fields || mpText(mpGet(fields,"format"))!=format)
            throw std::invalid_argument(std::string("Expected ")+format+".");
        return fields;
    }
    void mpKeys(const MpFields* options,std::initializer_list<std::string_view> allowed) {
        if (!options) throw std::invalid_argument("Expected an options record.");
        for (const auto& [key,v]:*options)
            if (std::find(allowed.begin(),allowed.end(),key)==allowed.end())
                throw std::invalid_argument("Unknown option '"+key+"'.");
    }
    std::string mpOption(const MpFields* opts,const char* key,std::string fallback={}) {
        const auto* v=extraOption(opts,key);
        return v?mpText(*v):fallback;
    }
    std::vector<double> mpNumbers(const Value& v,SourceSpan span,std::size_t limit=64) {
        auto a=numericArray(v,span);
        if (a.components!=1 || a.logical || a.values.empty() || a.values.size()>limit)
            throw std::invalid_argument("Expected bounded real data.");
        for (double x:a.values) finite(x,span);
        return std::move(a.values);
    }
    mp::Quantity mpQuantity(const MpFields* opts,const char* key,const char* unit,SourceSpan span) {
        const auto* v=extraOption(opts,key);
        if (!v && !extraOption(opts,unit)) return {};
        if (!v) throw std::invalid_argument(std::string("Missing ")+key+".");
        return {mpNumbers(*v,span),mpText(mpGet(opts,unit))};
    }
    std::size_t mpInteger(const MpFields* opts,const char* key,I fallback,I upper,SourceSpan span) {
        const auto* v=extraOption(opts,key);
        const auto number=v?integer(*v,span):fallback;
        if (number<1 || number>upper)
            throw std::invalid_argument(std::string(key)+" must be between 1 and "+std::to_string(upper)+".");
        return static_cast<std::size_t>(number);
    }
    mp::Entity mpEntity(const std::string& text) {
        if (text=="region") return mp::Entity::Region;
        if (text=="boundary") return mp::Entity::Boundary;
        if (text=="interface") return mp::Entity::Interface;
        if (text=="vertex") return mp::Entity::Vertex;
        if (text=="edge") return mp::Entity::Edge;
        throw std::invalid_argument("Select a region, boundary, interface, vertex or edge.");
    }
    mp::Mesh mpGrid(const Value& input,SourceSpan span) {
        auto raw=cadMeshInput(input,span);
        const auto d=raw.vertices.cols;
        if (raw.cells.cols!=d+1)
            throw std::invalid_argument("Use planar triangles or volume tetrahedra. Surface meshes are unsupported.");
        if (raw.vertices.rows>mp::Limits{}.maxDofs || raw.cells.rows>mp::Limits{}.maxCells)
            throw std::length_error("Mesh exceeds the study limit.");
        mp::Mesh mesh;
        mesh.dimension=static_cast<int>(d);
        mesh.vertices.resize(raw.vertices.rows);
        for (std::size_t n=0;n<mesh.vertices.size();++n)
            std::copy_n(&raw.vertices.values[n*d],d,mesh.vertices[n].begin());
        mesh.cells.resize(raw.cells.rows);
        for (std::size_t i=0;i<raw.cells.rows;++i) {
            if (!(i%1024)) tick(span);
            auto& cell=mesh.cells[i];
            cell.tag=static_cast<int>(raw.regions.values[i]);
            for (std::size_t j=0;j<=d;++j)
                cell.nodes[j]=static_cast<std::size_t>(raw.cells.values[i*(d+1)+j])-1;
        }
        auto faces=[&](const cad::Table& table,std::vector<mp::Facet>& out) {
            out.resize(table.rows);
            for (std::size_t i=0;i<table.rows;++i) {
                const double* row=&table.values[i*table.cols];
                out[i].tag=static_cast<int>(row[d]);
                for (std::size_t j=0;j<d;++j) out[i].nodes[j]=static_cast<std::size_t>(row[j])-1;
            }
        };
        faces(raw.boundary,mesh.boundary);
        faces(raw.interfaces,mesh.interfaces);
        for (std::size_t row=0;row<raw.midpoints.rows;++row) {
            const auto* p=&raw.midpoints.values[row*(d+2)];
            mp::Point x{};
            std::copy_n(p+2,d,x.begin());
            mesh.midpoints.emplace(mp::EdgeKey{std::size_t(p[0])-1,std::size_t(p[1])-1},x);
        }
        return mesh;
    }

    // Translate only a single pure scalar return. Name binding maps the
    // checked formal parameters to point variables; arbitrary script calls
    // and captured state never reach the quadrature loop.
    std::string mpFormula(const Value& value) {
        if (auto text=std::get_if<std::string>(&value)) {
            if (text->empty() || text->size()>4096)
                throw std::invalid_argument("A formula must contain 1 to 4096 bytes.");
            return *text;
        }
        const auto* ref=std::get_if<FunctionValue>(&value);
        const auto* fn=ref?ref->definition.get():nullptr;
        if (!fn || !fn->native || fn->result!=Type::Real || !fn->captureNames.empty() ||
            fn->body.size()!=1 || fn->body[0].kind!=language::StatementKind::Return)
            throw std::invalid_argument("Expected a formula or a native real function with one scalar return.");
        for (const auto& param:fn->parameters) {
            if (param.type!=Type::Real) throw std::invalid_argument("Use real law parameters.");
            if (param.name=="pi") throw std::invalid_argument("pi is reserved in material formulas.");
        }
        std::size_t nodes=0;
        auto emit=[&](auto&& self,const language::ExprPtr& arg,unsigned depth)->std::string {
            if (!arg || depth>60 || ++nodes>1024) throw std::invalid_argument("Invalid or oversized material law.");
            auto child=[&](std::size_t n){return self(self,arg->children.at(n),depth+1);};
            const auto& text=arg->text;
            switch (arg->kind) {
            case ExprKind::IntegerLiteral: case ExprKind::RealLiteral: return text;
            case ExprKind::Reference:
                for (const auto& param:fn->parameters) if (param.name==text) return text;
                break;
            case ExprKind::Group: return "("+child(0)+")";
            case ExprKind::Unary: if (text=="+" || text=="-") return "("+text+child(0)+")"; break;
            case ExprKind::Binary:
                if (text=="+" || text=="-" || text=="*" || text=="/" || text=="^")
                    return "("+child(0)+text+child(1)+")";
                break;
            case ExprKind::Call:
                if (!arg->function && arg->children.size()==1 &&
                    (text=="sin" || text=="cos" || text=="exp" || text=="log" || text=="sqrt" ||
                     text=="tanh" || text=="sinh" || text=="cosh")) return text+"("+child(0)+")";
                break;
            default: break;
            }
            throw std::invalid_argument("Unsupported expression in native material law. Use scalar arithmetic and named parameters.");
        };
        auto formula=emit(emit,fn->body[0].expression,0);
        if (formula.size()>4096) throw std::invalid_argument("Native formula exceeds 4096 bytes.");
        return formula;
    }
    mp::Equation mpEquation(const MpFields* o,const std::string& field,SourceSpan span) {
        mpKeys(o,{"material","coordinate","diffusion","source","flux_x","flux_y","flux_z"});
        auto formula=[&](const char* name) {
            auto* arg=extraOption(o,name);
            return arg?mpFormula(*arg):std::string{};
        };
        mp::Equation eq;
        eq.field=field;
        eq.material=mpOption(o,"material");
        if (extraOption(o,"coordinate")) eq.coordinate=mpInteger(o,"coordinate",1,64,span);
        eq.diffusion=formula("diffusion");
        eq.source=formula("source");
        eq.flux={formula("flux_x"),formula("flux_y"),formula("flux_z")};
        if (eq.diffusion.empty() && eq.source.empty() && eq.flux==std::array<std::string,3>{})
            throw std::invalid_argument("Give at least one diffusion, source or flux formula.");
        return eq;
    }

    bool mpFlag(const MpFields* opts,const char* key,bool fallback,SourceSpan span) {
        if (auto* v=extraOption(opts,key)) {
            if (auto b=std::get_if<BooleanValue>(v)) return b->value;
            const double n=real(*v,span);
            if (n!=0 && n!=1) throw std::invalid_argument(std::string(key)+" requires true or false.");
            return n==1;
        }
        return fallback;
    }
    mp::ParameterEvent mpEvent(const std::string& key,const MpFields* o,SourceSpan span) {
        mp::ParameterEvent e;
        e.name=key;
        e.parameter=mpText(mpGet(o,"parameter"));
        e.value=finite(real(mpGet(o,"value"),span),span);
        if (extraOption(o,"field")) {
            mpKeys(o,{"field","threshold","direction","parameter","value"});
            e.field=mpText(mpGet(o,"field"));
            e.threshold=finite(real(mpGet(o,"threshold"),span),span);
            const auto dir=extraReal(o,"direction",0,span);
            if (dir!=-1 && dir!=0 && dir!=1) throw std::invalid_argument("Use direction -1, 0 or 1.");
            e.direction=static_cast<int>(dir);
        } else {
            mpKeys(o,{"time","period","parameter","value"});
            e.time=finite(real(mpGet(o,"time"),span),span);
            e.period=extraReal(o,"period",0,span);
            if (e.period<0) throw std::invalid_argument("Use a positive repetition period or zero.");
        }
        return e;
    }

    // Parse and validate options both at construction and on replay of a model
    // (records can also be restored from a workspace).
    bool mpWeakDeclaration(const std::string& k) {
        return k=="mpweak" || k=="mpunknown" || k=="mpessential" || k=="mplink" || k=="mplaw" || k=="mpweakproduct";
    }
    void mpStep(const MpFields* step,mp::Model* model,const std::string& selected,SourceSpan span,
                std::vector<mp::ParameterEvent>* events=nullptr) {
        const auto cmd=mpText(mpGet(step,"command"));
        const auto key=mpText(mpGet(step,"arg1"));
        const auto* o=recordFields(mpGet(step,"options"));
        if (cmd=="mpcomponent") {
            mpKeys(o,{"length_unit","thickness","thickness_unit"});
            mp::Component c;
            c.name=key;
            c.lengthUnit=mpOption(o,"length_unit","m");
            mp::scaleToSI(c.lengthUnit,"m");
            auto t=mpQuantity(o,"thickness","thickness_unit",span);
            if (!t.values.empty()) {
                if (t.values.size()!=1 || t.values[0]<=0) throw std::invalid_argument("Use one positive thickness.");
                mp::scaleToSI(t.unit,"m");
                c.thickness=t;
            }
            const auto& mesh=mpGet(step,"arg2");
            mpRecord(mesh,"PentarnionCADMesh-v1");
            if (model) {
                if (key==selected) {
                    if (std::any_of(model->components.begin(),model->components.end(),
                        [&](const auto& item){return item.name==key;}))
                        throw std::invalid_argument("Duplicate component '"+key+"'.");
                    c.mesh=mpGrid(mesh,span);
                    if (!t.values.empty() && c.mesh.dimension!=2)
                        throw std::invalid_argument("Thickness is only defined on a planar mesh.");
                }
                model->components.push_back(std::move(c));
            }
            return;
        }
        if (model && model->components.empty()) throw std::invalid_argument("Declare a component first.");
        auto* c=model && model->components.back().name==selected?&model->components.back():nullptr;
        if (mpWeakDeclaration(cmd)) {
            if(cmd=="mpunknown") {
                mpKeys(o,{"unit","location","selection","initial","algebra"});
                const auto loc=mpOption(o,"location","region");
                mp::Field field;
                field.name=key; field.unit=mpOption(o,"unit","1"); field.physics="weak";
                field.selection=mpOption(o,"selection"); field.algebra=mpOption(o,"algebra");
                if(loc!="global") field.location=mpEntity(loc);
                if(c) c->fields.push_back(std::move(field));
            } else if(cmd=="mpweak") mpKeys(o,{"value","dx","dy","dz","location","selection"});
            else if(cmd=="mpessential") mpKeys(o,{"location"});
            else if(cmd=="mplaw") mpKeys(o,{"input","unit","expected_unit","formula","values","temperatures","samples",
                                          "temperature_unit","interpolation","extrapolation"});
            else if(cmd=="mplink") mpKeys(o,{"rate","mode","source_boundary","target_boundary"});
            else mpKeys(o,{"scale","location","selection"});
            return;
        }
        if (cmd=="mpphysics" && (key=="laminar_flow" || key=="creeping_flow")) {
            mpKeys(o,{"body_force","force_x","force_y","force_z","initial_velocity"});
            return;
        }
        if (step->contains("flow_field") && (cmd=="mpphysics" || cmd=="mpboundary")) return;
        if (cmd=="mpphysics" && key=="solid_mechanics") {
            mpKeys(o,{"mode","material_model","formulation","gravity","body_force"});
            return;
        }
        if (cmd=="mpenergy") { mpFormula(mpGet(step,"arg2")); return; }
        if (cmd=="mpcoupling") {
            if (key=="thermal_expansion") mpKeys(o,{"alpha","reference_temperature","solution"});
            else if (key=="chemical_swelling") mpKeys(o,{"beta","reference_concentration","solution"});
            else if (key=="fluid_load") mpKeys(o,{"solution","from_boundary","to_boundary"});
            else if (key=="fluid_transport") mpKeys(o,{});
            else if (key=="buoyancy") mpKeys(o,{"beta","reference_temperature","gravity","density","relaxation"});
            else if (key=="electric_force") mpKeys(o,{"solution","charge_density"});
            else throw std::invalid_argument("Unknown multiphysics coupling.");
            return;
        }
        if (cmd=="mpboundary" && step->contains("solid")) return;
        if (cmd=="mpevent") {
            auto event=mpEvent(key,o,span);
            if (c && events) events->push_back(std::move(event));
            return;
        }
        if (cmd=="mpphysics") {
            mp::Physics physics{key,mpText(mpGet(step,"arg2")),{}};
            if (!o) throw std::invalid_argument("Expected physics options.");
            for (const auto& [term,v]:*o) {
                auto& text=physics.options[term];
                if (term=="selection" || term=="unit" || term=="location" || term=="source_unit"
                    || term=="capacity_unit" || term=="potential") text=mpText(v);
                else if (std::holds_alternative<std::string>(v)) text=mpFormula(v);
                else {
                    const auto number=real(v,span);
                    finite(number,span);
                    char buffer[64];
                    const auto end=std::to_chars(buffer,buffer+sizeof(buffer),number);
                    if (end.ec!=std::errc{}) throw std::invalid_argument("Invalid physics coefficient.");
                    text.assign(buffer,end.ptr);
                }
            }
            // Validation of dimensions, material coverage and referenced
            // potentials needs the actual component at replay time.
            if (c) mp::addPhysics(*c,physics);
            return;
        }
        if (cmd=="mpreaction") {
            mpKeys(o,{});
            mp::Reaction reaction;
            reaction.fields=mpFieldList(key);
            const auto coefficients=cadTable(mpGet(step,"arg2"),span);
            if ((coefficients.rows!=1 && coefficients.cols!=1) || coefficients.values.size()!=reaction.fields.size()
                || reaction.fields.size()>16)
                throw std::invalid_argument("Give one stoichiometric coefficient per species in a vector.");
            reaction.stoichiometry=coefficients.values;
            reaction.rate=mpFormula(mpGet(step,"arg3"));
            reaction.unit=mpText(mpGet(step,"arg4"));
            mp::parseUnit(reaction.unit);
            if (c) c->reactions.push_back(std::move(reaction));
            return;
        }
        if (cmd=="mpparameter") {
            mpKeys(o,{});
            const auto v=real(mpGet(step,"arg2"),span);
            const auto unit=mpText(mpGet(step,"arg3"));
            mp::parseUnit(unit);
            if (c) c->parameters.push_back({key,v,unit});
            return;
        }
        if (cmd=="mpkinetics") {
            mpKeys(o,{"algebraic"});
            const auto flag=extraReal(o,"algebraic",0,span);
            if (flag!=0 && flag!=1) throw std::invalid_argument("algebraic must be 0 or 1.");
            const auto law=mpFormula(mpGet(step,"arg2"));
            if (c) c->kinetics.push_back({key,law,flag==1});
            return;
        }
        if (cmd=="mpequation") {
            auto eq=mpEquation(o,key,span);
            if (c) c->equations.push_back(std::move(eq));
            return;
        }
        const auto arg=mpText(mpGet(step,"arg2"));
        if (cmd=="mptransfer") {
            mpKeys(o,{"coordinate"});
            const auto coordinate=extraOption(o,"coordinate")?mpInteger(o,"coordinate",1,16,span):0;
            const auto to=mpText(mpGet(step,"arg3"));
            const auto rate=mpFormula(mpGet(step,"arg4"));
            const auto unit=mpText(mpGet(step,"arg5"));
            mp::parseUnit(unit);
            if (c) c->transfers.push_back({key,arg,to,rate,unit,coordinate});
            return;
        }
        if (cmd=="mpexchange") {
            mpKeys(o,{});
            const auto rate=mpFormula(mpGet(step,"arg3"));
            const auto unit=mpText(mpGet(step,"arg4"));
            mp::parseUnit(unit);
            if (c) c->exchanges.push_back({key,arg,rate,unit});
            return;
        }
        if (cmd=="mpcouple") {
            mpKeys(o,{});
            if (key!="joule_heating" && key!="temperature_feedback")
                throw std::invalid_argument("Use joule_heating or temperature_feedback. For custom terms use mpequation.");
            if (c) c->couplings.push_back({key,arg,mpText(mpGet(step,"arg3"))});
            return;
        }
        if (cmd=="mpselect") {
            mpKeys(o,{"box","tags"});
            mp::Selection s;
            s.name=key;
            s.entity=mpEntity(arg);
            if (auto* box=extraOption(o,"box")) {
                auto a=mpNumbers(*box,span,6);
                if (a.size()!=6) throw std::invalid_argument("Use [xmin,ymin,zmin,xmax,ymax,zmax].");
                std::copy_n(a.begin(),6,s.box.emplace().begin());
            }
            if (auto* tags=extraOption(o,"tags")) for (double tag:mpNumbers(*tags,span,100000)) {
                if (tag<1 || tag>std::numeric_limits<int>::max() || tag!=std::floor(tag))
                    throw std::invalid_argument("Tags must be positive integers.");
                s.tags.push_back(static_cast<int>(tag));
            }
            if (c) {
                if (const auto* inherited=extraOption(step,"refined_rows")) {
                    for (double i:mpNumbers(*inherited,span,300000)) {
                        if (i<1 || i>300000 || i!=std::floor(i)) throw std::invalid_argument("Invalid inherited row.");
                        s.inherited.push_back(std::size_t(i)-1);
                    }
                }
                c->selections.push_back(std::move(s));
            }
        } else if (cmd=="mpmaterial") {
            mpKeys(o,{"conductivity","conductivity_unit","source","source_unit","young_modulus","poisson_ratio",
                      "dynamic_viscosity","rheology","index","time_constant","infinite_viscosity","yield_stress","regularization",
                      "density","free_strain","shear_modulus","bulk_modulus","constants","material_model"});
            mp::Material mat{key,arg,{}};
            for (auto p:{"conductivity","source"}) {
                auto q=mpQuantity(o,p,(std::string(p)+"_unit").c_str(),span);
                if (!q.values.empty()) mat.properties.push_back({p,std::move(q)});
            }
            if (c) c->materials.push_back(std::move(mat));
        } else if (cmd=="mpproperty") {
            mpKeys(o,{});
            const auto& data=mpGet(step,"arg3");
            mp::Property property{arg,{{},mpText(mpGet(step,"arg4"))}};
            if (std::holds_alternative<std::string>(data) || std::holds_alternative<FunctionValue>(data))
                property.expression=mpFormula(data);
            else property.data.values=mpNumbers(data,span);
            mp::parseUnit(property.data.unit);
            if (c) {
                auto it=std::find_if(c->materials.begin(),c->materials.end(),
                                     [&](const auto& item){return item.name==key;});
                if (it==c->materials.end()) throw std::invalid_argument("Unknown material '"+key+"'.");
                it->properties.push_back(std::move(property));
            }
        } else if (cmd=="mpfield") {
            mpKeys(o,{"type","width","unit","source_unit","algebra","location","selection","initial","capacity","capacity_unit"});
            mp::Field f;
            f.name=key;
            f.physics=arg;
            if (arg!="heat" && arg!="electric" && arg!="equation")
                throw std::invalid_argument("Choose heat, electric or equation.");
            f.unit=mpOption(o,"unit",arg=="heat"?"K":arg=="electric"?"V":"1");
            f.sourceUnit=mpOption(o,"source_unit");
            if ((arg=="equation")!=!f.sourceUnit.empty())
                throw std::invalid_argument("Supply source_unit for general equations only.");
            f.algebra=mpOption(o,"algebra");
            f.selection=mpOption(o,"selection");
            f.location=mpEntity(mpOption(o,"location","region"));
            const auto type=mpOption(o,"type","real");
            if (type=="complex") f.type=mp::FieldType::Complex;
            else if (type=="vector") f.type=mp::FieldType::Vector;
            else if (type=="tensor") f.type=mp::FieldType::Tensor;
            else if (type=="algebra") f.type=mp::FieldType::Algebra;
            else if (type!="real") throw std::invalid_argument("Unknown field type '"+type+"'.");
            if ((f.type==mp::FieldType::Algebra) == f.algebra.empty())
                throw std::invalid_argument("Supply an algebra identity only for an algebra field.");
            if (type!="real" && type!="complex" && !extraOption(o,"width"))
                throw std::invalid_argument("Choose a field width in real coordinates.");
            f.width=mpInteger(o,"width",type=="complex"?2:1,64,span);
            f.capacity=mpQuantity(o,"capacity","capacity_unit",span);
            if (auto* initial=extraOption(o,"initial")) {
                if (std::holds_alternative<std::string>(*initial)) f.initialExpression=mpFormula(*initial);
                else f.initial=mpNumbers(*initial,span);
            }
            if (c) c->fields.push_back(std::move(f));
        } else if (cmd=="mpboundary" || cmd=="mpinterface") {
            mp::Condition bc;
            bc.field=key;
            bc.selection=arg;
            bc.type=mpText(mpGet(step,"arg3"));
            if (cmd=="mpinterface" && bc.type!="continuity" && bc.type!="contact")
                throw std::invalid_argument("Use continuity or contact on an interface.");
            if (cmd=="mpboundary" && bc.type!="fixed" && bc.type!="flux" && bc.type!="insulated"
                && bc.type!="robin" && bc.type!="periodic")
                throw std::invalid_argument("Use fixed, flux, insulated, robin or periodic on a boundary.");
            if (bc.type=="fixed" || bc.type=="flux") mpKeys(o,{"value","unit"});
            else if (bc.type=="robin") mpKeys(o,{"value","unit","coefficient","coefficient_unit"});
            else if (bc.type=="periodic") mpKeys(o,{"paired"});
            else if (bc.type=="contact") mpKeys(o,{"coefficient","coefficient_unit"});
            else mpKeys(o,{});
            auto term=[&](const char* name,const char* unit,std::string& law) {
                const auto* data=extraOption(o,name);
                if (cmd=="mpboundary" && data && std::holds_alternative<std::string>(*data)) {
                    law=mpFormula(*data);
                    return mp::Quantity{{},mpText(mpGet(o,unit))};
                }
                return mpQuantity(o,name,unit,span);
            };
            bc.value=term("value","unit",bc.valueLaw);
            bc.coefficient=term("coefficient","coefficient_unit",bc.coefficientLaw);
            bc.paired=mpOption(o,"paired");
            if (c) c->conditions.push_back(std::move(bc));
        } else throw std::invalid_argument("Invalid model declaration.");
    }

    mp::Model mpRestore(const MpFields* root,const std::string& component,SourceSpan span,
                        std::vector<mp::ParameterEvent>* events=nullptr) {
        mp::Model model{mpText(mpGet(root,"name")),{}};
        auto* steps=recordFields(mpGet(root,"steps"));
        if (!steps || steps->empty() || steps->size()>128)
            throw std::invalid_argument("Start with mpcomponent.");
        for (std::size_t i=1;i<=steps->size();++i) {
            tick(span);
            const auto* step=recordFields(mpGet(steps,"step"+std::to_string(i)));
            mpStep(step,&model,component,span,events);
        }
        return model;
    }

    std::vector<std::string> mpFieldList(const std::string& field) {
        std::vector<std::string> names;
        for (std::size_t start=0;;) {
            const auto end=field.find(',',start);
            auto part=field.substr(start,end-start);
            const auto first=part.find_first_not_of(" \t");
            if (first==std::string::npos) throw std::invalid_argument("Empty study field name.");
            part=part.substr(first,part.find_last_not_of(" \t")-first+1);
            if (std::find(names.begin(),names.end(),part)!=names.end())
                throw std::invalid_argument("Repeated study field '"+part+"'.");
            names.push_back(part);
            if (end==std::string::npos) break;
            start=end+1;
        }
        return names;
    }
    struct MpRequest {
        mp::SystemStudy study;
        mp::Adaptation mesh;
        bool higher=false;
        bool nonlinear=false, domains=false;
        std::optional<mp::TimeOptions> time;
        std::optional<mp::AdaptiveOptions> adaptive;
        std::string mode;
    };
    MpRequest mpSettings(const MpFields* o,const std::string& component,const std::string& field,SourceSpan span) {
        mpKeys(o,{"component","tolerance","max_iterations","type","coupling","jacobian",
                  "order","orders","quadrature","adapt_times","adapt_fraction","max_elements","max_dofs","max_bytes",
                  "absolute_tolerance","relaxation","max_backtracks","scales",
                  "start_time","end_time","step","method","save_every","max_steps","domains",
                  "initial_solution","adaptive","rtol","atol","initial_step","min_step","max_step","output_times","max_events","max_ic_iterations"});
        MpRequest request;
        auto& study=request.study;
        study.component=mpOption(o,"component",component);
        if (study.component.empty()) throw std::invalid_argument("Declare a component first.");
        study.fields=mpFieldList(field);
        auto& space=request.mesh.space;
        if (const auto* degrees=extraOption(o,"orders")) {
            if (extraOption(o,"order")) throw std::invalid_argument("Specify order or orders, not both.");
            auto numbers=numericVector(*degrees,span,false);
            if (numbers.size()!=study.fields.size()) throw std::invalid_argument("Give one order per declared field.");
            for (auto number:numbers) {
                if (number!=1 && number!=2) throw std::invalid_argument("Use field order 1 or 2.");
                space.orders.push_back(int(number));
            }
        } else space.orders.assign(study.fields.size(),int(mpInteger(o,"order",1,2,span)));
        if (extraOption(o,"quadrature")) {
            space.quadrature=int(mpInteger(o,"quadrature",5,12,span));
            if (space.quadrature<4) throw std::invalid_argument("Use quadrature degree 4 to 12.");
        }
        if (const auto* times=extraOption(o,"adapt_times")) {
            request.mesh.times=numericVector(*times,span,false);
            if (request.mesh.times.empty() || mpOption(o,"type")!="transient")
                throw std::invalid_argument("Specify interior mesh-change times for a transient.");
            request.mesh.control.markFraction=extraReal(o,"adapt_fraction",0.5,span);
        } else if (extraOption(o,"adapt_fraction")) throw std::invalid_argument("adapt_fraction requires adapt_times.");
        study.limits.maxCells=mpInteger(o,"max_elements",100000,100000,span);
        study.limits.maxDofs=mpInteger(o,"max_dofs",100000,100000,span);
        study.limits.maxBytes=mpInteger(o,"max_bytes",536870912,536870912,span);
        request.higher=extraOption(o,"order") || extraOption(o,"orders") || space.quadrature || !request.mesh.times.empty();
        const auto type=mpOption(o,"type","stationary");
        const auto domains=extraReal(o,"domains",0,span);
        if (domains!=0 && domains!=1) throw std::invalid_argument("domains must be 0 or 1.");
        request.domains=domains==1 || type=="domains";
        if (type=="transient") {
            if (!extraOption(o,"end_time")) throw std::invalid_argument("Specify end_time in seconds.");
            auto& time=request.time.emplace();
            time.start=extraReal(o,"start_time",0,span);
            time.end=extraReal(o,"end_time",0,span);
            time.maxSteps=mpInteger(o,"max_steps",10000,100000,span);
            if (!(time.end>time.start && std::isfinite(time.end-time.start)))
                throw std::invalid_argument("Transient end_time must follow start_time.");
            const auto method=mpOption(o,"method",mpFlag(o,"adaptive",false,span)?"bdf":"backward_euler");
            const bool adaptive=mpFlag(o,"adaptive",method=="bdf",span);
            if (adaptive!=(method=="bdf"))
                throw std::invalid_argument("Adaptive integration uses method bdf.");
            if (adaptive) {
                if (extraOption(o,"save_every") || extraOption(o,"step"))
                    throw std::invalid_argument("Use output_times and max_step with adaptive BDF.");
                auto& a=request.adaptive.emplace();
                a.start=time.start; a.end=time.end; a.maxSteps=time.maxSteps;
                a.maxEvents=mpInteger(o,"max_events",10000,100000,span);
                a.maxNewtonIterations=static_cast<int>(mpInteger(o,"max_iterations",8,1000,span));
                a.maxInitialIterations=static_cast<int>(mpInteger(o,"max_ic_iterations",15,1000,span));
                for (const char* key:{"tolerance","absolute_tolerance","relaxation","scales","max_backtracks"})
                    if (extraOption(o,key))
                        throw std::invalid_argument(std::string(key)+" is a stationary or fixed-step setting. Use rtol and atol for adaptive BDF.");
                a.initialStep=extraReal(o,"initial_step",0,span);
                a.minStep=extraReal(o,"min_step",0,span);
                a.maxStep=extraReal(o,"max_step",0,span);
                a.rtol=extraReal(o,"rtol",a.rtol,span);
                if (auto v=extraOption(o,"atol")) a.atol=numericVector(*v,span,false);
                if (auto v=extraOption(o,"output_times")) a.outputTimes=numericVector(*v,span,false);
                request.domains=true;
            } else {
                time.step=extraReal(o,"step",0,span);
                if (!(time.step>0)) throw std::invalid_argument("Specify a positive step for a uniform transient study.");
                time.saveEvery=mpInteger(o,"save_every",1,100000,span);
                if (method=="bdf2") time.method=mp::TimeMethod::BDF2;
                else if (method!="backward_euler")
                    throw std::invalid_argument("Use backward_euler, bdf2 or adaptive bdf.");
            }
        } else {
            if (type!="stationary" && type!="nonlinear" && type!="domains")
                throw std::invalid_argument("Use type stationary, nonlinear, domains or transient.");
            for (const char* key:{"start_time","end_time","step","method","save_every","max_steps","adaptive"})
                if (extraOption(o,key)) throw std::invalid_argument("Time options require a transient study.");
        }
        if (!request.adaptive)
            for (const auto key:{"rtol","atol","initial_step","min_step","max_step","output_times","max_events","max_ic_iterations"})
                if (extraOption(o,key)) throw std::invalid_argument("Adaptive settings require method bdf.");
        if (extraOption(o,"initial_solution")) request.domains=true;
        if (mpOption(o,"jacobian","automatic")!="automatic")
            throw std::invalid_argument("Use jacobian=\"automatic\" for exact local derivatives.");
        auto& opt=study.options;
        request.mode=mpOption(o,"coupling","fully_coupled");
        if (request.mode=="one_way") opt.coupling=mp::Coupling::OneWay;
        else if (request.mode=="segregated") opt.coupling=mp::Coupling::Segregated;
        else if (request.mode!="fully_coupled")
            throw std::invalid_argument("Choose one_way, segregated or fully_coupled.");
        if (request.time && opt.coupling!=mp::Coupling::FullyCoupled)
            throw std::invalid_argument("Transient studies require fully_coupled integration.");
        request.nonlinear=request.time.has_value() || type=="nonlinear" || study.fields.size()>1;
        for (const char* option:{"coupling","jacobian","absolute_tolerance","relaxation","max_backtracks","scales"})
            if (extraOption(o,option)) request.nonlinear=true;
        opt.tolerance=extraReal(o,"tolerance",opt.tolerance,span);
        opt.absoluteTolerance=extraReal(o,"absolute_tolerance",opt.absoluteTolerance,span);
        opt.maxIterations=mpInteger(o,"max_iterations",40,100000,span);
        if (auto* v=extraOption(o,"max_backtracks")) {
            const auto count=integer(*v,span);
            if (count<0 || count>64) throw std::invalid_argument("Use 0 to 64 backtracks.");
            opt.maxBacktracks=static_cast<std::size_t>(count);
        }
        opt.relaxation=extraReal(o,"relaxation",1,span);
        if (auto* s=extraOption(o,"scales")) opt.scales=mpNumbers(*s,span,16);
        study.limits.tolerance=extraReal(o,"tolerance",study.limits.tolerance,span);
        study.limits.maxIterations=mpInteger(o,"max_iterations",5000,100000,span);
        return request;
    }

    // Match initial data to the exact physical nodes and simplex ordering.
    // Reusing a same-size field on a different support would give a plausible
    // but incorrect trajectory.
    std::vector<std::vector<double>> mpInitial(const Value& prior,const mp::Component& c,
                   const std::string& names,const std::vector<const mp::Field*>& fields,SourceSpan span) {
        const auto* p=mpRecord(prior,"MPSolution-1");
        if (mpText(mpGet(p,"fields"))!=names || mpText(mpGet(p,"component"))!=c.name)
            throw std::invalid_argument("Initial solution must use the same component and ordered fields.");
        std::vector<std::vector<double>> state;
        for (const auto* f:fields) {
            const auto v=mpResult(prior,f->name,span);
            const auto* r=mpRecord(v,"MPSolution-1");
            const auto data=cadTable(mpGet(r,"values"),span);
            const auto xyz=cadTable(mpGet(r,"points"),span);
            const auto cells=cadTable(mpGet(r,"cells"),span);
            const auto d=mp::domainSupport(c,f->location,f->selection,[&]{tick(span);});
            const auto points=extraOption(r,"element_orders")?mpFieldSpace(r,c,span).points:d.points;
            if (data.rows!=points.size() || data.cols!=f->width || xyz.rows!=data.rows ||
                xyz.cols!=std::size_t(d.dimension) || cells.rows!=d.elements.size() ||
                cells.cols!=std::size_t(d.corners) || mpText(mpGet(r,"unit"))!=f->unit ||
                std::get<std::string>(mpGet(r,"algebra"))!=f->algebra)
                throw std::invalid_argument("Incompatible initial field layout or units.");
            for (std::size_t i=0;i<xyz.rows;++i) for (std::size_t j=0;j<xyz.cols;++j)
                if (xyz.values[i*xyz.cols+j]!=points[i][j])
                    throw std::invalid_argument("Initial mesh differs. Start from a domain study with matching nodes.");
            for (std::size_t i=0;i<cells.rows;++i) for (std::size_t j=0;j<cells.cols;++j)
                if (cells.values[i*cells.cols+j]!=double(d.elements[i].cell.nodes[j]+1))
                    throw std::invalid_argument("Initial solution has different mesh connectivity.");
            for (std::size_t j=0;j<data.cols;++j) {
                auto& col=state.emplace_back(data.rows);
                for (std::size_t i=0;i<data.rows;++i) col[i]=data.values[i*data.cols+j];
            }
        }
        return state;
    }

    void mpDiagnostics(MpFields& report,const mp::AdaptiveReport& d,SourceSpan span) {
        auto column=[&](const char* key,const std::vector<double>& values){
            report.emplace(key,numericResult(values,values.size(),1,1,span));
        };
        column("step_times",d.times); column("timesteps",d.steps);
        column("errors",d.errors); column("iterations_per_step",d.iterations); column("orders",d.orders);
        column("event_times",d.eventTimes);
        std::vector<double> ids;
        for (auto id:d.eventIndices) ids.push_back(double(id+1));
        column("event_indices",ids);
        report.emplace("events",I(ids.size()));
        report.emplace("rejected_steps",I(d.rejected));
        report.emplace("error_failures",I(d.errorFailures));
        report.emplace("convergence_failures",I(d.convergenceFailures));
    }

#include "multiphysics_higher.inc"
#include "multiphysics_spatial.inc"

    Value mpSolution(const MpFields* record,SourceSpan span,bool restarting=false,
                     const MpFields* spatial=nullptr,bool solve=false) {
        const auto fieldNames=mpText(mpGet(record,"field"));
        const auto flow=mpFlowName(mpRecord(mpGet(record,"model"),"MPModel-1"),mpText(mpGet(record,"component")),fieldNames);
        if (!flow.empty()) {
            if (restarting || spatial) throw std::invalid_argument("Use mpresume on a saved flow and a fixed mesh.");
            return mpFlowSolve(record,flow,span);
        }
        const auto solid=mpSolidName(mpRecord(mpGet(record,"model"),"MPModel-1"),mpText(mpGet(record,"component")),fieldNames);
        if (!solid.empty()) {
            if (restarting || spatial) throw std::invalid_argument("Use a stationary, fixed-mesh mechanical study.");
            return mpSolidSolve(record,solid,span);
        }
        auto request=mpSettings(recordFields(mpGet(record,"settings")),mpText(mpGet(record,"component")),
                                fieldNames,span);
        auto& st=request.study;
        mp::StudyPlan plan;
        auto model=mpRestore(mpRecord(mpGet(record,"model"),"MPModel-1"),st.component,span,&plan.events);
        const auto* settings=recordFields(mpGet(record,"settings"));
        plan.restarting=restarting;
        if (!request.time) plan.events.clear();
        if (!plan.events.empty() && !request.adaptive)
            throw std::invalid_argument("Transient parameter events require method bdf.");
        const auto check=[this,span]{tick(span);};
        auto ci=std::find_if(model.components.begin(),model.components.end(),[&](const auto& c){return c.name==st.component;});
        if (ci==model.components.end()) throw std::invalid_argument("Unknown component '"+st.component+"'.");
        const auto& c=*ci;
        std::vector<const mp::Field*> fields;
        for (const auto& name:st.fields) {
            auto it=std::find_if(c.fields.begin(),c.fields.end(),[&](const auto& f){return f.name==name;});
            if (it==c.fields.end()) throw std::invalid_argument("Unknown field '"+name+"'.");
            fields.push_back(&*it);
            if (mp::needsSystem(c,*it)) request.nonlinear=true;
        }
        mp::SystemSolution result;
        std::vector<mp::TimeFrame> frames;
        std::size_t steps=0;
        const bool high=request.higher || !c.mesh.midpoints.empty() ||
            (spatial && (mpOption(spatial,"refinement")=="hp" || mpOption(spatial,"indicator")=="goal"));
        const bool domainLayout=high || spatial || request.domains || mp::needsDomains(c,st);
        std::optional<mp::AdaptiveStudy> adapted;
        std::optional<mp::SpatialResult> resolution;
        Value snapshot=mpGet(record,"model"),fineMesh;
        mp::AdaptiveReport diagnostics;
        if (domainLayout) {
            if (request.adaptive) {
                std::size_t width=0;
                for (const auto* f:fields) width+=f->width;
                const auto n=request.adaptive->atol.size();
                if (n!=1 && n!=width)
                    throw std::invalid_argument("Use a scalar atol or one absolute tolerance per real coordinate in study order.");
                plan.adaptive=request.adaptive;
            }
            else plan.fixed=request.time;
            if (const auto* prior=extraOption(settings,"initial_solution"))
                plan.initial=mpInitial(*prior,c,fieldNames,fields,span);
            mp::StudyResult solved;
            if (high) {
                if (spatial) {
                    request.mesh.hp=mpOption(spatial,"refinement")=="hp";
                    request.mesh.control=mpSpatialOptions(spatial,solve,st.limits,span);
                }
                if (restarting && extraOption(settings,"initial_solution")) {
                    const auto& prior=mpGet(settings,"initial_solution");
                    for (const auto& field:st.fields) {
                        const auto part=mpResult(prior,field,span);
                        const auto* pr=mpRecord(part,"MPSolution-1");
                        std::vector<int> orders;
                        if (const auto* v=extraOption(pr,"element_orders")) {
                            auto table=cadTable(*v,span);
                            for (double x:table.values) {
                                if (x!=1 && x!=2) throw std::invalid_argument("Invalid checkpoint field order.");
                                orders.push_back(int(x));
                            }
                        }
                        request.mesh.space.localOrders.push_back(std::move(orders));
                    }
                }
                adapted=mp::solveAdaptiveMesh(model,st,plan,request.mesh,spatial!=nullptr,check);
                fineMesh=mpSpatialMesh(adapted->component.mesh,span);
                snapshot=mpFineModel(snapshot,adapted->component,fineMesh,span);
                solved=std::move(adapted->solved);
            } else if (spatial) {
                const auto options=mpSpatialOptions(spatial,solve,st.limits,span);
                resolution=mp::solveConvergence(model,st,plan,options,check);
                fineMesh=mpSpatialMesh(resolution->component.mesh,span);
                snapshot=mpFineModel(snapshot,resolution->component,fineMesh,span);
                solved=std::move(resolution->solved);
            } else solved=mp::solveStudy(model,st,plan,check);
            auto& evolution=solved.solution;
            diagnostics=std::move(solved.diagnostics);
            ci->parameters=std::move(solved.parameters);
            result=std::move(evolution.final);
            result.iterations=evolution.iterations;
            result.backtracks=evolution.backtracks;
            frames=std::move(evolution.frames);
            steps=evolution.steps;
        } else if (request.nonlinear) {
            if (st.options.maxIterations>1000)
                throw std::invalid_argument("Coupled max_iterations must be between 1 and 1000.");
            st.limits.maxIterations=5000; // Separate linear iterations from the Newton/sweep limit.
            if (request.time) {
                auto problem=mp::compileTransient(model,st,*request.time,check);
                auto evolution=mp::solveTransient(problem,check);
                result=std::move(evolution.final);
                result.iterations=evolution.iterations;
                result.backtracks=evolution.backtracks;
                frames=std::move(evolution.frames);
                steps=evolution.steps;
            } else {
                auto problem=mp::compileSystem(model,st,check);
                result=mp::solveCoupled(problem,check);
            }
        } else {
            request.mode="linear";
            result.fields=mp::solve(model,{st.component,st.fields.front(),st.limits},check);
            for (auto& sol:result.fields) {
                result.sources.emplace_back(std::move(sol.cellSource));
                result.integrals.push_back(sol.integratedSource);
                result.iterations=std::max(result.iterations,sol.iterations);
            }
            result.history.push_back(result.fields.front().residual);
        }
        const auto history=numericResult(result.history,result.history.size(),1,1,span);
        MpFields reports;
        std::size_t offset=0;
        for (const auto* field:fields) {
            const auto& f=*field;
            const auto results=std::span<const mp::Solution>(result.fields).subspan(offset,f.width);
            const auto& sol=results.front();
            const auto width=results.size(),n=sol.points.size(),ne=sol.cells.size();
            const std::size_t d=c.mesh.dimension;
            const bool surface=f.location!=mp::Entity::Region;
            const std::size_t corners=surface?d:d+1;
            if (ne>options_.maxMatrixElements/(d*width))
                throw std::length_error("Flux matrix exceeds the array limit. Reduce the field width or mesh size.");
            std::vector<double> xyz(n*d),cells(ne*corners),regions(ne),values(n*width),reactions(n*width),flux(ne*d*width);
            double balance=0,residual=0;
            std::vector<double> balances,integrals,sources(ne*width);
            for (std::size_t j=0;j<width;++j) {
                const auto& r=results[j];
                if (r.points.size()!=n || r.cells.size()!=ne)
                    throw std::invalid_argument("Coordinate results do not share a topology.");
                residual=std::max(residual,r.residual);
                balances.push_back(r.balance);
                integrals.push_back(result.integrals.at(offset+j));
                if (std::abs(r.balance)>std::abs(balance)) balance=r.balance;
            }
            for (std::size_t i=0;i<n;++i) {
                if (!(i%1024)) tick(span);
                std::copy_n(sol.points[i].begin(),d,&xyz[i*d]);
                for (std::size_t j=0;j<width;++j) {
                    values[i*width+j]=results[j].values.at(i);
                    reactions[i*width+j]=results[j].reactions.at(i);
                }
            }
            for (std::size_t i=0;i<ne;++i) {
                if (!(i%1024)) tick(span);
                for (std::size_t k=0;k<corners;++k) cells[i*corners+k]=static_cast<double>(sol.cells[i].nodes[k]+1);
                regions[i]=sol.cells[i].tag;
                for (std::size_t j=0;j<width;++j) {
                    std::copy_n(results[j].flux.at(i).begin(),d,&flux[(i*width+j)*d]);
                    sources[i*width+j]=result.sources.at(offset+j).at(i);
                }
            }
            MpFields report{{"format",std::string("MPSolution-1")},{"name",model.name},{"component",c.name},
                {"field",f.name},{"fields",fieldNames},{"unit",f.unit},{"algebra",f.algebra},{"width",I(width)},{"dimension",I(d)},
                {"flux_unit",mp::fluxUnit(f)},{"source_unit",mp::sourceUnit(f)},{"coupling",request.mode},
                {"points",numericResult(xyz,n,d,1,span)},{"cells",numericResult(cells,ne,corners,1,span)},
                {"values",numericResult(values,n,width,1,span)},{"flux",numericResult(flux,ne,d*width,1,span)},
                {"regions",numericResult(regions,ne,1,1,span)},{"reactions",numericResult(reactions,n,width,1,span)},
                {"balances",numericResult(balances,1,width,1,span)},{"balance",balance},{"measure",sol.measure},
                {"sources",numericResult(sources,ne,width,1,span)},{"integrals",numericResult(integrals,1,width,1,span)},
                {"integral",integrals.at(0)},{"backtracks",I(result.backtracks)},{"history",history},
                {"residual",residual},{"joule_bulk",sol.jouleBulk},{"joule_contact",sol.jouleContact},
                {"joule_power",sol.jouleBulk+sol.jouleContact},{"iterations",I(result.iterations)},{"converged",I(1)},
                {"location",std::string(f.location==mp::Entity::Interface?"interface":surface?"boundary":"region")},{"steps",I(steps)},
                {"time",frames.empty()?0.0:frames.back().time},{"method",std::string(!request.time?"stationary":
                    request.adaptive?"bdf":request.time->method==mp::TimeMethod::BDF2?"bdf2":"backward_euler")}};
            if (!domainLayout && !surface) report.emplace("original_order",I(1));
            if (adapted) {
                const auto j=reports.size();
                std::vector<double> local(ne,adapted->space.orders.at(j));
                if (!adapted->space.localOrders.empty() && !adapted->space.localOrders.at(j).empty()) {
                    const auto& orders=adapted->space.localOrders.at(j);
                    if (orders.size()!=ne) throw std::invalid_argument("Inconsistent element orders.");
                    local.assign(orders.begin(),orders.end());
                }
                std::vector<double> degrees(adapted->space.orders.begin(),adapted->space.orders.end());
                report.emplace("order",I(*std::max_element(local.begin(),local.end())));
                report.emplace("field_orders",numericResult(degrees,1,degrees.size(),1,span));
                report.emplace("geometry_order",I(adapted->component.mesh.midpoints.empty()?1:2));
                report.emplace("dofs",I(n*width));
                if (!surface && width==1 && sol.faceFlux.size()==ne) {
                    std::vector<double> traces;
                    traces.reserve(ne*corners);
                    for (const auto& row:sol.faceFlux)
                        traces.insert(traces.end(),row.begin(),row.begin()+corners);
                    report.emplace("face_flux",numericResult(traces,ne,corners,1,span));
                }
                report.emplace("element_orders",numericResult(local,ne,1,1,span));
            }
            if (request.time) {
                const auto nf=frames.size();
                if (!nf || n>options_.maxMatrixElements/(width*nf))
                    throw std::length_error(request.adaptive?"Too many transient samples. Reduce output_times.":
                                                             "Too many transient samples. Increase save_every.");
                std::vector<double> times(nf),iterations(nf),reductions(nf),samples(n*width*nf),
                                    stored(nf*width),exchange(nf*width),defects(nf*width);
                for (std::size_t k=0;k<nf;++k) {
                    tick(span);
                    const auto& frame=frames[k];
                    times[k]=frame.time;
                    iterations[k]=static_cast<double>(frame.iterations);
                    reductions[k]=static_cast<double>(frame.backtracks);
                    for (std::size_t j=0;j<width;++j) {
                        const auto& data=frame.values.at(offset+j);
                        if (data.size()!=n) throw std::invalid_argument("Inconsistent snapshot topology.");
                        for (std::size_t i=0;i<n;++i) samples[(i*nf+k)*width+j]=data[i];
                        stored[k*width+j]=frame.stored.at(offset+j);
                        exchange[k*width+j]=frame.exchange.at(offset+j);
                        defects[k*width+j]=frame.balance.at(offset+j);
                    }
                }
                report.emplace("times",numericResult(times,nf,1,1,span));
                report.emplace("step_iterations",numericResult(iterations,nf,1,1,span));
                report.emplace("step_backtracks",numericResult(reductions,nf,1,1,span));
                report.emplace("samples",numericResult(samples,n,nf*width,1,span));
                report.emplace("stored",numericResult(stored,nf,width,1,span));
                report.emplace("exchange",numericResult(exchange,nf,width,1,span));
                report.emplace("balance_history",numericResult(defects,nf,width,1,span));
            }
            reports.emplace(f.name,makeRecord(std::move(report),span));
            offset+=width;
        }
        auto first=*recordFields(reports.at(st.fields.front()));
        first.emplace("solutions",makeRecord(std::move(reports),span));
        first.emplace("support_model",std::move(snapshot));
        if (resolution) {
            first.emplace("mesh",std::move(fineMesh));
            mpSpatialReport(first,*resolution,span);
        }
        if (adapted) {
            first.emplace("mesh",std::move(fineMesh));
            if (spatial) mpSpatialReport(first,*adapted,span);
            mpAdaptiveReport(first,*adapted,span);
        }
        auto retained=*settings;
        if (adapted && !retained.contains("order") && !retained.contains("orders"))
            retained.emplace("order",I(1));
        retained.erase("adapt_times");
        retained.erase("adapt_fraction");
        retained.erase("initial_solution");
        first.emplace("study_settings",makeRecord(std::move(retained),span));
        MpFields parameters;
        for (const auto& p:c.parameters) parameters.emplace(p.name,p.value);
        first.emplace("parameter_state",makeRecord(std::move(parameters),span));
        if (request.adaptive) mpDiagnostics(first,diagnostics,span);
        return makeRecord(std::move(first),span);
    }

    Value mpResult(const Value& root,const std::string& field,SourceSpan span) {
        const auto* main=mpRecord(root,"MPSolution-1");
        if (field.empty() || mpText(mpGet(main,"field"))==field) return root;
        auto* bundle=extraOption(main,"solutions");
        auto* reports=bundle?recordFields(*bundle):nullptr;
        if (!reports || !reports->contains(field)) throw std::invalid_argument("Unknown result field '"+field+"'.");
        auto selected=*mpRecord(reports->at(field),"MPSolution-1");
        selected.emplace("solutions",*bundle);
        if (main->contains("flow_kind") && main->contains("times")) selected.emplace("times",mpGet(main,"times"));
        for (auto key:{"support_model","study_settings","parameter_state","flow_frames","step_times","timesteps","errors",
                      "iterations_per_step","orders","event_times","event_indices","events","rejected_steps",
                      "error_failures","convergence_failures","table","parameters","attempts","bisections",
                      "mesh","metrics","traces","spatial_status","spatial_levels","spatial_converged","spatial_history","indicators",
                      "jump_indicators","residual_indicators","recovery_indicators","spatial_field","spatial_quantity",
                      "marking_scores","field_rms","field_changes","rate_valid","adapt_history","hp_history","goal_indicators"})
            if (auto* data=extraOption(main,key)) selected.emplace(key,*data);
        return makeRecord(std::move(selected),span);
    }

#include "multiphysics_solid.inc"
#include "multiphysics_flow.inc"
#include "multiphysics_observables.inc"
#include "multiphysics_studies.inc"
#include "multiphysics_checkpoint.inc"

    void mpDisplay(const MpFields* record,const MpFields* settings,SourceSpan span) {
        if (extraOption(settings,"quantity")) {
            mpKeys(settings,{"field","quantity"});
            mpDiagnosticPlot(record,mpOption(settings,"quantity"),span);
            return;
        }
        mpKeys(settings,{"coordinate","field","frame"});
        const auto pos=cadTable(mpGet(record,"points"),span);
        const auto cells=cadTable(mpGet(record,"cells"),span);
        const bool surface=mpOption(record,"location","region")!="region";
        const bool snapshot=extraOption(settings,"frame")!=nullptr;
        if (snapshot && !extraOption(record,"samples"))
            throw std::invalid_argument("Selecting a frame requires a transient solution.");
        const auto values=cadTable(mpGet(record,snapshot?"samples":"values"),span);
        const auto d=pos.cols;
        I coord=1;
        if (auto* v=extraOption(settings,"coordinate")) coord=integer(*v,span);
        const auto width=mpInteger(record,"width",1,64,span);
        const auto frame=snapshot?mpInteger(settings,"frame",1,100001,span):std::size_t(1);
        if ((d!=2 && d!=3) || cells.cols!=(surface?d:d+1) || !cells.rows || cells.rows>mp::Limits{}.maxCells ||
            values.rows!=pos.rows || coord<1 || std::size_t(coord)>width || values.cols%width || frame>values.cols/width)
            throw std::invalid_argument("Invalid mesh, coordinate or saved frame index.");
        const auto column=(frame-1)*width+std::size_t(coord)-1;
        if (extraOption(record,"element_orders")) {
            mpPlotSpace(record,values,column,span);
            return;
        }
        reservePlotPoints(pos.rows,span);
        PlotMesh plot;
        plot.label=mpText(mpGet(record,"field"))+" ("+mpText(mpGet(record,"unit"))+")";
        // Split contact traces have distinct DOFs at the same geometric point.
        // Count faces by physical position to omit both copies of interior faces.
        using Face=std::array<std::uint32_t,3>;
        std::map<mp::Point,std::uint32_t> vertexIds;
        std::vector<std::uint32_t> ids;
        for (std::size_t i=0;i<pos.rows;++i) {
            if (!(i%1024)) tick(span);
            mp::Point p{};
            std::copy_n(&pos.values[i*d],d,p.begin());
            plot.points.push_back(p);
            plot.scalars.push_back(values.values[i*values.cols+column]);
            if (d==3) ids.push_back(vertexIds.emplace(p,i).first->second);
        }
        std::map<Face,Face> exposed;
        for (std::size_t i=0;i<cells.rows;++i) {
            if (!(i%1024)) tick(span);
            std::array<std::uint32_t,4> row{};
            for (std::size_t j=0;j<cells.cols;++j) {
                const double index=cells.values[i*cells.cols+j];
                if (index<1 || index>pos.rows || std::floor(index)!=index)
                    throw std::invalid_argument("Invalid solution node index.");
                row[j]=static_cast<std::uint32_t>(index-1);
            }
            if (cells.cols==2) plot.segments.push_back({row[0],row[1]});
            else if (cells.cols==3) plot.triangles.push_back({row[0],row[1],row[2]});
            else for (int k=0;k<4;++k) {
                Face face{row[k],row[(k+1)%4],row[(k+2)%4]};
                Face key{ids[face[0]],ids[face[1]],ids[face[2]]};
                std::sort(key.begin(),key.end());
                auto [it,inserted]=exposed.emplace(key,face);
                if (!inserted) exposed.erase(it);
            }
        }
        for (const auto& [key,face]:exposed) plot.triangles.push_back(face);
        if (plot.triangles.empty() && plot.segments.empty())
            throw std::invalid_argument("No exterior mesh to plot.");
        auto action=figureAction(FigureActionKind::Plot,span);
        action.dimensions=static_cast<int>(d);
        action.axes={-1,-1,-1};
        action.mesh=std::move(plot);
        result_.figureActions.push_back(std::move(action));
    }

#include "multiphysics_motion.inc"
#include "multiphysics_weak.inc"
#include "multiphysics_cellular.inc"

    std::optional<Value> multiphysicsCall(const Expr& expr,const std::vector<Value>& args) {
        const auto& name=expr.text;
        const auto* command=language::multiphysicsCommand(name);
        if (!command) return {};
        const auto span=expr.span;
        if (taskNesting_) fail("R2702","Use multiphysics commands from the owning script or worksheet.",span);
        try {
            tick(span);
            auto sig=command->signature;
            const bool optional=sig.ends_with('o');
            if (args.size()>sig.size() || args.size()+optional<sig.size())
                throw std::invalid_argument("Incorrect argument count.");
            if (name=="mporder")
                return weak::order(mpNumbers(args[0],span,1000),mpNumbers(args[1],span,1000));
            if (name=="mpconvert") {
                const auto from=mpText(args[1]),to=mpText(args[2]);
                return mp::convert(real(args[0],span),from,to);
            }
            if (name=="mpmodel") {
                return makeRecord({{"format",std::string("MPModel-1")},{"name",mpText(args[0])},
                    {"component",std::string{}},{"count",I(0)},{"steps",makeRecord({},span)}},span);
            }
            const Value opts=optional && args.size()==sig.size()?args.back():makeRecord({},span);
            if (name=="mpsolve" || name=="mpconvergence") {
                const auto* st=mpRecord(args[0],"MPStudy-1");
                const auto* spatial=recordFields(opts);
                if (!spatial) throw std::invalid_argument("Expected spatial study options.");
                if (name=="mpsolve" && (spatial->empty() || (spatial->size()==1 &&
                    spatial->contains("spatial_adaptive") && !mpFlag(spatial,"spatial_adaptive",true,span))))
                    return mpSolution(st,span);
                return mpSolution(st,span,false,spatial,name=="mpsolve");
            }
            if (name=="mpload" || name=="mpsave") return mpFile(name,args,recordFields(opts),span);
            if(name=="mpions" || name=="mpmembrane" || name=="mpcell")
                return mpCellular(name,args[0],args[1],recordFields(opts),span);
            if(name=="mpweaksolve") return mpWeakSolve(args[0],recordFields(opts),span);
            if(sig.front()=='f' && name!="mpresult" && name!="mpplot" && name!="mpslice" &&
               mpRecord(args[0],"MPSolution-1")->contains("cell_kind"))
                throw std::invalid_argument("Use the cellular traces and metrics for quantitative observations.");
            if(name=="mpverify") {
                const auto* cfg=recordFields(opts);
                mpKeys(cfg,{"field","time"});
                auto selected=mpResult(args[0],mpOption(cfg,"field"),span);
                auto data=mpMotionData(mpRecord(selected,"MPSolution-1"),span);
                const auto report=weak::verify(data,mpFormula(args[1]),extraReal(cfg,"time",data.scalar["time"],span),
                                               [this,span]{tick(span);});
                MpFields out;
                mpMotionFields(out,report,span);
                return makeRecord(std::move(out),span);
            }
            if(name=="mpresume" && mpRecord(args[0],"MPSolution-1")->contains("weak_kind"))
                return mpWeakResume(recordFields(args[0]),recordFields(opts),span);
            if (mpIsMotion(name)) return mpMotionSolve(name,args[0],name=="mpfsi"?args[1]:Value{I(0)},opts,span);
            if (sig.front()=='f' && mpRecord(args[0],"MPSolution-1")->contains("motion_kind"))
                return mpMotionOperation(name,args,recordFields(opts),span);
            if (name=="mpresume" && mpRecord(args[0],"MPSolution-1")->contains("flow_kind"))
                return mpFlowResume(args[0],recordFields(opts),span);
            if (name=="mpresume") return mpResume(args[0],recordFields(opts),span);
            if (sig.front()=='f' && name!="mpresult") {
                const auto* cfg=recordFields(opts);
                if (!cfg) throw std::invalid_argument("Expected options.");
                if (mpRecord(args[0],"MPSolution-1")->contains("flow_kind"))
                    return mpFlowOperation(name,mpResult(args[0],mpOption(cfg,"field"),span),args,cfg,span);
                if (name=="mpprobe" && args.size()==3) throw std::invalid_argument("Probe options require a flow study.");
                if (name=="mpframe" || name=="mpstreamline" || name=="mppathline" || name=="mpflowrate")
                    throw std::invalid_argument("Expected a fluid solution.");
            }
            if (name=="mpsweep") return mpSweep(args,recordFields(opts),span);
            if (name=="mpforce" || (name=="mpprobe" && mpRecord(args[0],"MPSolution-1")->contains("stress")))
                return mpFieldView(name,mpRecord(args[0],"MPSolution-1"),recordFields(opts),args[1],span);
            if (sig.front()=='f' && name!="mpplot" && name!="mpresult" && name!="mpslice")
                return mpObserve(name,args,recordFields(opts),span);
            if (name=="mpplot" || name=="mpslice") {
                const auto display=mpOption(recordFields(opts),"quantity");
                if (name=="mpplot" && (display=="convergence" || display=="spatial_error")) {
                    mpSpatialPlot(args[0],recordFields(opts),span);
                    return I(0);
                }
                const auto selected=mpResult(args[0],mpOption(recordFields(opts),"field"),span);
                const auto* r=mpRecord(selected,"MPSolution-1");
                if (r->contains("cell_kind") && (name=="mpslice" || extraOption(recordFields(opts),"deformation_scale")))
                    return mpCellView(name,r,recordFields(opts),span);
                if (name=="mpslice" || r->contains("stress") || extraOption(recordFields(opts),"clip") || extraOption(recordFields(opts),"vectors"))
                    return mpFieldView(name,r,recordFields(opts),opts,span);
                mpDisplay(r,recordFields(opts),span);
                return I(0);
            }
            if (name=="mpresult") return mpResult(args[0],mpText(args[1]),span);
            const auto* root=mpRecord(args[0],"MPModel-1");
            const auto key=mpText(args[1]);
            if (sig.front()=='m') {
                const auto* active=std::get_if<std::string>(&mpGet(root,"component"));
                if (!active || (active->empty() && name!="mpcomponent"))
                    throw std::invalid_argument("Declare a component with mpcomponent first.");
                if (name=="mpstudy") {
                    for(auto* s:mpComponentSteps(root,mpOption(recordFields(opts),"component",*active)))
                        if(mpWeakDeclaration(mpText(mpGet(s,"command"))))
                            throw std::invalid_argument("Use mpweaksolve for a weak model.");
                    const auto component=mpOption(recordFields(opts),"component",*active);
                    if (!mpFlowName(root,component,key).empty()) mpFlowSettings(recordFields(opts),span);
                    else if (mpSolidName(root,component,key).empty()) mpSettings(recordFields(opts),*active,key,span);
                    else mpSolidSettings(recordFields(opts),span);
                    return makeRecord({{"format",std::string("MPStudy-1")},{"name",mpText(mpGet(root,"name"))},
                        {"component",component},{"field",key},{"model",args[0]},{"settings",opts}},span);
                }
                if (name=="mpindices") {
                    const auto model=mpRestore(root,*active,span);
                    if (model.components.empty() || model.components.back().name!=*active)
                        throw std::invalid_argument("Invalid active component.");
                    const auto& c=model.components.back();
                    const mp::Selection* selected=nullptr;
                    for (const auto& s:c.selections) if (s.name==key) {
                        if (selected) throw std::invalid_argument("Duplicate selection '"+key+"'.");
                        selected=&s;
                    }
                    if (!selected) throw std::invalid_argument("Unknown selection '"+key+"'.");
                    auto rows=mp::select(c.mesh,*selected,[this,span]{tick(span);});
                    std::vector<double> ids;
                    for (auto i:rows) ids.push_back(static_cast<double>(i+1));
                    return numericResult(ids,ids.size(),1,1,span);
                }
                const auto* prev=recordFields(mpGet(root,"steps"));
                if (!prev || prev->size()>=128)
                    throw std::length_error("Expected a model with fewer than 128 declarations.");
                MpFields step{{"command",name},{"options",opts}};
                for (std::size_t i=1;i<sig.size()-optional;++i)
                    step.emplace("arg"+std::to_string(i),args.at(i));
                // Store lowered formulas in model snapshots. No native function
                // handle or workspace reference is needed when replaying a study.
                if ((name=="mpproperty" || name=="mpexchange" || name=="mpreaction") && std::holds_alternative<FunctionValue>(step.at("arg3")))
                    step.at("arg3")=mpFormula(step.at("arg3"));
                if (name=="mptransfer" || name=="mpkinetics") {
                    auto& law=step.at(name=="mptransfer"?"arg4":"arg2");
                    if (std::holds_alternative<FunctionValue>(law)) law=mpFormula(law);
                }
                if(name=="mpweakproduct") {
                    const auto* def=std::get_if<UniversalDefinition>(&args[4]);
                    if(!def || !*def || (*def)->dimension()>64 || (*def)->terms().size()>65536)
                        throw std::invalid_argument("Expected a bounded multiplication table.");
                    std::vector<double> terms;
                    for(const auto& row:(*def)->terms())
                        terms.insert(terms.end(),{double(row.left),double(row.right),double(row.output),row.coefficient});
                    if(terms.empty()) terms={0,0,0,0};
                    step.at("arg4")=mpFlowTable(terms,4,span);
                    step["width"]=I((*def)->dimension());
                }
                if(name=="mpessential" && std::holds_alternative<FunctionValue>(step.at("arg3")))
                    step.at("arg3")=mpFormula(step.at("arg3"));
                if (mpWeakDeclaration(name) || name=="mpequation" || name=="mpboundary" || name=="mpphysics") {
                    const auto* terms=recordFields(opts);
                    if (!terms) throw std::invalid_argument("Expected equation options.");
                    auto laws=*terms;
                    for (auto& [term,law]:laws)
                        if (std::holds_alternative<FunctionValue>(law)) law=mpFormula(law);
                    step.at("options")=makeRecord(std::move(laws),span);
                }
                if (name=="mpboundary" && !mpSolidName(root,*active,key).empty()) step.emplace("solid",I(1));
                if ((name=="mpboundary" || name=="mpphysics") && mpFlowDeclaration(root,*active,name,key))
                    step.emplace("flow_field",I(1));
                if ((name=="mpenergy" || (name=="mpcoupling" && (key=="fluid_load" || key=="thermal_expansion" || key=="chemical_swelling"))) &&
                    mpSolidName(root,*active,name=="mpenergy"?key:mpText(args[3])).empty())
                    throw std::invalid_argument("Declare the target solid_mechanics field first.");
                mpStep(&step,nullptr,{},span);
                auto steps=*prev;
                const auto count=steps.size()+1;
                steps.emplace("step"+std::to_string(count),makeRecord(std::move(step),span));
                return makeRecord({{"format",std::string("MPModel-1")},{"name",mpText(mpGet(root,"name"))},
                    {"component",name=="mpcomponent"?key:*active},{"count",I(count)},
                    {"steps",makeRecord(std::move(steps),span)}},span);
            }
            throw std::invalid_argument("Unhandled multiphysics command.");
        } catch (const Failure&) { throw; }
        catch (const std::exception& e) { fail("R2297",name+": "+e.what(),span); }
    }
