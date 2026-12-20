    struct ExportObject {
        std::shared_ptr<const ObjectClass> type;
        std::string identity;
    };
    std::vector<ExportObject> objectTypes_;
    std::set<const FunctionDefinition*> objectFunctions_;

    static std::string canonicalFields(const std::map<std::string,std::string>& fields){
        std::string value="{";
        for(const auto& [key,entry]:fields){
            if(value.size()>1)value+=",";
            value+=quote(key)+":"+entry;
        }
        return value+"}";
    }
    static std::string canonicalArray(const std::vector<std::string>& items){
        std::string value="[";
        for(const auto& entry:items){
            if(value.size()>1)value+=",";
            value+=entry;
        }
        return value+"]";
    }
    std::string schemaIdentity(const std::shared_ptr<const ValueSchema>& schema,SourceSpan span,unsigned depth=0)const{
        if(!schema)return "null";
        if(depth>32)unsupported("The portable class schema nesting limit is 32.",span);
        std::vector<std::string> shape,elements;
        for(const auto size:schema->shape)shape.push_back(std::to_string(size));
        std::map<std::string,std::string> attrs{{"shape",canonicalArray(shape)},{"tensor_entry",quote(typeName(schema->tensorEntryType))}};
        if(schema->algebra)attrs["algebra"]=quote(schema->algebra->hash());
        if(const auto object=schema->objectClass.lock())attrs["class"]=quote(object->name);
        if(!schema->fields.empty()){
            std::map<std::string,std::string> fields;
            for(const auto& field:schema->fields)
                fields[field.name]=canonicalArray({quote(typeName(field.type)),schemaIdentity(field.schema,span,depth+1)});
            attrs["fields"]=canonicalFields(fields);
        }
        for(const auto& item:schema->elements)
            elements.push_back(canonicalArray({quote(item.name),quote(typeName(item.type)),schemaIdentity(item.schema,span,depth+1)}));
        if(!elements.empty())attrs["elements"]=canonicalArray(elements);
        return canonicalFields(attrs);
    }
    std::string methodIdentity(const FunctionDefinition& function,SourceSpan span)const{
        if(!function.origin||!function.origin->source)unsupported("Missing checked class method source identity.",span);
        const auto& source=*function.origin->source;
        if(function.span.offset>source.size()||function.span.length>source.size()-function.span.offset)
            unsupported("Invalid checked class method source identity.",span);
        const auto definition=std::string_view(source).substr(function.span.offset,function.span.length);
        std::string normalized;
        for(std::size_t n=0;n<definition.size();++n)
            if(definition[n]!='\r'||n+1==definition.size()||definition[n+1]!='\n')normalized+=definition[n];
        std::vector<std::string> parameters;
        for(const auto& parameter:function.parameters)
            parameters.push_back(canonicalArray({quote(typeName(parameter.type)),schemaIdentity(parameter.schema,span)}));
        return canonicalFields({
            {"source",quote(algebra::universal::detail::sha256(normalized))},
            {"result",quote(typeName(function.result))},
            {"schema",schemaIdentity(function.resultSchema,span)},
            {"parameters",canonicalArray(parameters)}
        });
    }
    std::string objectIdentity(const std::shared_ptr<const ObjectClass>& type,SourceSpan span,unsigned depth=0)const{
        if(!type||depth>32)unsupported("Missing or too deeply nested checked class identity.",span);
        for(const auto& prior:objectTypes_)if(prior.type==type)return prior.identity;
        const auto flag=[](bool value){return value?"true":"false";};
        std::map<std::string,std::string> attrs{
            {"name",quote(type->name)},{"abstract",flag(type->isAbstract)},{"interface",flag(type->isInterface)},{"final",flag(type->isFinal)}
        },contracts,fields,methods;
        if(type->base)attrs["base"]=quote(objectIdentity(type->base,span,depth+1));
        for(const auto& contract:type->interfaces)contracts[contract->name]=quote(objectIdentity(contract,span,depth+1));
        for(const auto& [name,field]:type->fields)
            fields[name]=canonicalArray({quote(typeName(field.member.type)),std::to_string(static_cast<int>(field.access)),schemaIdentity(field.member.schema,span)});
        for(const auto& [name,method]:type->methods){
            if(!method.function)unsupported("Missing checked method signature.",span);
            methods[name]=canonicalArray({std::to_string(static_cast<int>(method.access)),flag(method.isStatic),
                flag(method.isVirtual),flag(method.isAbstract),flag(method.isFinal),methodIdentity(*method.function,span)});
        }
        if(!contracts.empty())attrs["interfaces"]=canonicalFields(contracts);
        if(!fields.empty())attrs["fields"]=canonicalFields(fields);
        if(!methods.empty())attrs["methods"]=canonicalFields(methods);
        if(type->constructor)attrs["constructor"]=methodIdentity(*type->constructor,span);
        return algebra::universal::detail::sha256(canonicalFields(attrs));
    }
    void collectClass(const Statement& statement,const std::string& source,std::optional<SourceSpan> importSite){
        const auto span=importSite.value_or(statement.span);
        const auto& type=statement.objectClass;
        if(!type||objectTypes_.size()>=512)unsupported("Unavailable class definition or class export limit exceeded.",span);
        const auto duplicate=std::find_if(objectTypes_.begin(),objectTypes_.end(),[&](const auto& entry){return entry.type==type;});
        if(duplicate!=objectTypes_.end())return;
        objectTypes_.push_back({type,objectIdentity(type,span)});
        const auto add=[&](const std::shared_ptr<const FunctionDefinition>& definition){
            if(!definition||!objectFunctions_.insert(definition.get()).second)return;
            functions_.push_back({definition,source,"p_object_"+std::to_string(functions_.size())});
            collect(definition->body,source,importSite);
        };
        add(type->constructor);
        for(const auto& [name,method]:type->methods){
            (void)name;
            if(!method.isAbstract)add(method.function);
        }
    }
    std::string core(const std::string& op,std::vector<std::string> args={})const{
        args.insert(args.begin(),q(op));
        return helper("core",args);
    }
    std::string objectExpression(const Expr& value){
        const auto type=value.objectClass.lock();
        if(!type)unsupported("Missing checked class layout.",value.span);
        std::vector<std::string> values;
        if(value.kind==ExprKind::ObjectConstruct){
            const auto first=type->base?1u:0u;
            if(value.children.size()!=value.argumentNames.size()||value.children.size()<first)
                unsupported("Invalid checked constructor layout.",value.span);
            std::vector<std::string> names,types;
            const auto base=type->base?expression(value.children.front()):(python()?"None":"[]");
            for(std::size_t n=first;n<value.children.size();++n){
                const auto& name=value.argumentNames[n];
                const auto found=type->fields.find(name);
                if(found==type->fields.end())unsupported("Missing checked constructor property.",value.span);
                const auto& field=found->second.member;
                names.push_back(q(name));
                types.push_back(q(typeName(field.type)));
                values.push_back(cast(expression(value.children[n]),field.type,field.schema));
            }
            return core("make_object",{q(type->name),q(objectIdentity(type,value.span)),base,list(names,true),list(types,true),list(values,true)});
        }
        const ObjectMethod* method=nullptr;
        std::shared_ptr<const FunctionDefinition> function=type->constructor;
        if(value.kind==ExprKind::ObjectMethodCall){
            method=objectMethod(type,value.text).second;
            if(!method)unsupported("Missing checked class method.",value.span);
            function=method->function;
        }
        if(!function||value.children.size()!=function->parameters.size())
            unsupported("Unsupported class method argument layout.",value.span);
        for(std::size_t n=0;n<value.children.size();++n){
            const auto& parameter=function->parameters[n];
            values.push_back(cast(expression(value.children[n]),parameter.type,parameter.schema));
        }
        if(method&&!value.objectStatic&&!value.objectDirect&&(method->isVirtual||method->isAbstract||type->isInterface)){
            std::vector<std::string> tags,targets;
            for(const auto& candidate:objectTypes_){
                if(candidate.type->isInterface||candidate.type->isAbstract||!objectIsA(candidate.type,type))continue;
                const auto implementation=objectMethod(candidate.type,value.text).second;
                if(!implementation||implementation->isAbstract)continue;
                tags.push_back(q(candidate.identity));
                targets.push_back((python()?"":"@")+functionName(implementation->function,value.span));
            }
            if(targets.empty())unsupported("No checked concrete implementation for virtual method "+value.text+".",value.span);
            return core("dispatch",{list(tags,true),list(targets,true),list(values,true)});
        }
        return functionName(function,value.span)+"("+joinArguments(values)+")";
    }
    std::string joinArguments(const std::vector<std::string>& args)const{
        std::string joined;
        for(const auto& value:args){if(!joined.empty())joined+=",";joined+=value;}
        return joined;
    }
    std::string objectMember(const Expr& value){
        if(value.children.size()!=1)unsupported("Invalid checked object property expression.",value.span);
        return core("get_field",{expression(value.children[0]),q(value.text)});
    }
    void objectAssignment(const Statement& statement){
        const auto target=identifier(statement.name);
        emit(target+" = "+core("set_field",{target,q(statement.text),
            cast(expression(statement.expression),statement.declaredType,statement.declaredSchema)}),statement.span);
    }
    void validateObjectCheckpoint(const std::shared_ptr<const ObjectClass>& view,SourceSpan span,
                                  std::set<const ObjectClass*>& inspected)const{
        if(!view||!inspected.insert(view.get()).second)return;
        for(const auto& object:objectTypes_){
            if(object.type->isInterface||object.type->isAbstract||!objectIsA(object.type,view))continue;
            for(auto type=object.type;type;type=type->base){
                for(const auto& [name,property]:type->fields){
                    const auto letter=[](unsigned char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z');};
                    if(name.empty()||name.size()>63||!letter(name.front())||
                       !std::all_of(name.begin()+1,name.end(),[&](unsigned char c){return letter(c)||(c>='0'&&c<='9')||c=='_';}))
                        unsupported("Portable checkpoints require MATLAB-compatible class property names.",span);
                    const auto& field=property.member;
                    if(field.schema&&field.schema->objectValue)
                        validateObjectCheckpoint(field.schema->objectClass.lock(),span,inspected);
                    else if(field.type!=Type::Real&&field.type!=Type::Boolean&&field.type!=Type::String)
                        unsupported("Portable class checkpoints support finite real, boolean, string and object fields.",span);
                }
            }
        }
    }
    std::string coreExpression(const Expr& value){
        static const std::set<std::string> supported{
            "fs.project_root","fs.path","fs.exists","fs.is_file","fs.is_directory","fs.create_directory",
            "fs.read_text","fs.write_text","path.join","path.parent","path.text","path.name","path.stem","path.extension",
            "serialize.save_json","serialize.load_json","serialize.save_binary","serialize.load_binary",
            "serialize.to_json","serialize.from_json",
            "text.concat","text.from_codepoint","text.format_real","text.format_integer"
        };
        if(!supported.contains(value.text))
            unsupported("No checked cross-target adapter for "+value.text+".",value.span);
        if(value.text=="text.format_real"&&(value.children.size()!=3||
           (value.children[2]->kind==ExprKind::Unary&&value.children[2]->text=="-")))
            unsupported("Portable text.format_real requires an explicit nonnegative precision.",value.span);
        if(value.kind==ExprKind::SerializationCall){
            const auto n=value.text=="serialize.to_json"?0u:1u;
            if(value.children.size()<=n||!value.children[n]->schema||!value.children[n]->schema->objectValue)
                unsupported("The portable checkpoint adapter currently serializes checked class instances.",value.span);
            std::set<const ObjectClass*> inspected;
            validateObjectCheckpoint(value.children[n]->schema->objectClass.lock(),value.span,inspected);
        }
        std::vector<std::string> values;
        for(const auto& child:value.children)values.push_back(expression(child));
        return core(value.text,values);
    }
    std::optional<std::string> coreBuiltin(const Expr& value){
        if(value.text!="sequence"&&value.text!="seq_push"&&value.text!="seq_get"&&value.text!="seq_size")return {};
        if(value.text=="sequence"&&(value.children.size()<2||value.children.size()>3||
           value.children[0]->kind!=ExprKind::StringLiteral||value.children[0]->text!="list"||
           !value.children[1]->schema||!value.children[1]->schema->objectValue))
            unsupported("Portable typed sequences currently require a list of checked class values.",value.span);
        // Require a checked object sample for operations on an existing typed list too.
        if(value.text!="sequence"){
            const auto& schema=value.children[0]->schema;
            if(!schema)unsupported("Portable list operations require a checked typed list.",value.span);
            const auto sample=std::find_if(schema->fields.begin(),schema->fields.end(),[](const auto& field){return field.name=="sample";});
            if(sample==schema->fields.end()||!sample->schema||!sample->schema->objectValue)
                unsupported("Portable list operations currently require a list of checked class values.",value.span);
        }
        std::vector<std::string> values;
        for(const auto& child:value.children)values.push_back(expression(child));
        return core(value.text,values);
    }


    struct ExportCatch {
        std::string name, variable, exception;
    };
    std::vector<ExportCatch> activeCatches_;

    std::string scopedName(std::string_view name)const{
        const auto caught=std::find_if(activeCatches_.rbegin(),activeCatches_.rend(),
            [&](const auto& entry){return entry.name==name;});
        return caught==activeCatches_.rend()?identifier(name):caught->variable;
    }
    std::string coreError(const Expr& value){
        return core("make_error",{expression(value.children[0]),expression(value.children[1])});
    }
    std::string coreErrorMember(const Expr& value){
        if(value.text!="code"&&value.text!="message")
            unsupported("The portable script-error adapter exposes code and message.",value.span);
        return core("error_field",{expression(value.children[0]),q(value.text)});
    }
    void coreTry(const Statement& statement){
        const auto suffix=std::to_string(temporary_++);
        const ExportCatch scope{statement.name,"p_handled_"+suffix,"p_raised_"+suffix};
        emit(python()?"try:":"try",statement.span);
        ++depth_;
        if(statement.body.empty()&&python())emit("pass",statement.span);
        block(statement.body);
        --depth_;
        emit((python()?"except PentaScriptError as ":"catch ")+scope.exception+(python()?":":""),statement.span);
        ++depth_;
        emit(scope.variable+" = "+core("caught_error",{scope.exception}),statement.span);
        activeCatches_.push_back(scope);
        block(statement.alternative);
        activeCatches_.pop_back();
        --depth_;
        if(!python())emit("end",statement.span);
    }
    void coreThrow(const Statement& statement){
        if(statement.expression){
            const auto value=expression(statement.expression);
            emit(python()?"raise PentaScriptError("+value+") from None":core("throw_error",{value}),statement.span);
        }else{
            if(activeCatches_.empty())unsupported("Portable bare throw requires an active catch block.",statement.span);
            emit(python()?"raise":"rethrow("+activeCatches_.back().exception+")",statement.span);
        }
    }

