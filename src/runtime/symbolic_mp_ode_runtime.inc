    SymbolicData mpOdeCoordinates(const Expr& expression,std::size_t depth,WorkflowPrecision& policy,
                                  bool allowComplex=false) {
        if(expression.type!=Type::Tensor) {
            auto data=workflowLift(expression,depth);
            if(language::precisionScalarType(expression.type))workflowInheritPrecision(policy,data);
            return data;
        }
        const auto value=evaluate(expression,depth);
        const auto* tensor=std::get_if<TensorValue>(&value);
        if(!tensor||(*tensor)->shape.size()!=1||!language::precisionScalarType((*tensor)->entryType)||
           (!allowComplex&&language::complexPrecisionType((*tensor)->entryType)))
            fail("R2560",allowComplex?"Complex ODE data needs a rank-one precision tensor.":
                "Real ODE data needs a rank-one bigint, rational or mpreal tensor.",expression.span);
        SymbolicData coordinates;
        coordinates.type=Type::SymbolicMatrix;
        coordinates.rows=(*tensor)->shape.front();
        coordinates.columns=1;
        coordinates.entries.reserve(coordinates.rows);
        for(const auto& cell:(*tensor)->precisionValues) {
            tick(expression.span);
            workflowInheritPrecision(policy,*cell);
            workflowMerge(coordinates,*cell);
            coordinates.entries.push_back(cell->entries.front());
        }
        return coordinates;
    }

    Value mpOdeTensor(const SymbolicJson& encoded,std::vector<std::size_t> shape,I digits,SourceSpan span,
                      bool complex=false) {
        if(!encoded.is_array()||encoded.size()!=checkedTensorCount(shape,1,span)||encoded.size()>4096)
            fail("R2560","The multiprecision ODE backend returned an invalid precision tensor.",span);
        std::vector<SymbolicValue> cells;
        cells.reserve(encoded.size());
        for(std::size_t index=0;index<encoded.size();++index) {
            auto coordinate=index;
            std::size_t sourceIndex=0;
            for(const auto extent:shape) {
                sourceIndex=sourceIndex*extent+coordinate%extent;
                coordinate/=extent;
            }
            SymbolicData cell;
            cell.type=complex?Type::MpComplex:Type::MpReal;
            cell.complex=complex;
            cell.entries={encoded.at(sourceIndex).get<std::string>()};
            workflowSetPointPolicy(cell,digits,"nearest_even",complex?"mpc":"mpfr");
            cells.push_back(workflowStore(std::move(cell),span,false));
        }
        return precisionTensorValue(complex?Type::MpComplex:Type::MpReal,std::move(shape),std::move(cells),span);
    }

    Value workflowMultiprecisionOde(const Expr& expression,std::size_t depth) {
        const auto span=expression.span;
        const auto& arguments=expression.children;
        const bool complex=expression.text=="mpcomplexodesolve";
        const auto lift=[&](std::size_t i){return workflowLift(*arguments[i],depth+1);};
        SymbolicData model;
        if(arguments[0]->type==Type::OdeModel) {
            auto call=expression;
            call.children={arguments[0]};
            model=workflowModel(call,depth);
        } else model=lift(0);
        if(model.complex&&!complex)
            fail("R2560","Use mpcomplexodesolve for a complex symbolic ODE.",span);
        auto request=workflowModelRequest(model,"mp_ode");
        request["ode_abi"]="penta_mp_ode_v1";
        if(complex) {
            request["domain"]="complex";
            request["complex_coordinates"]=true;
        }
        const auto declared=request.at("states").get<std::vector<std::string>>();
        WorkflowPrecision precision;
        const auto initial=mpOdeCoordinates(*arguments[1],depth+1,precision,complex);
        const auto times=mpOdeCoordinates(*arguments[2],depth+1,precision);
        bool tensorReport=arguments[1]->type==Type::Tensor||arguments[2]->type==Type::Tensor;
        bool tensorOutputs=tensorReport;
        if((initial.complex&&!complex)||initial.entries.size()!=declared.size()||
           times.complex||times.entries.empty()||(times.rows>1&&times.columns>1))
            fail("R2560","Use one initial value per state coordinate and a real vector of sample times.",span);
        request["initial"]=initial.entries;
        request["sample_times"]=times.entries;
        I requestedDigits=0;
        request["maximum_steps"]=4096;
        request["tangent"]=false;
        request["parameters"]=SymbolicJson::object();
        workflowMerge(model,initial);
        workflowMerge(model,times);
        const auto scalarSource=[&](const Value& input,const std::string& label,bool allowComplex=false) {
            if(const auto* text=std::get_if<std::string>(&input))return *text;
            const auto scalar=workflowLiftValue(input,span);
            if(scalar.type!=Type::Symbolic||(!allowComplex&&scalar.complex)||scalar.entries.size()!=1)
                fail("R2560","The ODE option has an incompatible scalar domain: "+label,span);
            workflowInheritPrecision(precision,scalar);
            workflowMerge(model,scalar);
            return scalar.entries.front();
        };
        if(arguments.size()==4) {
            const auto settings=evaluate(*arguments[3],depth+1);
            const auto* fields=recordFields(settings);
            if(!fields)fail("R2560","Multiprecision ODE settings require an options record.",span);
            for(const auto& [name,setting]:*fields) {
                if(name=="digits"||name=="max_steps"||name=="tangent") {
                    const auto value=integer(setting,span);
                    if((name=="digits"&&(value<2||value>1000))||
                       (name=="max_steps"&&(value<1||value>100000))||
                       (name=="tangent"&&(value<0||value>1)))
                        fail("R2560","Multiprecision ODE setting is outside its supported range: "+name,span);
                    if(name=="tangent")request["tangent"]=value!=0;
                    else if(name=="digits")requestedDigits=value;
                    else request["maximum_steps"]=value;
                } else if(name=="method") {
                    const auto* method=std::get_if<std::string>(&setting);
                    if(!method||(*method!="midpoint"&&*method!="radau"&&*method!="radau7"))
                        fail("R2560","Multiprecision ODE method must be midpoint, radau or radau7.",span);
                    request["method"]=*method;
                } else if(name=="mass") {
                    auto matrix=workflowMpMatrixValue(setting,span,16,&precision);
                    const auto size=declared.size();
                    if((matrix.type!=Type::SymbolicMatrix&&matrix.type!=Type::Symbolic)||
                       matrix.rows!=size||matrix.columns!=size||matrix.entries.size()!=size*size||
                       (!complex&&matrix.complex)||std::ranges::any_of(matrix.names,[&](const auto& name) {
                           return name.first!=request.at("time").get<std::string>();
                       }))
                        fail("R2560","The ODE mass option needs a square matrix in state order, depending at most on the clock.",span);
                    request["mass"]=matrix.entries;
                    workflowMerge(model,matrix);
                } else if(name=="tensor_outputs") {
                    const auto settingValue=integer(setting,span);
                    if(settingValue!=0&&settingValue!=1)
                        fail("R2560","Multiprecision ODE tensor_outputs must be 0 or 1.",span);
                    tensorReport=true;
                    tensorOutputs=settingValue==1;
                } else if(name=="atol"||name=="rtol")
                    request[name=="atol"?"absolute_tolerance":"relative_tolerance"]=scalarSource(setting,name);
                else if(name=="sensitivity") {
                    const auto variables=workflowLiftValue(setting,span);
                    if((variables.type!=Type::Symbolic&&variables.type!=Type::SymbolicMatrix)||
                       (variables.rows>1&&variables.columns>1))
                        fail("R2560","ODE sensitivity needs a vector of declared parameter symbols.",span);
                    request["sensitivity_parameters"]=workflowSymbols(variables,span);
                } else if(name=="parameters") {
                    const auto* values=recordFields(setting);
                    if(!values)fail("R2560","Use an options record to bind multiprecision model parameters.",span);
                    for(const auto& [label,binding]:*values) {
                        std::optional<std::string> selected;
                        for(const auto& [id,display]:model.names) {
                            if(display!=label)continue;
                            if(selected)
                                fail("R2560","Ambiguous multiprecision ODE parameter name: "+label,span);
                            selected=id;
                        }
                        if(!selected||*selected==request.at("time").get<std::string>()||
                           std::find(declared.begin(),declared.end(),*selected)!=declared.end())
                            fail("R2560","Unrecognized or reserved multiprecision ODE parameter: "+label,span);
                        request["parameters"][*selected]=scalarSource(binding,label,complex);
                    }
                } else fail("R2560","Unknown multiprecision ODE option: "+name,span);
            }
        }
        request["digit_count"]=requestedDigits?requestedDigits:std::max<I>(50,precision.digits);
        const auto method=request.value("method",std::string("midpoint"));
        const I defaultLimit=method=="radau7"?16:method=="radau"?12:24;
        const auto defaultTolerance="1e-"+std::to_string(std::clamp<I>(request.at("digit_count").get<I>()/2,1,defaultLimit));
        if(!request.contains("absolute_tolerance"))request["absolute_tolerance"]=defaultTolerance;
        if(!request.contains("relative_tolerance"))request["relative_tolerance"]=defaultTolerance;
        request["conditions"]=model.conditions;
        request["approximate"]=model.approximate;
        const auto response=workflowInvoke(request,span,8000000);
        const auto rows=response.at("rows").get<std::size_t>();
        const auto columns=response.at("columns").get<std::size_t>();
        const auto tangentDimension=complex?response.at("tangent_dimension").get<std::size_t>():columns;
        const auto sensitivityCount=response.value("sensitivity_count",std::size_t{0});
        const auto expectedSensitivity=request.contains("sensitivity_parameters")?request.at("sensitivity_parameters").size():0;
        if(sensitivityCount!=expectedSensitivity||(sensitivityCount&&
           response.at("sensitivity_entries").size()!=rows*tangentDimension*sensitivityCount))
            fail("R2560","The multiprecision ODE backend did not return the requested parameter sensitivities.",span);
        if(!columns||columns>(complex?8:16)||tangentDimension!=(complex?2*columns:columns))
            fail("R2560","The multiprecision ODE backend returned an invalid coordinate dimension.",span);
        const auto digits=request.at("digit_count").get<I>();
        const auto points=[&](const char* field,std::size_t width,bool complexPoint=false) {
            SymbolicData result;
            result.type=Type::SymbolicMatrix;
            result.complex=complexPoint;
            result.entries=response.value(field,std::vector<std::string>{});
            if(result.entries.empty()) {
                result.rows=0;result.columns=0;
                result.metadata["advanced_value_state"]="empty";
            } else {
                if(!width||result.entries.size()%width)
                    fail("R2560","The multiprecision ODE backend returned an invalid array.",span);
                result.rows=result.entries.size()/width;
                result.columns=width;
            }
            result.approximate=true;
            workflowSetPointPolicy(result,digits,"nearest_even",complexPoint?"mpc":"mpfr");
            return Value(workflowStore(std::move(result),span,false));
        };
        if(response.at("times").size()!=rows||response.at("entries").size()!=rows*columns)
            fail("R2560","The multiprecision ODE backend returned incomplete row metadata.",span);
        SymbolicData localError;
        const auto hasErrorEstimate=response.contains("maximum_normalized_local_error");
        if(hasErrorEstimate)
            localError.entries={response.at("maximum_normalized_local_error").get<std::string>()};
        else {
            localError.columns=0;
            localError.metadata["advanced_value_state"]="unavailable";
        }
        localError.approximate=true;
        auto provenance=response;
        for(auto field:{"entries","times","tangent_entries","growth_entries","sensitivity_entries"})provenance.erase(field);
        auto sensitivityNames=SymbolicJson::array();
        if(sensitivityCount)
            for(const auto& id:request["sensitivity_parameters"])
                sensitivityNames.push_back(model.names.at(id.get<std::string>()));
        provenance["input"]=request;
        std::map<std::string,Value> fields{
            {"t",points("times",1)},{"values",points("entries",columns,complex)},
            {"tangent",points("tangent_entries",tangentDimension*tangentDimension)},
            {"growth_rates",points("growth_entries",tangentDimension)},
            {"sensitivity",points("sensitivity_entries",tangentDimension*sensitivityCount)},
            {"sensitivity_count",I(sensitivityCount)},{"sensitivity_parameters",sensitivityNames.dump()},
            {"execution",response.at("execution").get<std::string>()},
            {"coverage",response.at("coverage").get<std::string>()},
            {"evidence",response.at("evidence").get<std::string>()},
            {"outcome",response.at("outcome").get<std::string>()},
            {"diagnostic",response.value("diagnostic",std::string{})},
            {"method",response.at("method").get<std::string>()},
            {"abi",response.at("abi").get<std::string>()},
            {"mass_matrix_kind",response.at("mass_matrix_kind").get<std::string>()},
            {"mass_real_coordinate_rank",response.at("mass_real_coordinate_rank").get<I>()},
            {"data",provenance.dump()},{"digits",digits},
            {"accepted_steps",response.value("accepted_steps",I{0})},
            {"rejected_steps",response.value("rejected_steps",I{0})},
            {"field_evaluations",response.value("field_evaluations",I{0})},
            {"has_error_estimate",I{hasErrorEstimate}},
            {"maximum_normalized_local_error",workflowStore(std::move(localError),span,false)}
        };
        if(complex)fields.emplace("tangent_dimension",I(tangentDimension));
        if(tensorReport) {
            const bool hasTangent=tensorOutputs&&!response.at("tangent_entries").empty();
            const bool hasGrowth=tensorOutputs&&!response.at("growth_entries").empty();
            fields.emplace("has_tensor_values",I(tensorOutputs));
            fields.emplace("has_tensor_tangent",I(hasTangent));
            fields.emplace("has_tensor_growth_rates",I(hasGrowth));
            fields.emplace("has_tensor_sensitivity",I(tensorOutputs&&sensitivityCount));
            if(tensorOutputs&&sensitivityCount)
                fields.emplace("sensitivity_tensor",mpOdeTensor(response.at("sensitivity_entries"),
                    {rows,tangentDimension,sensitivityCount},digits,span));
            if(tensorOutputs) {
                fields.emplace("t_tensor",mpOdeTensor(response.at("times"),{rows},digits,span));
                fields.emplace("values_tensor",mpOdeTensor(response.at("entries"),{rows,columns},digits,span,complex));
            }
            if(hasTangent)
                fields.emplace("tangent_tensor",mpOdeTensor(response.at("tangent_entries"),{rows,tangentDimension,tangentDimension},digits,span));
            if(hasGrowth)
                fields.emplace("growth_rates_tensor",mpOdeTensor(response.at("growth_entries"),{tangentDimension},digits,span));
        }
        return makeRecord(std::move(fields),span);
    }
