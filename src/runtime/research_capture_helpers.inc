    nlohmann::json researchValueSnapshot(const Value& value,SourceSpan span,std::size_t& remaining,unsigned depth=0){
        using Json=nlohmann::json;if(depth>16||remaining<256)return {{"omitted","capture_depth_or_byte_budget"}};
        remaining-=128;const auto name=std::string(language::typeName(valueType(value)));
        if(const auto* model=std::get_if<ModelValue>(&value)){const auto& definition=model->definition;Json result{{"type","model"},{"name",definition?definition->name:std::string()}};if(definition&&definition->origin&&definition->origin->source&&definition->span.offset<=definition->origin->source->size()&&definition->span.length<=definition->origin->source->size()-definition->span.offset){const auto source=definition->origin->source->substr(definition->span.offset,definition->span.length);if(source.size()<=remaining){result["source"]=source;result["sha256"]=ode::detail::sha256(source);remaining-=source.size();}else result["omitted"]="source_byte_budget";}return result;}
        if(const auto* function=std::get_if<FunctionValue>(&value)){const auto& definition=function->definition;Json result{{"type","function_metadata"},{"name",definition?definition->name:function->builtin},{"captured",bool(function->captures)}};if(definition&&definition->origin&&definition->origin->source&&definition->span.offset<=definition->origin->source->size()&&definition->span.length<=definition->origin->source->size()-definition->span.offset){const auto source=definition->origin->source->substr(definition->span.offset,definition->span.length);if(source.size()<=remaining){result["source"]=source;result["native"]=definition->native;result["sha256"]=ode::detail::sha256(source);remaining-=source.size();}else result["omitted"]="source_byte_budget";}return result;}
        if(const auto* record=std::get_if<RecordValue>(&value)){
            if((*record)->objectClass)return {{"type","object_metadata"},{"class",(*record)->objectClass->name}};
            Json fields=Json::object();for(const auto& [key,field]:(*record)->fields){if(remaining<256){fields["_capture_omitted"]="remaining_record_fields";break;}fields[key]=researchValueSnapshot(field,span,remaining,depth+1);}return {{"type","record"},{"value",std::move(fields)}};
        }
        if(const auto* tuple=std::get_if<TupleValue>(&value)){Json fields=Json::array();for(const auto& field:(*tuple)->values){if(remaining<256){fields.push_back({{"omitted","remaining_tuple_entries"}});break;}fields.push_back(researchValueSnapshot(field,span,remaining,depth+1));}return {{"type","tuple"},{"value",std::move(fields)}};}
        std::size_t coordinates=0;Json summary{{"type",name}};
        if(const auto* matrix=std::get_if<MatrixValue>(&value)){coordinates=(*matrix)->values.size()*((*matrix)->pentarnion?5:1);summary["rows"]=(*matrix)->rows;summary["columns"]=(*matrix)->columns;}
        if(const auto* tensor=std::get_if<TensorValue>(&value)) {
            summary["shape"]=(*tensor)->shape;
            summary["entry_type"]=language::typeName((*tensor)->entryType);
            if((*tensor)->algebra)summary["algebra_hash"]=(*tensor)->algebra->hash();
            coordinates=(*tensor)->values.size();
            if(language::precisionScalarType((*tensor)->entryType)) {
                std::size_t estimatedBytes=0;
                for(const auto& cell:(*tensor)->precisionValues) {
                    // An archive stores each occurrence, even for a shared scalar.
                    estimatedBytes+=512+cell->entries.front().size()+cell->metadata.dump().size()+
                        cell->conditions.dump().size();
                    if(estimatedBytes>remaining) {
                        summary["entries"]=(*tensor)->precisionValues.size();
                        summary["omitted"]="encoded_byte_budget";
                        return summary;
                    }
                }
            }
        }
        if(const auto* matrix=std::get_if<UniversalMatrix>(&value)){coordinates=(*matrix)->values.size();summary["rows"]=(*matrix)->rows;summary["columns"]=(*matrix)->columns;summary["algebra_hash"]=(*matrix)->algebra->hash();}
        if(const auto* solution=std::get_if<SolutionValue>(&value)){coordinates=solution->data->values.size()+solution->data->times.size();summary["samples"]=solution->data->times.size();summary["state_names"]=solution->data->stateNames;summary["state_widths"]=solution->data->stateWidths;}
        if(const auto* series=std::get_if<RealSeries>(&value))coordinates=series->data->times.size()*2;
        if(const auto* text=std::get_if<std::string>(&value)){if(text->size()>remaining){summary["bytes"]=text->size();summary["sha256"]=ode::detail::sha256(*text);summary["omitted"]="large_text";return summary;}}
        if(coordinates>65536||coordinates>remaining/32){summary["coordinates"]=coordinates;summary["omitted"]="large_numerical_array";return summary;}
        auto encoded=encodeWorkspaceValue(value,span);const auto bytes=encoded.dump().size();if(bytes>remaining){summary["omitted"]="encoded_byte_budget";return summary;}remaining-=bytes;return encoded;
    }
    void captureResearchCall(const Expr& expression,const std::vector<Value>& arguments,const Value& result)noexcept{
        static const std::set<std::string> selected{"odesolve","root","rootsolve","fixedpoint","equilibrium","lsqfit","lsqnonlin","curvefit","odefit","minimize","evolve","mapiterate","mapdiagram","lyapunov","stability","poincare","recurrence","ensemble","discover","odeensemble","basins","lyapunovscan","verifyexperiment","verifyrun","periodicorbit","continueequilibrium","continueperiodic","refinebifurcation","pdesolve","pdesolve2","pdeimplicit","pdeensemble","pdeensemble2","femsolve","femsystem","femadapt","femtime","femmixed","pdeconverge","petscsolve","petscroot","chartgeometry","intrinsicgeometry","atlasgeometry","geodesic","paramesh","surfaceheat","laplacebeltrami","daesolve","daeanalyze","lineardaesolve","daestructure","daeinitialize","jacobianpattern","jacobiansparse","hybridsolve","hybridadjoint","odeadjoint","masssolve","mechanics","constrainedmechanics","mechanicsdae","networksolve","sensitivity","modelsensitivity","profilefit","fitbootstrap","multistartfit","odemultistartfit","odeprofilefit","odefitbootstrap","pdemultistartfit","pdeprofilefit","pdefitbootstrap","coveragefit","propagateprediction","predictionbands","identifiability","structuralidentifiability","fft","ifft","pwelch","spectrogram","istft","cpsd","mscohere","filter","filterstate","filtfilt","butter","findpeaks","peakprops","distpdf","distcdf","distinv","distrand","bootstrap"};
        const std::string family=expression.kind==ExprKind::OdeSolve?"odesolve":expression.text;if(!selected.contains(family))return;
        try{if(researchCapture_.calls.size()>=detail::ResearchCapture::maximumCalls||researchCapture_.callBytes>=detail::ResearchCapture::maximumCallBytes-4096){researchCapture_.callsComplete=false;return;}std::size_t remaining=std::min<std::size_t>(2*1024*1024,detail::ResearchCapture::maximumCallBytes-researchCapture_.callBytes);nlohmann::json inputs=nlohmann::json::array();for(const auto& value:arguments)inputs.push_back(researchValueSnapshot(value,expression.span,remaining));auto output=researchValueSnapshot(result,expression.span,remaining);nlohmann::json entry{{"family",family},{"source_hash",result_.sourceHash},{"offset",expression.span.offset},{"gamma",context_.gamma()},{"arguments",std::move(inputs)},{"result",std::move(output)}};const auto bytes=entry.dump().size();if(bytes>detail::ResearchCapture::maximumCallBytes-researchCapture_.callBytes){researchCapture_.callsComplete=false;return;}researchCapture_.calls.push_back(std::move(entry));researchCapture_.callBytes+=bytes;}catch(...){researchCapture_.callsComplete=false;}
    }
