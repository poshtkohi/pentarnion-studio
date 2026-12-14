    std::string portableFlux(const Expr& value) {
        if(!options_.allowScientificAdapters)
            unsupported("Conservative PDE export requires explicit --scientific-adapters opt-in.",value.span);
        fluxUsed_=true;
        const auto& arguments=value.children;
        const bool planar=arguments.size()==5;
        if(!planar&&arguments.size()!=4)
            unsupported("Portable pdeflux requires a periodic line or rectangular grid.",value.span);
        const auto& callable=arguments.front();
        auto definition=resolvedFunction(*callable);
        if(!definition)definition=callable->function?callable->function:
            callable->schema?callable->schema->function:nullptr;
        if(!definition||!definition->captureNames.empty())
            unsupported("Portable pdeflux requires a resolved closed native flux callback.",callable->span);
        const auto signature=pdeFluxSignature(*definition,planar);
        if(!signature.error.empty())unsupported(signature.error,callable->span);

        const auto& settings=arguments.back();
        static const std::set<std::string> allowed{
            "times","speed","cfl","order","parameters","max_steps","max_work","max_seconds"
        };
        if(!settings->schema)unsupported("Portable pdeflux requires checked options.",settings->span);
        for(const auto& field:settings->schema->fields)
            if(!allowed.contains(field.name))
                unsupported("No portable pdeflux mapping for option "+field.name+".",settings->span);
        std::vector<std::string> names,kinds,widths,ids,hashes,bases;
        for(const auto& field:signature.fields) {
            if(field.type==Type::Element&&!quaternion(field.schema)&&!checkedTable(field.schema))
                unsupported("The conserved field exceeds the portable multiplication-table limits.",field.span);
            names.push_back(q(field.name));
            kinds.push_back(q(exportKind(field.type,field.schema)));
            widths.push_back(std::to_string(coordinateWidth(field.type,field.schema)));
            std::string id="real_coordinates",hash,basis="1";
            if(field.type==Type::Pentarnion){
                id="A_gamma_v1";basis="1,i,j,k,ell";
            }else if(field.type==Type::Element){
                const auto& algebra=*field.schema->algebra;
                id=algebra.id();hash=algebra.hash();basis.clear();
                for(const auto& label:algebra.basis()){
                    if(!basis.empty())basis+=",";
                    basis+=label;
                }
            }
            ids.push_back(q(id));hashes.push_back(q(hash));bases.push_back(q(basis));
        }
        std::vector<std::string> fixedNames,fixedKinds,defaults,hasDefault;
        const std::size_t leading=(planar?5u:3u)+signature.fields.size();
        for(std::size_t i=leading;i<definition->parameters.size();++i){
            auto parameter=definition->parameters[i];
            if(i<definition->parameterSchemas.size())parameter.schema=definition->parameterSchemas[i];
            if(parameter.type!=Type::Real&&parameter.type!=Type::Pentarnion&&parameter.type!=Type::Element)
                unsupported("Portable flux parameters are real or checked algebra scalars.",parameter.span);
            if(parameter.type==Type::Element&&!quaternion(parameter.schema)&&!checkedTable(parameter.schema))
                unsupported("The flux parameter exceeds the portable multiplication-table limits.",parameter.span);
            fixedNames.push_back(q(parameter.name));
            fixedKinds.push_back(q(exportKind(parameter.type,parameter.schema)));
            const bool supplied=i<definition->parameterDefaults.size()&&bool(definition->parameterDefaults[i]);
            hasDefault.push_back(boolean(supplied));
            defaults.push_back(supplied?expression(definition->parameterDefaults[i]):(python()?"None":"[]"));
        }
        const auto metadata=helper("record",{
            list({q("names"),q("kinds"),q("widths"),q("ids"),q("hashes"),q("bases"),
                  q("parameter_names"),q("parameter_kinds"),q("defaults"),q("has_default")},true),
            list({list(names,true),list(kinds,true),list(widths),list(ids,true),list(hashes,true),
                  list(bases,true),list(fixedNames,true),list(fixedKinds,true),list(defaults,true),
                  list(hasDefault)},true)});
        const std::string empty=python()?"None":"[]";
        return helper("flux",{(python()?"":"@")+functionName(definition,callable->span),
            fluxBatchHandle(definition,planar,callable->span),expression(arguments[1]),planar?expression(arguments[2]):empty,
            expression(arguments[planar?3:2]),expression(settings),metadata});
    }
